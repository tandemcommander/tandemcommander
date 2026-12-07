// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gccred.cpp - feature 457: the askpass channel, the sign-in sessions and the Git Client's store
// (contracts/askpass-channel.md, contracts/credential-store.md, research R1-R15).

#include "precomp.h"
#include "gcprocess.h"
#include "gccred.h"
#include "gcconfig.h"
#include "../../common/salrandom.h"
#include "../../common/salsafereplace.h"

#include <aclapi.h>
#include <bcrypt.h>
#include <dpapi.h>
#include <sddl.h>
#include <thread>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")

// ---------------------------------------------------------------------------
// secrets

void GcWipe(std::string& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size());
    s.clear();
}

void GcWipe(std::wstring& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size() * sizeof(WCHAR));
    s.clear();
}

void GcWipeRecords(std::vector<CSalGitCredRecord>& recs)
{
    for (CSalGitCredRecord& r : recs)
        GcWipe(r.Secret);
    recs.clear();
}

unsigned long long GcCredNow()
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

bool GcCredStoreMode()
{
    AcquireSRWLockShared(&GcConfigLock);
    bool m = GcConfig.Options.CredentialMode == 1;
    ReleaseSRWLockShared(&GcConfigLock);
    return m;
}

// the user SID of a process token (empty = unknown)
static std::vector<BYTE> GcTokenUser(HANDLE process)
{
    std::vector<BYTE> r;
    HANDLE token = NULL;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token))
        return r;
    DWORD len = 0;
    GetTokenInformation(token, TokenUser, NULL, 0, &len);
    if (len > 0 && len < 4096)
    {
        std::vector<BYTE> buf(len);
        if (GetTokenInformation(token, TokenUser, buf.data(), len, &len))
        {
            PSID sid = ((TOKEN_USER*)buf.data())->User.Sid;
            if (IsValidSid(sid))
                r.assign((BYTE*)sid, (BYTE*)sid + GetLengthSid(sid));
        }
    }
    CloseHandle(token);
    return r;
}

static const std::vector<BYTE>& GcOwnSid()
{
    static std::vector<BYTE> sid = GcTokenUser(GetCurrentProcess());
    return sid;
}

// a security descriptor whose protected DACL grants 'access' to the current user only (the pipe,
// the store file - security round 1, F2 / F11); NULL when it cannot be built
static PSECURITY_DESCRIPTOR GcOwnerOnlySd(const WCHAR* access)
{
    const std::vector<BYTE>& sid = GcOwnSid();
    if (sid.empty())
        return NULL;
    LPWSTR sidText = NULL;
    if (!ConvertSidToStringSidW((PSID)sid.data(), &sidText))
        return NULL;
    std::wstring sddl = std::wstring(L"D:P(A;;") + access + L";;;" + sidText + L")";
    LocalFree(sidText);
    PSECURITY_DESCRIPTOR sd = NULL;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sd, NULL))
        return NULL;
    return sd;
}

// HMAC-SHA256 (a pending "remember" keeps this of the secret, never the secret: F12)
static bool GcHmac(const unsigned char key[32], const std::string& data, unsigned char out[32])
{
    BCRYPT_ALG_HANDLE alg = NULL;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0)
        return false;
    NTSTATUS st = BCryptHash(alg, (PUCHAR)key, 32, (PUCHAR)data.data(), (ULONG)data.size(), out, 32);
    BCryptCloseAlgorithmProvider(alg, 0);
    return st == 0;
}

static bool GcEqualConst(const std::string& a, const std::string& b)
{
    if (a.size() != b.size())
        return false;
    unsigned char d = 0;
    for (size_t i = 0; i < a.size(); i++)
        d |= (unsigned char)(a[i] ^ b[i]);
    return d == 0;
}

// ---------------------------------------------------------------------------
// the store (contracts/credential-store.md)

static const char GcStoreHeader[] = "TCGITCRED 1\r\n";
static const WCHAR GcStoreEntropyText[] = L"Tandem Commander Git Client credentials 1";

std::wstring GcCredStorePath()
{
    static SRWLOCK lock = SRWLOCK_INIT;
    static std::wstring path;
    AcquireSRWLockExclusive(&lock);
    if (path.empty())
    {
        WCHAR base[4096];
        if (SalamanderGeneral->GetUserDataFolderW(SALUSERDATA_LOCAL, base, _countof(base)))
        {
            std::wstring dir = std::wstring(base) + L"\\Git Client";
            CreateDirectoryW(dir.c_str(), NULL);
            path = dir + L"\\credentials.dat";
        }
    }
    std::wstring r = path;
    ReleaseSRWLockExclusive(&lock);
    return r;
}

// the named mutex every process of this copy takes around a read - change - write
class CGcStoreLock
{
public:
    CGcStoreLock()
    {
        char suffix[32] = "";
        if (!SalamanderGeneral->GetInstanceScopeSuffix(suffix, (int)sizeof(suffix)))
            suffix[0] = 0;
        std::wstring name = L"Local\\TandemGitClientCredStore" + GcW(suffix);
        Mutex = CreateMutexW(NULL, FALSE, name.c_str());
        if (Mutex != NULL)
        {
            DWORD w = WaitForSingleObject(Mutex, 10000);
            Held = w == WAIT_OBJECT_0 || w == WAIT_ABANDONED;
        }
    }
    ~CGcStoreLock()
    {
        if (Held)
            ReleaseMutex(Mutex);
        if (Mutex != NULL)
            CloseHandle(Mutex);
    }
    bool Held = false;

private:
    HANDLE Mutex = NULL;
};

static std::wstring GcSysError(DWORD e)
{
    WCHAR* buf = NULL;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, e, 0,
                   (LPWSTR)&buf, 0, NULL);
    std::wstring m = buf != NULL ? buf : L"";
    if (buf != NULL)
        LocalFree(buf);
    while (!m.empty() && (m.back() == L'\n' || m.back() == L'\r' || m.back() == L' ' || m.back() == L'.'))
        m.pop_back();
    return m.empty() ? GcFormat(L"error %u", e) : m;
}

static CGcStoreState GcStoreReadLocked(const std::wstring& path, std::vector<CSalGitCredRecord>* recs, std::wstring* error)
{
    recs->clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        DWORD e = GetLastError();
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
            return gcsMissing;
        *error = GcSysError(e);
        return gcsUnreadable;
    }
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size) || size.QuadPart > 16 * 1024 * 1024)
    {
        CloseHandle(h);
        *error = GcStr(IDS_CS_ERR_TOOBIG);
        return gcsUnreadable;
    }
    std::string data((size_t)size.QuadPart, '\0');
    DWORD got = 0;
    BOOL ok = data.empty() || ReadFile(h, &data[0], (DWORD)data.size(), &got, NULL);
    DWORD e = GetLastError();
    CloseHandle(h);
    if (!ok || got != data.size())
    {
        *error = GcSysError(ok ? ERROR_HANDLE_EOF : e);
        return gcsUnreadable;
    }
    size_t hl = sizeof(GcStoreHeader) - 1;
    if (data.compare(0, hl, GcStoreHeader) != 0)
    {
        *error = GcStr(IDS_CS_ERR_FORMAT);
        return gcsUnreadable;
    }
    DATA_BLOB in = {(DWORD)(data.size() - hl), (BYTE*)&data[hl]}, out = {0, NULL};
    DATA_BLOB ent = {(DWORD)(sizeof(GcStoreEntropyText) - sizeof(WCHAR)), (BYTE*)GcStoreEntropyText};
    if (!CryptUnprotectData(&in, NULL, &ent, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out))
    {
        *error = GcStr(IDS_CS_ERR_DECRYPT);
        return gcsUnreadable;
    }
    std::string plain((const char*)out.pbData, out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    bool parsed = SalGitCredParse(plain, recs);
    GcWipe(plain);
    if (!parsed)
    {
        GcWipeRecords(*recs);
        *error = GcStr(IDS_CS_ERR_FORMAT);
        return gcsUnreadable;
    }
    return gcsOk;
}

static bool GcStoreWriteLocked(const std::wstring& path, const std::vector<CSalGitCredRecord>& recs, std::wstring* error)
{
    std::string plain = SalGitCredSerialize(recs);
    DATA_BLOB in = {(DWORD)plain.size(), (BYTE*)&plain[0]}, out = {0, NULL};
    DATA_BLOB ent = {(DWORD)(sizeof(GcStoreEntropyText) - sizeof(WCHAR)), (BYTE*)GcStoreEntropyText};
    BOOL enc = CryptProtectData(&in, L"Tandem Commander Git Client credentials", &ent, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out);
    DWORD encErr = GetLastError();
    GcWipe(plain);
    if (!enc)
    {
        *error = GcSysError(encErr);
        return false;
    }
    std::string data(GcStoreHeader, sizeof(GcStoreHeader) - 1);
    data.append((const char*)out.pbData, out.cbData);
    LocalFree(out.pbData);

    WCHAR* temp = NULL;
    HANDLE h = INVALID_HANDLE_VALUE;
    DWORD err = 0;
    if (!SalCreateTempNextToW(path.c_str(), L"tcg", &temp, &h, &err))
    {
        *error = GcSysError(err);
        return false;
    }
    DWORD put = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &put, NULL) && put == data.size() && FlushFileBuffers(h);
    err = GetLastError();
    CloseHandle(h);
    if (!ok)
    {
        DeleteFileW(temp);
        free(temp);
        *error = GcSysError(err);
        return false;
    }
    // F11: the current user only (where the file system keeps permissions; FAT keeps none)
    PSECURITY_DESCRIPTOR sd = GcOwnerOnlySd(L"FA");
    if (sd != NULL)
    {
        BOOL present = FALSE, defaulted = FALSE;
        PACL dacl = NULL;
        if (GetSecurityDescriptorDacl(sd, &present, &dacl, &defaulted) && present)
            SetNamedSecurityInfoW(temp, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, NULL, NULL,
                                  dacl, NULL);
        LocalFree(sd);
    }
    BOOL existed = GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
    CSalReplaceResult rr = SalReplaceWithTempW(path.c_str(), temp, existed, FALSE, &err);
    bool done = rr == srrDone;
    if (rr == srrFailedKept)
        DeleteFileW(temp);
    if (!done)
    {
        *error = GcSysError(err);
        if (rr == srrLeftAtTemp)
            *error += L" (" + std::wstring(temp) + L")";
    }
    free(temp);
    return done;
}

CGcStoreState GcCredStoreRead(std::vector<CSalGitCredRecord>* recs, std::wstring* error)
{
    std::wstring path = GcCredStorePath();
    if (path.empty())
    {
        *error = GcStr(IDS_CS_ERR_NOFOLDER);
        return gcsUnreadable;
    }
    CGcStoreLock lock;
    if (!lock.Held)
    {
        *error = GcStr(IDS_CS_ERR_LOCK);
        return gcsUnreadable;
    }
    return GcStoreReadLocked(path, recs, error);
}

bool GcCredStoreUpdate(const std::function<bool(std::vector<CSalGitCredRecord>& recs)>& change, std::wstring* error)
{
    std::wstring path = GcCredStorePath();
    if (path.empty())
    {
        *error = GcStr(IDS_CS_ERR_NOFOLDER);
        return false;
    }
    CGcStoreLock lock;
    if (!lock.Held)
    {
        *error = GcStr(IDS_CS_ERR_LOCK);
        return false;
    }
    std::vector<CSalGitCredRecord> recs;
    if (GcStoreReadLocked(path, &recs, error) == gcsUnreadable)
        return false; // an unreadable file is never overwritten
    bool ok = true;
    if (change(recs))
        ok = GcStoreWriteLocked(path, recs, error);
    GcWipeRecords(recs);
    return ok;
}

bool GcCredStoreStartNew(std::wstring* error)
{
    std::wstring path = GcCredStorePath();
    if (path.empty())
    {
        *error = GcStr(IDS_CS_ERR_NOFOLDER);
        return false;
    }
    CGcStoreLock lock;
    if (!lock.Held)
    {
        *error = GcStr(IDS_CS_ERR_LOCK);
        return false;
    }
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
        return true;
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::wstring aside = path + GcFormat(L".unreadable-%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (!MoveFileExW(path.c_str(), aside.c_str(), 0)) // never replaces: the file is set aside, not deleted
    {
        *error = GcSysError(GetLastError());
        return false;
    }
    return true;
}

// the entry for a request: the user when Git names one, else the first entry of that server
// (an entry that is not refused first); -1 = none
static int GcStoreLookup(const std::vector<CSalGitCredRecord>& recs, const CSalGitCredFields& f)
{
    if (!f.User.empty())
        return SalGitCredFind(recs, f.Protocol, f.Host, f.Path, f.User);
    int refused = -1;
    for (size_t i = 0; i < recs.size(); i++)
    {
        const CSalGitCredRecord& e = recs[i];
        if (SalGitLower(e.Protocol) == f.Protocol && SalGitLower(e.Host) == f.Host && e.Path == f.Path)
        {
            if (!e.Refused)
                return (int)i;
            if (refused < 0)
                refused = (int)i;
        }
    }
    return refused;
}

// ---------------------------------------------------------------------------
// sessions

struct CGcPending
{
    std::string Protocol, Host, User;
    unsigned char Mac[32];
};

// the password typed with the user name, for Git's next password question of the run
struct CGcPrefill
{
    std::string Protocol, Host, User, Secret;
    bool Remember = false, Valid = false;
};

class CGcCredSession
{
public:
    std::string Token; // 64 hex digits
    HANDLE Job = NULL; // query rights; NULL until the process is in it (not admitted before)
    bool Background = false, Untrusted = false, StoreMode = false;
    HWND Owner = NULL;
    int TabId = 0;
    std::wstring TabTitle;
    // a Git run to read the repository's configuration (the run's own context)
    std::wstring Dir, SafeDir;
    std::vector<std::wstring> Neutralize;
    std::vector<std::pair<std::wstring, std::wstring>> Env;
    std::vector<std::string> ArgUrls; // URLs on the run's command line (a clone)

    SRWLOCK Lock = SRWLOCK_INIT;
    bool AllowedReady = false;
    std::vector<std::string> Allowed; // "scheme://host[:port]" of the run (F4)
    std::vector<std::string> SshHosts;
    CSalGitCredFields LastGet; // (never a password)
    bool HaveLastGet = false;
    std::vector<CGcPending> Pending;
    CGcPrefill Prefill;
    unsigned char MacKey[32] = {0};
    CGcSignInOutcome Out;
    std::vector<CGcSignInRequest*> Open; // references
    HANDLE Ended = NULL;                 // manual reset: the run ended

    CGcCredSession() { Ended = CreateEventW(NULL, TRUE, FALSE, NULL); }
    ~CGcCredSession()
    {
        SecureZeroMemory(MacKey, sizeof(MacKey));
        GcWipe(Prefill.Secret);
        if (!Token.empty())
            SecureZeroMemory(&Token[0], Token.size());
        if (Job != NULL)
            CloseHandle(Job);
        if (Ended != NULL)
            CloseHandle(Ended);
    }
};

// ---------------------------------------------------------------------------
// the server

static SRWLOCK GcSrvLock = SRWLOCK_INIT;
static std::vector<std::shared_ptr<CGcCredSession>> GcSessions;
static std::string GcPipeNameU8;
static HANDLE GcSrvStopEvent = NULL;
static HANDLE GcSrvThread = NULL;
static bool GcSrvFailed = false;
static std::atomic<int> GcSrvWorkers{0};

static HANDLE GcPipeInstance(bool first)
{
    PSECURITY_DESCRIPTOR sd = GcOwnerOnlySd(L"GRGW");
    if (sd == NULL)
        return INVALID_HANDLE_VALUE;
    SECURITY_ATTRIBUTES sa = {sizeof(sa), sd, FALSE};
    std::wstring name = GcW(GcPipeNameU8);
    HANDLE h = CreateNamedPipeW(name.c_str(),
                                PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
                                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                PIPE_UNLIMITED_INSTANCES, 64 * 1024, 64 * 1024, 0, &sa);
    LocalFree(sd);
    return h;
}

// all of 'size' bytes in or out of an overlapped pipe; FALSE on an error, the server's stop, or
// 'timeoutMs' passing (INFINITE = no limit)
static bool GcPipeIo(HANDLE h, bool write, void* buf, DWORD size, DWORD timeoutMs)
{
    BYTE* p = (BYTE*)buf;
    DWORD start = GetTickCount();
    HANDLE ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (ev == NULL)
        return false;
    bool ok = true;
    while (size > 0 && ok)
    {
        OVERLAPPED ov;
        memset(&ov, 0, sizeof(ov));
        ov.hEvent = ev;
        ResetEvent(ev);
        DWORD n = 0;
        BOOL r = write ? WriteFile(h, p, size, NULL, &ov) : ReadFile(h, p, size, NULL, &ov);
        if (!r && GetLastError() != ERROR_IO_PENDING)
        {
            ok = false;
            break;
        }
        DWORD left = timeoutMs == INFINITE ? INFINITE : (GetTickCount() - start >= timeoutMs ? 0 : timeoutMs - (GetTickCount() - start));
        HANDLE w[2] = {ev, GcSrvStopEvent};
        DWORD wr = WaitForMultipleObjects(2, w, FALSE, left);
        if (wr != WAIT_OBJECT_0)
        {
            CancelIoEx(h, &ov);
            GetOverlappedResult(h, &ov, &n, TRUE);
            ok = false;
            break;
        }
        if (!GetOverlappedResult(h, &ov, &n, FALSE) || n == 0)
        {
            ok = false;
            break;
        }
        p += n;
        size -= n;
    }
    CloseHandle(ev);
    return ok;
}

static bool GcSendFrame(HANDLE h, const std::string& payload)
{
    std::string f = SalGitFrame(payload);
    bool ok = GcPipeIo(h, true, &f[0], (DWORD)f.size(), 10000);
    GcWipe(f);
    return ok;
}

// the session of a token whose client is admitted (security: contracts/askpass-channel.md,
// Admission 1-3): the token is registered, the client process is in the run's job, its user is ours
static std::shared_ptr<CGcCredSession> GcAdmit(HANDLE pipe, const std::string& token)
{
    std::shared_ptr<CGcCredSession> s;
    AcquireSRWLockShared(&GcSrvLock);
    for (const auto& x : GcSessions)
        if (SalGitTokenEqual(x->Token, token) && x->Job != NULL)
            s = x;
    ReleaseSRWLockShared(&GcSrvLock);
    if (!s)
        return NULL;
    ULONG pid = 0;
    if (!GetNamedPipeClientProcessId(pipe, &pid) || pid == 0)
        return NULL;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (proc == NULL)
        return NULL;
    BOOL inJob = FALSE;
    bool ok = IsProcessInJob(proc, s->Job, &inJob) && inJob; // fail closed (plan, Risks)
    if (ok)
    {
        std::vector<BYTE> sid = GcTokenUser(proc);
        ok = !sid.empty() && sid == GcOwnSid();
    }
    CloseHandle(proc);
    return ok ? s : NULL;
}

// a Git run of the session's repository (a read: its configuration, its remotes)
static CGcResult GcSessionGit(const CGcCredSession& s, const std::vector<std::wstring>& args, bool inRepo)
{
    CGcRun r;
    r.Args = args;
    r.Dir = inRepo ? s.Dir : std::wstring();
    r.Class = gccRead;
    r.Untrusted = s.Untrusted;
    r.Neutralize = s.Neutralize;
    r.SafeDirectory = s.SafeDir;
    r.Env = s.Env;
    return GcRun(r);
}

// the run's own servers (F4): every remote's URLs after URL rewriting, the URLs of its command line
static void GcSessionAllowed(CGcCredSession& s)
{
    AcquireSRWLockShared(&s.Lock);
    bool ready = s.AllowedReady;
    ReleaseSRWLockShared(&s.Lock);
    if (ready)
        return;
    std::vector<std::string> urls;
    if (!s.Dir.empty())
    {
        CGcResult names = GcSessionGit(s, {L"remote"}, true);
        for (const std::string& n : SalGitLines(names.Out))
        {
            if (n.empty())
                continue;
            for (int push = 0; push < 2; push++)
            {
                std::vector<std::wstring> a = {L"remote", L"get-url", L"--all"};
                if (push)
                    a.push_back(L"--push");
                a.push_back(L"--end-of-options");
                a.push_back(GcW(n));
                CGcResult u = GcSessionGit(s, a, true);
                for (const std::string& l : SalGitLines(u.Out))
                    if (!l.empty())
                        urls.push_back(l);
            }
        }
    }
    for (const std::string& a : s.ArgUrls)
    {
        urls.push_back(a);
        CGcResult u = GcSessionGit(s, {L"ls-remote", L"--get-url", L"--end-of-options", GcW(a)}, !s.Dir.empty());
        for (const std::string& l : SalGitLines(u.Out))
            if (!l.empty())
                urls.push_back(l);
    }
    std::vector<std::string> allowed, ssh;
    for (const std::string& u : urls)
    {
        std::string a = SalGitCredAllowedOf(u);
        if (!a.empty())
        {
            if (std::find(allowed.begin(), allowed.end(), a) == allowed.end())
                allowed.push_back(a);
            continue;
        }
        // ssh: ssh://[user@]host[:port]/path or [user@]host:path
        std::string host;
        CSalGitCredUrl p = SalGitParseCredUrl(u);
        if (p.Ok && (p.Scheme == "ssh" || p.Scheme == "git+ssh" || p.Scheme == "ssh+git"))
            host = p.Host;
        else if (u.find("://") == std::string::npos)
        {
            size_t colon = u.find(':');
            if (colon != std::string::npos && colon > 1 && u.find('/') > colon) // (C:/x is a path)
            {
                std::string h = u.substr(0, colon);
                size_t at = h.rfind('@');
                host = SalGitLower(at == std::string::npos ? h : h.substr(at + 1));
            }
        }
        if (!host.empty() && std::find(ssh.begin(), ssh.end(), host) == ssh.end())
            ssh.push_back(host);
    }
    AcquireSRWLockExclusive(&s.Lock);
    s.Allowed = allowed;
    s.SshHosts = ssh;
    s.AllowedReady = true;
    ReleaseSRWLockExclusive(&s.Lock);
}

// the helpers of Git's setup for 'url' (the Git Client's own left out)
static std::vector<CSalGitCredHelper> GcSessionHelpers(const CGcCredSession& s, const std::string& url)
{
    CGcResult c = GcSessionGit(s, {L"config", L"--show-scope", L"--show-origin", L"-z", L"--get-regexp", L"^credential\\."},
                               !s.Dir.empty());
    std::vector<CSalGitCredHelper> h = SalGitCredHelpersFor(SalGitParseScopedConfigZ(c.Out), url), r;
    for (const CSalGitCredHelper& x : h)
        if (x.Kind != gchTandem)
            r.push_back(x);
    return r;
}

std::wstring GcStorageName(const CSalGitCredHelper& h); // gcsignin.cpp

// askpass: one question through the Git window (FR-012, FR-013, contracts/ui.md)
static std::string GcHandleAskpass(const std::shared_ptr<CGcCredSession>& s, const std::string& msg)
{
    {
        AcquireSRWLockExclusive(&s->Lock);
        if (s->Untrusted)
            s->Out.Untrusted = true;
        else if (s->Background || s->Owner == NULL)
            s->Out.Background = s->Background;
        bool no = s->Untrusted || s->Background || s->Owner == NULL;
        ReleaseSRWLockExclusive(&s->Lock);
        if (no)
            return "ok=0\n";
    }
    std::string prompt;
    if (!SalGitCredUnescape(SalGitMsgValue(msg, "prompt"), &prompt))
        return "ok=0\n";
    CSalGitPrompt p = SalGitParsePrompt(prompt);
    GcSessionAllowed(*s);

    CGcSignInRequest* req = new CGcSignInRequest();
    req->Kind = p.Kind;
    req->PromptText = SalGitPromptDisplayText(prompt);
    req->TabTitle = s->TabTitle;
    req->TabId = s->TabId;
    req->StoreMode = s->StoreMode;
    AcquireSRWLockShared(&s->Lock);
    bool haveGet = s->HaveLastGet;
    CSalGitCredFields last = s->LastGet;
    std::vector<std::string> allowed = s->Allowed, sshHosts = s->SshHosts;
    ReleaseSRWLockShared(&s->Lock);
    if (p.Kind == gapUsername || p.Kind == gapPassword)
    {
        // F6: the server comes from the request Git sent the Git Client's helper just before
        req->Protocol = haveGet ? last.Protocol : SalGitParseCredUrl(p.Url).Scheme;
        req->Host = haveGet ? last.Host : p.Host;
        req->User = p.Kind == gapPassword ? (!p.User.empty() ? p.User : last.User) : std::string();
        req->HostIsRemote = SalGitCredHostAllowed(allowed, req->Protocol, req->Host);
        req->PlainHttp = SalGitCredPlainHttp(req->Protocol, req->Host);
        std::string url = req->Protocol + "://" + req->Host + "/";
        std::vector<CSalGitCredHelper> helpers = GcSessionHelpers(*s, url);
        if (!s->StoreMode && !helpers.empty())
        {
            req->OtherStorage = true;
            req->StorageName = GcStorageName(helpers[0]);
        }
        std::vector<CSalGitCredRecord> recs;
        std::wstring err;
        if (GcCredStoreRead(&recs, &err) == gcsOk)
        {
            CSalGitCredFields f;
            f.Protocol = req->Protocol, f.Host = req->Host, f.User = req->User;
            int i = GcStoreLookup(recs, f);
            req->StoredRefused = i >= 0 && recs[i].Refused;
        }
        GcWipeRecords(recs);
    }
    else
    {
        // F5: an SSH question names the run's host, never the prompt's
        std::string host = sshHosts.size() == 1 ? sshHosts[0] : p.Host;
        req->Host = host;
        req->User = p.User;
        req->KeyFile = p.KeyFile;
        req->HostIsRemote = std::find(sshHosts.begin(), sshHosts.end(), SalGitLower(p.Host)) != sshHosts.end() || p.Host.empty();
    }

    // the password typed with the user name answers the next password question of this server
    // and user only; any password question uses it up
    bool prefilled = false;
    if (p.Kind == gapPassword)
    {
        AcquireSRWLockExclusive(&s->Lock);
        if (s->Prefill.Valid && s->Prefill.Protocol == req->Protocol && SalGitLower(s->Prefill.Host) == SalGitLower(req->Host) &&
            s->Prefill.User == req->User)
        {
            req->Ok = true;
            req->Answer = s->Prefill.Secret;
            req->Remember = s->Prefill.Remember;
            prefilled = true;
        }
        GcWipe(s->Prefill.Secret);
        s->Prefill.Valid = false;
        ReleaseSRWLockExclusive(&s->Lock);
    }

    DWORD wr = WAIT_OBJECT_0;
    if (!prefilled)
    {
        AcquireSRWLockExclusive(&s->Lock);
        s->Out.Asked = true;
        s->Open.push_back(req);
        req->AddRef(); // (the session's)
        HWND owner = s->Owner; // (GcCredWindowClosing clears it under the lock)
        ReleaseSRWLockExclusive(&s->Lock);

        req->AddRef(); // (the message's)
        if (owner == NULL || !PostMessageW(owner, WM_GC_SIGNIN, 0, (LPARAM)req))
        {
            req->Abandoned = true;
            req->Release();
            SetEvent(req->Done);
        }
        HANDLE w[3] = {req->Done, s->Ended, GcSrvStopEvent};
        wr = WaitForMultipleObjects(3, w, FALSE, INFINITE);
        if (wr != WAIT_OBJECT_0)
            req->Abandoned = true;
    }
    std::string resp = "ok=0\n";
    bool answered = wr == WAIT_OBJECT_0 && req->Ok && !req->Abandoned;
    if (answered && p.Kind == gapUsername && req->HasPassword2)
    {
        AcquireSRWLockExclusive(&s->Lock);
        GcWipe(s->Prefill.Secret);
        s->Prefill.Protocol = req->Protocol;
        s->Prefill.Host = req->Host;
        s->Prefill.User = req->Answer;
        s->Prefill.Secret = req->Password2;
        s->Prefill.Remember = req->Remember;
        s->Prefill.Valid = true;
        ReleaseSRWLockExclusive(&s->Lock);
    }
    if (answered)
    {
        resp = "ok=1\nanswer=" + SalGitCredEscape(req->Answer) + "\n";
        // remember (FR-014): kept as a pending HMAC until Git's store of this run
        if (req->Remember && p.Kind == gapPassword && !req->PlainHttp && !req->OtherStorage)
        {
            CGcPending pe;
            pe.Protocol = req->Protocol, pe.Host = req->Host, pe.User = req->User;
            if (GcHmac(s->MacKey, req->Answer, pe.Mac))
            {
                AcquireSRWLockExclusive(&s->Lock);
                s->Pending.push_back(pe);
                ReleaseSRWLockExclusive(&s->Lock);
            }
        }
    }
    AcquireSRWLockExclusive(&s->Lock);
    if (!answered && wr == WAIT_OBJECT_0 && !req->Abandoned)
        s->Out.Cancelled = true;
    for (size_t i = 0; i < s->Open.size(); i++)
        if (s->Open[i] == req)
        {
            s->Open.erase(s->Open.begin() + i);
            req->Release();
            break;
        }
    ReleaseSRWLockExclusive(&s->Lock);
    req->Release(); // (the worker's)
    return resp;
}

// the Git Client's helper: get, store (two phases), erase (research R8, security round 1)
static std::string GcHandleHelper(const std::shared_ptr<CGcCredSession>& s, const std::string& op, const std::string& msg)
{
    CSalGitCredFields f;
    if (!SalGitCredParseFields(msg, &f)) // F3 (token / op / phase are keys it skips)
        return "ok=0\n";
    std::string resp = "ok=1\n";
    if (s->Untrusted)
    {
        GcWipe(f.Password);
        return resp;
    }
    if (op == "get")
    {
        CSalGitCredFields last = f;
        GcWipe(last.Password);
        last.HasPassword = false;
        AcquireSRWLockExclusive(&s->Lock);
        s->LastGet = last;
        s->HaveLastGet = true;
        ReleaseSRWLockExclusive(&s->Lock);
    }
    GcSessionAllowed(*s);
    AcquireSRWLockShared(&s->Lock);
    bool inAllowed = SalGitCredHostAllowed(s->Allowed, f.Protocol, f.Host);
    ReleaseSRWLockShared(&s->Lock);
    bool plain = SalGitCredPlainHttp(f.Protocol, f.Host);
    bool storeMode = s->StoreMode, background = s->Background;

    // a pending "remember" of this run for this server and user, with this secret when known
    auto pendingFor = [&](const std::string* secret) -> int
    {
        unsigned char mac[32];
        bool haveMac = secret != nullptr && GcHmac(s->MacKey, *secret, mac);
        int found = -1;
        AcquireSRWLockShared(&s->Lock);
        for (size_t i = 0; i < s->Pending.size() && found < 0; i++)
        {
            const CGcPending& p = s->Pending[i];
            if (p.Protocol != f.Protocol || p.Host != f.Host || (!f.User.empty() && p.User != f.User))
                continue;
            if (secret == nullptr || (haveMac && memcmp(p.Mac, mac, 32) == 0))
                found = (int)i;
        }
        ReleaseSRWLockShared(&s->Lock);
        SecureZeroMemory(mac, sizeof(mac));
        return found;
    };

    std::vector<CSalGitCredRecord> recs;
    std::wstring err;
    CGcStoreState st = GcCredStoreRead(&recs, &err);
    if (st == gcsUnreadable)
    {
        GcWipe(f.Password);
        return resp; // (the store is reported on the Passwords page; Git goes on without it)
    }
    int i = GcStoreLookup(recs, f);
    bool hasEntry = i >= 0, refused = hasEntry && recs[i].Refused;

    if (op == "get")
    {
        CSalGitCredAction a = SalGitCredDecide(gcoGet, storeMode, background, hasEntry, refused, false, false, inAllowed, plain);
        if (a == gcaAnswer)
        {
            const CSalGitCredRecord& e = recs[i];
            if (SalGitCredValueOk(e.User) && SalGitCredValueOk(e.Secret))
                resp += (e.User.empty() ? std::string() : "username=" + e.User + "\n") + "password=" + e.Secret + "\n";
            if (SalGitCredTouchDue(e.LastUsed, GcCredNow()))
            {
                CSalGitCredRecord key = e;
                GcWipe(key.Secret);
                GcCredStoreUpdate([&](std::vector<CSalGitCredRecord>& rs)
                                  {
                    int j = SalGitCredFind(rs, key.Protocol, key.Host, key.Path, key.User);
                    if (j < 0)
                        return false;
                    rs[j].LastUsed = GcCredNow();
                    return true; }, &err);
            }
        }
    }
    else if (op == "store" && !f.HasPassword)
    {
        // phase 1 (F2): the password comes only when the Git Client keeps it
        bool want = inAllowed && !plain &&
                    (background ? hasEntry && !refused : storeMode || hasEntry || pendingFor(nullptr) >= 0);
        if (want)
            resp += "want=1\n";
    }
    else if (op == "store")
    {
        bool same = hasEntry && GcEqualConst(recs[i].Secret, f.Password);
        int pend = pendingFor(&f.Password);
        // (a store names the user it signed in as: the entry is that user's)
        int exact = SalGitCredFind(recs, f.Protocol, f.Host, f.Path, f.User);
        if (exact != i)
        {
            i = exact;
            hasEntry = i >= 0;
            refused = hasEntry && recs[i].Refused;
            same = hasEntry && GcEqualConst(recs[i].Secret, f.Password);
        }
        CSalGitCredAction a = SalGitCredDecide(gcoStore, storeMode, background, hasEntry, refused, same, pend >= 0, inAllowed, plain);
        if (a != gcaNone && !f.User.empty())
        {
            CSalGitCredRecord rec;
            rec.Protocol = f.Protocol, rec.Host = f.Host, rec.Path = f.Path, rec.User = f.User, rec.Secret = f.Password;
            unsigned long long now = GcCredNow();
            rec.Created = now, rec.LastUsed = now;
            bool touchDue = a != gcaTouch || SalGitCredTouchDue(hasEntry ? recs[i].LastUsed : 0, now);
            if (SalGitCredRecordOk(rec) && touchDue)
                GcCredStoreUpdate([&](std::vector<CSalGitCredRecord>& rs)
                                  {
                    int j = SalGitCredFind(rs, rec.Protocol, rec.Host, rec.Path, rec.User);
                    if (a == gcaTouch)
                    {
                        if (j < 0)
                            return false;
                        rs[j].LastUsed = now;
                        return true;
                    }
                    if (j < 0)
                        rs.push_back(rec);
                    else
                    {
                        GcWipe(rs[j].Secret);
                        rs[j].Secret = rec.Secret;
                        rs[j].LastUsed = now;
                        rs[j].Refused = false;
                    }
                    return true; }, &err);
            GcWipe(rec.Secret);
            if (pend >= 0 && a != gcaTouch)
            {
                AcquireSRWLockExclusive(&s->Lock);
                if (pend < (int)s->Pending.size())
                    s->Pending.erase(s->Pending.begin() + pend);
                ReleaseSRWLockExclusive(&s->Lock);
            }
        }
    }
    else if (op == "erase")
    {
        bool same = hasEntry && f.HasPassword && GcEqualConst(recs[i].Secret, f.Password);
        CSalGitCredAction a = SalGitCredDecide(gcoErase, storeMode, background, hasEntry, refused, same, false, inAllowed, plain);
        if (a == gcaMarkRefused)
        {
            CSalGitCredRecord key = recs[i];
            GcWipe(key.Secret);
            GcCredStoreUpdate([&](std::vector<CSalGitCredRecord>& rs)
                              {
                int j = SalGitCredFind(rs, key.Protocol, key.Host, key.Path, key.User);
                if (j < 0 || rs[j].Refused)
                    return false;
                rs[j].Refused = true; // never deleted by a refusal (FR-025)
                return true; }, &err);
            AcquireSRWLockExclusive(&s->Lock);
            s->Out.Refused = true;
            ReleaseSRWLockExclusive(&s->Lock);
        }
    }
    GcWipeRecords(recs);
    GcWipe(f.Password);
    return resp;
}

static void GcServeClient(HANDLE pipe)
{
    unsigned char len[4];
    uint32_t n = 0;
    std::string msg, resp = "ok=0\n";
    if (GcPipeIo(pipe, false, len, 4, 10000) && SalGitFrameLength(len, &n) && n > 0)
    {
        msg.assign(n, '\0');
        if (GcPipeIo(pipe, false, &msg[0], n, 10000))
        {
            std::string token = SalGitMsgValue(msg, "token"), op = SalGitMsgValue(msg, "op");
            std::shared_ptr<CGcCredSession> s = GcAdmit(pipe, token);
            if (s)
            {
                if (op == "askpass")
                    resp = GcHandleAskpass(s, msg);
                else if (op == "get" || op == "store" || op == "erase")
                    resp = GcHandleHelper(s, op, msg);
            }
            GcWipe(token);
        }
        GcWipe(msg);
    }
    GcSendFrame(pipe, resp);
    GcWipe(resp);
    FlushFileBuffers(pipe);
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
}

static DWORD WINAPI GcSrvWorker(void* param)
{
    GcServeClient((HANDLE)param);
    GcSrvWorkers--;
    return 0;
}

static DWORD WINAPI GcSrvAccept(void*)
{
    HANDLE cur = GcPipeInstance(true);
    HANDLE ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    while (cur != INVALID_HANDLE_VALUE && ev != NULL)
    {
        OVERLAPPED ov;
        memset(&ov, 0, sizeof(ov));
        ov.hEvent = ev;
        ResetEvent(ev);
        bool connected = ConnectNamedPipe(cur, &ov) != FALSE || GetLastError() == ERROR_PIPE_CONNECTED;
        if (!connected && GetLastError() == ERROR_IO_PENDING)
        {
            HANDLE w[2] = {ev, GcSrvStopEvent};
            DWORD wr = WaitForMultipleObjects(2, w, FALSE, INFINITE);
            DWORD n = 0;
            if (wr != WAIT_OBJECT_0)
            {
                CancelIoEx(cur, &ov);
                GetOverlappedResult(cur, &ov, &n, TRUE);
                break;
            }
            connected = GetOverlappedResult(cur, &ov, &n, FALSE) != FALSE;
        }
        // F2: the next instance exists before this one is handed over - the name never lapses
        HANDLE next = GcPipeInstance(false);
        if (connected)
        {
            GcSrvWorkers++;
            HANDLE t = CreateThread(NULL, 0, GcSrvWorker, cur, 0, NULL);
            if (t != NULL)
                CloseHandle(t);
            else
            {
                GcSrvWorkers--;
                CloseHandle(cur);
            }
        }
        else
            CloseHandle(cur);
        cur = next;
        if (WaitForSingleObject(GcSrvStopEvent, 0) == WAIT_OBJECT_0)
            break;
    }
    if (cur != INVALID_HANDLE_VALUE)
        CloseHandle(cur);
    if (ev != NULL)
        CloseHandle(ev);
    return 0;
}

// starts the server on first use; FALSE when it cannot run
static bool GcCredServerEnsure()
{
    AcquireSRWLockExclusive(&GcSrvLock);
    bool ok = GcSrvThread != NULL;
    if (!ok && !GcSrvFailed)
    {
        unsigned char rnd[16];
        char suffix[32] = "";
        if (!SalamanderGeneral->GetInstanceScopeSuffix(suffix, (int)sizeof(suffix)))
            suffix[0] = 0;
        if (SalGenRandom(rnd, sizeof(rnd)))
        {
            GcPipeNameU8 = "\\\\.\\pipe\\TandemGitClient-" + std::to_string(GetCurrentProcessId()) + "-" + SalGitHex(rnd, 16) + suffix;
            if (SalGitPipeProcessId(GcPipeNameU8) == GetCurrentProcessId())
            {
                GcSrvStopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
                // the first instance is made here: a name another process holds fails now, not later
                if (GcSrvStopEvent != NULL)
                    GcSrvThread = CreateThread(NULL, 0, GcSrvAccept, NULL, 0, NULL);
            }
        }
        ok = GcSrvThread != NULL;
        GcSrvFailed = !ok;
    }
    ReleaseSRWLockExclusive(&GcSrvLock);
    return ok;
}

void GcCredServerStop()
{
    AcquireSRWLockExclusive(&GcSrvLock);
    HANDLE t = GcSrvThread;
    GcSrvThread = NULL;
    std::vector<std::shared_ptr<CGcCredSession>> all = GcSessions;
    ReleaseSRWLockExclusive(&GcSrvLock);
    if (GcSrvStopEvent != NULL)
        SetEvent(GcSrvStopEvent);
    for (auto& s : all)
    {
        AcquireSRWLockShared(&s->Lock);
        for (CGcSignInRequest* r : s->Open)
            r->Abandoned = true;
        ReleaseSRWLockShared(&s->Lock);
    }
    if (t != NULL)
    {
        WaitForSingleObject(t, 3000);
        CloseHandle(t);
    }
    DWORD t0 = GetTickCount();
    while (GcSrvWorkers > 0 && GetTickCount() - t0 < 3000)
        Sleep(10);
    // (the event stays: a worker still finishing reads it)
}

void GcCredWindowClosing(HWND owner)
{
    AcquireSRWLockShared(&GcSrvLock);
    std::vector<std::shared_ptr<CGcCredSession>> all = GcSessions;
    ReleaseSRWLockShared(&GcSrvLock);
    for (auto& s : all)
    {
        AcquireSRWLockExclusive(&s->Lock);
        if (s->Owner == owner)
        {
            // the questions waiting for this window are answered "no" (the run's Git fails at once)
            s->Owner = NULL;
            for (CGcSignInRequest* r : s->Open)
            {
                r->Abandoned = true;
                SetEvent(r->Done);
            }
        }
        ReleaseSRWLockExclusive(&s->Lock);
    }
}

// ---------------------------------------------------------------------------
// sessions of Git runs

std::wstring GcAskpassExe()
{
    static SRWLOCK lock = SRWLOCK_INIT;
    static std::wstring exe;
    static bool done = false;
    AcquireSRWLockExclusive(&lock);
    if (!done)
    {
        std::vector<WCHAR> buf(4096);
        DWORD n = GetModuleFileNameW(DLLInstance, buf.data(), (DWORD)buf.size());
        if (n > 0 && n < buf.size())
        {
            std::wstring p(buf.data(), n);
            size_t slash = p.find_last_of(L"\\/");
            if (slash != std::wstring::npos)
                exe = p.substr(0, slash + 1) + L"tcgitaskpass.exe";
        }
        done = true;
    }
    std::wstring r = exe;
    ReleaseSRWLockExclusive(&lock);
    DWORD a = r.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(r.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY) ? r : std::wstring();
}

bool GcCredWants(const CGcRun& run)
{
    if (run.Class == gccRead || !run.Exe.empty() || run.Args.empty())
        return false;
    static const WCHAR* cmds[] = {L"fetch", L"pull", L"push", L"clone", L"ls-remote", L"lfs", L"submodule", L"remote"};
    for (const WCHAR* c : cmds)
        if (run.Args[0] == c)
            return true;
    return false;
}

std::shared_ptr<CGcCredSession> GcCredBegin(const CGcRun& run)
{
    if (!GcCredWants(run) || GcAskpassExe().empty() || !GcCredServerEnsure())
        return NULL;
    auto s = std::make_shared<CGcCredSession>();
    unsigned char rnd[32];
    if (!SalGenRandom(rnd, sizeof(rnd)) || !SalGenRandom(s->MacKey, sizeof(s->MacKey)))
        return NULL;
    s->Token = SalGitHex(rnd, sizeof(rnd));
    SecureZeroMemory(rnd, sizeof(rnd));
    s->Background = run.Background;
    s->Untrusted = run.Untrusted;
    s->StoreMode = GcCredStoreMode();
    s->Owner = run.Background ? NULL : run.SignInOwner;
    s->TabId = run.TabId;
    s->TabTitle = run.TabTitle;
    s->Dir = run.Dir;
    s->SafeDir = run.SafeDirectory;
    s->Neutralize = run.Neutralize;
    for (const auto& kv : run.Env)
        if (_wcsicmp(kv.first.c_str(), L"GIT_CEILING_DIRECTORIES") == 0)
            s->Env.push_back(kv);
    for (size_t i = 1; i < run.Args.size(); i++)
    {
        std::string a = GcU8(run.Args[i]);
        if (a.find("://") != std::string::npos && SalGitParseCredUrl(a).Ok)
            s->ArgUrls.push_back(SalGitUrlWithoutPassword(a));
    }
    AcquireSRWLockExclusive(&GcSrvLock);
    GcSessions.push_back(s); // (not admitted until GcCredAttach gives it the job)
    ReleaseSRWLockExclusive(&GcSrvLock);
    return s;
}

void GcCredEnvironment(const std::shared_ptr<CGcCredSession>& s, std::vector<std::wstring>* vars, bool userGitAskPass,
                       bool userSshAskPass)
{
    std::wstring exe = GcAskpassExe();
    // F13: only into the child's block, never into the program's own environment
    vars->push_back(L"TC_GITCLIENT_ASKPASS=" + GcW(GcPipeNameU8) + L"|" + GcW(s->Token));
    // the user's own askpass programs keep priority in the foreground; a background run never
    // shows anything (F13: it always gets the Git Client's, which answers nothing there)
    if (!userGitAskPass || s->Background)
        vars->push_back(L"GIT_ASKPASS=" + exe);
    if (!userSshAskPass || s->Background)
        vars->push_back(L"SSH_ASKPASS=" + exe);
}

void GcCredArgs(const std::shared_ptr<CGcCredSession>& s, std::vector<std::wstring>* args)
{
    if (s->Untrusted)
        return; // F1: no helper of the Git Client in an untrusted repository
    std::wstring value = GcW(SalGitCredHelperValue(GcU8(GcAskpassExe())));
    if (s->StoreMode)
    {
        // the Git Client's store only: Git's helpers are emptied (read last: the command line)
        args->push_back(L"-c");
        args->push_back(L"credential.helper=");
    }
    args->push_back(L"-c");
    args->push_back(L"credential.helper=" + value);
}

void GcCredAttach(const std::shared_ptr<CGcCredSession>& s, HANDLE job)
{
    if (!s || job == NULL)
        return;
    HANDLE dup = NULL;
    if (!DuplicateHandle(GetCurrentProcess(), job, GetCurrentProcess(), &dup, JOB_OBJECT_QUERY, FALSE, 0))
        return; // (never admitted: fail closed)
    AcquireSRWLockExclusive(&GcSrvLock);
    s->Job = dup;
    ReleaseSRWLockExclusive(&GcSrvLock);
}

CGcSignInOutcome GcCredEnd(const std::shared_ptr<CGcCredSession>& s)
{
    CGcSignInOutcome o;
    if (!s)
        return o;
    AcquireSRWLockExclusive(&GcSrvLock);
    for (size_t i = 0; i < GcSessions.size(); i++)
        if (GcSessions[i] == s)
        {
            GcSessions.erase(GcSessions.begin() + i);
            break;
        }
    ReleaseSRWLockExclusive(&GcSrvLock);
    SetEvent(s->Ended);
    AcquireSRWLockExclusive(&s->Lock);
    for (CGcSignInRequest* r : s->Open)
        r->Abandoned = true;
    for (CGcPending& p : s->Pending)
        SecureZeroMemory(p.Mac, sizeof(p.Mac));
    s->Pending.clear();
    o = s->Out;
    ReleaseSRWLockExclusive(&s->Lock);
    return o;
}

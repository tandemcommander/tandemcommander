// 458 G3 (T020-T029): the Git Client's store functions of gccred.cpp run on files in a scratch folder.
// The store code is EXTRACTED from gccred.cpp (everything from "// secrets" to "// sessions", see
// build.cmd): "before" from HEAD a8916bd1 (store_code.inc of the commit), "after" from the working
// tree (built with /DG3_AFTER - rows calling functions the fix added use them only there; "before"
// runs HEAD's call-site shape instead). The shape follows evidence/R2/store.cpp (R2's reviewer).
// Shims: GcStr / GcFormat / GcW, a SalamanderGeneral that names the scratch folder (never
// %LOCALAPPDATA%), GcConfig, and - for the "FAT" rows only - GetNamedSecurityInfoW answering the
// stand-in descriptor Windows gives on a volume without security (owner Everyone, measured on the
// mounted CDFS image H: by S0) and GetVolumeInformationByHandleW answering H:'s measured flags.
// The registry read of MachineGuid can be replaced (H_NOGUID / H_GUID) for the adoption rows.
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <dpapi.h>
#include <bcrypt.h>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include <cstdio>
#include <cstdarg>
#include <thread>
#include <atomic>
#include <mutex> // (review round 1: the store code serializes the portable adoption)
#include "salgitcred.h"
#include "salrandom.h"
#include "salsafereplace.h"
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "bcrypt.lib")

enum CGcStoreState
{
    gcsMissing,
    gcsOk,
    gcsUnreadable,
};
enum
{
    IDS_CS_ERR_BADENTRY = 1,
    IDS_CS_ERR_DECRYPT,
    IDS_CS_ERR_FORMAT,
    IDS_CS_ERR_LOCK,
    IDS_CS_ERR_NOFOLDER,
    IDS_CS_ERR_TOOBIG
};
std::wstring GcStr(int id)
{
    static const wchar_t* n[] = {L"", L"<BADENTRY>", L"<DECRYPT>", L"<FORMAT>", L"<LOCK busy>", L"<NOFOLDER>", L"<TOOBIG>"};
    return n[id];
}
std::wstring GcFormat(const WCHAR* fmt, ...)
{
    WCHAR b[1024];
    va_list a;
    va_start(a, fmt);
    _vsnwprintf_s(b, _TRUNCATE, fmt, a);
    va_end(a);
    return b;
}
std::wstring GcW(const std::string& u8)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, u8.data(), (int)u8.size(), NULL, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u8.data(), (int)u8.size(), &w[0], n);
    return w;
}
std::string GcU8(const std::wstring& w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, NULL, NULL);
    return s;
}

// GcCredStoreMode's configuration
static SRWLOCK GcConfigLock = SRWLOCK_INIT;
static struct
{
    struct
    {
        int CredentialMode = 1;
    } Options;
} GcConfig;

// the program's services GcCredStorePath uses: the user-data folder = %H_DIR%, portable = %H_PORTABLE%
#define SALUSERDATA_LOCAL 0
static std::wstring HEnv(const wchar_t* n)
{
    WCHAR b[2048];
    DWORD k = GetEnvironmentVariableW(n, b, 2048);
    return k > 0 && k < 2048 ? std::wstring(b, k) : std::wstring();
}
struct CHarnessGeneral
{
    BOOL GetUserDataFolderW(int, WCHAR* buf, int size)
    {
        std::wstring d = HEnv(L"H_DIR");
        if (d.empty() || (int)d.size() >= size)
            return FALSE;
        wcscpy_s(buf, size, d.c_str());
        return TRUE;
    }
    BOOL IsPortableEdition() { return HEnv(L"H_PORTABLE") == L"1"; }
};
static CHarnessGeneral gGeneral;
static CHarnessGeneral* SalamanderGeneral = &gGeneral;

// MachineGuid: H_NOGUID=1 - missing; H_GUID=<text> - another computer's
static LSTATUS HarnessRegOpenKeyExW(HKEY k, LPCWSTR sub, DWORD o, REGSAM sam, PHKEY out)
{
    if (HEnv(L"H_NOGUID") == L"1")
        return ERROR_FILE_NOT_FOUND;
    return RegOpenKeyExW(k, sub, o, sam, out);
}
static LSTATUS HarnessRegQueryValueExW(HKEY k, LPCWSTR name, LPDWORD res, LPDWORD type, LPBYTE data, LPDWORD cb)
{
    std::wstring g = HEnv(L"H_GUID");
    if (!g.empty() && name != NULL && _wcsicmp(name, L"MachineGuid") == 0)
    {
        DWORD need = (DWORD)((g.size() + 1) * sizeof(WCHAR));
        if (type)
            *type = REG_SZ;
        if (data == NULL || *cb < need)
        {
            *cb = need;
            return data == NULL ? ERROR_SUCCESS : ERROR_MORE_DATA;
        }
        memcpy(data, g.c_str(), need);
        *cb = need;
        return ERROR_SUCCESS;
    }
    return RegQueryValueExW(k, name, res, type, data, cb);
}
#define RegOpenKeyExW HarnessRegOpenKeyExW
#define RegQueryValueExW HarnessRegQueryValueExW

// FAT / exFAT / CDFS stand-in: Windows' world descriptor (owner Everyone) and a volume without
// FILE_PERSISTENT_ACLS (the flags of H:, measured in S0)
static bool gFat = false;
static DWORD gFatFlags = 0x000C0006; // (replaced by H:'s measured flags when H: is mounted)
static DWORD HarnessGetNamedSecurityInfoW(LPCWSTR name, SE_OBJECT_TYPE t, SECURITY_INFORMATION si, PSID* owner, PSID* group,
                                          PACL* dacl, PACL* sacl, PSECURITY_DESCRIPTOR* sd)
{
    if (!gFat)
        return GetNamedSecurityInfoW(name, t, si, owner, group, dacl, sacl, sd);
    PSECURITY_DESCRIPTOR p = NULL;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"O:WDG:WDD:(A;;FA;;;WD)", SDDL_REVISION_1, &p, NULL))
        return GetLastError();
    BOOL def;
    if (owner)
        GetSecurityDescriptorOwner(p, owner, &def);
    *sd = p;
    return ERROR_SUCCESS;
}
static BOOL HarnessGetVolumeInformationByHandleW(HANDLE h, LPWSTR vn, DWORD vns, LPDWORD sn, LPDWORD mcl, LPDWORD flags, LPWSTR fsn, DWORD fsns)
{
    BOOL ok = GetVolumeInformationByHandleW(h, vn, vns, sn, mcl, flags, fsn, fsns);
    if (ok && gFat && flags != NULL)
        *flags = gFatFlags;
    return ok;
}
#define GetNamedSecurityInfoW HarnessGetNamedSecurityInfoW
#define GetVolumeInformationByHandleW HarnessGetVolumeInformationByHandleW

// R2-8 a: a replace that leaves the new content at its temporary file (the target already gone, the
// temporary file held by "a scanner" for 1.5 s - longer than the write's retries)
static std::atomic<int> gLeaveAtTemp{0};
static CSalReplaceResult HarnessReplace(const WCHAR* target, const WCHAR* temp, BOOL existed, BOOL ro, DWORD* err)
{
    if (gLeaveAtTemp.exchange(0) != 0 && existed)
    {
        DeleteFileW(target);
        HANDLE h = CreateFileW(temp, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        std::thread([h]()
                    { Sleep(1500); CloseHandle(h); })
            .detach();
        *err = ERROR_SHARING_VIOLATION;
        return srrLeftAtTemp;
    }
    return SalReplaceWithTempW(target, temp, existed, ro, err);
}
#define SalReplaceWithTempW HarnessReplace

#include "store_code.inc"

#undef GetNamedSecurityInfoW
#undef GetVolumeInformationByHandleW
#undef SalReplaceWithTempW
#undef RegOpenKeyExW
#undef RegQueryValueExW

// ---------------------------------------------------------------------------
static int gFail = 0;
static void Check(bool c, const char* what)
{
    printf("  [%s] %s\n", c ? "ok  " : "FAIL", what);
    fflush(stdout);
    if (!c)
        gFail++;
}

static std::wstring gDir, gPath;
static void CleanDir()
{
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW((gDir + L"\\*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return;
    do
    {
        std::wstring p = gDir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0)
                RemoveDirectoryW(p.c_str());
            continue;
        }
        SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(p.c_str());
    } while (FindNextFileW(f, &fd));
    FindClose(f);
}
static int CountFiles(const wchar_t* pattern, bool print = false)
{
    int n = 0;
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW((gDir + L"\\" + pattern).c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    do
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            n++;
            if (print)
                wprintf(L"      file: %s\n", fd.cFileName);
        }
    while (FindNextFileW(f, &fd));
    FindClose(f);
    return n;
}

static bool gQuiet = false;
static std::atomic<int> gLeftAtCopy{0};
static thread_local std::wstring gLastErr;
static bool AddUser(const char* user, const std::string& secret = "pw")
{
    std::wstring err;
    bool ok = GcCredStoreUpdate(
        [&](std::vector<CSalGitCredRecord>& rs)
        {
            CSalGitCredRecord r;
            r.Protocol = "https";
            r.Host = "example.com";
            r.User = user;
            r.Secret = secret;
            SalGitCredPush(rs, r);
            return true;
        },
        &err);
    gLastErr = err;
    if (!ok && !gQuiet)
        wprintf(L"      update failed: %s\n", err.c_str());
    if (!ok && err.find(L".new-") != std::wstring::npos)
        gLeftAtCopy++;
    return ok;
}
static std::string Users(CGcStoreState* st = nullptr, bool quiet = false)
{
    std::vector<CSalGitCredRecord> recs;
    std::wstring err;
    CGcStoreState s = GcCredStoreRead(&recs, &err);
    if (st)
        *st = s;
    std::string r = s == gcsOk ? "ok:" : s == gcsMissing ? "missing:"
                                                         : "UNREADABLE:";
    for (auto& x : recs)
        r += x.User + ",";
    if (s == gcsUnreadable && !quiet)
        wprintf(L"      (%s)\n", err.c_str());
    GcWipeRecords(recs);
    return r;
}
static void SetTime(const std::wstring& p, int secondsAgo)
{
    HANDLE h = CreateFileW(p.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, NULL);
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    u.QuadPart -= (ULONGLONG)secondsAgo * 10000000ULL;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    SetFileTime(h, NULL, NULL, &ft);
    CloseHandle(h);
}
static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static std::string ReadAll(const std::wstring& p)
{
    std::string r;
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return r;
    char b[65536];
    DWORD got = 0;
    while (ReadFile(h, b, sizeof(b), &got, NULL) && got > 0)
        r.append(b, got);
    CloseHandle(h);
    return r;
}
// a store file this account cannot decrypt (a DPAPI blob of other entropy = another key's)
static void WriteForeign(const std::wstring& p)
{
    std::string plain = "version=1\n\nprotocol=https\nhost=example.com\nusername=z\nsecret=zz\ncreated=0\nlastused=0\nrefused=0\n";
    DATA_BLOB in = {(DWORD)plain.size(), (BYTE*)&plain[0]}, out = {0, NULL};
    BYTE other[4] = {1, 2, 3, 4};
    DATA_BLOB ent = {4, other};
    CryptProtectData(&in, L"x", &ent, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out);
    std::string data(GcStoreHeader, sizeof(GcStoreHeader) - 1);
    data.append((const char*)out.pbData, out.cbData);
    LocalFree(out.pbData);
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD put;
    WriteFile(h, data.data(), (DWORD)data.size(), &put, NULL);
    CloseHandle(h);
}
static std::wstring MakeCopy(std::initializer_list<const char*> users, const wchar_t* suffix)
{
    for (const char* u : users)
        AddUser(u);
    std::wstring c = gPath + L".new-" + suffix;
    MoveFileExW(gPath.c_str(), c.c_str(), 0);
    return c;
}
static std::wstring OwnSidText()
{
    LPWSTR t = NULL;
    std::wstring r;
    if (ConvertSidToStringSidW((PSID)GcOwnSid().data(), &t))
    {
        r = t;
        LocalFree(t);
    }
    return r;
}

// a child run of this program with the adoption environment; returns its output
static std::string Child(const std::wstring& args, const std::vector<std::pair<std::wstring, std::wstring>>& env)
{
    WCHAR exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    for (auto& e : env)
        SetEnvironmentVariableW(e.first.c_str(), e.second.empty() ? NULL : e.second.c_str());
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE rd, wr;
    CreatePipe(&rd, &wr, &sa, 0);
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = wr;
    PROCESS_INFORMATION pi;
    std::wstring cl = L"\"" + std::wstring(exe) + L"\" " + args;
    std::string out;
    if (CreateProcessW(NULL, &cl[0], NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    {
        CloseHandle(wr);
        char b[4096];
        DWORD got;
        while (ReadFile(rd, b, sizeof(b), &got, NULL) && got > 0)
            out.append(b, got);
        WaitForSingleObject(pi.hProcess, 60000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    else
        CloseHandle(wr);
    CloseHandle(rd);
    for (auto& e : env)
        SetEnvironmentVariableW(e.first.c_str(), NULL);
    return out;
}

int wmain(int argc, wchar_t** argv)
{
    WCHAR base[MAX_PATH];
    GetModuleFileNameW(NULL, base, MAX_PATH);
    std::wstring b = base;
    b = b.substr(0, b.find_last_of(L'\\'));

    // child: adopt <base folder> <mkold|show>  (H_PORTABLE / H_GUID / H_NOGUID from the parent)
    if (argc >= 4 && wcscmp(argv[1], L"adopt") == 0)
    {
        SetEnvironmentVariableW(L"H_DIR", argv[2]);
        // review round 1 (V1-2), "transient": the old SID-only file is held by another program (a
        // scanner, no sharing) during this program's first use of the store; then it is let go and a
        // password is added - the old passwords must come with it
        if (wcscmp(argv[3], L"transient") == 0)
        {
            std::wstring old = std::wstring(argv[2]) + L"\\Git Client\\credentials-" + OwnSidText() + L".dat";
            HANDLE hold = CreateFileW(old.c_str(), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
            gPath = GcCredStorePath();
            gDir = gPath.substr(0, gPath.find_last_of(L'\\'));
            std::string first = Users(nullptr, true);
            if (hold != INVALID_HANDLE_VALUE)
                CloseHandle(hold);
            gQuiet = true;
            bool added = AddUser("new");
            printf("held=%d\nfirst=%s\nadded=%d\nusers=%s\nold-left=%d\n", hold != INVALID_HANDLE_VALUE, first.c_str(), added,
                   Users(nullptr, true).c_str(), Exists(old));
            return 0;
        }
        // review round 2 (V2-2), "stalelock": the old SID-only file's lock file is a read-only file left
        // behind (it refuses the lock without anybody holding it); a read, a write, then the lock file is
        // removed and the store read again
        if (wcscmp(argv[3], L"stalelock") == 0)
        {
            std::wstring old = std::wstring(argv[2]) + L"\\Git Client\\credentials-" + OwnSidText() + L".dat";
            HANDLE lk = CreateFileW((old + L".lock").c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_READONLY, NULL);
            if (lk != INVALID_HANDLE_VALUE)
                CloseHandle(lk);
            gPath = GcCredStorePath();
            gDir = gPath.substr(0, gPath.find_last_of(L'\\'));
            std::vector<CSalGitCredRecord> recs;
            std::wstring err;
            CGcStoreState st = GcCredStoreRead(&recs, &err);
            GcWipeRecords(recs);
            gQuiet = true;
            bool added = AddUser("new");
            bool newMade = Exists(gPath);
            SetFileAttributesW((old + L".lock").c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileW((old + L".lock").c_str());
            std::string after = Users(nullptr, true);
            printf("lockmade=%d\nfirst=%s\nwhy-names-lock=%d\nadded=%d\nnew-made=%d\nusers-after=%s\nold-left=%d\n", lk != INVALID_HANDLE_VALUE,
                   st == gcsOk ? "ok" : st == gcsMissing ? "missing" : "UNREADABLE", err.find(L".lock") != std::wstring::npos, added,
                   newMade, after.c_str(), Exists(old));
            wprintf(L"why=%s\n", err.c_str());
            return 0;
        }
        // review round 2 (V2-3), "rofolder": the folder refuses new files (write-protected media; a deny of
        // "create files" for this account): a read must still see the old SID-only store; nothing is written
        if (wcscmp(argv[3], L"rofolder") == 0)
        {
            std::wstring dir = std::wstring(argv[2]) + L"\\Git Client";
            std::wstring old = dir + L"\\credentials-" + OwnSidText() + L".dat";
            std::string oldBytes = ReadAll(old);
            std::wstring deny = L"icacls \"" + dir + L"\" /deny *" + OwnSidText() + L":(WD,AD) >nul";
            std::wstring undo = L"icacls \"" + dir + L"\" /remove:d *" + OwnSidText() + L" >nul";
            _wsystem(deny.c_str());
            gPath = GcCredStorePath();
            gDir = dir;
            HANDLE probe = CreateFileW((dir + L"\\probe.tmp").c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_FLAG_DELETE_ON_CLOSE, NULL);
            bool refuses = probe == INVALID_HANDLE_VALUE;
            if (probe != INVALID_HANDLE_VALUE)
                CloseHandle(probe);
            std::string first = Users(nullptr, true);
            gQuiet = true;
            bool added = AddUser("new");
            bool newMade = Exists(gPath);
            _wsystem(undo.c_str());
            printf("refuses=%d\nfirst=%s\nadded=%d\nnew-made=%d\nold-unchanged=%d\n", refuses, first.c_str(), added, newMade,
                   !oldBytes.empty() && ReadAll(old) == oldBytes);
            return 0;
        }
        gPath = GcCredStorePath();
        gDir = gPath.substr(0, gPath.find_last_of(L'\\'));
        if (wcscmp(argv[3], L"mkold") == 0)
            AddUser("old");
        std::string u = Users(nullptr, true);
        wprintf(L"path=%s\n", gPath.substr(gPath.find_last_of(L'\\') + 1).c_str());
        printf("users=%s\n", u.c_str());
        return 0;
    }

    std::wstring root = b + L"\\st";
    CreateDirectoryW(root.c_str(), NULL);
    SetEnvironmentVariableW(L"H_DIR", root.c_str());
    SetEnvironmentVariableW(L"H_PORTABLE", NULL);
    gPath = GcCredStorePath(); // <root>\Git Client\credentials.dat (installed edition's name)
    gDir = gPath.substr(0, gPath.find_last_of(L'\\'));

    // stress mode (evidence/R2/stress.ps1 shape): store458.exe stress <tag> <n> | scan <ms> | verify
    if (argc >= 2 && (wcscmp(argv[1], L"stress") == 0 || wcscmp(argv[1], L"verify") == 0))
    {
        if (wcscmp(argv[1], L"verify") == 0)
        {
            // one more write first: what a finished write cleans up (R2-8 b) is checked after it
            bool last = AddUser("final");
            CGcStoreState st;
            std::string u = Users(&st);
            size_t n = std::count(u.begin(), u.end(), ',');
            printf("verify: final write %d, state %d, %zu records\n", (int)last, (int)st, n);
            int rf = CountFiles(L"credentials.dat~RF*.TMP", true), nw = CountFiles(L"credentials.dat.new-*", true);
            int missing = 0, okCount = 0, falseFail = 0, failCount = 0;
            for (const wchar_t* tg : {L"A", L"B", L"C"})
                for (int pass = 0; pass < 2; pass++)
                {
                    FILE* f = _wfopen((b + L"\\stress_" + tg + (pass == 0 ? L"_ok.txt" : L"_fail.txt")).c_str(), L"r");
                    char line[256];
                    while (f && fgets(line, sizeof(line), f))
                    {
                        std::string s(line);
                        while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
                            s.pop_back();
                        std::string why;
                        if (s.find('\t') != std::string::npos)
                            why = s.substr(s.find('\t') + 1), s = s.substr(0, s.find('\t'));
                        bool in = u.find(":" + s + ",") != std::string::npos || u.find("," + s + ",") != std::string::npos;
                        if (pass == 0)
                        {
                            okCount++;
                            missing += !in;
                        }
                        else
                        {
                            failCount++;
                            falseFail += in;
                            if (in)
                                printf("      false failure %s: %s\n", s.c_str(), why.c_str());
                        }
                    }
                    if (f)
                        fclose(f);
                }
            printf("verify: %d adds reported successful, %d of them missing; %d reported failed, %d of them in the store "
                   "(false failures); litter: %d ~RF*.TMP, %d .new-*\n",
                   okCount, missing, failCount, falseFail, rf, nw);
            return missing + falseFail + rf + nw;
        }
        if (wcscmp(argv[2], L"scan") == 0) // a "scanner": opens the store's files briefly, no delete sharing
        {
            DWORD end = GetTickCount() + _wtoi(argv[3]);
            long opens = 0;
            while ((long)(end - GetTickCount()) > 0)
            {
                WIN32_FIND_DATAW fd;
                HANDLE f = FindFirstFileW((gPath + L"*").c_str(), &fd);
                if (f != INVALID_HANDLE_VALUE)
                {
                    do
                    {
                        if (wcsstr(fd.cFileName, L".lock"))
                            continue;
                        HANDLE h = CreateFileW((gDir + L"\\" + fd.cFileName).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                               OPEN_EXISTING, 0, NULL);
                        if (h != INVALID_HANDLE_VALUE)
                        {
                            opens++;
                            Sleep(3);
                            CloseHandle(h);
                        }
                    } while (FindNextFileW(f, &fd));
                    FindClose(f);
                }
                Sleep(1);
            }
            printf("scanner: %ld opens\n", opens);
            return 0;
        }
        gQuiet = true;
        std::string tag(argv[2], argv[2] + wcslen(argv[2]));
        int n = _wtoi(argv[3]);
        std::vector<std::thread> th;
        std::atomic<int> fails{0};
        FILE* okf = _wfopen((b + L"\\stress_" + argv[2] + L"_ok.txt").c_str(), L"w");
        FILE* ff = _wfopen((b + L"\\stress_" + argv[2] + L"_fail.txt").c_str(), L"w");
        CRITICAL_SECTION okcs;
        InitializeCriticalSection(&okcs);
        for (int t = 0; t < 4; t++)
            th.emplace_back(
                [&, t]()
                {
                    for (int i = 0; i < n; i++)
                    {
                        std::string user = tag + "t" + std::to_string(t) + "n" + std::to_string(i);
                        bool ok = AddUser(user.c_str());
                        if (!ok)
                            fails++;
                        EnterCriticalSection(&okcs);
                        if (ok)
                            fprintf(okf, "%s\n", user.c_str());
                        else // (the reason after a tab: which path failed)
                            fprintf(ff, "%s\t%s\n", user.c_str(), GcU8(gLastErr).c_str());
                        LeaveCriticalSection(&okcs);
                    }
                });
        for (auto& x : th)
            x.join();
        fclose(okf);
        fclose(ff);
        printf("stress %s: %d failed updates (%d of them naming a left copy)\n", tag.c_str(), fails.load(), gLeftAtCopy.load());
        return 0;
    }

    const wchar_t* iso = argc > 1 ? argv[1] : L"H:\\credentials.dat.new-0011223344556677";
    printf("S0 GcOwnedHere on a real file system without security (CDFS image) and on NTFS\n");
    {
        CleanDir();
        AddUser("x");
        DWORD fl = 0;
        WCHAR fs[64] = L"";
        std::wstring vol = std::wstring(iso).substr(0, 3);
        if (GetVolumeInformationW(vol.c_str(), NULL, 0, NULL, NULL, &fl, fs, 64))
        {
            gFatFlags = fl;
            wprintf(L"      %s: file system %s, flags 0x%08lx, FILE_PERSISTENT_ACLS %d\n", vol.c_str(), fs, fl, (fl & FILE_PERSISTENT_ACLS) != 0);
        }
        else
            wprintf(L"      %s not mounted: the FAT rows use flags 0x%08lx\n", vol.c_str(), gFatFlags);
        bool ntfs = GcOwnedHere(gPath);
        bool cdfs = GcOwnedHere(iso);
        wprintf(L"      NTFS store -> %d ; %s -> %d\n", ntfs, iso, cdfs);
        Check(ntfs, "an own file on NTFS is owned here");
        Check(cdfs, "a file on a volume without persistent ACLs (CDFS) is accepted - DPAPI decides");
        // a file of another owner on NTFS stays refused
        std::wstring other = gDir + L"\\other.bin";
        PSECURITY_DESCRIPTOR sd = NULL;
        ConvertStringSecurityDescriptorToSecurityDescriptorW(L"O:WD", SDDL_REVISION_1, &sd, NULL);
        HANDLE h = CreateFileW(other.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        CloseHandle(h);
        DWORD se = SetFileSecurityW(other.c_str(), OWNER_SECURITY_INFORMATION, sd) ? 0 : GetLastError();
        LocalFree(sd);
        if (se == 0)
            Check(!GcOwnedHere(other), "an NTFS file owned by Everyone is not owned here (control)");
        else
            printf("      (control skipped: setting the owner Everyone needs a privilege, error %lu)\n", se);
    }

    printf("S1 NTFS: store missing, a left copy {a,b} (srrLeftAtTemp) - recovered\n");
    {
        gFat = false;
        CleanDir();
        MakeCopy({"a", "b"}, L"00000000000000a1");
        std::string u = Users();
        printf("      read: %s\n", u.c_str());
        Check(u == "ok:a,b,", "the copy became the store");
    }

    printf("S2 FAT stand-in: store missing, a left copy {a,b} - recovered like S1\n");
    {
        gFat = true;
        CleanDir();
        std::wstring c = MakeCopy({"a", "b"}, L"00000000000000a2");
        std::string u = Users();
        printf("      read: %s\n", u.c_str());
        Check(u == "ok:a,b,", "the copy became the store");
        AddUser("c");
        Sleep(1100);
        AddUser("d");
        u = Users();
        printf("      after two remembered passwords: %s ; copy on disk: %d\n", u.c_str(), Exists(c));
        CountFiles(L"*", true);
        Check(u.find("a,") != std::string::npos && u.find("b,") != std::string::npos, "a and b still stored");
        gFat = false;
    }

    printf("S3 FAT stand-in: store {a} older than a left copy {a,b} (a crash between the copy and the replace)\n");
    {
        gFat = true;
        CleanDir();
        AddUser("a");
        std::wstring saved = gDir + L"\\saved.bin";
        CopyFileW(gPath.c_str(), saved.c_str(), FALSE);
        AddUser("b");
        std::wstring c = gPath + L".new-00000000000000a3";
        MoveFileExW(gPath.c_str(), c.c_str(), 0);
        MoveFileExW(saved.c_str(), gPath.c_str(), 0);
        SetTime(gPath, 120);
        SetTime(c, 60);
        std::string u = Users();
        printf("      read: %s\n", u.c_str());
        Check(u == "ok:a,b,", "the newer copy is the store (as on NTFS)");
        AddUser("c");
        Sleep(1100);
        AddUser("d");
        u = Users();
        printf("      after two writes: %s ; copy on disk: %d\n", u.c_str(), Exists(c));
        Check(u.find("b,") != std::string::npos, "b survives");
        gFat = false;
    }

    printf("S4 NTFS: a newer copy this account cannot decrypt (another DPAPI key) and two writes\n");
    {
        CleanDir();
        AddUser("a");
        SetTime(gPath, 120);
        std::wstring c = gPath + L".new-00000000000000a4";
        WriteForeign(c);
        SetTime(c, 60);
        std::string before = ReadAll(c);
        std::string u = Users();
        printf("      read: %s (the copy is skipped as not this account's)\n", u.c_str());
        AddUser("b");
        Sleep(1100);
        AddUser("c");
        printf("      after two writes: copy on disk: %d\n", Exists(c));
        Check(Exists(c) && ReadAll(c) == before, "an unreadable copy is kept, unchanged");
        // a readable copy older than the store is still removed by a write (it is superseded)
        std::wstring o = gPath + L".new-00000000000000b4";
        {
            std::wstring keep = gDir + L"\\keep.bin";
            CopyFileW(gPath.c_str(), keep.c_str(), FALSE);
            CopyFileW(keep.c_str(), o.c_str(), FALSE);
            DeleteFileW(keep.c_str());
        }
        SetTime(o, 300);
        AddUser("d");
        printf("      a readable copy older than the store after a write: on disk %d\n", Exists(o));
        Check(!Exists(o), "a readable superseded copy is removed (control)");
    }

    printf("S5 NTFS: a lock file nobody but SYSTEM may open (another account's, in a shared portable folder)\n");
    {
        CleanDir();
        AddUser("a");
        std::wstring lp = gPath + L".lock";
        PSECURITY_DESCRIPTOR sd = NULL;
        ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;FA;;;SY)", SDDL_REVISION_1, &sd, NULL);
        SECURITY_ATTRIBUTES sa = {sizeof(sa), sd, FALSE};
        HANDLE h = CreateFileW(lp.c_str(), GENERIC_WRITE, 0, &sa, CREATE_NEW, FILE_ATTRIBUTE_HIDDEN, NULL);
        CloseHandle(h);
        LocalFree(sd);
        DWORD t = GetTickCount();
        std::string u = Users();
        DWORD dt = GetTickCount() - t;
        printf("      read: %s after %lu ms\n", u.c_str(), dt);
        t = GetTickCount();
        bool ok = AddUser("b");
        DWORD du = GetTickCount() - t;
        wprintf(L"      update: %d after %lu ms (%s)\n", ok, du, gLastErr.c_str());
        Check(dt < 1000, "a read does not wait for a lock file that is not held by anybody");
        Check(!ok && du < 1000 && gLastErr != L"<LOCK busy>", "an update fails at once with the system's reason");
        // control: a lock held by another opener is still waited for (a sharing violation)
        HANDLE held = CreateFileW((gPath + L".lock2").c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        CloseHandle(held);
        DeleteFileW((gPath + L".lock2").c_str());
        // (the SYSTEM-only file cannot be deleted by this account without taking ownership; best effort)
        DeleteFileW(lp.c_str());
    }

    printf("S5b NTFS: a lock held by another copy for 300 ms is waited for (control)\n");
    {
        std::wstring dir2 = root + L"\\s5b";
        CreateDirectoryW(dir2.c_str(), NULL);
        std::wstring lp = gPath + L".lock";
        if (!Exists(lp))
        {
            CleanDir();
            AddUser("a");
            HANDLE h = CreateFileW(lp.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL, OPEN_ALWAYS,
                                   FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, NULL);
            std::thread([h]()
                        { Sleep(300); CloseHandle(h); })
                .detach();
            DWORD t = GetTickCount();
            bool ok = AddUser("b");
            DWORD du = GetTickCount() - t;
            printf("      update: %d after %lu ms\n", ok, du);
            Check(ok && du >= 250, "a held lock is waited for and the update then succeeds");
        }
        else
            printf("      (skipped: S5's SYSTEM-only lock file could not be removed)\n");
    }

    printf("S6 NTFS: a store above the 16 MiB read limit\n");
    {
        CleanDir();
        std::string big(60000, 'k');
        std::wstring err;
        bool ok = GcCredStoreUpdate(
            [&](std::vector<CSalGitCredRecord>& rs)
            {
                for (int i = 0; i < 300; i++)
                {
                    CSalGitCredRecord r;
                    r.Protocol = "https";
                    r.Host = "h" + std::to_string(i) + ".example";
                    r.User = "u";
                    r.Secret = big;
                    SalGitCredPush(rs, r);
                }
                return true;
            },
            &err);
        CGcStoreState st;
        std::string u = Users(&st, true);
        wprintf(L"      write %d (%s), read state %d, files %d\n", ok, err.c_str(), (int)st, CountFiles(L"credentials.dat*"));
        Check(!ok && st == gcsMissing && CountFiles(L"credentials.dat*") == 0, "the write is refused before anything is written");
    }

    printf("S7 NTFS (R2-8 a): a replace that left the new content at its temporary file\n");
    {
        CleanDir();
        AddUser("a");
        gLeaveAtTemp = 1;
        bool ok = AddUser("b");
        wprintf(L"      update: %d (%s)\n", ok, gLastErr.c_str());
        Sleep(1600);
        std::string u = Users();
        printf("      next read: %s\n", u.c_str());
        Check(u == "ok:a,b,", "the next read takes the left copy (the content landed)");
        Check(ok, "the update is reported as done (no false failure)");
    }

    printf("S8 NTFS (R2-8 b): ~RF*.TMP files ReplaceFileW left beside the store\n");
    {
        CleanDir();
        AddUser("a");
        std::wstring rf1 = gPath + L"~RF1a2b3c.TMP", rf2 = gPath + L"~RF4d5e6f.TMP", rfd = gPath + L"~RFdir.TMP";
        CopyFileW(gPath.c_str(), rf1.c_str(), FALSE); // an older store's content
        SetTime(rf1, 600);
        SetTime(gPath, 300);
        CreateDirectoryW(rfd.c_str(), NULL); // never a directory
        AddUser("b");
        // made after the write: newer than the store it read
        CopyFileW(gPath.c_str(), rf2.c_str(), FALSE);
        SetTime(rf2, -120);
        AddUser("c");
        printf("      after the writes: %s older %d, %s newer %d, directory %d\n", "rf1", Exists(rf1), "rf2", Exists(rf2), Exists(rfd));
        Check(!Exists(rf1), "an ~RF file older than the store read before the write is removed");
        Check(Exists(rf2), "an ~RF file newer than that store is kept");
        Check(Exists(rfd), "a directory of that name is never removed");
        RemoveDirectoryW(rfd.c_str());
    }

    printf("S9 (R3-7): the refused warning for an entry with a path (credential.useHttpPath)\n");
    {
        CleanDir();
        std::wstring err;
        GcCredStoreUpdate(
            [&](std::vector<CSalGitCredRecord>& rs)
            {
                CSalGitCredRecord r;
                r.Protocol = "https", r.Host = "example.com", r.Path = "org/repo.git", r.User = "bob", r.Secret = "pw", r.Refused = true;
                SalGitCredPush(rs, r);
                return true;
            },
            &err);
        CSalGitCredFields f;
        f.Protocol = "https", f.Host = "example.com", f.User = "bob";
        bool refused = false;
#ifdef G3_AFTER
        f.Path = "org/repo.git"; // (the call site's last.Path)
        std::wstring why;
        CGcStoreState st = GcStoreQuestion(f, &refused, &why);
        printf("      GcStoreQuestion: state %d refused %d\n", (int)st, (int)refused);
#else
        { // HEAD's call site (GcHandleAskpass): the fields without the path
            std::vector<CSalGitCredRecord> recs;
            if (GcCredStoreRead(&recs, &err) == gcsOk)
            {
                int i = GcStoreLookup(recs, f);
                refused = i >= 0 && recs[i].Refused;
            }
            GcWipeRecords(recs);
            printf("      HEAD's lookup: refused %d\n", (int)refused);
        }
#endif
        Check(refused, "the question shows the refused warning");
    }

    printf("S10 (met on the way): the store lookup of a request without a user (host case, default port)\n");
    {
        std::vector<CSalGitCredRecord> recs(2);
        recs[0].Protocol = "https", recs[0].Host = "GitHub.com", recs[0].User = "u", recs[0].Secret = "s";
        recs[1].Protocol = "https", recs[1].Host = "example.com", recs[1].User = "v", recs[1].Secret = "t";
        CSalGitCredFields f;
        f.Protocol = "https", f.Host = "GitHub.com";
        int a = GcStoreLookup(recs, f);
        f.Host = "example.com:443";
        int c = GcStoreLookup(recs, f);
        printf("      GitHub.com -> %d ; example.com:443 -> %d\n", a, c);
        Check(a == 0, "a request for GitHub.com finds the GitHub.com entry (Git keeps the host's case)");
        Check(c == 1, "a request for example.com:443 finds the example.com entry (R3-1's default port)");
        GcWipeRecords(recs);
    }

    printf("S11 (R2-5): the store's state at question time\n");
    {
        CleanDir();
        WriteForeign(gPath);
        bool unreadable = false;
#ifdef G3_AFTER
        CSalGitCredFields f;
        f.Protocol = "https", f.Host = "example.com", f.User = "bob";
        bool refused = false;
        std::wstring why;
        unreadable = GcStoreQuestion(f, &refused, &why) == gcsUnreadable && !why.empty();
        wprintf(L"      GcStoreQuestion: unreadable %d (%s)\n", unreadable, why.c_str());
#else
        printf("      HEAD: the question reads the store only for the refused mark; an unreadable store is not told apart\n");
#endif
        Check(unreadable, "the question knows the store is unreadable (no Remember box)");
    }

    // ---- R2-2: the portable store per account and computer, the one-time adoption
    printf("A  (R2-2) portable edition: the store's name and the one-time adoption of the SID-only file\n");
    {
        std::wstring sid = OwnSidText();
        std::wstring oldName = L"credentials-" + sid + L".dat";
        auto row = [&](const wchar_t* name) -> std::wstring
        {
            std::wstring d = root + L"\\" + name;
            CreateDirectoryW(d.c_str(), NULL);
            std::wstring g = d + L"\\Git Client";
            CreateDirectoryW(g.c_str(), NULL);
            std::wstring save = gDir;
            gDir = g;
            CleanDir();
            gDir = save;
            return d;
        };
        auto field = [](const std::string& out, const char* key) -> std::string
        {
            size_t p = out.find(std::string(key) + "=");
            if (p == std::string::npos)
                return std::string();
            p += strlen(key) + 1;
            size_t e = out.find_first_of("\r\n", p);
            return out.substr(p, e == std::string::npos ? std::string::npos : e - p);
        };
        std::wstring sid8 = sid;
        std::string sidU = GcU8(sid);

        // A1 the old file decrypts here: adopted once
        {
            std::wstring d = row(L"a1");
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}, {L"H_NOGUID", L"1"}});
            std::wstring oldP = d + L"\\Git Client\\" + oldName;
            bool oldThere = Exists(oldP);
            std::string out = Child(L"adopt \"" + d + L"\" show", {{L"H_PORTABLE", L"1"}});
            std::string p = field(out, "path"), u = field(out, "users");
            printf("      A1 old made %d; then: path=%s users=%s; old still there %d\n", oldThere, p.c_str(), u.c_str(), Exists(oldP));
            Check(p.size() == ("credentials-" + sidU + "-0123456789abcdef.dat").size() && p.compare(0, 12 + sidU.size() + 1, "credentials-" + sidU + "-") == 0,
                  "A1 the store's name carries the computer part");
            Check(u == "ok:old," && !Exists(oldP), "A1 the SID-only file that decrypts here is adopted (moved)");
            std::string out2 = Child(L"adopt \"" + d + L"\" show", {{L"H_PORTABLE", L"1"}});
            Check(field(out2, "users") == "ok:old,", "A1 the next start reads the adopted store");
        }
        // A2 the old file does not decrypt here (another computer's): never moved, renamed or deleted
        {
            std::wstring d = row(L"a2");
            std::wstring oldP = d + L"\\Git Client\\" + oldName;
            WriteForeign(oldP);
            std::string before = ReadAll(oldP);
            std::string out = Child(L"adopt \"" + d + L"\" show", {{L"H_PORTABLE", L"1"}});
            std::string p = field(out, "path"), u = field(out, "users");
            printf("      A2 path=%s users=%s; old unchanged %d\n", p.c_str(), u.c_str(), ReadAll(oldP) == before);
            Check(ReadAll(oldP) == before && Exists(oldP), "A2 the old file is untouched");
            Check(u == "missing:", "A2 this computer starts its own store (the old one is not read as its)");
        }
        // A3 the new file exists: the old one is untouched
        {
            std::wstring d = row(L"a3");
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}});                      // this computer's store first
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}, {L"H_NOGUID", L"1"}}); // then a SID-only file
            std::wstring oldP = d + L"\\Git Client\\" + oldName;
            std::string oldBytes = ReadAll(oldP);
            std::string out = Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}}); // a start and a write
            printf("      A3 users=%s; old unchanged %d\n", field(out, "users").c_str(), Exists(oldP) && ReadAll(oldP) == oldBytes);
            // (before the fix every run uses the SID-only name: the "old" file is the store itself)
            Check(!oldBytes.empty() && Exists(oldP) && ReadAll(oldP) == oldBytes, "A3 the old file is untouched when the new one exists");
            Check(field(out, "users") == "ok:old,old,", "A3 this computer's store is the one used");
        }
        // A4 MachineGuid missing: the SID-only name
        {
            std::wstring d = row(L"a4");
            std::string out = Child(L"adopt \"" + d + L"\" show", {{L"H_PORTABLE", L"1"}, {L"H_NOGUID", L"1"}});
            printf("      A4 path=%s\n", field(out, "path").c_str());
            Check(field(out, "path") == GcU8(oldName), "A4 no MachineGuid: the SID-only name");
        }
        // A5 the old store is missing, its left copy decrypts: recovered under its lock, then adopted
        {
            std::wstring d = row(L"a5");
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}, {L"H_NOGUID", L"1"}});
            std::wstring oldP = d + L"\\Git Client\\" + oldName;
            MoveFileExW(oldP.c_str(), (oldP + L".new-00000000000000a5").c_str(), 0);
            std::string out = Child(L"adopt \"" + d + L"\" show", {{L"H_PORTABLE", L"1"}});
            printf("      A5 users=%s; old there %d, its copy there %d\n", field(out, "users").c_str(), Exists(oldP), Exists(oldP + L".new-00000000000000a5"));
            Check(field(out, "users") == "ok:old,", "A5 the old store's left copy is recovered and adopted");
        }
        // A6 another computer (another MachineGuid) of the same account: another file
        {
            std::wstring d = row(L"a6");
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}});
            std::string mine = field(Child(L"adopt \"" + d + L"\" show", {{L"H_PORTABLE", L"1"}}), "path");
            std::string out = Child(L"adopt \"" + d + L"\" show", {{L"H_PORTABLE", L"1"}, {L"H_GUID", L"00000000-1111-2222-3333-444444444444"}});
            printf("      A6 this computer %s, another %s (users there %s)\n", mine.c_str(), field(out, "path").c_str(), field(out, "users").c_str());
            Check(field(out, "path") != mine, "A6 another computer of the same account uses another file");
        }
        // A7 (review round 1, V1-2) the old file is held by another program at the first use of the
        // store; a later write: the old passwords are adopted first, never hidden by a new file
        {
            std::wstring d = row(L"a7");
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}, {L"H_NOGUID", L"1"}});
            std::string out = Child(L"adopt \"" + d + L"\" transient", {{L"H_PORTABLE", L"1"}});
            printf("      A7 held=%s first=%s added=%s users=%s old-left=%s\n", field(out, "held").c_str(), field(out, "first").c_str(),
                   field(out, "added").c_str(), field(out, "users").c_str(), field(out, "old-left").c_str());
            Check(field(out, "held") == "1" && field(out, "first").compare(0, 7, "missing") != 0,
                  "A7 while the old file cannot be read the store is not reported empty");
            Check(field(out, "users") == "ok:old,new," && field(out, "old-left") == "0",
                  "A7 the later write adopts the old passwords first (none hidden by a new file)");
        }
        // A8 (review round 1, N5) the old store's left copies: after the adoption a readable copy older
        // than the adopted store is removed (an older Tandem Commander would bring its state back); a
        // copy that cannot be read here (another computer's) stays
        {
            std::wstring d = row(L"a8");
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}, {L"H_NOGUID", L"1"}});
            std::wstring oldP = d + L"\\Git Client\\" + oldName;
            std::wstring stale = oldP + L".new-00000000000000a8", foreign = oldP + L".new-00000000000000f8";
            CopyFileW(oldP.c_str(), stale.c_str(), TRUE);
            SetTime(stale, 3600);
            WriteForeign(foreign);
            SetTime(foreign, 3600);
            std::string out = Child(L"adopt \"" + d + L"\" show", {{L"H_PORTABLE", L"1"}});
            printf("      A8 users=%s; old there %d, its readable older copy there %d, the foreign copy there %d\n",
                   field(out, "users").c_str(), Exists(oldP), Exists(stale), Exists(foreign));
            Check(field(out, "users") == "ok:old," && !Exists(oldP), "A8 adopted");
            Check(!Exists(stale), "A8 the old store's superseded readable copy is removed after the adoption");
            Check(Exists(foreign), "A8 a copy that cannot be read here is kept");
        }
        // A9 (review round 2, V2-2) the old store's lock file refuses without being held (a read-only file
        // left behind): the store is not reported empty, nothing is written over the old passwords; once
        // the lock file is gone the old store is adopted
        {
            std::wstring d = row(L"a9");
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}, {L"H_NOGUID", L"1"}});
            std::string out = Child(L"adopt \"" + d + L"\" stalelock", {{L"H_PORTABLE", L"1"}});
            printf("      A9 lock made %s; first=%s (names the lock file %s) added=%s new made=%s; lock removed: users=%s old-left=%s\n",
                   field(out, "lockmade").c_str(), field(out, "first").c_str(), field(out, "why-names-lock").c_str(), field(out, "added").c_str(),
                   field(out, "new-made").c_str(), field(out, "users-after").c_str(), field(out, "old-left").c_str());
            Check(field(out, "lockmade") == "1" && field(out, "first") == "UNREADABLE" && field(out, "why-names-lock") == "1",
                  "A9 the old store's refused lock: the store is unreadable, the reason names the lock file");
            Check(field(out, "added") == "0" && field(out, "new-made") == "0", "A9 nothing is written while the old store waits");
            Check(field(out, "users-after") == "ok:old," && field(out, "old-left") == "0", "A9 the lock file removed: the old store is adopted");
        }
        // A10 (review round 2, V2-3) the folder refuses new files (write-protected media): the new store is
        // missing, the old SID-only store is read in its place; nothing is written
        {
            std::wstring d = row(L"a10");
            Child(L"adopt \"" + d + L"\" mkold", {{L"H_PORTABLE", L"1"}, {L"H_NOGUID", L"1"}});
            std::string out = Child(L"adopt \"" + d + L"\" rofolder", {{L"H_PORTABLE", L"1"}});
            printf("      A10 refuses=%s first=%s added=%s new made=%s old unchanged=%s\n", field(out, "refuses").c_str(), field(out, "first").c_str(),
                   field(out, "added").c_str(), field(out, "new-made").c_str(), field(out, "old-unchanged").c_str());
            Check(field(out, "refuses") == "1" && field(out, "first") == "ok:old,", "A10 a read-only folder: the old store's passwords are read");
            Check(field(out, "added") == "0" && field(out, "new-made") == "0" && field(out, "old-unchanged") == "1",
                  "A10 nothing is written on read-only media");
        }
    }

    CleanDir();
    printf("\n%d FAIL\n", gFail);
    return gFail;
}

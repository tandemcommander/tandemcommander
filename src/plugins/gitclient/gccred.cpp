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
    {
        GcWipe(r.Secret);
        for (std::string& x : r.Extra)
            GcWipe(x);
    }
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
// the store file - security round 1, F2 / F11), with the system ACL 'sacl' ("S:...", or none); NULL when
// it cannot be built
static PSECURITY_DESCRIPTOR GcOwnerOnlySd(const WCHAR* access, const std::wstring& sacl = std::wstring())
{
    const std::vector<BYTE>& sid = GcOwnSid();
    if (sid.empty())
        return NULL;
    LPWSTR sidText = NULL;
    if (!ConvertSidToStringSidW((PSID)sid.data(), &sidText))
        return NULL;
    std::wstring sddl = std::wstring(L"D:P(A;;") + access + L";;;" + sidText + L")" + sacl;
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
        d |= (unsigned char)((unsigned char)a[i] ^ (unsigned char)b[i]); // (a char above 0x7f is negative: /RTCc)
    return d == 0;
}

// ---------------------------------------------------------------------------
// the store (contracts/credential-store.md)

static const char GcStoreHeader[] = "TCGITCRED 1\r\n";
static const WCHAR GcStoreEntropyText[] = L"Tandem Commander Git Client credentials 1";

// the computer's MachineGuid, read only ("" when it is missing): the portable store's computer part
// (458, R2-2, decisions Q3 - the 64-bit view whatever the process)
static std::string GcMachineGuid()
{
    std::string r;
    HKEY k = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS)
        return r;
    WCHAR buf[128];
    DWORD type = 0, cb = sizeof(buf) - sizeof(WCHAR);
    if (RegQueryValueExW(k, L"MachineGuid", NULL, &type, (BYTE*)buf, &cb) == ERROR_SUCCESS && type == REG_SZ && cb >= sizeof(WCHAR))
    {
        buf[cb / sizeof(WCHAR)] = 0;
        r = GcU8(std::wstring(buf));
    }
    RegCloseKey(k);
    return r;
}

static bool GcSha256(const std::string& data, unsigned char out[32])
{
    BCRYPT_ALG_HANDLE alg = NULL;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) != 0)
        return false;
    NTSTATUS st = BCryptHash(alg, NULL, 0, (PUCHAR)data.data(), (ULONG)data.size(), out, 32);
    BCryptCloseAlgorithmProvider(alg, 0);
    return st == 0;
}

// 458 review round 1 (V1-2): the portable store's adoption of 457's file is tried at every read and
// update of the store while it is not settled (GcPortableAdoptPending) - it was tried once, at the first
// GcCredStorePath: an old file held for a moment by another program (a scanner) was never adopted, and the
// first write then created the new file over it, hiding the old passwords for good
static std::wstring GcAdoptOldPath;            // (set once under GcCredStorePath's lock)
static std::atomic<bool> GcAdoptSettled{true}; // (false while an adoption may still be owed)

std::wstring GcCredStorePath()
{
    static SRWLOCK lock = SRWLOCK_INIT;
    static std::wstring path;
    AcquireSRWLockExclusive(&lock);
    if (path.empty())
    {
        WCHAR base[4096];
        // (no SalamanderGeneral: only the Debug test seam of 458 loads the plug-in without the program)
        if (SalamanderGeneral != NULL && SalamanderGeneral->GetUserDataFolderW(SALUSERDATA_LOCAL, base, _countof(base)))
        {
            std::wstring dir = std::wstring(base) + L"\\Git Client";
            CreateDirectoryW(GcExact(dir).c_str(), NULL);
            // the portable edition's folder may be used by several Windows accounts (a USB drive, a
            // shared folder): each account gets a file of its own - another account's file is
            // readable by nobody else and could not even be set aside (review 457, packaging P2) -
            // and each computer too: DPAPI's key is per computer, and an account of a domain has
            // the same SID on every computer (458, R2-2)
            std::wstring name = L"credentials.dat", oldName;
            if (SalamanderGeneral->IsPortableEdition())
            {
                const std::vector<BYTE>& sid = GcOwnSid();
                LPWSTR sidText = NULL;
                name.clear(); // (no account to name: no store rather than a shared one)
                if (!sid.empty() && ConvertSidToStringSidW((PSID)sid.data(), &sidText))
                {
                    std::string sidU8 = GcU8(std::wstring(sidText));
                    LocalFree(sidText);
                    std::string in = SalGitPortableStoreHashInput(GcMachineGuid(), sidU8);
                    unsigned char digest[32];
                    bool hashed = !in.empty() && GcSha256(in, digest);
                    name = GcW(SalGitPortableStoreName(sidU8, hashed ? digest : nullptr, sizeof(digest)));
                    oldName = GcW(SalGitPortableStoreName(sidU8, nullptr, 0)); // 457's name
                    SecureZeroMemory(digest, sizeof(digest));
                }
            }
            if (!name.empty())
            {
                path = dir + L"\\" + name;
                if (!oldName.empty() && oldName != name)
                {
                    GcAdoptOldPath = dir + L"\\" + oldName; // (adopted by the first read or update)
                    GcAdoptSettled = false;
                }
            }
        }
    }
    std::wstring r = path;
    ReleaseSRWLockExclusive(&lock);
    return r;
}

// the NTSTATUS behind the thread's last Win32 error (ntdll's RtlGetLastNtStatus; 0 when it is
// missing): STATUS_DELETE_PENDING tells a file being deleted by its last holder from a folder that
// refuses the create - both are ERROR_ACCESS_DENIED (refute-first round 5, S1 / N1)
static LONG GcLastNtStatus()
{
    typedef LONG(NTAPI * FRtlGetLastNtStatus)();
    static FRtlGetLastNtStatus f = (FRtlGetLastNtStatus)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetLastNtStatus");
    return f != NULL ? f() : 0;
}

// the lock around a read - change - write: "<store>.lock" opened without sharing and deleted when
// closed. A file, not a named kernel object: every session of the account and every copy using
// this store file share it, and no other account can take it first (security round 2, S2-7 and
// review 457 #14 - the former "Local\" mutex was per session and could be created by anybody)
class CGcStoreLock
{
public:
    explicit CGcStoreLock(const std::wstring& storePath)
    {
        std::wstring lp = storePath + L".lock";
        LockPath = lp;
        DWORD t0 = GetTickCount();
        DWORD tGone = 0; // (fallback without the status: when an unbroken run of "access denied" with no
                         // lock file began; 0 - not in one)
        for (;;)
        {
            // (a link is opened as itself: a link someone placed there is never followed - its
            // target is never deleted at the close; security round 3, R3-5)
            File = CreateFileW(GcExact(lp).c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL, OPEN_ALWAYS,
                               FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
            if (File != INVALID_HANDLE_VALUE)
            {
                BY_HANDLE_FILE_INFORMATION bi;
                if (GetFileInformationByHandle(File, &bi) &&
                    (bi.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) == 0)
                {
                    Held = true;
                    break;
                }
                CloseHandle(File); // (removes the link itself)
                File = INVALID_HANDLE_VALUE;
                Error = ERROR_ACCESS_DENIED;
                break;
            }
            DWORD e = GetLastError();
            LONG ns = e == ERROR_ACCESS_DENIED ? GcLastNtStatus() : 0;
            Error = e;
            // in use, or being deleted by its last holder: wait; anything else fails at once - also
            // "access denied" while no lock file exists: the folder refuses (read-only media), and
            // waiting 10 s at every helper call would only delay the answer (refute-first N3); a
            // directory or link of that name is never a holder (CreateFileW refuses a directory
            // before the check above: refute-first round 3, N1). The last holder's file being
            // deleted refuses the open with STATUS_DELETE_PENDING: waited for like a holder; any
            // other refusal with no lock file there is the folder's (read-only media): it fails at
            // once (refute-first rounds 4 and 5, S1 / N1 - the attribute call usually found the
            // file already gone, and a time window from the first such answer failed a waiter that
            // met a second deleting holder later). Without the status (no ntdll export): an
            // unbroken 300 ms of such answers fails. 458 (R2-4): with the status known, a lock file
            // that exists but refuses this account (another account's in a shared portable folder,
            // a read-only file left behind) is nobody's lock either - it never ends by waiting: it
            // fails at once with the system's reason (it waited 10 s at every call)
            const LONG statusDeletePending = (LONG)0xC0000056L;
            bool busy = e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION;
            bool gone = false;
            if (e == ERROR_ACCESS_DENIED)
            {
                DWORD at = GetFileAttributesW(GcExact(lp).c_str());
                if (ns != 0)
                    busy = ns == statusDeletePending;
                else if (at != INVALID_FILE_ATTRIBUTES)
                    busy = (at & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0;
                else if (ns == 0)
                {
                    gone = true;
                    DWORD now = GetTickCount();
                    if (tGone == 0)
                        tGone = now != 0 ? now : 1;
                    busy = now - tGone < 300;
                }
            }
            if (!gone)
                tGone = 0;
            if (!busy)
                break;
            if (GetTickCount() - t0 >= 10000)
            {
                Busy = true;
                break;
            }
            Sleep(15);
        }
    }
    ~CGcStoreLock()
    {
        if (File != INVALID_HANDLE_VALUE)
            CloseHandle(File);
    }
    // the reason for a caller's message: another copy holds it, or the system's own error
    std::wstring Why() const;
    bool Held = false;
    bool Busy = false; // another session held it for 10 s
    DWORD Error = 0;
    std::wstring LockPath;

private:
    HANDLE File = INVALID_HANDLE_VALUE;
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

// (the system's reason names the lock file: a file left there must be found to be removed - 458, R2-4)
std::wstring CGcStoreLock::Why() const
{
    return Busy ? GcStr(IDS_CS_ERR_LOCK) : GcSysError(Error != 0 ? Error : ERROR_ACCESS_DENIED) + L" (" + LockPath + L")";
}

static CGcStoreState GcStoreReadFile(const std::wstring& path, std::vector<CSalGitCredRecord>* recs, std::wstring* error,
                                     bool* damaged, DWORD* openError);

// the copies an interrupted write left beside the store ("<store>.new-<hex>"), newest first: plain
// files owned by this account (or by the Administrators group - an elevated copy of the program),
// never a link (security round 3, R3-5)
static std::vector<std::pair<FILETIME, std::wstring>> GcStoreLeftCopies(const std::wstring& path)
{
    std::vector<std::pair<FILETIME, std::wstring>> r;
    WIN32_FIND_DATAW fd;
    std::wstring dir = path.substr(0, path.find_last_of(L'\\') + 1);
    HANDLE f = FindFirstFileW(GcExact(path + L".new-*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return r;
    do
        if (!(fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            r.push_back({fd.ftLastWriteTime, dir + fd.cFileName});
    while (FindNextFileW(f, &fd));
    FindClose(f);
    std::sort(r.begin(), r.end(), [](const std::pair<FILETIME, std::wstring>& a, const std::pair<FILETIME, std::wstring>& b)
              { return CompareFileTime(&a.first, &b.first) > 0; });
    return r;
}

static bool GcOwnedHere(const std::wstring& file)
{
    // 458 (R2-1): a volume that keeps no permissions (FAT, exFAT, CDFS) answers a stand-in descriptor
    // whose owner is Everyone, so no copy was ever recovered there and the next writes deleted it:
    // there is nothing to tell - DPAPI decides (only a copy this account can decrypt is taken)
    {
        DWORD flags = 0;
        BOOL got = FALSE;
        HANDLE h = CreateFileW(GcExact(file).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                               OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (h != INVALID_HANDLE_VALUE)
        {
            got = GetVolumeInformationByHandleW(h, NULL, 0, NULL, NULL, &flags, NULL, 0);
            CloseHandle(h);
        }
        else
        {
            std::wstring exact = GcExact(file);
            std::vector<WCHAR> root(exact.size() + 2);
            if (GetVolumePathNameW(GcExact(file).c_str(), root.data(), (DWORD)root.size()))
                // plain path: the root Windows gave for the exact path
                got = GetVolumeInformationW(root.data(), NULL, 0, NULL, NULL, &flags, NULL, 0);
        }
        if (got && (flags & FILE_PERSISTENT_ACLS) == 0)
            return true;
    }
    PSID owner = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    if (GetNamedSecurityInfoW(GcExact(file).c_str(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, NULL, NULL, NULL, &sd) != ERROR_SUCCESS)
        return true; // (a file system without owners - FAT: nothing to tell; DPAPI still decides)
    bool ok = false;
    const std::vector<BYTE>& own = GcOwnSid();
    if (owner != NULL && IsValidSid(owner))
    {
        BYTE admins[SECURITY_MAX_SID_SIZE];
        DWORD n = sizeof(admins);
        ok = (!own.empty() && EqualSid(owner, (PSID)own.data())) ||
             (CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, admins, &n) && EqualSid(owner, admins));
    }
    LocalFree(sd);
    return ok;
}

// a write left its content in a copy (srrLeftAtTemp, review 457 #17; or it ended between writing
// the copy and replacing the store): every write holds the lock and writes the whole store, so a
// copy newer than the store ('storeTime'; NULL - the store is missing) is the newest content. The
// newest such copy this account can decrypt and read becomes the store. Its move failing is an
// unreadable store, never a missing one - a new store would hide the copy and a later write could
// remove it (refute-first M1); a newer copy left beside the store was otherwise kept by the next
// write and deleted by the one after it, its content never in the store (refute-first round 3 S1).
// Copies none of which can be read leave the store as it is (they are kept: nothing deletes a copy
// newer than the store). Returns gcsMissing when no copy became the store
static CGcStoreState GcStoreRecoverLocked(const std::wstring& path, std::wstring* error, const FILETIME* storeTime)
{
    for (const auto& c : GcStoreLeftCopies(path))
    {
        // (a copy as new as the store counts: FAT keeps times in 2 s steps - refute-first round 4,
        // N2; every read takes such a copy before any write, so none is ever superseded by one)
        if (storeTime != nullptr && CompareFileTime(&c.first, storeTime) < 0)
            break; // (newest first: the rest are older than the store)
        if (!GcOwnedHere(c.second))
            continue;
        std::vector<CSalGitCredRecord> probe;
        std::wstring why;
        bool damaged = false;
        DWORD openError = 0;
        CGcStoreState st = GcStoreReadFile(c.second, &probe, &why, &damaged, &openError);
        GcWipeRecords(probe);
        if (st != gcsOk)
        {
            if (damaged)
                continue;                           // (not this account's, or damaged: the next older one)
            *error = why + L" (" + c.second + L")"; // (in use: it may be the newest content)
            return gcsUnreadable;
        }
        if (storeTime == nullptr)
        {
            if (!MoveFileExW(GcExact(c.second).c_str(), GcExact(path).c_str(), 0)) // (never replaces)
            {
                *error = GcSysError(GetLastError()) + L" (" + c.second + L")";
                return gcsUnreadable;
            }
            return gcsOk;
        }
        // (the older store is replaced as a write replaces it - only a store that reads: one the
        // plug-in cannot read is kept as it is, and the copy is taken once Start a New Store set it
        // aside (refute-first round 4, N1); left at the copy - a scanner holding it - the store is
        // unreadable for now and the next read tries again)
        {
            std::vector<CSalGitCredRecord> cur;
            std::wstring curWhy;
            DWORD curOpen = 0;
            CGcStoreState cs = GcStoreReadFile(path, &cur, &curWhy, nullptr, &curOpen);
            GcWipeRecords(cur);
            if (cs != gcsOk)
                return gcsMissing; // (the read that follows reports the store's own state)
        }
        DWORD err = 0;
        CSalReplaceResult rr = SalReplaceWithTempW(GcExact(path).c_str(), GcExact(c.second).c_str(), TRUE, FALSE, &err);
        if (rr != srrDone)
        {
            *error = GcSysError(err != 0 ? err : ERROR_ACCESS_DENIED) + L" (" + c.second + L")";
            return gcsUnreadable;
        }
        return gcsOk;
    }
    return gcsMissing;
}

// '*damaged' (optional): TRUE when the file was read but is not a store this version can use (too
// large, another format, not decryptable) - FALSE for a failure to open or read it (in use, no
// access), which may pass
static CGcStoreState GcStoreReadLocked(const std::wstring& path, std::vector<CSalGitCredRecord>* recs, std::wstring* error,
                                       bool* damaged = nullptr, bool recover = true)
{
    DWORD openError = 0;
    if (recover)
    {
        // a copy newer than the store (or any, while the store is missing) is taken first
        WIN32_FILE_ATTRIBUTE_DATA a;
        bool exists = GetFileAttributesExW(GcExact(path).c_str(), GetFileExInfoStandard, &a) != FALSE;
        DWORD ae = exists ? 0 : GetLastError();
        if (exists || ae == ERROR_FILE_NOT_FOUND)
        {
            CGcStoreState rs = GcStoreRecoverLocked(path, error, exists ? &a.ftLastWriteTime : nullptr);
            if (rs == gcsUnreadable)
            {
                recs->clear();
                if (damaged != nullptr)
                    *damaged = false; // (not the store's own damage: it is never set aside for this)
                return gcsUnreadable;
            }
        }
    }
    return GcStoreReadFile(path, recs, error, damaged, &openError);
}

static CGcStoreState GcStoreReadFile(const std::wstring& path, std::vector<CSalGitCredRecord>* recs, std::wstring* error,
                                     bool* damaged, DWORD* openError)
{
    recs->clear();
    if (damaged != nullptr)
        *damaged = false;
    *openError = 0;
    HANDLE h = CreateFileW(GcExact(path).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        DWORD e = GetLastError();
        *openError = e;
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
            return gcsMissing;
        *error = GcSysError(e);
        return gcsUnreadable;
    }
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size) || size.QuadPart < 0 || !SalGitCredStoreSizeOk((unsigned long long)size.QuadPart))
    {
        CloseHandle(h);
        *error = GcStr(IDS_CS_ERR_TOOBIG);
        if (damaged != nullptr)
            *damaged = true;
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
        if (damaged != nullptr)
            *damaged = true;
        return gcsUnreadable;
    }
    DATA_BLOB in = {(DWORD)(data.size() - hl), (BYTE*)&data[hl]}, out = {0, NULL};
    DATA_BLOB ent = {(DWORD)(sizeof(GcStoreEntropyText) - sizeof(WCHAR)), (BYTE*)GcStoreEntropyText};
    if (!CryptUnprotectData(&in, NULL, &ent, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out))
    {
        *error = GcStr(IDS_CS_ERR_DECRYPT);
        if (damaged != nullptr)
            *damaged = true;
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
        if (damaged != nullptr)
            *damaged = true;
        return gcsUnreadable;
    }
    return gcsOk;
}

// ReplaceFileW moves the replaced store aside as "<store>~RF<hex>.TMP" and deletes it; while another
// program holds it (a scanner) it stays behind, one more after every such write (458, R2-8 b). Such
// a file is a store this write's lock-holding read superseded: after a finished write, a plain file
// of that name no newer than the store the write read ('storeTime' - the file ReplaceFileW set aside
// keeps that very time) is removed; a newer one, a folder or a link is never touched
static void GcStoreRemoveReplaceLeftovers(const std::wstring& path, const FILETIME& storeTime)
{
    size_t slash = path.find_last_of(L'\\');
    std::wstring dir = path.substr(0, slash + 1), prefix = path.substr(slash + 1) + L"~RF";
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(GcExact(path + L"~RF*.TMP").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return;
    do
    {
        std::wstring n = fd.cFileName;
        // (the long name itself: a pattern also matches short names)
        bool named = n.size() > prefix.size() + 4 && CompareStringOrdinal(n.c_str(), (int)prefix.size(), prefix.c_str(), (int)prefix.size(), TRUE) == CSTR_EQUAL &&
                     CompareStringOrdinal(n.c_str() + n.size() - 4, 4, L".TMP", 4, TRUE) == CSTR_EQUAL;
        if (named && !(fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
            CompareFileTime(&fd.ftLastWriteTime, &storeTime) <= 0)
            DeleteFileW(GcExact(dir + n).c_str());
    } while (FindNextFileW(f, &fd));
    FindClose(f);
}

static bool GcStoreWriteLocked(const std::wstring& path, const std::vector<CSalGitCredRecord>& recs, std::wstring* error)
{
    // a record the format cannot carry is never written: the whole file would stop being readable
    // (security round 2, S2-1 - a line break in a host)
    for (const CSalGitCredRecord& r : recs)
        if (!SalGitCredRecordOk(r))
        {
            *error = GcStr(IDS_CS_ERR_BADENTRY);
            return false;
        }
    std::string plain = SalGitCredSerialize(recs);
    // 458 (R2-7): a store the read would refuse as too large is never written - it would be lost to
    // every later read (checked on the plain text first, then on the file's content)
    if (!SalGitCredStoreSizeOk(plain.size() + sizeof(GcStoreHeader) - 1))
    {
        GcWipe(plain);
        *error = GcStr(IDS_CS_ERR_TOOBIG);
        return false;
    }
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
    if (!SalGitCredStoreSizeOk(data.size()))
    {
        *error = GcStr(IDS_CS_ERR_TOOBIG);
        return false;
    }

    // F11: the current user only (where the file system keeps permissions; FAT keeps none) - from
    // its creation: nobody else can open it in the moment before its content is in (security
    // round 2, S2-7); a descriptor that cannot be built fails the write
    DWORD err = 0;
    unsigned char rnd[8];
    PSECURITY_DESCRIPTOR sd = GcOwnerOnlySd(L"FA");
    if (sd == NULL || !SalGenRandom(rnd, sizeof(rnd)))
    {
        err = GetLastError();
        if (sd != NULL)
            LocalFree(sd);
        *error = GcSysError(err != 0 ? err : ERROR_ACCESS_DENIED);
        return false;
    }
    std::wstring temp = path + L".new-" + GcW(SalGitHex(rnd, sizeof(rnd)));
    SECURITY_ATTRIBUTES sa = {sizeof(sa), sd, FALSE};
    HANDLE h = CreateFileW(GcExact(temp).c_str(), GENERIC_WRITE, 0, &sa, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    err = GetLastError();
    LocalFree(sd);
    if (h == INVALID_HANDLE_VALUE)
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
        DeleteFileW(GcExact(temp).c_str());
        *error = GcSysError(err);
        return false;
    }
    // the store as it was read (under the lock): copies older than it are superseded
    WIN32_FILE_ATTRIBUTE_DATA before;
    BOOL existed = GetFileAttributesExW(GcExact(path).c_str(), GetFileExInfoStandard, &before);
    CSalReplaceResult rr = SalReplaceWithTempW(GcExact(path).c_str(), GcExact(temp).c_str(), existed, FALSE, &err);
    // the old file is gone and the new content waits in the temporary file: moved into place again
    // (a scanner may hold it for a moment); still there, the next read takes it (GcStoreRecoverLocked)
    for (int i = 0; i < 10 && rr == srrLeftAtTemp; i++)
    {
        Sleep(50);
        if (MoveFileExW(GcExact(temp).c_str(), GcExact(path).c_str(), 0))
            rr = srrDone;
    }
    // 458 (R2-8 a): a replace another program refused for a moment (a scanner holding the store) is
    // tried again the same way
    for (int i = 0; i < 10 && rr == srrFailedKept && !SalPathIsGoneW(GcExact(temp).c_str()); i++)
    {
        Sleep(50);
        rr = SalReplaceWithTempW(GcExact(path).c_str(), GcExact(temp).c_str(), existed, FALSE, &err);
    }
    // 458 (R2-8 a): ReplaceFileW can put the new content in place and still fail - the replaced
    // store it set aside ("~RF....TMP") was held by another program and could not be deleted
    // (measured: probe/store458 stress458.ps1, 7 updates reported failed were in the store). A
    // failure whose temporary file is gone while the store holds exactly what was written (this
    // write holds the lock: nobody else writes it) is a finished write
    if (rr == srrFailedKept && GetFileAttributesW(GcExact(temp).c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND)
    {
        HANDLE h = CreateFileW(GcExact(path).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE)
        {
            LARGE_INTEGER size;
            if (GetFileSizeEx(h, &size) && size.QuadPart == (LONGLONG)data.size())
            {
                std::string now(data.size(), '\0');
                DWORD got = 0;
                if ((now.empty() || ReadFile(h, &now[0], (DWORD)now.size(), &got, NULL)) && got == now.size() && now == data)
                    rr = srrDone;
            }
            CloseHandle(h);
        }
    }
    // a failed write's copy is removed - one that cannot be (held by another program) is newer than
    // the store and readable: the next read takes it like a copy a replace left (458, R2-8 a - its
    // content came into the store after the write was reported failed)
    if (rr == srrFailedKept)
    {
        bool gone = DeleteFileW(GcExact(temp).c_str()) || SalPathIsGoneW(GcExact(temp).c_str());
        for (int i = 0; i < 10 && !gone; i++)
        {
            Sleep(50);
            gone = DeleteFileW(GcExact(temp).c_str()) || SalPathIsGoneW(GcExact(temp).c_str());
        }
        if (!gone)
            rr = srrLeftAtTemp;
    }
    bool landed = rr == srrDone;
    // 458 (R2-8 a): left at the copy, the content is written all the same - the next read takes the
    // copy (the newest one this account can read, GcStoreRecoverLocked); reporting a failure made the
    // caller tell the user a password was not kept that was
    bool done = landed || rr == srrLeftAtTemp;
    if (landed && existed)
    {
        // a copy an interrupted write left that is older than the store this write read holds an
        // earlier state of it: removed. A newer one, or any copy while there was no store, is
        // kept - only a provably superseded copy is deleted (refute-first M1); and only one that
        // reads here: a copy this account cannot decrypt (another computer's key, a later
        // version's format) or cannot open now is no earlier state of this store (458, R2-3)
        for (const auto& c : GcStoreLeftCopies(path))
            if (CompareFileTime(&c.first, &before.ftLastWriteTime) < 0 && c.second != temp)
            {
                std::vector<CSalGitCredRecord> probe;
                std::wstring why;
                bool damaged = false;
                DWORD openError = 0;
                CGcStoreState st = GcStoreReadFile(c.second, &probe, &why, &damaged, &openError);
                GcWipeRecords(probe);
                if (st == gcsOk)
                    DeleteFileW(GcExact(c.second).c_str());
            }
        GcStoreRemoveReplaceLeftovers(path, before.ftLastWriteTime);
    }
    if (!done)
        *error = GcSysError(err);
    return done;
}

// 458 (R2-2, decisions Q3): the portable store of 457 was named by the account alone; this computer's
// store ('path') adopts that file ('oldPath') once - only while its own file is missing (and no write
// of it was left in a copy), and only when the old file, after its own recovery and under its own
// lock, decrypts here. It is moved, never replacing anything; an old file that does not decrypt here
// (another computer's) is never moved, renamed or deleted - that computer still reads it. Locks: the
// new store's, then the old one's (the one order every copy takes).
// Review round 1 (V1-2): gcaSettled - nothing more to do (adopted; the new file exists; no old file;
// the old one cannot be decrypted here); gcaRetry with '*why' - not now (a lock, the old file held by
// another program): the caller neither reads nor writes the new store, which would hide the old one;
// gcaGoOn - a folder that refuses the new store's lock (read-only media: nothing can be written there
// either; the lock-less read then reads the old store in place of the missing new one - review round 2,
// V2-3). The old store's lock refused is always gcaRetry (V2-2).
// N5: after the move the old store's copies an interrupted write left that read here and are older than
// the adopted store are removed (an older Tandem Commander reading the old name would bring an earlier
// state back from one); a copy that cannot be read here is kept
enum CGcAdopt
{
    gcaSettled,
    gcaRetry,
    gcaGoOn,
};

static CGcAdopt GcPortableAdopt(const std::wstring& path, const std::wstring& oldPath, std::wstring* why)
{
    auto missing = [](const std::wstring& p)
    { return GetFileAttributesW(GcExact(p).c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND; };
    if (!missing(path) || (missing(oldPath) && GcStoreLeftCopies(oldPath).empty()))
        return gcaSettled; // (the common case costs two attribute reads)
    CGcStoreLock lock(path);
    if (!lock.Held)
    {
        if (!lock.Busy)
            return gcaGoOn;
        *why = lock.Why();
        return gcaRetry;
    }
    if (!missing(path) || !GcStoreLeftCopies(path).empty())
        return gcaSettled; // (another copy wrote the new store meanwhile)
    CGcStoreLock oldLock(oldPath);
    if (!oldLock.Held)
    {
        // review round 2 (V2-2): the folder took the new store's lock - it is not read-only media; an
        // old store's lock refused without a holder is a lock file left behind (read-only, another
        // account's): not now, with the system's reason naming that file - going on let the next
        // write create the new store over the old passwords for good
        *why = oldLock.Why();
        return gcaRetry;
    }
    std::vector<CSalGitCredRecord> recs;
    bool damaged = false;
    CGcStoreState st = GcStoreReadLocked(oldPath, &recs, why, &damaged);
    GcWipeRecords(recs);
    if (st == gcsMissing)
        return gcaSettled;
    if (st == gcsUnreadable)
        return damaged ? gcaSettled : gcaRetry; // (does not decrypt here: never moved; else not now)
    WIN32_FILE_ATTRIBUTE_DATA a;
    bool timed = GetFileAttributesExW(GcExact(oldPath).c_str(), GetFileExInfoStandard, &a) != FALSE;
    if (!MoveFileExW(GcExact(oldPath).c_str(), GcExact(path).c_str(), 0)) // (never replaces: a store that appeared stays)
    {
        DWORD e = GetLastError();
        if (!missing(path))
            return gcaSettled;
        *why = GcSysError(e);
        return gcaRetry;
    }
    if (timed)
    {
        for (const auto& c : GcStoreLeftCopies(oldPath))
            if (CompareFileTime(&c.first, &a.ftLastWriteTime) < 0)
            {
                std::vector<CSalGitCredRecord> probe;
                std::wstring w;
                bool d = false;
                DWORD openError = 0;
                CGcStoreState cs = GcStoreReadFile(c.second, &probe, &w, &d, &openError);
                GcWipeRecords(probe);
                if (cs == gcsOk)
                    DeleteFileW(GcExact(c.second).c_str());
            }
        GcStoreRemoveReplaceLeftovers(oldPath, a.ftLastWriteTime);
    }
    return gcaSettled;
}

// false with '*error': the store must not be read or written now - the old portable store is still
// owed to it (V1-2). One attempt at a time in this program (the store lock is not re-entrant)
static bool GcPortableAdoptPending(const std::wstring& path, std::wstring* error)
{
    if (GcAdoptSettled)
        return true;
    static std::mutex m;
    std::lock_guard<std::mutex> g(m);
    if (GcAdoptSettled)
        return true;
    std::wstring why;
    CGcAdopt a = GcPortableAdopt(path, GcAdoptOldPath, &why);
    if (a == gcaSettled)
        GcAdoptSettled = true;
    if (a != gcaRetry)
        return true;
    *error = why.empty() ? GcSysError(ERROR_SHARING_VIOLATION) : why;
    return false;
}

CGcStoreState GcCredStoreRead(std::vector<CSalGitCredRecord>* recs, std::wstring* error)
{
    std::wstring path = GcCredStorePath();
    if (path.empty())
    {
        *error = GcStr(IDS_CS_ERR_NOFOLDER);
        return gcsUnreadable;
    }
    if (!GcPortableAdoptPending(path, error))
        return gcsUnreadable; // (never "empty" while the old passwords wait to be adopted - V1-2)
    CGcStoreLock lock(path);
    if (!lock.Held)
    {
        // a folder that refuses the lock (read-only media) can still be read: nothing can write
        // there, so there is nothing to wait for (refute-first N3)
        if (!lock.Busy)
        {
            CGcStoreState st = GcStoreReadLocked(path, recs, error, nullptr, false);
            // review round 2 (V2-3): the portable store of 457 not adopted yet (it cannot be moved
            // here): its passwords are read where they are - as 457 read them; nothing is written. An
            // old file that does not decrypt here is another computer's: this one's store is missing
            if (st == gcsMissing && !GcAdoptSettled && !GcAdoptOldPath.empty())
            {
                std::wstring why;
                bool damaged = false;
                CGcStoreState so = GcStoreReadLocked(GcAdoptOldPath, recs, &why, &damaged, false);
                if (so == gcsOk || (so == gcsUnreadable && !damaged))
                {
                    if (so == gcsUnreadable)
                        *error = why;
                    return so;
                }
                recs->clear();
            }
            return st;
        }
        *error = lock.Why();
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
    if (!GcPortableAdoptPending(path, error))
        return false; // (a write would create the new file over the old passwords - V1-2)
    CGcStoreLock lock(path);
    if (!lock.Held)
    {
        *error = lock.Why();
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
    if (!GcPortableAdoptPending(path, error))
        return false; // (a write would create the new file over the old passwords - V1-2)
    CGcStoreLock lock(path);
    if (!lock.Held)
    {
        *error = lock.Why();
        return false;
    }
    // only a file that is still damaged is set aside: one readable again (or written meanwhile by
    // another copy) stays, and one that cannot be opened now (in use, no access) is refused - the
    // page's "unreadable" may have been a moment's state (review 457 #6)
    {
        std::vector<CSalGitCredRecord> recs;
        std::wstring why;
        bool damaged = false;
        CGcStoreState st = GcStoreReadLocked(path, &recs, &why, &damaged);
        GcWipeRecords(recs);
        if (st != gcsUnreadable)
            return true;
        if (!damaged)
        {
            *error = why;
            return false;
        }
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::wstring aside = path + GcFormat(L".unreadable-%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (!MoveFileExW(GcExact(path).c_str(), GcExact(aside).c_str(), 0)) // never replaces: the file is set aside, not deleted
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
        // (458: the host as SalGitCredFind compares it - Git keeps the address's case, and an entry
        // without a port answers the scheme's default port, R3-1)
        if (SalGitLower(e.Protocol) == SalGitLower(f.Protocol) && SalGitCredHostEqual(f.Protocol, e.Host, f.Host) && e.Path == f.Path)
        {
            if (!e.Refused)
                return (int)i;
            if (refused < 0)
                refused = (int)i;
        }
    }
    return refused;
}

// what the store says for a sign-in question (458): '*refused' - the entry of Git's request (with
// its path - credential.useHttpPath, R3-7) is marked refused; gcsUnreadable with '*why' when the
// store cannot be read now - the question then offers no Remember (R2-5)
static CGcStoreState GcStoreQuestion(const CSalGitCredFields& f, bool* refused, std::wstring* why)
{
    *refused = false;
    std::vector<CSalGitCredRecord> recs;
    CGcStoreState st = GcCredStoreRead(&recs, why);
    if (st == gcsOk)
    {
        int i = GcStoreLookup(recs, f);
        *refused = i >= 0 && recs[(size_t)i].Refused;
    }
    GcWipeRecords(recs);
    return st;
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
    std::string Token;        // 64 hex digits
    HANDLE Job = NULL;        // query and terminate rights; NULL until the process is in it (not admitted before)
    DWORD GitPid = 0;         // 458 (Q5): the run's top-level Git (GcCredAttach) - a refusal never ends it
    CGcClass Class = gccRead; // 458 (Q5): what a refused question does (SalGitRefuseAction)
    bool OwnSsh = false;      // 458 (R5-5): the run uses Git's own ssh (SshAsk: no ssh command of the user)
    bool Background = false, Untrusted = false, StoreMode = false;
    HWND Owner = NULL;
    int TabId = 0;
    std::wstring TabTitle;
    // a Git run to read the repository's configuration (the run's own context)
    std::wstring Dir, SafeDir;
    std::vector<std::wstring> Neutralize;
    std::vector<std::pair<std::wstring, std::wstring>> Env;
    std::vector<std::string> ArgUrls; // URLs on the run's command line (a clone)

    std::string PipeName; // 458 (R1-3): the channel's name when the session began (a restart names a new one)

    SRWLOCK Lock = SRWLOCK_INIT;
    CONDITION_VARIABLE Computed = CONDITION_VARIABLE_INIT; // 458 (R8-8 a): AllowedBusy / AliasesBusy ended
    bool AllowedReady = false, AllowedBusy = false;
    std::vector<std::string> Allowed; // "scheme://host[:port]" of the run (F4)
    std::vector<std::string> SshHosts;
    bool AliasesReady = false, AliasesBusy = false;
    std::vector<std::string> AliasHosts; // 458 (R5-5): the hosts ssh_config aliases of SshHosts name
    // the "get" requests of this run, newest last (never a password): a user name / password
    // question is about a server only when one of them names it (F6, security round 2 S2-3)
    std::vector<CSalGitCredFields> Gets;
    // user names typed for a server in this run (Git's next password question names one of them)
    std::vector<CSalGitCredFields> Typed;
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
static bool GcSrvFailed = false; // (the last start failed, at GcSrvFailedAt)
static DWORD GcSrvFailedAt = 0;
static std::atomic<int> GcSrvWorkers{0};
#ifdef _DEBUG
static std::atomic<int> GcTestFailInstances{0}; // 458 (T031): the next N later instances fail (Debug fault seam)
static std::atomic<int> GcTestFailFirst{0};     // review round 4 (V3-1): the next N first instances fail
void GcTestFailServer(int n)
{
    GcTestFailFirst = n;
}
// review round 5 (V4-4): the channel's server is stopped once the next run with a session is admitted - its
// askpass then finds no server (the server gone, a dead accept thread)
static std::atomic<bool> GcTestStopOnAttach{false};
void GcTestStopServerOnAttach(bool on)
{
    GcTestStopOnAttach = on;
}
#endif

// the SID of this process's integrity level ("S-1-16-8192" at the normal level); "" when unknown
static std::wstring GcOwnIntegritySid()
{
    std::wstring r;
    HANDLE token = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return r;
    DWORD len = 0;
    GetTokenInformation(token, TokenIntegrityLevel, NULL, 0, &len);
    if (len > 0 && len < 4096)
    {
        std::vector<BYTE> buf(len);
        LPWSTR text = NULL;
        if (GetTokenInformation(token, TokenIntegrityLevel, buf.data(), len, &len) &&
            IsValidSid(((TOKEN_MANDATORY_LABEL*)buf.data())->Label.Sid) &&
            ConvertSidToStringSidW(((TOKEN_MANDATORY_LABEL*)buf.data())->Label.Sid, &text))
        {
            r = text;
            LocalFree(text);
        }
    }
    CloseHandle(token);
    return r;
}

// the pipe's security descriptor (every instance): this user only, and (458 R1-1 / R1-2, decisions Q2)
// a mandatory label at this process's own integrity level that refuses a lower level both writing -
// an instance of its own (a normal-level process squatting an elevated program's pipe: the askpass's
// F2 check identifies the name's creator, not the instance) - and reading (a Low-IL process opened it
// read-only and held a server thread: 1000 measured). Same-level processes are outside the threat
// model (they can read the token from Git's environment). NULL when it cannot be built: no server
static PSECURITY_DESCRIPTOR GcPipeSd()
{
    static const std::wstring il = GcOwnIntegritySid();
    if (il.empty())
        return NULL;
    return GcOwnerOnlySd(L"GRGW", L"S:(ML;;NWNR;;;" + il + L")");
}

static HANDLE GcPipeInstance(bool first)
{
#ifdef _DEBUG
    if (!first && GcTestFailInstances > 0)
    {
        GcTestFailInstances--;
        SetLastError(ERROR_NO_SYSTEM_RESOURCES);
        return INVALID_HANDLE_VALUE;
    }
    if (first && GcTestFailFirst > 0) // (review round 4, V3-1: the server cannot start)
    {
        GcTestFailFirst--;
        SetLastError(ERROR_NO_SYSTEM_RESOURCES);
        return INVALID_HANDLE_VALUE;
    }
#endif
    PSECURITY_DESCRIPTOR sd = GcPipeSd();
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
// Admission 1-3): the token is registered, the client process is in the run's job, its user is ours.
// '*client': the admitted client's process (query rights; the caller closes it) - held while its
// request is served, its id cannot be reused meanwhile (458, Q5: the refusal walks up from it)
static std::shared_ptr<CGcCredSession> GcAdmit(HANDLE pipe, const std::string& token, HANDLE* client)
{
    *client = NULL;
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
    if (!ok)
    {
        CloseHandle(proc);
        return NULL;
    }
    *client = proc;
    return s;
}

// the system folder: the current folder of a Git run that must read no repository
static std::wstring GcSystemDir()
{
    WCHAR b[MAX_PATH + 1];
    UINT n = GetSystemDirectoryW(b, _countof(b));
    return n > 0 && n < _countof(b) ? std::wstring(b, n) : std::wstring();
}

// a Git run of the session's repository (a read: its configuration, its remotes); outside it, a
// run in the system folder (never a repository around the program's current folder)
static CGcResult GcSessionGit(const CGcCredSession& s, const std::vector<std::wstring>& args, bool inRepo)
{
    CGcRun r;
    r.Args = args;
    r.Dir = inRepo ? s.Dir : std::wstring();
    if (r.Dir.empty())
        r.WorkDir = GcSystemDir();
    r.Class = gccRead;
    r.Untrusted = s.Untrusted;
    r.Neutralize = s.Neutralize;
    r.SafeDirectory = s.SafeDir;
    r.Env = s.Env;
    return GcRun(r);
}

// 458 (R8-8 a): what a session computes once (its servers, its ssh_config aliases): the first request
// computes it, a request at the same time waits for it (two questions at once ran every Git process of
// it twice - measured: 6 processes per request, 12 / 24 for 2 / 4 at once); TRUE: the caller computes
// it and ends with GcSessionComputed. The wait ends with the run or the server (the caller then goes
// on with what is there)
static bool GcSessionClaim(CGcCredSession& s, bool CGcCredSession::*ready, bool CGcCredSession::*busy)
{
    AcquireSRWLockExclusive(&s.Lock);
    while (!(s.*ready) && s.*busy)
    {
        SleepConditionVariableSRW(&s.Computed, &s.Lock, 200, 0);
        if (WaitForSingleObject(s.Ended, 0) == WAIT_OBJECT_0 ||
            (GcSrvStopEvent != NULL && WaitForSingleObject(GcSrvStopEvent, 0) == WAIT_OBJECT_0))
            break;
    }
    bool mine = !(s.*ready) && !(s.*busy);
    if (mine)
        s.*busy = true;
    ReleaseSRWLockExclusive(&s.Lock);
    return mine;
}

// (under s.Lock: the result is stored) the computation of GcSessionClaim ended
static void GcSessionComputed(CGcCredSession& s, bool CGcCredSession::*ready, bool CGcCredSession::*busy)
{
    s.*ready = true;
    s.*busy = false;
    WakeAllConditionVariable(&s.Computed);
}

// the run's own servers (F4): every remote's URLs after URL rewriting, the URLs of its command line
static void GcSessionAllowed(CGcCredSession& s)
{
    if (!GcSessionClaim(s, &CGcCredSession::AllowedReady, &CGcCredSession::AllowedBusy))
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
        // the submodules the repository's own configuration names (review 457 #13: a submodule on
        // another host could never use the store); the same trust as its remotes. 458 (leftover L1): a
        // trusted repository's own Git LFS servers too - lfs.url, lfs.pushurl, remote.<name>.lfsurl /
        // lfspushurl of Git's configuration (never the .lfsconfig file: the repository's content names
        // that one) - a question of its LFS server was shown as another server's (no Remember). Never
        // for an untrusted run (no question of it is shown, F1). No stored password can go elsewhere
        // through this: an entry is only ever sent to the host it was stored for (SalGitCredFind), and a
        // Remember keeps what the user typed for the host the question names. (Review round 1, N3: a
        // submodule's address comes from the repository's .gitmodules - "git submodule init" copies it -
        // and SalGitLfsSshAllowed below derives from it too: the set may name a host the repository's
        // content chose; it decides only the warning and the Remember box)
        std::vector<std::string> lfs;
        CGcResult sm = GcSessionGit(s,
                                    {L"config", L"-z", L"--get-regexp",
                                     s.Untrusted ? L"^submodule\\..*\\.url$"
                                                 : L"^submodule\\..*\\.url$|^lfs\\.(url|pushurl)$|^remote\\..*\\.lfs(push)?url$"},
                                    true);
        for (const std::string& rec : SalGitSplit(sm.Out, '\0'))
        {
            size_t nl = rec.find('\n');
            if (nl != std::string::npos && nl + 1 < rec.size())
            {
                urls.push_back(rec.substr(nl + 1));
                if (rec.compare(0, 9, "submodule") != 0)
                    lfs.push_back(rec.substr(nl + 1));
            }
        }
        // (Git LFS rewrites its addresses with url.<base>.insteadOf as Git does)
        for (const std::string& a : lfs)
        {
            CGcResult u = GcSessionGit(s, {L"ls-remote", L"--get-url", L"--end-of-options", GcW(a)}, true);
            for (const std::string& l : SalGitLines(u.Out))
                if (!l.empty())
                    urls.push_back(l);
        }
        // (Git LFS reaches an SSH remote's https server of the same host: SalGitLfsSshAllowed)
        if (!s.Untrusted)
            for (size_t i = 0, n = urls.size(); i < n; i++)
            {
                std::string h = SalGitLfsSshAllowed(urls[i]);
                if (!h.empty())
                    urls.push_back(h);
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
        // ssh: ssh://[user@]host[:port]/path or [user@]host:path - as ssh names it, with a port other
        // than 22 ("[host]:port", 458 R5-5)
        std::string host = SalGitSshHostOf(u);
        if (!host.empty() && std::find(ssh.begin(), ssh.end(), host) == ssh.end())
            ssh.push_back(host);
    }
    AcquireSRWLockExclusive(&s.Lock);
    s.Allowed = allowed;
    s.SshHosts = ssh;
    GcSessionComputed(s, &CGcCredSession::AllowedReady, &CGcCredSession::AllowedBusy);
    ReleaseSRWLockExclusive(&s.Lock);
}

std::string GcOwnHelperValue()
{
    std::wstring exe = GcAskpassExe();
    return exe.empty() ? std::string() : SalGitCredHelperValue(GcU8(exe));
}

// the helpers of Git's setup for 'url' (the Git Client's own left out)
static std::vector<CSalGitCredHelper> GcSessionHelpers(const CGcCredSession& s, const std::string& url)
{
    CGcResult c = GcSessionGit(s, {L"config", L"--show-scope", L"--show-origin", L"-z", L"--get-regexp", L"^credential\\."},
                               !s.Dir.empty());
    std::vector<CSalGitCredHelper> h = SalGitCredHelpersFor(SalGitParseScopedConfigZ(c.Out), url, GcOwnHelperValue()), r;
    for (const CSalGitCredHelper& x : h)
        if (x.Kind != gchTandem)
            r.push_back(x);
    return r;
}

std::wstring GcStorageName(const CSalGitCredHelper& h); // gcsignin.cpp

// ---------------------------------------------------------------------------
// the one refusal of a question (458, decisions Q5, contracts/refusal-and-channel.md C1.2)

// the id of the process that started 'h' (ntdll's NtQueryInformationProcess, ProcessBasicInformation:
// InheritedFromUniqueProcessId); 0 when unknown
static DWORD GcParentPid(HANDLE h)
{
    typedef LONG(NTAPI * FQuery)(HANDLE, int, PVOID, ULONG, PULONG);
    static FQuery q = (FQuery)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
    struct
    {
        LONG_PTR ExitStatus;
        PVOID PebBaseAddress;
        ULONG_PTR AffinityMask;
        LONG_PTR BasePriority;
        ULONG_PTR UniqueProcessId;
        ULONG_PTR InheritedFromUniqueProcessId;
    } pbi;
    ULONG len = 0;
    if (q == NULL || q(h, 0 /* ProcessBasicInformation */, &pbi, sizeof(pbi), &len) != 0)
        return 0;
    return (DWORD)pbi.InheritedFromUniqueProcessId;
}

static unsigned long long GcProcessCreated(HANDLE h)
{
    FILETIME c, e, k, u;
    if (!GetProcessTimes(h, &c, &e, &k, &u))
        return 0;
    return ((unsigned long long)c.dwHighDateTime << 32) | c.dwLowDateTime;
}

// the file name of a process's executable ("ssh.exe"); "" when unknown
static std::string GcProcessImageName(HANDLE h)
{
    std::vector<WCHAR> b(32768);
    DWORD n = (DWORD)b.size();
    if (!QueryFullProcessImageNameW(h, 0, b.data(), &n))
        return std::string();
    std::wstring p(b.data(), n);
    size_t slash = p.find_last_of(L"\\/");
    return GcU8(slash == std::wstring::npos ? p : p.substr(slash + 1));
}

// ends the ssh that asks a write step's question: the askpass client's verified ancestors
// (SalGitSshAncestorsToEnd - MSYS ssh runs the askpass from a fork of itself, measured: askpass <-
// ssh.exe <- ssh.exe <- git); the count ended (0 = none verified)
static size_t GcEndAskingSsh(const CGcCredSession& s, HANDLE client)
{
    if (client == NULL)
        return 0;
    AcquireSRWLockShared(&GcSrvLock);
    HANDLE job = s.Job; // (closed only when the session is destroyed: the caller holds it)
    DWORD gitPid = s.GitPid;
    ReleaseSRWLockShared(&GcSrvLock);
    std::vector<CSalGitAncestor> chain;
    std::vector<HANDLE> handles; // (held: an id is never reused while its process is open)
    DWORD pid = GcParentPid(client);
    for (int depth = 0; depth < 4 && pid != 0; depth++)
    {
        CSalGitAncestor a;
        a.Pid = pid;
        HANDLE h = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid);
        if (h != NULL)
        {
            BOOL in = FALSE;
            a.Opened = true;
            a.InJob = job != NULL && IsProcessInJob(h, job, &in) && in;
            a.Created = GcProcessCreated(h);
            a.Image = GcProcessImageName(h);
        }
        chain.push_back(a);
        handles.push_back(h);
        if (h == NULL || SalGitLower(a.Image) != "ssh.exe")
            break;
        pid = GcParentPid(h);
    }
    size_t n = SalGitSshAncestorsToEnd(chain, GcProcessCreated(client), gitPid);
    // the outermost ssh first: a fork ended first would let its parent read an empty answer and send it
    for (size_t i = n; i-- > 0;)
        if (TerminateProcess(handles[i], 1))
            WaitForSingleObject(handles[i], 2000);
    for (HANDLE h : handles)
        if (h != NULL)
            CloseHandle(h);
    return n;
}

// every refused question of a run - Cancel, abandoned (the run ended, its Git window closed, the
// question could not be posted, the plug-in unloads), a background, untrusted or owner-less run, a
// client that disconnected - is refused here, before its "no" is written: ssh would otherwise send an
// empty password and ask again, up to NumberOfPasswordPrompts times (review 457 #1; 458 R5-2: 6 empty
// attempts per background fetch with the user's ssh command). SalGitRefuseActionFor decides: a
// network or background run's job ends; a write step is never ended (index.lock, a half checkout -
// R8-2) - an SSH question ends only the asking ssh, an https question is answered "no"; an https
// question refused without the user ('byUser': the user's Cancel) is answered "no" only - Git ends with
// its own message, which names the server. 'client': the askpass client's process (NULL = unknown).
// 'runEnded': Git itself has ended - what is left in its job was started to outlive it (455 P5: a
// hook's detached program) and is not ended with the job; only the asking ssh is. 'clientGone' (458 G2,
// R5-4): the askpass client disconnected during its question - nothing is ended (SalGitRefuseActionFor)
static void GcRefuse(const std::shared_ptr<CGcCredSession>& s, CSalGitPromptKind kind, HANDLE client, bool byUser,
                     bool runEnded = false, bool clientGone = false)
{
    CSalGitRefuseAction a = SalGitRefuseActionFor((CSalGitRunClass)s->Class, s->Background, kind, byUser, clientGone);
    if (a == grfEndJob && runEnded)
        a = grfEndSsh;
    switch (a)
    {
    case grfEndJob:
        AcquireSRWLockShared(&GcSrvLock);
        if (s->Job != NULL)
            TerminateJobObject(s->Job, 1);
        ReleaseSRWLockShared(&GcSrvLock);
        break;
    case grfEndSsh:
        if (GcEndAskingSsh(*s, client) == 0)
        {
            // (no ssh verified above the askpass - ssh-keygen signing, a shell: "no" only, recorded)
            AcquireSRWLockExclusive(&s->Lock);
            s->Out.SshLeft = true;
            ReleaseSRWLockExclusive(&s->Lock);
        }
        break;
    default:
        break;
    }
}

// "<folder>\usr\bin\ssh.exe" in one of the 'levels' folders above 'p' (a file's path); "" when none
static std::wstring GcSshAbove(std::wstring p, int levels)
{
    for (int up = 0; up < levels; up++)
    {
        size_t slash = p.find_last_of(L"\\/");
        if (slash == std::wstring::npos)
            break;
        p = p.substr(0, slash);
        std::wstring ssh = p + L"\\usr\\bin\\ssh.exe";
        DWORD a = GetFileAttributesW(GcExact(ssh).c_str());
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY))
            return ssh;
    }
    return std::wstring();
}

static SRWLOCK GcOwnSshLock = SRWLOCK_INIT;
static std::wstring GcOwnSshExe, GcOwnSshFound; // (GcOwnSshLock) the last Git program asked, its ssh
static bool GcOwnSshFinal = false;              // (GcOwnSshLock) Git answered (not a timeout)
static DWORD GcOwnSshAt = 0;                    // (GcOwnSshLock) when it was asked
static DWORD GcOwnSshRetryMs = 60000;           // a timed-out ask is repeated after this (Debug seam: ownsshretry)

// the folder of Git's own ssh ("<Git>\usr\bin\ssh.exe" of Git for Windows); "" when there is none.
// 458 review round 3 (G): a Git program outside its installation (a package manager's shim, Scoop's
// shims\git.exe) found nothing, and the session's ssh_config aliases were never resolved: then the
// installation Git names itself ("git --exec-path": <Git>\mingw64\libexec\git-core), asked once per
// Git program (2 s limit)
static std::wstring GcGitOwnSsh()
{
    std::wstring exe = GcGetGitExe();
    std::wstring ssh = GcSshAbove(exe, 3);
    if (!ssh.empty() || exe.empty())
        return ssh;
    // (review round 4, note b: an answer is kept for the rest of the process only when Git gave one - a
    // run that timed out or did not start is asked again, at most once per GcOwnSshRetryMs)
    AcquireSRWLockShared(&GcOwnSshLock);
    bool known = GcOwnSshExe == exe && (GcOwnSshFinal || GetTickCount() - GcOwnSshAt < GcOwnSshRetryMs);
    std::wstring found = GcOwnSshFound;
    ReleaseSRWLockShared(&GcOwnSshLock);
    if (known)
        return found;
    found.clear();
    CGcRun run;
    run.Args = {L"--exec-path"};
    run.WorkDir = GcSystemDir(); // (no repository)
    run.Class = gccRead;
    run.LimitMs = 2000;
    CGcResult r = GcRun(run);
    if (r.Ok())
    {
        std::wstring core = GcW(SalGitTrimEol(r.Out));
        std::replace(core.begin(), core.end(), L'/', L'\\');
        if (core.size() >= 3 && core[1] == L':' && core[2] == L'\\')
            found = GcSshAbove(core + L"\\-", 4); // (git-core, libexec, mingw64, the installation)
    }
    AcquireSRWLockExclusive(&GcOwnSshLock);
    GcOwnSshExe = exe;
    GcOwnSshFound = found;
    GcOwnSshFinal = r.Started && !r.TimedOut && !r.Cancelled;
    GcOwnSshAt = GetTickCount();
    ReleaseSRWLockExclusive(&GcOwnSshLock);
    return found;
}

// "<ssh> -G [-p <port>] -- <name>" with a time limit; FALSE when it did not end in time or failed
static bool GcSshConfigOf(const std::wstring& ssh, const std::string& name, const std::string& port, DWORD limitMs, std::string* out)
{
    std::wstring cmd = SalGitQuoteArg(ssh) + L" -G";
    if (!port.empty())
        cmd += L" -p " + GcW(port);
    cmd += L" -- " + GcW(name);
    std::vector<WCHAR> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(0);
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, FALSE};
    HANDLE rd = NULL, wr = NULL;
    if (!CreatePipe(&rd, &wr, &sa, 64 * 1024))
        return false;
    // (455 S6: exactly the pipe's end is inherited)
    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &attrSize);
    std::vector<BYTE> attrBuf(attrSize);
    LPPROC_THREAD_ATTRIBUTE_LIST attrs = (LPPROC_THREAD_ATTRIBUTE_LIST)attrBuf.data();
    bool ok = attrSize > 0 && InitializeProcThreadAttributeList(attrs, 1, 0, &attrSize);
    bool attrsInit = ok;
    ok = ok && UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &wr, sizeof(wr), NULL, NULL);
    HANDLE job = ok ? CreateJobObjectW(NULL, NULL) : NULL;
    if (job != NULL)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li;
        memset(&li, 0, sizeof(li));
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
    }
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    if (ok && job != NULL)
    {
        STARTUPINFOEXW si;
        memset(&si, 0, sizeof(si));
        si.StartupInfo.cb = sizeof(si);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.StartupInfo.wShowWindow = SW_HIDE;
        si.StartupInfo.hStdOutput = wr;
        si.StartupInfo.hStdError = wr;
        si.lpAttributeList = attrs;
        SetHandleInformation(wr, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
        // plain path: the ssh of Git or of Windows, started in the system folder
        ok = CreateProcessW(ssh.c_str(), cmdBuf.data(), NULL, NULL, TRUE,
                            CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, NULL, GcSystemDir().c_str(),
                            (STARTUPINFOW*)&si, &pi) != FALSE;
        SetHandleInformation(wr, HANDLE_FLAG_INHERIT, 0);
        if (ok && !AssignProcessToJobObject(job, pi.hProcess))
        {
            TerminateProcess(pi.hProcess, 1);
            ok = false;
        }
        if (pi.hThread != NULL)
        {
            if (ok)
                ResumeThread(pi.hThread);
            CloseHandle(pi.hThread);
        }
    }
    else
        ok = false;
    if (attrsInit)
        DeleteProcThreadAttributeList(attrs);
    CloseHandle(wr);
    DWORD code = 1;
    if (ok)
        ok = WaitForSingleObject(pi.hProcess, limitMs) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code) && code == 0;
    if (job != NULL)
    {
        TerminateJobObject(job, 1); // (what is left of it, and the pipe's writers with it)
        CloseHandle(job);
    }
    if (pi.hProcess != NULL)
        CloseHandle(pi.hProcess);
    if (ok)
    {
        char buf[4096];
        DWORD n = 0;
        DWORD avail = 0;
        while (out->size() < 256 * 1024 && PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL) && avail > 0 &&
               ReadFile(rd, buf, sizeof(buf), &n, NULL) && n > 0)
            out->append(buf, n);
    }
    CloseHandle(rd);
    return ok;
}

// 458 (R5-5): the hosts the run's SSH remotes reach through an ssh_config alias ("ssh -G" of Git's
// own ssh, local, 2 s per name) - only when the run uses Git's own ssh (no ssh command of the user:
// another program's configuration is not known); computed once per session
static std::vector<std::string> GcSessionSshAliases(CGcCredSession& s)
{
    if (!s.OwnSsh)
        return std::vector<std::string>();
    if (!GcSessionClaim(s, &CGcCredSession::AliasesReady, &CGcCredSession::AliasesBusy))
    {
        AcquireSRWLockShared(&s.Lock);
        std::vector<std::string> done = s.AliasHosts;
        ReleaseSRWLockShared(&s.Lock);
        return done;
    }
    AcquireSRWLockShared(&s.Lock);
    std::vector<std::string> hosts = s.SshHosts, r;
    ReleaseSRWLockShared(&s.Lock);
    std::wstring ssh = GcGitOwnSsh();
    for (const std::string& h : hosts)
    {
        std::string name = h, port;
        if (!h.empty() && h[0] == '[') // "[host]:port" (SalGitSshHostName)
        {
            size_t close = h.find(']');
            if (close == std::string::npos || close + 2 >= h.size())
                continue;
            name = h.substr(1, close - 1);
            port = h.substr(close + 2);
        }
        std::string out;
        if (ssh.empty() || !SalGitSshAliasOk(name) || !GcSshConfigOf(ssh, name, port, 2000, &out))
            continue;
        std::string real = SalGitSshConfigHost(out);
        if (!real.empty() && real != h && std::find(r.begin(), r.end(), real) == r.end())
            r.push_back(real);
    }
    AcquireSRWLockExclusive(&s.Lock);
    s.AliasHosts = r;
    GcSessionComputed(s, &CGcCredSession::AliasesReady, &CGcCredSession::AliasesBusy);
    ReleaseSRWLockExclusive(&s.Lock);
    return r;
}

// askpass: one question through the Git window (FR-012, FR-013, contracts/ui.md); 'client': the
// askpass process (for the refusal); 'pipe': its connection (watched while the question is shown)
static std::string GcHandleAskpass(const std::shared_ptr<CGcCredSession>& s, const std::string& msg, HANDLE client, HANDLE pipe)
{
    std::string prompt;
    bool parsed = SalGitCredUnescape(SalGitMsgValue(msg, "prompt"), &prompt);
    CSalGitPrompt p = parsed ? SalGitParsePrompt(prompt) : CSalGitPrompt();
    AcquireSRWLockShared(&s->Lock);
    std::vector<CSalGitCredFields> gets = s->Gets, typed = s->Typed;
    ReleaseSRWLockShared(&s->Lock);
    // F6, security round 2 S2-3: a user name / password question is about a server only when Git
    // asked the Git Client's helper for that very server in this run (the newest such request);
    // otherwise its text came from somewhere else (an SSH server's prompt, another helper) and it is
    // shown as the server's own text - no server named, nothing remembered
    // The question's text must be exactly what Git writes for that request - its server, user and
    // path are then the request's, never read out of the text (security round 3, R3-1: a user name
    // holding "github.com/" made another server's question look like github.com's). 458: decided
    // first - the kind decides what a refusal does
    // (458: what a refusal does goes by the text's own kind - Git's https question of an untrusted run
    // names no request of the Git Client's helper, yet Git's message after a "no" is what names its
    // server; a server's text made to look like it gets a "no" from its own server)
    CSalGitPromptKind refuseKind = p.Kind;
    CSalGitCredFields last;
    if (p.Kind == gapUsername || p.Kind == gapPassword)
    {
        // every request of the run with the user names its question may carry, newest first; a text
        // that two different ones would produce names none (SalGitPromptMatch, refute-first round 3 N3)
        std::vector<CSalGitCredFields> cands;
        for (size_t i = gets.size(); i-- > 0;)
        {
            const CSalGitCredFields& g = gets[i];
            std::vector<std::string> users;
            if (p.Kind == gapUsername)
                users.push_back(std::string());
            else
            {
                users.push_back(g.User);
                if (g.User.empty()) // (a password question after the user name question of this run)
                    for (const CSalGitCredFields& t : typed)
                        if (t.Protocol == g.Protocol && SalGitLower(t.Host) == SalGitLower(g.Host))
                            users.push_back(t.User);
            }
            for (const std::string& u : users)
            {
                CSalGitCredFields c;
                c.Protocol = g.Protocol, c.Host = g.Host, c.Path = g.Path, c.User = u;
                cands.push_back(c);
            }
        }
        int m = SalGitPromptMatch(p.Quoted, cands);
        if (m >= 0)
            last = cands[m];
        else
            p.Kind = gapOther;
    }
    {
        AcquireSRWLockExclusive(&s->Lock);
        if (s->Untrusted)
            s->Out.Untrusted = true;
        else if (s->Background || s->Owner == NULL)
            s->Out.Background = s->Background;
        // (458: a run whose question the user cancelled asks nothing more - a write step goes on after
        // the refusal, and Git LFS asks again for every object: 13 dialogs measured)
        bool no = s->Untrusted || s->Background || s->Owner == NULL || s->Out.Cancelled;
        ReleaseSRWLockExclusive(&s->Lock);
        if (no || !parsed)
        {
            // (a question no window can show is refused at once; an https text that names none of the
            // run's requests counts as another program's question - in a write step its ssh, when it
            // is one, is ended)
            GcRefuse(s, refuseKind, client, false);
            return "ok=0\n";
        }
    }
    GcSessionAllowed(*s);

    CGcSignInRequest* req = new CGcSignInRequest();
    req->Kind = p.Kind;
    req->PromptText = SalGitPromptDisplayText(prompt);
    req->TabTitle = s->TabTitle;
    req->TabId = s->TabId;
    req->StoreMode = s->StoreMode;
    AcquireSRWLockShared(&s->Lock);
    std::vector<std::string> allowed = s->Allowed, sshHosts = s->SshHosts;
    ReleaseSRWLockShared(&s->Lock);
    if (p.Kind == gapUsername || p.Kind == gapPassword)
    {
        req->Protocol = last.Protocol;
        req->Host = last.Host;
        req->User = p.Kind == gapPassword ? last.User : std::string();
        req->HostIsRemote = SalGitCredHostAllowed(allowed, req->Protocol, req->Host);
        req->PlainHttp = SalGitCredPlainHttp(req->Protocol, req->Host);
        // (encoded: the host is decoded Git text; with the user - user-scoped patterns, 458 R4-5)
        std::string url = SalGitCredUrlOf(req->Protocol, req->Host, last.Path, req->User);
        std::vector<CSalGitCredHelper> helpers = GcSessionHelpers(*s, url);
        if (!s->StoreMode && !helpers.empty())
        {
            req->OtherStorage = true;
            req->StorageName = GcStorageName(helpers[0]);
            // (Git Credential Manager asks in its own window first: this question means it gave
            // nothing - closed, or none kept; review 457 #15)
            for (const CSalGitCredHelper& h : helpers)
                req->ManagerGaveNone = req->ManagerGaveNone || h.Kind == gchManager;
        }
        CSalGitCredFields f;
        f.Protocol = req->Protocol, f.Host = req->Host, f.Path = last.Path, f.User = req->User; // (458 R3-7: the path)
        std::wstring err;
        if (GcStoreQuestion(f, &req->StoredRefused, &err) == gcsUnreadable)
            req->StoreError = err; // (458 R2-5: no Remember box - the reason instead)
    }
    else if (p.Kind != gapOther)
    {
        // the host ssh itself names (it connects there; the server's own text never reaches this
        // question - keyboard-interactive is off); the run's host only when the question names
        // none (a passphrase). Security round 3, R3-2: the run's one host was shown while a
        // submodule's ssh went elsewhere
        std::string host = !p.Host.empty() ? p.Host : sshHosts.size() == 1 ? sshHosts[0]
                                                                           : std::string();
        req->Host = host;
        req->User = p.User;
        req->KeyFile = p.KeyFile;
        // (the host key question writes a port other than 22, a password question none - 458 R5-5)
        req->HostIsRemote = p.Host.empty() || SalGitSshHostIn(sshHosts, p.Host, p.Kind == gapSshHostKey);
        // (458 R5-5: a remote named by an ssh_config alias - the host ssh -G names for it)
        if (!req->HostIsRemote)
            req->HostIsRemote = SalGitSshHostIn(GcSessionSshAliases(*s), p.Host, p.Kind == gapSshHostKey);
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
    bool gone = false; // 458 (R5-4): the askpass client disconnected during the question
    if (!prefilled)
    {
        AcquireSRWLockExclusive(&s->Lock);
        s->Out.Asked = true;
        s->Open.push_back(req);
        req->AddRef(); // (the session's)
        req->AddRef(); // (the message's)
        // (458 R7-3: posted under the lock - once GcCredWindowClosing has cleared the owner, at the
        // window's WM_DESTROY, nothing more is posted to it, so its drain of the queue sees every one)
        bool posted = s->Owner != NULL && PostMessageW(s->Owner, WM_GC_SIGNIN, 0, (LPARAM)req);
        ReleaseSRWLockExclusive(&s->Lock);
        if (!posted)
        {
            req->Abandoned = true;
            req->Release();
            SetEvent(req->Done);
        }
        // 458 (R5-4): the client's connection is watched while the question is shown - a 1-byte read
        // ends when the client goes away (a FIDO key's notice, SSH_ASKPASS_PROMPT=none, is ended by ssh
        // once the key is touched; a client that crashed): the question is withdrawn (its dialog
        // closes) instead of staying until the run ends. (The client sends nothing more: data would
        // break the protocol and counts as gone too)
        HANDLE watch = CreateEventW(NULL, TRUE, FALSE, NULL);
        OVERLAPPED wov;
        memset(&wov, 0, sizeof(wov));
        wov.hEvent = watch;
        unsigned char wb = 0;
        if (watch != NULL && !ReadFile(pipe, &wb, 1, NULL, &wov) && GetLastError() != ERROR_IO_PENDING)
            SetEvent(watch); // (already gone)
        HANDLE w[4] = {req->Done, s->Ended, GcSrvStopEvent, watch};
        wr = WaitForMultipleObjects(watch != NULL ? 4 : 3, w, FALSE, INFINITE);
        if (wr != WAIT_OBJECT_0)
            req->Abandoned = true;
        gone = wr == WAIT_OBJECT_0 + 3;
        if (watch != NULL)
        {
            DWORD n = 0;
            CancelIoEx(pipe, &wov);
            GetOverlappedResult(pipe, &wov, &n, TRUE);
            CloseHandle(watch);
        }
    }
    std::string resp = "ok=0\n";
    bool answered = wr == WAIT_OBJECT_0 && req->Ok && !req->Abandoned;
    if (answered && p.Kind == gapUsername)
    {
        CSalGitCredFields t;
        t.Protocol = req->Protocol;
        t.Host = req->Host;
        t.User = req->Answer;
        AcquireSRWLockExclusive(&s->Lock);
        s->Typed.push_back(t);
        if (s->Typed.size() > 32)
            s->Typed.erase(s->Typed.begin());
        ReleaseSRWLockExclusive(&s->Lock);
    }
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
        // (one buffer reserved for the whole answer: no copy of the secret is left behind, S2-6)
        std::string esc = SalGitCredEscape(req->Answer), r2;
        r2.reserve(esc.size() + 32);
        r2.append("ok=1\nanswer=").append(esc).append("\n");
        GcWipe(esc);
        resp.swap(r2);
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
    bool cancelled = !answered && wr == WAIT_OBJECT_0 && !req->Abandoned;
    // the user cancelled, or the question was abandoned (the run ended, its window closed, it could not
    // be posted, the plug-in unloads, its client went away): refused before the "no" is written (458,
    // Q5 - 457 ended the job only on Cancel, and a write step's too)
    if (!answered)
        GcRefuse(s, refuseKind, client, cancelled, wr == WAIT_OBJECT_0 + 1, gone);
    AcquireSRWLockExclusive(&s->Lock);
    if (cancelled)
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
        s->Gets.push_back(last);
        if (s->Gets.size() > 32)
            s->Gets.erase(s->Gets.begin());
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

    // 458 (R2-5): what the user asked to be kept and the store could not take is said in the run's
    // outcome - it was dropped silently
    auto notRemembered = [&](const std::wstring& why)
    {
        AcquireSRWLockExclusive(&s->Lock);
        s->Out.NotRemembered = why.empty() ? GcSysError(ERROR_ACCESS_DENIED) : why;
        ReleaseSRWLockExclusive(&s->Lock);
    };

    std::vector<CSalGitCredRecord> recs;
    std::wstring err;
    CGcStoreState st = GcCredStoreRead(&recs, &err);
    if (st == gcsUnreadable)
    {
        // (a store Git offers after a sign-in that was to be remembered: the user's Remember, or the
        // store chosen in Options)
        if (op == "store" && !f.HasPassword && !background && inAllowed && !plain && (storeMode || pendingFor(nullptr) >= 0))
            notRemembered(err);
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
            {
                resp.reserve(resp.size() + e.User.size() + e.Secret.size() + 32); // (S2-6: no copy left behind)
                if (!e.User.empty())
                    resp.append("username=").append(e.User).append("\n");
                resp.append("password=").append(e.Secret).append("\n");
            }
            if (SalGitCredTouchDue(e.LastUsed, GcCredNow()))
            {
                CSalGitCredRecord key = SalGitCredKeyOf(e); // (458 R6-4: no secret, no Extra line)
                GcCredStoreUpdate([&](std::vector<CSalGitCredRecord>& rs)
                                  {
                    int j = SalGitCredFind(rs, key.Protocol, key.Host, key.Path, key.User);
                    if (j < 0)
                        return false;
                    rs[j].LastUsed = GcCredNow();
                    return true; },
                                  &err);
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
            std::wstring storeErr;
            bool stored = true;
            if (!SalGitCredRecordOk(rec))
                stored = false, storeErr = GcStr(IDS_CS_ERR_BADENTRY);
            else if (touchDue)
                stored = GcCredStoreUpdate([&](std::vector<CSalGitCredRecord>& rs)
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
                        SalGitCredPush(rs, rec);
                    else
                    {
                        GcWipe(rs[j].Secret);
                        rs[j].Secret = rec.Secret;
                        rs[j].LastUsed = now;
                        rs[j].Refused = false;
                    }
                    return true; },
                                           &storeErr);
            // (458 R2-5: a last-use touch that fails loses nothing)
            if (!stored && a != gcaTouch)
                notRemembered(storeErr);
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
            CSalGitCredRecord key = SalGitCredKeyOf(recs[i]); // (458 R6-4: no secret, no Extra line)
            std::wstring markErr;
            if (!GcCredStoreUpdate([&](std::vector<CSalGitCredRecord>& rs)
                                   {
                int j = SalGitCredFind(rs, key.Protocol, key.Host, key.Path, key.User);
                if (j < 0 || rs[j].Refused)
                    return false;
                rs[j].Refused = true; // never deleted by a refusal (FR-025)
                return true; },
                                   &markErr))
                notRemembered(markErr); // (458 R2-5: the refused mark was not kept)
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
            HANDLE client = NULL;
            std::shared_ptr<CGcCredSession> s = GcAdmit(pipe, token, &client);
            if (s)
            {
                if (op == "askpass")
                    resp = GcHandleAskpass(s, msg, client, pipe);
                else if (op == "get" || op == "store" || op == "erase")
                    resp = GcHandleHelper(s, op, msg);
            }
            if (client != NULL)
                CloseHandle(client);
            GcWipe(token);
        }
        GcWipe(msg);
    }
    bool sent = GcSendFrame(pipe, resp);
    GcWipe(resp);
    // 458 (R1-1): the answer is read once the client closes its end - waited for by a 1-byte read that
    // ends with the close, at most 10 s and never past the server's stop. FlushFileBuffers waited for
    // ever for a client that reads nothing: 1000 such clients held 1000 threads (and the plug-in's
    // module) after the stop
    if (sent)
    {
        unsigned char one = 0;
        GcPipeIo(pipe, false, &one, 1, 10000);
    }
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
}

// a thread of the server holds a reference to the plug-in's module and ends through
// FreeLibraryAndExitThread: unloading the plug-in never unmaps code a worker still runs (a Git run,
// the store's lock - security round 2, S2-9)
static HMODULE GcSrvModuleRef()
{
    HMODULE m = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&GcSrvModuleRef, &m);
    return m;
}

static HANDLE GcSrvStartThread(LPTHREAD_START_ROUTINE fn, void* param)
{
    HMODULE m = GcSrvModuleRef();
    if (m == NULL)
        return NULL;
    HANDLE t = CreateThread(NULL, 0, fn, param, 0, NULL);
    if (t == NULL)
        FreeLibrary(m);
    return t;
}

static void GcSrvEndThread()
{
    HMODULE m = NULL;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCWSTR)&GcSrvModuleRef, &m))
        FreeLibraryAndExitThread(m, 0);
}

static DWORD WINAPI GcSrvWorker(void* param)
{
    GcServeClient((HANDLE)param);
    GcSrvWorkers--;
    GcSrvEndThread();
    return 0;
}

// 'param': the first instance of the pipe, made by GcCredServerEnsure
static DWORD WINAPI GcSrvAccept(void* param)
{
    HANDLE cur = (HANDLE)param;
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
        // F2: the next instance exists before this one is handed over - the name never lapses. 458
        // (R1-3): one that cannot be made is tried again (5 x 200 ms, the stop ends the wait); then this
        // thread ends and GcCredServerEnsure starts a new server under a new name for the next run
        HANDLE next = GcPipeInstance(false);
        for (int i = 0; i < 5 && next == INVALID_HANDLE_VALUE; i++)
        {
            if (WaitForSingleObject(GcSrvStopEvent, 200) != WAIT_TIMEOUT)
                break;
            next = GcPipeInstance(false);
        }
        if (connected)
        {
            GcSrvWorkers++;
            HANDLE t = GcSrvStartThread(GcSrvWorker, cur);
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
    GcSrvEndThread();
    return 0;
}

// starts the server on first use; FALSE when it cannot run
static bool GcCredServerEnsure()
{
    AcquireSRWLockExclusive(&GcSrvLock);
    // 458 (R1-3): an accept thread that ended (its next instance could not be made) is no server - every
    // run got a channel nobody answered until the program restarted; a new one starts under a new name
    // (the runs of the old name fail their questions; a squatter of the old name fails the askpass's
    // F2 check: the name names this process)
    if (GcSrvThread != NULL && WaitForSingleObject(GcSrvThread, 0) == WAIT_OBJECT_0)
    {
        CloseHandle(GcSrvThread);
        GcSrvThread = NULL;
    }
    bool ok = GcSrvThread != NULL;
    // review round 4 (V3-1): a start that failed is tried again - at most once a second (each run that
    // wants a session asks); it was a failure for the rest of the process, and a run whose user chose the
    // ssh command is not started without a session
    if (!ok && (!GcSrvFailed || GetTickCount() - GcSrvFailedAt >= 1000))
    {
        unsigned char rnd[16];
        char suffix[32] = "";
        if (SalamanderGeneral == NULL || !SalamanderGeneral->GetInstanceScopeSuffix(suffix, (int)sizeof(suffix)))
            suffix[0] = 0;
        if (SalGenRandom(rnd, sizeof(rnd)))
        {
            GcPipeNameU8 = "\\\\.\\pipe\\TandemGitClient-" + std::to_string(GetCurrentProcessId()) + "-" + SalGitHex(rnd, 16) + suffix;
            if (SalGitPipeProcessId(GcPipeNameU8) == GetCurrentProcessId())
            {
                if (GcSrvStopEvent == NULL)
                    GcSrvStopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
                else
                    ResetEvent(GcSrvStopEvent);
                // the first instance is made here: a name another process holds, or no pipe at all,
                // fails now - never a run with a channel and no server (security round 2, S2-9)
                HANDLE first = GcSrvStopEvent != NULL ? GcPipeInstance(true) : INVALID_HANDLE_VALUE;
                if (first != INVALID_HANDLE_VALUE)
                {
                    GcSrvThread = GcSrvStartThread(GcSrvAccept, first);
                    if (GcSrvThread == NULL)
                        CloseHandle(first);
                }
            }
        }
        ok = GcSrvThread != NULL;
        GcSrvFailed = !ok;
        GcSrvFailedAt = GetTickCount();
    }
    ReleaseSRWLockExclusive(&GcSrvLock);
    return ok;
}

bool GcCredCanAsk()
{
    return !GcAskpassExe().empty() && GcCredServerEnsure();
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
    DWORD a = r.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(GcExact(r).c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY) ? r : std::wstring();
}

bool GcCredWants(const CGcRun& run)
{
    // 458 (R5-1 / R8-3): not only the commands that name a remote - a local write reaches one too (an
    // LFS smudge, a partial clone's lazy fetch: checkout, reset, merge, switch, stash ...); the merge
    // tool's run is the user's program (R5-6); "git credential approve / reject" of the Sign In dialog
    // talks to Git's helpers itself and reaches no remote - the Git Client's helper of a session would
    // become one of them. Review round 1 (N2): nor "git config" - a write of the configuration
    // (gccWrite: the Sign In dialog's Git Credential Manager setup) reads and writes files only; its
    // session started the user's ssh/askpass query and a channel for nothing
    if (run.Args.empty() || GcIsMergeTool(run) || run.Args[0] == L"credential" || run.Args[0] == L"config")
        return false;
    return SalGitRunMayReachRemote((CSalGitRunClass)run.Class, !run.Exe.empty());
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
    s->Class = run.Class;
    s->OwnSsh = run.SshAsk;
    s->StoreMode = GcCredStoreMode();
    s->Owner = run.Background ? NULL : run.SignInOwner;
    s->TabId = run.TabId;
    s->TabTitle = run.TabTitle;
    // a clone runs in the target's parent folder, which is no repository of the run: its remotes
    // and helpers are not read there (review 457 #8, the case 455 removed from GcRun)
    s->Dir = run.Args[0] == L"clone" ? std::wstring() : run.Dir;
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
    s->PipeName = GcPipeNameU8; // (GcCredServerEnsure changes it under this lock)
    GcSessions.push_back(s);    // (not admitted until GcCredAttach gives it the job)
    ReleaseSRWLockExclusive(&GcSrvLock);
    return s;
}

void GcCredEnvironment(const std::shared_ptr<CGcCredSession>& s, std::vector<std::wstring>* vars, bool userGitAskPass,
                       bool userSshAskPass)
{
    std::wstring exe = GcAskpassExe();
    // F13: only into the child's block, never into the program's own environment. 458 (R1-4): one
    // buffer holds the token; the conversion's copy is wiped (GcEnvironment wipes the variables and the
    // block once the process is created)
    std::wstring v = L"TC_GITCLIENT_ASKPASS=" + GcW(s->PipeName) + L"|", token = GcW(s->Token);
    v.reserve(v.size() + token.size());
    v += token;
    GcWipe(token);
    vars->push_back(std::move(v));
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

bool GcCredAttach(const std::shared_ptr<CGcCredSession>& s, HANDLE job, DWORD gitPid)
{
    if (!s || job == NULL)
        return false;
    HANDLE dup = NULL;
    // (query: admission; terminate: a refused question of a network run ends the run at once)
    if (!DuplicateHandle(GetCurrentProcess(), job, GetCurrentProcess(), &dup, JOB_OBJECT_QUERY | JOB_OBJECT_TERMINATE, FALSE, 0))
        return false; // (never admitted: fail closed)
    AcquireSRWLockExclusive(&GcSrvLock);
    s->Job = dup;
    s->GitPid = gitPid;
    ReleaseSRWLockExclusive(&GcSrvLock);
#ifdef _DEBUG
    if (GcTestStopOnAttach.exchange(false))
        GcCredServerStop();
#endif
    return true;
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

#ifdef _DEBUG
// ---------------------------------------------------------------------------
// 458 G2 (T030-T035, leftover L1): a Debug-only test seam of the channel, never in a release build
// (specs/458-git-credential-security-audit/probe/chan458). A test program loads gitclient.spl on its
// own and drives the plug-in's own server: 'op' (the argument 'arg'):
//   start            GcCredServerEnsure: "ok=<0|1> pipe=<name> alive=<the accept thread runs>"
//   failnext <n>     the next n later pipe instances cannot be made (R1-3)
//   workers          the server threads serving a client
//   stop             GcCredServerStop, then the workers left
//   sddl             the pipe's security descriptor (GcPipeSd) as text
//   git <path>       the git.exe the runs use
//   allowed <dir>|<untrusted 0|1>|<threads>   a session of <dir> computes its servers from <threads>
//                    threads at once: the Git processes started, the http(s) and SSH hosts allowed
//   askwatch <prompt>  a network run's askpass client asks <prompt>; once the Git window has the
//                    question the client is killed: was the question withdrawn (ms), is the run's job
//                    still running (R5-4)

int GcTestRawRunCount(); // gcprocess.cpp

struct CGcTestAskOwner
{
    HWND Hwnd = NULL;
    CGcSignInRequest* Req = nullptr;
    std::atomic<bool> Got{false};
    std::atomic<DWORD> WithdrawnAt{0};
};
static CGcTestAskOwner* GcTestAsk = nullptr;

// a Git window that keeps the question open and closes it once it is abandoned (the dialog's
// GcSiWatch timer, gcsignin.cpp)
static LRESULT CALLBACK GcTestAskProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_GC_SIGNIN)
    {
        GcTestAsk->Req = (CGcSignInRequest*)lParam;
        GcTestAsk->Got = true;
        SetTimer(hwnd, 1, 50, NULL);
        return 0;
    }
    if ((msg == WM_TIMER || msg == WM_DESTROY) && GcTestAsk->Req != nullptr && (msg == WM_DESTROY || GcTestAsk->Req->Abandoned))
    {
        KillTimer(hwnd, 1);
        if (msg == WM_TIMER)
            GcTestAsk->WithdrawnAt = GetTickCount();
        CGcSignInRequest* r = GcTestAsk->Req;
        GcTestAsk->Req = nullptr;
        r->Ok = false;
        SetEvent(r->Done);
        r->Release();
    }
    if (msg == WM_DESTROY)
        PostQuitMessage(0);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static std::string GcTestJoin(const std::vector<std::string>& v)
{
    std::string r;
    for (const std::string& x : v)
        r += (r.empty() ? "" : ",") + x;
    return r;
}

static std::string GcTestAskWatch(const std::wstring& prompt)
{
    std::wstring exe = GcAskpassExe();
    if (exe.empty() || !GcCredServerEnsure())
        return "askwatch: no askpass program or no server";
    CGcTestAskOwner own;
    GcTestAsk = &own;
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    std::thread wt([&]()
                   {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = GcTestAskProc;
        wc.hInstance = DLLInstance;
        wc.lpszClassName = L"GcTest458Ask";
        RegisterClassW(&wc);
        own.Hwnd = CreateWindowW(L"GcTest458Ask", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, DLLInstance, NULL);
        SetEvent(ready);
        MSG m;
        while (own.Hwnd != NULL && GetMessageW(&m, NULL, 0, 0) > 0)
            DispatchMessageW(&m); });
    WaitForSingleObject(ready, INFINITE);
    CloseHandle(ready);
    std::string rep;
    CGcRun run;
    run.Args = {L"fetch"};
    run.Class = gccNetwork;
    run.SignInOwner = own.Hwnd;
    std::shared_ptr<CGcCredSession> s = GcCredBegin(run);
    HANDLE job = CreateJobObjectW(NULL, NULL);
    PROCESS_INFORMATION git, cli;
    memset(&git, 0, sizeof(git));
    memset(&cli, 0, sizeof(cli));
    if (s && job != NULL)
    {
        // the run's stand-in Git: a process of the job that never runs (a refusal that ends the job ends it)
        STARTUPINFOW si;
        memset(&si, 0, sizeof(si));
        si.cb = sizeof(si);
        std::wstring c1 = L"\"" + exe + L"\"";
        std::vector<WCHAR> b1(c1.begin(), c1.end());
        b1.push_back(0);
        // plain path: test code, the Git of the test
        if (CreateProcessW(exe.c_str(), b1.data(), NULL, NULL, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW, NULL, NULL, &si, &git) &&
            AssignProcessToJobObject(job, git.hProcess) && GcCredAttach(s, job, git.dwProcessId))
        {
            // the askpass client with the session's variables (the real builder)
            std::vector<std::wstring> vars;
            GcCredEnvironment(s, &vars, false, false);
            std::vector<WCHAR> env;
            WCHAR* cur = GetEnvironmentStringsW();
            for (const WCHAR* p = cur; p != NULL && *p; p += wcslen(p) + 1)
                if (_wcsnicmp(p, L"TC_GITCLIENT_ASKPASS=", 21) != 0)
                    env.insert(env.end(), p, p + wcslen(p) + 1);
            if (cur != NULL)
                FreeEnvironmentStringsW(cur);
            for (const std::wstring& v : vars)
                if (_wcsnicmp(v.c_str(), L"TC_GITCLIENT_ASKPASS=", 21) == 0)
                    env.insert(env.end(), v.c_str(), v.c_str() + v.size() + 1);
            env.push_back(0);
            std::wstring c2 = L"\"" + exe + L"\" \"" + prompt + L"\"";
            std::vector<WCHAR> b2(c2.begin(), c2.end());
            b2.push_back(0);
            // plain path: test code, the Git of the test
            if (CreateProcessW(exe.c_str(), b2.data(), NULL, NULL, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
                               env.data(), NULL, &si, &cli) &&
                AssignProcessToJobObject(job, cli.hProcess))
            {
                ResumeThread(cli.hThread);
                DWORD t0 = GetTickCount();
                while (!own.Got && GetTickCount() - t0 < 10000)
                    Sleep(10);
                if (!own.Got)
                    rep = "askwatch: the Git window got no question";
                else
                {
                    TerminateProcess(cli.hProcess, 1); // (the askpass client goes away during the question)
                    DWORD k = GetTickCount();
                    while (own.WithdrawnAt == 0 && GetTickCount() - k < 3000)
                        Sleep(10);
                    DWORD w = own.WithdrawnAt;
                    bool alive = WaitForSingleObject(git.hProcess, 0) == WAIT_TIMEOUT;
                    rep = "askwatch: question=1 withdrawn=" + std::string(w != 0 ? "1" : "0") +
                          " ms=" + (w != 0 ? std::to_string(w - k) : std::string(">3000")) + " job-running=" + (alive ? "1" : "0");
                }
            }
            else
                rep = "askwatch: the client did not start (" + std::to_string(GetLastError()) + ")";
        }
        else
            rep = "askwatch: the stand-in did not start (" + std::to_string(GetLastError()) + ")";
    }
    else
        rep = "askwatch: no session";
    if (s)
        GcCredEnd(s);
    if (job != NULL)
    {
        TerminateJobObject(job, 1);
        CloseHandle(job);
    }
    for (PROCESS_INFORMATION* pi : {&git, &cli})
    {
        if (pi->hThread != NULL)
            CloseHandle(pi->hThread);
        if (pi->hProcess != NULL)
            CloseHandle(pi->hProcess);
    }
    PostMessageW(own.Hwnd, WM_CLOSE, 0, 0);
    wt.join();
    GcTestAsk = nullptr;
    return rep;
}

extern "C" __declspec(dllexport) int GcTest458Chan(const wchar_t* op, const wchar_t* arg, char* report, int reportSize)
{
    std::wstring o = op != nullptr ? op : L"", a = arg != nullptr ? arg : L"";
    std::string rep;
    if (o == L"start")
    {
        bool ok = GcCredServerEnsure();
        AcquireSRWLockShared(&GcSrvLock);
        bool alive = GcSrvThread != NULL && WaitForSingleObject(GcSrvThread, 0) == WAIT_TIMEOUT;
        rep = "ok=" + std::to_string((int)ok) + " pipe=" + GcPipeNameU8 + " alive=" + std::to_string((int)alive);
        ReleaseSRWLockShared(&GcSrvLock);
    }
    else if (o == L"failnext")
    {
        GcTestFailInstances = _wtoi(a.c_str());
        rep = "failnext=" + std::to_string(GcTestFailInstances.load());
    }
    else if (o == L"failstart") // review round 4 (V3-1): the next n server starts fail
    {
        GcTestFailFirst = _wtoi(a.c_str());
        rep = "failstart=" + std::to_string(GcTestFailFirst.load());
    }
    else if (o == L"ownsshretry") // review round 4 (note b): the time after which a timed-out ask is repeated
    {
        AcquireSRWLockExclusive(&GcOwnSshLock);
        GcOwnSshRetryMs = (DWORD)_wtoi(a.c_str());
        ReleaseSRWLockExclusive(&GcOwnSshLock);
        rep = "ownsshretry=" + GcU8(a);
    }
    else if (o == L"sleep") // (a pause between two ops of one process)
    {
        Sleep((DWORD)_wtoi(a.c_str()));
        rep = "slept=" + GcU8(a);
    }
    else if (o == L"workers")
        rep = "workers=" + std::to_string(GcSrvWorkers.load());
    else if (o == L"stop")
    {
        DWORD t0 = GetTickCount();
        GcCredServerStop();
        rep = "workers=" + std::to_string(GcSrvWorkers.load()) + " stopms=" + std::to_string(GetTickCount() - t0);
    }
    else if (o == L"sddl")
    {
        PSECURITY_DESCRIPTOR sd = GcPipeSd();
        LPWSTR text = NULL;
        if (sd != NULL &&
            ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, SDDL_REVISION_1, DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
                                                                 &text, NULL))
        {
            rep = "sddl=" + GcU8(text);
            LocalFree(text);
        }
        else
            rep = "sddl=(none)";
        if (sd != NULL)
            LocalFree(sd);
    }
    else if (o == L"git")
    {
        GcSetGitExe(a);
        rep = "git=" + GcU8(a);
    }
    else if (o == L"ownssh") // 458 review round 3 (G): Git's own ssh for the Git program 'a' (a shim too)
    {
        GcSetGitExe(a);
        DWORD t0 = GetTickCount();
        std::wstring ssh = GcGitOwnSsh();
        rep = "git=" + GcU8(a) + " ownssh=" + GcU8(ssh) + " ms=" + std::to_string(GetTickCount() - t0);
    }
    else if (o == L"allowed")
    {
        size_t b1 = a.find(L'|'), b2 = b1 == std::wstring::npos ? b1 : a.find(L'|', b1 + 1);
        if (b2 == std::wstring::npos)
            rep = "allowed: <dir>|<untrusted>|<threads>";
        else
        {
            auto s = std::make_shared<CGcCredSession>();
            s->Dir = a.substr(0, b1);
            s->Untrusted = _wtoi(a.substr(b1 + 1, b2 - b1 - 1).c_str()) != 0;
            s->Class = gccNetwork;
            int threads = (std::max)(1, _wtoi(a.substr(b2 + 1).c_str()));
            int before = GcTestRawRunCount();
            HANDLE go = CreateEventW(NULL, TRUE, FALSE, NULL);
            std::vector<std::thread> ts;
            for (int i = 0; i < threads; i++)
                ts.emplace_back([&]()
                                {
                    WaitForSingleObject(go, INFINITE);
                    GcSessionAllowed(*s); });
            Sleep(50);
            SetEvent(go);
            for (auto& t : ts)
                t.join();
            CloseHandle(go);
            rep = "allowed: gitprocesses=" + std::to_string(GcTestRawRunCount() - before) + " http=" + GcTestJoin(s->Allowed) +
                  " ssh=" + GcTestJoin(s->SshHosts);
        }
    }
    else if (o == L"askwatch")
        rep = GcTestAskWatch(a);
    else
        rep = "unknown op";
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return 0;
}
#endif // _DEBUG

// R2 harness: the Git Client store functions (gccred.cpp) run on files in this audit folder only.
// The store code is a VERBATIM COPY of gccred.cpp at HEAD 25a60858 (store_copy.inc, extracted by
// sed: lines 26-49, 66-111, 137-138, 177-678). Shims here: GcStr / GcFormat / GcW, the store path
// (a test folder), and - for the "FAT" scenarios only - GetNamedSecurityInfoW answering what Windows
// answers on a file system without security (owner Everyone; measured on a mounted CDFS image, H:).
// It never touches %LOCALAPPDATA%\Tandem Commander.
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <dpapi.h>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include <cstdio>
#include <cstdarg>
#include <thread>
#include <atomic>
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
const std::wstring& GcStr(int id)
{
    static const wchar_t* n[] = {L"", L"<BADENTRY>", L"<DECRYPT>", L"<FORMAT>", L"<LOCK busy>", L"<NOFOLDER>", L"<TOOBIG>"};
    static thread_local std::wstring s;
    s = n[id];
    return s;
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

static std::wstring gPath;
std::wstring GcCredStorePath() { return gPath; }

static bool gFat = false; // emulate FAT/exFAT/CDFS: no security - Windows' world descriptor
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
#define GetNamedSecurityInfoW HarnessGetNamedSecurityInfoW

#include "store_copy.inc"

// ---------------------------------------------------------------------------
static int gFail = 0;
static void Check(bool c, const char* what)
{
    printf("  [%s] %s\n", c ? "ok  " : "FAIL", what);
    if (!c)
        gFail++;
}

static std::wstring gDir;
static void CleanDir()
{
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW((gDir + L"\\*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return;
    do
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            std::wstring p = gDir + L"\\" + fd.cFileName;
            SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(p.c_str());
        }
    while (FindNextFileW(f, &fd));
    FindClose(f);
}
static void ListDir()
{
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW((gDir + L"\\*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return;
    do
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            wprintf(L"      file: %s\n", fd.cFileName);
    while (FindNextFileW(f, &fd));
    FindClose(f);
}

static bool gQuiet = false;
static std::atomic<int> gLeftAtCopy{0};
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
    if (!ok && !gQuiet)
        wprintf(L"      update failed: %s\n", err.c_str());
    if (!ok && err.find(L".new-") != std::wstring::npos)
        gLeftAtCopy++;
    return ok;
}
static std::string Users(CGcStoreState* st = nullptr)
{
    std::vector<CSalGitCredRecord> recs;
    std::wstring err;
    CGcStoreState s = GcCredStoreRead(&recs, &err);
    if (st)
        *st = s;
    std::string r = s == gcsOk ? "ok:" : s == gcsMissing ? "missing:" : "UNREADABLE:";
    for (auto& x : recs)
        r += x.User + ",";
    if (s == gcsUnreadable)
        wprintf(L"      (%s)\n", err.c_str());
    return r;
}
static void SetTime(const std::wstring& p, int secondsAgo)
{
    HANDLE h = CreateFileW(p.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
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

// a store {users} made through the real write path, then renamed to a ".new-" copy
static std::wstring MakeCopy(std::initializer_list<const char*> users, const wchar_t* suffix)
{
    for (const char* u : users)
        AddUser(u);
    std::wstring c = gPath + L".new-" + suffix;
    MoveFileExW(gPath.c_str(), c.c_str(), 0);
    return c;
}

int wmain(int argc, wchar_t** argv)
{
    WCHAR base[MAX_PATH];
    GetModuleFileNameW(NULL, base, MAX_PATH);
    std::wstring b = base;
    b = b.substr(0, b.find_last_of(L'\\'));
    gDir = b + L"\\st";
    CreateDirectoryW(gDir.c_str(), NULL);
    gPath = gDir + L"\\credentials.dat";

    if (argc >= 3 && wcscmp(argv[1], L"inspect") == 0) // reads any file as a store (verbatim GcStoreReadFile)
    {
        std::vector<CSalGitCredRecord> recs;
        std::wstring err;
        bool damaged = false;
        DWORD oe = 0;
        CGcStoreState st = GcStoreReadFile(argv[2], &recs, &err, &damaged, &oe);
        printf("inspect: state %d, %zu records, owned here %d\n", (int)st, recs.size(), GcOwnedHere(argv[2]));
        return 0;
    }
    // stress mode: store.exe stress <tag> <n> - 4 threads each add n users through GcCredStoreUpdate
    // into a shared store in "<exe dir>\stress"; store.exe verify <count> - checks every one is there
    if (argc >= 2 && (wcscmp(argv[1], L"stress") == 0 || wcscmp(argv[1], L"verify") == 0))
    {
        gDir = b + L"\\stress";
        CreateDirectoryW(gDir.c_str(), NULL);
        gPath = gDir + L"\\credentials.dat";
        if (wcscmp(argv[1], L"verify") == 0)
        {
            CGcStoreState st;
            std::string u = Users(&st);
            size_t n = std::count(u.begin(), u.end(), ',');
            printf("verify: state %d, %zu records (expected at least %ls)\n", (int)st, n, argv[2]);
            ListDir();
            int missing = 0, okCount = 0;
            for (const wchar_t* tg : {L"A", L"B", L"C"})
            {
                FILE* f = _wfopen((b + L"\\stress_" + tg + L"_ok.txt").c_str(), L"r");
                char line[256];
                while (f && fgets(line, sizeof(line), f))
                {
                    std::string s(line);
                    while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
                        s.pop_back();
                    okCount++;
                    if (u.find(":" + s + ",") == std::string::npos && u.find("," + s + ",") == std::string::npos)
                        missing++;
                }
                if (f)
                    fclose(f);
            }
            printf("verify: %d adds reported successful, %d of them missing from the store\n", okCount, missing);
            return missing;
        }
        if (wcscmp(argv[2], L"scan") == 0) // a "scanner": opens the store and copies briefly, no delete sharing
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
        CRITICAL_SECTION okcs;
        InitializeCriticalSection(&okcs);
        for (int t = 0; t < 4; t++)
            th.emplace_back(
                [&, t]()
                {
                    for (int i = 0; i < n; i++)
                    {
                        std::string user = tag + "t" + std::to_string(t) + "n" + std::to_string(i);
                        if (!AddUser(user.c_str()))
                            fails++;
                        else
                        {
                            EnterCriticalSection(&okcs);
                            fprintf(okf, "%s\n", user.c_str());
                            LeaveCriticalSection(&okcs);
                        }
                    }
                });
        for (auto& x : th)
            x.join();
        fclose(okf);
        printf("stress %s: %d failed updates (%d of them naming a left copy)\n", tag.c_str(), fails.load(), gLeftAtCopy.load());
        return fails.load();
    }

    printf("S0GcOwnedHere (verbatim) on a real file system without security and on NTFS\n");
    {
        const wchar_t* iso = argc > 1 ? argv[1] : L"H:\\credentials.dat.new-0011223344556677";
        CleanDir();
        AddUser("x");
        bool ntfs = GcOwnedHere(gPath);
        bool cdfs = GcOwnedHere(iso);
        wprintf(L"      NTFS %s -> %d ; %s -> %d\n", gPath.c_str(), ntfs, iso, cdfs);
        Check(ntfs, "an own file on NTFS is owned here");
        Check(cdfs, "a file on a security-less file system (CDFS here; FAT/exFAT use the same I/O-manager world descriptor) is accepted, as the code's comment and PRIVACY.md intend");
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

    printf("S2 FAT emulation: store missing, a left copy {a,b} - should be recovered like S1\n");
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
        ListDir();
        Check(u.find("a,") != std::string::npos && u.find("b,") != std::string::npos, "a and b still stored");
        Check(Exists(c) || u.find("a,") != std::string::npos, "a and b exist somewhere (store or the copy)");
        gFat = false;
    }

    printf("S3 FAT emulation: store {a} older than a left copy {a,b} (crash between the copy and the replace)\n");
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
        Check(u.find("b,") != std::string::npos || Exists(c), "b survives somewhere");
        gFat = false;
    }

    printf("S4 NTFS: a newer copy this account cannot decrypt (another DPAPI key) is deleted two writes later\n");
    {
        CleanDir();
        AddUser("a");
        SetTime(gPath, 120);
        // a DPAPI blob of other entropy = a blob whose key this session cannot use
        std::string plain = "version=1\n\nprotocol=https\nhost=example.com\nusername=z\nsecret=zz\ncreated=0\nlastused=0\nrefused=0\n";
        DATA_BLOB in = {(DWORD)plain.size(), (BYTE*)&plain[0]}, out = {0, NULL};
        BYTE other[4] = {1, 2, 3, 4};
        DATA_BLOB ent = {4, other};
        CryptProtectData(&in, L"x", &ent, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out);
        std::string data(GcStoreHeader, sizeof(GcStoreHeader) - 1);
        data.append((const char*)out.pbData, out.cbData);
        LocalFree(out.pbData);
        std::wstring c = gPath + L".new-00000000000000a4";
        HANDLE h = CreateFileW(c.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        DWORD put;
        WriteFile(h, data.data(), (DWORD)data.size(), &put, NULL);
        CloseHandle(h);
        SetTime(c, 60);
        std::string u = Users();
        printf("      read: %s (copy skipped as damaged)\n", u.c_str());
        AddUser("b");
        Sleep(1100);
        AddUser("c");
        printf("      after two writes: copy on disk: %d\n", Exists(c));
        Check(Exists(c), "an unreadable copy newer than the store is kept (as an unreadable store is)");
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
        printf("      update: %d after %lu ms\n", ok, GetTickCount() - t);
        Check(dt < 2000, "a read does not wait 10 s for a lock file that is not held by anybody");
        DeleteFileW(lp.c_str());
    }

    printf("S6 NTFS: a store whose plaintext exceeds 16 MiB is written but never read again\n");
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
        std::string u = Users(&st);
        printf("      write %d, read state %d\n", ok, (int)st);
        Check(!(ok && st == gcsUnreadable), "a write the reader would refuse is refused by the writer");
    }

    CleanDir();
    printf("\n%d FAIL\n", gFail);
    return gFail;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcgit.cpp - Git detection, discovery and the readers (contracts/git-invocation.md).

#include "precomp.h"
#include "gcgit.h"
#include "gcconfig.h"
#include "gccred.h"
#include "../../common/salsamefile.h"
#include <bcrypt.h> // 493: the stamp's SHA-256 (bcrypt.lib: gccred.cpp)

// ---------------------------------------------------------------------------
// detection (research D4)

static SRWLOCK GcGitInfoLock = SRWLOCK_INIT;
static bool GcGitInfoValid = false;
static CGcGitInfo GcGitInfoCache;

static bool GcFileExists(const std::wstring& p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static bool GcDirExists(const std::wstring& p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static std::wstring GcExpand(const std::wstring& s)
{
    DWORD n = ExpandEnvironmentStringsW(s.c_str(), NULL, 0);
    if (n == 0)
        return s;
    std::vector<WCHAR> buf(n + 1);
    ExpandEnvironmentStringsW(s.c_str(), buf.data(), n + 1);
    return buf.data();
}

// git.exe in one of the absolute folders of a PATH value ("" when none)
static std::wstring GcFindInPath(const std::wstring& pathValue)
{
    size_t p = 0;
    while (p <= pathValue.size())
    {
        size_t e = pathValue.find(L';', p);
        std::wstring dir = pathValue.substr(p, e == std::wstring::npos ? std::wstring::npos : e - p);
        // quotes and spaces around an entry, environment references of the registry value
        while (!dir.empty() && (dir.front() == L' ' || dir.front() == L'"'))
            dir.erase(0, 1);
        while (!dir.empty() && (dir.back() == L' ' || dir.back() == L'"' || dir.back() == L'\\'))
            dir.pop_back();
        dir = GcExpand(dir);
        bool absolute = dir.size() >= 3 && dir[1] == L':' && dir[2] == L'\\';
        absolute = absolute || (dir.size() > 2 && dir[0] == L'\\' && dir[1] == L'\\');
        if (absolute && GcFileExists(dir + L"\\git.exe"))
            return dir + L"\\git.exe";
        if (e == std::wstring::npos)
            break;
        p = e + 1;
    }
    return std::wstring();
}

static std::wstring GcRegPath(HKEY root, const WCHAR* key)
{
    HKEY k;
    if (RegOpenKeyExW(root, key, 0, KEY_READ, &k) != ERROR_SUCCESS)
        return std::wstring();
    DWORD type = 0, size = 0;
    std::wstring v;
    if (RegQueryValueExW(k, L"Path", NULL, &type, NULL, &size) == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) &&
        size > 0 && size < 1024 * 1024)
    {
        std::vector<WCHAR> buf(size / sizeof(WCHAR) + 2, 0);
        if (RegQueryValueExW(k, L"Path", NULL, &type, (BYTE*)buf.data(), &size) == ERROR_SUCCESS)
            v = buf.data();
    }
    RegCloseKey(k);
    return v;
}

static std::wstring GcParentDir(const std::wstring& p);

// 455 S6 / P9: a candidate runs as itself (the path every other command uses is not touched), in
// its own folder with discovery stopped above it - never in the program's current folder, which
// may be a repository whose configuration `git lfs version` would read
static CSalGitVersion GcRunVersion(const std::wstring& exe, bool lfs, bool* timedOut = nullptr)
{
    CGcRun run;
    run.Exe = exe;
    if (lfs)
        run.Args = {L"lfs", L"version"};
    else
        run.Args = {L"--version"};
    std::wstring dir = GcParentDir(exe);
    if (!dir.empty())
    {
        run.Dir = dir;
        std::wstring up = GcParentDir(dir);
        run.Env.push_back({L"GIT_CEILING_DIRECTORIES", up.empty() ? dir : up});
    }
    // 458 review round 3 (D): never waits for the user - ended after 10 s (Git for Windows reads the
    // system configuration even for --version: a file that never answers hung Options' Detect Again on
    // Tandem Commander's main thread)
    run.LimitMs = 10000;
    CGcResult r = GcRun(run);
    if (timedOut != nullptr)
        *timedOut = r.TimedOut;
    if (!r.Ok())
        return CSalGitVersion();
    return lfs ? SalGitParseLfsVersion(r.Out) : SalGitParseVersion(r.Out);
}

CGcGitInfo GcDetectGitCached()
{
    AcquireSRWLockShared(&GcGitInfoLock);
    CGcGitInfo c = GcGitInfoValid ? GcGitInfoCache : CGcGitInfo();
    if (!GcGitInfoValid)
        c.State = ggsMissing;
    ReleaseSRWLockShared(&GcGitInfoLock);
    return c;
}

CGcGitInfo GcDetectGit(bool force)
{
    AcquireSRWLockShared(&GcGitInfoLock);
    if (GcGitInfoValid && !force)
    {
        CGcGitInfo c = GcGitInfoCache;
        ReleaseSRWLockShared(&GcGitInfoLock);
        return c;
    }
    ReleaseSRWLockShared(&GcGitInfoLock);

    CGcGitInfo info;
    std::wstring exe;
    std::wstring over = GcConfigGet().Options.GitPathOverride;
    if (!over.empty() && GcFileExists(over))
        exe = over;
    if (exe.empty())
    {
        DWORD n = GetEnvironmentVariableW(L"PATH", NULL, 0);
        if (n > 0)
        {
            std::vector<WCHAR> buf(n + 1);
            GetEnvironmentVariableW(L"PATH", buf.data(), n + 1);
            exe = GcFindInPath(buf.data());
        }
    }
    // PATH changed after Tandem Commander started (Git installed meanwhile): the stored values
    if (exe.empty())
        exe = GcFindInPath(GcRegPath(HKEY_CURRENT_USER, L"Environment")); // portable: system read (the user's PATH)
    if (exe.empty())
        exe = GcFindInPath(GcRegPath(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"));
    if (exe.empty())
    {
        // installed, but not on PATH: named in the explanation, never used (Q001)
        const WCHAR* cands[] = {L"%ProgramFiles%\\Git\\cmd\\git.exe", L"%ProgramW6432%\\Git\\cmd\\git.exe",
                                L"%LOCALAPPDATA%\\Programs\\Git\\cmd\\git.exe"};
        for (const WCHAR* c : cands)
        {
            std::wstring p = GcExpand(c);
            if (GcFileExists(p))
            {
                info.State = ggsOffPath;
                info.OffPathInstall = p;
                break;
            }
        }
    }
    else
    {
        info.Path = exe;
        // (458 review round 3, D: "git lfs version" beside "git --version" - the two limits run at the
        // same time, a detection that hangs ends after one; its result counts only for a usable Git)
        CSalGitVersion lfs;
        std::thread lfsThread;
        bool lfsStarted = false;
        try
        {
            lfsThread = std::thread([&lfs, exe]()
                                    { lfs = GcRunVersion(exe, true); });
            lfsStarted = true;
        }
        catch (...)
        {
        }
        info.Version = GcRunVersion(exe, false, &info.NoAnswer);
        if (lfsThread.joinable())
            lfsThread.join();
        if (!info.Version.Valid)
            info.State = ggsMissing;
        else if (!SalGitVersionAtLeast(info.Version, SALGIT_MIN_MAJOR, SALGIT_MIN_MINOR, 0))
            info.State = ggsTooOld;
        else
        {
            info.State = ggsOk;
            info.Lfs = lfsStarted ? lfs : GcRunVersion(exe, true); // (no thread: here)
        }
    }
    if (info.State == ggsOk)
        GcSetGitExe(info.Path);
    AcquireSRWLockExclusive(&GcGitInfoLock);
    GcGitInfoCache = info;
    GcGitInfoValid = true;
    ReleaseSRWLockExclusive(&GcGitInfoLock);
    return info;
}

#ifdef _DEBUG
// 458 review round 3 (D): the test export GcTest458Detect - one detection (GcDetectGit(true)) on this
// thread as Options' Detect Again runs it, timed; the harness waits for it at most 'waitMs' and reports
// a detection still running then as hung (a system configuration that never answers: hangpipe.ps1)
extern "C" __declspec(dllexport) int GcTest458Detect(int waitMs, char* report, int reportSize)
{
    struct CShared
    {
        CGcGitInfo Info;
        DWORD Ms = 0;
    };
    auto sh = std::make_shared<CShared>();
    DWORD t0 = GetTickCount();
    std::thread t([sh, t0]()
                  {
        sh->Info = GcDetectGit(true);
        sh->Ms = GetTickCount() - t0; });
    HANDLE th = (HANDLE)t.native_handle();
    bool done = WaitForSingleObject(th, (DWORD)waitMs) == WAIT_OBJECT_0;
    std::string rep;
    if (!done)
    {
        t.detach(); // (the harness ends the process)
        rep = "detect: hung=1 waited-ms=" + std::to_string(GetTickCount() - t0) + "\n";
    }
    else
    {
        t.join();
        rep = "detect: hung=0 ms=" + std::to_string(sh->Ms) + " state=" + std::to_string((int)sh->Info.State) + " path=" +
              GcU8(sh->Info.Path) + " version=" + sh->Info.Version.Text + " lfs=" + sh->Info.Lfs.Text + "\n";
    }
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return done ? 0 : 1;
}
#endif

// ---------------------------------------------------------------------------
// discovery (research D5)

std::string GcIdentityOf(const std::wstring& path)
{
    CSalFileIdentity id;
    if (!SalGetFileIdentityW(path.c_str(), FALSE, &id) || !id.Valid)
        return std::string();
    char buf[80];
    if (id.Has128 && SalIdIsUsable(id.Id128, 16))
    {
        int n = sprintf_s(buf, "%016llx", id.Vsn64);
        for (int i = 0; i < 16; i++)
            n += sprintf_s(buf + n, sizeof(buf) - n, "%02x", id.Id128[i]);
        return buf;
    }
    if (id.Has64 && SalIdIsUsable((const BYTE*)&id.Index64, 8))
    {
        sprintf_s(buf, "%08lx%016llx", id.Vsn32, id.Index64);
        return buf;
    }
    return std::string();
}

static std::wstring GcWinPath(const std::string& gitPath)
{
    std::wstring w = GcW(SalGitToWindowsPath(gitPath));
    while (w.size() > 3 && w.back() == L'\\')
        w.pop_back();
    return w;
}

static std::wstring GcParentDir(const std::wstring& p)
{
    size_t s = p.find_last_of(L'\\');
    if (s == std::wstring::npos)
        return std::wstring();
    if (s == 2 && p.size() > 2 && p[1] == L':')
        return p.substr(0, 3);
    return p.substr(0, s);
}

static CGcDiscoverResult GcDiscoverOnce(const std::wstring& folder, const std::wstring& safeDir, CSalGitRevParse* rp,
                                        std::wstring* message, CGcCommandLog* log)
{
    CGcRun run;
    run.Dir = folder;
    run.SafeDirectory = safeDir;
    run.Untrusted = true; // nothing of the repository's configuration runs before the trust scan
    run.Log = log;
    run.Args = {L"rev-parse", L"--path-format=absolute", L"--git-dir", L"--git-common-dir", L"--is-inside-work-tree",
                L"--is-inside-git-dir", L"--is-bare-repository", L"--is-shallow-repository"};
    CGcResult r = GcRun(run);
    if (!r.Started)
    {
        *message = r.Message();
        return gdrError;
    }
    if (r.Exit != 0)
    {
        *message = r.Message();
        if (r.Err.find("dubious ownership") != std::string::npos)
            return gdrOwnership;
        if (r.Err.find("not a git repository") != std::string::npos)
            return gdrNotRepo;
        return gdrError;
    }
    std::string second;
    if (r.Out.find("\ntrue\n") != std::string::npos || r.Out.find("\ntrue\r\n") != std::string::npos)
    {
        std::vector<std::string> lines = SalGitLines(r.Out);
        if (lines.size() >= 3 && lines[2] == "true")
        {
            run.Args = {L"rev-parse", L"--path-format=absolute", L"--show-toplevel", L"--show-superproject-working-tree"};
            CGcResult r2 = GcRun(run);
            if (r2.Ok())
                second = r2.Out;
        }
    }
    *rp = SalGitParseRevParse(r.Out, second);
    if (!rp->Valid)
    {
        *message = GcW(r.Out);
        return gdrError;
    }
    return gdrOk;
}

CGcDiscoverResult GcDiscover(const std::wstring& folder, const std::wstring& safeDir, CGcRepoPaths* out,
                             std::wstring* message, CGcCommandLog* log)
{
    CSalGitRevParse rp;
    CGcDiscoverResult res = GcDiscoverOnce(folder, safeDir, &rp, message, log);
    if (res != gdrOk)
        return res;
    std::wstring panelTop; // 455 H1: the folder's own spelling of the top level
    if (rp.InsideWorkTree && !rp.Bare)
    {
        CGcRun run;
        run.Dir = folder;
        run.SafeDirectory = safeDir;
        run.Untrusted = true;
        run.Log = log;
        run.Args = {L"rev-parse", L"--show-prefix"};
        CGcResult pr = GcRun(run);
        if (pr.Ok())
            panelTop = SalGitPanelTop(folder, GcW(SalGitTrimEol(pr.Out)));
    }
    if (!rp.InsideWorkTree && !rp.Bare && rp.InsideGitDir)
    {
        // started inside a .git folder: the work tree that owns it
        std::wstring gitDir = GcWinPath(rp.GitDir);
        std::wstring work;
        std::wstring gitdirFile = gitDir + L"\\gitdir"; // a linked worktree's administrative folder
        if (GcFileExists(gitdirFile))
        {
            // 455 P9: read whole (a long path does not fit 4 KiB; a cut one named another folder)
            HANDLE h = CreateFileW(gitdirFile.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE)
            {
                LARGE_INTEGER size;
                if (GetFileSizeEx(h, &size) && size.QuadPart > 0 && size.QuadPart <= 64 * 1024)
                {
                    std::string text((size_t)size.QuadPart, '\0');
                    DWORD n = 0;
                    if (ReadFile(h, text.data(), (DWORD)text.size(), &n, NULL) && n == text.size())
                        work = GcParentDir(GcWinPath(SalGitTrimEol(text)));
                }
                CloseHandle(h);
            }
        }
        else
        {
            size_t s = gitDir.find_last_of(L'\\');
            if (s != std::wstring::npos && _wcsicmp(gitDir.c_str() + s + 1, L".git") == 0)
                work = GcParentDir(gitDir);
        }
        if (work.empty())
        {
            *message = GcW(rp.GitDir);
            return gdrNotRepo;
        }
        res = GcDiscoverOnce(work, safeDir, &rp, message, log);
        if (res != gdrOk)
            return res;
    }
    out->GitDir = GcWinPath(rp.GitDir);
    out->CommonDir = GcWinPath(rp.CommonDir);
    out->Bare = rp.Bare;
    out->Shallow = rp.Shallow;
    out->TopLevel = rp.Bare ? out->GitDir : GcWinPath(rp.TopLevel);
    out->SuperProject = rp.SuperProject.empty() ? std::wstring() : GcWinPath(rp.SuperProject);
    out->LinkedWorktree = _wcsicmp(out->GitDir.c_str(), out->CommonDir.c_str()) != 0;
    out->Identity = GcIdentityOf(out->TopLevel);
    out->PanelTop.clear();
    if (!panelTop.empty() && !out->Bare &&
        CompareStringOrdinal(panelTop.c_str(), (int)panelTop.size(), out->TopLevel.c_str(), (int)out->TopLevel.size(), TRUE) != CSTR_EQUAL)
        out->PanelTop = panelTop;
    if (out->TopLevel.empty())
    {
        *message = GcW(rp.GitDir);
        return gdrNotRepo;
    }
    return gdrOk;
}

// ---------------------------------------------------------------------------
// repository state files

static std::string GcReadSmallFile(const std::wstring& p)
{
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::string();
    char buf[1024];
    DWORD n = 0;
    std::string s;
    if (ReadFile(h, buf, sizeof(buf), &n, NULL))
        s.assign(buf, n);
    CloseHandle(h);
    return SalGitTrimEol(s);
}

CGcRepoState GcReadRepoState(const CGcRepoPaths& p)
{
    CGcRepoState s;
    const std::wstring& g = p.GitDir;
    s.Merge = GcFileExists(g + L"\\MERGE_HEAD");
    s.CherryPick = GcFileExists(g + L"\\CHERRY_PICK_HEAD");
    s.Revert = GcFileExists(g + L"\\REVERT_HEAD");
    s.Bisect = GcFileExists(g + L"\\BISECT_LOG");
    if (GcDirExists(g + L"\\rebase-merge"))
    {
        s.Rebase = true;
        s.RebaseInteractive = GcFileExists(g + L"\\rebase-merge\\interactive");
        s.RebaseStep = atoi(GcReadSmallFile(g + L"\\rebase-merge\\msgnum").c_str());
        s.RebaseTotal = atoi(GcReadSmallFile(g + L"\\rebase-merge\\end").c_str());
        s.RebaseHeadName = GcReadSmallFile(g + L"\\rebase-merge\\head-name");
    }
    else if (GcDirExists(g + L"\\rebase-apply"))
    {
        s.Rebase = !GcFileExists(g + L"\\rebase-apply\\applying");
        s.RebaseStep = atoi(GcReadSmallFile(g + L"\\rebase-apply\\next").c_str());
        s.RebaseTotal = atoi(GcReadSmallFile(g + L"\\rebase-apply\\last").c_str());
        s.RebaseHeadName = GcReadSmallFile(g + L"\\rebase-apply\\head-name");
    }
    if (s.Merge || s.CherryPick || s.Revert)
    {
        // the first line that is not a comment: what Continue commits with (V2-13)
        std::string m = GcReadSmallFile(g + L"\\MERGE_MSG");
        size_t pos = 0;
        while (pos < m.size())
        {
            size_t e = m.find('\n', pos);
            std::string l = m.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (!l.empty() && l[0] != '#')
            {
                s.OpMessage = l;
                break;
            }
            if (e == std::string::npos)
                break;
            pos = e + 1;
        }
    }
    // 455 G1: a queue of picks or reverts (`git cherry-pick A..B` stopped and the stopped one
    // committed) is an operation in progress too - Continue / Abort stay offered
    if (!s.Rebase)
    {
        std::wstring todo = p.GitDir + L"\\sequencer\\todo";
        HANDLE h = CreateFileW(todo.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE)
        {
            char buf[4096];
            DWORD n = 0;
            if (ReadFile(h, buf, sizeof(buf), &n, NULL))
                s.Sequencer = SalGitSequencerKind(std::string(buf, n));
            CloseHandle(h);
        }
        if (s.Sequencer == 'p')
            s.CherryPick = true;
        else if (s.Sequencer == 'r')
            s.Revert = true;
    }
    s.Sparse = GcFileExists(p.GitDir + L"\\info\\sparse-checkout");
    s.CommitGraph = GcFileExists(p.CommonDir + L"\\objects\\info\\commit-graph") ||
                    GcDirExists(p.CommonDir + L"\\objects\\info\\commit-graphs");
    return s;
}

// ---------------------------------------------------------------------------
// trust scan (research D17)

// 493: the stamp of what a trust scan read (CGcTrustWatch)
static std::wstring GcStampPath(const std::wstring& p)
{
    if (p.size() < 240 || p.compare(0, 4, L"\\\\?\\") == 0)
        return p;
    if (p.compare(0, 2, L"\\\\") == 0)
        return L"\\\\?\\UNC\\" + p.substr(2);
    return L"\\\\?\\" + p;
}

static std::string GcStampHex(const unsigned char* b, size_t n)
{
    static const char hx[] = "0123456789abcdef";
    std::string r;
    for (size_t i = 0; i < n; i++)
    {
        r += hx[b[i] >> 4];
        r += hx[b[i] & 15];
    }
    return r;
}

// SHA-256 of a whole file up to 1 MiB ("" = not read: larger, or it could not be read)
static std::string GcStampDigest(const std::wstring& path, ULONGLONG size)
{
    if (size > 1024 * 1024)
        return std::string();
    HANDLE h = CreateFileW(GcStampPath(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::string();
    std::vector<unsigned char> data((size_t)size + 1);
    DWORD got = 0;
    BOOL ok = ReadFile(h, data.data(), (DWORD)data.size(), &got, NULL);
    CloseHandle(h);
    if (!ok)
        return std::string();
    unsigned char out[32];
    // (the pseudo-handle: nothing to open or close - an open per stamp cost about 0.5 ms; review 2, N-C)
    NTSTATUS st = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, data.data(), got, out, 32);
    SecureZeroMemory(data.data(), data.size()); // (a configuration may hold an inline helper's password)
    return st == 0 ? GcStampHex(out, 32) + ":" + std::to_string(got) : std::string();
}

static std::string GcStampTimes(const FILETIME& w, const FILETIME& c)
{
    char v[64];
    sprintf_s(v, "%08lx%08lx/%08lx%08lx", w.dwHighDateTime, w.dwLowDateTime, c.dwHighDateTime, c.dwLowDateTime);
    return v;
}

static std::string GcStampFile(const std::wstring& path, bool digest)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(GcStampPath(path).c_str(), GetFileExInfoStandard, &a))
    {
        DWORD e = GetLastError();
        return "-" + std::to_string(e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? 0 : (int)e);
    }
    ULONGLONG size = ((ULONGLONG)a.nFileSizeHigh << 32) | a.nFileSizeLow;
    std::string r = std::to_string(a.dwFileAttributes) + "|" + std::to_string(size) + "|" + GcStampTimes(a.ftLastWriteTime, a.ftCreationTime);
    if (digest && (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        r += "|" + GcStampDigest(path, size);
    return r;
}

static std::string GcStampDir(const std::wstring& path)
{
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(GcStampPath(path + L"\\*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return "-" + std::to_string(GetLastError());
    std::vector<std::string> entries;
    do
    {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
            continue;
        // (Git never runs a sample - git init writes 14 of them; one renamed to a hook is a new name)
        size_t n = wcslen(fd.cFileName);
        if (n > 7 && _wcsicmp(fd.cFileName + n - 7, L".sample") == 0)
            continue;
        entries.push_back(GcU8(fd.cFileName) + "|" + std::to_string(fd.dwFileAttributes) + "|" +
                          std::to_string(((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow) + "|" +
                          GcStampTimes(fd.ftLastWriteTime, fd.ftCreationTime));
    } while (FindNextFileW(f, &fd));
    FindClose(f);
    std::sort(entries.begin(), entries.end());
    std::string r;
    for (const std::string& e : entries)
        r += e + "/";
    return r;
}

// the names of the folders in 'path' (a module that appears; files and times do not count)
static std::string GcStampNames(const std::wstring& path)
{
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(GcStampPath(path + L"\\*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return "-" + std::to_string(GetLastError());
    std::vector<std::string> entries;
    do
    {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
            continue;
        entries.push_back(GcU8(fd.cFileName) + ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ? "|r" : ""));
    } while (FindNextFileW(f, &fd));
    FindClose(f);
    std::sort(entries.begin(), entries.end());
    std::string r;
    for (const std::string& e : entries)
        r += e + "/";
    return r;
}

// a submodule's ".git" (review 1 of 493, S1): whether it exists and its kind - a folder by its kind
// alone (its times change with every Git run inside), a file ("gitdir: ...") as a file
static std::string GcStampEntry(const std::wstring& path, bool digest)
{
    DWORD attr = GetFileAttributesW(GcStampPath(path).c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0)
        return "d" + std::to_string(attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
    return GcStampFile(path, digest);
}

// 493 (review 3, S1): a ref file as "onbranch:" sees it - missing, an object id ("o": a commit does
// not change it) or a symbolic ref with its target ('target' receives it, else empty)
static std::string GcStampRef(const std::wstring& path, std::string* target)
{
    if (target != nullptr)
        target->clear();
    HANDLE h = CreateFileW(GcStampPath(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        DWORD e = GetLastError();
        return "-" + std::to_string(e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? 0 : (int)e);
    }
    char buf[1024];
    DWORD got = 0;
    BOOL ok = ReadFile(h, buf, sizeof(buf), &got, NULL);
    CloseHandle(h);
    if (!ok)
        return "?";
    std::string c(buf, got);
    if (c.compare(0, 4, "ref:") != 0)
        return got >= sizeof(buf) ? "?" : "o";
    size_t b = c.find_first_not_of(" \t", 4);
    size_t e = c.find_last_not_of(" \t\r\n");
    std::string t = b == std::string::npos || e == std::string::npos || e < b ? std::string() : c.substr(b, e - b + 1);
    if (target != nullptr)
        *target = t;
    return "r:" + t;
}

static std::string GcStampItem(char kind, const std::wstring& path, bool digest)
{
    std::string v = kind == 'F'   ? GcStampFile(path, digest)
                    : kind == 'E' ? GcStampEntry(path, digest)
                    : kind == 'N' ? GcStampNames(path)
                    : kind == 'R' ? GcStampRef(path, nullptr)
                                  : GcStampDir(path);
    return std::string(1, kind) + GcU8(path) + "=" + v + "\n";
}

void CGcTrustWatch::File(const std::wstring& path)
{
    Items.push_back({'F', path});
    Quick += GcStampItem('F', path, false);
    Stamp += GcStampItem('F', path, true);
}

void CGcTrustWatch::Entry(const std::wstring& path)
{
    Items.push_back({'E', path});
    Quick += GcStampItem('E', path, false);
    Stamp += GcStampItem('E', path, true);
}

std::string CGcTrustWatch::Ref(const std::wstring& path)
{
    Items.push_back({'R', path});
    std::string target;
    std::string it = "R" + GcU8(path) + "=" + GcStampRef(path, &target) + "\n";
    Quick += it;
    Stamp += it;
    return target;
}

void CGcTrustWatch::Dir(const std::wstring& path)
{
    Items.push_back({'D', path});
    std::string it = GcStampItem('D', path, false);
    Quick += it;
    Stamp += it;
}

void CGcTrustWatch::Names(const std::wstring& path)
{
    Items.push_back({'N', path});
    std::string it = GcStampItem('N', path, false);
    Quick += it;
    Stamp += it;
}

// the stamp of the same items now
static std::string GcStampNow(const std::vector<std::pair<char, std::wstring>>& items, bool digest)
{
    std::string r;
    for (const auto& it : items)
        r += GcStampItem(it.first, it.second, digest);
    return r;
}

// the hooks Git runs in a repository: `core.hooksPath` when it names a folder (relative = from
// the work tree's top), else <common dir>\hooks; each hook with "<size>:<last write>" (455 S4: a
// replaced hook is another finding)
static std::wstring GcHooksDir(const std::vector<std::pair<std::string, std::string>>& cfg, const std::wstring& top,
                               const std::wstring& commonDir)
{
    std::wstring dir = commonDir + L"\\hooks";
    for (auto& kv : cfg)
        if (SalGitLower(kv.first) == "core.hookspath" && !kv.second.empty())
        {
            std::wstring v = GcW(SalGitToWindowsPath(kv.second));
            if (_wcsicmp(v.c_str(), L"NUL") == 0 || kv.second == "/dev/null")
                dir.clear();
            else if (v.size() >= 2 && (v[1] == L':' || (v[0] == L'\\' && v[1] == L'\\')))
                dir = v;
            else if (!v.empty() && v[0] == L'~')
                dir = v; // (the user's folder: not the repository's; listed when it exists)
            else
                dir = top + L"\\" + v;
        }
    return dir;
}

static std::vector<std::pair<std::string, std::string>> GcListHooks(const std::vector<std::pair<std::string, std::string>>& cfg,
                                                                    const std::wstring& top, const std::wstring& commonDir,
                                                                    CGcTrustWatch* watch)
{
    std::wstring dir = GcHooksDir(cfg, top, commonDir);
    std::vector<std::pair<std::string, std::string>> hooks;
    if (dir.empty())
        return hooks;
    if (watch != nullptr)
        watch->Dir(dir); // 493 (before the listing)
    std::wstring pat = dir + L"\\*";
    if (pat.size() >= 240 && pat.compare(0, 4, L"\\\\?\\") != 0)
        pat = L"\\\\?\\" + pat;
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(pat.c_str(), &fd);
    if (f != INVALID_HANDLE_VALUE)
    {
        do
        {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            {
                char v[64];
                sprintf_s(v, "%llu:%08lx%08lx", ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow,
                          fd.ftLastWriteTime.dwHighDateTime, fd.ftLastWriteTime.dwLowDateTime);
                hooks.push_back({GcU8(fd.cFileName), v});
            }
        } while (FindNextFileW(f, &fd));
        FindClose(f);
    }
    return hooks;
}

// TRUE when a component of 'path' below 'base' is a reparse point (a junction or a link may lead
// the scan somewhere Git does not go, or Git somewhere the scan did not look)
static bool GcReparseBelow(const std::wstring& base, const std::wstring& rel)
{
    std::wstring cur = base;
    size_t pos = 0;
    while (pos < rel.size())
    {
        size_t e = rel.find_first_of(L"\\/", pos);
        cur += L"\\" + rel.substr(pos, e == std::wstring::npos ? std::wstring::npos : e - pos);
        std::wstring q = cur.size() >= 240 && cur.compare(0, 4, L"\\\\?\\") != 0 ? L"\\\\?\\" + cur : cur;
        DWORD a = GetFileAttributesW(q.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            return true;
        if (e == std::wstring::npos)
            break;
        pos = e + 1;
    }
    return false;
}

// 493 (review 1, S3): does a configuration listing hold an include (in force or not)?
static bool GcConfigHasInclude(const std::vector<std::pair<std::string, std::string>>& cfg)
{
    for (const auto& kv : cfg)
    {
        std::string k = SalGitLower(kv.first);
        if (k == "include.path" || (k.size() > 15 && k.compare(0, 10, "includeif.") == 0 && SalGitEndsWith(k, ".path")))
            return true;
    }
    return false;
}

// a path as the file system names it ("..\" resolved: a long path's "\\?\" form takes it literally)
static std::wstring GcFullPath(const std::wstring& p)
{
    DWORD n = GetFullPathNameW(p.c_str(), 0, NULL, NULL);
    if (n == 0)
        return p;
    std::wstring r(n, L'\0');
    DWORD m = GetFullPathNameW(p.c_str(), n, &r[0], NULL);
    if (m == 0 || m >= n)
        return p;
    r.resize(m);
    return r;
}

// 493 (review 1, S3): the files the repository's own configuration includes - also those not in force
// or missing now - and the files holding the includes are stamped, and HEAD's chain of symbolic refs
// for an "onbranch:" condition; so a tab with an include needs no full scan before every batch. FALSE =
// an include the stamp cannot follow (a "hasconfig:" or unknown condition, a "~" or "%(prefix)" path,
// "onbranch:" in a reftable repository or through a chain it cannot follow, a listing that failed):
// such a tab scans in full at every batch start (455 D-F1)
// 493 (review 2): the include entries of a configuration listing ("<lower-case key>\n<value>",
// sorted, each once) - what GcStampIncludes listed is compared with what the scan read after the stamp
static std::vector<std::string> GcIncludeEntries(const std::vector<std::pair<std::string, std::string>>& cfg)
{
    std::vector<std::string> r;
    for (const auto& kv : cfg)
    {
        std::string k = SalGitLower(kv.first);
        if (k == "include.path" || (k.size() > 15 && k.compare(0, 10, "includeif.") == 0 && SalGitEndsWith(k, ".path")))
            r.push_back(k + "\n" + kv.second);
    }
    std::sort(r.begin(), r.end());
    r.erase(std::unique(r.begin(), r.end()), r.end());
    return r;
}

static bool GcConfigTrue(const std::vector<std::pair<std::string, std::string>>& cfg, const char* key)
{
    bool v = false;
    for (const auto& kv : cfg)
        if (SalGitLower(kv.first) == key)
        {
            std::string x = SalGitLower(kv.second);
            v = x == "true" || x == "yes" || x == "on" || x == "1";
        }
    return v;
}

// 493 (review 3, S1): the branch "onbranch:" compares is where HEAD leads through every symbolic ref:
// each ref file of that chain is stamped ('R': a symbolic ref's target, not the commit an object id
// names - a commit does not rescan). FALSE = a chain the stamp cannot follow (too long, an odd name)
static bool GcStampHeadChain(const CGcRepoPaths& p, CGcTrustWatch* watch)
{
    std::wstring path = p.GitDir + L"\\HEAD";
    for (int i = 0; i < 8; i++)
    {
        std::string t = watch->Ref(path);
        if (t.empty())
            return true; // (an object id, or missing: the chain ends here)
        if (t.compare(0, 5, "refs/") != 0 || t.find("..") != std::string::npos || t.find_first_of("\\:") != std::string::npos ||
            t.find("//") != std::string::npos || t.back() == '/')
            return false;
        bool perWorktree = t.compare(0, 14, "refs/worktree/") == 0 || t.compare(0, 12, "refs/bisect/") == 0 ||
                           t.compare(0, 15, "refs/rewritten/") == 0;
        path = (perWorktree ? p.GitDir : p.CommonDir) + L"\\" + GcW(SalGitToWindowsPath(t));
    }
    return false;
}

static bool GcStampIncludes(const CGcRepoCtx& ctx, const CGcRepoPaths& p, const std::vector<std::pair<std::string, std::string>>& cfg,
                            CGcTrustWatch* watch, std::vector<std::string>* listed)
{
    bool ok = true;
    // review 2 (S-B): a reftable repository's HEAD file never changes on a switch - "onbranch:" there
    // is followed by the full scan. Review 3 (M1): Git takes extensions.refStorage from the repository's
    // own file only, the listing has the includes too - any value but "files" anywhere, or a reftable
    // folder, counts as reftable (an include cannot switch the guard off)
    bool filesRefs = GetFileAttributesW(GcStampPath(p.CommonDir + L"\\reftable").c_str()) == INVALID_FILE_ATTRIBUTES &&
                     GetFileAttributesW(GcStampPath(p.GitDir + L"\\reftable").c_str()) == INVALID_FILE_ATTRIBUTES;
    for (const auto& kv : cfg)
        if (SalGitLower(kv.first) == "extensions.refstorage" && SalGitLower(kv.second) != "files")
            filesRefs = false;
    bool headStamped = false;
    // review 2 (N-B): the worktree level exists only with extensions.worktreeConfig (else Git refuses it)
    std::vector<const wchar_t*> levels = {L"--local"};
    if (GcConfigTrue(cfg, "extensions.worktreeconfig"))
        levels.push_back(L"--worktree");
    for (const wchar_t* level : levels)
    {
        CGcResult r = GcRun(ctx.Make({L"config", level, L"--includes", L"--show-origin", L"-z", L"--get-regexp", L"^include(if\\..*)?\\.path$"}));
        if (r.Started && r.Exit == 1 && r.Out.empty())
            continue; // (no include at that level)
        if (!r.Ok())
        {
            ok = false;
            continue;
        }
        std::vector<std::string> parts = SalGitSplit(r.Out, '\0');
        if (!parts.empty() && parts.back().empty())
            parts.pop_back();
        if (parts.size() % 2 != 0)
            ok = false;
        for (size_t i = 0; i + 1 < parts.size(); i += 2)
        {
            const std::string& origin = parts[i];
            const std::string& kv = parts[i + 1];
            size_t nl = kv.find('\n');
            if (origin.compare(0, 5, "file:") != 0 || nl == std::string::npos)
            {
                ok = false;
                continue;
            }
            std::string key = SalGitLower(kv.substr(0, nl));
            listed->push_back(key + "\n" + kv.substr(nl + 1));
            if (key != "include.path")
            {
                std::string cond = key.size() > 15 ? key.substr(10, key.size() - 15) : std::string();
                if (cond.compare(0, 7, "gitdir:") == 0 || cond.compare(0, 9, "gitdir/i:") == 0)
                    ; // (the repository's place: fixed for the tab)
                else if (cond.compare(0, 9, "onbranch:") == 0 && filesRefs)
                {
                    if (!headStamped && !GcStampHeadChain(p, watch))
                        ok = false;
                    headStamped = true;
                }
                else
                    ok = false;
            }
            std::wstring o = GcW(SalGitToWindowsPath(origin.substr(5)));
            if (!(o.size() >= 2 && (o[1] == L':' || (o[0] == L'\\' && o[1] == L'\\'))))
                o = ctx.Top + L"\\" + o;
            o = GcFullPath(o);
            watch->File(o); // (an included file that holds a further include)
            std::wstring v = GcW(SalGitToWindowsPath(kv.substr(nl + 1)));
            std::wstring target;
            if (v.size() >= 2 && (v[1] == L':' || (v[0] == L'\\' && v[1] == L'\\')))
                target = v;
            else if (!v.empty() && v[0] != L'\\' && v[0] != L'~' && v[0] != L'%')
            {
                size_t s = o.find_last_of(L'\\');
                target = (s == std::wstring::npos ? o : o.substr(0, s)) + L"\\" + v;
            }
            if (target.empty())
            {
                ok = false;
                continue;
            }
            watch->File(GcFullPath(target));
        }
    }
    std::sort(listed->begin(), listed->end());
    listed->erase(std::unique(listed->begin(), listed->end()), listed->end());
    return ok;
}

std::vector<CSalGitTrustFinding> GcTrustScan(const CGcRepoCtx& ctxIn, const CGcRepoPaths& p, CGcTrustWatch* watch)
{
    CGcRepoCtx ctx = ctxIn;
    ctx.Untrusted = true;
    ctx.Live.reset(); // 493: the scan's own runs are never checked (no recursion)
    std::vector<CSalGitTrustFinding> findings;
    std::vector<std::wstring> scanned; // common folders whose configuration was read
    int configs = 0;
    bool incomplete = false;
    // 458 review round 4 (note a): a configuration's values may hold a secret (an inline helper's password):
    // the listing, its parse and the pairs are wiped once read - no unwiped copy is freed
    auto readConfig = [&](const CGcRepoCtx& c, std::vector<std::vector<std::wstring>> calls)
    {
        std::vector<std::pair<std::string, std::string>> cfg;
        for (auto& args : calls)
        {
            CGcResult res = GcRun(c.Make(args));
            if (res.Ok())
            {
                std::vector<CSalGitConfigEntry> entries = SalGitParseConfigZ(res.Out);
                for (CSalGitConfigEntry& e : entries)
                {
                    bool have = false;
                    for (const auto& kv : cfg)
                        if (kv.first == e.Key && kv.second == e.Value)
                        {
                            have = true;
                            break;
                        }
                    if (!have)
                        cfg.emplace_back(e.Key, e.Value);
                    GcWipe(e.Key);
                    GcWipe(e.Value);
                }
            }
            GcWipe(res.Out);
        }
        return cfg;
    };
    auto wipeConfig = [](std::vector<std::pair<std::string, std::string>>& cfg)
    {
        for (auto& kv : cfg)
        {
            GcWipe(kv.first);
            GcWipe(kv.second);
        }
    };
    auto add = [&](std::vector<CSalGitTrustFinding>&& f)
    {
        for (auto& x : f)
            findings.push_back(std::move(x)); // (moved: a finding's value may hold a secret - no copy freed unwiped)
    };
    auto marker = [&](const char* key, const std::wstring& what, const std::string& where)
    {
        CSalGitTrustFinding f;
        f.Key = key;
        f.Value = GcU8(what);
        f.Where = where;
        for (auto& x : findings)
            if (x.Key == f.Key && x.Value == f.Value && x.Where == f.Where)
                return;
        findings.push_back(f);
    };
    // the repository itself: .git/config and (extensions.worktreeConfig) config.worktree
    {
        if (watch != nullptr) // 493 (stamped before they are read)
        {
            watch->File(p.CommonDir + L"\\config");
            watch->File(p.GitDir + L"\\config.worktree");
        }
        std::vector<std::vector<std::wstring>> reads = {{L"config", L"--local", L"--list", L"-z", L"--includes"},
                                                        {L"config", L"--worktree", L"--list", L"-z", L"--includes"}};
        auto cfg = readConfig(ctx, reads);
        if (watch != nullptr && GcConfigHasInclude(cfg))
        {
            // 493 (review 1, S3): the included files are stamped instead of a full scan per batch.
            // Review 2 (S-A): stamped before the configuration the decision rests on is read - it is
            // read again after the stamp; an include that came or went in between (the listing and
            // the read differ) leaves the tab to the full scan
            std::vector<std::string> listed;
            if (!GcStampIncludes(ctx, p, cfg, watch, &listed))
                watch->Full = true;
            else
            {
                wipeConfig(cfg);
                cfg = readConfig(ctx, reads);
                if (GcIncludeEntries(cfg) != listed)
                    watch->Full = true;
            }
            for (std::string& l : listed)
                GcWipe(l);
        }
        if (watch != nullptr)
            watch->TopHooks = GcHooksDir(cfg, p.TopLevel, p.CommonDir); // (review 2, N-A)
        add(SalGitTrustFindingsAt(cfg, GcListHooks(cfg, p.TopLevel, p.CommonDir, watch), ""));
        wipeConfig(cfg);
        scanned.push_back(p.CommonDir);
        configs++;
    }
    // 455 S1: the submodules Git enters (the gitlinks of the index, initialized ones), with their
    // own configuration and hooks, nested; Git runs in each of them for `status` and `diff`
    struct CSub
    {
        std::wstring Top;
        std::string Where;
        int Depth;
    };
    std::vector<CSub> todo;
    if (!p.Bare)
        todo.push_back({p.TopLevel, "", 0});
    while (!todo.empty())
    {
        CSub cur = todo.back();
        todo.pop_back();
        CGcRepoCtx c = ctx;
        c.Top = cur.Top;
        CGcResult ls = GcRun(c.Make({L"ls-files", L"-s", L"-z"}));
        if (!ls.Ok())
        {
            if (cur.Depth > 0)
                marker(SALGIT_SCAN_UNRESOLVED, cur.Top, cur.Where);
            continue;
        }
        for (const std::string& path : SalGitParseGitlinks(ls.Out))
        {
            std::wstring rel = GcW(SalGitToWindowsPath(path));
            std::wstring dir = cur.Top + L"\\" + rel;
            std::string where = cur.Where.empty() ? path : cur.Where + "/" + path;
            std::wstring dotGit = dir + L"\\.git";
            std::wstring q = dotGit.size() >= 240 && dotGit.compare(0, 4, L"\\\\?\\") != 0 ? L"\\\\?\\" + dotGit : dotGit;
            if (watch != nullptr)
                watch->Entry(dotGit); // 493 (review 1, S1): a ".git" made later makes Git enter it
            if (GetFileAttributesW(q.c_str()) == INVALID_FILE_ATTRIBUTES)
                continue; // not initialized: Git does not enter it
            if (GcReparseBelow(cur.Top, rel + L"\\.git"))
            {
                marker(SALGIT_SCAN_REPARSE, dir, where);
                continue;
            }
            if (cur.Depth + 1 > 8 || configs >= 200)
            {
                incomplete = true;
                continue;
            }
            CGcRepoCtx sc = ctx;
            sc.Top = dir;
            CGcResult rp = GcRun(sc.Make({L"rev-parse", L"--path-format=absolute", L"--git-dir", L"--git-common-dir"}));
            std::vector<std::string> lines = SalGitLines(rp.Out);
            if (!rp.Ok() || lines.size() < 2)
            {
                marker(SALGIT_SCAN_UNRESOLVED, dir, where);
                continue;
            }
            std::wstring common = GcWinPath(lines[1]);
            bool seen = false;
            for (auto& x : scanned)
                if (_wcsicmp(x.c_str(), common.c_str()) == 0)
                    seen = true;
            if (!seen)
            {
                if (watch != nullptr) // 493
                {
                    watch->File(common + L"\\config");
                    watch->File(GcWinPath(lines[0]) + L"\\config.worktree");
                }
                auto cfg = readConfig(sc, {{L"config", L"--local", L"--list", L"-z", L"--includes"},
                                           {L"config", L"--worktree", L"--list", L"-z", L"--includes"}});
                add(SalGitTrustFindingsAt(cfg, GcListHooks(cfg, dir, common, watch), where));
                if (watch != nullptr && GcConfigHasInclude(cfg))
                    watch->Full = true; // 493 (review 1, S3: a submodule's include - scanned in full)
                wipeConfig(cfg);
                scanned.push_back(common);
                configs++;
            }
            todo.push_back({dir, where, cur.Depth + 1});
        }
    }
    // the configurations under .git/modules (submodules not checked out now, nested): a later
    // `submodule update` enters them (review:449)
    struct CModDir
    {
        std::wstring first;
        int second;    // depth
        bool Inside;   // 493: inside a module's own Git folder (objects, refs, ...), not its "modules"
        bool IsModule; // a module's Git folder (config + HEAD)
    };
    std::vector<CModDir> dirs = {{p.CommonDir + L"\\modules", 0, false, false}};
    while (!dirs.empty())
    {
        CModDir d = dirs.back();
        dirs.pop_back();
        // 493: a module that appears later - the names of the folders that can hold one (before the
        // listing); the inside of a module's Git folder changes with every Git run there and holds none
        if (watch != nullptr && !d.Inside)
            watch->Names(d.first);
        std::wstring pat = d.first + L"\\*";
        if (pat.size() >= 240 && pat.compare(0, 4, L"\\\\?\\") != 0)
            pat = L"\\\\?\\" + pat;
        WIN32_FIND_DATAW md;
        HANDLE mf = FindFirstFileW(pat.c_str(), &md);
        if (mf == INVALID_HANDLE_VALUE)
            continue;
        do
        {
            if ((md.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || wcscmp(md.cFileName, L".") == 0 || wcscmp(md.cFileName, L"..") == 0)
                continue;
            std::wstring sub = d.first + L"\\" + md.cFileName;
            std::string where = "modules/" + GcU8(sub.substr(p.CommonDir.size() + 9));
            for (auto& ch : where)
                if (ch == '\\')
                    ch = '/';
            if ((md.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            {
                marker(SALGIT_SCAN_REPARSE, sub, where); // 455 S1: fail closed, never skipped silently
                continue;
            }
            bool isModule = GcFileExists(sub + L"\\config") && GcFileExists(sub + L"\\HEAD");
            if (isModule)
            {
                bool seen = false;
                for (auto& x : scanned)
                    if (_wcsicmp(x.c_str(), sub.c_str()) == 0)
                        seen = true;
                if (!seen)
                {
                    if (configs >= 200)
                    {
                        incomplete = true;
                        break;
                    }
                    std::vector<std::pair<std::string, std::string>> cfg;
                    if (watch != nullptr)
                        watch->File(sub + L"\\config"); // 493
                    CGcResult res = GcRun(ctx.Make({L"config", L"--file", sub + L"\\config", L"--list", L"-z", L"--includes"}));
                    if (res.Ok())
                    {
                        std::vector<CSalGitConfigEntry> entries = SalGitParseConfigZ(res.Out);
                        cfg.reserve(entries.size());
                        for (CSalGitConfigEntry& e : entries)
                        {
                            cfg.emplace_back(e.Key, e.Value);
                            GcWipe(e.Key);
                            GcWipe(e.Value);
                        }
                    }
                    GcWipe(res.Out);
                    add(SalGitTrustFindingsAt(cfg, GcListHooks(cfg, sub, sub, watch), where));
                    if (watch != nullptr && GcConfigHasInclude(cfg))
                        watch->Full = true; // 493 (review 1, S3)
                    wipeConfig(cfg);
                    scanned.push_back(sub);
                    configs++;
                }
            }
            if (d.second < 8)
                dirs.push_back({sub, d.second + 1, d.Inside || (d.IsModule && _wcsicmp(md.cFileName, L"modules") != 0), isModule});
            else
                incomplete = true;
        } while (FindNextFileW(mf, &md));
        FindClose(mf);
    }
    if (incomplete)
        marker(SALGIT_SCAN_INCOMPLETE, std::wstring(), "");
    return findings;
}

void GcTrustApply(CGcTrustLive& live, CGcRun& run)
{
    std::lock_guard<std::mutex> g(live.Lock);
    if (!live.State.Untrusted)
        return;
    run.Untrusted = true;
    for (const std::string& v8 : live.State.Neutralize)
    {
        std::wstring v = GcW(v8);
        if (std::find(run.Neutralize.begin(), run.Neutralize.end(), v) == run.Neutralize.end())
            run.Neutralize.push_back(v);
    }
}

// 493: the stamp compared and, after a scan, the tab's state updated. 'mode': 0 = before a run (sizes,
// times, folder entries: a few file-system calls), 1 = before a batch (also the configuration files'
// SHA-256 - an edit that kept the size and put the old time back), 2 = the whole scan anyway (an
// include). FALSE = the scan was stopped by 'cancel' (nothing of it is kept - the next check scans again)
static bool GcTrustCheck(CGcTrustLive& live, CGcCommandLog* log, CGcCancel* cancel, int mode)
{
    std::lock_guard<std::mutex> scan(live.ScanLock); // (a second run of the tab waits, then sees the new stamp)
    ULONGLONG began = GetTickCount64();
    if (mode < 2)
    {
        std::vector<std::pair<char, std::wstring>> items;
        std::string stamp;
        {
            std::lock_guard<std::mutex> g(live.Lock);
            // (the runs of one batch follow each other within milliseconds - the batch began with a
            // check: a run's check right after another is skipped, measured cost in fix-log 493)
            if (mode == 0 && !live.Watch.Stamp.empty() && began - live.Checked < 250)
                return true;
            items = live.Watch.Items;
            stamp = mode == 0 ? live.Watch.Quick : live.Watch.Stamp;
        }
        if (!stamp.empty() && GcStampNow(items, mode == 1) == stamp)
        {
            std::lock_guard<std::mutex> g(live.Lock);
            live.Checked = began;
            return true;
        }
    }
    // (only reads the configuration: `config --list` runs none of the repository's programs). The
    // whole scan, submodules included: an include of a submodule's configuration is read by a fetch
    // that recurses into it (fetch.recurseSubmodules=on-demand) - the top level's alone is not enough
    // (verification 2 F2)
    CGcRepoCtx ctx;
    ctx.Top = live.Top;
    ctx.Ceiling = live.Ceiling;
    ctx.SafeDir = live.SafeDir;
    ctx.Log = log;
    ctx.Cancel = cancel;
    CGcTrustWatch w;
    std::vector<CSalGitTrustFinding> now = GcTrustScan(ctx, live.Paths, &w);
    if (cancel != nullptr && cancel->IsCancelled())
    {
        // (review 1 of 493, N1: the stamp is dropped - the next check of any kind scans in full, also a
        // restore step nobody can cancel)
        std::lock_guard<std::mutex> g(live.Lock);
        live.Watch = CGcTrustWatch();
        return false;
    }
    bool changed;
    {
        std::lock_guard<std::mutex> g(live.Lock);
        changed = SalGitTrustRescanned(live.State, now);
        live.Watch = std::move(w);
        live.Checked = began;
        if (changed)
            live.Serial++;
    }
    if (changed && live.Owner != NULL)
        PostMessageW(live.Owner, WM_GC_TRUSTCHANGED, (WPARAM)live.TabId, 0);
    return true;
}

// 493 (review 2, N-A): the text of a hook file - only when the file has exactly the size and last
// write time of the scan's finding ("<size>:<time>", GcListHooks), so the text is the one judged
static bool GcReadHookText(const std::wstring& dir, const std::string& name, const std::string& value, std::string* text)
{
    if (dir.empty() || name.empty() || name.find_first_of("\\/:") != std::string::npos)
        return false;
    std::wstring path = dir + L"\\" + GcW(name);
    if (path.size() >= 240 && path.compare(0, 4, L"\\\\?\\") != 0)
        path = L"\\\\?\\" + path;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    bool ok = false;
    BY_HANDLE_FILE_INFORMATION fi;
    if (GetFileInformationByHandle(h, &fi) && fi.nFileSizeHigh == 0 && fi.nFileSizeLow <= 4096)
    {
        char v[64];
        sprintf_s(v, "%llu:%08lx%08lx", (unsigned long long)fi.nFileSizeLow, fi.ftLastWriteTime.dwHighDateTime,
                  fi.ftLastWriteTime.dwLowDateTime);
        std::string buf(fi.nFileSizeLow + 1, '\0');
        DWORD got = 0;
        if (value == v && ReadFile(h, &buf[0], (DWORD)buf.size(), &got, NULL) && got == fi.nFileSizeLow)
        {
            buf.resize(got);
            *text = buf;
            ok = true;
        }
    }
    CloseHandle(h);
    return ok;
}

bool GcTrustAdoptOwnWrite(const CGcRepoCtx& ctx, const CSalGitTrustState& before,
                          const std::vector<std::pair<std::string, std::string>>& written, uint32_t* value)
{
    if (!ctx.Live)
        return false;
    CGcTrustLive& live = *ctx.Live;
    std::lock_guard<std::mutex> scan(live.ScanLock);
    ULONGLONG began = GetTickCount64();
    CGcRepoCtx c; // (not cancellable: the change is made - its scan is finished)
    c.Top = live.Top;
    c.Ceiling = live.Ceiling;
    c.SafeDir = live.SafeDir;
    c.Log = ctx.Log;
    CGcTrustWatch w;
    std::vector<CSalGitTrustFinding> now = GcTrustScan(c, live.Paths, &w);
    std::map<std::string, std::string> hookTexts; // (the repository's own hooks the rule may adopt)
    for (const CSalGitTrustFinding& f : now)
    {
        std::string text;
        if (f.Where.empty() && f.Key.compare(0, 5, "hook:") == 0 && GcReadHookText(w.TopHooks, f.Key.substr(5), f.Value, &text))
            hookTexts[f.Key] = text;
    }
    bool adopted, changed;
    {
        std::lock_guard<std::mutex> g(live.Lock);
        bool wasUntrusted = live.State.Untrusted;
        std::vector<CSalGitTrustFinding> had = live.State.Findings;
        adopted = SalGitTrustOwnWrite(live.State, before, now, written, hookTexts);
        if (adopted)
            changed = wasUntrusted || !SalGitTrustSameFindings(had, live.State.Findings);
        else
            changed = SalGitTrustRescanned(live.State, now); // (the usual decision)
        live.Watch = std::move(w);
        live.Checked = began;
        if (changed)
            live.Serial++;
        if (adopted && value != nullptr)
            *value = live.State.TrustValue;
    }
    if (changed && live.Owner != NULL)
        PostMessageW(live.Owner, WM_GC_TRUSTCHANGED, (WPARAM)live.TabId, 0);
    return adopted;
}

void GcTrustRecheck(const CGcRepoCtx& ctx)
{
    if (!ctx.Live)
        return;
    bool full;
    {
        std::lock_guard<std::mutex> g(ctx.Live->Lock);
        // (455 D-F1: an include may come into force with no file of the stamp changed - review 1 of 493,
        // S3: unless the scan stamped what the includes name and HEAD for "onbranch:")
        full = ctx.Live->State.Rescan && ctx.Live->Watch.Full;
    }
    GcTrustCheck(*ctx.Live, ctx.Log, ctx.Cancel, full ? 2 : 1);
}

void GcTrustCheckRun(CGcRun& run)
{
    std::shared_ptr<CGcTrustLive> live = run.Trust;
    if (!live)
        return;
    // (a write the user cannot cancel is not left half-checked by a cancel it ignores)
    CGcCancel* cancel = run.Class == gccWrite && !run.CancelWrite ? nullptr : run.Cancel;
    if (!GcTrustCheck(*live, run.Log, cancel, 0))
        run.Untrusted = true; // (stopped: the run is cancelled anyway - never trusted on an unscanned configuration)
    GcTrustApply(*live, run);
}

// ---------------------------------------------------------------------------
// readers

bool GcReadRefs(const CGcRepoCtx& ctx, std::vector<CSalGitRef>* refs, std::wstring* err)
{
    CGcResult r = GcRun(ctx.Make({L"for-each-ref", L"--format=" + GcW(SALGIT_REFS_FORMAT), L"refs/heads", L"refs/remotes",
                                  L"refs/tags", L"refs/stash"}));
    if (!r.Ok())
    {
        if (err != nullptr)
            *err = r.Message();
        return false;
    }
    *refs = SalGitParseRefs(r.Out);
    return true;
}

bool GcReadStashes(const CGcRepoCtx& ctx, std::vector<CSalGitStash>* stashes)
{
    CGcResult r = GcRun(ctx.Make({L"stash", L"list", L"-z", L"--format=" + GcW(SALGIT_STASH_FORMAT)})); // 455 O5
    if (!r.Ok())
        return false;
    *stashes = SalGitParseStashList(r.Out);
    return true;
}

bool GcReadStatus(const CGcRepoCtx& ctx, CSalGitStatus* st, std::wstring* err)
{
    // 455 S1: Git enters a submodule to see whether it is dirty - with the submodule's own
    // configuration; for a repository not trusted only its recorded commit is compared
    // (493: the tab's trust decided first - the submodule argument follows it)
    CGcRun run = ctx.Make({L"status"});
    GcTrustCheckRun(run);
    run.Trust.reset();
    run.Args = {L"status", L"--porcelain=v2", L"-z", L"--branch", L"--untracked-files=all", L"--renames",
                run.Untrusted ? L"--ignore-submodules=dirty" : L"--ignore-submodules=none"};
    CGcResult r = GcRun(run);
    if (!r.Ok())
    {
        if (err != nullptr)
            *err = r.Message();
        return false;
    }
    *st = SalGitParseStatusV2(r.Out);
    return st->Valid;
}

bool GcReadShow(const CGcRepoCtx& ctx, const std::string& oid, CSalGitShowRecord* rec)
{
    CGcResult r = GcRun(ctx.Make({L"show", L"-s", L"--no-color", L"--decorate=full",
                                  L"--format=%H%x00%P%x00%aN%x00%aE%x00%aI%x00%cN%x00%cE%x00%cI%x00%D%x00%B", GcW(oid), L"--"}));
    if (!r.Ok())
        return false;
    return SalGitParseShowRecord(r.Out, rec);
}

bool GcReadChanges(const CGcRepoCtx& ctx, const std::string& a, const std::string& b, std::vector<CSalGitChange>* out)
{
    CGcResult r;
    if (a.empty() && !b.empty()) // a merge commit: its changes against the first parent (Git >= 2.31; the floor is 2.41)
        r = GcRun(ctx.Make({L"diff-tree", L"-r", L"-z", L"--no-commit-id", L"--root", L"-M", L"--name-status", L"--no-ext-diff",
                            L"--diff-merges=first-parent", GcW(b), L"--"}));
    else if (!a.empty() && b.empty())
        r = GcRun(ctx.Make({L"diff", L"-z", L"--name-status", L"-M", L"--no-ext-diff", GcW(a), L"--"}));
    else
        r = GcRun(ctx.Make({L"diff", L"-z", L"--name-status", L"-M", L"--no-ext-diff", GcW(a), GcW(b), L"--"}));
    if (!r.Ok())
        return false;
    *out = SalGitParseNameStatusZ(r.Out);
    return true;
}

std::string GcReadConfigValue(const CGcRepoCtx& ctx, const wchar_t* key)
{
    CGcResult r = GcRun(ctx.Make({L"config", L"--get", key}));
    if (!r.Ok())
        return std::string();
    return SalGitTrimEol(r.Out);
}

bool GcUsesLfs(const CGcRepoCtx& ctx, const CGcRepoPaths& p)
{
    std::string attrs;
    // shared for delete too: Git replaces the file by renaming its lock file over it
    HANDLE h = CreateFileW((p.TopLevel + L"\\.gitattributes").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        char buf[65536];
        DWORD n = 0;
        if (ReadFile(h, buf, sizeof(buf), &n, NULL))
            attrs.assign(buf, n);
        CloseHandle(h);
    }
    return attrs.find("filter=lfs") != std::string::npos;
}

bool GcStreamLog(const CGcRepoCtx& ctx, const CGcLogQuery& q,
                 const std::function<void(std::vector<CSalGitLogRecord>& batch)>& onRecords, std::wstring* err)
{
    std::vector<std::wstring> args = {L"log", L"-z", q.TopoOrder ? L"--topo-order" : L"--date-order", // 455 O5
                                      L"--format=" + GcW(SALGIT_LOG_FORMAT), L"--decorate=full", L"--no-color"};
    if (q.FirstParent)
        args.push_back(L"--first-parent");
    if (!q.Author.empty())
    {
        args.push_back(L"--author=" + GcW(q.Author));
        args.push_back(L"--regexp-ignore-case");
    }
    if (!q.Message.empty())
    {
        args.push_back(L"--grep=" + GcW(q.Message));
        args.push_back(L"--regexp-ignore-case");
        args.push_back(L"--fixed-strings");
    }
    if (q.Skip > 0)
        args.push_back(L"--skip=" + std::to_wstring(q.Skip));
    if (q.Max > 0)
        args.push_back(L"-n" + std::to_wstring(q.Max));
    if (q.AllBranches)
    {
        args.push_back(L"--branches");
        if (q.ShowRemotes)
            args.push_back(L"--remotes");
        if (q.ShowTags)
            args.push_back(L"--tags");
    }
    if (q.IncludeHead)
        args.push_back(L"HEAD");
    else if (!q.AllBranches)
        return true; // an unborn branch alone has no history
    args.push_back(L"--");
    CGcRun run = ctx.Make(args);
    CSalGitLogSplitter splitter;
    std::vector<CSalGitLogRecord> batch;
    run.OnStdout = [&](const char* data, size_t len)
    {
        splitter.Feed(data, len);
        CSalGitLogRecord rec;
        while (splitter.Next(&rec))
        {
            batch.push_back(std::move(rec));
            rec = CSalGitLogRecord();
        }
        if (!batch.empty())
        {
            onRecords(batch);
            batch.clear();
        }
    };
    CGcResult r = GcRun(run);
    if (r.Cancelled)
        return false;
    {
        CSalGitLogRecord rec;
        if (splitter.Finish(&rec))
        {
            batch.push_back(std::move(rec));
            onRecords(batch);
            batch.clear();
        }
    }
    if (r.Exit != 0)
    {
        // an unborn branch has no history: not an error
        if (r.Err.find("does not have any commits") != std::string::npos ||
            r.Err.find("unknown revision or path not in the working tree") != std::string::npos ||
            r.Err.find("bad default revision 'HEAD'") != std::string::npos)
            return true;
        if (err != nullptr)
            *err = r.Message();
        return false;
    }
    return true;
}

bool GcCatFile(const CGcRepoCtx& ctx, const std::string& rev, const std::string& path, std::string* out)
{
    CGcResult r = GcRun(ctx.Make({L"cat-file", L"blob", GcW(rev + ":" + path)}));
    if (!r.Ok() || r.OutCut) // a blob past the output limit is never shown as the file
        return false;
    *out = std::move(r.Out);
    return true;
}

#ifdef _DEBUG
void GcTestFreedScanBegin(const unsigned char* masked, size_t n, unsigned char key); // gcprocess.cpp
int GcTestFreedScanEnd(std::string* sizes);

// 458 review round 4 (note a): the test export GcTest458Trust - the trust scan (GcTrustScan) of the
// repository 'dir' with the Git program 'git' ('arg' = "<dir>|<git.exe>"); the heap blocks freed while it
// runs that still hold the secret named by GC458_SECRET (hex of its bytes XOR 0x5A, as GcTest458Run)
extern "C" __declspec(dllexport) int GcTest458Trust(const wchar_t* op, const wchar_t* arg, char* report, int reportSize)
{
    std::wstring a = arg != nullptr ? arg : L"";
    size_t bar = a.find(L'|');
    std::string rep;
    if (op == nullptr || wcscmp(op, L"trustscan") != 0 || bar == std::wstring::npos)
        rep = "usage: trustscan <dir>|<git.exe>";
    else
    {
        GcSetGitExe(a.substr(bar + 1));
        unsigned char masked[128];
        size_t len = 0;
        char hex[260];
        DWORD hn = GetEnvironmentVariableA("GC458_SECRET", hex, sizeof(hex));
        for (DWORD i = 0; hn < sizeof(hex) && i + 1 < hn && len < sizeof(masked); i += 2)
        {
            char two[3] = {hex[i], hex[i + 1], 0};
            masked[len++] = (unsigned char)strtoul(two, NULL, 16);
        }
        CGcRepoCtx ctx;
        ctx.Top = a.substr(0, bar);
        CGcRepoPaths p;
        p.TopLevel = ctx.Top;
        p.GitDir = p.CommonDir = ctx.Top + L"\\.git";
        if (len > 0)
            GcTestFreedScanBegin(masked, len, 0x5A);
        // the scan's own copies (its result, the findings shown to the user, is still alive), then with the
        // result freed too (the first version of this seam measured only the latter)
        std::vector<CSalGitTrustFinding> f = GcTrustScan(ctx, p);
        size_t findings = f.size();
        std::string sizes, sizes2;
        int hits = len > 0 ? GcTestFreedScanEnd(&sizes) : -1;
        if (len > 0)
            GcTestFreedScanBegin(masked, len, 0x5A);
        f.clear();
        f.shrink_to_fit();
        int hitsResult = len > 0 ? GcTestFreedScanEnd(&sizes2) : -1;
        rep = "trustscan findings=" + std::to_string(findings) + " freed-with-secret=" + std::to_string(hits) + " sizes=" + sizes +
              " freed-with-secret-incl-result=" + std::to_string(hits < 0 ? -1 : hits + hitsResult);
    }
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return 0;
}

// 493: the test export GcTest493Stamp - the cost of the trust stamp ('arg' = "<dir>|<git.exe>"): one
// full scan of the repository 'dir' with its watch list (ms), then the average of 200 stamp checks
// (microseconds) and whether the stamp stayed equal. Review 3: "<dir>|<git.exe>|<command line>" runs
// the command after those checks and reports whether the stamps still equal ("after=<quick>/<batch>",
// 1 = equal: the change would go unseen)
extern "C" __declspec(dllexport) int GcTest493Stamp(const wchar_t* arg, char* report, int reportSize)
{
    std::wstring a = arg != nullptr ? arg : L"";
    size_t bar = a.find(L'|');
    std::wstring cmd;
    size_t bar2 = bar == std::wstring::npos ? std::wstring::npos : a.find(L'|', bar + 1);
    if (bar2 != std::wstring::npos)
    {
        cmd = a.substr(bar2 + 1);
        a.resize(bar2);
    }
    std::string rep;
    if (bar == std::wstring::npos)
        rep = "usage: <dir>|<git.exe>[|<command line>]";
    else
    {
        GcSetGitExe(a.substr(bar + 1));
        CGcRepoCtx ctx;
        ctx.Top = a.substr(0, bar);
        CGcRepoPaths p;
        p.TopLevel = ctx.Top;
        p.GitDir = p.CommonDir = ctx.Top + L"\\.git";
        LARGE_INTEGER f, t0, t1, t2;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&t0);
        CGcTrustWatch w;
        std::vector<CSalGitTrustFinding> found = GcTrustScan(ctx, p, &w);
        QueryPerformanceCounter(&t1);
        int same = 0, sameQ = 0;
        for (int i = 0; i < 200; i++)
            sameQ += GcStampNow(w.Items, false) == w.Quick ? 1 : 0;
        QueryPerformanceCounter(&t2);
        LARGE_INTEGER t3;
        for (int i = 0; i < 200; i++)
            same += GcStampNow(w.Items, true) == w.Stamp ? 1 : 0;
        QueryPerformanceCounter(&t3);
        std::string per;
        for (const auto& it : w.Items)
        {
            LARGE_INTEGER a0, a1;
            QueryPerformanceCounter(&a0);
            for (int i = 0; i < 50; i++)
                GcStampItem(it.first, it.second, false);
            QueryPerformanceCounter(&a1);
            char one[64];
            sprintf_s(one, " %c%.0f", it.first, (a1.QuadPart - a0.QuadPart) * 1e6 / f.QuadPart / 50);
            per += one;
        }
        char v[256];
        sprintf_s(v, "scan_ms=%.1f findings=%d items=%d full=%d run_check_us=%.1f equal=%d/200 batch_check_us=%.1f equal=%d/200",
                  (t1.QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart, (int)found.size(), (int)w.Items.size(), w.Full ? 1 : 0,
                  (t2.QuadPart - t1.QuadPart) * 1e6 / f.QuadPart / 200, sameQ, (t3.QuadPart - t2.QuadPart) * 1e6 / f.QuadPart / 200, same);
        rep = std::string(v) + " per-item-us:" + per;
        if (!cmd.empty())
        {
            STARTUPINFOW si = {sizeof(si)};
            PROCESS_INFORMATION pi;
            std::wstring cl = cmd;
            int afterQ = -1, after = -1;
            if (CreateProcessW(NULL, &cl[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
            {
                WaitForSingleObject(pi.hProcess, 60000);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                afterQ = GcStampNow(w.Items, false) == w.Quick ? 1 : 0;
                after = GcStampNow(w.Items, true) == w.Stamp ? 1 : 0;
            }
            char z[64];
            sprintf_s(z, " after=%d/%d", afterQ, after);
            rep += z;
        }
    }
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return 0;
}
#endif

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcgit.cpp - Git detection, discovery and the readers (contracts/git-invocation.md).

#include "precomp.h"
#include "gcgit.h"
#include "gcconfig.h"
#include "../../common/salsamefile.h"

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

static CSalGitVersion GcRunVersion(const std::wstring& exe, bool lfs)
{
    std::wstring old = GcGetGitExe();
    GcSetGitExe(exe);
    CGcRun run;
    if (lfs)
        run.Args = {L"lfs", L"version"};
    else
        run.Args = {L"--version"};
    CGcResult r = GcRun(run);
    GcSetGitExe(old);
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
        info.Version = GcRunVersion(exe, false);
        if (!info.Version.Valid)
            info.State = ggsMissing;
        else if (!SalGitVersionAtLeast(info.Version, SALGIT_MIN_MAJOR, SALGIT_MIN_MINOR, 0))
            info.State = ggsTooOld;
        else
        {
            info.State = ggsOk;
            info.Lfs = GcRunVersion(exe, true);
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
    if (!rp.InsideWorkTree && !rp.Bare && rp.InsideGitDir)
    {
        // started inside a .git folder: the work tree that owns it
        std::wstring gitDir = GcWinPath(rp.GitDir);
        std::wstring work;
        std::wstring gitdirFile = gitDir + L"\\gitdir"; // a linked worktree's administrative folder
        if (GcFileExists(gitdirFile))
        {
            HANDLE h = CreateFileW(gitdirFile.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE)
            {
                char buf[4096];
                DWORD n = 0;
                if (ReadFile(h, buf, sizeof(buf) - 1, &n, NULL))
                {
                    buf[n] = 0;
                    work = GcParentDir(GcWinPath(SalGitTrimEol(buf)));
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
    s.Sparse = GcFileExists(p.GitDir + L"\\info\\sparse-checkout");
    s.CommitGraph = GcFileExists(p.CommonDir + L"\\objects\\info\\commit-graph") ||
                    GcDirExists(p.CommonDir + L"\\objects\\info\\commit-graphs");
    return s;
}

// ---------------------------------------------------------------------------
// trust scan (research D17)

std::vector<CSalGitTrustFinding> GcTrustScan(const CGcRepoCtx& ctxIn, const CGcRepoPaths& p)
{
    CGcRepoCtx ctx = ctxIn;
    ctx.Untrusted = true;
    std::vector<std::pair<std::string, std::string>> cfg;
    auto take = [&cfg](const CGcResult& res)
    {
        if (!res.Ok())
            return;
        for (auto& e : SalGitParseConfigZ(res.Out))
        {
            std::pair<std::string, std::string> kv = {e.Key, e.Value};
            if (std::find(cfg.begin(), cfg.end(), kv) == cfg.end())
                cfg.push_back(kv);
        }
    };
    // the repository's own files: .git/config and (extensions.worktreeConfig) config.worktree
    take(GcRun(ctx.Make({L"config", L"--local", L"--list", L"-z", L"--includes"})));
    take(GcRun(ctx.Make({L"config", L"--worktree", L"--list", L"-z", L"--includes"})));
    // the submodules' configurations (.git/modules/<name>/config, nested): `git status` runs in
    // each submodule with its own configuration (review:449)
    std::vector<std::pair<std::wstring, int>> dirs = {{p.CommonDir + L"\\modules", 0}};
    int files = 0;
    while (!dirs.empty() && files < 200)
    {
        std::pair<std::wstring, int> d = dirs.back();
        dirs.pop_back();
        std::wstring pat = d.first + L"\\*";
        if (pat.size() >= 240 && pat.compare(0, 4, L"\\\\?\\") != 0)
            pat = L"\\\\?\\" + pat;
        WIN32_FIND_DATAW md;
        HANDLE mf = FindFirstFileW(pat.c_str(), &md);
        if (mf == INVALID_HANDLE_VALUE)
            continue;
        do
        {
            if ((md.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || (md.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ||
                wcscmp(md.cFileName, L".") == 0 || wcscmp(md.cFileName, L"..") == 0)
                continue;
            std::wstring sub = d.first + L"\\" + md.cFileName;
            if (GcFileExists(sub + L"\\config") && GcFileExists(sub + L"\\HEAD"))
            {
                files++;
                take(GcRun(ctx.Make({L"config", L"--file", sub + L"\\config", L"--list", L"-z", L"--includes"})));
            }
            if (d.second < 8)
                dirs.push_back({sub, d.second + 1});
        } while (FindNextFileW(mf, &md));
        FindClose(mf);
    }
    std::vector<std::string> hooks;
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW((p.CommonDir + L"\\hooks\\*").c_str(), &fd);
    if (f != INVALID_HANDLE_VALUE)
    {
        do
        {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
                hooks.push_back(GcU8(fd.cFileName));
        } while (FindNextFileW(f, &fd));
        FindClose(f);
    }
    return SalGitTrustFindings(cfg, hooks);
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
    CGcResult r = GcRun(ctx.Make({L"stash", L"list", L"--format=%H%x00%gd%x00%ct%x00%gs%x1e"}));
    if (!r.Ok())
        return false;
    *stashes = SalGitParseStashList(r.Out);
    return true;
}

bool GcReadStatus(const CGcRepoCtx& ctx, CSalGitStatus* st, std::wstring* err)
{
    CGcResult r = GcRun(ctx.Make({L"status", L"--porcelain=v2", L"-z", L"--branch", L"--untracked-files=all", L"--renames",
                                  L"--ignore-submodules=none"}));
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
    std::vector<std::wstring> args = {L"log", q.TopoOrder ? L"--topo-order" : L"--date-order",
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

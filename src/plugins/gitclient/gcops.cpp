// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcops.cpp - safety snapshots, the operation journal, Undo, drafts and the command log (gcops.h).

#include "precomp.h"
#include "gcsignin.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcops.h"
#include "gcform.h"
#include "../../common/salsafereplace.h"

// identity for the snapshot commits (they are never pushed; the user's identity may be unset)
static void GcSnapshotEnv(CGcRun* run)
{
    run->Env.push_back({L"GIT_AUTHOR_NAME", L"Tandem Commander"});
    run->Env.push_back({L"GIT_AUTHOR_EMAIL", L"git-client@tandemcommander.invalid"});
    run->Env.push_back({L"GIT_COMMITTER_NAME", L"Tandem Commander"});
    run->Env.push_back({L"GIT_COMMITTER_EMAIL", L"git-client@tandemcommander.invalid"});
}

std::string GcWriteIndexTree(const CGcRepoCtx& ctx)
{
    CGcResult r = GcRun(ctx.Make({L"write-tree"}));
    if (!r.Ok() && r.Err.find("index.lock") != std::string::npos)
    {
        Sleep(200); // 455 D9: another Git process holds the index for a moment - once more
        r = GcRun(ctx.Make({L"write-tree"}));
    }
    return r.Ok() ? SalGitTrimEol(r.Out) : std::string();
}

std::string GcRevParse(const CGcRepoCtx& ctx, const std::string& rev)
{
    CGcResult r = GcRun(ctx.Make({L"rev-parse", L"--verify", L"--quiet", L"--end-of-options", GcW(rev)}));
    return r.Ok() ? SalGitTrimEol(r.Out) : std::string();
}

static std::atomic<int> GcSnapshotCounter{0};

// A file standing where a parent folder of 'full' (below 'top') should be: Git deletes it to
// restore the path (final review F1). Returns its name, "" when there is none.
static std::wstring GcFileInPlaceOfFolder(const std::wstring& full, const std::wstring& top)
{
    std::wstring p = full;
    for (;;)
    {
        size_t slash = p.find_last_of(L'\\');
        if (slash == std::wstring::npos || slash + 1 <= top.size())
            return std::wstring();
        p.resize(slash);
        DWORD a = GetFileAttributesW(GcExact(p).c_str());
        if (a == INVALID_FILE_ATTRIBUTES)
            continue; // missing too: look further up
        return (a & FILE_ATTRIBUTE_DIRECTORY) != 0 ? std::wstring() : p;
    }
}

std::string GcMakeSnapshot(const CGcRepoCtx& ctx, const std::vector<std::string>& pathsIn, const std::string& op, std::wstring* err)
{
    // only files that exist (a deleted file has nothing to keep)
    std::vector<std::string> paths;
    std::wstring top = ctx.Top;
    if (!top.empty() && top.back() != L'\\')
        top += L'\\';
    for (const std::string& p : pathsIn)
    {
        std::wstring full = top + GcW(SalGitToWindowsPath(p));
        DWORD a = GetFileAttributesW(GcExact(full).c_str());
        if (a == INVALID_FILE_ATTRIBUTES)
        {
            DWORD e = GetLastError();
            if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
            {
                // a deleted file has nothing to keep - unless a file of the person's stands where
                // its folder was (Git would delete it): refused, nothing is thrown away unkept
                std::wstring blocker = GcFileInPlaceOfFolder(full, top);
                if (blocker.empty())
                    continue;
                if (err != nullptr)
                    *err = blocker + L": " + GcWinErrorText(ERROR_FILE_EXISTS);
                return std::string();
            }
            if (err != nullptr) // cannot tell: nothing is thrown away unkept
                *err = full + L": " + GcWinErrorText(e);
            return std::string();
        }
        if ((a & FILE_ATTRIBUTE_DIRECTORY) == 0)
            paths.push_back(p);
        else if (GetFileAttributesW(GcExact(full + L"\\.git").c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            // a folder of the person's where Git restores a file (it would delete the folder's
            // files); a submodule (a folder with .git) is left alone by the restore and skipped.
            // review round 4 (B-F3): its files are kept in the snapshot - refused, a merge with a
            // directory/file conflict (Git leaves x/ beside x~HEAD) could not be aborted or reset;
            // a link inside, or more files than a snapshot takes, still refuses
            std::vector<std::pair<std::wstring, std::string>> dirs = {{full, p}};
            int count = 0;
            DWORD fail = 0;
            std::wstring failAt;
            while (!dirs.empty() && fail == 0)
            {
                std::pair<std::wstring, std::string> d = dirs.back();
                dirs.pop_back();
                if ((GetFileAttributesW(GcExact(d.first).c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ||
                    (d.first != full && GetFileAttributesW(GcExact(d.first + L"\\.git").c_str()) != INVALID_FILE_ATTRIBUTES))
                {
                    fail = ERROR_DIRECTORY_NOT_SUPPORTED; // (a link, a nested repository)
                    failAt = d.first;
                    break;
                }
                WIN32_FIND_DATAW fd;
                HANDLE fh = FindFirstFileW(GcExact(d.first + L"\\*").c_str(), &fd);
                if (fh == INVALID_HANDLE_VALUE)
                {
                    fail = GetLastError();
                    failAt = d.first;
                    break;
                }
                do
                {
                    if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                        continue;
                    std::wstring sub = d.first + L"\\" + fd.cFileName;
                    std::string rel = d.second + "/" + GcU8(fd.cFileName);
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
                    {
                        fail = ERROR_DIRECTORY_NOT_SUPPORTED;
                        failAt = sub;
                        break;
                    }
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
                        dirs.push_back({sub, rel});
                    else if (++count > 10000)
                    {
                        fail = ERROR_DIRECTORY_NOT_SUPPORTED;
                        failAt = full;
                        break;
                    }
                    else
                        paths.push_back(rel);
                } while (FindNextFileW(fh, &fd));
                FindClose(fh);
            }
            if (fail != 0)
            {
                if (err != nullptr)
                    *err = failAt + L": " + GcWinErrorText(fail);
                return std::string();
            }
        }
    }
    // (a folder's file may also be listed by itself)
    {
        std::vector<std::string> unique;
        std::set<std::string> seen;
        for (const std::string& p : paths)
            if (seen.insert(p).second)
                unique.push_back(p);
        paths.swap(unique);
    }
    if (paths.empty())
        return std::string();
    // blobs of the files' bytes as they are (no clean filter: exactly what the user has)
    std::string in;
    for (const std::string& p : paths)
        in += p + "\n";
    CGcRun hr = ctx.Make({L"hash-object", L"-w", L"--no-filters", L"--stdin-paths"}, gccWrite);
    hr.HasStdin = true;
    hr.Stdin = in;
    CGcResult h = GcRun(hr);
    std::vector<std::string> oids = SalGitLines(h.Out);
    while (!oids.empty() && oids.back().empty())
        oids.pop_back();
    if (!h.Ok() || oids.size() != paths.size())
    {
        if (err != nullptr)
            *err = h.Message();
        return std::string();
    }
    std::vector<CSalGitTreeEntry> files;
    for (size_t i = 0; i < paths.size(); i++)
        files.push_back({paths[i], "100644", oids[i]});
    std::vector<CSalGitTreeEntry> trees;
    std::string root;
    for (const std::string& d : SalGitMktreeDirs(paths))
    {
        CGcRun mr = ctx.Make({L"mktree", L"-z"}, gccWrite);
        mr.HasStdin = true;
        mr.Stdin = SalGitMktreeInput(d, files, trees);
        CGcResult m = GcRun(mr);
        if (!m.Ok())
        {
            if (err != nullptr)
                *err = m.Message();
            return std::string();
        }
        std::string oid = SalGitTrimEol(m.Out);
        if (d.empty())
            root = oid;
        else
            trees.push_back({d, "040000", oid});
    }
    CGcRun cr = ctx.Make({L"commit-tree", GcW(root), L"-m", L"Tandem Commander snapshot before " + GcW(op)}, gccWrite);
    GcSnapshotEnv(&cr);
    CGcResult c = GcRun(cr);
    if (!c.Ok())
    {
        if (err != nullptr)
            *err = c.Message();
        return std::string();
    }
    std::string commit = SalGitTrimEol(c.Out);
    SYSTEMTIME st;
    GetSystemTime(&st);
    std::string ref = SalGitSnapshotRefName(st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, ++GcSnapshotCounter);
    CGcResult u = GcRun(ctx.Make({L"update-ref", GcW(ref), GcW(commit)}, gccWrite));
    if (!u.Ok())
    {
        if (err != nullptr)
            *err = u.Message();
        return std::string();
    }
    return ref;
}

// the snapshot paths' bytes as they are now: a tree of their blob ids (`hash-object --no-filters`,
// nothing written but the trees: `mktree --missing`); files that do not exist are left out (an
// empty tree when none does); "" = could not be read
static std::string GcContentTree(const CGcRepoCtx& ctx, const std::vector<std::string>& pathsIn)
{
    std::wstring top = ctx.Top;
    if (!top.empty() && top.back() != L'\\')
        top += L'\\';
    std::vector<std::string> paths;
    for (const std::string& p : pathsIn)
    {
        std::wstring full = GcExact(top + GcW(SalGitToWindowsPath(p)));
        DWORD a = GetFileAttributesW(full.c_str());
        if (a == INVALID_FILE_ATTRIBUTES)
        {
            DWORD e = GetLastError();
            if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
                continue;
            return std::string();
        }
        if ((a & FILE_ATTRIBUTE_DIRECTORY) == 0)
            paths.push_back(p);
    }
    std::vector<CSalGitTreeEntry> files;
    if (!paths.empty())
    {
        std::string in;
        for (const std::string& p : paths)
            in += p + "\n";
        CGcRun hr = ctx.Make({L"hash-object", L"--no-filters", L"--stdin-paths"});
        hr.HasStdin = true;
        hr.Stdin = in;
        CGcResult h = GcRun(hr);
        std::vector<std::string> oids = SalGitLines(h.Out);
        while (!oids.empty() && oids.back().empty())
            oids.pop_back();
        if (!h.Ok() || oids.size() != paths.size())
            return std::string();
        for (size_t i = 0; i < paths.size(); i++)
            files.push_back({paths[i], "100644", oids[i]});
    }
    std::vector<CSalGitTreeEntry> trees;
    std::string root;
    std::vector<std::string> dirs = paths.empty() ? std::vector<std::string>{std::string()} : SalGitMktreeDirs(paths);
    for (const std::string& d : dirs)
    {
        CGcRun mr = ctx.Make({L"mktree", L"-z", L"--missing"}, gccWrite);
        mr.HasStdin = true;
        mr.Stdin = SalGitMktreeInput(d, files, trees);
        CGcResult m = GcRun(mr);
        if (!m.Ok())
            return std::string();
        std::string oid = SalGitTrimEol(m.Out);
        if (d.empty())
            root = oid;
        else
            trees.push_back({d, "040000", oid});
    }
    return root;
}

// path -> blob id of a tree (recursive)
static bool GcTreeIds(const CGcRepoCtx& ctx, const std::string& tree, std::map<std::string, std::string>* ids)
{
    CGcResult ls = GcRun(ctx.Make({L"ls-tree", L"-r", L"-z", L"--full-tree", GcW(tree)}));
    if (!ls.Ok())
        return false;
    for (const std::string& rec : SalGitSplit(ls.Out, '\0'))
    {
        size_t tab = rec.find('\t');
        size_t sp = tab != std::string::npos ? rec.rfind(' ', tab) : std::string::npos;
        if (sp != std::string::npos)
            (*ids)[rec.substr(tab + 1)] = rec.substr(sp + 1, tab - sp - 1);
    }
    return true;
}

void GcPruneSnapshots(const CGcRepoCtx& ctx)
{
    CGcResult r = GcRun(ctx.Make({L"for-each-ref", L"--format=%(refname)%00%(creatordate:unix)", L"refs/tandem/safety"}));
    if (!r.Ok())
        return;
    std::vector<CSalGitSnapshotRef> refs;
    for (const std::string& l : SalGitLines(r.Out))
    {
        size_t z = l.find('\0');
        if (z == std::string::npos)
            continue;
        refs.push_back({l.substr(0, z), _atoi64(l.c_str() + z + 1)});
    }
    CGcConfig cfg = GcConfigGet();
    for (const std::string& name : SalGitSnapshotsToPrune(refs, (long long)time(NULL), cfg.Options.SnapshotDays, cfg.Options.SnapshotKeep))
        GcRun(ctx.Make({L"update-ref", L"-d", GcW(name)}, gccWrite));
}

// ---------------------------------------------------------------------------
// operations: one runner for every write / network operation of a tab

struct CGcRefState
{
    std::map<std::string, std::string> Refs; // refs/heads/*, refs/tags/* -> oid
    std::string HeadSym;                     // "refs/heads/main", "" = detached / none
    std::string HeadOid;
    bool Valid = false;
};

static CGcRefState GcReadRefState(const CGcRepoCtx& ctx)
{
    CGcRefState s;
    CGcResult r = GcRun(ctx.Make({L"for-each-ref", L"--format=%(refname)%00%(objectname)", L"refs/heads", L"refs/tags"}));
    if (!r.Ok())
        return s;
    for (const std::string& l : SalGitLines(r.Out))
    {
        size_t z = l.find('\0');
        if (z != std::string::npos)
            s.Refs[l.substr(0, z)] = l.substr(z + 1);
    }
    CGcResult h = GcRun(ctx.Make({L"symbolic-ref", L"-q", L"HEAD"}));
    if (h.Ok())
        s.HeadSym = SalGitTrimEol(h.Out);
    s.HeadOid = GcRevParse(ctx, "HEAD");
    s.Valid = true;
    return s;
}

// "name:old:new" moves between two states; a HEAD move (checkout) comes first, its old value is
// the branch's short name when HEAD was on a branch
static std::vector<std::string> GcRefMoves(const CGcRefState& a, const CGcRefState& b)
{
    std::vector<std::string> moves;
    if (!a.Valid || !b.Valid)
        return moves;
    bool headMoved = a.HeadSym != b.HeadSym || (a.HeadSym.empty() && a.HeadOid != b.HeadOid);
    if (headMoved && !b.HeadOid.empty())
    {
        std::string old = a.HeadSym.compare(0, 11, "refs/heads/") == 0 ? a.HeadSym.substr(11) : a.HeadOid;
        if (!old.empty())
            moves.push_back("HEAD:" + old + ":" + b.HeadOid);
    }
    for (auto& kv : a.Refs)
    {
        auto it = b.Refs.find(kv.first);
        std::string now = it == b.Refs.end() ? std::string() : it->second;
        if (now != kv.second)
            moves.push_back(kv.first + ":" + kv.second + ":" + now);
    }
    for (auto& kv : b.Refs)
        if (a.Refs.find(kv.first) == a.Refs.end())
            moves.push_back(kv.first + "::" + kv.second);
    return moves;
}

std::string GcNewStashToken()
{
    static std::atomic<unsigned> counter{0};
    char buf[40];
    sprintf_s(buf, "%llx%x", (unsigned long long)GetTickCount64(), (unsigned)++counter);
    return buf;
}

CGcJobStep GcStashPushStep(const std::string& what, const std::string& token)
{
    CGcJobStep s;
    s.Args = {L"stash", L"push", L"-m", GcW("Tandem Commander: before " + what + " #" + token)};
    return s;
}

CGcJobStep GcStashPopStep(const std::string& token)
{
    CGcJobStep s;
    s.PopStashToken = token;
    return s;
}

std::vector<std::string> GcPathsLostByReset(const CGcRepoCtx& ctx, const std::string& target)
{
    std::vector<std::string> paths;
    std::set<std::string> seen;
    CGcResult d = GcRun(ctx.Make({L"diff", L"--name-only", L"-z", L"--no-renames", L"HEAD"}));
    for (const std::string& p : SalGitSplit(d.Out, '\0'))
        if (!p.empty() && seen.insert(p).second)
            paths.push_back(p);
    if (!target.empty())
    {
        // an untracked file the target has is overwritten by the reset
        // 455 D3: so is one where the target has a folder, and the files of a folder where the
        // target has a file
        CGcResult o = GcRun(ctx.Make({L"ls-files", L"--others", L"-z"}));
        std::vector<std::string> others;
        for (const std::string& p : SalGitSplit(o.Out, '\0'))
            if (!p.empty())
                others.push_back(p);
        if (!others.empty())
        {
            CGcResult t = GcRun(ctx.Make({L"ls-tree", L"-r", L"-z", L"--name-only", L"--full-tree", GcW(target)}));
            std::vector<std::string> targetPaths;
            for (const std::string& p : SalGitSplit(t.Out, '\0'))
                if (!p.empty())
                    targetPaths.push_back(p);
            for (const std::string& p : SalGitResetLostUntracked(others, targetPaths))
                if (seen.insert(p).second)
                    paths.push_back(p);
        }
    }
    return paths;
}

std::string GcRemoteContaining(const CGcRepoCtx& ctx, const std::string& oid, bool pumped)
{
    if (oid.empty())
        return std::string();
    CGcRun run = ctx.Make({L"for-each-ref", L"--count=1", L"--format=%(refname:short)", L"--contains", GcW(oid), L"refs/remotes"});
    CGcResult r = pumped ? GcRunPumped(run) : GcRun(run);
    return r.Ok() ? SalGitTrimEol(r.Out) : std::string();
}

CGcJobStep GcPathStep(std::vector<std::wstring> args, const std::vector<std::string>& paths)
{
    CGcJobStep s;
    args.push_back(L"--pathspec-from-file=-");
    args.push_back(L"--pathspec-file-nul");
    s.Args = args;
    s.HasStdin = true;
    for (const std::string& p : paths)
        s.Stdin += p + std::string(1, '\0');
    return s;
}

// every ref but the plug-in's own (refs/tandem/*) and the stash: what a cancelled run may have
// changed (451, the outcome after a cancel)
static std::map<std::string, std::string> GcReadAllRefs(const CGcRepoCtx& ctx, bool* ok)
{
    std::map<std::string, std::string> refs;
    CGcResult r = GcRun(ctx.Make({L"for-each-ref", L"--format=%(refname)%00%(objectname)"}));
    *ok = r.Ok();
    for (const std::string& l : SalGitLines(r.Out))
    {
        size_t z = l.find('\0');
        if (z == std::string::npos)
            continue;
        std::string name = l.substr(0, z);
        if (name.compare(0, 12, "refs/tandem/") == 0 || name == "refs/stash")
            continue;
        refs[name] = l.substr(z + 1);
    }
    return refs;
}

// a hook of 'kind' exists in the repository (S17)
static bool GcStepHasHook(const CGcRepoCtx& ctx, CSalGitStepKind kind)
{
    std::vector<const char*> hooks = SalGitStepHooks(kind);
    if (hooks.empty() || ctx.Untrusted) // an untrusted repository runs no hooks
        return false;
    std::vector<std::wstring> args = {L"rev-parse"};
    for (const char* h : hooks)
        args.push_back(L"--git-path"), args.push_back(GcW(std::string("hooks/") + h));
    CGcResult r = GcRun(ctx.Make(args));
    if (!r.Ok())
        return false;
    for (const std::string& l : SalGitLines(r.Out))
    {
        if (l.empty())
            continue;
        std::wstring p = GcW(l);
        if (!(p.size() > 1 && (p[1] == L':' || (p[0] == L'/' && p[1] == L'/') || (p[0] == L'\\' && p[1] == L'\\'))))
            p = ctx.Top + L"\\" + p; // relative to the working tree Git ran in
        for (wchar_t& c : p)
            if (c == L'/')
                c = L'\\';
        DWORD a = GetFileAttributesW(GcExact(p).c_str());
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY))
            return true;
    }
    return false;
}

// the Git run of one step of a job. 458 review round 3 (A): of the step's class, not the job's - a
// pull's merge / rebase / stash pop is a write step: a cancelled sign-in question of its LFS smudge ends
// the asking ssh, never the step (with the job's network class the job was ended mid-checkout and
// index.lock stayed); a merge tool's step (455 P1, a network step) is cancelled by the user's Cancel
// (as a write run its cancel was never waited for). Git LFS's progress goes by the job's class
static CGcRun GcJobStepRun(const CGcRepoCtx& ctx, CGcClass jobClass, const CGcJobStep& st, const CGcRunStep& rs)
{
    CGcRun gr = ctx.Make(st.Args, rs.Class);
    gr.HasStdin = st.HasStdin;
    gr.Stdin = st.Stdin;
    // (appended: the context's own variables - the discovery ceiling - stay, F-F1)
    gr.Env.insert(gr.Env.end(), st.Env.begin(), st.Env.end());
    if (jobClass != gccRead)
        gr.Env.push_back({L"GIT_LFS_FORCE_PROGRESS", L"1"}); // Git LFS's progress also without a terminal
    return gr;
}

#ifdef _DEBUG
// 458 review round 3 (A): the test export GcTest458JobClass - the class each step of a job's run gets
// (the credential session's refusal goes by it: a network run's job is ended, a write step never), for
// the jobs with several steps: the two-step pull, a one-command pull, Pull LFS Content, a tag pushed,
// a merge tool (455 P1: a write step the user's cancel ends)
extern "C" __declspec(dllexport) int GcTest458JobClass(char* report, int reportSize)
{
    struct CCase
    {
        const char* Name;
        CGcClass JobClass;
        int OpId;
        std::vector<std::vector<std::wstring>> Steps;
        bool Cancellable;
    };
    std::vector<CCase> cases = {
        {"pull-two-step", gccNetwork, IDS_OP_PULL, {{L"fetch", L"--progress", L"origin", L"main"}, {L"merge", L"--no-edit", L"FETCH_HEAD"}}, false},
        {"pull-rebase", gccNetwork, IDS_OP_PULL, {{L"fetch", L"--progress", L"origin"}, {L"rebase", L"FETCH_HEAD"}}, false},
        {"pull-stash", gccNetwork, IDS_OP_PULL, {{L"stash", L"push"}, {L"fetch", L"origin"}, {L"merge", L"FETCH_HEAD"}, {L"stash", L"pop"}}, false},
        {"pull-one", gccNetwork, IDS_OP_PULL, {{L"pull", L"--progress", L"--no-edit"}}, false},
        {"lfs-pull", gccNetwork, IDS_OP_LFS, {{L"lfs", L"fetch"}, {L"lfs", L"checkout"}}, false},
        {"tag-push", gccNetwork, IDS_OP_TAG, {{L"tag", L"--end-of-options", L"v1", L"HEAD"}, {L"push", L"origin", L"v1"}}, false},
        {"mergetool", gccWrite, IDS_OP_RESOLVE, {{L"mergetool", L"--no-prompt"}}, true},
        {"commit", gccWrite, IDS_OP_COMMIT, {{L"commit", L"-F", L"-"}}, false},
    };
    static const char* names[] = {"read", "network", "write"}; // (CGcClass)
    auto cn = [&](CGcClass c)
    { return (int)c >= 0 && (int)c < 3 ? names[(int)c] : "?"; };
    std::string rep;
    CGcRepoCtx ctx;
    ctx.Top = L"C:\\";
    for (const CCase& c : cases)
    {
        rep += c.Name;
        for (const std::vector<std::wstring>& a : c.Steps)
        {
            CGcJobStep st;
            st.Args = a;
            st.Cancellable = c.Cancellable;
            CGcRunStep rs = GcMakeRunStep(a, c.JobClass, nullptr, c.OpId);
            if (st.Cancellable && rs.Class == gccWrite)
                rs.Class = gccNetwork; // (as GcRunJob: 455 P1)
            CGcRun gr = GcJobStepRun(ctx, c.JobClass, st, rs);
            bool lfs = false;
            for (auto& kv : gr.Env)
                lfs = lfs || kv.first == L"GIT_LFS_FORCE_PROGRESS";
            rep += " " + GcU8(a[0]) + (a.size() > 1 && a[0] != L"merge" && a[0] != L"rebase" && a[0] != L"fetch" ? "-" + GcU8(a[1]) : "") +
                   ":step=" + cn(rs.Class) + ",run=" + cn(gr.Class) + ",lfsprogress=" + std::to_string((int)lfs);
        }
        rep += "\n";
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

bool GcRunJob(CGcFrame* f, CGcJob job)
{
    // 455 T1: a follow-up runs in the tab it was asked for, never in whichever tab is active now
    CGcTabRepo* repo = job.TabId != 0 ? f->TabById(job.TabId) : f->Repo();
    if (repo == nullptr)
        return false;
    // the run's steps (451, contracts/git-steps.md): one row per step of the job
    std::vector<CGcRunStep> steps;
    for (const CGcJobStep& st : job.Steps)
    {
        std::vector<std::wstring> args = st.Args;
        if (!st.PopStashToken.empty())
            args = {L"stash", L"pop"};
        CGcRunStep rs = GcMakeRunStep(args, job.Class, repo, job.OpId);
        if (!st.PopStashToken.empty())
            rs.Restores = true; // brings back what the run put aside: also after a cancel (D4)
        if (!st.Title.empty())
            rs.Title = st.Title;
        rs.NoCancelId = st.NoCancelId;
        rs.NoCancelArg = st.NoCancelArg;
        if (st.Cancellable && rs.Class == gccWrite)
            rs.Class = gccNetwork; // 455 P1: the user's cancel ends it (a write step never is)
        rs.ReportsTags = st.ReportsTags; // 507
        steps.push_back(rs);
    }
    if (steps.size() == 1)
        steps[0].Title = job.Name.empty() ? GcOpHeading(job.OpId) : job.Name; // one step: no rows, the operation's name
    if (!f->BeginOp(repo, job.OpId, steps, job.Name))
        return false;
    int id = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    std::shared_ptr<CGcOpRun> run = repo->Run;
    struct COut
    {
        CGcResult Res;
        CSalGitJournalEntry Entry;
        std::wstring SnapshotError;
        CGcSignInFailure SignIn; // 457: why it could not sign in (contracts/ui.md)
        bool StashMoved = false;
        bool StashKept = false;       // the job failed with its stash (StashToken) still in the list
        std::string StashMessage;     // its message, from "Tandem Commander:" on
        int OutcomeId = 0;            // after a cancel (IDS_PW_OUT_*)
        bool OutcomeRestored = false; // ... and the local changes came back too
        std::wstring NotRemembered;   // 458 (R2-5): of any step (the result is the last step's)
    };
    auto out = std::make_shared<COut>();
    auto shared = std::make_shared<CGcJob>(std::move(job));
    // 461 FR-024: started now, or when the tab's background fetch has ended (CGcFrame::StartOp)
    auto launch = [f, id, ctx, run, out, shared]() -> bool
    {
        CGcTabRepo* repo = f->TabById(id);
        if (repo == nullptr)
            return false;
        DWORD ae = GcAsync(
            f->HWindow,
            [ctx, run, out, shared]()
            {
                const CGcJob& j = *shared;
                CGcRunSnap plan = run->Read();
                // 545: no step runs when one of them would work with another file than the one it names
                for (const CGcJobStep& st : j.Steps)
                {
                    CGcRun names = ctx.Make(st.Args);
                    names.Stdin = st.Stdin;
                    std::wstring bad = GcRunAlteredName(names);
                    if (bad.empty())
                        continue;
                    out->Res.StartError = ERROR_INVALID_NAME;
                    out->Res.StartText = GcAlteredText(bad);
                    for (size_t i = 0; i < plan.Steps.size(); i++)
                        run->EndStep((int)i, gssSkipped);
                    return;
                }
                bool journal = !j.Op.empty();
                CGcRefState before;
                if (journal)
                {
                    before = GcReadRefState(ctx);
                    out->Entry.IndexBefore = GcWriteIndexTree(ctx);
                }
                // a run that may be cancelled: its refs before, for the outcome (M6)
                bool cancellable = false;
                for (const CGcRunStep& rs : plan.Steps)
                    cancellable = cancellable || rs.Class != gccWrite;
                bool refsOk = false;
                std::map<std::string, std::string> refsBefore;
                if (cancellable)
                    refsBefore = GcReadAllRefs(ctx, &refsOk);
                std::vector<std::string> snapPaths = j.SnapshotPaths;
                if (j.SnapshotPathsFn)
                {
                    std::set<std::string> have(snapPaths.begin(), snapPaths.end());
                    for (const std::string& p : j.SnapshotPathsFn(ctx))
                        if (have.insert(p).second)
                            snapPaths.push_back(p);
                }
                if (!snapPaths.empty())
                {
                    out->Entry.Snapshot = GcMakeSnapshot(ctx, snapPaths, j.Op, &out->SnapshotError);
                    if (out->Entry.Snapshot.empty() && !out->SnapshotError.empty())
                    {
                        for (size_t i = 0; i < plan.Steps.size(); i++)
                            run->EndStep((int)i, gssSkipped);
                        return; // nothing is thrown away without its snapshot
                    }
                    out->Entry.Files = (int)snapPaths.size();
                }
                if (!j.Snapshot.empty())
                    out->Entry.Snapshot = j.Snapshot;
                out->Res.Started = true;
                bool stopped = false;     // cancelled, or a network step failed: only Restores steps run (D4)
                bool cancelled = false;   // the user's cancel stopped the run
                bool writeFailed = false; // a local write failed: nothing more runs
                bool restored = false;
                bool pushStarted = false;
                for (size_t i = 0; i < j.Steps.size(); i++)
                {
                    int si = (int)i;
                    CGcJobStep st = j.Steps[i];
                    const CGcRunStep& rs = plan.Steps[i];
                    if (writeFailed || (stopped && !rs.Restores))
                    {
                        run->EndStep(si, gssSkipped);
                        continue;
                    }
                    if (!stopped && run->CancelRequested() && !rs.Restores)
                    {
                        // asked between two steps: the rest is not started
                        stopped = cancelled = true;
                        run->EndStep(si, gssSkipped);
                        continue;
                    }
                    if (!st.VerifyRef.empty() && GcRevParse(ctx, st.VerifyRef) != st.VerifyOid)
                    {
                        out->StashMoved = true; // the list changed since it was shown: nothing is done
                        out->Res.Exit = 1;
                        run->EndStep(si, gssFailed);
                        writeFailed = true;
                        continue;
                    }
                    if (!st.PopStashToken.empty())
                    {
                        CGcResult l = GcRun(ctx.Make({L"stash", L"list", L"--format=%gd%x00%gs"}));
                        std::string ref, tail = " #" + st.PopStashToken;
                        for (const std::string& line : SalGitLines(l.Out))
                        {
                            size_t z = line.find('\0');
                            if (z != std::string::npos && line.size() >= tail.size() &&
                                line.compare(line.size() - tail.size(), tail.size(), tail) == 0)
                            {
                                ref = line.substr(0, z);
                                break;
                            }
                        }
                        if (ref.empty())
                        {
                            run->EndStep(si, gssSkipped);
                            continue; // nothing was put aside (the job's earlier result stays)
                        }
                        st.Args = {L"stash", L"pop", GcW(ref)};
                    }
                    if (st.Prepare)
                    {
                        std::string error;
                        if (!st.Prepare(ctx, &st.Args, &error))
                        {
                            out->Res = CGcResult();
                            out->Res.Started = true;
                            out->Res.Exit = 1;
                            out->Res.Err = error;
                            run->EndStep(si, gssFailed);
                            stopped = true; // nothing changed: what the run put aside comes back (D4)
                            continue;
                        }
                    }
                    if (!stopped && run->CancelRequested() && !rs.Restores)
                    {
                        // asked while the step was prepared: it is not started
                        stopped = cancelled = true;
                        run->EndStep(si, gssSkipped);
                        continue;
                    }
                    // review round 4 (D-F1): an include that came into force since the last step (a
                    // Switch changed HEAD, a checkout brought the included file) is switched off first
                    GcTrustRecheck(ctx);
                    CGcRun gr = GcJobStepRun(ctx, j.Class, st, rs);
                    // (read before the step begins: a cancel during this read would end the step's own
                    // GcRun before it started - review 451)
                    bool hook = GcStepHasHook(ctx, rs.Kind);
                    run->Attach(gr, si); // the cancel of a non-write step, the output, the job's processes
                    run->BeginStep(si, GcCommandText(gr));
                    if (hook)
                        run->SetHooksExist(true);
                    CGcResult r = GcRun(gr);
                    if (!r.SignIn.NotRemembered.empty())
                        out->NotRemembered = r.SignIn.NotRemembered;
                    // only a push whose process started may have reached the remote (review 451 N4: a
                    // cancel before the start said "The push may have reached the remote")
                    if (rs.Kind == sgstPush && r.Started)
                        pushStarted = true;
                    if (!r.Ok() && st.MayFail && !r.Cancelled)
                    {
                        run->EndStep(si, gssDone);
                        continue;
                    }
                    if (r.Cancelled)
                    {
                        run->EndStep(si, r.Started ? gssStopped : gssSkipped); // never started: skipped
                        stopped = cancelled = true;
                        out->Res = r;
                        out->Res.Started = true; // the job ran (the journal records it, review 451)
                        continue;
                    }
                    run->EndStep(si, r.Ok() ? gssDone : gssFailed);
                    if (rs.Restores)
                    {
                        restored = restored || r.Ok();
                        if (stopped)
                            continue; // the run's result stays the cancel's or the failure's
                    }
                    out->Res = r;
                    if (!r.Ok())
                    {
                        if (rs.Class == gccNetwork)
                            stopped = true; // nothing local was changed by it: what was put aside comes back
                        else
                            writeFailed = true;
                    }
                }
                if (cancelled)
                {
                    out->Res.Cancelled = true;
                    // what the cancel left (M6): a push may have landed; refs moved; changes restored
                    bool okAfter = false;
                    std::map<std::string, std::string> refsAfter = refsOk ? GcReadAllRefs(ctx, &okAfter) : refsBefore;
                    // (458 review round 4, V3-3: a stopped merge tool said "Nothing was changed" - its files are
                    // still in conflict, its temporary files removed by GcRun)
                    switch (SalGitCancelOutcome(pushStarted, out->Res.ToolStopped, refsOk && okAfter, refsAfter != refsBefore, restored))
                    {
                    case sgcoPushMaybe:
                        out->OutcomeId = IDS_PW_OUT_PUSHMAYBE;
                        break;
                    case sgcoToolStopped:
                        out->OutcomeId = IDS_PW_OUT_TOOLSTOPPED;
                        break;
                    case sgcoPartial:
                        out->OutcomeId = IDS_PW_OUT_PARTIAL;
                        break;
                    case sgcoRestored:
                        out->OutcomeId = IDS_PW_OUT_RESTORED;
                        break;
                    case sgcoNoChange:
                        out->OutcomeId = IDS_PW_OUT_NOCHANGE;
                        break;
                    default:
                        break;
                    }
                    // a stash user keeps the reassurance under a push / partial-download note (UX review
                    // 451 round 3)
                    out->OutcomeRestored = restored && out->OutcomeId != IDS_PW_OUT_RESTORED;
                }
                if (!out->Res.Ok() && !j.StashToken.empty())
                {
                    CGcResult l = GcRun(ctx.Make({L"stash", L"list", L"--format=%gs"}));
                    for (const std::string& line : SalGitLines(l.Out))
                        if (line.find(" #" + j.StashToken) != std::string::npos)
                        {
                            out->StashKept = true;
                            size_t t = line.find("Tandem Commander:");
                            out->StashMessage = t == std::string::npos ? line : line.substr(t);
                            break;
                        }
                }
                if (!out->Res.Ok() && !out->Res.Cancelled)
                    out->SignIn = GcSignInFailure(&ctx, out->Res);
                if (journal && !snapPaths.empty() && !out->Entry.Snapshot.empty())
                {
                    // Undo's "nothing changed since" check; with the parent folders of the paths: a file the
                    // operation wrote in a folder's place (reset / abort of a directory/file conflict) is
                    // recorded too, so Undo can tell it untouched and remove it (verification 2 F3;
                    // GcContentTree skips the parents that are folders)
                    std::vector<std::string> withParents = snapPaths;
                    std::set<std::string> have(snapPaths.begin(), snapPaths.end());
                    for (const std::string& p : snapPaths)
                        for (size_t slash = p.find('/'); slash != std::string::npos; slash = p.find('/', slash + 1))
                            if (have.insert(p.substr(0, slash)).second)
                                withParents.push_back(p.substr(0, slash));
                    out->Entry.FilesAfter = GcContentTree(ctx, withParents);
                }
                if (journal)
                {
                    out->Entry.IndexAfter = GcWriteIndexTree(ctx);
                    out->Entry.RefMoves = GcRefMoves(before, GcReadRefState(ctx));
                }
                if (!snapPaths.empty())
                    GcPruneSnapshots(ctx);
            },
            [f, id, out, shared, run]()
            {
                CGcTabRepo* repo = f->TabById(id);
                if (repo == nullptr)
                    return;
                const CGcJob& j = *shared;
                f->EndOp(repo);
                CGcResult& r = out->Res;
                // (458 review round 17, MUST 1: the plug-in's own text is no cut text of Git's - CGcResult::ErrCut)
                if (!out->SnapshotError.empty())
                    r.Err = GcU8(out->SnapshotError), r.Exit = 1, r.ErrCut = false;
                if (out->StashMoved)
                    r.Err = GcU8(GcStr(IDS_E_STASHMOVED)), r.Out.clear(), r.ErrCut = r.OutCut = false;
                if (!r.Ok() && !r.Cancelled && out->StashKept)
                {
                    if (r.ErrCut) // (Git's cut text redacted as such first: the line added after it stays readable)
                        r.Err = SalGitRedact(r.Err, true), r.ErrCut = false;
                    r.Err += "\n\n" + GcU8(GcStr(IDS_E_STASHKEPT)); // the changes put aside are still in the stash
                }
                // an operation outside the journal changed the repository: the last journaled one can
                // no longer be undone safely (FR-098)
                if (j.Op.empty() && r.Started)
                    repo->LastOpValid = false;
                if (!j.Op.empty() && r.Started)
                {
                    CSalGitJournalEntry e = out->Entry;
                    e.Time = GcJournalTime();
                    e.Op = j.Op;
                    e.Summary = j.Summary;
                    e.Result = r.Ok() ? "ok" : r.Cancelled ? "cancelled"
                                                           : "failed";
                    GcJournalAdd(repo, e);
                }
                if (out->StashKept)
                    run->StashKept = GcW(out->StashMessage);
                run->OutcomeId = out->OutcomeId;
                run->OutcomeRestored = out->OutcomeRestored;
                if (r.SignIn.NotRemembered.empty())
                    r.SignIn.NotRemembered = out->NotRemembered; // 458 (R2-5)
                // the operation's own follow-up (a question, a box) never opens under its window (S20)
                f->HoldRun(run);
                bool handled = false;
                if (j.After)
                {
                    // 461 FR-007: a box or a form it shows is a question of this run (its result stays)
                    CGcOpRun* asking = GcAskingRun;
                    GcAskingRun = run.get();
                    handled = j.After(r);
                    GcAskingRun = asking;
                }
                std::wstring message;
                if (!handled && !r.Cancelled)
                {
                    if (!r.Ok() && out->SignIn.Is)
                    {
                        // 457 (FR-001 - FR-004): what happened, in words, then Git's own message
                        std::wstring git = r.Message();
                        message = out->SignIn.Text + (git.empty() ? L"" : L"\n\n" + git);
                        run->SignInUrl = out->SignIn.Button ? out->SignIn.Url : std::string();
                        run->SignInButton = out->SignIn.Button;
                        run->SignInText = out->SignIn.Text;
                    }
                    else if (!r.Ok())
                        message = !out->SnapshotError.empty() ? out->SnapshotError : r.Message();
                }
                f->FinishRun(run, r, handled, message);
                GcPostMainRequest(gmrPanelRefresh, repo->Paths.TopLevel);
                if (!repo->Paths.PanelTop.empty()) // 455 H1: the panel lists it under that name
                    GcPostMainRequest(gmrPanelRefresh, repo->Paths.PanelTop);
                f->Refresh(repo, j.RefreshHistory);
            });
        if (ae != 0)
        {
            // 458 review round 1 (V1-4): no worker - nothing of the job ran: the tab is not busy with it (its
            // BusyOp kept the window busy and a close waiting for ever) and its run says why
            f->EndOp(repo);
            CGcResult nr;
            nr.StartError = ae;
            f->FinishRun(run, nr, false, GcAsyncFailText(ae));
            return false; // (the callers say what it leaves: a stash kept, 458)
        }
        return true;
    };
    return f->StartOp(repo, launch);
}

// ---------------------------------------------------------------------------
// journal

std::string GcJournalTime()
{
    SYSTEMTIME st;
    GetSystemTime(&st);
    char buf[40];
    sprintf_s(buf, "%04d-%02d-%02dT%02d:%02d:%02dZ", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

static std::wstring GcJournalFile(CGcTabRepo* repo)
{
    std::wstring dir = GcRepoDataFolder(repo->Paths.Identity);
    return dir.empty() ? std::wstring() : dir + L"\\journal.log";
}

static void GcAppendFile(const std::wstring& file, const std::string& line)
{
    if (file.empty())
        return;
    HANDLE h = CreateFileW(GcExact(file).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD w;
    WriteFile(h, line.data(), (DWORD)line.size(), &w, NULL);
    CloseHandle(h);
}

void GcJournalAdd(CGcTabRepo* repo, const CSalGitJournalEntry& e)
{
    repo->LastOp = e;
    repo->LastOpValid = e.Result == "ok";
    std::wstring file = GcJournalFile(repo);
    GcAppendFile(file, SalGitJournalFormat(e) + "\n");
    // the last 500 operations (storage contract, PRIVACY.md): checked when the file has grown
    // past ~600 lines' worth, rewritten through a temporary file
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (file.empty() || !GetFileAttributesExW(GcExact(file).c_str(), GetFileExInfoStandard, &fa) || fa.nFileSizeHigh != 0 ||
        fa.nFileSizeLow < 600 * 200 || fa.nFileSizeLow > 64 * 1024 * 1024)
        return;
    HANDLE h = CreateFileW(GcExact(file).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::string text(fa.nFileSizeLow, '\0');
    DWORD rd = 0;
    BOOL ok = ReadFile(h, &text[0], fa.nFileSizeLow, &rd, NULL) && rd == fa.nFileSizeLow;
    CloseHandle(h);
    bool trimmed = false;
    std::string kept = ok ? SalGitJournalKeepLast(text, 500, &trimmed) : std::string();
    if (trimmed)
        GcWriteFileExact(file, kept); // a failure leaves the longer journal
}

static int GcOpNameId(const std::string& op)
{
    static const struct
    {
        const char* Op;
        int Id;
    } names[] = {
        {"stage", IDS_OP_STAGE},
        {"unstage", IDS_OP_UNSTAGE},
        {"discard", IDS_OP_DISCARD},
        {"commit", IDS_OP_COMMIT},
        {"amend", IDS_OP_COMMIT},
        {"checkout", IDS_OP_CHECKOUT},
        {"branch-create", IDS_OP_BRANCH},
        {"branch-delete", IDS_OP_DELETEBRANCH},
        {"tag-create", IDS_OP_TAG},
        {"tag-delete", IDS_OP_DELETETAG},
        {"merge", IDS_OP_MERGE},
        {"reset", IDS_OP_RESET},
        {"stash-drop", IDS_OP_STASHDROP},
        {"cherry-pick", IDS_OP_CHERRYPICK},
        {"revert", IDS_OP_REVERT},
        {"pull", IDS_OP_PULL},
        {"resolve", IDS_OP_RESOLVE},
        {"stop-tracking", IDS_OP_REMOVE},
        {"remove", IDS_OP_REMOVE},
        {"rebase", IDS_OP_REBASE},
    };
    for (auto& n : names)
        if (op == n.Op)
            return n.Id;
    return 0;
}

bool GcCanUndo(CGcTabRepo* repo, std::wstring* name)
{
    if (repo == nullptr || !repo->LastOpValid)
        return false;
    int id = GcOpNameId(repo->LastOp.Op);
    if (id == 0)
        return false;
    // 455 D9: an operation on the index whose trees could not be recorded (index.lock held, an
    // unmerged index) is not undone when its undo is only that - never fail open
    if (!SalGitUndoIndexGate(repo->LastOp.Op, repo->LastOp.IndexBefore, repo->LastOp.IndexAfter, !repo->LastOp.Snapshot.empty()))
        return false;
    if (name != nullptr)
        *name = GcStr(id);
    return true;
}

// the undo of one journal entry (worker); returns an error text, "" on success
std::wstring GcWinErrorText(DWORD code)
{
    WCHAR* buf = NULL;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code, 0,
                   (LPWSTR)&buf, 0, NULL);
    std::wstring m = buf != NULL ? buf : L"";
    if (buf != NULL)
        LocalFree(buf);
    while (!m.empty() && (m.back() == L'\n' || m.back() == L'\r'))
        m.pop_back();
    return m;
}

// writes 'bytes' as the file 'target' exactly: a temporary file next to it, then it takes the
// target's place (salsafereplace.h, feature 105) - a failure leaves the target as it was
std::wstring GcWriteFileExact(const std::wstring& target, const std::string& bytes)
{
    std::wstring t = GcExact(target);
    size_t slash = t.find_last_of(L'\\');
    if (slash != std::wstring::npos)
        GcCreateFolders(t.substr(0, slash)); // the folder of a removed file
    WCHAR* tmp = NULL;
    HANDLE h = INVALID_HANDLE_VALUE;
    DWORD err = 0;
    if (!SalCreateTempNextToW(t.c_str(), L"tcg", &tmp, &h, &err))
        return target + L": " + GcWinErrorText(err);
    DWORD w = 0;
    BOOL ok = bytes.empty() || (WriteFile(h, bytes.data(), (DWORD)bytes.size(), &w, NULL) && w == bytes.size());
    if (!ok)
        err = GetLastError();
    if (ok && !FlushFileBuffers(h))
    {
        ok = FALSE;
        err = GetLastError();
    }
    CloseHandle(h);
    std::wstring result;
    if (ok)
    {
        BOOL existed = GetFileAttributesW(t.c_str()) != INVALID_FILE_ATTRIBUTES;
        CSalReplaceResult r = SalReplaceWithTempW(t.c_str(), tmp, existed, FALSE, &err);
        if (r == srrDone)
        {
            free(tmp);
            return std::wstring();
        }
        if (r == srrLeftAtTemp)
        {
            result = target + L": " + GcWinErrorText(err) + L" (" + tmp + L")";
            free(tmp);
            return result; // the only copy of the content: kept
        }
    }
    DeleteFileW(GcExact(tmp).c_str());
    free(tmp);
    return target + L": " + GcWinErrorText(err);
}

static std::wstring GcUndoEntry(const CGcRepoCtx& ctx, const CSalGitJournalEntry& e, const std::string& headBranchSeen)
{
    // review round 4 (B-F4): the branch checked out now, read here - the window's value is from its
    // last refresh (a switch in a terminal since): with a stale one Undo moved the checked-out
    // branch by update-ref (index and work tree left behind) or reset another one
    std::string headBranch = headBranchSeen;
    {
        CGcResult sr = GcRun(ctx.Make({L"symbolic-ref", L"-q", L"HEAD"}));
        std::string full = sr.Ok() ? SalGitTrimEol(sr.Out) : std::string();
        if (sr.Started && (sr.Exit == 0 || sr.Exit == 1))
            headBranch = full.compare(0, 11, "refs/heads/") == 0 ? full.substr(11) : std::string(); // (1 = detached)
    }
    auto changed = [&]()
    {
        int id = GcOpNameId(e.Op);
        return GcFormatStr(IDS_E_UNDO_CHANGED, id != 0 ? GcStr(id).c_str() : L"", GcStr(IDS_L_UNDO_MOVED).c_str());
    };
    auto runV = [&](const std::vector<std::wstring>& args)
    {
        CGcResult r = GcRun(ctx.Make(args, gccWrite));
        return r.Ok() ? std::wstring() : r.Message();
    };
    auto run = [&](std::initializer_list<std::wstring> args)
    { return runV(std::vector<std::wstring>(args)); };
    const std::string& op = e.Op;
    if (!SalGitUndoIndexGate(op, e.IndexBefore, e.IndexAfter, !e.Snapshot.empty()))
        return GcStr(IDS_E_UNDO_UNSAFE); // 455 D9: never fail open
    // the reset's mode is the first word of its summary (an older entry has none: --keep)
    std::string mode = op == "reset" ? e.Summary.substr(0, e.Summary.find(' ')) : std::string();
    bool fileSnapshot = !e.Snapshot.empty() && op != "stash-drop";

    // the snapshot's files ("<mode> blob <oid>\t<path>")
    std::vector<std::pair<std::string, std::string>> snapFiles; // oid, path
    if (fileSnapshot)
    {
        CGcResult ls = GcRun(ctx.Make({L"ls-tree", L"-r", L"-z", L"--full-tree", GcW(e.Snapshot)}));
        if (!ls.Ok())
            return ls.Message();
        for (const std::string& rec : SalGitSplit(ls.Out, '\0'))
        {
            size_t tab = rec.find('\t');
            size_t sp = tab != std::string::npos ? rec.rfind(' ', tab) : std::string::npos;
            if (sp != std::string::npos)
                snapFiles.push_back({rec.substr(sp + 1, tab - sp - 1), rec.substr(tab + 1)});
        }
    }

    // 1. nothing moved since the operation (FR-098): the index it left ...
    bool touchesIndex = op == "stage" || op == "unstage" || op == "stop-tracking" || op == "discard" || op == "remove" ||
                        op == "resolve" || op == "reset";
    if (touchesIndex && !e.IndexAfter.empty() && GcWriteIndexTree(ctx) != e.IndexAfter)
        return changed();
    // ... and the files it restored or removed are as it left them: no edit since, no new file in
    // a removed one's place - the undo never writes over later work (FR-096)
    if (!snapFiles.empty() && !e.FilesAfter.empty())
    {
        // the snapshot's files (and any the operation created) hold exactly the bytes it left
        std::map<std::string, std::string> after, now;
        if (!GcTreeIds(ctx, e.FilesAfter, &after))
            return changed();
        std::set<std::string> all;
        for (auto& f : snapFiles)
            all.insert(f.second);
        for (auto& kv : after)
            all.insert(kv.first);
        std::string cur = GcContentTree(ctx, std::vector<std::string>(all.begin(), all.end()));
        if (cur.empty() || !GcTreeIds(ctx, cur, &now) || now != after)
            return changed();
    }
    else if (!snapFiles.empty())
    {
        std::set<std::string> mine;
        for (auto& f : snapFiles)
            mine.insert(f.second);
        CGcResult st = GcRun(ctx.Make({L"status", L"--porcelain=v1", L"-z", L"--untracked-files=all", L"--no-renames"}));
        if (!st.Ok())
            return st.Message();
        for (const std::string& rec : SalGitSplit(st.Out, '\0'))
            if (rec.size() > 3 && rec[1] != ' ' && mine.count(rec.substr(3)) != 0)
                return changed(); // the work tree differs from the index (edited, deleted, new)
        if (op == "remove")
        {
            std::wstring top = ctx.Top;
            if (!top.empty() && top.back() != L'\\')
                top += L'\\';
            for (auto& f : snapFiles)
                if (GetFileAttributesW(GcExact(top + GcW(SalGitToWindowsPath(f.second))).c_str()) != INVALID_FILE_ATTRIBUTES)
                    return changed(); // a file (perhaps ignored) took the removed one's place
        }
    }

    // verification 2 F3: a file the operation wrote where a snapshot file's folder was (a reset or an
    // abort of a directory/file conflict: x/a kept, x written) - removed before the files come back
    // when it is exactly as the operation left it (it is in FilesAfter, checked above); any other
    // file in the way refuses here, before anything changed (never an index put back without its files)
    std::vector<std::wstring> blockers;
    if (!snapFiles.empty())
    {
        std::wstring top = ctx.Top;
        if (!top.empty() && top.back() != L'\\')
            top += L'\\';
        std::map<std::string, std::string> after;
        bool haveAfter = !e.FilesAfter.empty() && GcTreeIds(ctx, e.FilesAfter, &after);
        std::set<std::wstring> seen;
        for (auto& f : snapFiles)
        {
            std::wstring b = GcFileInPlaceOfFolder(top + GcW(SalGitToWindowsPath(f.second)), top);
            if (b.empty() || !seen.insert(b).second)
                continue;
            std::wstring relW = b.substr(top.size());
            for (WCHAR& c : relW)
                if (c == L'\\')
                    c = L'/';
            if (!haveAfter || after.count(GcU8(relW)) == 0)
                return changed();
            blockers.push_back(b);
        }
    }

    auto writeFiles = [&]() -> std::wstring
    {
        // exactly the snapshot's bytes: `git restore` would pass them through the checkout
        // conversion (core.autocrlf, eol attributes, filters)
        std::wstring top = ctx.Top;
        if (!top.empty() && top.back() != L'\\')
            top += L'\\';
        for (const std::wstring& b : blockers)
            if (!DeleteFileW(GcExact(b).c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND)
                return b + L": " + GcWinErrorText(GetLastError());
        for (auto& f : snapFiles)
        {
            CGcResult sz = GcRun(ctx.Make({L"cat-file", L"-s", GcW(f.first)}));
            if (!sz.Ok())
                return sz.Message();
            CGcRun br = ctx.Make({L"cat-file", L"blob", GcW(f.first)});
            br.OutLimit = (size_t)_strtoui64(SalGitTrimEol(sz.Out).c_str(), NULL, 10) + 1;
            CGcResult b = GcRun(br);
            if (!b.Ok())
                return b.Message();
            if (b.Out.size() + 1 != br.OutLimit)
                return GcW(f.second) + L": " + GcWinErrorText(ERROR_READ_FAULT); // never a cut file
            std::wstring werr = GcWriteFileExact(top + GcW(SalGitToWindowsPath(f.second)), b.Out);
            if (!werr.empty())
                return werr;
        }
        return std::wstring();
    };
    auto indexBack = [&]() -> std::wstring
    {
        // 455 D9 (review): without both trees the index part is skipped - a `read-tree` of the
        // "before" tree over an index nobody checked (no "after" tree) would fail open
        if (!SalGitUndoIndexPart(e.IndexBefore, e.IndexAfter) || e.IndexAfter == e.IndexBefore)
            return std::wstring();
        // 455 D6: only the paths the operation changed go back - `read-tree` rewrote every entry
        // and lost the flags of the others (sparse checkout's skip-worktree, assume-unchanged)
        CGcResult d = GcRun(ctx.Make({L"diff-tree", L"-r", L"-z", L"--name-only", L"--no-renames", GcW(e.IndexBefore), GcW(e.IndexAfter)}));
        if (!d.Ok())
            return d.Message();
        std::string list;
        for (const std::string& path : SalGitSplit(d.Out, '\0'))
            if (!path.empty())
            {
                list += path;
                list.push_back('\0');
            }
        if (list.empty())
            return std::wstring();
        CGcRun r = ctx.Make({L"restore", L"--no-recurse-submodules", L"--staged", L"--source=" + GcW(e.IndexBefore),
                             L"--pathspec-from-file=-", L"--pathspec-file-nul"},
                            gccWrite);
        r.HasStdin = true;
        r.Stdin = list;
        CGcResult rr = GcRun(r);
        return rr.Ok() ? std::wstring() : rr.Message();
    };

    std::wstring err;
    if (op == "stage" || op == "unstage" || op == "stop-tracking")
        return indexBack();
    if (op == "discard" || op == "remove")
    {
        err = writeFiles();
        if (err.empty() && !e.FilesAfter.empty())
        {
            // a file the operation created (the source of a staged rename, a staged deletion
            // restored from HEAD) and nobody touched since (checked above) goes away again
            std::map<std::string, std::string> after;
            std::set<std::string> snapped;
            for (auto& f : snapFiles)
                snapped.insert(f.second);
            std::wstring top = ctx.Top;
            if (!top.empty() && top.back() != L'\\')
                top += L'\\';
            if (GcTreeIds(ctx, e.FilesAfter, &after))
                for (auto& kv : after)
                    if (snapped.count(kv.first) == 0)
                        DeleteFileW(GcExact(top + GcW(SalGitToWindowsPath(kv.first))).c_str());
        }
        return err.empty() ? indexBack() : err;
    }
    if (op == "resolve")
    {
        // the conflict comes back: the file with its markers, the index entry unmerged again
        // (Git keeps the conflict stages in the index's resolve-undo record)
        err = writeFiles();
        if (!err.empty() || snapFiles.empty())
            return err;
        std::vector<std::wstring> a = {L"update-index", L"--unresolve", L"--"};
        for (auto& f : snapFiles)
            a.push_back(GcW(f.second));
        return runV(a);
    }
    // a branch or a detached HEAD moved by the operation goes back to where it was
    auto moveBack = [&](const std::string& oldOid) -> std::wstring
    {
        // a commit (and a soft or mixed reset) is undone softly: the changes stay in the index;
        // the rest with --keep, which keeps local changes and refuses to overwrite them
        bool soft = op == "commit" || op == "amend" || mode == "soft" || mode == "mixed";
        return run({L"reset", L"--no-recurse-submodules", soft ? L"--soft" : L"--keep", GcW(oldOid)}); // 455 D1/D2 (review)
    };
    for (const std::string& m : e.RefMoves)
    {
        std::string name, oldOid, newOid;
        if (!SalGitSplitRefMove(m, &name, &oldOid, &newOid))
            continue;
        if (name == "HEAD")
        {
            std::string cur = GcRevParse(ctx, "HEAD");
            std::string want = GcRevParse(ctx, newOid);
            if (!want.empty() && cur != want)
                return changed();
            if (op == "checkout" || op == "branch-create")
            {
                // 455 D10: `checkout <x>` reads a name that is no commit as a path (restoring files);
                // `switch` never does: a branch by name, a commit detached
                // (the recorded old value is the branch's short name when HEAD was on a branch)
                if (!GcRevParse(ctx, "refs/heads/" + oldOid).empty())
                    err = run({L"switch", L"--no-guess", L"--end-of-options", GcW(oldOid)});
                else
                    err = run({L"switch", L"--detach", L"--end-of-options", GcW(oldOid)});
            }
            else
                err = moveBack(oldOid); // a commit, merge, reset ... made on a detached HEAD
            if (!err.empty())
                return err;
            continue;
        }
        bool isHeadBranch = !headBranch.empty() && name == "refs/heads/" + headBranch;
        std::string cur = GcRevParse(ctx, name);
        if (newOid.empty() || SalGitIsZeroOid(newOid))
        {
            // the ref was deleted: create it again (only when nothing took its name)
            if (!cur.empty())
                return changed();
            err = run({L"update-ref", GcW(name), GcW(oldOid), L""});
        }
        else if (oldOid.empty() || SalGitIsZeroOid(oldOid))
        {
            // the ref was created: delete it when it did not move since
            if (cur != newOid)
                return changed();
            err = run({L"update-ref", L"-d", GcW(name), GcW(newOid)});
        }
        else if (isHeadBranch)
        {
            if (cur != newOid)
                return changed();
            err = moveBack(oldOid);
        }
        else
            err = run({L"update-ref", GcW(name), GcW(oldOid), GcW(newOid)});
        if (!err.empty())
            return err;
    }
    if (op == "stash-drop" && !e.Snapshot.empty())
        return run({L"stash", L"store", L"-m", GcW(e.Summary), GcW(e.Snapshot)});
    if (op == "reset")
    {
        err = indexBack(); // what was staged before the reset (checked above: nothing moved)
        if (err.empty())
            err = writeFiles(); // a hard reset: the uncommitted changes it threw away
        return err;
    }
    if (fileSnapshot)
        err = writeFiles();
    return err;
}

void GcUndoLast(CGcFrame* f)
{
    CGcTabRepo* repo = f->Repo();
    std::wstring name;
    if (!GcCanUndo(repo, &name))
    {
        f->ShowInfo(GcStr(IDS_E_UNDO_NONE));
        return;
    }
    std::wstring question = GcFormatStr(IDS_Q_UNDO, name.c_str());
    int icon = 3;
    const std::string& lop = repo->LastOp.Op;
    if (lop == "commit" || lop == "amend" || lop == "merge" || lop == "cherry-pick" || lop == "revert" || lop == "pull" ||
        lop == "rebase")
    {
        CGcRepoCtx qctx = repo->Ctx();
        for (const std::string& m : repo->LastOp.RefMoves)
        {
            std::string n, o, nw;
            if (SalGitSplitRefMove(m, &n, &o, &nw) && !nw.empty() && !SalGitIsZeroOid(nw) &&
                !GcRemoteContaining(qctx, nw, true).empty())
            {
                question += L"\n\n" + GcStr(IDS_Q_UNDOPUSHED);
                icon = 2;
                break;
            }
        }
    }
    if (!GcAskAction(f->HWindow, question, GcStr(IDS_BTN_UNDO), icon))
        return;
    CSalGitJournalEntry e = repo->LastOp;
    std::string headBranch = repo->HeadBranch;
    std::wstring undoName;
    GcCanUndo(repo, &undoName);
    std::vector<CGcRunStep> steps(1);
    steps[0].Title = GcFormatStr(IDS_PW_ST_UNDO, undoName.c_str()); // one local write (451)
    if (!f->BeginOp(repo, IDS_OP_UNDO, steps, steps[0].Title))
        return;
    int id = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    std::shared_ptr<CGcOpRun> run = repo->Run;
    auto err = std::make_shared<std::wstring>();
    // 461 FR-024: started now, or when the tab's background fetch has ended
    auto launch = [f, id, ctx, e, headBranch, err, run]() -> bool
    {
        CGcTabRepo* repo = f->TabById(id);
        if (repo == nullptr)
            return false;
        DWORD ae = GcAsync(
            f->HWindow, [ctx, e, headBranch, err, run]()
            {
            run->BeginStep(0, "git (undo " + e.Op + ")");
            GcTrustRecheck(ctx); // (review round 4, verification F1: Undo restores files - filters)
            *err = GcUndoEntry(ctx, e, headBranch);
            run->EndStep(0, err->empty() ? gssDone : gssFailed); },
            [f, id, err, e, run]()
            {
                CGcTabRepo* repo = f->TabById(id);
                if (repo == nullptr)
                    return;
                f->EndOp(repo);
                CGcResult r;
                r.Started = true;
                r.Exit = err->empty() ? 0 : 1;
                r.Err = GcU8(*err);
                f->FinishRun(run, r, false, *err);
                if (err->empty())
                {
                    CSalGitJournalEntry u;
                    u.Time = GcJournalTime();
                    u.Op = "undo";
                    u.Result = "ok";
                    u.Summary = e.Op;
                    GcJournalAdd(repo, u);
                    repo->LastOpValid = false; // one level: an undo is not undone
                }
                GcPostMainRequest(gmrPanelRefresh, repo->Paths.TopLevel);
                if (!repo->Paths.PanelTop.empty()) // 455 H1: the panel lists it under that name
                    GcPostMainRequest(gmrPanelRefresh, repo->Paths.PanelTop);
                f->Refresh(repo, true);
            });
        if (ae != 0) // (458 review round 1, V1-4: no worker - the undo never ran: the tab is not left busy)
        {
            f->EndOp(repo);
            CGcResult nr;
            nr.StartError = ae;
            f->FinishRun(run, nr, false, GcAsyncFailText(ae));
            return false;
        }
        return true;
    };
    f->StartOp(repo, launch);
}

// ---------------------------------------------------------------------------
// drafts

void GcSaveDraft(CGcTabRepo* repo)
{
    std::wstring dir = GcRepoDataFolder(repo->Paths.Identity);
    if (dir.empty())
        return;
    std::wstring file = dir + L"\\draft.txt";
    if (repo->DraftMessage.empty() || !GcSaveHistoryAllowed())
    {
        DeleteFileW(GcExact(file).c_str());
        return;
    }
    // review round 4 (F-F3): written as the journal is - a temporary file, flushed, then put in
    // place (a crash after a plain rename could keep the name and lose the text)
    GcWriteFileExact(file, GcU8(repo->DraftMessage));
}

// messages.txt: UTF-8, the messages separated by the character 0x1E (never in a message: Git keeps
// control characters, but the commit box does not produce this one)
static std::string GcReadSmallFile(const std::wstring& file)
{
    HANDLE h = CreateFileW(GcExact(file).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::string();
    LARGE_INTEGER sz;
    std::string data;
    if (GetFileSizeEx(h, &sz) && sz.QuadPart > 0 && sz.QuadPart < 4 * 1024 * 1024)
    {
        data.resize((size_t)sz.QuadPart);
        DWORD r = 0;
        if (!ReadFile(h, &data[0], (DWORD)data.size(), &r, NULL))
            r = 0;
        data.resize(r);
    }
    CloseHandle(h);
    return data;
}

std::vector<std::wstring> GcLoadMessages(CGcTabRepo* repo)
{
    std::vector<std::wstring> r;
    std::wstring dir = GcRepoDataFolder(repo->Paths.Identity);
    if (dir.empty())
        return r;
    std::string data = GcReadSmallFile(dir + L"\\messages.txt");
    size_t p = 0;
    while (p < data.size() && r.size() < 20)
    {
        size_t e = data.find('\x1e', p);
        if (e == std::string::npos)
            e = data.size();
        if (e > p)
            r.push_back(GcW(data.substr(p, e - p)));
        p = e + 1;
    }
    return r;
}

void GcRememberMessage(CGcTabRepo* repo, const std::wstring& message)
{
    if (message.find_first_not_of(L" \t\r\n") == std::wstring::npos || !GcSaveHistoryAllowed())
        return;
    std::wstring dir = GcRepoDataFolder(repo->Paths.Identity);
    if (dir.empty())
        return;
    std::wstring m = message;
    for (wchar_t& c : m)
        if (c == 0x1e)
            c = L' ';
    std::vector<std::wstring> list = GcLoadMessages(repo);
    list.erase(std::remove(list.begin(), list.end(), m), list.end());
    list.insert(list.begin(), m);
    if (list.size() > 20)
        list.resize(20);
    std::string out;
    for (const std::wstring& x : list)
    {
        if (!out.empty())
            out += '\x1e';
        out += GcU8(x);
    }
    GcWriteFileExact(dir + L"\\messages.txt", out); // (review round 4, F-F3)
}

void GcForgetAllMessages()
{
    std::wstring any = GcRepoDataFolder("0");
    if (any.empty())
        return;
    std::wstring repos = any.substr(0, any.find_last_of(L'\\'));
    RemoveDirectoryW(GcExact(any).c_str()); // (made by the lookup above when it was new)
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(GcExact(repos + L"\\*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0)
            DeleteFileW(GcExact(repos + L"\\" + fd.cFileName + L"\\messages.txt").c_str());
    } while (FindNextFileW(f, &fd));
    FindClose(f);
}

std::wstring GcLoadDraft(CGcTabRepo* repo)
{
    std::wstring dir = GcRepoDataFolder(repo->Paths.Identity);
    if (dir.empty())
        return std::wstring();
    HANDLE h = CreateFileW(GcExact(dir + L"\\draft.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::wstring();
    LARGE_INTEGER sz;
    std::string data;
    // (review round 4, F-F3: a draft of 4 MiB was dropped here and deleted by the next save)
    if (GetFileSizeEx(h, &sz) && sz.QuadPart > 0 && sz.QuadPart < 256 * 1024 * 1024)
    {
        data.resize((size_t)sz.QuadPart);
        DWORD r = 0;
        if (!ReadFile(h, &data[0], (DWORD)data.size(), &r, NULL))
            data.clear();
        data.resize(r);
    }
    CloseHandle(h);
    return GcW(data);
}

// ---------------------------------------------------------------------------
// the command log: what the window ran, with exit codes and Git's output (FR-101)

void GcShowCommandLog(CGcFrame* f)
{
    CGcTabRepo* repo = f->Repo();
    std::vector<CGcLogEntry> entries;
    if (repo != nullptr)
        entries = repo->Log->Get();
    // the repository's folder is said once above the list; a command run elsewhere (a SUBST path,
    // a submodule) keeps its folder in its row
    std::wstring top = repo != nullptr ? repo->Paths.TopLevel : std::wstring();
    std::string topPrefix = "[" + GcU8(top) + "] ";
    std::vector<std::wstring> items;
    for (auto it = entries.rbegin(); it != entries.rend(); ++it)
    {
        WCHAR t[32];
        swprintf_s(t, L"%02d:%02d:%02d", it->Time.wHour, it->Time.wMinute, it->Time.wSecond);
        std::string cmd = it->Command;
        if (!top.empty() && cmd.size() >= topPrefix.size() &&
            CompareStringOrdinal(GcW(cmd.substr(0, topPrefix.size())).c_str(), -1, GcW(topPrefix).c_str(), -1, TRUE) == CSTR_EQUAL)
            cmd = cmd.substr(topPrefix.size());
        std::wstring line = std::wstring(t) + L"  " + GcFormatStr(IDS_L_LOGEXIT, (int)it->Exit, (int)it->Ms) + L"  " + GcW(cmd);
        items.push_back(line);
    }
    CGcForm form;
    form.Title = GcStr(IDS_L_LOGTITLE);
    form.WidthDip = 760;
    if (!top.empty())
        form.AddText(GcFormatStr(IDS_L_LOGFOLDER, top.c_str()), GcPal().Text2);
    int list = form.AddList(std::wstring(), items, 12);
    form.Fields[list].Mono = true;
    int detail = form.AddMultiEdit(GcStr(IDS_L_LOGOUTPUT), std::wstring(), 10);
    form.Fields[detail].Mono = true;
    form.Fields[detail].Cue = GcStr(IDS_L_LOGPICK);
    // Windows order: the commands on the left side of the row, the default (Close) at the right end
    form.AddButton(100, GcStr(IDS_P_COPY));
    form.AddButton(101, GcStr(IDS_L_CLEAR));
    form.AddButton(IDOK, GcStr(IDS_P_CLOSE));
    form.DefaultIndex = 2; // Close (V2-16)
    form.OnInit = [&](CGcForm& fm)
    {
        HWND lb = fm.Fields[list].Ctl;
        SendMessageW(fm.Fields[detail].Ctl, EM_SETREADONLY, TRUE, 0);
        // a long command scrolls sideways instead of being cut
        HDC dc = GetDC(lb);
        HGDIOBJ of = SelectObject(dc, (HFONT)SendMessageW(lb, WM_GETFONT, 0, 0));
        int widest = 0;
        for (const std::wstring& s : items)
        {
            SIZE sz;
            if (GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &sz) && sz.cx > widest)
                widest = sz.cx;
        }
        SelectObject(dc, of);
        ReleaseDC(lb, dc);
        SendMessageW(lb, LB_SETHORIZONTALEXTENT, widest + GcDip(8, GetDpiForWindow(lb)), 0);
        // the default button is Close, wherever it stands in the row
        SendMessageW(fm.Hwnd, DM_SETDEFID, IDOK, 0);
    };
    auto detailOf = [entries](int sel)
    {
        if (sel < 0 || sel >= (int)entries.size())
            return std::wstring();
        const CGcLogEntry& e = entries[entries.size() - 1 - sel];
        std::string t = "$ git " + e.Command + "\n";
        if (!e.Out.empty())
            t += e.Out + (e.Out.back() == '\n' ? "" : "\n");
        if (!e.Err.empty())
            t += e.Err;
        std::wstring w = GcW(t), out;
        for (wchar_t c : w)
        {
            if (c == L'\n')
                out += L"\r\n";
            else if (c != L'\r')
                out += c;
        }
        return out;
    };
    form.OnChange = [&](CGcForm& fm, int field)
    {
        if (field == list)
            fm.SetValue(detail, detailOf(fm.Sel(list)));
    };
    form.Validate = [&](CGcForm& fm, int button)
    {
        if (button == 100)
        {
            std::wstring all;
            for (int i = 0; i < (int)entries.size(); i++)
                all += detailOf(i) + L"\r\n";
            GcCopyText(fm.Hwnd, all);
            return false;
        }
        if (button == 101 && repo != nullptr)
        {
            repo->Log->Clear();
            SendMessageW(fm.Fields[list].Ctl, LB_RESETCONTENT, 0, 0);
            fm.SetValue(detail, std::wstring());
            entries.clear();
            return false;
        }
        return true;
    };
    form.Show(f->HWindow);
}

void GcLogWindowClose()
{
}

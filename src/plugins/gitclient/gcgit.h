// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcgit.h - Git detection (research D4), repository discovery (D5), identity, repository state
// files, the trust scan (D17) and the readers of refs, status, history, details and diffs.

#pragma once

#include <mutex>
#include "gcprocess.h"
#include "../../common/salgitparse.h"
#include "../../common/salgitrules.h"

enum CGcGitState
{
    ggsOk,
    ggsMissing, // no git.exe on PATH
    ggsOffPath, // installed (OffPathInstall) but not on PATH
    ggsTooOld,  // older than 2.41
};

struct CGcGitInfo
{
    CGcGitState State = ggsMissing;
    std::wstring Path; // git.exe used
    CSalGitVersion Version;
    CSalGitVersion Lfs;          // Valid = Git LFS installed
    std::wstring OffPathInstall; // ggsOffPath: where Git for Windows was found
    bool NoAnswer = false;       // 458 review round 3 (D): ggsMissing because "git --version" did not end in time
    bool BelowSecurityFloor() const
    {
        return Version.Valid && !SalGitVersionAtLeast(Version, SALGIT_SAFE_MAJOR, SALGIT_SAFE_MINOR, SALGIT_SAFE_PATCH);
    }
};

// cached; 'force' detects again (Detect Git again)
CGcGitInfo GcDetectGit(bool force);
// the last detection without running Git (UI thread; State ggsMissing before the first detection)
CGcGitInfo GcDetectGitCached();

struct CGcRepoPaths
{
    std::wstring TopLevel; // Windows form; bare: the git dir
    std::wstring GitDir, CommonDir;
    std::wstring SuperProject; // submodule: the containing work tree
    bool Bare = false, Shallow = false, LinkedWorktree = false;
    std::string Identity; // hex identity of TopLevel
    // 455 H1: the top level in the spelling of the folder it was opened from (a SUBST drive, a
    // mapped share) when that differs from Git's; "" = Git's spelling is the one
    std::wstring PanelTop;
};

enum CGcDiscoverResult
{
    gdrOk,
    gdrNotRepo,
    gdrOwnership, // "detected dubious ownership" (Q074)
    gdrError,
};

// 'safeDir' non-empty: "-c safe.directory=<safeDir>" (Open this time only)
CGcDiscoverResult GcDiscover(const std::wstring& folder, const std::wstring& safeDir, CGcRepoPaths* out,
                             std::wstring* message, CGcCommandLog* log);

// hex of volume serial + file id of a folder ("" when it cannot be read)
std::string GcIdentityOf(const std::wstring& path);

struct CGcRepoState
{
    bool Merge = false, Rebase = false, RebaseInteractive = false, CherryPick = false, Revert = false, Bisect = false;
    bool Sparse = false, CommitGraph = false, Partial = false;
    int RebaseStep = 0, RebaseTotal = 0;
    std::string RebaseHeadName;
    std::string OpMessage; // the summary Git prepared for a merge / cherry-pick / revert (MERGE_MSG)
    char Sequencer = 0;    // 455 G1: a queue in .git/sequencer/todo - 'p' picks, 'r' reverts, 0 none
    bool Any() const { return Merge || Rebase || CherryPick || Revert; }
};

CGcRepoState GcReadRepoState(const CGcRepoPaths& p);

// review round 4 (D-F1): Open Safely of a repository whose configuration includes other files. An
// include can come into force after the scan - `includeIf "onbranch:..."` / `hasconfig:` follow HEAD
// and the remotes, and a target in the work tree arrives with a checkout - and the keys it brings
// were never switched off: the repository's filters ran after a Switch. The scan is therefore
// repeated before every step of a job and before every refresh (GcTrustRecheck), and what it finds
// is switched off for every later command of the tab (all copies of its context share this set).
struct CGcTrustLive
{
    CGcRepoPaths Paths;
    std::mutex Lock;
    std::vector<std::wstring> Extra; // "-c" values found after the tab was opened
    void Add(const std::vector<std::wstring>& v)
    {
        std::lock_guard<std::mutex> g(Lock);
        for (const std::wstring& x : v)
            if (std::find(Extra.begin(), Extra.end(), x) == Extra.end())
                Extra.push_back(x);
    }
    std::vector<std::wstring> Get()
    {
        std::lock_guard<std::mutex> g(Lock);
        return Extra;
    }
};

// a repository's context for running commands
struct CGcRepoCtx
{
    std::wstring Top;
    std::wstring Ceiling; // tab contexts: discovery never goes above Top (SalGitCeilingOf, review round 4)
    bool Untrusted = false;
    std::wstring SafeDir;
    CGcCommandLog* Log = nullptr;
    CGcCancel* Cancel = nullptr;
    std::vector<std::wstring> Neutralize; // untrusted: the repository's programs switched off
    // a context copied into a worker's job keeps its tab's log and cancel flag alive: the tab (and
    // the window) may close while the job still runs Git (the job then writes into a log no one reads)
    std::shared_ptr<CGcCommandLog> KeepLog;
    std::shared_ptr<CGcCancel> KeepCancel;
    std::shared_ptr<CGcTrustLive> Live; // untrusted with includes: the set found later (D-F1)
    HWND SignInOwner = NULL;            // 457: the Git window a sign-in question goes to
    int TabId = 0;
    std::wstring TabTitle;

    CGcRun Make(std::initializer_list<std::wstring> args, CGcClass cls = gccRead) const
    {
        CGcRun r;
        r.Args.assign(args.begin(), args.end());
        r.Dir = Top;
        r.Class = cls;
        r.Untrusted = Untrusted;
        r.SafeDirectory = SafeDir;
        r.Cancel = Cancel;
        r.Log = Log;
        r.Neutralize = Neutralize;
        if (Untrusted && Live)
            for (const std::wstring& v : Live->Get())
                if (std::find(r.Neutralize.begin(), r.Neutralize.end(), v) == r.Neutralize.end())
                    r.Neutralize.push_back(v);
        if (!Ceiling.empty())
            r.Env.push_back({L"GIT_CEILING_DIRECTORIES", Ceiling});
        r.SignInOwner = SignInOwner;
        r.TabId = TabId;
        r.TabTitle = TabTitle;
        return r;
    }
    CGcRun Make(const std::vector<std::wstring>& args, CGcClass cls = gccRead) const
    {
        CGcRun r = Make({}, cls);
        r.Args = args;
        return r;
    }
};

std::vector<CSalGitTrustFinding> GcTrustScan(const CGcRepoCtx& ctx, const CGcRepoPaths& p);
// D-F1: an untrusted context with includes scans again and switches off what it finds now (worker)
void GcTrustRecheck(const CGcRepoCtx& ctx);

// readers
bool GcReadRefs(const CGcRepoCtx& ctx, std::vector<CSalGitRef>* refs, std::wstring* err);
bool GcReadStashes(const CGcRepoCtx& ctx, std::vector<CSalGitStash>* stashes);
bool GcReadStatus(const CGcRepoCtx& ctx, CSalGitStatus* st, std::wstring* err);
bool GcReadShow(const CGcRepoCtx& ctx, const std::string& oid, CSalGitShowRecord* rec);
// files changed by 'b' against 'a' ("" a = first parent of b / root; "" b = working tree vs. a)
bool GcReadChanges(const CGcRepoCtx& ctx, const std::string& a, const std::string& b, std::vector<CSalGitChange>* out);
std::string GcReadConfigValue(const CGcRepoCtx& ctx, const wchar_t* key);
bool GcUsesLfs(const CGcRepoCtx& ctx, const CGcRepoPaths& p);

struct CGcLogQuery
{
    bool AllBranches = true;
    bool ShowRemotes = true;
    bool TopoOrder = false;
    bool FirstParent = false;
    bool ShowTags = true;
    std::string Author;  // filter (case-insensitive)
    std::string Message; // filter (fixed string, case-insensitive)
    int Skip = 0;
    int Max = 0;             // 0 = all
    bool IncludeHead = true; // FALSE on an unborn branch
};

// streams the history; 'onRecords' gets batches of parsed records; FALSE when Git failed
bool GcStreamLog(const CGcRepoCtx& ctx, const CGcLogQuery& q,
                 const std::function<void(std::vector<CSalGitLogRecord>& batch)>& onRecords, std::wstring* err);

// the text of a file at a revision ("" rev = the index), raw bytes
bool GcCatFile(const CGcRepoCtx& ctx, const std::string& rev, const std::string& path, std::string* out);

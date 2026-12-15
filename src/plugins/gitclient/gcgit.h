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

#define WM_GC_TRUSTCHANGED (WM_APP + 4499) // 493: a tab's trust state changed (wParam = tab id)

// 493: what a trust scan read, each item stamped immediately before it was read (a change made while
// the scan runs shows at the next check): 'F' a configuration file - its size, times and, up to 1 MiB,
// its SHA-256; 'D' a hooks folder - its entries with their sizes and times; 'N' a folder that can hold a
// submodule's Git folder (.git/modules, nested) - the names of its folders
struct CGcTrustWatch
{
    std::vector<std::pair<char, std::wstring>> Items;
    std::string Stamp;     // with the configuration files' SHA-256 (checked before a batch)
    std::string Quick;     // without (checked before every run)
    bool Full = false;     // 493 (review 1, S3): an include the stamp cannot follow - every batch start scans in full
    std::wstring TopHooks; // the repository's hooks folder as the scan listed it (review 2, N-A)
    void File(const std::wstring& path);
    void Entry(const std::wstring& path); // exists, and a folder or a file (a submodule's .git)
    void Dir(const std::wstring& path);
    std::string Ref(const std::wstring& path); // a ref file (review 3): its symbolic target, or ""
    void Names(const std::wstring& path);
};

// 493 (review round 4 of 455, D-F1, generalised): the trust state of a tab, shared by every copy of
// its context and every run built from it. Every Git run of the tab first compares the stamp of what
// the last scan read (GcRun -> GcTrustCheckRun: sizes, times and folder entries - skipped within 250 ms
// of the tab's last check, the runs of one batch), every batch start also the configuration files'
// content (GcTrustRecheck: refresh, job step, diff load, Undo); on a change the whole scan runs again and
// SalGitTrustRescanned decides: a trusted tab whose findings differ from the trusted set drops to Open
// Safely, a tab opened safely switches off what is found now too. The files the repository's own
// configuration includes are stamped too (and HEAD for an `includeIf "onbranch:..."`); an include the
// stamp cannot follow (`hasconfig:`, a `~` path, a reftable repository's `onbranch:`, an include of a
// submodule's configuration) makes every batch start a full scan (Watch.Full: GcTrustRecheck) - such an
// include comes into force without any file of the stamp changing (review 1 S3, review 2). A change
// the window shows is posted to it (WM_GC_TRUSTCHANGED).
struct CGcTrustLive
{
    // what the scan runs with (the tab's, set once when the tab opens)
    CGcRepoPaths Paths;
    std::wstring Top, Ceiling, SafeDir;
    HWND Owner = NULL;
    int TabId = 0;
    std::mutex Lock;     // State, Serial, Watch, Stamp
    std::mutex ScanLock; // one check (and scan) of the tab at a time
    CSalGitTrustState State;
    unsigned Serial = 0;   // increments with every change the window shows
    CGcTrustWatch Watch;   // what the last scan read ("" stamp: scan at the next check)
    ULONGLONG Checked = 0; // GetTickCount64 when the last check began (a run's check within 250 ms is skipped)
    bool IsUntrusted()
    {
        std::lock_guard<std::mutex> g(Lock);
        return State.Untrusted;
    }
    CSalGitTrustState Get(unsigned* serial)
    {
        std::lock_guard<std::mutex> g(Lock);
        if (serial != nullptr)
            *serial = Serial;
        return State;
    }
};

// 493: the tab's current decision applied to a run (untrusted switches, the keys switched off); a run
// is never made trusted by it
void GcTrustApply(CGcTrustLive& live, CGcRun& run);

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
    std::shared_ptr<CGcTrustLive> Live; // 493: the tab's shared trust state (every tab context has one)
    HWND SignInOwner = NULL;            // 457: the Git window a sign-in question goes to
    int TabId = 0;
    std::wstring TabTitle;

    // 493: the decision now - the context's own flag or the tab's state (a scan may have dropped the tab
    // to Open Safely after the context was copied)
    bool IsUntrusted() const { return Untrusted || (Live && Live->IsUntrusted()); }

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
        if (Live)
        {
            r.Trust = Live; // (GcRun checks the stamp and applies the decision again)
            GcTrustApply(*Live, r);
        }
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

// 'watch' (493): receives what the scan read, stamped (optional)
std::vector<CSalGitTrustFinding> GcTrustScan(const CGcRepoCtx& ctx, const CGcRepoPaths& p, CGcTrustWatch* watch = nullptr);
// 493: before a batch (job step, refresh, diff load, Undo) of a tab: the stamp checked (a tab with an
// include: a full scan) and the tab's state updated (worker)
void GcTrustRecheck(const CGcRepoCtx& ctx);
// 493: GcRun's first step for a run with a trust state: the stamp checked, a scan on a change, the
// decision applied to the run; a scan stopped by the run's cancel leaves the run untrusted
void GcTrustCheckRun(CGcRun& run);
// 493 (review 1, S2): after the plug-in's own successful change of the tab's configuration ('written':
// SalGitTrustOwnWrite; 'before' = the tab's state before the change): the scan, and TRUE when the tab
// stays trusted with the new set - '*value' is that set's value, which the window stores (worker or
// a pumped wait: a scan)
bool GcTrustAdoptOwnWrite(const CGcRepoCtx& ctx, const CSalGitTrustState& before,
                          const std::vector<std::pair<std::string, std::string>>& written, uint32_t* value);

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

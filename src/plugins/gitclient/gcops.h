// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcops.h - safety of the Git window's operations (Q052-Q055, FR-094..FR-098): the safety
// snapshots of files an operation throws away (refs/tandem/safety/*), the operation journal and
// Edit > Undo of the last operation, the commit message drafts.

#pragma once

#include "gcgit.h"

struct CGcTabRepo;
class CGcFrame;

// --- snapshots (worker threads) ---

// stores the current content of the working-tree files 'paths' (repository-relative, '/') in a
// commit kept by a new refs/tandem/safety/... ref; returns the ref, "" when no file existed or on
// an error ('err')
std::string GcMakeSnapshot(const CGcRepoCtx& ctx, const std::vector<std::string>& paths, const std::string& op, std::wstring* err);
// the index as a tree ("" when the index has conflicts)
std::string GcWriteIndexTree(const CGcRepoCtx& ctx);
// the commit a ref points at ("" = none)
std::string GcRevParse(const CGcRepoCtx& ctx, const std::string& rev);
// deletes the snapshots older than the configured days beyond the newest ones kept
void GcPruneSnapshots(const CGcRepoCtx& ctx);

// --- operations ---

struct CGcJobStep
{
    std::vector<std::wstring> Args;
    bool HasStdin = false;
    std::string Stdin;
    std::vector<std::pair<std::wstring, std::wstring>> Env;
    bool MayFail = false; // a failure does not stop the job (its result is not the job's)
    // the step runs only when 'VerifyRef' still names 'VerifyOid' (a stash by position, FR-099)
    std::string VerifyRef, VerifyOid;
    // "stash pop" of the stash whose message ends with this token (one this job or an earlier
    // one put aside); no such stash = nothing was put aside, the step is skipped
    std::string PopStashToken;
    // 451: the step's row in the progress window ("" = by its arguments, contracts/git-steps.md),
    // the note while it runs when it cannot be cancelled (0 = the general one)
    std::wstring Title;
    int NoCancelId = 0;
    std::wstring NoCancelArg;
    // 451: run on the worker just before the step (local reads; it may change the arguments - the
    // two-step pull's merge / rebase is decided after its fetch); false = the step fails with
    // '*error' (Git's or the plug-in's text) and the rest is skipped as after a write failure
    std::function<bool(const CGcRepoCtx& ctx, std::vector<std::wstring>* args, std::string* error)> Prepare;
    // 455 P1: a step that changes files but may be cancelled (a merge tool waiting for a window)
    bool Cancellable = false;
    // 493 (review 1, S2): run on the worker right after the step succeeded, before anything else of
    // the job (the trust state after the plug-in's own change of the configuration)
    std::function<void(const CGcRepoCtx& ctx)> AfterOk;
};

// one write / network operation of a tab: runs its steps on a worker, journals it (refs, index
// and the snapshot before / after), shows progress and errors, refreshes the tab and the panels
struct CGcJob
{
    int OpId = 0;   // IDS_OP_*
    std::wstring Name; // 451: the heading's name ("" = IDS_OP_*; a menu name where IDS_OP_* is generic)
    std::string Op; // journal name ("stage", "commit", ...); "" = not journaled
    std::string Summary;
    CGcClass Class = gccWrite;
    std::vector<CGcJobStep> Steps;
    std::vector<std::string> SnapshotPaths; // files whose content the operation throws away
    std::string Snapshot;                   // a commit the undo needs (a dropped stash)
    // more paths for the snapshot, found on the worker right before the first step (the files a
    // reset or an abort throws away as they are then, not as the last refresh saw them)
    std::function<std::vector<std::string>(const CGcRepoCtx& ctx)> SnapshotPathsFn;
    std::string StashToken; // the job put local changes aside under this token: a failure says so
    // UI thread, after the job (also on failure); TRUE = the error was handled (no error panel)
    std::function<bool(const CGcResult& r)> After;
    bool RefreshHistory = false;
    int TabId = 0; // 455 T1: the tab the job belongs to (0 = the active one)
};

// starts 'job' in its tab (job.TabId, else the active one); FALSE when the tab is busy (the user was told)
bool GcRunJob(CGcFrame* f, CGcJob job);
// a unique token for the message of a stash the plug-in makes ("... #<token>")
std::string GcNewStashToken();
// the stash push step that puts local changes aside under 'token'; the pop step that brings them back
CGcJobStep GcStashPushStep(const std::string& what, const std::string& token);
CGcJobStep GcStashPopStep(const std::string& token);
// the paths that differ from HEAD (index or work tree) plus untracked files 'target' has (worker)
std::vector<std::string> GcPathsLostByReset(const CGcRepoCtx& ctx, const std::string& target);
// a remote-tracking ref that contains 'oid' ("" = none; UI thread, a short Git run)
// 'pumped': the window's thread asks (455 P7, GcRunPumped)
std::string GcRemoteContaining(const CGcRepoCtx& ctx, const std::string& oid, bool pumped = false);
// writes 'bytes' as the file exactly (temporary file + SalReplaceWithTempW); "" or the error
std::wstring GcWriteFileExact(const std::wstring& target, const std::string& bytes);
// a step with the paths of 'files' on stdin (NUL-separated, --pathspec-from-file)
CGcJobStep GcPathStep(std::vector<std::wstring> args, const std::vector<std::string>& paths);

// --- journal (UI thread) ---

// records an operation that finished (also on disk, when the repository has an identity)
void GcJournalAdd(CGcTabRepo* repo, const CSalGitJournalEntry& e);
// TRUE when Edit > Undo can undo the last operation; 'name' = its display name
bool GcCanUndo(CGcTabRepo* repo, std::wstring* name);
// undoes the last operation (asks first)
void GcUndoLast(CGcFrame* f);
// the current time for a journal entry (ISO 8601 UTC)
std::string GcJournalTime();

// --- drafts ---
void GcSaveDraft(CGcTabRepo* repo);
std::wstring GcLoadDraft(CGcTabRepo* repo);
std::vector<std::wstring> GcLoadMessages(CGcTabRepo* repo); // newest first, at most 20
void GcRememberMessage(CGcTabRepo* repo, const std::wstring& message);
void GcForgetAllMessages(); // ClearHistory: every repository's messages.txt

// --- the command log ---
void GcShowCommandLog(CGcFrame* f);
void GcLogWindowClose();

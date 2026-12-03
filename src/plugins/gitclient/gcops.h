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
};

// one write / network operation of a tab: runs its steps on a worker, journals it (refs, index
// and the snapshot before / after), shows progress and errors, refreshes the tab and the panels
struct CGcJob
{
    int OpId = 0;   // IDS_OP_*
    std::string Op; // journal name ("stage", "commit", ...); "" = not journaled
    std::string Summary;
    CGcClass Class = gccWrite;
    std::vector<CGcJobStep> Steps;
    std::vector<std::string> SnapshotPaths; // files whose content the operation throws away
    std::string Snapshot;                   // a commit the undo needs (a dropped stash)
    // UI thread, after the job (also on failure); TRUE = the error was handled (no error panel)
    std::function<bool(const CGcResult& r)> After;
    bool RefreshHistory = false;
};

// starts 'job' in the active tab; FALSE when the tab is busy (the user was told)
bool GcRunJob(CGcFrame* f, CGcJob job);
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

// --- the command log ---
void GcShowCommandLog(CGcFrame* f);
void GcLogWindowClose();

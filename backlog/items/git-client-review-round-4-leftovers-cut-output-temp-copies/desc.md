---
title: Git Client review round 4 leftovers: cut output, temp copies, locks, tooltips
type: bug
status: open
severity: 3
area: git-client
source: review:455
who: agent
created: 2026-12-07
updated: 2026-12-13
verified: -
effort: M
feature: -
related: [git-client-trust-value-is-a-32-bit-hash-and-a-hook-is]
depends-on: []
reason: -
---

# Git Client review round 4 leftovers: cut output, temp copies, locks, tooltips

## Problem

Review round 4 of the Git Client (2026-12-07, six reviewers, after feature 455) left these
severity 1-3 findings unfixed (by the rule, low findings go to the Inbox):

1. **Cut output read as complete (sev 3).** A command whose output passes the 256 MiB limit
   (`CGcResult::OutCut`) is parsed as if complete: `GcReadStatus` (a status of millions of files
   lists only a prefix) and the trust scan's `readConfig` in `GcTrustScan` (a 270 MB `.git\config`
   whose tail holds a program key gives no finding: the repository opens trusted, without the
   question). A failed `config --local` read is skipped the same way (fail open).
2. **Temporary copies never removed (sev 2).** `%TEMP%\TandemGitClient\<tag>-<pid>-<n>` folders of
   View at a commit, conflict compares and the comparator stay for ever, with read-only copies of
   private repository content. Since round 4 (D-F4) the comparator makes one folder per request
   too, so they pile up faster (verification 2 W-F7).
3. **Lock files after a cancel (sev 3).** Cancel of a network step ends Git by `TerminateJobObject`:
   a cancel during the ref update leaves `refs/remotes/...lock`, `packed-refs.lock` or
   `shallow.lock`, and every later fetch fails until the file is deleted by hand. The unload's
   3 s wait for a background fetch (round 4) ends it the same way, so it is hit more often on a slow
   remote (verification V-F5) - better: cancel the background fetch as soon as the close is asked.
4. **Ownership dialog result (sev 2).** A close-time `IDCANCEL` dispatched during the ownership
   dialog's pumped `Validate` is overwritten by the button's result (`Show` returns Trust).
5. **Stale tooltips (sev 2).** `CGcTabs::Relayout` and `CGcBand::Relayout` register tools 1..n and
   never delete the excess: a closed tab's rectangle still shows its path; `CGcList::Reset` keeps
   `TipRow` / `TipText`.
6. **Commit box cleared (sev 2).** A commit clears the message box even when the user edited it
   while the commit ran.
7. **History selection with the worktree row after a reload (sev 3, final verification of round 4).**
   `SelOids` never records that the "Uncommitted changes" row was selected, so a reload cannot
   rebuild such a selection: (a) focus on the worktree row with commits selected - `LoadHistory`
   keeps the focus but `CGcList::Reset` (one row while the commits are cleared) drops the commit
   rows, nothing calls `SelectCommits`, the details still compare the worktree with the commit;
   (b) focus on a commit with the worktree row selected - the restore brings back only the commits,
   the details still show "worktree vs commit"; (c) Ctrl+Up / Down during the load moves the focus
   without changing `FocusOid`, so the final restore (guarded by "focus still on the focused
   commit", `ff6e44bd`) never completes a selection cut by streaming.

## Evidence

At `7b05b1f0` (and the round 4 commit after it):

- 1: `src/plugins/gitclient/gcgit.cpp` `GcReadStatus` (`if (!r.Ok())` only), `GcTrustScan` lambda
  `readConfig` (`if (!res.Ok()) continue;`, `OutCut` never checked) and the `.git\modules` loop's
  `config --file` read. Reviewer D measured the config case: 271,890,192 bytes printed, the
  `core.fsmonitor` key in the cut tail.
- 2: `src/plugins/gitclient/gccommands.cpp` `GcExtractTemp`, `src/plugins/gitclient/gcdiffwnd.cpp`
  `GcDiffExtract` - no code deletes the folder.
- 3: `src/plugins/gitclient/gcprocess.cpp` (cancel = `TerminateJobObject`), `gcops.cpp` the job's
  cancel path.
- 4: `src/plugins/gitclient/gcform.cpp` (button branch: `Result = id; EndDialog`),
  `gcdialogs.cpp` ownership dialog `Validate` (`GcPumped`), `gcframe.cpp` close posts `IDCANCEL`.
- 5: `src/plugins/gitclient/gcwidgets.cpp` `CGcTabs::Relayout`, `CGcBand::Relayout`, `CGcList::Reset`.
- 6: reviewer B's note; `gccommands.cpp` commit completion.
- 7: `src/plugins/gitclient/gcframe.cpp` `GcRestoreHistoryFocus`, `CGcFrame::LoadHistory`,
  `CGcFrame::SelectCommits`; `gcwidgets.cpp` `CGcList::Reset`, `CGcList::MoveFocus` (Ctrl moves the
  focus only). By code reading at `ff6e44bd` (fix-log *Review round 4*, final verification).

All by code reading except 1 (config case measured with git 2.51.1).

## Expected

1. `OutCut` or a failed read of the repository's own configuration is a fail-closed scan marker
   (with its own text: "the configuration could not be read whole"); a cut status is an error.
2. At unload the plug-in removes its own `*-<pid>-*` folders (read-only flag cleared first); at
   load, folders of processes that no longer run.
3. After a cancelled network step, the lock files Git names in its error (or the known ones newer
   than the step's start) are removed, or the user is told which file to delete.
4. The dialog ignores a button result after it was ended by `IDCANCEL`.
5. Excess tools are deleted (`TTM_DELTOOL`); `Reset` clears the list's tip.
6. The box is cleared only when its text is still the committed message.
7. `SelectCommits` records whether the worktree row is in the selection (`SelWorktree`); the
   restore rebuilds `{0} + commits` from it and calls `SelectCommits` when anything is missing; a
   per-tab "restore pending" flag (set while streaming, cleared by a real selection change)
   replaces the focus-position guard.

## Notes

Severity 3: hardening and rare paths - nothing here loses data on a common path. Each part is small;
they can be fixed one by one. The round 4 fixes themselves are in
`specs/455-git-client-audit/fix-log.md`, section *Review round 4*.

## Log

- 2026-12-07 — created (source review:455)
- 2026-12-07 — extended: part 7, History selection with the worktree row after a reload (final verification of round 4)
- 2026-12-13 — moved to Next

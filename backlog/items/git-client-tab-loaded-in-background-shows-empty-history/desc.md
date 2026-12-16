---
title: Git Client: a restored tab can show an empty History until it is reopened
type: bug
status: in-progress
severity: 5
area: other-plugins
source: manual
who: agent
created: 2026-12-16
updated: 2026-12-16
verified: 2026-12-16 4a6fbb65
effort: M
feature: 508
related: []
depends-on: []
reason: -
---

# Git Client: a restored tab can show an empty History until it is reopened

## Problem

A user starts the Git Client with tabs restored from the last session and
switches to one of them: the History view is empty (no commits, the status
bar says `0 commits`, the state is idle), while the sidebar shows the
branches, so the tab did load. Nothing reloads it on its own; the
maintainer closed and reopened the tab each time (seen several times,
reported 2026-12-16, screenshot `tandemcommander_5Qhm98o7nU.png` in
`attachments/`). The cause is not a version change: any tab whose first
read ends while another tab is active is left without its history. In the
same switch the changed-files header keeps the previous tab's count
(`10 files` over an empty list in the screenshot).

## Evidence

By reading at `55cb1f11` (`src/plugins/gitclient/gcframe.cpp`, not yet
reproduced on the build):

1. `CGcFrame::Refresh` (`:1211`), its completion on the UI thread: sets
   `repo->Loaded = true` (`:1340`), then `if (repo != Repo()) return;`
   (`:1341`) - **before** `if (history || refsChanged) LoadHistory(repo);`
   (`:1350`). A tab that is not the active one when its read ends gets its
   refs and status but never a history load, although it was asked for
   (`history == true`, and `refsChanged` is true for a first load,
   `!repo->Loaded`).
2. `CGcFrame::ActivateTab` (`:2064`) reloads only
   `if (repo->Stale || !repo->Loaded)` (`:2107`). The tab above is
   `Loaded` and not `Stale`, so switching to it shows `repo->Commits` as
   they are: empty. A later automatic refresh does not help either - it
   loads the history only when the refs changed (`:1350`).
3. How a tab gets there:
   - **start-up**: the window opens at the panel's repository
     (`OpenPath(p, true)`, `:969`) and the saved tabs are restored in
     parallel (`?restore`, `:1001`); each repository's look-up ends in
     any order. A restored tab that takes the start page's place is
     activated (`GcAddRepoTab`, `gcdialogs.cpp:459` -> `ActivateTab` ->
     `Refresh(repo, true)`); when the panel's repository (here the large
     `tandemcommander` repository, a slower look-up) arrives a moment later
     and is activated, the first tab's refresh ends in the background ->
     empty History when the user returns to it. The screenshot fits: two
     tabs, `tandemcommander-web` (small, restored) shown empty after the
     switch from `tandemcommander`;
   - **any time**: a tab is activated (first load, or `Stale`) and the user
     switches to another tab before that refresh ends.
4. Paths that do recover it: *Refresh* / F5 (`CM_REFRESH`,
   `gccommands.cpp:1445` -> `Refresh(repo, true)` while active), a change
   of the refs, closing and reopening the tab. Confirmed by the
   maintainer on 2026-12-16: F5 on the empty tab brings the history back -
   consistent with a skipped history load, not with a failed `git log` or
   damaged tab state.
5. Changed-files header: `ActivateTab` clears `Changed.Files` and resets
   the list (`:2084`) but not `Changed.Header` (set only in the selection
   paths, `:1651`, `:1712`, `:1754`), so the previous tab's
   `IDS_D_FILES` count stays over the empty list.

## Expected

A tab whose history was never loaded, or whose history load was skipped
while it was in the background, loads its history when it is activated (or
when its read ends, if it is still active by then); switching tabs during a
first load never leaves a tab with an empty History. Switching tabs clears
the changed-files header with the list. A GUI probe on the hidden desktop
shows it: two repositories, a tab switch timed so the first tab's refresh
ends in the background (a seam or a slow repository), then back to it ->
the commits are listed without F5; the negative control on the code of
`55cb1f11` shows the empty History.

## Approach

- Keep a per-tab flag "history wanted" (set when `Refresh` was asked for
  `history` or saw `refsChanged`, cleared by `LoadHistory`); in the
  completion, when the tab is not active, keep the flag instead of
  dropping the request; `ActivateTab` loads the history when the flag is
  set or when `Loaded && Commits.empty() && !HistoryLoading` and the
  repository has a HEAD. Alternatively start `LoadHistory` for background
  tabs too - it already works for an inactive tab (`AppendHistory` only
  skips the UI) - but that runs `git log` for every restored tab at start-up;
  measure the cost on a large repository before choosing it.
- Check the other early returns of the completion for the same pattern
  (`UpdateStatusBar` / `Sidebar.Rebuild` of an inactive tab are rebuilt by
  `ActivateTab`; the history is the one that is not).
- Clear `Changed.Header` text in `ActivateTab`.
- Read the Git Client area entries of `specs/FEATURE-HISTORY.md` (449,
  455, 459, 462 restore order) before changing the restore path.

## Notes

Severity 5: the History view does not work for that tab, a workaround
exists (F5 / *Refresh*, or reopening the tab). The changed-files header is
cosmetic (severity 2) and of the same origin, so it is fixed here. Not
reproduced on the build yet - the run measures first. The maintainer asked
for this item at position 2 of *Next* on 2026-12-16.

## Log

- 2026-12-16 — created (source manual)
- 2026-12-16 — no related item
- 2026-12-16 — moved to Next position 2
- 2026-12-16 — attached tandemcommander_5Qhm98o7nU.png (116.0 KB)
- 2026-12-16 — evidence: the maintainer confirmed F5 brings the history back (2026-12-16)
- 2026-12-16 — verified at 4a6fbb65: reproduced at 4a6fbb65: hidden-desktop probe, slowed git status - a tab read in the background shows 0 of 5 commits (switch and restore start); also stale header, filter kept
- 2026-12-16 — run started, feature 508

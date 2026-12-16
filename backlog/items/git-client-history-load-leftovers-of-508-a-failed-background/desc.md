---
title: Git Client: history load leftovers of 508 - a failed background load, a double load
type: bug
status: new
severity: 2
area: other-plugins
source: review:508
who: agent
created: 2026-12-16
updated: 2026-12-16
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client: history load leftovers of 508 - a failed background load, a double load

## Problem

Two small leftovers of the history-load design of feature 508 (a tab read in the background loads
its History on activation), found by its refute-first reviews; neither is user-visible in an
ordinary session:

1. A history load (`git log`) that **fails** while its tab is in the background shows no error and
   is not retried when the user returns: the tab shows an empty History until F5 (review 1, NOTE 1;
   older than 508, another cause than its item). Rare: a cancelled or replaced load is ignored by
   its generation; only a real `git log` failure gets there.
2. A tab that is stale, has a remembered history load, and still has a read running when it is
   activated loads its history **twice**: the running read ends while the tab is shown and loads
   it for the remembered wish, then the follow-up read (`RefreshAgain`, asked with history) loads it
   again (review 2, NOTE 2). Costs one extra `git log`; nothing wrong is shown.

## Evidence

At 508's branch (`508-git-history-background-tab`, `src/plugins/gitclient/gcframe.cpp`):

1. `CGcFrame::LoadHistoryMore`, its completion: `ShowError(IDS_OP_LOADHISTORY, ...)` only
   `if (repo == Repo())`; `repo->HistoryError` is kept but `ActivateTab` /
   `SalGitActivateHistory` (`src/common/salgitpage.h`) do not look at it.
2. `CGcFrame::Refresh`: a call while `Refreshing` sets `RefreshAgain` / `RefreshAgainHistory`; the
   running read's completion decides by `SalGitHistoryOnRead(history, refsChanged,
   repo->HistoryWanted, shown)` and loads for the wish; the queued read then loads again.

Source: `specs/508-git-history-background-tab/fix-log.md`, section *Review* (reviews 1 and 2).

## Expected

1. A history load that failed in the background is either retried on activation (the wish kept, as
   508 does for a skipped load) or its error is shown when the tab is activated.
2. One history load per activation in the stale-and-running case (the remembered wish handed to the
   queued read instead of being acted on twice).

## Notes

Severity 2: rare and without wrong content (1 shows an empty History with F5 as the workaround, in
a case only a real `git log` failure reaches; 2 costs one extra `git log`). Both are small changes in
`gcframe.cpp` and the two 508 rules with their saltests (`src/saltests/git508_tests.inc`); probe
`specs/508-git-history-background-tab/probe/probe508.ps1` and its slow-git seam can drive 2 (the
running read slowed), 1 needs a failing `git log` (the wrapper of 455 can make one fail).

## Log

- 2026-12-16 — created (source review:508)
- 2026-12-16 — related item git-client-tab-loaded-in-background-shows-empty-history done in feature 508

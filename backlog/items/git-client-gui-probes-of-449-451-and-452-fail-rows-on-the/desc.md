---
title: Git Client GUI probes of 449, 451 and 452 fail rows on the unchanged plug-in
type: tech-debt
status: open
severity: 3
area: tooling
source: leftover:455
who: agent
created: 2026-12-07
updated: 2026-12-16
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Git Client GUI probes of 449, 451 and 452 fail rows on the unchanged plug-in

## Problem

The regression probes of the Git Client (features 449, 451, 452) no longer pass on the plug-in
they were written for: run in feature 455 on a build whose `gitclient.spl` comes from `e71249a0`
(the plug-in before 455), 449 I1, I3, I4, 451 and 452 report FAIL rows that later features
(451's run window, its two-step pull, 452's tabs, the confirmation questions) made stale or that
race the window's timing. A regression probe that fails on the unchanged code cannot show a
regression: every later change to the Git Client has to compare row by row against a "before"
build, as 455 did.

## Evidence

Results of 455 in `specs/455-git-client-audit/probe/regression/` (`before_*.txt` = the
`e71249a0` plug-in, `after_*` / `after2_*` / `after3_*` = the 455 tree); summary table in
`specs/455-git-client-audit/fix-log.md`, *Proof* > *Regression probes of 449, 451, 452*.
Rows that fail on the unchanged plug-in:

- 449 `probe_i1.ps1`: HISTORY-TIME-light / -dark - 1.6-1.9 s against a 1 s limit on the Debug
  build.
- 449 `probe_i3.ps1`: PULL-FF, PULL-REMEMBERED, PULL-CFG - the 451 run window stays open "done"
  after a two-step pull and the rows count it as an unwanted extra window; PULL-ASK once took
  the new run window for the diverged-pull question (a race).
- 449 `probe_i4.ps1`: CHERRY-PICK, REVERT, RESET-MIXED, RESET-HARD, MERGE-CONFLICT, USE-MINE,
  CONTINUE (and on some runs UNDO, REBASE) - `Drive ... @(1)` answers one dialog where the
  command now asks a second question ("Apply 1 commit to ...?", the reset's question); the later
  rows follow from the state the earlier ones left.
- 451 `probe451.ps1`: RESTORE (the restored tab of the last session is not opened: tabs 1),
  QUICK (a progress window for a quick stage), PULL-ONE-STEP (a background fetch holds the tab
  when the pull is asked: no run window), EXIT ("Another operation is running in this
  repository" box left open, exit code -1).
- 452 `probe452.ps1`: RESTART (the reopened tabs: saved open tabs empty).

## Expected

Each probe passes on the plug-in it guards: a stale row follows the behaviour a later feature
introduced (and says which), a timing row waits for the state instead of a fixed time or a
fixed window order, a row that shows a real defect of the plug-in becomes its own bug item.
`probe_i1` .. `probe_i4`, `probe451.ps1` and `probe452.ps1` then report 0 FAIL on the tree's
Debug build, twice in a row.

## Notes

Severity 3: internal tooling - no user-visible effect, but a later Git Client change cannot use
these probes as a plain regression check. Not measured whether RESTORE (451) and RESTART (452)
hide a real defect of the session restore (both fail on the `e71249a0` plug-in too): the first
step of this item is to tell that apart. Feature 455 already adapted `probe_i2.ps1` (SIGNOFF
race) and `probe451.ps1` (the S2 trust question for its `ext::` remote, the plain `git pull`
references of G2/G3).

## Log

- 2026-12-07 — created (source leftover:455)
- 2026-12-07 — related item git-client-audit-stabilization done in feature 455
- 2026-12-13 — moved to Next
- 2026-12-16 — measured again after 503 (independent check 2026-12-16, results in the session scratchpad): 451 COMMIT-HOOK, PUSH-FAIL, PUSH-FAIL-ICON fail because the probe takes the lingering Stage All window (503 FR-008) - the probe must wait for the Commit window; 452 MENU-ROUTE, CTRL-TAB, PAGE-OPEN-ALREADY, ESC, CTRL-W fail equally before 503 (New Tab last since 462); 455c G3-LOCALUPSTREAM presses OK = Cancel on a running pull (since 461)

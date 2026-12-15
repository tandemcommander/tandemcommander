---
title: Git Client progress bar jumps back to 0 % when an LFS filter or a rebase follows in the same step
type: bug
status: new
severity: 2
area: git-client
source: review:503
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client progress bar jumps back to 0 % when an LFS filter or a rebase follows in the same step

## Problem

Since feature 503 the Git Client's progress bar counts per *activity* of a step: Git's pack
phases share one bar that never goes back, but every other activity in the same step starts the
bar again from 0 %. In a repository with Git LFS files every clone, pull or branch switch goes
"Updating files" 100 % -> "Filtering content" 1 % -> 100 %: the bar jumps back once per
operation. A pull run as one step with a rebase does the same (fetch at 90 %, then "Rebasing
(1/3)" at 33 %). The item of 503 asked for "no jumps back to 0 % between Git's phases"; the
exception was the run's own choice (FR-004 amended in review 2), not the maintainer's.

## Evidence

- `src/common/salgitprogress.h` `CSalGitBarPace::Feed` (commit fb54334c, lines ~836-857): a phase
  outside `SalGitPhaseOrdered` (Filtering, LFS upload / download, Rebasing, Refreshing) sets
  `restart` and `Value = 0`.
- Review 3 of 503 (fix-log `specs/503-git-ui-smooth/fix-log.md`, section Review): Git 2.51.1 and
  git-lfs 3.7.1 output fed through `SalGitProgressForStatus` and `CSalGitBarPace`
  (the reviewer's `trace.exe`, not kept in the tree): LFS switch `backjumps=1`; a one-step pull
  with rebase 90 -> 33.
- saltests `TestGitBarPace503` (`src/saltests/git503_tests.inc`) asserts the current behaviour
  (`sgphFiltering` after `sgphUpdating` -> 0).

## Expected

The bar of a step never goes back in the common LFS and rebase cases: e.g. the files' checkout and
the LFS filter share one bar (bands for Updating + Filtering), a rebase after a fetch continues in
the remaining room, or the step's bar is split by the step's known activities. saltests cover the
LFS clone / pull / switch and a rebasing pull; FR-004 of 503 holds without the exception.

## Notes

Severity 2: a single back jump per operation, explained by the phase text; `main` before 503 jumped
back at every phase change. Recorded by the 503 run under the rule that a review round with only
severity 1-3 findings goes to the Inbox.

## Log

- 2026-12-15 — created (source review:503)

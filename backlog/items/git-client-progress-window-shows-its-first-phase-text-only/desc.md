---
title: Git Client progress window shows its first phase text only about 0.5 s
type: bug
status: new
severity: 1
area: git-client
source: review:503
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: [git-client-progress-bar-jumps-back-to-0-when-an-lfs-filter]
depends-on: []
reason: -
---

# Git Client progress window shows its first phase text only about 0.5 s

## Problem

Feature 503 keeps each phase text of a Git operation on screen at least 0.8 s (FR-005), but the
first one ("Working...") is seen only about 0.5 s: its 0.8 s count starts at the run's start,
while the progress window and the strip appear only 0.3 - 0.4 s later. The text is readable but
shorter than the rule promises.

## Evidence

- `src/plugins/gitclient/gcprogress.cpp` `GcRunPace` (commit fb54334c, line ~541):
  `r.ShownPhase.Feed(phase, now, SALGIT_PHASE_DWELL_MS, urgent)` is fed from the run's start,
  before the window is shown (`ShowNoActivate` sets `Run->ShownAt` later).
- probe503 LONG rows after the fix (`specs/503-git-ui-smooth/probe/result_after_{1,2,3}.txt`,
  `result_after_review{1,2}.txt`): "Working..." 456 - 520 ms; the probe excludes the first and the
  last phase from its check (`probe503.ps1`, the LONG row's phase test). Before 503: 31 - 79 ms.
- Review 3 of 503 (fix-log section Review), NOTE 3.

## Expected

The first phase text stays at least 0.8 s from the moment the window (or the strip) shows it - e.g.
the dwell's clock restarts when the window appears - and the probe's LONG row checks the first
phase too.

## Notes

Severity 1: cosmetic, far better than before 503. Recorded by the 503 run under the rule that a
review round with only severity 1-3 findings goes to the Inbox.

## Log

- 2026-12-15 — created (source review:503)

---
title: Backlog app: remaining-time estimate stalls when a phase runs long
type: bug
status: in-progress
severity: 2
area: tooling
source: manual
who: agent
created: 2026-11-30
updated: 2026-12-01
verified: 2026-12-01 10bb40ce
effort: S
feature: 439
related: []
depends-on: []
reason: -
---

# Backlog app: remaining-time estimate stalls when a phase runs long

## Problem

The maintainer watching a run in the backlog app sees a remaining time that does not move: run 20261130-175007 (feature 433) showed 93 % and "7-8 min remaining" for more than 30 minutes while it went through four rounds of independent review. The figure misleads the maintainer about when the run ends.

## Evidence

- `tools/backlog-app/packages/shared/src/runs/run-progress.ts` (branch `433-portables-file-ops`, bd23de6d), `estimateProgress`: outside the implement phase the share of the current phase is capped at 0.9 (`Math.min(0.9, inPhase / ...)`), so once a phase lasts longer than its weight of the median, the overall fraction freezes (93 % in review). The remaining time then becomes `elapsed / fraction - elapsed` (about 7.5 % of the elapsed time, floored by `elapsed * 1.02 + 60`): it stays at about 8 minutes and grows only slowly.
- The basis text keeps saying "median of 40 closed runs; own pace" although neither still describes the run.
- The review phase has no signal of how many rounds it went through (the trace has one review-agent start per round).

Split off in the planning conversation of `portable-devices-file-operations` (2026-11-30).

## Expected

A run whose phase lasts longer than its expected share never shows a frozen remaining time: either the estimate keeps a credible remaining time for the current phase (e.g. counting a further review round from the trace) or the app says plainly that the run is over its estimate ("over the usual time by N min") instead of a number. A unit test of `estimateProgress` covers a review phase lasting 3x its weight: the shown remaining time is not the stalled value of today, and the basis text says the estimate is exceeded.

## Log

- 2026-11-30 — created (source manual)
- 2026-11-30 — related item portable-devices-file-operations done in feature 433
- 2026-11-30 — moved to Next position 1
- 2026-12-01 — verified at 10bb40ce: measured at 10bb40ce: estimateProgress with review at 1x-4x its weight stays 93 %, remaining 9-13 min, basis unchanged
- 2026-12-01 — run started, feature 439

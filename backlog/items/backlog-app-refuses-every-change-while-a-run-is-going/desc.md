---
title: Backlog app: every change during a run is refused since the folder analysis/
type: bug
status: new
severity: 4
area: tooling
source: manual
who: agent
created: 2027-01-01
updated: 2027-01-01
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Backlog app: every change during a run is refused since the folder analysis/

## Problem

While an autonomous run holds the working tree, the backlog app is the only allowed way to change the backlog. It now refuses every such
change, so the maintainer has to wait until the run ends.

## Evidence

Measured 2027-01-01 at 8bb3221e7, during the run of feature 572: `POST /api/items` answered 409 `check-findings`, "the change would leave check
findings - nothing was changed", with findings of the rule `analysis` in items the change did not touch ("source analysis:2026_12_13 needs the
folder analysis/2026_12_13/").

The side worktree holds `backlog/` only: `SPARSE_PATTERNS` in `tools/backlog-app/packages/server/src/backlog/side-worktree.ts:41`. The rule
`analysis` of the check (66b479746, 2026-12-13) looks for files under `analysis/`. The state shown by `GET /api/state` says `checkClean: true`
all the same.

## Expected

- A change through the app during a run lands on `main`, with items in the backlog whose source is `analysis:...`.
- A real finding of that rule still stops a change.
- A test fails when a rule of the check needs a folder that the side worktree does not have.

## Approach

Add `/analysis/` to the sparse patterns (188 kB), and look for other folders the rules read.

## Notes

By reading, not measured: changes outside a run are not affected, they use the primary working tree.

## Log

- 2027-01-01 — created (source manual)

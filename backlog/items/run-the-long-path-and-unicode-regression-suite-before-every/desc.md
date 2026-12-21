---
title: Run the long-path and Unicode regression suite before every release
type: decision
status: new
severity: 5
area: build-release
source: leftover:523
who: person
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Run the long-path and Unicode regression suite before every release

## Problem

Feature 523 added a repeatable whole-program test of long paths and Unicode names
(`tools/regression/run-regression.ps1`): browse, copy, move, delete, rename, find, view, compare, pack and
unpack in Windows Sandbox, under code page 1250 and "Beta: Use Unicode UTF-8", with `LongPathsEnabled` 0
and 1. The item asked to add the run to the release steps only after the maintainer agrees, so the release
checklist (`backlog/RELEASE.md`, *Preparing the tree*, step 1) does not name it yet.

## Evidence

- The item `long-path-and-unicode-regression-suite`, *Approach*: "Add the run to the release steps only after
  the maintainer agrees."
- `tools/regression/README.md` (how to run it, what fails a row, KNOWN failures);
  `specs/523-regression-suite/fix-log.md` (the measured runs: one state takes about 20 minutes, four states
  about 80; the host's registry key and clipboard are checked unchanged after each run).
- The 0.6.1 portable build fails the row `view_lp32000` with a crash (the heap corruption fixed by 515) - the
  case the suite was written for.

## Expected

The maintainer decides whether the run is a step of *Preparing the tree*; if yes, the step is added to
`backlog/RELEASE.md` (and to `/tandem-release` reference if it checks the closing pass).

## Question

Should every release run the regression suite (all four states) on the Release tree before
`/tandem-release`, with 0 FAIL rows required?

## Options

- **A - yes, a required step.** *Preparing the tree* step 1 gets one more line: `run-regression.ps1` on the
  Release tree, exit code 0 (KNOWN rows allowed, each owned by a backlog item); about 80 minutes of machine
  time; needs Windows Sandbox on the release machine and no other sandbox running.
- **B - yes, but only when the release touches file operations, names, paths, archives or the viewer.** Less
  machine time; a regression elsewhere that breaks these operations is found only by chance.
- **C - no; run it by hand when wanted.** Nothing changes in the release steps.

## Recommendation

A: the run is unattended and costs only machine time, and a crash like 515's is exactly what it catches.

## Log

- 2026-12-21 — created (source leftover:523)

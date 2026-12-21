---
title: Repeatable test of long paths and Unicode names in the running program
type: tech-debt
status: in-progress
severity: 5
area: tooling
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: 2026-12-21 ad107f3de
effort: L
feature: 523
related: [ci-builds-only-debug-and-runs-none-of-the-build-checks]
depends-on: []
reason: -
---

# Repeatable test of long paths and Unicode names in the running program

## Problem

`saltests` check the pure rules, and each feature has its own probe. Nothing runs the main operations
with long and foreign names over the whole program before a release, so a regression or a crash is found
by chance.

## Evidence

A suite for Windows Sandbox was written for the fork comparison of 2026-12-20 and found the crash of
`heap-corruption-after-f3-on-a-32-000-character-path`. Its driver overlooked that crash and reported the
test as passed. Attached as input: `suite.ps1`, `lib.ps1`, `make_testdata.ps1` (comments partly in
Czech). It ran only under code page 1250.

## Expected

One command runs browse, copy, move, delete, rename, find, view, compare, pack and unpack over prepared
names (accented, Chinese, emoji, decomposed, unpaired surrogate; paths of 259, 260, 300, 1,000 and 32,000
characters). It runs with `LongPathsEnabled` 0 and 1, and with code page 1250 and the Windows setting
"Beta: Use Unicode UTF-8". A test fails when the program ends, when the application log holds a crash, or
when items are missing on the disk.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Reuse the attached parts and the sandbox states of feature 464 (`sbx464.ps1`). Keep dumps and the event
log outside the sandbox. Verify results on the disk, not by the absence of a message. Add the run to the
release steps only after the maintainer agrees.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — attached suite.ps1 (73.7 KB)
- 2026-12-20 — attached lib.ps1 (12.5 KB)
- 2026-12-20 — attached make_testdata.ps1 (39.4 KB)
- 2026-12-20 — moved to Next
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — related item heap-corruption-after-f3-on-a-32-000-character-path done in feature 515
- 2026-12-21 — verified at ad107f3de: gap confirmed at ad107f3de: no repeatable long-path/Unicode suite in tools/ or bin/; attached driver ignores crash events in Classify and lacks SbxNative.cs
- 2026-12-21 — run started, feature 523

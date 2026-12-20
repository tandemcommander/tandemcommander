---
title: Repeatable test of long paths and Unicode names in the running program
type: tech-debt
status: open
severity: 5
area: tooling
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: L
feature: -
related: [heap-corruption-after-f3-on-a-32-000-character-path, ci-builds-only-debug-and-runs-none-of-the-build-checks]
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

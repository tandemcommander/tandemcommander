---
title: Recycle Bin delete reads the short form of every item before it starts
type: improvement
status: new
severity: 3
area: long-paths
source: review:518
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Recycle Bin delete reads the short form of every item before it starts

## Problem

Two small findings of review 10 of feature 518 about how a Recycle Bin delete measures the depth of
an item (out of process, in the system's surrogate, the limit is 259 UTF-16 units of the path or of
its short 8.3 form):

1. **Speed.** Every pending item gets two `GetShortPathNameW` calls before the operation starts, also
   an item whose path has at most 259 units (within the limit whatever its short form is). On a local
   disk 0.19 ms per item (50,000 items about 10 s); through `\\localhost\C$` 1.7 ms per item (5,000
   items 8.4 s, a real share several times that) - on the main thread, before the progress window or
   the question appears. Before review 9 of 518 this cost nothing per item.
2. **Precision.** The folder walk adds each entry's short name when it has one, from a top that is
   `min(short form, path)`; Windows takes a path when the path OR its short form has at most 259
   units. Where short names are longer than the names (`a b` -> `AB~1`, `a+` -> `A_~1`), the walk's
   value can exceed both real measures, and a learnt depth limit could set aside a folder Windows would
   recycle. Nothing is lost (the user is asked, default No); it needs many such names.

## Evidence

- Review 10 of feature 518 (`specs/518-path-length-recycle-bin/fix-log.md`, section Review 10), at
  commit 32b353efe: `src/salshdelete.cpp` `CShellDelete::ItemDepth` (lines 902-918) calls
  `ShellDeleteShortUnits` (875-900) for each item from phase 1 of `RunRecycle` (`WithinKnownDepth`,
  line 1043); `src/common/salshdelete.h` `SalShDelChildDepth`, used by `ShellDeleteTreeScan`
  (`src/salshdelete.cpp:717`).
- Measured by the reviewer (driver `m_lpa.exe gsp <folder> 0`, two calls per file): 0.19 ms per item on
  C:, 1.7 ms per item through `\\localhost\C$`. A 249-unit path with a 645-unit short form was
  recycled in and out of process (the rule is "path or short form within 259").

## Expected

- `ItemDepth` reads the short form only for a path over 259 units (and the folder tops `LearnDepth`
  measures); a selection of short paths costs no file-system call per item - measured on a share.
- The folder walk keeps both totals (names and short names) and uses their minimum; a saltests check
  of `SalShDelChildDepth` with a short name longer than the name.
- Probe `rb518_probe.ps1` still PASS 40.

## Notes

Severity 3 (speed of a large selection on a share; the precision part cannot lose data). From review
10 of feature 518, a round with only severity 1-3 findings, which closed the run.

## Log

- 2026-12-21 — created (source review:518)

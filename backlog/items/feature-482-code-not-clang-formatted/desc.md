---
title: Feature 482 code not clang-formatted (DBF layout tests, dbflib blank line)
type: tech-debt
status: new
severity: 1
area: other-plugins
source: review:482
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Feature 482 code not clang-formatted (DBF layout tests, dbflib blank line)

## Problem

The code feature 482 added is not in clang-format's layout: the trailing comments of the new saltests file
are not aligned as clang-format aligns them, `dbflib.cpp` keeps a double blank line where `GetMemoField`
was removed, and the new include in `saltests.cpp` sits between features 110 and 111 with its comment
aligned otherwise than its neighbours. Cosmetic only; the review of 482 rated it severity 1.

## Evidence

Review of feature 482 (refute-first, 2026-12-14), NOTE 1 and NOTE 4: `clang-format --dry-run` (x64) on the
changed files reports 16 trailing-comment alignments in `src/saltests/dbf482_tests.inc` (the
`CHECK(...); // ...` lines of the measured fixtures and boundaries) and the double blank line in
`src/plugins/dbviewer/dbflib/dbflib.cpp` after `cDBF::AppendRecord`; `main`'s `dbflib.cpp` was clean.
`src/saltests/saltests.cpp`: `#include "saldbflayout.h"    // feature 482` after `salzipname.h`.
The violations in `parser.cpp` and elsewhere in `saltests.cpp` exist on `main` too (not this item).

## Expected

`clang-format --dry-run` reports nothing for `dbf482_tests.inc` and `dbflib.cpp`; the include of
`saldbflayout.h` sits with the other feature headers in number order with the comment aligned like its
neighbours. No behaviour change; `saltests` unchanged in count and result.

## Log

- 2026-12-14 — created (source review:482)

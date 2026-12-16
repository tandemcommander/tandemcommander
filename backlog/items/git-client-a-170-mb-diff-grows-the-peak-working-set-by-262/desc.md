---
title: Git Client: a 170 MB diff grows the peak working set by 262 MB again (455 P8 bound)
type: bug
status: in-progress
severity: 6
area: git-client
source: measure:493
who: agent
created: 2026-12-15
updated: 2026-12-16
verified: 2026-12-16 249e9dcc
effort: M
feature: 504
related: []
depends-on: []
reason: -
---

# Git Client: a 170 MB diff grows the peak working set by 262 MB again (455 P8 bound)

## Problem

Feature 455 (P8) bounded what the Git Client reads when it shows a very large diff: a 170 MB diff
grew the program's peak working set by 63 MB and showed the too-large notice, instead of the 677 MB
before. Measured again at the start of 493 (main 7def073c and the 493 branch alike), the same probe
row grows the peak working set by 262 MB: the 150 MB bound of 455 no longer holds. Some later
change of the diff path (features 456-469 touched the Git Client a lot) reads or keeps more of the
output again. With a larger diff the growth may go on until memory runs short - not measured.

## Evidence

- `specs/455-git-client-audit/probe/probe455_e.ps1`, row `P8-BIGDIFFMEM` (bound: growth < 150 MB);
  455's own result in `specs/455-git-client-audit/fix-log.md` (table row P8: +677 MB before, +63 MB
  after).
- Run during 493 with main's plug-in (built from 7def073c):
  `specs/493-git-trust-stale/probe/result_regression_main_455e.txt` - FAIL, working set before 96 MB,
  peak after 358 MB, growth 262 MB, rows 1 after 2.0 s.
- The same with the 493 plug-in: `specs/493-git-trust-stale/probe/result_regression_455e.txt` -
  identical numbers, so 493 did not cause it.
- Git Client commits after 455's proof (`git log b87ee95b..7def073c -- src/plugins/gitclient`):
  456-463 (458 changed run output handling: the 1 MiB stderr cut, the window's reader).

## Expected

The 170 MB diff of `P8-BIGDIFFMEM` grows the peak working set by less than 150 MB again and shows
the too-large notice; the cause is named (bisect over the Git Client commits after b87ee95b), and
a negative control shows the row failing without the fix.

## Decisions

- Stability and security come first; no regression is acceptable: test the fix explicitly and in detail - every case of Expected measured before and after the fix, the regression probes of the whole area (every earlier feature's probe that touches the changed code), negative controls, and an independent review that re-runs the measurements and looks for regressions; each result recorded in the fix-log - the maintainer's request (2026-12-15)

## Log

- 2026-12-15 — created (source measure:493)
- 2026-12-15 — moved to Inbox
- 2026-12-15 — moved to Next position 2
- 2026-12-16 — added to Decisions
- 2026-12-16 — verified at 249e9dcc: reproduced at 249e9dcc: probe455_e P8 growth 261 MB; cause bisected to 1ffac1b9 (log excerpt redacts a whole 32 MiB line)
- 2026-12-16 — run started, feature 504

# Implementation Plan: Git Client - a very large diff stays within its memory bound again

**Branch**: `504-git-diff-peak-memory` | **Date**: 2026-12-16 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/504-git-diff-peak-memory/spec.md`

## Summary

455 P8's bound (a 170 MB diff grows the peak working set by < 150 MB) is broken at 249e9dcc (+261 MB).
Bisected cause: 458 review round 2 (1ffac1b9) made the command log's excerpt of a run's output
(`SalGitLogExcerpt`) read to the end of the line its limit falls in and redact all of it; for one line of
32 MiB that is every byte, copied by each redaction pass (later 458 rounds added passes: 198 -> 230 ->
262 MB). The fix bounds what the excerpt (and the failed-run message, `SalGitRunMessage`) reads: a
pure rule `SalGitExcerptEnd` in `src/common/salgitcred.h` - unchanged for every text whose line ends
fall within the limit + 1 MiB look-ahead + 1 MiB line allowance; a line longer than that is left out
whole (never cut through, the excerpt marked cut). `GcRunRaw` stops copying the whole output for the
log of a run that is not a configuration read.

**Maintainer decisions followed** (spec *Maintainer decisions*, binding): stability and security first,
no regression - every case of *Expected* measured before and after (the feature's probe, 455 part E),
the regression probes of the whole area (below), negative controls (the old plug-in in a copy of the
program; a saltests positive control of the memory measurement), an independent review that re-runs the
measurements; each result in `fix-log.md`.

## Technical Context

**Language/Version**: C++20 (MSVC v143), PowerShell 5 probes
**Primary Dependencies**: none new; header-only rules in `src/common/` (used by the plug-in and saltests)
**Storage**: N/A (nothing stored changes; the command log stays in memory, 500 entries per tab)
**Testing**: `saltests` (pure rules, debug-heap high-water measurement), hidden-desktop probes
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (Git Client, `gitclient.spl`)
**Performance Goals**: a 170 MB diff: peak working set growth < 150 MB (455 P8)
**Constraints**: the redaction of 457 / 458 must hide exactly what it hid (the 8,107-run matrix and the 458 checks unchanged); plug-in ABI untouched
**Scale/Scope**: two header functions, one call site in `gcprocess.cpp`

## Constitution Check

- I Build reproducibility: no new dependency, no build change - PASS.
- II Backward compatibility: no stored format, registry or plug-in interface changes; outputs within the bound are byte-identical - PASS.
- III Incremental modernization: a local fix with tests - PASS.
- IV Windows commitment: N/A.
- V Plugin architecture preservation: `LAST_VERSION_OF_SALAMANDER` and `spl_*.h` untouched - PASS.
- VI UI consistency: no UI text or dialog changes (no `.slt` refresh needed) - PASS.

Re-check after design: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/504-git-diff-peak-memory/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/excerpt-bound.md
├── fix-log.md, tasks.md
└── probe/probe504.ps1 (+ result_*.txt, regression results)
```

### Source Code (repository root)

```text
src/common/salgitcred.h               SalGitExcerptEnd (new), SalGitLogExcerpt, SalGitRunMessage
src/plugins/gitclient/gcprocess.cpp   GcRunRaw: the log reads the run's output without a copy
src/saltests/git504_tests.inc         new checks (+ include and call in saltests.cpp)
```

**Structure Decision**: the rule stays in the existing header-only file the plug-in and saltests share.

## Regression probes of the area (the changed code is reached by every Git run's command log and every failed run's message)

449 `probe_i1`-`probe_i4`; 451 `probe451`; 452 `probe452`; 459 `probe459`; 460 `probe460`; 462 `probe462`;
463 `probe463` (they open repositories, so they run Git - review 1); 455 `probe455_a`-`f`; 457 `signin`, `flicker`; 458 `probe458`;
461 `probe461`; 483 `probe483`; 503 `probe503`. A row that fails after the fix is run again with the
plug-in before the fix (copy of the program) - it must fail there the same way, else it is a regression.

## Complexity Tracking

None.

# Tasks: Git Client - a very large diff stays within its memory bound again (504)

**Input**: `specs/504-git-diff-peak-memory/` (spec.md, plan.md, research.md, contracts/excerpt-bound.md)
**Tests**: requested (maintainer's decision: every case measured before and after, negative controls, regression probes).

## Phase 1: Setup

- [X] T001 Write `specs/504-git-diff-peak-memory/fix-log.md` with the measurement before (455 part E at 249e9dcc, the bisect table, the feature probe's cases)
- [X] T002 Move the measurement probe into `specs/504-git-diff-peak-memory/probe/probe504.ps1` (cases UNSTAGED one line, LINES, STAGED, UNTRACKED, COMMIT, SMALL; `-NoIdle`, `-Repeat`) and store the before results in `specs/504-git-diff-peak-memory/probe/`

## Phase 2: Foundational - the bound as a pure rule

- [X] T003 Add `SALGIT_EXCERPT_LINE_MAX` and `SalGitExcerptEnd` to `src/common/salgitcred.h` per `contracts/excerpt-bound.md`; `SalGitLogExcerpt` reads `text.substr(0, SalGitExcerptEnd(text, limit))`
- [X] T004 `SalGitRunMessage` in `src/common/salgitcred.h` reads err and out through `SalGitExcerptEnd(.., 64 KiB)`, a shortened one counted as cut
- [X] T005 [P] saltests `src/saltests/git504_tests.inc` (+ include and call in `src/saltests/saltests.cpp`): every row of the contract table, identity with the pre-504 rule for texts within the bound (a copy of the old function in the test), a token at the bound still hidden, a long line left out whole and never a byte of it in the excerpt, `SalGitRunMessage` within the bound unchanged, the debug-heap high-water growth of the excerpt of a 32 MiB line < 8 MiB with a positive control (whole-text redaction grows > 64 MiB)

## Phase 3: User Story 1 - a huge diff within the bound (P1)

- [X] T006 [US1] `GcRunRaw` in `src/plugins/gitclient/gcprocess.cpp`: the command log reads `r.Out` itself unless the run is a configuration read (no whole-output copy)
- [X] T007 [US1] Build, saltests, `probe504.ps1` after (all cases, `-Repeat 2`) and `-NoIdle`; `probe455_e.ps1` after -> P8 PASS; results in `probe/`
- [X] T008 [US1] Negative control: the program copy with the plug-in built before the fix (249e9dcc) -> the one-line rows FAIL; and saltests' new memory check against the old excerpt (a copy of the sources) fails

## Phase 4: User Story 2 - no regression (P1)

- [X] T009 [US2] Regression probes of `plan.md` (449 i1-i4, 451, 452, 455 a-f, 459, 460, 462, 463, 457 signin + flicker, 458 probe458, 461, 483, 503) after the fix; every FAIL row re-run with the pre-fix plug-in and compared; results in `specs/504-git-diff-peak-memory/probe/regress/`

## Phase 5: Polish

- [X] T010 `python tools/check_encoding.py --strict` -> TOTAL: 0; `fix-log.md` complete (before / after, commands, results)
- [ ] T011 Independent refute-first review (SKILL step 7) that re-runs the measurements; findings recorded in `fix-log.md`

## Dependencies

T001-T002 -> T003-T005 -> T006 -> T007-T008 -> T009 -> T010 -> T011. T005 parallel with T004 once T003 exists.

## Implementation strategy

US1 is the item; US2 guards the maintainer's no-regression decision. Both close together.

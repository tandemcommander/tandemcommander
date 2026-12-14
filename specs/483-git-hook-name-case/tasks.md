# Tasks: Git Client trust scan sees hooks named in any letter case

**Input**: `specs/483-git-hook-name-case/` (spec.md, plan.md, research.md, data-model.md,
contracts/hook-name-rule.md, quickstart.md)
**Tests**: requested by the spec (FR-006, the item's *Expected*): saltests rows and a probe row.

## Phase 1: Setup

- [X] T001 Start `specs/483-git-hook-name-case/fix-log.md` with the measurement of step 3 (Git 2.51.1 runs `Post-Checkout`; the standalone program's output at 976e6462)

## Phase 2: Foundational

- [X] T002 Create `src/saltests/git483_tests.inc` (`TestGitHookCase483`) with the rows of contracts/hook-name-rule.md, the three rider keys, and a row that `SalGitTrustFindingsAt` with the hook `Post-Checkout` gives exactly one finding with key `hook:Post-Checkout` (FR-004), include it in `src/saltests/saltests.cpp` after `dbf482_tests.inc` and call it after `TestDbfLayout482()`; build and run saltests on the unchanged rule - the new rows MUST fail (negative control, recorded in fix-log.md)

## Phase 3: User Story 1 - a mixed-case hook asks (P1)

**Goal**: `Post-Checkout`, `PRE-COMMIT.EXE` are findings; `.SAMPLE` files are not.
**Independent test**: saltests rows of T002 pass; probe rows HOOK-MIXED / HOOK-EXE ask.

- [X] T003 [US1] Fold the name with `SalGitLower` before the `.sample` and the hook-name tests in `SalGitIsHookFile`, `src/common/salgitrules.h` (the callers keep the on-disk name)
- [X] T004 [US1] Write the probe `specs/483-git-hook-name-case/probe/probe483.ps1` on the 455 probe library: fixtures `h483_lower` (post-checkout, control), `h483_mixed` (Post-Checkout), `h483_exe` (PRE-COMMIT.EXE), `h483_sample` (default samples + post-checkout.SAMPLE - not pre-commit.SAMPLE: on NTFS that is the existing pre-commit.sample); open each, answer the trust question with Open Safely, rows check the question appeared and names the hook; registry backed up and restored
- [X] T005 [US1] Run the probe on the build before the fix (`result_before.txt`: HOOK-MIXED / HOOK-EXE FAIL expected) and after (`result_after.txt`: all PASS) on the hidden desktop

## Phase 4: User Story 2 - rider keys (P3)

- [X] T006 [US2] Add `merge.guitool`, `diff.guitool`, `mergetool.guidefault` to the exact list of `SalGitIsProgramKey` in `src/common/salgitrules.h`

## Phase 5: Polish

- [X] T007 `python tools/check_encoding.py --strict` → TOTAL: 0; `.\build.cmd` → BUILD SUCCEEDED; saltests → 0 failed (record numbers in `specs/483-git-hook-name-case/fix-log.md`)
- [X] T008 Repeat the step-3 measurement (the standalone program against the new header) and record before / after in `specs/483-git-hook-name-case/fix-log.md`

## Dependencies

T001 → T002 → T003 → T004/T005 (T005 needs a before-build: run T004's probe on the build of T002 before T003 is built) → T006 → T007 → T008. T006 is independent of T003 (same file - not parallel).

## Implementation strategy

MVP = US1 (T001-T005). US2 is a one-line rider.

# Tasks: Environment variables passed to the program keep their exact value

**Input**: `specs/445-env-vars-wide/` (spec.md, plan.md, research.md, data-model.md, contracts/salenvdiff.md, quickstart.md)
**Tests**: requested by the spec (FR-006, SC-001, SC-003): saltests checks and the probe.

## Phase 1: Setup

- [ ] T001 Start `specs/445-env-vars-wide/fix-log.md` with the measurement before (probe `env445_probe` at 6ff2e85e, `specs/445-env-vars-wide/probe/result_before.txt`, PASS 3 / FAIL 7; the REGDEL expectation corrected afterwards) and the callers enumerated (`salamdr1.cpp` start, `dialogs4.cpp` option switched on, `mainwnd3.cpp` WM_SETTINGCHANGE "Environment")

## Phase 2: Foundational (the pure rules)

- [ ] T002 Create the header-only `src/common/salenvdiff.h` per `contracts/salenvdiff.md`: `SalEnvEntry`, `SalEnvNameCompare`, `SalEnvParseBlock`, `SalEnvFind`, `SalEnvLauncherOnly` (UTF-8-BOM, SPDX header, English comments)
- [ ] T003 Add `TestEnvDiff445` to `src/saltests/saltests.cpp` (include the header, call it from the test list): parse (skips `=C:` entries, entry without `=`, empty value, CJK / surrogate-pair names and values exact, sorted), lookup finds every element of arrays of 1..12 entries and reports absent names, the old `while (left < right)` lookup as negative control misses at least one present name, launcher-only set (CJK names differing only in CJK letters both kept, case variants `Path`/`PATH` and Greek `ω`/`Ω` treated as one name, entries only in the regenerated block ignored, values exact)

## Phase 3: User Story 1 - a launcher-passed variable arrives whole (P1)

**Independent test**: probe rows ASCII, CJK, MIXED, NAME, KEEP.

- [ ] T004 [US1] Rewrite `CEnvVariables` in `src/salamdr7.cpp` on `salenvdiff.h`: `LoadFromProcess` with `GetEnvironmentStringsW` / `FreeEnvironmentStringsW` + `SalEnvParseBlock`; `FindDifferences` = `SalEnvLauncherOnly`; `ApplyDifferencesToCurrentProcess` re-adds with `SetEnvironmentVariableW` each remembered entry `SalEnvFind` reports absent (a failure traced, the rest still applied); the 32-bit `PROCESSOR_ARCHITECTURE` correction wide; update the block comment (feature 445)
- [ ] T005 [US1] Build (`.\build.cmd`), run `saltests` (0 failed) and the probe after (`specs/445-env-vars-wide/probe/result_after.txt`)

## Phase 4: User Story 2 - the refresh keeps them whole (P2)

**Independent test**: probe rows REGEN-CJK, REGEN-MIXED, REGEN-NAME, REGNEW, REGDEL.

- [ ] T006 [US2] Confirm in `src/salamdr7.cpp` that `RegenEnvironmentVariables` and `InitEnvironmentVariablesDifferences` use only the wide path (no code-page call left in the section), and that the probe's REGEN rows PASS in `specs/445-env-vars-wide/probe/result_after.txt`

## Phase 5: Polish

- [ ] T007 [P] Update the comment of the Debug seam `ProbeDocumentsPathW` in `src/shellib.cpp` that says the environment is copied through the code page (now no longer true)
- [ ] T008 Encoding guard `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [ ] T009 Record before / after, commands and results in `specs/445-env-vars-wide/fix-log.md`

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005 -> T006 -> T007..T009. US2 depends on US1 (same routine).

## Parallel examples

T007 can be done alongside T004 (different file).

## Implementation strategy

MVP = US1 (start-up copy wide); US2 comes with it because both paths share `ApplyDifferencesToCurrentProcess`.

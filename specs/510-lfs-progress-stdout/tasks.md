# Tasks: Git Client shows Git LFS progress printed on standard output

**Input**: `specs/510-lfs-progress-stdout/` (spec.md, plan.md, research.md, data-model.md, contracts/, quickstart.md)
**Tests**: requested by the item (saltests for the rule and the new phase, a GUI probe with a negative control).

## Phase 1: Setup

- [ ] T001 Start `specs/510-lfs-progress-stdout/fix-log.md` with the measurement at 6e655f1c (research.md R1) and the code sites
- [ ] T002 Write the throttling Git LFS custom transfer agent `specs/510-lfs-progress-stdout/probe/slow_lfs_agent.py` and check it by hand with `git lfs fetch` in a fixture under `%TEMP%` (stdout shows the meter over several seconds)
- [ ] T003 Write the GUI probe `specs/510-lfs-progress-stdout/probe/probe510.ps1` (style of probe507: registry backup / restore, foreign-instance guard, fixture under `C:\tc510_probe`, rows L1, L2, EXIT, BUGRPT, REGISTRY; phase / bar / detail sampled every 100 ms)
- [ ] T004 Run the probe on the build before the change (label `before`): L1 must FAIL with the connecting text (negative control); record in fix-log.md

## Phase 2: Foundational (the pure rule)

- [ ] T005 Add `sgphLfsCheckout` before `sgphCount`, the row `{"Checking out LFS objects", sgphLfsCheckout}` in `SalGitPhaseOf`, `SalGitPhaseIsLfs` and `SalGitProgressForStatusStream(piece, err)` in `src/common/salgitprogress.h` (contract `contracts/status-line-rule.md`)
- [ ] T006 [P] Write `src/saltests/git510_tests.inc` (`TestGit510`): the three measured stdout lines accepted with phase / percent / counts / amount / rate / finished; refused on stdout: "Fix: 12", "Counting objects: 3", "Receiving objects:  45% (450/1000)", "remote: Downloading LFS objects:   1% (1/2)", "Downloading LFS objects: 5% (1/2), see https://x", "3 local objects, 3 retained, done.", a 300-character line; stderr results equal `SalGitProgressForStatus`; `CSalGitBarPace` with an LFS phase starts at 0 % and follows the percent; include it and call it in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - the LFS download shows its progress (P1)

- [ ] T007 [US1] `CGcOpRun::Output` in `src/plugins/gitclient/gcprogress.cpp`: set `Snap.Line` from `SalGitProgressForStatusStream(piece, err)` for both streams

## Phase 4: User Story 2 - the LFS checkout shows its progress (P2)

- [ ] T008 [US2] `IDS_PW_PH_LFSCHECKOUT 2196` in `src/plugins/gitclient/gitclient.rh2`, its text "Checking out Git LFS files" in `src/plugins/gitclient/lang/lang.rc2`, and `case sgphLfsCheckout` in `GcPwPhaseText` (`src/plugins/gitclient/gcprogress.cpp`)

## Phase 5: User Story 3 - the push's LFS upload (P3)

- [ ] T009 [US3] Covered by T005 / T007 (no command filter); the measured push line is a T006 check - confirm no push-specific code is needed by reading the push route's output handling in `src/plugins/gitclient/gcops.cpp`

## Phase 6: Polish & cross-cutting

- [ ] T010 `python tools/check_encoding.py --strict` -> TOTAL: 0; `build.cmd` -> BUILD SUCCEEDED; saltests -> 0 failed
- [ ] T011 Two-stage `.slt` refresh of module `gitclient` (stop-rules §2.13), read-back, pins if needed, `slt --verify`, `build.cmd full`
- [ ] T012 Run probe510 after the change (label `after`): L1, L2 PASS; record in fix-log.md
- [ ] T013 Regression: the area's probe 451 (progress window) or 507 on the new build; record
- [ ] T014 fix-log.md complete (before / after, commands, translations)

## Dependencies

T001 → T002 → T003 → T004 (needs the old build) → T005 → T006, T007, T008 → T010 → T011 → T012 → T013 → T014.
US1 is the MVP; US2 adds a string; US3 has no code of its own.

## Parallel opportunities

T006 and T008 touch different files and can be written together after T005.

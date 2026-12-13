# Tasks: The Registry Editor plug-in honours the DisableRegistryTools policy

**Input**: `specs/474-regedt-registry-policy/` (plan.md, spec.md, research.md, data-model.md, contracts/regtools-policy.md, quickstart.md)
**Tests**: requested by the spec (FR-005 saltests, FR-006 probe seam, SC-003 negative control).

## Phase 1: Setup

- [X] T001 Start `specs/474-regedt-registry-policy/fix-log.md` with the measurement of step 3 (grep, routes traced, the meaning of the values) and the build of `main` kept for the negative control (`build` output copied to `%TEMP%\tc474_old`)

## Phase 2: Foundational (blocks every story)

- [X] T002 Write the pure rule `SalRegToolsPolicyValue` / `SalRegToolsPolicyBlocks` in `src/common/salregtoolspolicy.h` (header-only, UTF-8 BOM, English comments)
- [X] T003 Add `TestRegToolsPolicy474` to `src/saltests/saltests.cpp` (value forms, both hives, 0 / 1 / 2 / 0xFFFFFFFF, wrong sizes and types; a negative control: an "ignore the policy" rule fails the checks) and call it from the test list
- [X] T004 Add the string `IDS_REGTOOLSDISABLED` 1155 to `src/plugins/regedt/regedt.rh2` and `src/plugins/regedt/lang/lang.rc2`
- [X] T005 Add `RegistryToolsBlocked()` and `RefuseIfRegistryToolsBlocked(HWND)` with the Debug seam to `src/plugins/regedt/utils.cpp` / `src/plugins/regedt/utils.h`, include the header in `src/plugins/regedt/precomp.h`

## Phase 3: User Story 1 - the registry does not open (P1)

- [X] T006 [US1] Gate `CPluginFSInterface::ChangePath` (box, FALSE) and `ListCurrentPath` (silent FALSE) in `src/plugins/regedt/fs2.cpp`
- [X] T007 [US1] Probe rows OPEN-* (absent, 0, user 1, user 2, machine 1, user 0 + machine 1) - each blocked row sees exactly one box in `specs/474-regedt-registry-policy/probe/regtools474_probe.ps1`

## Phase 4: User Story 2 - commands from any panel are refused (P1)

- [X] T008 [US2] Gate `ExecuteMenuItem` (MID_FIND, MID_NEWKEY, MID_NEWVAL, MID_EXPORT) in `src/plugins/regedt/menu.cpp`
- [X] T009 [US2] Gate `ExportKey` at its start and after its dialog in `src/plugins/regedt/export.cpp`
- [X] T010 [US2] Probe rows FIND-* and EXPORT-* (plug-in hot keys, technique of 444) in `specs/474-regedt-registry-policy/probe/regtools474_probe.ps1`

## Phase 5: User Story 3 - a policy that arrives while the program runs (P2)

- [X] T011 [US3] Gate the FS operations `QuickRename`, `CreateDir`, `ViewFile`, `Delete`, `ContextMenu`, `EditNewFile` in `src/plugins/regedt/fs3.cpp`, `CopyOrMoveFromFS`, `OpenFindDialog`, `OpenActiveFolder` in `src/plugins/regedt/fs5.cpp`, `ExecuteOnFS` and `EditValue` in `src/plugins/regedt/fs.cpp`
- [X] T012 [US3] Gate `CFindDialog::StartSearch` and `CMD_FINDFOCUS` in `src/plugins/regedt/finddlg2.cpp`
- [X] T013 [US3] Probe row LIVE (registry open, value set through the seam, panel refreshed -> the message and the panel leaves the registry) in `specs/474-regedt-registry-policy/probe/regtools474_probe.ps1`

## Phase 6: Polish

- [X] T014 Manual paragraph in `src/plugins/regedt/help/hh/regedt/introduction_intro.htm`
- [X] T015 Translations of module `regedt` (stop-rules §2.13): export, dry run, merge, read-back, pins, `slt --verify`, `build.cmd full`
- [X] T016 Checks: `python tools/check_encoding.py --strict`, `python tools/check_portable_regsites.py`, `build.cmd`, saltests, the probe after and against the old build (negative control); record in `fix-log.md`
- [X] T017 CHANGELOG entry (no `## [Unreleased]` section: in closing-report.md, owed to the maintainer), FEATURE-HISTORY entry, closing report

## Dependencies

T001 -> T002 -> T003; T004, T005 after T002; US1 (T006-T007), US2 (T008-T010), US3 (T011-T013) after T005, independent of each other; T014-T017 last. The probe file is shared: T007 -> T010 -> T013.

## Parallel opportunities

T003 and T004 [different files]; T006, T008-T009, T011-T012 touch different files once T005 is done.

## Implementation strategy

MVP = Phase 2 + US1 (the registry does not open); US2 closes the routes that need no panel; US3 closes a policy arriving mid-session.

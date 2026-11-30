# Tasks: A device folder that cannot be listed no longer hangs the program

**Input**: Design documents from `specs/434-portables-unlistable-hang/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/, quickstart.md

## Phase 1: Setup

- [X] T001 Start `specs/434-portables-unlistable-hang/fix-log.md` with the measurement at `371826ed` (probe `LIST-FAIL END FAIL`, `probe/result_before.txt`) and the registry incident of the first, mistaken run

## Phase 2: Foundational

- [X] T002 Add the pure rule `SalWpdAfterFailedListing` (enum `CSalWpdAfterFailedListing`) to `src/common/salwpdrules.h` (header list updated)
- [X] T003 Add `saltests` checks of the rule (all 8 input combinations) in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - Opening a device folder the device cannot describe whole (P1)

**Goal**: the program never hangs; one error box; the panel in the parent folder.
**Independent Test**: probe row `LIST-FAIL` of `specs/433-portables-file-ops/probe/wpd433_probe.ps1`.

- [X] T004 [US1] Add the failed-listing record (`m_failedListPath`, `m_failedListHr`) to `CFxPluginFSInterface` in `src/plugins/portables/fxfs.h`; free it in the destructor in `src/plugins/portables/fxfs.cpp`
- [X] T005 [US1] `ListCurrentPath` in `src/plugins/portables/fxfs.cpp`: on an enumeration failure record (copy of the current path, hr); on success clear the record
- [X] T006 [US1] `ChangePath` in `src/plugins/portables/fxfs.cpp`: take and clear the record first; when the canonical requested path equals it, decide by `SalWpdAfterFailedListing` - error box once, cut one component (`pathWasCut`), or return FALSE when nothing can be cut
- [X] T007 [US1] Probe `specs/433-portables-file-ops/probe/wpd433_probe.ps1`: `LIST-FAIL` runs by default and drives acceptance scenario 1 (the panel at the storage, folder `F` holding `~failprops.txt` focused, Enter posted): exactly one error box of the plug-in naming `F`, the panel location = the storage; new row `LIST-FAIL-REFRESH` drives scenario 2 (the panel in `F` listing fine, `~failprops.txt` created, `CM_LEFTREFRESH` 724 posted): one error box, location = the storage; both rows' END checks responsiveness
- [X] T008 [US1] Probe guard: `-Portable` refuses (exit 97) a program whose folder is not a `*_portable` build tree, in `specs/433-portables-file-ops/probe/wpd433_probe.ps1`

## Phase 4: Polish & Cross-Cutting

- [X] T009 Encoding guard `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [X] T010 `.\build.cmd` and `.\build.cmd portable` -> `BUILD SUCCEEDED`; `saltests` -> 0 failed
- [X] T011 Full probe run (`-Portable`, all rows) -> every row PASS; result in `specs/434-portables-unlistable-hang/probe/result_after.txt`
- [X] T012 Negative control: `LIST-FAIL` on the build of `main` FAILs (`probe/result_before.txt`); guard row: `-Portable` with the normal Debug tree -> REFUSED
- [X] T013 Record before/after, commands and results in `specs/434-portables-unlistable-hang/fix-log.md`

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005 -> T006 -> (T007, T008) -> T009..T013. One user story; MVP = US1.

## Parallel execution

T007 and T008 touch the probe only and may run alongside T004-T006 (different files).

## Implementation strategy

One story, one increment: the rule with its checks, then the framework change, then the probe proves it.

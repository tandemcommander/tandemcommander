# Tasks: Core places that pass UTF-8 paths to code-page Windows calls with a visible effect

**Input**: `specs/519-code-page-path-calls/` (plan.md, spec.md, research.md, contracts/wrappers.md, quickstart.md)
**Tests**: requested by the project rules (saltests for `src/common`, a GUI probe, the API measurement).

## Phase 1: Setup

- [X] T001 Start `specs/519-code-page-path-calls/fix-log.md` with the measurement of step 3 (measure_api.py output at 29abcf300) and the reachability by reading
- [X] T002 Make `specs/519-code-page-path-calls/probe/measure_api.py` remove its fixture at the end (junctions removed first with `os.rmdir`, never followed)
- [X] T003 Write the GUI probe `specs/519-code-page-path-calls/probe/cp519_probe.ps1` (style of `specs/241-pack-long-nested-folder/probe/pack241_probe.ps1`, registry backup / restore): rows MOVE-ASCII, MOVE-CZ, MOVE-ZH, MOVE-LONG, MOVE-DIRCZ, OCC-ASCII, OCC-INTL, DRV-ASCII, DRV-CZ, UNC-* (the UNC rows need the seam of T012; before it they report the missing log)
- [X] T004 Run the probe on the HEAD build (before) on the hidden desktop -> `probe/result_before.txt`; record in fix-log

## Phase 2: Foundational (wrappers)

- [X] T005 Add `SalGetCompressedFileSize`, `SalGetVolumeNameForVolumeMountPointU8`, `SalGetModuleFileNameU8` to `src/common/salfileio.h` / `src/common/salfileio.cpp` (contract: contracts/wrappers.md)
- [X] T006 [P] Add `src/saltests/cp519_tests.inc` (real files under %TEMP%: compressed size of Czech / Chinese / long-path files, volume name of `C:\`, `\\?\C:\`, a junction named `Zálohy` to the volume root, too small buffer refused, invalid UTF-8 refused; module path equals the wide one) and include it from `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - move with permissions (P1)

- [X] T007 [US1] `src/worker.cpp` `DoMoveFile`: read the source's security with `SalGetNamedSecurityInfo`

## Phase 4: User Story 2 - occupied space (P2)

- [X] T008 [US2] `src/fileswn6.cpp` `atCountSize`: `SalGetCompressedFileSize`; remove the 8.3 retry

## Phase 5: User Story 3 - volume of a mount folder (P3)

- [X] T009 [US3] `src/salamdr1.cpp` `HasTheSameRootPathAndVolume`, `PathsAreOnTheSameVolume`: `SalGetVolumeNameForVolumeMountPointU8`
- [X] T010 [US3] `src/salamdr7.cpp` `GetResolvedPathMountPointAndGUID`: `SalGetVolumeNameForVolumeMountPointU8`; an input of MAX_PATH bytes or more refused (FALSE)

## Phase 6: User Story 4 - UNC sign-in (P3)

- [X] T011 [US4] `src/drivelst.cpp`: `ConnectUncRootW` (Windows 7+ flow of RestoreNetworkConnection for a UNC root, wide); `SalWNetAddConnection2InteractiveU8` for the plug-in service; remove `RestoreNetworkConnection`, the ANSI `NonBlockingWNetAddConnection3` and its thread branch / fields, `GetUserName`, the CredUI typedefs; `src/consts.h` declaration; `src/zip.cpp` service call
- [X] T012 [US4] `src/drivelst.cpp` `CheckAndConnectUNCNetworkPath`: the root taken whole (heap), `FindFirstFileW`, `NonBlockingWNetAddConnection3W`, `ConnectUncRootW`, `SHGetFileInfoAuxW`; Debug seam `TC_PROBE_UNC_LOG` / `_LIST_ERR` / `_CONNECT_ERR`
- [X] T013 [US4] `src/shiconov.cpp`: `SHGetFileInfoAux` -> `SHGetFileInfoAuxW`

## Phase 7: User Story 5 - the program's path (P4)

- [X] T014 [US5] `src/bugreprt.cpp`: Module Name line from `SalGetModuleFileNameU8` (own static buffer; "(cannot be read)")
- [X] T015 [US5] `src/salamdr1.cpp` Explorer-extension registration: the folder wide; `src/shexreg.c` / `src/shexreg.h` `SECRegisterToRegistry(const WCHAR*, ...)` reads, checks and writes wide

## Phase 8: Polish

- [X] T016 clang-format of the changed sources; `python tools/check_encoding.py --strict` -> TOTAL 0; `.\build.cmd` -> BUILD SUCCEEDED; saltests 0 failed
- [X] T017 Run the probe after the fix -> `probe/result_after.txt`; a negative control recorded (before run = the control)
- [X] T018 Re-run `probe/measure_api.py` (facts unchanged) and grep that no A call is left at the item's sites; fix-log before / after
- [X] T019 CHANGELOG entry under `## [Unreleased]` (the tree has no such section: the entry goes into `closing-report.md` for the maintainer, as 517 / 518 did) (user-visible: move with permissions, occupied space, Drive Information, UNC sign-in); person check (Windows' sign-in dialog for a non-ASCII share; bug report from a non-code-page folder if not driven) on the release checklist at closing

## Dependencies

T001-T004 first (measure before); T005 before T007-T015; T006 with T005; T016-T018 after all.
Stories are independent once T005 is done.

## Implementation strategy

MVP = US1 (T005, T007); then US2-US5; one build and probe pass at the end.

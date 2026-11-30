# Tasks: Portable Devices - copy, move, delete, create folder and rename

**Input**: `specs/433-portables-file-ops/` (plan.md, spec.md, research.md, data-model.md, contracts/fake-device.md)
**Tests**: saltests for the pure rules; the hidden-desktop probe with the simulated device (stop-rules §2.7).

## Phase 1: Setup

- [X] T001 Start `specs/433-portables-file-ops/fix-log.md` with the measurement of research R1 (before)
- [X] T002 Add the new files to `src/plugins/portables/vcxproj/portables.vcxproj` and `.filters` (wpdobjects, wpdops, wpdfake)

## Phase 2: Foundational

- [X] T003 [P] Pure rules `src/common/salwpdrules.h` (SalWpdNameEqual, SalWpdMoveMayRemoveSource, SalWpdTargetUserPart, SalWpdAsideName) and `TestWpdRules433` in `src/saltests/saltests.cpp`
- [X] T004 [P] WPD primitives `src/plugins/portables/wpdobjects.h/.cpp`: ListChildren, FindChild, ReadToHandle, CreateFolder, WriteFromHandle (+ commit, new id), DeleteOne (no recursion, per-object result), Rename (per-key result), GetObjectSize; HRESULT text as UTF-8
- [X] T005 [P] Simulated device `src/plugins/portables/wpdfake.h/.cpp` (`_DEBUG` only) per `contracts/fake-device.md`; hook it into `src/plugins/portables/device.cpp` (device list + Open)
- [X] T006 New strings in `src/plugins/portables/lang/lang.rc` / `lang.rh` (titles, wait texts, errors, questions)
- [X] T007 `CWpdFS::ResolveFolder` and the panel item access (content-level check) in `src/plugins/portables/wpdfs.h/.cpp`; operation context and dialog helpers in `src/plugins/portables/wpdops.h/.cpp`

## Phase 3: User Story 1 - Copy from the device to the disk (P1)

**Independent test**: probe rows DOWN-FILE, DOWN-DIR, DOWN-OVR-YES, DOWN-OVR-SKIP, DOWN-FAILREAD, DOWN-BADNAME.

- [X] T008 [US1] Download of a file (new file, or temporary file + SalReplaceWithTempW after the overwrite question; bad Windows name refused) and of a folder (recursive, depth 128) in `src/plugins/portables/wpdops.cpp`
- [X] T009 [US1] `CWpdFS::CopyOrMoveFromFS` modes 1-5 + FS_SERVICE_COPYFROMFS in `src/plugins/portables/wpdfs.h/.cpp`; PostChangeOnPathNotification of the target

## Phase 4: User Story 2 - Copy from the disk to the device (P1)

**Independent test**: probe rows UP-FILE, UP-DIR, UP-OVR-YES, UP-OVR-SKIP, UP-FAILWRITE, UP-MERGE, UP-BADTARGET.

- [X] T010 [US2] Upload of a file (exists → overwrite question → rename aside / write / delete old; failed write renames back) and of a folder (merge into an existing one) in `src/plugins/portables/wpdops.cpp`
- [X] T011 [US2] `CWpdFS::CopyOrMoveFromDiskToFS` modes 1-3 + FS_SERVICE_COPYFROMDISKTOFS in `src/plugins/portables/wpdfs.cpp`; refresh of the device panel

## Phase 5: User Story 3 - Delete on the device (P1)

**Independent test**: probe rows DEL, DEL-NODELETE.

- [X] T012 [US3] Delete (recursive, folder only when emptied, non-empty-folder question by SALCFG_CNFRMNEDIRDEL) in `src/plugins/portables/wpdops.cpp`; `CWpdFS::Delete` + FS_SERVICE_DELETE in `wpdfs.cpp`

## Phase 6: User Story 4 - Move, create folder, rename (P2)

**Independent test**: probe rows MOVE-DOWN, MOVE-UP, MKDIR, RENAME, RENAME-EXISTS.

- [X] T013 [US4] Move both ways (source removed only by SalWpdMoveMayRemoveSource / verified size; folders when emptied) - FS_SERVICE_MOVEFROMFS / MOVEFROMDISKTOFS in `src/plugins/portables/wpdops.cpp`, `wpdfs.cpp`
- [X] T014 [US4] `CWpdFS::CreateDir` and `CWpdFS::QuickRename` + FS_SERVICE_CREATEDIR / FS_SERVICE_QUICKRENAME in `src/plugins/portables/wpdfs.cpp`

## Phase 7: Polish

- [X] T015 Probe `specs/433-portables-file-ops/probe/wpd433_probe.ps1` (all rows above plus LEVEL - an operation on the storage level is refused; registry backup/restore; the unplugged device is stood in for by the `~failread` / `~failwrite` seams) - run before (on main's build: services missing) and after
- [X] T016 Translations: stop-rules §2.13 for module `portables`; `build.cmd full`
- [X] T017 Encoding guard, build, saltests; clang-format of the new code
- [ ] T018 Independent review (SKILL step 7), fixes; fix-log, FEATURE-HISTORY, CHANGELOG, release checklist line (real phone)

## Dependencies

T003-T007 before every story; US1 and US2 independent; US3 independent; US4 needs US1 + US2 + US3 primitives.
Parallel: T003, T004, T005 (different files).

## Implementation strategy

MVP = US1 + US2 + US3 (the issue); US4 in the same feature.

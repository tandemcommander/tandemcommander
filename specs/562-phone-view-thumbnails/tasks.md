# Tasks: Look at the photos on a phone - large folders, viewing, opening, thumbnails

**Input**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md), [contracts/](contracts/)

## Phase 1: Setup - the simulated device and the measurement before

- [X] T001 Keep real devices out while `TC_WPD_FAKE_DEVICE` is set, in src/plugins/portables/device.cpp (FR-014)
- [X] T002 Control file, request log, delays, hanging requests, lost device, bulk interface and previews in src/plugins/portables/wpdfake.cpp ([contract](contracts/fake-device.md))
- [ ] T003 Probe specs/562-phone-view-thumbnails/probe/wpd562_probe.ps1: portable copy below `%TEMP%\tc562`, guards, rows of all stories
- [X] T004 Measure the code before the change with T001-T003 (freeze, F3, Enter, thumbnails) into specs/562-phone-view-thumbnails/fix-log.md

## Phase 2: Foundational - no request in the main thread

- [ ] T005 Pure rules (batch size, waits, safe local name, cache key, preview types) in src/common/salwpdrules.h with checks in src/saltests/
- [ ] T006 Lanes, tasks, waiting, cancel, leaving a request behind, unloading in src/plugins/portables/wpdsession.h and wpdsession.cpp; project files; a lost device is an error of the request, never a wait (FR-001, FR-002, FR-013)
- [ ] T007 `CWpdObjects` and its streams on a lane in src/plugins/portables/wpdobjects.cpp, callers in wpdops.cpp (433 operations: same behaviour, a cancelled change still restores)
- [ ] T008 Device list, device properties and the device icon on lanes in src/plugins/portables/device.cpp and wpdfsdevicelevel.cpp (items keep their device alive)

## Phase 3: User Story 1 - a large folder opens and can be left (P1)

**Independent test**: probe rows LIST-*, CANCEL-*, HANG-*

- [ ] T009 [US1] Batched ids, bulk properties and the one-by-one way in src/plugins/portables/wpdsession.cpp (FR-004)
- [ ] T010 [US1] Enumerators in memory in src/plugins/portables/wpdfscontentlevel.*, wpdfsstoragelevel.*, wpdfs.cpp
- [ ] T011 [US1] `ChangePath` reads whole, a cancel keeps the panel's listing, 434 stays, in src/plugins/portables/fxfs.cpp (FR-003, FR-005)

## Phase 4: User Story 2 - F3 (P1)

**Independent test**: probe rows VIEW-*

- [ ] T012 [US2] Whole temporary copies in src/plugins/portables/wpdview.cpp (FR-006, FR-008)
- [ ] T013 [US2] `FS_SERVICE_VIEWFILE` and `ViewFile` in src/plugins/portables/wpdfs.cpp

## Phase 5: User Story 3 - Enter and double-click (P1)

**Independent test**: probe rows OPEN-*

- [ ] T014 [US3] `ExecuteItem` for a file: read-only copy in the disk cache, lock until the plug-in ends, `ExecuteAssociation`, in src/plugins/portables/wpdfs.cpp and wpdview.cpp (FR-007)

## Phase 6: User Story 4 - previews (P2)

**Independent test**: probe rows THUMB-*, TILES

- [ ] T015 [US4] Interface 114 in src/plugins/shared/spl_com.h, spl_vers.h, src/plugins.h ([contract](contracts/plugin-api-114.md), FR-012); versions named in CLAUDE.md and architecture/06-plugin-architecture.md
- [ ] T016 [US4] Thumbnails of a file system in the panel: src/fileswn1.cpp, fileswn3.cpp, fileswn4.cpp, fileswnb.cpp (type icon stays, FR-009 to FR-011)
- [ ] T017 [US4] Previews from `WPD_RESOURCE_THUMBNAIL` with WIC in src/plugins/portables/wpdview.cpp and wpdfs*.cpp

## Phase 7: Polish

- [ ] T018 Texts in src/plugins/portables/lang and the `.slt` refresh of all 11 languages in translations/
- [ ] T019 The whole probe, the 433 probe (FR-005, SC-005), saltests, `build.cmd full`, translator.vcxproj from scratch, encoding guard; results in specs/562-phone-view-thumbnails/fix-log.md
- [ ] T020 CHANGELOG.md, PRIVACY.md, README.md checked and corrected (FR-015)

## Dependencies

T001-T004 first (the measurement needs the old code). T005-T008 before every story. US1 before US2-US4 (they use its listing); US2 before US3 (the temporary copy);
US4 needs T006 only. T018-T020 last. In parallel: T005 with T006; T015-T016 (core) with T009-T014 (plug-in).

## Implementation strategy

US1 alone ends the freeze and is the smallest useful part; the item is closed only with all four stories.

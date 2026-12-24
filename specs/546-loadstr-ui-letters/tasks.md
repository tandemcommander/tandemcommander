# Tasks: 546-loadstr-ui-letters

**Input**: [spec.md](spec.md), [plan.md](plan.md), [contracts/text-contract.md](contracts/text-contract.md)

## Phase 1: Foundation

- [ ] T001 `fix-log.md` with the measurement before; the list of places at the base (`probe/list_places.py` -> `text-places.tsv`) (FR-003)
- [ ] T002 `src/common/saltextu8.h`: decode and the showing helpers; `saltests` `TestTexts546` (FR-004, FR-005, FR-007)
- [ ] T003 `src/common/salnocptexts.h` included by `src/common/salnocpcalls.h` (FR-008)
- [ ] T004 winlib, `CStaticText`, `CButton`: `SAL_WM_SETTEXTW`, the template's text read wide (FR-001)

## Phase 2: User Story 1 - the core (P1)

- [ ] T005 [US1] Showing places of `src/*.cpp`, `src/common/*.cpp` on the wide helpers
- [ ] T006 [US1] `LoadStr` -> `LoadStrU8` / `LoadStrW`; each composed text and its buffer checked (FR-004, FR-005)
- [ ] T007 [US1] Old services keep code-page answers (`LoadStrCodePage`, `GetColumn`) (FR-006); intake of FR-007
- [ ] T008 [US1] Labels read from windows, texts from Windows (dates, key names, errors) as UTF-8

## Phase 3: User Stories 2 and 3 - the plug-ins (P1)

- [ ] T009 [US2] Shared sources: `winliblt`, `lukas`, headers; plug-ins that are off still compile
- [ ] T010 [P] [US2] 7zip, checksum, tar, uncab, uniso, undelete, folders, peviewer
- [ ] T011 [P] [US2] codeview, mdview, gitclient, dbviewer, diskmap, portables
- [ ] T012 [P] [US2] filecomp, renamer, regedt, pictview
- [ ] T013 [P] [US2] ftp
- [ ] T014 [P] [US2] sftp, zip
- [ ] T015 [US2] The comments of the SDK headers, `architecture/06`

## Phase 4: User Story 4 - the check (P2)

- [ ] T016 [US4] `tools/check_cp_texts.py` with self-test and negative control, run by `build.cmd` (FR-008)

## Phase 5: Proof

- [ ] T017 [US1] [US2] [US3] `probe/ui546_probe.ps1` with patched languages: the core and each of the 21 plug-ins, before and after (SC-002)
- [ ] T018 [US1] [US2] Windows Sandbox 1250 and 1252, Czech: the same windows, texts compared (SC-001, FR-009)
- [ ] T019 `svcprobe` of 527 with a plug-in built before (SC-005)
- [ ] T020 `text-places.tsv` complete (SC-003); `build.cmd full`, Release, portable; `saltests`; encoding check

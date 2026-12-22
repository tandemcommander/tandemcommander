# Tasks: 532-update-vendored-libs

## Phase 1: Measure
- [X] T001 Baseline: versions in the built files, `run_hostile_open.cmd`, `saltests`, in `fix-log.md`
- [X] T002 [US2] Google Drive probe `probe/gdrive532_probe.ps1`, run on the build before

## Phase 2: User Story 1 - current versions
- [X] T003 [US1] zlib 1.4 into `src/common/dep/zlib/`, with `readme.txt` and `LICENSE` (FR-001)
- [X] T004 [US1] SQLite 3.55.0 into `src/common/dep/sqlite/` and `src/plugins/shared/sqlite/`, `readme.txt` (FR-001)
- [X] T005 [US1] `src/vcxproj/sqlite/sqlite.rc` version (FR-003)
- [X] T006 [US1] libssh2 1.11.1 release headers in `src/common/dep/libssh2/include/`, `readme.txt` (FR-001, FR-002)
- [X] T007 [US1] `tools/check_vendored_versions.py` + test, called by `build.cmd` (SC-003)
- [X] T008 [US1] `doc/third_party.txt`, `architecture/04`, `12`, `13`, `PRIVACY.md` (FR-004)

## Phase 3: User Story 2 - nothing lost
- [X] T009 [US2] zlib checks in `src/saltests/` (round trip, damaged input, crc) (FR-006)
- [ ] T010 [US2] Build Debug full and Release; no new warning (FR-005)
- [ ] T011 [US2] Google Drive probe after (FR-006, SC-002)
- [ ] T012 [US2] SFTP: harnesses, probes 531 and 258 after (FR-002, SC-002)
- [ ] T013 [US2] Disk image probes 475 / 484 and a ZIP probe after (SC-002)
- [X] T014 Versions in the built files after (SC-001)

## Phase 4: Close
- [ ] T015 Independent review; Inbox item for the libssh2 fixes after 1.11.1

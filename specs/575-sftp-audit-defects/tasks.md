# Tasks: SFTP - the defects found by the audit

**Input**: `specs/575-sftp-audit-defects/` (spec.md, plan.md, research.md, quickstart.md). Numbers in brackets are points of the item.

## Phase 1: Setup

- [X] T001 Measure the library before the change (`src/plugins/sftp/test`, results in `specs/575-sftp-audit-defects/fix-log.md`)
- [X] T002 Fetch the release of libssh into `%TEMP%\tc575`, check its sum and `tools/libssh/import_libssh.py --check`

## Phase 2: Foundation (the library and the link, before the stories)

- [X] T003 Patches 12-20 in `src/common/dep/libssh/patches/`, the tree written by `tools/libssh/import_libssh.py` [11-14, 16, 22, 27]
- [ ] T004 Extend the patches by what the consultants found (ciphers of key files, methods, GCM context, state after a failed encryption) in `src/common/dep/libssh/patches/`
- [ ] T005 `src/plugins/sftp/sshlink.h/.cpp`: names with a slash, limits of a listing, crumbs, the date behind the writes, expired password [2, 8, 15, 16]
- [ ] T006 `src/common/salremotename.h` and its checks in `src/common/saltests`: shown names, safe local names [22]

## Phase 3: User Story 1 - a copy is never another file and never a part (P1)

**Goal**: points 1-10. **Independent Test**: rows *data* of `probe/sftp575_probe.ps1`, both sides compared by bytes.

- [ ] T007 [US1] Resume: comparison before the question, text, default, offset, end check in `src/plugins/sftp/operats.cpp` and `lang/` [1]
- [ ] T008 [US1] Absent target: `CREATE_NEW`, delete only what was created, in `src/plugins/sftp/operats.cpp` [4]
- [ ] T009 [US1] The old file on the server stays when the atomic rename is refused, in `src/plugins/sftp/operats.cpp` [5]
- [ ] T010 [US1] Memory of written targets on both sides in `src/plugins/sftp/operats.cpp` [6, 7]
- [ ] T011 [US1] `lstat` before each listing of a move in `src/plugins/sftp/operats.cpp` [3]
- [ ] T012 [US1] Dates both ways in `src/plugins/sftp/operats.cpp`, `listing.cpp` [8]
- [ ] T013 [US1] Alternate streams before the removal of a local source in `src/plugins/sftp/operats.cpp` [9]
- [ ] T014 [US1] Low memory in `src/plugins/sftp/fs.cpp`, `listing.cpp`, `operats.cpp` [10]

## Phase 4: User Story 2 - a hostile or broken server (P1)

**Goal**: points 11-15, 22, 27. **Independent Test**: `test/run_hostile_packets.cmd`.

- [ ] T015 [US2] Limit of the bytes of a file, log of left out names in `src/plugins/sftp/operats.cpp`, `session.cpp` [2, 15]
- [ ] T016 [US2] `src/plugins/sftp/sshkey.cpp`: cost of PKCS#8 that cannot be read, halves of an Ed25519 key, private bytes of `OSSL_PARAM` [12, 13, 14]
- [ ] T017 [US2] Shown and local names in `src/plugins/sftp/listing.cpp`, `fs.cpp`, `operats.cpp` [22]
- [ ] T018 [US2] Rows of `src/plugins/sftp/test/hostile_packets_server.py` and `hostile_packets.cpp` for 2, 8, 11-16, 22, 27

## Phase 5: User Story 3 - the truth and a stop (P2)

**Goal**: points 16-21. **Independent Test**: rows of the probe and of the suite.

- [ ] T019 [US3] Expired password in `src/plugins/sftp/session.cpp`, `lang/` [16]
- [ ] T020 [US3] F3: name in the cache, removal of old entries, early end in `src/plugins/sftp/fs.cpp` [17]
- [ ] T021 [US3] *Cancel* in every box of a failed file in `src/plugins/sftp/operats.cpp`, `transfer.cpp` [18]
- [ ] T022 [US3] Typed target by the core in `src/plugins/sftp/fs.cpp` [19]
- [ ] T023 [US3] Dead setting, skip all, trust in `src/plugins/sftp/dialogs.cpp`, `hostkeys.cpp`, `session.cpp`, `lang/` [20]
- [ ] T024 [US3] The small leftovers in `src/plugins/sftp/operats.cpp`, `transfer.cpp` [21]

## Phase 6: User Story 4 - paths, links, the end of Windows, the window (P2)

**Goal**: points 23-26, 28. **Independent Test**: harness, probe.

- [ ] T025 [US4] Exact form of long paths in `src/plugins/sftp/operats.cpp` [23]
- [ ] T026 [US4] A link as the local target in `src/plugins/sftp/operats.cpp` [24]
- [ ] T027 [US4] The end of Windows in `src/plugins/sftp/transfer.cpp`, `fs.cpp` [25]
- [ ] T028 [US4] Clicks before the window in `src/plugins/sftp/transfer.cpp` [26]
- [ ] T029 [P] [US4] NULL check in `src/gui.cpp` [28]

## Phase 7: Polish

- [ ] T030 `src/common/dep/libssh/readme.txt` (list of patches), `vcxproj/config.h` (`MAX_BUF_SIZE`), `architecture/02-solution-structure.md` (row of libssh, totals), the note about `tools/sbom/sbom.py cve`
- [ ] T031 Texts in 11 languages (two-stage refresh), `tools/test_translate_fit.py`, `slt --verify`
- [ ] T032 The server of the probe `probe/server575.py` and `probe/sftp575_probe.ps1`, before and after
- [ ] T033 The suites: hostile (plain, two ETM, memory), harness, 572, 573, 574 with `-Speed`, `saltests`, encoding, full build, translator from scratch
- [ ] T034 Both consultants on the finished diff; `fix-log.md` with every point, before and after

## Dependencies

T004-T006 before the stories. US1 and US2 share `operats.cpp`, so they go one after the other; US3 and US4 after them. T031 after the last text, T032 after the code, T033 last.
Parallel: T029, T030 and the rows of T018 with anything in the plug-in.

## Strategy

US1 with the foundation is the smallest useful part (no data lost); all stories belong to the item and are finished in this feature.

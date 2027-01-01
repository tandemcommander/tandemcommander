# Tasks: SFTP - a window with the progress of a transfer

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [ ] T001 Build the program before the change in a folder of its own (`%TEMP%\tc574`), start `specs/574-sftp-progress-window/fix-log.md`

## Phase 2: Foundation (all stories need it)

- [ ] T002 [P] Rules of the counting (FR-003 to FR-009) in `src/common/salxferprogress.h`
- [ ] T003 [P] Their checks in `src/saltests/xfer574_tests.inc`, included by `src/saltests/saltests.cpp`
- [ ] T004 [P] The link tells each confirmed write in `src/plugins/sftp/sshlink.h`, `sshlink.cpp`
- [ ] T005 The session belongs to one thread during a transfer (FR-016), the file system is neither closed nor released while the worker runs, in `src/plugins/sftp/session.h`, `session.cpp`, `fs.cpp`
- [ ] T006 Worker, hand-over of boxes, message loop in `src/plugins/sftp/transfer.h`, `transfer.cpp`, `vcxproj/sftp.vcxproj`

## Phase 3: User Story 1 - how far the transfer is (P1)

**Independent test**: rows `DOWN-*`, `UP-*`, `TREE-*` of the probe

- [ ] T007 [US1] The dialog and its texts in `src/plugins/sftp/lang/lang.rc`, `lang.rc2`, `lang.rh`, and the window in `src/plugins/sftp/transfer.cpp` (FR-001, FR-002)
- [ ] T008 [US1] Download in the worker, folders read once before it (FR-015), numbers of each file in `src/plugins/sftp/operats.cpp`
- [ ] T009 [US1] Upload in the worker, local folders counted before it, confirmed bytes in `src/plugins/sftp/operats.cpp`

## Phase 4: User Story 2 - awkward cases (P1)

**Independent test**: checks of T003; rows `SKIP`, `RESUME`, `LINK`, `LIST-FAILS`, `PAUSE` of the probe

- [ ] T010 [US2] Skipped, failed, resumed, grown files, a second transfer in place, links and unknown sizes (FR-004 to FR-007, FR-017) in `src/plugins/sftp/operats.cpp`, `listing.h`, `listing.cpp`

## Phase 5: User Story 3 - cancel, nothing frozen (P1)

**Independent test**: the probe of 573 with the new window; rows `CANCEL-*`, `SILENT` (the window answers within 200 ms, SC-004), `HOLD`

- [ ] T011 [US3] Cancel, Esc and close stop the worker, the flag is cleared at its end (FR-010, FR-011) in `src/plugins/sftp/transfer.cpp`, `session.cpp`
- [ ] T012 [US3] The press of the new window in `specs/573-sftp-libssh/probe/sftp573_probe.ps1`

## Phase 6: User Story 4 - questions, short transfers (P2)

**Independent test**: rows `ASK-*`, `SHORT-*`

- [ ] T013 [US4] Every box of the transfer through one function (FR-012), the first half second without a window (FR-013) in `src/plugins/sftp/operats.cpp`, `transfer.cpp`

## Phase 7: User Story 5 - fits everybody (P2)

**Independent test**: `tools/test_translate_fit.py`; pictures in Light and Dark

- [ ] T014 [US5] Translations of the 11 languages in `translations/*/sftp.slt`, pins in `translations/ui-overrides.json`, rows in `tools/translate/runtime_texts.tsv` (FR-018)

## Phase 8: The whole

- [ ] T015 Probe `specs/574-sftp-progress-window/probe/sftp574_probe.ps1`: all rows, the program before the change as the negative control
- [ ] T016 Speed before and after (FR-014), one file and 500 files, two lines, both ways; the cost of reading a tree of many folders at 60 ms; into `fix-log.md`
- [ ] T017 The probe of 573, the hostile suite, the harness, `saltests`, both guards, full build, `translator.vcxproj` from scratch
- [ ] T018 Both consultants on the finished diff, independent review, corrections; `CHANGELOG.md`, `specs/FEATURE-HISTORY.md`, `closing-report.md`

## Dependencies

T002-T005 are independent of each other; T006 needs T005; T007-T009 need T002, T004, T006; T010-T013 need T008 and T009; T014 needs T007; Phase 8 needs all.
The first usable step is Phase 3; FR-019 (other operations keep their window) is checked by T017.

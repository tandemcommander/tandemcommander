# Tasks: SFTP - a healthy slow upload is not given up, and the last narrow gaps of 575

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md)

## Phase 1: Setup

- [X] T001 Measure points 1 and 2 on the unchanged link, read points 3-6 in the code; `specs/576-sftp-slow-upload/fix-log.md`
- [X] T002 Ask the two consultants about the plan of points 1 and 2; the result in `specs/576-sftp-slow-upload/research.md`

## Phase 2: User Story 1 - a slow line is slow, not broken (P1)

**Goal**: FR-001 to FR-004. **Independent test**: the rows of the hostile suite.

- [X] T003 [US1] Rows for the slow upload, the long answer, parts of empty messages, rubbish behind the data in `src/plugins/sftp/test/hostile_packets_server.py`, `hostile_packets.cpp`
- [X] T004 [US1] What the other side has taken counts for both rules (FR-001) in `src/plugins/sftp/sshlink.cpp`, `sshlink.h`
- [X] T005 [US1] Answers that are here are taken before each part of an upload (FR-002) in `src/plugins/sftp/sshlink.cpp`
- [X] T006 [US1] An answer counts as it comes, at most what it may have (FR-003); a message that is not whole only postpones (FR-004) in `src/plugins/sftp/sshlink.cpp`
- [X] T007 [US1] The hostile suite, four runs; a pulled line if it can be made; results in `specs/576-sftp-slow-upload/fix-log.md`

## Phase 3: User Story 2 - nothing but the chosen files is changed or removed (P1)

**Goal**: FR-005 to FR-008. **Independent test**: `specs/576-sftp-slow-upload/probe/sftp576_probe.ps1`, before and after.

- [X] T008 [US2] The probe with the exchange at the exact moment in `specs/576-sftp-slow-upload/probe/`, run on the program before the change
- [X] T009 [US2] The folder is asked about after its listing (FR-005) in `src/plugins/sftp/operats.cpp`
- [X] T010 [US2] The identity of the local file before its removal (FR-006) in `src/plugins/sftp/operats.cpp`
- [X] T011 [US2] The last comparison of a resume through the file that is read (FR-007) in `src/plugins/sftp/operats.cpp`
- [X] T012 [US2] A partial download of unknown identity stays and is named (FR-008) in `src/plugins/sftp/operats.cpp`
- [X] T013 [US2] The probe on the changed program; results in `specs/576-sftp-slow-upload/fix-log.md`

## Phase 4: Checks

- [ ] T014 Full build, encoding guard, `saltests`, harness of the plug-in, `translator.vcxproj` only if `src/common` or `src/vcxproj` changed
- [ ] T015 The probes of 573, 574, 575 and the speed cases of 574
- [ ] T016 The two consultants read the finished diff; then one independent review
- [ ] T017 `specs/FEATURE-HISTORY.md`, `CHANGELOG.md`, `specs/576-sftp-slow-upload/closing-report.md`, the backlog; the run's own folders removed

## Dependencies

T003 before T004-T006; T008 before T009-T012; the two stories do not depend on each other. First Story 1: it is the regression.

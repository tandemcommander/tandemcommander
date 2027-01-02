# Tasks: SFTP - a sleep of the computer does not end a transfer whose connection works

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md)

## Phase 1: User Story 1 - the transfer goes on after the sleep (P1)

**Goal**: FR-001 to FR-003. **Independent test**: the rows `sleep-*` of the hostile suite.

- [X] T001 [US1] Rows with a stopped client in `src/plugins/sftp/test/hostile_packets_server.py`, run on the link before the change
- [ ] T002 [US1] The deadline moves by the time in which nobody looked (FR-001, FR-002, FR-003) in `src/plugins/sftp/sshlink.cpp`, text in `sshlink.h`

## Phase 2: User Story 2 - a file of somebody else is not taken for the downloaded one (P2)

**Goal**: FR-004, FR-005. **Independent test**: `specs/577-sftp-sleep-of-computer/probe/sftp577_probe.ps1`, before and after.

- [ ] T003 [US2] The probe, run on the program before the change
- [ ] T004 [US2] The temporary file is compared before it takes the place of the old one (FR-004, FR-005) in `src/plugins/sftp/operats.cpp`
- [ ] T005 [US2] The local copy is compared before a move removes the source (FR-004, FR-005) in `src/plugins/sftp/operats.cpp`

## Phase 3: Checks

- [ ] T006 Hostile suite (four runs), the probes of 577, 575 and 576, full build, encoding guard, `saltests`
- [ ] T007 One question to each consultant about the finished diff; one independent review
- [ ] T008 `specs/FEATURE-HISTORY.md`, `CHANGELOG.md`, closing report, backlog; the run's own folder removed

## Dependencies

T001 before T002; T003 before T004 and T005. The stories do not depend on each other.

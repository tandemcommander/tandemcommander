# Tasks: SFTP - "yes to all" for existing files, and no automatic sleep during a transfer

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md)

## Phase 1: User Story 1 - one answer for all existing files (P1)

**Goal**: FR-001 to FR-005. **Independent test**: the rows `ALL-*`, `SKIP-*`, `STOP-*` of `probe/sftp578_probe.ps1`, before and after.

- [X] T001 [US1] The rule of the answers and its checks (FR-002, FR-003) in `src/plugins/sftp/sftputils.h`, `src/plugins/sftp/test/harness.cpp`
- [X] T002 [US1] The window (FR-001, FR-004, FR-005) in `src/plugins/sftp/dialogs.cpp`, `dialogs.h`, `lang/lang.rc2`, `lang/lang.rh`
- [X] T003 [US1] Both places ask through it; the question about continuing obeys *All* (FR-002, FR-003) in `src/plugins/sftp/operats.cpp`
- [X] T004 [US1] Nothing of the worker's stack is read after a box (edge case: closed by force) in `src/plugins/sftp/operats.cpp`

## Phase 2: User Story 2 - the computer stays awake (P1)

**Goal**: FR-006 to FR-008. **Independent test**: the rows `AWAKE-*`.

- [X] T005 [US2] The request, and the record for the probe, in `src/plugins/sftp/transfer.cpp`, `transfer.h`

## Phase 3: Checks

- [X] T006 [US1] [US2] The probe `specs/578-sftp-yes-to-all-no-sleep/probe/sftp578_probe.ps1`, run on the program before and after
- [X] T007 Texts of eleven languages (FR-009): `translations/*/sftp.slt`, `translations/ui-overrides.json`, `tools/translate/runtime_texts.tsv`
- [X] T008 The probes of 575 to 577 (their patterns know the new window), full build, encoding guard, `saltests`, harness
- [X] T009 Both consultants about the finished diff; one independent review
- [X] T010 `specs/FEATURE-HISTORY.md`, `CHANGELOG.md`, closing report, backlog; the run's own folder removed

## Dependencies

T001 before T003; T002 before T003. The stories do not depend on each other. T006 to T008 after both.

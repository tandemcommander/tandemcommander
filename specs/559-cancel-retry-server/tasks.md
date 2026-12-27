# Tasks: No lost file after Cancel or Retry, no hang on a server

**Input**: Design documents from `/specs/559-cancel-retry-server/`

## Phase 1: Setup

- [X] T001 `probe/smbfreeze.py`, `probe/run_probe.ps1`, `probe/freeze559_probe.ps1`: a server that stops answering
- [X] T002 Measure the stacks of the main thread and the defects on the build before the change (`fix-log.md`; FR-010)

## Phase 2: User Story 1 - A saved document survives Cancel (P1)

- [X] T003 [US1] `src/common/salzonework.h`: the list made once, removal by it, made folders (FR-001, FR-002, FR-003, FR-005)
- [X] T004 [US1] `src/common/salzonerun.h`: `RemoveTemp` with one list (FR-001)
- [X] T005 [US1] `src/arcmark.h`, `src/arcmark.cpp`, `src/fileswn7.cpp`: new folders by number, stop instead of hand-over (FR-003, FR-004)
- [X] T006 [US1] `src/saltests/clean559_tests.inc`, `mark558_tests.inc` adapted (FR-005)
- [X] T007 [US1] `probe/clean559_probe.ps1` from the reviewer's `x_doc`, `x_new`, `x_link`; `mark558_probe.ps1` rows NEW adapted (SC-001, SC-004)

## Phase 3: User Story 2 - A restored file is whole or the restore says it is not (P1)

- [X] T008 [US2] `src/common/salreopen.h`, `src/safefile.cpp` (FR-006, FR-007)
- [X] T009 [US2] `src/saltests/reopen559_tests.inc` with the old behaviour as a negative control; a full disk that gets space again (SC-002)

## Phase 4: User Story 3 - A server that does not answer does not take the window with it (P1)

- [ ] T010 [US3] `src/common/salanswer.h`, `src/saltests/answer559_tests.inc` (FR-008, FR-009)
- [ ] T011 [US3] `src/common/salfileio.cpp`, `src/pack3.cpp`, `src/pack1.cpp`, `src/fileswn7.cpp`, `src/salamdr3.cpp`, `src/salamdr5.cpp`, `src/zip.cpp`: the scope around both ways to unpack (FR-008, FR-009, FR-011)
- [ ] T012 [US3] `src/fileswn6.cpp`: the move in a thread of its own (FR-008, FR-009)
- [ ] T013 [US3] Rows F, B, Q of `freeze559_probe.ps1` on the new build; the panel that shows the target and a copy measured, repaired or recorded (FR-010, SC-003)

## Phase 5: Verification

- [ ] T014 `CHANGELOG.md`; `PRIVACY.md` and `README.md` checked for facts that change
- [ ] T015 Encoding guard, `build.cmd full`, `saltests`, all `tools/check_*.py`, `translator` Release|Win32 from scratch, Release build in a folder of its own
- [ ] T016 The whole set of probes once on the final code (559, 558, 557, 554, Undelete)
- [ ] T017 Independent review until no MUST is left
- [ ] T018 History, closing report, backlog, test data removed

## Dependencies

T002 -> T011, T012; T003 -> T004 -> T005 -> T006 -> T007; T008 -> T009; T010 -> T011 -> T012 -> T013; T014 to T018 last.

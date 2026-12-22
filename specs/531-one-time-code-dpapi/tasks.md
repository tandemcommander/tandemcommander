# Tasks: One-time codes at SFTP login, and stronger protection of saved passwords

**Input**: `specs/531-one-time-code-dpapi/` (plan, spec, research, data-model, contracts)
**Tests**: `saltests` for the pure rules, the probe `probe/otp531_probe.ps1` for the program.

## Phase 1: Setup

- [X] T001 Test server, independent vault reader and GUI probe in `specs/531-one-time-code-dpapi/probe/`; the defect reproduced
- [X] T002 Start `specs/531-one-time-code-dpapi/fix-log.md` with the measurements

## Phase 2: Foundational

- [X] T003 [P] Stored forms and primitives in `src/common/salpwdblob.h` (contracts/stored-password.md)
- [X] T004 [P] Question rule and text cleaning (FR-001, FR-003) in `src/common/salsshkbdint.h` (contracts/keyboard-interactive.md)
- [X] T005 Tests of both in `src/saltests/pwd531_tests.inc`, included by `src/saltests/saltests.cpp`; fixed vectors made by `probe/vault531.py`

## Phase 3: User Story 1 - one-time code (P1)

**Independent test**: probe rows PLAIN PW OTP CODEFIRST BOTH OATH KEY KEYPW PWOTP CANCEL SLOW LONG.

- [X] T006 [US1] The dialog `CKbdQuestionDialog` in `src/plugins/sftp/dialogs.cpp`, `dialogs.h`, `lang/lang.rc2`, `lang/lang.rh`
- [X] T007 [US1] Carry a question from the worker to the UI thread, the timeout and cancelling in `src/plugins/sftp/session.cpp`, `session.h` (FR-002, FR-004, FR-006)
- [X] T008 [US1] `Authenticate` follows the methods the server names after a partial success in `src/plugins/sftp/session.cpp` (FR-007)
- [X] T009 [US1] Wiping allocators of the SSH library and of typed secrets in `src/plugins/sftp/session.cpp` (FR-005)

## Phase 4: User Story 2 - bound to the Windows account (P2)

**Independent test**: probe rows V-SCR V-FTP and saltests.

- [X] T010 [US2] Form 3 in `src/pwdmngr.cpp`, `src/pwdmngr.h`; random generator fails closed (FR-008, FR-012)
- [X] T011 [US2] Conversion at save in `src/plugins/sftp/sftp.cpp` and `src/plugins/ftp/ftp.cpp`, `ftp2.cpp`, `ftp3.cpp` (FR-010)
- [X] T012 [US2] A password bound to another account: FTP asks as for a wrong Master Password, SFTP asks for the password; the value is kept

## Phase 5: User Story 3 - Master Password (P2)

**Independent test**: probe rows V-MP V-MPNEW V-MPOFF V-BAD V-NOVER.

- [X] T013 [US3] Form 4, new check record, key cache in `src/pwdmngr.cpp`, `src/pwdmngr.h` (FR-009, SC-004)
- [X] T014 [US3] Import reads old forms only and the Debug fixture in `src/cfgimport.cpp`, `src/cfgimpdlg.cpp` (FR-011)

## Phase 6: Polish

- [X] T015 `PRIVACY.md`, the changelog text, manual pages in `help/src/hh/salamand/`, message texts in `src/lang/texts.rc2` and `src/plugins/ftp/lang/lang.rc2` (FR-013)
- [X] T016 Translations refresh in `translations/`
- [ ] T017 Checks: encoding guard, `build.cmd full`, portable build, saltests, the probe, probes 487, 467 and 245; plug-in interface files unchanged (FR-014)
- [ ] T018 Independent review; `fix-log.md`, `closing-report.md`

## Dependencies

T003 -> T010, T011, T013, T014. T004 -> T007. T006 -> T007 -> T008. T010 -> T013. T015 -> T016 -> T017 -> T018.
US1 is independent of US2 and US3; US1 is the smallest useful delivery.

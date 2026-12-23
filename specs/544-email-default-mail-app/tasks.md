# Tasks: Files > Email opens the message in the default mail app

**Input**: Design documents from `/specs/544-email-default-mail-app/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md
**Tests**: `saltests` for the pure rules, the sandbox probe for the routes.

## Phase 1: Setup

- [X] T001 Measure the default app, the clients and the names in Windows Sandbox: specs/544-email-default-mail-app/probe/ (measure_mail_app.cpp, fakemapi.cpp, fakemail.cpp, mapicall.cpp, mail544_measure_in.ps1)

## Phase 2: Foundational

- [X] T002 Pure rules in src/common/salmaildraft.h: subject (FR-001), encoded words, RFC 2231 names, base64 lines, header and part text, draft name and age (FR-009), program file of a command line, names a code page carries
- [X] T003 Checks of T002 in src/saltests/saltests.cpp, among them the 200-character name with `a.txt` in a block of exactly the needed size
- [X] T004 Strings in src/lang/texts.rc2 and src/texts.rh2 (FR-007)

## Phase 3: User Story 3 - no memory damage (P1)

- [X] T005 [US3] src/mapi.cpp uses the subject of T002; the old loop is gone

## Phase 4: User Story 1 - the default mail app (P1)

- [X] T006 [US1] Default mail app and its registered client in src/mapi.h, src/mapi.cpp (FR-002, FR-003, FR-004)
- [X] T007 [US1] Simple MAPI route with wide names, only names the client can carry (FR-004, FR-006) in src/mapi.cpp
- [X] T008 [US1] Message file: written with the wait window and Esc, opened by the app's own `.eml` handler (FR-005, FR-008) in src/mapi.cpp
- [X] T009 [US1] src/fileswn8.cpp CFilesWindow::EmailFiles uses the two routes; nothing is sent, no setting is changed (FR-010)

## Phase 5: User Story 2 - the program says why (P2)

- [X] T010 [US2] Messages for no app, an app without files, an unreadable file, a write error, the size limit and an app that does not open (FR-007) in src/mapi.cpp
- [X] T011 [US2] A failure of the Simple MAPI call is shown when the main window is free: src/mapi.cpp, src/mainwnd3.cpp, src/consts.h

## Phase 6: User Story 4 - no copies left behind (P2)

- [X] T012 [US4] Clean-up at start, exit, use and by a timer: src/mapi.cpp, src/salamdr1.cpp, src/mainwnd3.cpp (FR-009)

## Phase 7: Verification and documents

- [X] T013 Sandbox probe with the program before and after, page heap: probe/mail544_in.ps1 (SC-001 to SC-005), rows for each scenario of the spec
- [X] T014 The message file read by an independent MIME parser (Python `email`); Thunderbird: a person check, no real mail app was driven
- [X] T015 PRIVACY.md, CHANGELOG.md, help/src/hh/salamand/advwork_email.htm (FR-011)
- [X] T016 Translations of module salamand (stop-rules 2.13)
- [X] T017 Encoding guard, `build.cmd full`, saltests, the measurement of the defect repeated

## Dependencies

T002 → T003, T005, T008, T012; T004 → T010; T006 → T007, T008 → T009 → T010, T011; all → T013, T014 → T016, T017.

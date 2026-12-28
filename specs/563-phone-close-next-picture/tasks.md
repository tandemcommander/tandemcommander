# Tasks: Phone panel - Close stops a reading, the viewer goes to the next picture

**Input**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md)

## Phase 1: Setup

- [X] T001 Probe rows specs/563-phone-close-next-picture/probe/rows563.ps1; measure the build before into specs/563-phone-close-next-picture/fix-log.md

## Phase 2: User Story 1 - one click on Close (P1)

- [X] T002 [US1] Rule of the press in src/common/salwaitpress.h with checks in src/saltests/ (FR-001, FR-003)
- [X] T003 [US1] src/salamdr2.cpp uses it; src/dialogs3.cpp: `MA_NOACTIVATE`, the press stored first; comment in src/consts.h (FR-001, FR-002)
- [X] T004 [US1] src/plugins/portables/wpdsession.cpp: the window is closed at the press (FR-004)
- [X] T005 [US1] Rows: one press on slow, hanging and typed-path readings (SC-001, SC-002)

## Phase 3: User Story 2 - next picture (P1)

- [X] T006 [US2] Rules in src/common/salviewnext.h with checks in src/saltests/
- [X] T007 [US2] src/viewnext.h/.cpp, project files, idle part in src/salamdr1.cpp, wait window with the viewer in front (FR-007, FR-008, FR-009)
- [X] T008 [US2] Answer of the panel in src/fileswnb.cpp and src/salamdr6.cpp; number of the panel in src/fileswn2.cpp; first copy in src/fileswn5.cpp, src/zip.cpp, src/plugins.h (FR-005, FR-010, FR-011)
- [X] T009 [US2] "Only ask" in src/viewer3.cpp; src/plugins/pictview and src/plugins/dbviewer: buttons of a temporary copy; PictView says "no more" only when it is so (FR-006)
- [X] T010 [US2] Rows: order, first / last / selected, cancel by Close and Esc, error, left folder, other viewers, two viewers, end of the program (SC-003, SC-004)

## Phase 4: Close

- [X] T011 All rows of 562 (SC-005), encoding guard, saltests, translator from scratch
- [X] T012 CHANGELOG.md, PRIVACY.md checked, README.md checked (FR-012)
- [X] T013 Independent review; findings

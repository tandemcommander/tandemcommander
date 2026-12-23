# Tasks: Names ending with a dot or a space act on exactly the chosen item

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [X] T001 Measure the shell, the file systems and the call chains; record in `fix-log.md`
- [X] T002 The new text `IDS_SHELLNAME_REFUSED` and the changed `IDS_SHDEL_SETASIDE` in `src/lang/texts.rc2`, `src/texts.rh2`

## Phase 2: Foundation (pure rules first)

- [X] T003 [P] `src/common/salexactpath.h`: the plain part of an exact path, for the drop readers
- [X] T004 [P] `src/common/salshdelete.h`: "failed because of a name inside"
- [X] T005 `src/saltests/exact542_tests.inc` for T003, T004 and the exact list of a mixed selection

## Phase 3: User Story 1 - the shell never gets the other item (P1)

- [X] T006 [US1] `src/shellib.cpp`: guards in `CreateItemIdList` and `GetShellFolder`; the exact data object; `OpenFolderAndFocusItem` (FR-001)
- [X] T007 [US1] `src/shellib.cpp`: the readers of a drop (`IsSimpleSelection`, `SalGetDropFirstPathU8`) understand the exact form (FR-002)
- [X] T008 [US1] `src/shellsup.cpp`: panel drag with exact paths; context menu, Properties, Permissions refused (FR-002, FR-004)
- [X] T009 [US1] `ExecuteAssociation`, the external viewer and editor refused (`src/shellsup.cpp`, `src/fileswn5.cpp`) (FR-005)
- [X] T010 [US1] `src/finddlg2.cpp`: drag, Copy / Cut, context menu, Properties (FR-002, FR-003, FR-004)

## Phase 4: User Story 3 - copy, move and permanent delete (P2; story 2 needs its delete)

- [X] T011 [US3] `src/worker.cpp`: `DoDeleteFile` deletes a file under its own name after the exact-name check (FR-011, FR-012)
- [X] T012 [US3] `src/fileswn6.cpp`: `BuildScriptFile` marks a target name kept from the source (FR-011, FR-013)
- [X] T013 [US3] `src/worker.cpp`: `DoCopyFile`, `DoMoveFile` (FR-011, FR-012, FR-013)

## Phase 5: User Story 2 - a delete the user agreed to happens (P1)

- [X] T014 [US2] `src/saldelscript.h/.cpp` and the project file: the script of a permanent delete for full paths; never through a link; hidden / system question (FR-006, FR-009)
- [X] T015 [US2] `src/salshdelete.h/.cpp`: altered names inside folders, the operation without the shell's error box, set aside (FR-007, FR-008)
- [X] T016 [US2] `src/fileswn8.cpp`: the panel's agreed items to the program's delete (FR-006)
- [X] T017 [US2] `src/dialogs.cpp`: the progress dialog with a parent in its own thread
- [X] T018 [US2] `src/finddlg2.cpp`: the Find window's agreed items, and Shift+Delete of items the shell cannot handle (FR-006, FR-010)

## Phase 6: Verification and documents

- [X] T019 `probe/exact542_in.ps1`: rows for FR-001 to FR-014, run on the build before and after (SC-001, SC-004)
- [X] T020 Two-stage translation refresh for the two texts
- [X] T021 Encoding guard, `build.cmd full`, saltests
- [X] T022 `build.cmd full release`; regression groups copy, move, delete, browse; `tools/regression/known-failures.json` and `README.md` (FR-015, SC-002, SC-003)
- [X] T023 The manual's delete page, when it describes the changed behaviour
- [ ] T024 The checklist line for the real mouse drag

## Dependencies

T002-T005 first. US1 is independent of US2 / US3. US2 needs T011. T019 is written while the build before is still there.

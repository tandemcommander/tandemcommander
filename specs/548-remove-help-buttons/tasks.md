# Tasks: No Help buttons and commands without a manual

**Input**: Design documents from `/specs/548-remove-help-buttons/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/help-services.md
**Tests**: asked for by FR-010, FR-011 and SC-004.

## Phase 1: Setup

- [X] T001 Measure the running program before the change with specs/548-remove-help-buttons/probe/help548_probe.ps1 (result_before.txt) and keep the old build outside the repository
- [X] T002 [P] List every place that opens the manual in specs/548-remove-help-buttons/places.md (FR-001)
- [X] T003 [P] Comparison of all compiled dialogs of two trees: specs/548-remove-help-buttons/probe/dlgdiff548.py (FR-011)

## Phase 2: Foundational

- [X] T004 Script of the placement rule for the templates: specs/548-remove-help-buttons/probe/rmhelp548.py (FR-005)

## Phase 3: User Story 1 - dialogs of the core (P1)

**Goal**: no Help button in the core. **Test**: rows DLG of the probe; dlgdiff548 for `salamand`.

- [X] T005 [US1] Take the button out of the 50 templates and place the rows: src/lang/lang.rc (FR-002, FR-005, FR-006)
- [X] T006 [US1] Layout code that moves the button: src/dialogs3.cpp, src/dialogs6.cpp, src/packac.cpp, src/packac.h (FR-005)
- [X] T007 [US1] The Configuration window: src/common/sheets.cpp, src/dialogs4.cpp (FR-002)
- [X] T008 [US1] The message boxes of the program: src/cmdshell.cpp, src/editwnd.cpp, src/fileswn0.cpp, src/fileswn2.cpp, src/fileswn5.cpp, src/mainwnd3.cpp (FR-002)

## Phase 4: User Story 2 - plug-ins (P1)

**Goal**: no Help button, menu entry or link in any plug-in. **Test**: rows SHEET; dlgdiff548 for the plug-ins.

- [X] T009 [US2] Templates of the 14 plug-ins: src/plugins/*/lang/lang.rc (FR-002, FR-005)
- [X] T010 [US2] Property sheets: src/plugins/{ftp,filecomp,pictview,demoplug,demoview}/dialogs*.cpp (FR-002)
- [X] T011 [US2] Layout code: src/plugins/{ftp,regedt,dbviewer,pictview,undelete}/ (FR-005)
- [X] T012 [US2] Help menus, links and F1 accelerators: src/plugins/{dbviewer,filecomp,pictview,renamer,ftp}/ (FR-003, FR-004)
- [X] T013 [US2] Help calls and hooks of all plug-ins: SetHelpFileName, SetupWinLibHelp, HelpForMenuItem, WM_HELP in src/plugins/*/ (FR-004)

## Phase 5: User Story 3 - keys, commands, tool bars (P1)

**Goal**: no error box. **Test**: rows KEYS, BAR of the probe.

- [X] T014 [US3] The former Help commands, the Shift+F1 mode and its helpers: src/mainwnd1.cpp, src/mainwnd3.cpp, src/mainwnd4.cpp, src/mainwnd.h, src/toolbar1.cpp, src/toolbar2.cpp, src/toolbar.h, src/menubar.cpp, src/consts.h (FR-003, FR-004)
- [X] T015 [US3] Retired tool bar buttons 52 and 53: src/toolbar4.cpp (FR-003)
- [X] T016 [US3] F1 of the core's dialogs and windows, the links and menus of the viewer, Find and the Keyboard page: src/common/winlib.*, src/salamdr1.cpp, src/salamand.rc, src/viewer.cpp, src/viewer3.cpp, src/finddlg1.cpp, src/dialogs5.cpp (FR-003, FR-004)
- [X] T017 [US3] Texts that send the user to the help: src/lang/texts.rc2, src/lang/lang.rc (FR-009)

## Phase 6: User Story 4 - older plug-ins (P2)

**Goal**: the contract. **Test**: a small plug-in-side call without and with a help file.

- [X] T018 [US4] The services after contracts/help-services.md: src/mainwnd3.cpp, src/zip.cpp, src/consts.h, comments of src/plugins/shared/spl_gen.h (FR-008)

## Phase 7: User Story 5 - the check (P2)

**Goal**: the build refuses new places. **Test**: tools/test_check_help_ways.py.

- [X] T019 [US5] tools/check_help_ways.py, tools/test_check_help_ways.py, build.cmd (FR-010, SC-004)

## Phase 8: Polish

- [X] T020 Two-stage translation refresh of the touched modules: translations/*/ (FR-005, FR-011)
- [X] T021 Build full, encoding guard, saltests, the switched-off plug-ins compile, dlgdiff548 and the probe in English, Czech, German, both themes, with rows for About and the version check: specs/548-remove-help-buttons/probe/ (SC-001 to SC-003, FR-007)
- [X] T022 Documents that describe the Help buttons or the help services: architecture/, specs/548-remove-help-buttons/fix-log.md; a real change of the scaling goes to the release checklist

## Dependencies

T001 - T004 -> US1, US2 -> T020 -> T021. US3, US4 are independent of the templates. T019 after US1 - US4.

## Parallel example

T005 with T009 (one script); T010, T012, T013 by plug-in.

## Strategy

US1 first (what the maintainer sees every day), then the plug-ins, keys, services, check; delivered together.

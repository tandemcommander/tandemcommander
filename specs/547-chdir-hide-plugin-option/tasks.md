# Tasks: Change Directory shows "Send path directly to plugin" only where it works

**Input**: Design documents from `/specs/547-chdir-hide-plugin-option/`
**Prerequisites**: plan.md, spec.md, research.md
**Tests**: the GUI probe on the hidden desktop and in Windows Sandbox.

## Phase 1: Setup

- [X] T001 Measure the dialog on a disk, in an archive and in plug-ins' panels with specs/547-chdir-hide-plugin-option/probe/chdir547_probe.ps1 (before)

## Phase 2: Foundational

- none

## Phase 3: User Story 1 - no dead option (P1)

**Goal**: on a disk and in an archive the row is gone. **Test**: rows DISK, ZIP, TAB, KEYS.

- [X] T002 [US1] Hide and disable the check box, move OK / Cancel / Help up, lower the dialog in WM_INITDIALOG: src/dialogs.h, src/dialogs3.cpp (FR-001, FR-002, FR-005)

## Phase 4: User Story 2 - the option where it works (P1)

**Goal**: nothing changes in a plug-in's panel. **Test**: rows REG, PLAIN, SENT, AGAIN, FOLDERS, LEFTFS, LEAVES.

- [X] T003 [US2] Ask the active panel at every opening and drop a tick that is not shown: src/fileswn3.cpp CFilesWindow::ChangeDir (FR-003, FR-004)

## Phase 5: Verification and documents

- [X] T004 Build, encoding guard, saltests; the probe after the change, also a row for a panel that changed its kind before the dialog came back (SC-001 to SC-003, FR-004) in specs/547-chdir-hide-plugin-option/probe/
- [X] T005 The probe at 150 % and 200 % (SC-004): specs/547-chdir-hide-plugin-option/probe/scale547.py; a change of the scaling while the dialog is open is owed to a person (fix-log)
- [X] T006 [P] The manual: help/src/hh/salamand/dlgboxes_chdir.htm (FR-006)

## Dependencies

T002, T003 → T004 → T005; T006 at any time.

## Strategy

Both stories are one small change in the dialog and its caller and are delivered together.

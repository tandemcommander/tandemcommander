# Tasks: Dark title bar on every window of the program

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [data-model.md](data-model.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [ ] T001 Record the measurements before in specs/552-dark-small-window-titles/fix-log.md

## Phase 2: Foundational

- [ ] T002 Write the probe (watcher of all titled windows, pictures through tools/probe_capture.ps1, portable copies only) in specs/552-dark-small-window-titles/probe/titles552.ps1 and its runner run552.ps1
- [ ] T003 [P] Write the audit of every creation of a titled window, with verdicts and the named limits, in specs/552-dark-small-window-titles/audit.md (FR-007)

## Phase 3: User Story 1 - The wait window is dark as a whole (P1)

**Goal**: FR-001. **Independent test**: probe cases wait and save.

- [ ] T004 [US1] Dark title bar right after the creation in CWaitWindow::Create in src/dialogs3.cpp
- [ ] T005 [US1] Measure the cases wait and save after the change, Dark and Default, with specs/552-dark-small-window-titles/probe/titles552.ps1

## Phase 4: User Story 2 - No other window is left light (P2)

**Goal**: FR-002 to FR-004. **Independent test**: probe cases import, scan and exec, and the windows of the plug-ins.

- [ ] T006 [P] [US2] Theme the scan progress dialog in src/plugins/pictview/wiawrap.cpp
- [ ] T007 [P] [US2] Read theme and icon set again from the configuration to load, before the graphics are made, in src/salamdr1.cpp
- [ ] T008 [P] [US2] Draw the frame of CExecuteWindow in Dark in src/pack3.cpp
- [ ] T009 [US2] Measure the cases import, scan, exec and plugins with specs/552-dark-small-window-titles/probe/titles552.ps1

## Phase 5: User Story 3 - Open windows follow a theme switch (P3)

**Goal**: FR-005. **Independent test**: probe case switch.

- [ ] T010 [US3] Marks of the windows and ThemeSyncOpenWindows in src/themes.cpp and src/themes.h, called after SetThemeMode and after a change of High Contrast in src/mainwnd3.cpp
- [ ] T011 [P] [US3] Answer to the registered message in CCommonDialog::DialogProc in src/dialogs2.cpp and CDialog::CDialogProc in src/plugins/shared/winliblt.cpp
- [ ] T012 [US3] Measure the case switch in both directions with specs/552-dark-small-window-titles/probe/titles552.ps1

## Phase 6: Polish

- [ ] T013 Write the build check tools/check_dark_titles.py with tools/test_check_dark_titles.py and call it from build.cmd; negative control on the old src/dialogs3.cpp and src/plugins/pictview/wiawrap.cpp (FR-008, SC-004)
- [ ] T014 Compare the Default pictures before and after (FR-006, SC-002) and record all checks (encoding, build, saltests, probes) in specs/552-dark-small-window-titles/fix-log.md

## Dependencies

T001, T002 before the measurements. US1, US2 and US3 are independent of each other; T013 needs T004 and T006. MVP: US1.
Parallel: T004, T006, T007, T008 touch different files.

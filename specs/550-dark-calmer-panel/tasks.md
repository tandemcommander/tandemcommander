# Tasks: Dark theme - calmer panel, smooth button corners, dark FTP wait windows

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [data-model.md](data-model.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [X] T001 Keep the build of the unchanged tree in D:\tc550_before (removed at the end) and start specs/550-dark-calmer-panel/fix-log.md with the measurements before

## Phase 2: Foundational

- [X] T002 Write the common part of the probes (start with a prepared configuration, theme, picture through tools/probe_capture.ps1, restore of the registry key) in specs/550-dark-calmer-panel/probe/lib550.ps1

## Phase 3: User Story 1 - Smooth corners of push buttons (P1)

**Goal**: no corner pixel brighter than the outline. **Independent test**: pixels of the buttons of a real dialog (FR-001 to FR-004).

- [X] T003 [US1] Add the corner rule to ThemeRemapPushRing in src/common/themes_controls.h
- [X] T004 [US1] Use a band of 2 pixels at every scaling in ThemePushRingSubclassProc in src/themes.cpp
- [X] T005 [US1] Check the table of the item, all states, small buttons, stride and untouched pixels in src/saltests/saltests.cpp
- [X] T006 [US1] Look at push buttons drawn another way (check boxes with the look of a button, CButton, plug-ins) and record it in specs/550-dark-calmer-panel/fix-log.md
- [X] T007 [US1] Read the corners of real buttons before and after, in the states and scalings of FR-003, in the program and a plug-in, with specs/550-dark-calmer-panel/probe/ftp550.ps1 (parts btn, ftp and ftpdef of run550.ps1)
- [X] T008 [US1] Commit the part of the buttons alone

## Phase 4: User Story 2 - Dark FTP wait windows (P1)

**Goal**: both windows dark, all texts shown. **Independent test**: a local server that answers slowly (FR-005 to FR-007).

- [X] T009 [US2] Erase, text colour and WM_CTLCOLOR* by the theme in CWaitWindow and CListWaitWindow in src/plugins/ftp/dialogs2.cpp
- [X] T010 [P] [US2] Colours of the list views after WM_SYSCOLORCHANGE in src/plugins/ftp/dialogs3.cpp, src/plugins/ftp/dialogs4.cpp and src/plugins/ftp/dialogs6.cpp
- [X] T011 [P] [US2] Correct the light places in src/plugins/filecomp/controls.cpp, src/plugins/pictview/print.cpp, src/plugins/pictview/render1.cpp, src/plugins/zip/dialogs.cpp, src/plugins/zip/dialogs3.cpp, src/plugins/zip/prevsfx.cpp and src/plugins/diskmap/DiskMap/GUI.ToolTip.h; judge the window classes left (research R8) and record them in specs/550-dark-calmer-panel/fix-log.md
- [X] T012 [US2] Pictures and pixels of both windows before and after, Dark and Default, while the texts change, with specs/550-dark-calmer-panel/probe/ftp550.ps1
- [X] T013 [US2] Commit the part of the FTP windows alone

## Phase 5: User Story 3 - A calmer panel (P1)

**Goal**: the look of variant E. **Independent test**: colours of a panel in every view and state (FR-008 to FR-014).

- [X] T014 [US3] Palette values, constants of the look and the dimming of one pixel in src/common/themes_palette.h
- [X] T015 [US3] Rule of the colour of a column in src/common/themes_panel.h, used in src/fileswn4.cpp
- [X] T016 [US3] IL_DRAW_DIM in src/iconlist.h and src/iconlist.cpp, set in StateImageList_Draw in src/fileswn4.cpp
- [X] T017 [US3] Folder icon of a tab in src/tabwnd.cpp
- [X] T018 [US3] Header in src/filesbx2.cpp, sort arrow in src/salamdr1.cpp, information line in src/stswnd.cpp
- [X] T019 [US3] Checks of palette, contrast, columns and icon values in src/saltests/saltests.cpp
- [X] T020 [US3] Look at the colours derived from ITEM_FG_NORMAL (tree lines, quick search tint, empty panel) and record it in specs/550-dark-calmer-panel/fix-log.md
- [X] T021 [US3] Panel in every view and state, Dark - Default - Dark, archive and plug-in panel, Default before = after, nothing dimmed in High Contrast (IsDarkThemeActive is FALSE there: read in the code), fringes at 125 and 150 %, with specs/550-dark-calmer-panel/probe/panel550.ps1
- [X] T022 [US3] Time of painting before and after with specs/550-dark-calmer-panel/probe/panel550.ps1 (FR-015)
- [X] T023 [US3] Commit the part of the panel alone

## Phase 6: Polish

- [ ] T024 Full build, encoding guard, saltests, tools/check_probe_captures.py, translator.vcxproj Release|Win32 from scratch
- [ ] T025 Independent review; record in specs/550-dark-calmer-panel/fix-log.md
- [ ] T026 CHANGELOG.md, specs/FEATURE-HISTORY.md, closing report, person checks

## Dependencies

T001 and T002 first; the three stories are independent and are done in order, because each is a commit of its own; T024 to T026 last. T010 and T011 can run beside T009.

## Strategy

Story 1 alone is already a correction the maintainer can use; then 2, then 3, so that the panel's look can be taken back alone.

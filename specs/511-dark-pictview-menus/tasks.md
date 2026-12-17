# Tasks: Dark PictView chrome and readable disabled menu items

**Input**: `specs/511-dark-pictview-menus/` (spec.md, plan.md, research.md, data-model.md, contracts/dark-look.md, quickstart.md)
**Tests**: the spec asks for unit checks of the rule (FR-009) and before / after captures with verification agents (FR-010) - both included.

## Phase 1: Setup

- [X] T001 Run the before probe at HEAD0's build (unchanged sources) and keep `specs/511-dark-pictview-menus/probe/captures_before/` + `result_before_rows.txt` as the baseline (Dark and Default, every row recorded in `fix-log.md`)

## Phase 2: Foundational

- [X] T002 Create the pure rule `src/common/themes_menu.h` (`ThemeMenuDisabledIsFlat(bool dark)`, `ThemeMenuDisabledInkIndex(bool selected)`; UTF-8 BOM, English comments, feature 511)
- [X] T003 Add `saltests` checks of the rule on `THEME_DARK_SYSCOLORS` in `src/saltests/saltests.cpp` (ink vs face >= 3.0 and <= 0.75 x enabled; selected ink vs highlight >= 3.0; neutral; flat only in Dark) and register them in the test list

## Phase 3: User Story 1 - Disabled menu items readable everywhere (P1)

**Goal**: every disabled item of the core's shared popup menu readable in Dark, Default unchanged.
**Independent test**: probe rows `MENU-*` and `PV-PAGES` PASS in Dark; `DEFAULT-SAME` 0 px for menus.

- [X] T004 [US1] Add `DisabledFlat`, `DisabledTextColor`, `DisabledSelTextColor` to `CMenuSharedResources` in `src/menu.h` and set them from the rule in `CMenuSharedResources::Create` in `src/menu3.cpp`
- [X] T005 [US1] Draw disabled text of ColumnL1 / ColumnL2 / ColumnR flat in the rule's colour in Dark (selected and not), old etched code for Default, in `CMenuPopup::DrawItem` in `src/menu3.cpp`
- [X] T006 [US1] Draw a disabled icon / check bitmap flat (one mask blit with `ThemeSysColorBrush(ink)`, no +1 px highlight copy) in Dark in `DrawCheckBitmap`, `DrawCheckImage` and the `MENU_TYPE_BITMAP` branch of `DrawItem` in `src/menu3.cpp`
- [X] T007 [US1] Draw the submenu arrow of a disabled item in the rule's colour (selected: the selected ink) in Dark in `DrawItem` in `src/menu3.cpp`

## Phase 4: User Story 2 - PictView's chrome and windows are dark (P1)

**Goal**: no light line, edge, frame, tab strip or title bar in PictView in Dark; all follow a switch.
**Independent test**: probe rows `PV-LINE`, `PV-CAPTION-*`, `PV-SEP-*`, `PV-SHEET-*` PASS in Dark.

- [X] T008 [US2] Add `CViewerWindow::ApplyRebarColors(BOOL resetInDefault)` (427 File Comparator pattern: `RB_SETBKCOLOR`, `RB_SETTEXTCOLOR`, `RB_SETCOLORSCHEME`, `RBBIM_COLORS` per band) in `src/plugins/pictview/pictview.cpp` / `pictview.h`; call it after the bands are inserted in `WM_CREATE`, after toggling the toolbar, and with `TRUE` on `WM_USER_VIEWERCFGCHNG`
- [X] T009 [US2] Repaint the image window's 2-px client edge in the Dark 3D colours after the default `WM_NCPAINT` (helper `PaintDarkNCEdge(HWND)` in `src/plugins/pictview/pictview.cpp`, declared in `pictview.h`, used from the renderer's window procedure in `src/plugins/pictview/render1.cpp`); redraw the frame on a theme switch
- [X] T010 [US2] Histogram window: `ThemeApplyToTopLevel` at creation and on the viewer's `WM_USER_VIEWERCFGCHNG`; its separator pens from `GetThemeSysColor` at paint time; its graph's static edge via `PaintDarkNCEdge` in `src/plugins/pictview/histwnd.cpp`
- [X] T011 [US2] Create `src/plugins/shared/spl_sheetcenter.h` (header-only comctl-subclass centring that removes itself after centring or at `WM_NCDESTROY`) and use it in `CenterCallback` of `src/plugins/pictview/dialogs.cpp`, `src/plugins/filecomp/dialogs4.cpp`, `src/plugins/ftp/dialogs1.cpp`, `src/plugins/demoplug/dialogs.cpp`, `src/plugins/demoview/dialogs.cpp` (remove the `CCenteredPropertyWindow` classes and `WM_USER_CFGDLGDETACH` if unused)
- [X] T012 [US2] Paint a sheet's tab control in Dark from `ThemeSubclassPropSheetFrame` (subclass the `PSM_GETTABCONTROL` window; passthrough in Default) in `src/themes.cpp`
- [X] T013 [US2] Find the cause of the light top line of `SS_ETCHEDHORZ` separators in PictView's dialogs (probe diagnostics: window / client rect, ex-style) and fix it in the core's etched-line theming in `src/themes.cpp` (Default unchanged)

## Phase 5: User Story 3 - Near-black background (P2)

**Goal**: default background `#202020` in Dark, user colours kept, follows a switch.
**Independent test**: probe row `PV-BACK` PASS in Dark, Default `#ABABAB`.

- [X] T014 [US3] `RebuildColors` in `src/plugins/pictview/pictview.cpp`: the `SCF_DEFAULT` `vceBackground` is `RGB(32,32,32)` while `SalamanderGeneral->IsDarkThemeActive()`, else `GetSysColor(COLOR_APPWORKSPACE)`

## Phase 6: Polish & verification

- [X] T015 Build `.\build.cmd`, run `saltests`, `python tools/check_encoding.py --strict`
- [X] T016 Run the after probe (`-Label after`): every Dark row PASS, `DEFAULT-SAME` 0 px, registry restored
- [X] T019 Add a live-switch part to `specs/511-dark-pictview-menus/probe/pvdark511_probe.ps1` (start in Default with PictView and its Histogram open, main-window command 2944 to Dark: rows `LIVE-PV-LINE`, `LIVE-PV-BACK`, `LIVE-CAPTION-histogram` must pass as in a window opened in Dark; command 2943 back to Default: the viewer capture equals the Default run's `pv_window_DEFAULT.png`, FR-008) and run it with T016
- [X] T017 Verification agents (decision 4): independent agents compare `captures_before` / `captures_after` in iterations until they report nothing left of this item; record each round in `fix-log.md`
- [X] T018 Record before / after, commands and results in `specs/511-dark-pictview-menus/fix-log.md`

## Dependencies

T001 before any source change is built. T002 -> T003, T004 -> T005..T007. US2 tasks independent of US1 (different files) except the core `themes.cpp` tasks T012 / T013 (same file, sequential). T014 independent. T015 after all code; T019 with T016 after T015; T017 after T016.

## Parallel opportunities

T008-T011 and T014 touch PictView / plug-in files only; T005-T007 the core menu; T012-T013 `themes.cpp`.

## Implementation strategy

MVP = US1 (program-wide readability). Then US2 and US3 in one build; one after probe for all.

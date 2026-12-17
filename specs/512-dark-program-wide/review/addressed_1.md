# Addressed report 1 - feature 512, fix round 1 (+ the round 1 regression fixes)

Merged into `512-dark-program-wide`: I3 (`0fb15252`), I2 (`3cfd30dd`), I1 (`3dfb0356`), then the
regression fixes of `ea5a9ab0` (see the section *Regression fixes after round 1* at the end and
`fix-log.md`, *Regression hunt after round 1*).

Material for this check:
- `probe/captures_before/` - the original screenshots the assessment was made on (HEAD0);
- `probe/captures_before2/` - HEAD0 captured again with the improved probes (truthful capture,
  `inventory/<id>__<theme>.tsv` child-window inventory, `inventory/perf.tsv` paint time) - the
  content and speed baseline;
- `probe/captures_after2/` - the fixed build, the same probes and ids;
- `probe/captures_after2/gate.md` - `python probe/gate512.py before2 after2` (BLANK, INVENTORY,
  PERF, MISSING, full lists).
`probe/captures_after1/` is the material that showed the blank pages (kept as evidence; superseded).

The numbers "before -> after" in the tables below are the implementation agents' own measurements
on their builds; the checkers judge the `after2` captures against `before2` / `before`.

## Package I1 - the plug-ins' own dark menus and viewer chrome

| F | Status | What changed (files, rule) | Captures to compare | Agent's measurement |
|---|---|---|---|---|
| F-01 submenu arrows | fixed | Code View / MD View `darkmenu.cpp`, Git Client `gcdarkmenu.cpp`: own arrow in the row ink, DPI-scaled, the system arrow clipped (`ExcludeClipRect`); rule `ThemeMenuArrowInkIndex` / `ThemeMenuArrowBox` in `src/common/themes_menu.h`, saltests `TestDarkMenuArrowAndSeparator512` | `codeview-menu-*-surface`, `mdview-menu-*-surface`, `gitclient-menu-*-surface` (Dark) | normal #000000 1.52:1 -> #F0F0F0 12.08:1; selected #FFFFFF 8.50:1; disabled #969696 4.66:1 |
| F-02 row under the viewers' menu bar | fixed | `DarkMenuPaintBarLine` after `WM_NCPAINT` / `WM_NCACTIVATE` (Code View, MD View `viewer.cpp`) | `codeview-window`, `mdview-window`; probe rows `VIEW-LINE-codeview`, `-mdview` | 984 -> 0 light px |
| F-03 white native menu bars | fixed (run decision R1) | new shared header `src/common/themes_darkmenu.h` (owner-drawn bar and popups, `WM_MENUCHAR`, DPI, the row under the bar, restore to native items in Default and on a live switch); the internal viewer (`src/viewer*.cpp`, also PE Viewer, its context menu too), File Comparator (`mainwnd.cpp`, `viewwnd.cpp`), Disk Map (`GUI.DarkMenu.h`, `GUI.MainWindow.*`, theme event -> `WM_APP_THEMECHANGED`) | `core-viewer-window(-surface)`, `core-viewer-menu-*-surface / -wmprint`, `peviewer-*`, `filecomp-window`, `filecomp-menu-*`, `diskmap-window`, `diskmap-menu-*`; live: `*-live-*` | VIEW-LINE on screen: PE Viewer 967 -> 0, File Comparator 984 -> 0, Disk Map 984 -> 0; popups #F9F9F9 -> #2D2D2D, arrows 12.08 / 8.50:1. Known: in a full-content `PrintWindow` the internal viewer still shows the light row (867-967 px) although the screen (window DC) shows 0 - judge the `-surface` capture |
| F-04 popup separator | fixed | the core's pair `COLOR_BTNSHADOW` over `COLOR_BTNHIGHLIGHT` (`ThemeMenuSeparatorInkIndex`, `ThemeMenuSeparatorTop`) in Code View, MD View, Git Client and the shared header | the viewers' popups | one row #3A3A3A -> #1A1A1A / #464646 |
| F-05 Git Client toggle | fixed | `gcwidgets.cpp` `gbiToggle` in Dark: inside `COLOR_WINDOW`, frame `COLOR_GRAYTEXT`, mark `COLOR_BTNTEXT` | Git Client band with the toggle | #264F78 fill -> #383838 / #969696 / #F0F0F0 |
| F-06 native popup frame | inbox | not changed in this feature | - | - |

## Package I2 - the core's control theming

| F | Status | What changed | Captures to compare | Agent's measurement |
|---|---|---|---|---|
| F-07 Confirmations black strip | fixed | `gui.cpp` `CreateCheckboxImagelist`: the bitmap leaves the DC before `ImageList_Add` (the cause, confirmed); the glyph from `themes_controls.h` | `core-config-confirmations`, `core-list-find-ignore(-toggled)` | black strip -> dark checkboxes; Find *Ignore* toggle visible |
| F-08 drive chips | fixed | `dialogs5.cpp`: `ThemeSysColorBrush(focused ? COLOR_HIGHLIGHT : COLOR_3DFACE)` | `core-config-change-drive-menu-and-drive-bar` | light chips -> face #2D2D2D, readable letters |
| F-09 accent checkboxes, F-10 disabled labels | fixed (changed after round 1) | `themes.cpp`: checkboxes keep `DarkMode_Explorer` (the label native, pixel for pixel HEAD0's) and only the glyph square is overlaid by `ThemePaintOptionButton` (unchecked / checked / indeterminate / disabled, DPI); a disabled checkbox's native label #CCCCCC is scaled to #969696 by `ThemeRemapDisabledLabel` (`themes_controls.h`). Round 1 had used classic drawing, which cut long labels (see the end) | every Configuration page with checkboxes, `core-state-checkbox-*` | 167-175 accent px per box -> 0 (10-15 px left are label ClearType fringes, also on unchecked boxes) |
| F-11 list-view checkboxes | fixed | `ThemeInstallDarkCheckboxes` + `ThemeListViewCheckSubclassProc` (catches a later `LVM_SETEXTENDEDLISTVIEWSTYLE`); the Dark image list is 24-bit without a mask since the regression fix (speed) | Views columns, Hot Paths, `core-list-import-groups`, `core-list-autoconfig` | light glyphs -> dark glyphs |
| F-12 field borders | fixed | `ThemeFieldFrameSubclassProc` (edit non-client border, combo outline; focus inside or dropped = focused) | `core-config-*` field crops, `core-state-combo-*`, `core-state-edit-focused-selected`, PictView Zoom | edit rest #9B9B9B -> #555555, focused #FFFFFF -> #969696; combo rest -> #555555, focused -> #969696; disabled #464646 |
| F-13 list frames | fixed | the same subclass, list kind | Configuration tree, list boxes, list views in dialogs | outer #555555, inner #383838 |
| F-14 spins | fixed | `ThemePaintSpin` / `ThemeSpinSubclassProc`; spins created after the theming themed (Appearance in `dialogs5.cpp`, Find Advanced in `src/filter.cpp`) | `core-state-spin-rest`, Appearance, Find Advanced | light -> dark, L1 outline. Hot state NOT DRIVEN |
| F-15 date picker | fixed | `ThemeRemapDatePicker` + field border rule | Change Attributes, Find Advanced | accent fringes and #818181 border gone |
| F-16 group boxes and separators | fixed | group box `FrameRect` L1; etched separators one 1-px L1 line | Configuration pages with group boxes, dialogs with separators | #101010 1.38:1 -> #555555 1.85:1 |
| F-17 disabled combo text | fixed | `ThemePaintDisabledCombo` | `core-state-combo-disabled` | flat #969696, border #464646 |
| F-18 push buttons | fixed | `ThemePushRingSubclassProc` ring remap (not the core's `CButton`); the remap visits only the ring band since the regression fix | `core-state-button*`, every dialog | rest #555555, default / focused #969696, disabled #464646. Known: Windows' hover animation is not shown in Dark |
| F-19 the core's owner-drawn buttons | fixed | `gui.cpp` `CButton` flat Dark branch | Options / More / Font ▸ / browse buttons | 3D -> flat, square corners |
| F-20 sheet tab insets | fixed by code | `ThemePaintSheetTabs` insets `MulDiv(n, dpi, 96)` | sheet tab strips (96 DPI: unchanged) | 150 % NOT DRIVEN (no DPI seam) - owed to a person |
| F-21 | limit | text selection in edits / list boxes stays Windows' highlight | - | - |
| F-22, F-23 | inbox | - | - | - |
| F-24 | artefact | the live switch with the modal Configuration cannot be reached by a user | - | - |

## Package I3 - other plug-ins

| F | Status | What changed | Captures | Agent's measurement |
|---|---|---|---|---|
| F-25 DB Viewer current cell | fixed | `renpaint.cpp`, `renmain.cpp`: `COLOR_HIGHLIGHT` / `HIGHLIGHTTEXT`, focus frame `COLOR_GRAYTEXT` in Dark | `dbviewer-window` | #B6BED2 -> #264F78, text 1.62 -> 8.30:1 |
| F-26 DB Viewer chrome | fixed | `DarkMode_Explorer` scrollbars, rebar colours (511 technique), the content frame pair after `WM_NCPAINT` / `WM_PRINT` | `dbviewer-window` | tracks #F0F0F0 -> #171717; frame -> #1A1A1A / #464646 |
| F-27 Disk Map path bar | fixed | `GUI.DirectoryLine.h`: theme colours, edges in the pair; live switch through the plug-in's theme event | `diskmap-window` | #99B4D1 -> #264F78; light px 9096 -> 230 (menu row, F-03) |
| F-28 Registry search status bar | fixed | `finddlg.cpp` `PaintDarkStatusBarFrame` (044 colours) | `regedt-*search*` | light px 7598 -> 222 (text); face -> #2D2D2D |
| F-29 DB Viewer glyphs | fixed | `ThemeDarkAdaptBitmapLift` (427) | `dbviewer-window` toolbar | glyph px below 1.6:1: 328 -> 17 of 861 |
| F-30 Undelete scrollbar | fixed | `dialogs.cpp`: Dark keeps `DarkMode_Explorer` (was overwritten by `explorer`) | `undelete-*` | scrollbar #F0F0F0 -> #171717 |
| F-31 Renamer dimmed column | fixed | `preview.cpp`: `COLOR_GRAYTEXT` | `renamer-*` | #6D6D6D 2.27:1 -> #969696 3.96:1 |
| F-32 File Comparator right pane frame | **artefact (proposed, I3)** | not changed: on screen (window DC) the right pane already has the dark pair; only the full-content `PrintWindow` shows #A0A0A0 / #FFFFFF | `filecomp-window` | checkers: judge from a window-DC capture where available |
| F-33 | inbox | - | - | - |
| F-34 | artefact (provisional) | M-4 recaptured the PictView popups with a settle rule | `pictview-menu-*` | - |
| F-35 | next item | File Comparator Colors page | - | - |

## Default theme (G1)

Each agent compared its Default captures against `before`; the `after2` run compares against `before2`: 0 px difference on every Configuration
page, every menu `-surface` / `-wmprint`, DB Viewer, File Comparator, Undelete; the differences left
are capture content (clock, caret, title-bar activation, Disk Map's debug overlay, live registry,
file times). The `after1` `DEFAULT-SAME` rows of both probes are the run's check.

## Known open points for the checkers

- Accelerator underlines show on the Appearance page in I2's Dark captures (cause not found;
  cosmetic).
- Radio buttons keep classic drawing (049, unchanged from HEAD0): their labels sit 2 px right of a native label, as on HEAD0.
- Code View and MD View take the theme when they open (036): an open viewer does not follow a live
  switch (pre-existing).

## Regression fixes after round 1 (maintainer's alarm, `fix-log.md`)

The `after1` material showed blank Configuration pages. Measured (`probe/diag512_paint.ps1`,
HEAD0 vs round 1, Dark and Default): the blank captures were stale PrintWindow frames - the
window DC showed the whole page at the same moment, also in Default and on HEAD0 (the `before2`
run took the window DC's client area for 88 core captures of HEAD0); the child inventories equal
HEAD0's. Two real regressions of round 1 were found and fixed:

| Regression | Measured before the fix | Fix | Measured after |
|---|---|---|---|
| Checkbox labels cut (content) | classic label at x 258 vs native 256: "Allow only one instance of Tandem Commander at one" ended "... at on" | checkboxes keep `DarkMode_Explorer`, only the glyph overlaid | labels start at x 256, whole; glyph #383838 / #969696 / #F0F0F0 |
| List-view checkbox image list slow (speed) | Hot Paths list 9.1 ms (HEAD0 4.5), page 23.1 ms (HEAD0 11.9) | 24-bit image list without a mask | list 2.95 ms, page 12.3 ms |

Speed against HEAD0, alternating runs alone on the machine: within noise on every measured page,
Dark and Default (`fix-log.md`, table). Every captured window's paint time is compared by the PERF
gate (`gate.md`).

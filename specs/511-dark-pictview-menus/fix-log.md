# Fix log - 511-dark-pictview-menus

Backlog item `dark-pictview-chrome-and-unreadable-disabled-menu-items`. HEAD0 `c144d697` (main).

## Measurement before (step 3)

Build: `.\build.cmd` (Debug x64) at `c144d697`, BUILD SUCCEEDED.

Probe `probe/pvdark511_probe.ps1` (hidden desktop, `tools\run_on_hidden_desktop.ps1`, Dark then
Default, registry exported / restored / verified). Results `probe/result_before.txt`,
`probe/result_before_rows.txt`, captures `probe/captures_before/`.

- Core main menu bar, 8 popups (Dark): disabled rows 1.46:1 (`#464646` ink on `#2D2D2D`) in 6 of 8
  (core1-5, core7); enabled rows 12.08:1. Default: disabled `#A0A0A0` on `#F0F0F0`, 2.29:1.
- PictView menu bar, 5 popups (Dark): File and Edit hold disabled rows at 1.46:1; *View > Pages*:
  every disabled row 1.46:1, the keyboard-selected disabled first row `#2B2D2D` on `#264F78` 1.63:1;
  context menu disabled rows 1.46:1.
- PictView chrome above the image client (Dark): 2655 light neutral pixels - `#A0A0A0` x1768,
  `#FFFFFF` x886 (rebar band border in classic colours; the image window's WS_EX_CLIENTEDGE drawn
  with the system's 3D colours; the white bottom edge above the status bar).
- Background around the picture: `#ABABAB` in Dark and Default (GetSysColor(COLOR_APPWORKSPACE),
  the SCF_DEFAULT value of PictView's `vceBackground`).

Sites:
- `src/menu3.cpp` `CMenuPopup::DrawItem` (text of ColumnL1 / L2 / R: `HilightColor` shifted by 1 px,
  then `GrayTextColor`; a selected disabled item in `NormalBkColor`), `DrawCheckBitmap` and
  `DrawCheckImage` (disabled icon: mask blitted with `HMenuHilightBrush` + 1 px, then
  `HMenuGrayTextBrush`), the submenu arrow (same pair). `CMenuSharedResources::Create`:
  `HilightColor = ThemeSysColor(COLOR_3DHILIGHT)` (70,70,70 in Dark), `GrayTextColor =
  ThemeSysColor(COLOR_3DSHADOW)` (26,26,26). `src/salamdr1.cpp`: `HMenuHilightBrush`,
  `HMenuGrayTextBrush` the same pair (also used for separators and the popup frame - unchanged).
- Reachability: every `CGUIMenuPopupAbstract` (SalamanderGUI->CreateMenuPopup / CreateMenuBar) of
  the core and of the plug-ins is a `CMenuPopup` (`src/gui.cpp`) - one place for all of them.
- Plug-ins' own dark menus already readable: `src/plugins/mdview/darkmenu.cpp`,
  `src/plugins/codeview/darkmenu.cpp`, `src/plugins/gitclient/gcdarkmenu.cpp` - disabled text flat in
  `COLOR_GRAYTEXT` (150,150,150) = 4.66:1 on (45,45,45). No `SetPreferredAppMode` / UAH menu code in
  the tree: native menus (File Comparator's menu bar, TrackPopupMenu users) stay system-light, their
  disabled items are the system's readable grey.
- PictView: `src/plugins/pictview/pictview.cpp` `WM_CREATE` (rebar `RBS_BANDBORDERS`, visual styles
  disabled, no Dark colours; renderer `WS_EX_CLIENTEDGE`), `RebuildColors` (vceBackground default),
  `CPluginInterface::Event` `PLUGINEVENT_COLORSCHANGED` -> `InitGlobalGUIParameters` + broadcast
  `WM_USER_VIEWERCFGCHNG`.

## Probe notes

- First try (`result_before_try1_rows.txt`): clicking the menu bar every 9 px opened only the first
  popup. `probe/menu_open_try.ps1` (`result_menu_try.txt`) measured why: a popup of the core's menus
  closes by itself about 0.4 s after it opened on the hidden desktop (the menu hook
  `MenuMessageHookProc`, `src/menu1.cpp`, closes it on an activation / focus message); Escape posted
  to the viewer window closes PictView. The probe now opens every popup afresh (button down + up at
  x, the keys for a submenu right after) and captures within ~0.1 s.
- The run of 03:32 was stopped by the harness's 10-minute background limit during the Default part:
  no program was running; the registry was restored by hand from `%TEMP%\tc511_backup.reg`
  (reg delete + reg import, export hash identical) and the fixture deleted. The full before run is
  repeated with a longer limit.

## UI review (maintainer decision 1)

Three independent UI-specialist agents (A, B, C; general-purpose, each alone, given only the before
captures `probe/captures_before/` and the palette) analysed PictView's Dark UI: main window, every
menu and *View > Pages*, context menu, toolbar, status bar, full screen, Zoom, Image Properties,
Histogram, Screen Capture and the six settings pages. Consolidation:

| Finding | A | B | C | Decision |
|---|---|---|---|---|
| Disabled text, unselected | flat #969696 | flat #969696 | flat #969696 | #969696 (COLOR_GRAYTEXT of the Dark palette, 4.66:1) |
| Disabled text on the selected row | #AAAAAA | #B4B4B4 | #AAAAAA | #AAAAAA (COLOR_INACTIVECAPTIONTEXT, 3.66:1 on #264F78) |
| Disabled icon / check / submenu arrow | flat | flat silhouette in text colour | flat (alt.) | silhouette in the text colour |
| Line between menu bar and toolbar | etched #1A1A1A/#464646 | same | same | rebar colour scheme = Dark BTNSHADOW/BTNHIGHLIGHT |
| Image window edge | Dark sunken 3D | - | Dark sunken 3D | outer #1A1A1A/#464646, inner #101010/#3A3A3A |
| Background around the picture | #262626 | #202020 | #262626 | #202020 (panels' background, the maintainer's "towards black") |
| Histogram: light title bar, light strip frame | yes | yes | yes | in scope (rule 11, severity 3) |
| Dialog etched separators: light top line #A0A0A0 | yes | - | yes | in scope (severity 2) |
| Settings sheet frame / tabs / buttons light | yes | yes | - | in scope (severity 4) - verified below |
| Popup border against the panels (low contrast) | - | M4 sev 1 | - | not changed (the core's frame, all menus; a matter of taste) |
| Legacy 4-bit toolbar icons | - | yes | yes | not changed (427 limit: no Fluent artwork for PictView) |

The sheet frame was checked against capture artefacts: pixel samples of
`captures_before/dlg_settings1_DARK.png` (margins and button row 240, tab row 243, page 45) and of
the reporter's real-desktop screenshot `specs/427-dark-plugin-toolbars/evidence/issue25-pictview-settings-advanced.png`
(margins 240, page 45) agree: real. 049's validation lists the plug-in sheets as "not exercised".
Cause: `CenterCallback` (`src/plugins/pictview/dialogs.cpp`) attaches a winliblt `CWindow`
(`SetWindowLongPtr` subclass) at `PSCB_INITIALIZED`, then the first page's `WM_INITDIALOG` calls
`ThemeSubclassPropSheetFrame` (comctl `SetWindowSubclass`, which hooks on top), then the posted
detach restores the saved procedure - the original sheet procedure - and so unhooks comctl's
subclass chain (its header stays, later `SetWindowSubclass` calls see it and do not re-hook). The
same helper is copied in File Comparator (`dialogs4.cpp`), FTP (`dialogs1.cpp`) and the two sample
plug-ins.

## Baseline (T001) - the full before run

`probe/result_before.txt` / `result_before_rows.txt` (third run at `c144d697`'s build; the second one
caught half-open popups in PictView's bar - the probe now waits until a popup is larger than 30x20
and its size is stable). Registry restored and identical. 24 FAIL rows, all Dark:

- `MENU-core1..5, core7`, `MENU-pv1, pv2`, `MENU-pv_pages`, `MENU-pv_context`: lowest 1.46
  (`#464646` on `#2D2D2D`); `PV-PAGES`: disabled rows 1.46, the selected first row 1.63
  (`#2B2D2D` on `#264F78`); enabled rows of View 8.50 (lowest; others 12.08).
- `PV-LINE` 2655 light px; `PV-BACK` `#ABABAB`.
- `PV-CAPTION-histogram` `#F3F3F3` (the other dialogs' title bars `#202020`).
- `PV-SEP-info / capture / settings4 / settings5`: `#A0A0A0` lines. Diagnostics: each separator is
  2 px high with **client height 0** and ex-style `0x20004` (`WS_EX_STATICEDGE`, which the system
  gives an etched static) - the whole line is the non-client edge, drawn with the light 3D colours;
  the core's etched-line subclass (044) repaints only the client area.
- `PV-SHEET-settings0..5`: 16211 light px `#F0F0F0` in the frame, tab strip `#F3F3F3`.
- Default: disabled rows 2.29 (`#A0A0A0` on `#F0F0F0`), the reference for `DEFAULT-SAME`.

## Analyze

Run 1: HIGH E1 - nothing tested a live theme switch (FR-008); fixed by T019 (probe part `Run-Live`:
start in Default with PictView and the Histogram, command 2944 to Dark, rows `LIVE-PV-*` and the
Histogram's caption; 2943 back, the viewer compared with a viewer opened in Default). LOW U1 (a
placeholder in the plan) fixed; LOW E2 (user-set background kept) covered by code review - the
rule only rewrites a value with `SCF_DEFAULT`. Run 2: no CRITICAL / HIGH.

## Implementation

- `src/common/themes_menu.h` (new): `ThemeMenuDisabledIsFlat(dark)`, `ThemeMenuDisabledInkIndex(selected)`
  -> `COLOR_GRAYTEXT` / `COLOR_INACTIVECAPTIONTEXT`. `saltests` `TestDarkMenuDisabledLook511`.
- `src/menu.h`, `src/menu3.cpp`: `CMenuSharedResources::DisabledFlat` / `DisabledInkIndex` /
  `DisabledSelInkIndex` set in `Create`; Dark draws disabled text once in the ink (selected row: the
  selected ink), icons (`DrawCheckBitmap` mono path, `DrawCheckImage`), `MENU_TYPE_BITMAP` items and
  the submenu arrow without the +1 px highlight copy, with `ThemeSysColorBrush(ink)`. Default runs
  the old code unchanged. The 32-bit alpha icon path (AlphaBlend at 128) is unchanged in both.
- `src/themes.cpp`: (a) `ThemeEtchedLineSubclassProc` repaints the non-client static edge of an
  etched static in Dark (`ThemeDrawEdge` `EDGE_SUNKEN` -> 3DDKSHADOW / 3DLIGHT, the dark etched pair);
  (b) `ThemeSubclassPropSheetFrame` subclasses the sheet's `SysTabControl32` child (looked up by
  class, never `PSM_GETTABCONTROL`: the core's tree sheets are no comctl sheets) and paints the tab
  strip in Dark (`ThemePaintSheetTabs`; pages excluded from the clip, off-screen buffer, focus
  rectangle with keyboard cues, prefix hidden when the accelerator cues are).
- `src/plugins/shared/spl_sheetcenter.h` (new): the sheet centring as a comctl subclass that removes
  itself; PictView, File Comparator, FTP, DemoPlug, DemoView use it instead of the `CWindow`
  attach / posted detach (the cause of the light frame; `WM_USER_CFGDLGDETACH` removed from PictView).
- PictView: `CViewerWindow::ApplyRebarColors` (creation, a new toolbar band, every
  `WM_USER_VIEWERCFGCHNG` with reset); `PaintDarkNCEdge` after the default `WM_NCPAINT` of the image
  window (2-px client edge: 3DSHADOW / 3DHILIGHT outer, 3DDKSHADOW / 3DLIGHT inner) and of the
  Histogram graph (1-px static edge); `RebuildColors`: `SCF_DEFAULT` background `RGB(32,32,32)` in
  Dark; Histogram: `ThemeApplyToTopLevel` in `WM_CREATE` and from the viewer on a switch, its
  separator pens made at paint time from `GetThemeSysColor`.

Checks: `.\build.cmd` BUILD SUCCEEDED (one pre-existing warning `zip.cpp(6177)` C4244, not this
feature's); `saltests`: 660443 checks, 0 failed; `python tools/check_encoding.py --strict`: TOTAL 0.

## After run 1 (T016, T019)

`probe/result_after.txt` / `result_after_rows.txt`, captures `probe/captures_after/`; registry restored
and identical. Dark, every row PASS: `MENU-*` lowest 4.66 (`#969696` on `#2D2D2D`; enabled 12.08);
`MENU-pv_pages` selected disabled row 3.66 (`#AAAAAA` on `#264F78`); `PV-PAGES` disabled 4.66 <= 0.75 x
8.50; `PV-LINE` 0 (was 2655); `PV-EDGE` 0; `PV-BACK` `#202020` (was `#ABABAB`); `PV-CAPTION-histogram`
`#202020` (was `#F3F3F3`); `PV-SEP-*` 0 (were 255-362); `PV-SHEET-settings0..5` frame 0 light px (was
16211), tab strip `#2D2D2D` (was `#F3F3F3`). Live switch: `LIVE-PV-LINE` 0, `LIVE-PV-EDGE` 0,
`LIVE-PV-BACK` `#202020`, `PV-CAPTION-live-histogram` `#202020`, `LIVE-BACK-TO-DEFAULT` 0 px.
Default: `DEFAULT-SAME` 0 px for 33 of 34 captures (all menus but one, the PictView window, all
dialogs). `ROWS: 1 FAIL`: `core2_DEFAULT.png` 724 px - the **before** capture was taken while the
popup still painted its last items (the arrow of *New* and the item *Exit* missing; the before Dark
capture of the same popup also has one text row fewer, 21 vs 22). Not a regression: the Default path
of `menu3.cpp` is the unchanged code (`DisabledFlat` FALSE). The probe now takes a popup capture only
when two captures 60 ms apart are equal (`Stable-Capture`).

## Verification round 1 (maintainer decision 4, T017)

Two independent agents (A, B) checked `probe/captures_after/` against the spec, each by its own pixel
measurements. Verdict of both: **not clean**.

- **F1 (severity 7, both agents)**: `dlg_settings0_DARK.png` has no tab strip at all - the strip area is
  one colour `#2D2D2D`; the `PV-SHEET` row passed on the colour alone (a negative control that did not
  fail). Changes: (a) the tab paint no longer excludes every visible sibling from its clip (the page
  was not in place on the first paint) - only the tab's display area (`TabCtrl_AdjustRect`) is left
  out; (b) `PV-SHEET` now needs tab labels (light pixels >= 40) and an outline (pixels differing from
  the strip colour >= 200). Run `after2` (`probe/result_after2.txt`): pages 0-3 and 5 PASS (labels
  183-208, other 4718-5474); **page 4 FAIL**, the whole tab control (strip and body frame) unpainted,
  the page itself painted. The blank capture moved from page 0 (run 1) to page 4 (run 2); the Default
  captures of the same sheet vary between runs as well (`dlg_settings2_DEFAULT` / `5`: 112951 px,
  whole pages unpainted in the before run, the system's own drawing) - pointing at the capture
  (`PrintWindow` 300 ms after a repaint, no stable check). (c) The probe now captures dialogs with
  `Stable-Capture`, takes a sheet page again (repaint + stable capture, up to 3 times) when its strip
  is blank and counts the blank captures in the row, in both themes; page index 5 (an invalid index
  that repeated page 4) is dropped.
- **Disabled radio buttons (agent B, severity 4, pre-existing, core-wide)**: Dark strips radio
  buttons to classic drawing (049); a disabled one's label is etched with the real system colours
  (`#FFFFFF` + `#A0A0A0`) and is brighter than the enabled labels - "Virtual screen" in
  `dlg_capture_DARK.png`. Same defect class as the item (disabled text unreadable / misleading in
  Dark, decision 2: fix at the source) -> fixed here (stop-rules rule 11, severity <= 5):
  `ThemeRadioGlyphSubclassProc` renders into a 32-bit DIB and, for a disabled button, remaps the two
  etch colours (`ThemeDisabledEtchRemap`, `src/common/themes_menu.h`: highlight -> face, shadow ->
  `#969696`); `saltests` `TestDarkDisabledRadioLabel511`; probe row `PV-DISRADIO-*`.
- **Contract wording (A F2, B F3, severity 1-2)**: on a selected disabled row the icon stays
  `#969696` (the icon cell is not part of the selection) and a disabled 32-bit bitmap keeps the
  half-opacity drawing - `contracts/dark-look.md` now says so (the code is right).
- **Not covered by a capture (B F2)**: a disabled checked item and a selected disabled item with a
  submenu arrow - covered by code reading (`DrawCheckBitmap` / `DrawCheckImage` and the arrow branch
  use the same ink as the text); the Default "Keyboard & Mouse" page had no usable before capture.
- **Pre-existing, outside the scope, to the Inbox (severity 1-2)**: *Multipage Images* without a
  submenu arrow (both themes, before 511), group box frames at about 1.3:1 in Dark, a white focus
  frame of the Zoom combo box, sheet buttons in the Windows language, "Compression: No error." in
  Image Properties.
- `core2_DEFAULT` 724 px (`DEFAULT-SAME`, both after runs): both agents confirmed the **before**
  capture is the half-painted one; nothing else in Default changed (every menu, the PictView window,
  the dialogs 0 px).

Checks after the changes: `.\build.cmd` BUILD SUCCEEDED; `saltests` 660455 checks, 0 failed.

## Probe runs after3 / after4

- `after3` (`probe/result_after3.txt`, build with the radio remap): every Dark row PASS - the sheet
  pages 0-4 with no blank capture (labels 183-208), `PV-DISRADIO-capture` 0 etched pixels / 443 flat.
  `ROWS: 1 FAIL` = `DEFAULT-SAME dlg_settings5_DEFAULT.png: missing` - the dropped invalid page index
  (the probe now skips that comparison). Default: `core2` 0 px this time (the before capture and
  this one both half-painted - see below); `dlg_settings0/1/3` 13578 px, all in the title bar rows
  0-30 (`#F3F3F3` vs `#F7F0F9`: active / inactive caption tint), client 0 px.
- `after4` (`probe/result_after4.txt`, build with the hot key and separator fixes below): every Dark
  row PASS, `PV-HOTKEY-capture` 215 text pixels (was 0), separators 2 rows; `ROWS: 1 FAIL` =
  `core2_DEFAULT` 724 px against the half-painted before capture.

## Verification round 2 (maintainer decision 4, T017)

Two fresh agents (C: the captures against the spec; D: the code against the captures), on
`captures_after3`. Verdict of both: **CLEAN** - every promise measured kept, Default unchanged apart
from capture artefacts, no GDI leak, the round-1 findings gone. Their findings, all severity 1-4:

- **D: the hot key field of Screen Capture is blank in Dark (severity 4, pre-existing)**:
  `msctls_hotkey32` paints nothing for `WM_PRINTCLIENT`, which `ThemeGrayscaleRemapSubclassProc`
  (049) uses to render it before the remap. Fixed here (rule 11): the hot key class is rendered with
  `WM_PAINT` and the memory DC as `wParam`. Probe row `PV-HOTKEY-capture`: 0 -> 215 text pixels.
- **D: a Dark etched separator 3 rows tall (severity 2)**: the client repaint (044) drew its 2-px line
  from the client origin of a static with no client area (`CS_PARENTDC`), over the non-client edge
  and one row below the window. Fixed: no client paint when the client area is empty.
- **C / D: evidence gaps** - File Comparator's and FTP's sheets never captured (FR-013), the panels'
  context menus and an own-drawn plug-in menu never captured (decision 2): closed by the probe
  sections below (review round 1, same findings).
- **C: some popups captured before their last rows are painted** (`pv1` *Recent Directories*,
  `core2` *New* / *Exit*), in every run before and after: a capture artefact of the hidden desktop;
  `core2_DEFAULT` compares two half-painted images in some runs. Handled by the before2 baseline
  below.
- **D: severity 1** - the tab paint's 6-px icon inset and 2-px selected-tab growth are not DPI
  scaled (Inbox item); `ApplyRebarColors(TRUE)` sets `CLR_DEFAULT` on every configuration change in
  Default, which is what an untouched rebar has (comment corrected, no behaviour change).
- **Pre-existing, outside the scope**: a white top row of the default push button in Dark (the
  system's dark button style, not program code - not recorded); "Compression: No error.", sheet
  buttons in the Windows language, the Zoom combo focus frame (Inbox items of round 1).

## Review round 1 (step 7)

- **M1 (MUST)**: decision 2 asks for the disabled colour measured with screenshots *across the
  program* (the core's menus, the panels' context menus, every plug-in's menus); the probe covered
  the core's main menus and PictView only, and the spec claimed Markdown Viewer / Code Viewer / Git
  Client "measured" while they were only read in the code. Done: probe section `Run-Across` - the
  panel's file context menu and empty-area context menu (both the core's shared popup menu with the
  shell's items; the empty-area menu has disabled rows: 1.46 -> 4.66 in Dark) and Code Viewer's
  File / Edit / View menus (system popups owner-drawn by the plug-in, 037: readable before and
  after, not changed). Git Client's and Markdown Viewer's menus are drawn by the same kind of
  owner-draw code as Code Viewer's and are covered by code reading - recorded as such in the spec.
  The spec's claims corrected.
- **S1 (SHOULD)**: File Comparator's and FTP's sheets (centring rewritten, the core's tab paint) never
  captured. Done: probe section `Run-PluginSheets` - each opened from the Plugins Manager, every page
  measured like PictView's, `SHEET-CENTRED-*` (centre against the owner, <= 2 px). FTP: 8 pages in
  one tab row (English). Two capture traps met and handled in the probe: (a) a whole-window
  capture of some FTP pages shows the tab control unpainted three times running, while a capture of
  the tab control alone, taken right after, holds the painted strip (labels, outline) - a capture
  artefact, the row says so; (b) in Dark, repainting or capturing File Comparator's *Colors* page
  blocks the probe (the program stays idle and responding) - recorded NOT DRIVEN after a 15 s
  limit, owed to a person. Before that limit existed it stopped two full runs (the registry was
  restored by hand from the probe's backup both times, hash identical).
- **S2**: the fix-log did not record after3 and the probe failed on the dropped page 5 - both done.
- **N2**: the rebar reset in Default - see D above. **N4** (disabled group boxes etched): not so - the
  core's `ThemeGroupBoxSubclassProc` already draws a disabled group label in `COLOR_GRAYTEXT`.

## Probe runs before2 / after5 / after6 / after7

- **before2** (the old build, HEAD0 `c144d697`, built in the worktree `%TEMP%\tc511_before_wt` with
  `build.cmd` - no runtime data, so its menus show the Classic fallback icons): every Dark defect of
  the item shown again, now also across the program - core menus 1.46:1, the panels' empty-area
  context menu 1.46:1, `PV-LINE` / `PV-EDGE` light pixels, `PV-BACK` `#ABABAB`, the FTP and File
  Comparator sheets with a light frame (22132 / 16688 light px) and a light tab strip (`#F3F3F3` /
  `#F0F0F0`), the etched separators light (908 px on FTP page 1), the hot key field blank.
  `ROWS: 41 FAIL` (Dark), the Default rows INFO.
- **File Comparator's *Colors* page** blocks a synchronous repaint in Dark **in the old build too**
  (`result_before2.txt`, `PV-SHEET-filecomp1/2` NOT DRIVEN) - not caused by 511. After it the
  program no longer served the probe, so the first before2 / after5 pair lost every later Dark row
  (PictView). The probe now runs the plug-in sheets last (in `Run-Theme`'s `finally`) and a failure
  in one theme no longer stops the other. Inbox item
  `file-comparator-settings-the-colors-page-blocks-a-repaint-in` (severity 6, measure:511) and a
  line of the release checklist.
- **after5** (new build): every Dark row PASS except `PV-SHEET-ftp4` (the whole-window capture
  missed the strip 3 times and the composed capture of the tab control alone did too, while its
  print-path capture held the dark strip with labels - the fallback now accepts either) and the
  two File Comparator pages NOT DRIVEN. Its Default theme did not run: `Guard-Mine` found another
  `tandemcommander.exe` (pid 34032, not the probe's) between the themes; the after6 quick run met
  another one (pid 6780) at its start. Neither was running a minute later and none was seen in a
  60 s watch before after7. `Guard-Mine` now logs the path, start time and parent of such a process.
  The registry was restored and identical after both runs.
- **after6** (`-Only dlg`, the hot key fix of review round 2 below): Dark did not run (the guard
  above); Default `PV-HOTKEY` INFO.
- **after7** (the full run, final build): **every Dark row PASS** except the two File Comparator
  pages NOT DRIVEN (pre-existing, above). `PV-HOTKEY-capture` PASS: field `#383838`, 55 text pixels,
  0 pixels darker than the field. Panels' empty-area context menu 4.66:1, View > Pages 4.66:1,
  `PV-BACK` `#202020`, `PV-LINE` / `PV-EDGE` 0 light px, every PictView / FTP / File Comparator
  page 0 light frame pixels. `ROWS: 14 FAIL` - all `DEFAULT-SAME` against before2, explained:
  - before2's icons are the Classic fallback (the worktree build has no Fluent files) - the icon
    column x 5..21 differs in every core menu;
  - several before captures were taken before the popup finished painting (rows or submenu arrows
    missing: `core2`, `core6`, `pv1`, the arrow of *Advanced* / *Multipage Images*; `core5` and
    `panel_bgcontext` differ in size);
  - `core3` differs in the *Paste (Change Directory)* row: the clipboard held a path in after7;
  - `pv_context` / `pv_window_whole` / `cv_window`: captured mid-paint or with other content.
  Compared with the first before run (`captures_before`, the same Fluent icons), every row painted
  in both captures is identical pixel for pixel: the differences are only the submenu arrows
  (16 px each), the clipboard row and the half-painted before captures (band analysis in this
  session). Default is unchanged.
- The Inbox item `pictview-multipage-images-in-the-view-menu-shows-no-submenu` (added in
  verification round 1) was a capture artefact of the same kind. With stable captures,
  *Multipage Images*, *Recent Files* and *Recent Directories* show their arrows in both themes
  (`captures_after7/pv3_DEFAULT.png`, `pv_view_DARK.png`, `pv1_*`). Removed as not reproduced.

## Review round 2 (step 7)

Independent refute-first agent (no GUI probe while the run's probes ran; saltests in its own
worktree: 660429 checks, 0 failed). Not clean:
- **M1 (MUST)**: the hot key fix of c49af57b drew black text on a white box inside the dark field
  (`captures_after4/dlg_capture_DARK.png`: `#FFFFFF` x159 + black glyphs), and `PV-HOTKEY` passed
  on the white pixels. Cause: `msctls_hotkey32` given a memory DC as `WM_PAINT`'s wParam still
  drew its text on the screen. Fixed: `ThemePaintDarkHotKey` (`src/themes.cpp`) lets the control
  paint itself as usual (its own `BeginPaint`) on a white-filled, fully invalidated field. It then
  reads the client area back from the window DC, remaps it like the other remapped controls
  (`ThemeRemapGrayscaleField`, shared now) and puts it back. The caret is hidden meanwhile. Focus,
  key, enable and `HKM_SETHOTKEY` messages repaint the field in Dark. The probe row is stricter: the
  field's most frequent colour must be dark, >= 15 light pixels, and **no pixel darker than the
  field**. Negative control: the after4 and after5 captures give 18 darker pixels -> FAIL; after7
  PASS (0 darker, 55 text px).
- **S1**: decision 4 - the work after verification round 2 (hot key, separator NC paint, the
  across / sheet captures) had no independent verification. Verification round 3 runs on the after7
  captures (below).
- **S2**: File Comparator's *Colors* page block not in the backlog - Inbox item and release
  checklist line (above).
- **S3**: *Expected* says the Classic icon set is unchanged; the probe ran only Fluent 2. The probe
  has `-IconSet`; run `after7classic` (`-Only core -IconSet 1`) below. Reading: 511 changes no
  icon artwork; in Dark a disabled row's icon is drawn flat grey whatever the set.
- **N1**: Code Viewer's menus have no disabled row - the spec says Git Client / Markdown Viewer /
  Code Viewer disabled ink is covered by code reading. **N2**: the fix-log wording of the separator
  edge - `ThemeEtchedLineSubclassProc` draws `EDGE_SUNKEN` with the Dark 3D colours. **N3**: the
  icon on a selected disabled row ~2.9:1, as the contract says. **N4**: `RGB(32,32,32)` is the
  chosen PictView background (decision 3), not read from the panel colour - the comment is
  corrected.

## The Classic icon set (review round 2, S3)

- `after7classic` (new build, `-Only core -IconSet 1`): every Dark core menu PASS (disabled rows
  4.66:1), `ROWS: 0 FAIL`.
- The first comparison against before2 differed in every disabled icon. The cause was the old
  build's output folder: the worktree build (`build.cmd`, not `full`) has no `iconsets` /
  `toolbars`, so it draws fallback icons. The two folders were copied from the new build into the
  old build's output (data only; 511 changes no icon file) and the old build was run again:
  `before3classic` (Classic) and `before3` (Fluent 2), both `-Only core`.
- Default, old against new with the same data:
  - Classic: `core2`, `core4`, `core6`, `core7`, `core8` identical; `core1` / `core3` differ only
    by a submenu arrow (16 px, capture timing);
  - Fluent 2: the same, plus `core3`'s clipboard row and `core6` half-painted in before3;
  - `core5` (Plugins) differs in width in both sets: the old configuration lists the plug-ins
    under their cached Czech names - content, not drawing.
- The Default theme and the Classic icon set are unchanged. In Dark, a disabled row's icon is
  drawn as a flat grey silhouette whatever the set: the drawing changed, not the artwork.

## Checks after review round 2

- `build.cmd`: BUILD SUCCEEDED.
- saltests: 660455 checks, 0 failed.
- `check_encoding --strict`: TOTAL 0.
- `BL check`: TOTAL 0.

## Verification round 3 (maintainer decision 4, on the after7 captures)

An independent agent judged every before / after pair from the captures, read-only. Verdict:
NOT CLEAN, one defect. Everything else is clean (disabled rows 4.66:1 everywhere, flat icons and
arrows in Fluent 2 and Classic, the selected disabled row `#AAAAAA` on `#264F78`, PictView's
chrome / edge / `#202020` background, the live switch, every dialog and sheet dark and readable,
tabs aligned). It diffed every Default pair: identical, or different for a reason it checked
itself.
- **F1 (severity 5, new in 511, fixed)**: the hot key text was drawn in coloured ClearType fringes
  (`#FFDB90`, `#3A3A90`, `#000066`, `#B6FFFF` ...). `ThemeRemapGrayscaleField` keeps every pixel
  with chroma > 64 for the date picker's blue selection, so the fringes stayed as on white, now on
  the dark field. Now `ThemeRemapGrayscaleField(px, count, keepChromatic)`: the date picker keeps
  its colours (TRUE, as since 049); the hot key control, which has no colour of its own, remaps
  every pixel by its brightness (FALSE). The `PV-HOTKEY` row now also counts a pixel darker than
  the field by luminance or with chroma > 40. Negative control: the after7 capture gives 72 such
  pixels -> FAIL.
- **F2 (2)**: `captures_after7/pv_context_*` are half-painted (capture timing). The full context
  menu with its disabled rows flat `#969696` is in `captures_after5/pv_context_DARK.png` (that
  build differs only in the hot key code).
- **F3 (1)**: keyboard cues (focus rectangle, access-key underlines) differ between runs: UI state
  at capture time, not 511.
- **F4 (1)**: some disabled icons become solid silhouettes (*Properties*): the flat-silhouette rule
  of the contract. They were as shapeless, and darker, before.

## Review round 3 (step 7)

An independent refute-first agent ran 4 probe runs of its own copy on the hidden desktop
(`-Only dlg`, the registry restored identical, nothing written into the repository) and
saltests (660455 / 0).
- **M1 (MUST)**: the ClearType fringes of the hot key text survive the remap. It is the same
  defect as verification round 3's F1 and was already being fixed in the working tree:
  `keepChromatic`, with the probe counting coloured pixels.
- **S1 (SHOULD)**: under CPU load (saltests running beside it), `PrintWindow(PW_RENDERFULLCONTENT)`
  of the Screen Capture dialog showed the hot key field white with black text, and the controls
  after it in tab order were missing, 3 times out of 3. Reading the window DC directly at the
  same moments gave the dark field. So what the user sees is right, but a capture of that one
  window, by the probe or by a screenshot tool, can be wrong. Done:
  - the `PrintWindow` row is now INFO (`PV-HOTKEYPW-*`);
  - the deciding rows read the dialog's own surface (BitBlt from its window DC, `HkSurf511`).
- **S2 (SHOULD)**: only the first state was checked. Done: `Hot-Key-States` checks seven states,
  each on the surface: idle, `HKM_SETHOTKEY` Ctrl+Shift+Q, a partial repaint, focus with the caret,
  a key, disabled, enabled again. It then checks the program's idle CPU and its GDI objects. This
  follows the reviewer's `Hot-Key-Dynamic`.
- **NOTE**: a disabled field keeps the field colour, with the text in a mid grey. Default shows
  the button face, so this is cosmetic, and the field reads as disabled (`hotkey_disabled_DARK.png`).
  The white fill before the native paint showed no flicker in any stable state. GDI 706 -> 704
  after about 3,800 repaints. The caret is hidden and shown in pairs. The feature 049 comment
  that had come to sit above `ThemeRemapGrayscaleField` is moved back above the subclass
  procedure.

**after8** (`-Only dlg`, final build):
- Dark: `ROWS: 0 FAIL`. `PV-HOTKEY-idle/set/partial/focus/key/disabled/enabled` all PASS: field
  `#383838`, 0 pixels darker than the field or coloured; text pixels 45 / 155 / 155 / 155 / 16 /
  33 / 16.
- `PV-HOTKEY-IDLE` PASS: 0 ms CPU in 3 s, GDI 706 -> 704.
- Negative control: the same judgement on `captures_after7/dlg_capture_DARK.png`, the build before
  this fix, finds 72 coloured or darker pixels -> FAIL.
- Checked by eye at 3x: light grey "Ctrl + Shift + Q" on the dark field, no fringes.

Checks: `build.cmd` BUILD SUCCEEDED, saltests 660455 / 0, `check_encoding --strict` TOTAL 0,
`BL check` TOTAL 0.

## Verification round 4 (maintainer decision 4, on the after8 captures)

An independent agent, read-only, checked the hot key states (crops at 6x) and the rest of after8
against after7. Verdict: **CLEAN**.
- In every enabled state the hot key field is `#383838` with `#F0F0F0` text and 0 coloured pixels.
  The defective after4 (white box) and after7 (fringes) captures are confirmed.
- Disabled text `#A1A1A1`, about 4.5:1.
- Nothing regressed. The after8 / after7 differences are keyboard cues, capture timing (half-painted
  popups, late submenu arrows), the Histogram's channel selection and title-bar activity.
- Two cosmetic findings, new in 511: F1 (2), a slightly lighter box `#434343` behind the disabled
  text; F2 (3), a disabled hot key field keeps the enabled field colour. Both go into the Inbox item
  `dark-theme-a-disabled-hot-key-field-keeps-the-enabled-field` (severity 3, review:511): a round
  with only severity 1-3 findings closes.

## Review round 4 (step 7)

An independent refute-first agent found **no MUST**. Round 3's fixes hold. The date picker behaves
exactly as before 511: `ThemeRemapGrayscaleField(..., TRUE)` is the old loop with the chroma check
behind `keepChromatic`; the new message cases `break` for it; `HKM_SETHOTKEY` (0x401) does not
collide with its messages. It ran its own probe copy with an added `-Only keys` section for the
**core's** hot key field (`IDC_PLUGINKEY`, Plugins Manager > FTP > Keyboard Shortcuts, which the
511 paint also changes). Dark: all seven states PASS, field `#383838`, 0 coloured or darker pixels,
idle CPU 0 ms, GDI 701 -> 697. Default native. Registry identical. Files in
`%TEMP%\rev4_511\`, nothing in the repository.

The round had only severity 1-3 findings. Rule: no more fixing, Inbox them and close:
- **S1**: the pixel rule `ThemeRemapGrayscaleField` has no saltests checks -> Inbox item
  `dark-remap-of-date-picker-and-hot-key-pixels-has-no-saltests` (tech-debt, 2).
- **S2**: no Dark capture of a date picker; the core's hot key field is measured only by the
  reviewer's run (above). Recorded; the date-picker capture is in the same Inbox item.
- **N1**: a possible one-frame white flash while typing into the hot key field (the field is painted
  white natively before the remap). A probe cannot see it, so it was added to the hot key line of
  the release checklist.
- **N2**: spec FR-003 now says a 32-bit alpha bitmap keeps its half-opacity drawing, as the contract
  does.
- **N3** (a 2-px client edge on an etched static would keep a light inner ring): no such static in
  the tree. **N4**: further checks, no finding.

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

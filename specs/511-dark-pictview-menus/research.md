# Research - 511-dark-pictview-menus

## R1. Where the unreadable disabled colour comes from

- **Decision**: one source - `CMenuPopup` (`src/menu3.cpp`), the core's shared popup menu that
  serves the core's menus, panel context menus and every plug-in using `SalamanderGUI` menus. Fix it
  there, in Dark only.
- **Rationale**: measured at `c144d697`: 1.46:1 in 6 of 8 main menus and in PictView's menus, the
  colours `CMenuSharedResources::HilightColor` / `GrayTextColor` (3DHILIGHT 70 / 3DSHADOW 26 of the
  Dark palette). Plug-ins with their own dark menus (Markdown Viewer, Code Viewer, Git Client)
  already use `COLOR_GRAYTEXT`; native menus are system-light.
- **Alternatives**: change the palette's 3D colours (rejected: separators, frames and every etched
  edge of the program use them); change `HMenuHilightBrush` / `HMenuGrayTextBrush` (rejected: also
  the popup frame and separators).

## R2. The Dark disabled look

- **Decision**: flat, `COLOR_GRAYTEXT` (150 = `#969696`, 4.66:1 on the 45 menu, enabled 12.08 ->
  ratio 0.39); selected row `COLOR_INACTIVECAPTIONTEXT` (170 = `#AAAAAA`, 3.66:1 on `#264F78`); icons,
  check marks, bitmap items and the arrow as a silhouette in the same colour (one mask blit with the
  colour's brush, no +1 px highlight copy). Default keeps the etched code unchanged.
- **Rationale**: UI review (3 agents) consolidated; the same colour as the plug-ins' own dark menus.
- **Alternatives**: `#B4B4B4` for the selected row (agent B) - brighter than needed, closer to
  enabled text; keep etched with lighter colours - still a double image.

## R3. PictView's light line and edges

- **Decision**: rebar - `RB_SETBKCOLOR` BTNFACE, `RB_SETTEXTCOLOR` BTNTEXT, `RB_SETCOLORSCHEME`
  BTNHIGHLIGHT / BTNSHADOW, `RBBIM_COLORS` per band (427's `ApplyRebarColors`, back to
  `CLR_DEFAULT` on a switch to Default); image window - after the default `WM_NCPAINT`, in Dark
  repaint the 2-px client edge with the Dark 3D colours (outer 3DSHADOW / 3DHILIGHT, inner
  3DDKSHADOW / 3DLIGHT), the Histogram graph's 1-px static edge with BTNSHADOW / BTNHIGHLIGHT.
- **Rationale**: the rebar is unthemed (visual styles disabled on purpose); the system draws the
  client edge with `GetSysColor`. Measured: 2655 light px, `#A0A0A0` / `#FFFFFF`.
- **Alternatives**: remove `WS_EX_CLIENTEDGE` or `RBS_BANDBORDERS` in Dark (rejected: CLAUDE.md
  418 - never hide chrome in Dark, it moves the layout).

## R4. Background around the picture

- **Decision**: `RebuildColors` sets the `SCF_DEFAULT` `vceBackground` to `RGB(32,32,32)` while
  `SalamanderGeneral->IsDarkThemeActive()`, else `GetSysColor(COLOR_APPWORKSPACE)`; it already runs
  on `PLUGINEVENT_COLORSCHANGED` and the renderer rebuilds its brush on `WM_USER_VIEWERCFGCHNG`.
- **Rationale**: maintainer decision 3 ("towards black"), the panels' background; user-set colours
  carry no `SCF_DEFAULT` and stay.
- **Alternatives**: the panel colour via `GetCurrentColor(SALCOL_ITEM_BK_NORMAL)` (rejected: a
  user's custom panel colour would leak into the viewer); `#262626` (agents A, C) - lighter than the
  maintainer's "towards black".

## R5. The light settings sheet

- **Decision**: the centring helper becomes a comctl subclass (`SetWindowSubclass`) that removes
  itself after centring / at `WM_NCDESTROY` (`src/plugins/shared/spl_sheetcenter.h`), used by
  PictView, File Comparator, FTP and the samples; the core's `ThemeSubclassPropSheetFrame` also
  subclasses the sheet's tab control and paints it in Dark (fill BTNFACE, selected tab BTNFACE
  merging with the page, other tabs APPWORKSPACE, outline BTNHIGHLIGHT, text BTNTEXT / selected,
  INACTIVECAPTIONTEXT / others, focus rectangle with keyboard cues).
- **Rationale**: measured: frame 240 in the probe and in the reporter's real screenshot (GitHub
  #25). Cause: winliblt's `AttachToWindow` / `DetachWindow` restore an old `GWLP_WNDPROC` and drop
  comctl's subclass chain installed in between (the core's Dark frame subclass). 049 validated
  only the core's tree sheet; plug-in sheets were "not exercised". The tab strip is light even
  with the frame fixed (the system draws tabs with the light visual style; `DarkMode_Explorer` has
  no dark tab part).
- **Alternatives**: fix in winliblt `DetachWindow` (rejected: cannot unhook a procedure that is no
  longer on top without leaving a dangling pointer); re-call `ThemeSubclassPropSheetFrame` after
  detach (rejected: comctl keeps its header prop and does not re-hook).

## R6. Dialog separators

- **Decision**: verified in the after run; the core's `ThemeEtchedLineSubclassProc` already
  repaints `SS_ETCHED*` statics in Dark - if a light line remains, its cause is found and fixed
  (severity 2, rule 11), else the finding is recorded as not reproduced.

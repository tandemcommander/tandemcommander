# Reviewer report R-B - feature 512, Dark theme (before captures)

Material: `probe/captures_before/` (345 Dark + 346 Default captures, `index.tsv`), the measured rows in
`fix-log.md` *Material*, palette `src/common/themes_palette.h`, the maintainer's two screenshots.
Method: contact sheets of every Dark capture (core menus, viewer menus, native menus, viewer windows,
all 30 Configuration pages, 16 core dialogs, Find, plug-in configuration dialogs and sheets, plug-in
dialogs, panels), then full-size crops of every suspicious region, compared with the Default capture of
the same id. Colours are sampled with PIL from the PNGs; contrast is WCAG 2.x. All captures are at
96 DPI.

Program-drawn vs Windows-drawn: every finding says which. "Program" = drawn by the core's or a
plug-in's own code (owner-draw, custom draw, `WM_CTLCOLOR*` brushes, the theme hooks in
`src/themes.cpp`); "Windows" = drawn by comctl32/uxtheme/user32 with the system theme because the
program does not override it (the fix is then to override or opt the window into dark mode).

Capture artefacts deliberately NOT reported: plain (PrintWindow) captures of native owner-drawn
popups of Code View / MD View / Git Client (only `-surface` / `-wmprint` were judged);
`core-menu-files-new` and `core-menu-files-new-parent` are 1x1 px (not captured);
`core-dlg-usermenu` page body is blank; `gitclient-config-{0,2,4,6}-*` show only the tab strip (the
probe did not switch pages - the odd pages all show *General*); `core-config-viewers-and-editors`
is only a hint text; File Comparator configuration pages 1-2 are NOT DRIVEN in Dark (repaint block
of the next item - noted, not analysed). Disk Map's `StretchBlt` / `WM_PAINT` overlay text is in
both themes (debug build), not a Dark matter. Title-bar tint differences between dialogs come from
active vs inactive windows on the hidden desktop, not from the theme.

---

### B-01 Configuration > Confirmations: the tree's checkboxes are one solid black bar
- Where: Configuration > Confirmations, the "Confirm on / Show message" tree (state-image checkbox
  column); captures: `core-config-confirmations__dark.png` (Default control
  `core-config-confirmations__default.png`).
- What: the 16-px checkbox column left of every item is painted as one continuous black strip from the
  first child row to the last (x 264-279, y 90-297 of the capture). No box, no tick: the user cannot see
  which confirmations (e.g. *File or directory delete*) are on or off. In Default the same column shows
  normal checked / unchecked boxes.
- Measured: strip `#000000` on the tree background `#383838`; 0 pixels of any other colour inside the
  strip. (Program-drawn tree with a state image list - the mask / background of the state images is
  wrong in Dark.)
- Why wrong: the control's state is invisible; the setting guards data (delete / overwrite
  confirmations). Light/dark is not the issue - the information is gone.
  Caveat: captured by PrintWindow; the list-view checkboxes of *Hot Paths* in the same capture
  method render fine, so I take it as real, but a screen check should confirm.
- Severity: 5
- Proposal: state images drawn like every other Dark checkbox (see B-04): box fill `COLOR_WINDOW`
  #383838, border `COLOR_GRAYTEXT` #969696, checked = fill `COLOR_HIGHLIGHT` #264F78 + tick
  `COLOR_WINDOWTEXT` #F0F0F0; the image list background must be `CLR_NONE` / the tree's
  `COLOR_WINDOW`, never black.

### B-02 Configuration > Change Drive Menu and Drive Bar: drive letters invisible in the "visible drives" strip
- Where: Configuration > Change Drive Menu and Drive Bar, group *Drives*, the custom strip "Select drives
  that should be visible" (and its frame, and the frame of the separator strip below);
  captures: `core-config-change-drive-menu-and-drive-bar__dark.png` (Default:
  `core-config-change-drive-menu-and-drive-bar__default.png` shows "a: b: c: ... z:").
- What: each drive cell is a light box with the letter drawn in the same light colour - 26 blank light
  squares, no letters at all. The strip and the separator strip below have a light 2-px Windows-classic
  frame (outer grey, inner white).
- Measured: cell fill `#F0F0F0`, letter `#F0F0F0` (1.00:1 - invisible), gaps `#383838`; frame outer
  `#828790`, inner `#FFFFFF` (13.8:1 against the face #2D2D2D).
- Why wrong: the control is unusable (one cannot tell which cell is which drive); light boxes and a
  white frame in dark chrome. Program-drawn (custom control) - its "selected" fill is a hard-coded light
  colour while the text follows the Dark text colour.
- Severity: 5
- Proposal: cell selected = `COLOR_HIGHLIGHT` #264F78 with text `COLOR_HIGHLIGHTTEXT` #FFFFFF
  (8.3:1), cell not selected = `COLOR_WINDOW` #383838 with text #F0F0F0; frame = the one Dark field
  frame (B-08).

### B-03 Code View / MD View / Git Client menus: submenu arrows black on the dark popup
- Where: Code View *View* (Color Scheme, Encoding), MD View *View* (Color Scheme, Page Width), Git Client
  *File* (Recent Repositories), *Repository* (Git LFS), *Actions* (Resolve Conflicts, disabled row);
  captures: `codeview-menu-view-surface__dark.png`, `codeview-menu-view-selected-encoding-surface__dark.png`,
  `mdview-menu-view-surface__dark.png`, `mdview-menu-view-selected-color-scheme-surface__dark.png`,
  `gitclient-menu-file-surface__dark.png`, `gitclient-menu-repository-surface__dark.png`,
  `gitclient-menu-actions-surface__dark.png`; maintainer's `codeview_2.png`.
- What: the ▸ arrow of every unselected submenu row is black; only the selected (hot) row shows a white
  arrow. The disabled *Resolve Conflicts* row also gets a black arrow.
- Measured: arrow `#000000` on `#2D2D2D` = 1.52:1 (Default: `#282828` on `#F9F9F9`, 14:1).
- Why wrong: the indicator that a row opens a submenu is practically invisible. Program-drawn
  (the plug-ins' own owner-drawn native menus, shared WinLib code).
- Severity: 4
- Proposal: arrow in the row's text colour - `COLOR_MENUTEXT` #F0F0F0 (12.1:1) on normal rows,
  `COLOR_HIGHLIGHTTEXT` #FFFFFF on the selected row, `COLOR_GRAYTEXT` #969696 on disabled rows
  (same rule as the core's PopupMenuClass, which already draws its arrows light).

### B-04 Checked checkboxes in the Windows accent colour (light cyan) everywhere
- Where: every checkbox of the core and plug-in dialogs - Configuration (16 pages, e.g. General, Panels,
  Appearance, Drives, Colors tri-state boxes), Find, Find > Advanced Options (tri-state), Change
  Attributes (tri-state), Compare Directories, Pack, Plugins Manager, Hot Paths list view, Icon
  Overlays list view, 7-Zip, Checksum, Code View, MD View, SFTP, UnISO, ZIP, Undelete, Renamer, FTP
  sheet, PictView sheet, File Comparator sheet, Git Client options; captures e.g.
  `core-config-general-checkbox-checked__dark.png`, `core-config-general__dark.png`,
  `core-config-colors__dark.png`, `core-dlg-find-advanced__dark.png`, `ftp-config-2-confirmations__dark.png`,
  `gitclient-config-1-page1__dark.png`.
- What: a checked (and indeterminate) box is a filled light-cyan square with a dark tick; unchecked is a
  near-black box with a light grey border. The radio buttons right next to them (B-05) are drawn
  neutral grey/white, so the two "option" controls look like they come from two different programs.
- Measured: checked fill `#60CDFF`, tick ≈ `#000000`-`#1A3C4A`; unchecked fill `#242424`, border
  `#AAAAAA`. `#60CDFF` is not in the Dark palette (palette blue is #264F78 / #66B2FF).
  Windows-drawn (uxtheme `DarkMode_Explorer` button part with the system accent).
- Why wrong: accent colour off the palette; the brightest element of every dialog is the tick box;
  inconsistent with radios, menus and list selections.
- Severity: 3
- Proposal: program-drawn checkbox in palette terms: box 13 px, fill `COLOR_WINDOW` #383838, border
  `COLOR_GRAYTEXT` #969696 (4.7:1 on #2D2D2D); checked = fill `COLOR_HIGHLIGHT` #264F78, border #969696,
  tick `COLOR_WINDOWTEXT` #F0F0F0 (7.5:1 on #264F78); indeterminate = #F0F0F0 bar on #264F78; disabled =
  border `COLOR_BTNHIGHLIGHT` #464646, tick/bar #969696. The same rule for list-view and tree checkboxes
  (B-01).

### B-05 Radio buttons and checkboxes use different rules (consistency)
- Where: any dialog with both, e.g. ZIP configuration (*Confirmations* radios vs *Packing* checkboxes),
  SFTP configuration, PictView sheet *Appearance*, Configuration > Recycle Bin / Internal Viewer;
  captures: `zip-config__dark.png`, `sftp-config__dark.png`, `pictview-config-0-appearance__dark.png`,
  `core-config-internal-viewer__dark.png`.
- What: radios are program-drawn neutral (grey ring, dark fill, white dot); checkboxes are
  Windows-drawn accent (B-04). Unchecked radio fill #383838 vs unchecked checkbox fill #242424, ring
  #969696 vs border #AAAAAA.
- Measured: radio ring `#969696`, fill `#383838`, dot ≈ `#F0F0F0`; checkbox see B-04.
- Why wrong: two looks for the same control family in one dialog.
- Severity: 2
- Proposal: keep the radio (it already matches the palette) and bring the checkbox to it (B-04);
  selected radio may use the same #264F78 fill + #F0F0F0 dot if B-04 takes #264F78 for "checked".

### B-06 Focused edit and editable combo box get a white frame
- Where: every edit and editable combo when focused - Configuration > General (*Compare Directories ...
  up to [2] s*), Copy / Move (target combo), Change Directory, Select / Unselect, Pack, Find (*Named*),
  Calculate Occupied Space (cluster combo), Code View config (*Font*), SFTP config, FTP *Advanced*,
  Renamer config, Registry Editor config, File Comparator *Compare Files*, PictView *Zoom To*;
  captures: `core-config-general-edit-focused-crop__dark.png`, `core-config-general-edit-focused-surface__dark.png`,
  `core-dlg-copy__dark.png`, `core-dlg-find__dark.png`, `core-dlg-occupied__dark.png`,
  `pictview-dlg-zoom-combo-focused__dark.png`, `codeview-config__dark.png`, `sftp-config__dark.png`.
- What: the 1-px frame turns pure white on focus (rest = light grey).
- Measured: rest `#9B9B9B` (4.96:1 on #2D2D2D), focused `#FFFFFF` (13.8:1); field fill `#383838`.
  Default: rest `#838383`, focused accent `#0067C0`. Program-drawn (the Dark field frame in
  `src/themes.cpp`).
- Why wrong: a white rectangle is the brightest line in the dialog - "light frame in dark chrome"; it
  also differs from drop-list combos, which show no focus cue at all (B-09).
- Severity: 3
- Proposal: one field frame rule for edit, editable combo, drop-list combo, list box, list view, tree:
  rest = `COLOR_WINDOWFRAME` #555555, hot = `COLOR_GRAYTEXT` #969696, focused = `COLOR_HOTLIGHT`
  #66B2FF (6.4:1 on #2D2D2D - visible, palette blue, not white, not the system accent). If the
  coordinator prefers no blue at all: focused = #969696 and rest = #555555.

### B-07 Selected row of list boxes and selected text in edits use the system blue #0078D7
- Where: list boxes - Configuration > External Archivers Locations (*External Archivers*), PE Viewer
  configuration (*Visible sections*), FTP sheet *Servers*, FTP / SFTP *Connect* bookmarks; selected text in
  every edit / editable combo (Copy, Move, Find *Named*, Select, SFTP *Connect timeout*, ...);
  captures: `core-config-external-archivers-locations__dark.png`, `peviewer-config__dark.png`,
  `ftp-config-7-servers__dark.png`, `ftp-dlg-connect__dark.png`, `sftp-dlg-connect__dark.png`,
  `core-config-general-edit-focused-crop__dark.png`, `core-dlg-copy__dark.png`.
- What: bright saturated blue selection bar.
- Measured: `#0078D7` with text `#FFFFFF` (4.50:1). Palette selection `COLOR_HIGHLIGHT` is #264F78.
  Windows-drawn (list box / edit use the real system `COLOR_HIGHLIGHT`, not the program's Dark table).
- Why wrong: off-palette accent; panels, menus, Plugins Manager list view, Hot Paths use #264F78.
- Severity: 3
- Proposal: `COLOR_HIGHLIGHT` #264F78 + `COLOR_HIGHLIGHTTEXT` #FFFFFF (8.3:1) for list-box selection
  (owner-draw or `WM_CTLCOLORLISTBOX` + `LBS_OWNERDRAWFIXED`), and the same pair for edit text
  selection (needs an `EM_`/subclass paint override or the hooked `GetSysColor`).

### B-08 List boxes, the Configuration tree and custom lists have a light two-tone Windows-classic frame
- Where: Configuration tree (left of every page), Configuration list boxes (External Archivers, *Viewers*
  / *Alternate Viewers* / *Editors* / *Archives Associations* / *Packers* / *Unpackers* / *User Menu*
  editable lists, Hot Paths and Icon Overlays list views), PE Viewer configuration (both list boxes),
  FTP *Servers*, FTP / SFTP *Connect* bookmark lists, the drive strips of B-02; captures:
  `core-config-general__dark.png`, `core-config-external-archivers-locations__dark.png`,
  `core-config-viewers__dark.png`, `core-config-user-menu__dark.png`, `peviewer-config__dark.png`,
  `ftp-config-7-servers__dark.png`, `sftp-dlg-connect__dark.png`.
- What: frame outer 1 px grey-blue, inner 1 px pure white (the classic sunken client edge), around a dark
  list.
- Measured: outer `#828790`, inner `#FFFFFF` (13.8:1 on #2D2D2D); edits next to them use a single
  `#9B9B9B` line; the Registry Editor search list uses `#A0A0A0`; the main window's command line uses the
  3D pair `#1A1A1A` / `#464646`. Windows-drawn (`WS_EX_CLIENTEDGE` non-client edge, not overridden).
- Why wrong: white line in dark chrome; four different frame looks for "a field" (see *Consistency*).
- Severity: 3
- Proposal: the one field frame of B-06 (rest #555555, focused #66B2FF) painted in `WM_NCPAINT` for
  every control with `WS_EX_CLIENTEDGE` / `WS_BORDER` in Dark.

### B-09 Drop-list combo box: different fill than edits and no focus cue
- Where: Configuration > Panels (*Show names*, *Show sizes*), Main Window, Views, Packers; Pack (*Packer*),
  Unpack (*Unpacker*), 7-Zip config, FTP sheets *Operations 1/2*, Renamer; captures:
  `core-config-panels-combo-rest__dark.png`, `core-config-panels-combo-focused-crop__dark.png`,
  `core-config-panels-combo-rest-surface__dark.png`, `core-dlg-pack__dark.png`, `7zip-config__dark.png`.
- What: the drop-list face is a different grey than edit fields, and focusing it changes nothing
  (no frame change, no focus rectangle), so the keyboard user does not see where the focus is.
- Measured: face `#333333` (edit fields `#383838`, push buttons `#333333`), frame `#9B9B9B` in rest and
  focus; arrow `#ADADAD`/`#717171`. Program-drawn Dark combo.
- Why wrong: inconsistent with edits; missing focus cue.
- Severity: 2
- Proposal: face `COLOR_WINDOW` #383838 like edits (a drop-list is a field), frame per B-06 (focused
  #66B2FF), arrow #F0F0F0 (#969696 disabled).

### B-10 Disabled checkbox labels are nearly as bright as enabled text; disabled combo text too dark
- Where: disabled checkboxes - Configuration > User Menu (*Submenu*, *Separator*, *Execute through shell*,
  ...), Packers / Unpackers (*Support long names*, *Need List of Files in ANSI Charset*, *Pack to archive
  and then delete*), Plugins Manager (*Show FS item ...*), SFTP *Connect* (*Save password*); disabled
  drop-list - Configuration > General (*When a new version is found: Notify me only*), ZIP (*Default
  self-extractor language*); captures: `core-config-user-menu__dark.png`,
  `core-config-packers-in-pack-dialog-box__dark.png`, `core-config-general-disabled__dark.png`,
  `core-config-general__dark.png`, `zip-config__dark.png`.
- What: a disabled checkbox label is drawn light grey, so enabled and disabled checkboxes look alike
  (Default greys them clearly); the disabled combo's text is so dark it is hard to read.
- Measured: disabled checkbox label `#CCCCCC` on `#2D2D2D` (8.6:1; enabled #F0F0F0 12.1:1 - hardly
  different); disabled combo text ≈ `#6D6D6D` on `#333333` = 2.44:1, frame `#404040`. Program-drawn.
- Why wrong: two different disabled colours, neither is the palette's `COLOR_GRAYTEXT`; menus (511)
  use #969696.
- Severity: 3
- Proposal: every disabled text (checkbox/radio label, static, combo, edit) = `COLOR_GRAYTEXT` #969696
  (4.7:1 on #2D2D2D, 4.3:1 on #383838); disabled field fill stays #2D2D2D with frame
  `COLOR_BTNHIGHLIGHT` #464646.

### B-11 Configuration tree: grey selection with a bright cyan focus frame
- Where: Configuration, the page tree on the left (every page); captures: `core-config-general__dark.png`
  and every `core-config-*__dark.png` page capture.
- What: the selected page is a mid-grey bar with a 1-px bright cyan rectangle around it.
- Measured: fill `#626262`, frame `#60CDFF` (system accent), text `#F0F0F0` (5.35:1). Windows-drawn
  (`DarkMode_Explorer` tree theme).
- Why wrong: a third "selected row" look (menus/panels/Plugins Manager #264F78, list boxes #0078D7,
  tree #626262 + cyan); accent off-palette.
- Severity: 2
- Proposal: tree selection focused = `COLOR_HIGHLIGHT` #264F78 + #FFFFFF text; unfocused =
  `COLOR_3DLIGHT` #3A3A3A + #F0F0F0; no accent frame (custom draw `NM_CUSTOMDRAW` / `TVM_SETBKCOLOR` +
  theme off).

### B-12 Code View / MD View: light line under the menu bar
- Where: Code View and MD View main windows, the row directly under the menu bar; captures:
  `codeview-window__dark.png`, `mdview-window__dark.png` (the window DC captures `-surface` show the
  same row), maintainer's `codeview_2.png` / `mdview_1.png`. (In the probe's fixture the text area is
  light - the maintainer's colour scheme - so the line merges there; with a dark scheme it is a bright
  stripe, as in `mdview_1.png`.)
- What: a 1-px light horizontal line across the whole window between the dark menu bar and the client.
- Measured: menu bar `#2D2D2D` (y 31-49), line `#F0F0F0` (y 50, 984 light px per fix-log row VIEW-LINE);
  Git Client and PictView/DB Viewer (core menu bar) have no such line (`#2D2D2D` / etched
  `#1A1A1A`+`#464646`). Windows-drawn: the non-client line below a menu bar, which the plug-ins'
  own dark menu-bar painting does not cover (Git Client's does).
- Why wrong: light line in dark chrome; Git Client (same WinLib family) is already clean.
- Severity: 3
- Proposal: paint the line in Dark with `COLOR_BTNSHADOW` #1A1A1A (or the face #2D2D2D) - the same
  `WM_NCPAINT` / `WM_NCACTIVATE` override Git Client uses.

### B-13 Code View / MD View / Git Client popups: light outer border and flat separators unlike the core
- Where: every popup of the three windows; captures: `codeview-menu-view-surface__dark.png`,
  `mdview-menu-view-surface__dark.png`, `gitclient-menu-view-surface__dark.png` (vs core
  `core-menu-left__dark.png`, PictView `pictview-menu-1__dark.png`).
- What: the popup has a 1-px light grey border; separators are a single faint line. The core's
  popups (and PictView / DB Viewer / Renamer, which use them) have a dark border and an etched
  separator.
- Measured: viewer popup border `#A0A0A0` (5.27:1 on #2D2D2D), separator `#3A3A3A` single;
  core popup border `#1A1A1A`, separator `#1A1A1A` + `#464646`. Separator program-drawn (owner-draw);
  the border is the native popup frame, Windows-drawn and not overridden in Dark.
- Why wrong: light frame around a dark popup; two popup looks in one program.
- Severity: 2
- Proposal: border `COLOR_WINDOWFRAME` #555555 for every popup (core and viewers - #1A1A1A of the core is
  almost invisible over the #202020 panels, so both may move to #555555), separator = the etched pair
  `COLOR_BTNSHADOW` #1A1A1A / `COLOR_BTNHIGHLIGHT` #464646 everywhere.

### B-14 PE Viewer, File Comparator, Disk Map: light native menu bar and light popups in a dark window
- Where: PE Viewer, File Comparator and Disk Map main windows - the menu bar and all their popups /
  submenus; captures: `peviewer-window__dark.png`, `filecomp-window__dark.png`, `diskmap-window__dark.png`,
  `peviewer-menu-*-surface__dark.png`, `filecomp-menu-*-surface__dark.png`, `diskmap-menu-*-surface__dark.png`.
- What: dark title bar and dark client, but a white menu bar (with a light line under it) and
  Windows-light popups with black text, including the keyboard-hot row as a hollow rounded rectangle.
- Measured: menu bar `#FFFFFF` (y 31-48), line `#F2F2F2`/`#F0F0F0`; popup `#F9F9F9`, text `#000000`.
  Windows-drawn (native HMENU without dark-mode opt-in / owner draw).
- Why wrong: the brightest area of a Dark window; inconsistent with every other viewer.
- Severity: 3
- Proposal: same as the core / Code View: owner-drawn menu bar (`WM_UAHDRAWMENU` / `WM_UAHDRAWMENUITEM`)
  on `COLOR_MENUBAR` #2D2D2D, popups via `SetPreferredAppMode(AllowDark)` + `AllowDarkModeForWindow`
  or the shared owner-draw of the viewers (with B-03 and B-13 fixed); line under the bar per B-12.

### B-15 DB Viewer: light scrollbars, light grid frame, white toolbar grip, unreadable selected header cells
- Where: Database Viewer main window - grid scrollbars, the grid's sunken frame, the toolbar band
  separator left of the toolbar, the selected column header ("Id") and the selected row header ("1");
  captures: `dbviewer-window__dark.png` (Default `dbviewer-window__default.png`).
- What: classic light scrollbars on both axes; a light 2-px frame round the grid; a white vertical stripe
  between the menu bar and the toolbar; the highlighted header cells are light blue-grey with light text.
- Measured: scrollbar `#F0F0F0` / `#E3E3E3` / `#FFFFFF`; grid frame `#A0A0A0` + `#696969`; grip
  `#F0F0F0` x4 + `#A0A0A0` + `#FFFFFF`; header highlight `#B6BED2` with text `#F0F0F0` = 1.63:1.
  Program-drawn grid with hard-coded light colours (Default uses the same `#B6BED2` with black text);
  scrollbars Windows-drawn (not themed dark).
- Why wrong: light chrome inside a dark window; header text unreadable.
- Severity: 4
- Proposal: header highlight = `COLOR_HIGHLIGHT` #264F78 with #FFFFFF text; grid frame per B-08; grip
  in the etched pair #1A1A1A / #464646 (as the core rebar, 418); scrollbars `SetWindowTheme(L"DarkMode_Explorer")`
  like the core's lists.

### B-16 Undelete and Registry Editor: light scrollbar and light status bar
- Where: Undelete > *Restore* dialog, the disk list view's horizontal scrollbar; Registry Editor >
  *Windows Registry Search*, the status bar at the bottom; captures: `undelete-dlg-restore__dark.png`,
  `regedt-dlg-find__dark.png`.
- What: a light horizontal scrollbar under a dark list view; a light status bar with black text and the
  light size grip.
- Measured: Undelete scrollbar `#F0F0F0` / `#FFFFFF`, thumb `#858585`; Registry status bar `#F0F0F0`,
  text `#000000`, top edge `#A0A0A0`. Windows-drawn (list view / status bar not given the dark theme;
  Checksum's list view in the same plug-in family is dark).
- Why wrong: light parts in a dark dialog; inconsistent with Checksum, Plugins Manager.
- Severity: 2
- Proposal: list view `SetWindowTheme(DarkMode_Explorer)`; status bar background `COLOR_BTNFACE`
  #2D2D2D, text #F0F0F0, top line #1A1A1A, grip in #464646 (as the core's own status / information line).

### B-17 Push buttons with a drop-down or arrow are drawn in the old 3D square style
- Where: *Options ▾* in Copy and Move, *More ▾* in Compare Directories, *Rename ▾* in Renamer, *Add... ▾* in
  FTP *Defaults*, *Font ▸* in Configuration > Appearance / Internal Viewer, File Comparator, DB Viewer
  config, the small ▸ / ... browse buttons next to edits (Configuration *Editors*, *Packers*, *User Menu*,
  Registry Editor config, Change Directory), *Other ▸* in FTP *Servers*; captures: `core-dlg-copy__dark.png`,
  `core-dlg-move__dark.png`, `core-dlg-comparedirs__dark.png`, `renamer-dlg__dark.png`,
  `ftp-config-1-defaults__dark.png`, `core-config-appearance__dark.png`, `core-config-editors__dark.png`.
- What: these buttons are square with a raised 3D edge and the face colour, while OK / Cancel / Help next
  to them are flat rounded buttons with a light grey outline.
- Measured: 3D button top/left `#464646` + `#3A3A3A`, bottom/right `#1A1A1A` + `#555555`, face `#2D2D2D`;
  plain button outline `#9B9B9B`, face `#333333`, default button outline `#FFFFFF`. Program-drawn
  (the core's menu-button class).
- Why wrong: two looks for "push button" in one row of the same dialog.
- Severity: 2
- Proposal: one push button rule: face `#333333` (or `COLOR_3DLIGHT` #3A3A3A), outline #555555 at rest,
  #969696 hot, focused/default #66B2FF (not white - see B-06), the ▾ / ▸ glyph #F0F0F0 with a
  separator line #555555 for split buttons.

### B-18 Up-down (spin) buttons are light
- Where: Change Attributes (time fields), Find > Advanced Options (*At least / At most / Modified
  during*, time fields), Configuration > Appearance (*Thumbnails size*); captures:
  `core-dlg-changeattr__dark.png`, `core-dlg-find-advanced__dark.png`, `core-config-appearance__dark.png`.
- What: the spin control next to a dark field is a light box with grey arrows.
- Measured: face `#F0F0F0` / `#F3F3F3`, arrows `#8A8A8A`, edge `#FFFFFF`. Windows-drawn (msctls_updown32
  not themed).
- Why wrong: light parts in dark fields.
- Severity: 2
- Proposal: face `COLOR_BTNFACE` #2D2D2D (or the field's #383838), arrows #F0F0F0, divider #555555
  (`SetWindowTheme(L"DarkMode_Explorer")` or owner draw).

### B-19 Group box frames almost invisible
- Where: every group box - Configuration (Recycle Bin, Language, Appearance, Change Drive Menu, Views,
  Command Shell, Security, Viewers, Alternate Viewers, Archives Associations, External Archivers,
  Packers, Unpackers), Find > Advanced Options, ZIP, SFTP, Undelete, PictView sheet; captures:
  `core-config-recycle-bin-groupbox__dark.png`, `core-config-appearance__dark.png`, `zip-config__dark.png`,
  `pictview-config-0-appearance__dark.png`, `core-dlg-find-advanced__dark.png`.
- What: the frame (and the separator-style group lines) is a near-black line on the face.
- Measured: `#101010` on `#2D2D2D` = 1.38:1 (some lines carry `#3A3A3A` below = 1.21:1). Default
  `#DCDCDC` on `#F0F0F0` = 1.20:1 - Default is just as faint, so this is a matter of design, not of
  legibility. Program-drawn (511 etched pair).
- Why wrong: the grouping structure disappears; the separators in menus use #1A1A1A + #464646 which
  reads better.
- Severity: 2
- Proposal: group frame = single 1-px `COLOR_WINDOWFRAME` #555555 (1.9:1 - visible yet quiet), or the
  etched pair #1A1A1A / #464646 used by menu separators; same for the separator-style group lines.

### B-20 Live switch Default -> Dark with Configuration open leaves the dialog light
- Where: Configuration open while the theme changes Default -> Dark: title bar, page tree, buttons, some
  edits; captures: `core-live-config-to-dark__dark.png`, `core-live-main-to-dark__dark.png`.
- What: after the switch the tree stays white with the light selection, the title bar stays light, OK /
  Cancel / Help / *Change Icon...* stay light, the *User Menu* fields get black-on-white frames, while the
  page body is dark.
- Measured: tree `#FFFFFF` with selection `#CCE8FF`; title bar `#F3F3F3`; buttons `#FBFBFB` / `#EDEDED`.
  (Dark -> Default is clean - fix-log LIVE row.) Program-drawn re-theming incomplete (Windows parts not
  re-themed on `WM_THEMECHANGED` / `WM_SETTINGCHANGE`).
- Why wrong: a half-light dialog until it is closed.
- Severity: 3
- Proposal: on the switch, re-apply the Dark setup to every open top-level window and its children
  (title bar `DWMWA_USE_IMMERSIVE_DARK_MODE`, `SetWindowTheme` of trees / buttons / edits, redraw with
  `RDW_FRAME | RDW_ALLCHILDREN`), exactly as at dialog creation.

### B-21 PictView menus: the last rows of a popup lose their submenu arrow / are not painted (verify)
- Where: PictView *File* popup (menu 1: *Recent Directories* has no ▸, the separator and *Exit* below it
  are missing - blank face), PictView *View* popup (menu 3: *Multipage Images* has no ▸);
  captures: `pictview-menu-1__dark.png`, `pictview-menu-1-selected-row16__dark.png`,
  `pictview-menu-3__dark.png`, `pictview-menu-3-selected-row9__dark.png` (Default
  `pictview-menu-1__default.png` shows all three arrows, the separator and *Exit*).
- What: same popup size as Default, but the bottom of the popup is empty dark face.
- Measured: rows below *Recent Directories* = `#2D2D2D` only; no arrow pixels on the last row.
- Why wrong: if real, a command (*Exit*) and a submenu cue are hidden. Caveat: DB Viewer's *File* popup
  (`dbviewer-menu-1__dark.png` and `__default.png`) is cut the same way in BOTH themes, so the probe's
  capture timing may be the cause; please check on a real desktop before fixing. Program-drawn
  (core PopupMenuClass).
- Severity: 3 (if confirmed)
- Proposal: no colour change; if confirmed, the Dark paint path must draw every row (and the arrow of
  the last submenu row) like the Default path.

### B-22 Disk Map: path bar in light system colours
- Where: Disk Map main window, the path bar under the menu bar; captures: `diskmap-window__dark.png`,
  `diskmap-window-surface__dark.png`.
- What: the bar with the folder path is a light blue band with a white frame (identical to Default).
- Measured: band `#99B4D1` (old `COLOR_GRADIENTINACTIVECAPTION` blue), `#99B49E`, frame `#FFFFFF` /
  `#F0F0F0` / `#A0A0A0`. Program-drawn with system colours taken from the real (light) table.
- Why wrong: light chrome inside a dark window (the treemap itself is content and may stay).
- Severity: 2
- Proposal: band `COLOR_BTNFACE` #2D2D2D with text #F0F0F0, frame per B-08; (menu bar: B-14).

---

## Consistency

Control kinds whose looks differ across windows (measured Dark values):

| Control | Looks found | Where |
|---|---|---|
| Field frame (edit / combo / list / tree) | `#9B9B9B` 1 px (edits, combos); `#828790` + `#FFFFFF` 2 px (list boxes, Configuration tree, drive strips, PE Viewer config, FTP/SFTP lists); `#A0A0A0` (Registry search list, DB Viewer grid + `#696969`); `#1A1A1A` / `#464646` 3D (main window command line); focused `#FFFFFF` (edits) vs no change (drop-lists) | B-06, B-08, B-09, B-15 |
| Field fill | edit `#383838`; drop-list combo `#333333`; unchecked checkbox `#242424`; disabled combo `#333333` | B-09, B-04 |
| Selected row / selected text | `#264F78` (menus, panels, Plugins Manager, Hot Paths, viewers' menus `#264E78`); `#0078D7` (list boxes, edit text selection); `#626262` + `#60CDFF` frame (Configuration tree); `#B6BED2` (DB Viewer headers); `#CCE8FF` (tree after live switch) | B-07, B-11, B-15, B-20 |
| Checkbox vs radio | checkbox accent `#60CDFF` (Windows) vs radio neutral `#969696` / `#383838` / white dot (program); tree state checkboxes black (Confirmations) | B-01, B-04, B-05 |
| Disabled text | menus `#969696`; checkbox labels `#CCCCCC`; disabled combo `≈#6D6D6D` | B-10 |
| Push button | flat rounded `#333333` + `#9B9B9B` (default `#FFFFFF`); 3D square menu-buttons; Git Client options: own flat buttons with a lighter outline | B-17 |
| Popup menu | core PopupMenuClass: border `#1A1A1A`, etched separator, light arrows; Code View / MD View / Git Client: border `#A0A0A0`, single `#3A3A3A` separator, black arrows; PE Viewer / File Comparator / Disk Map: Windows light | B-03, B-13, B-14 |
| Menu bar | core / PictView / DB Viewer / Renamer / Find: dark, etched line under; Git Client: dark, no line; Code View / MD View: dark + `#F0F0F0` line; PE Viewer / File Comparator / Disk Map: white | B-12, B-14 |
| Scrollbar | dark modern (panels, Plugins Manager, Checksum, Configuration lists `#171717`/`#959595`); light classic (DB Viewer, Undelete h-bar) | B-15, B-16 |
| Status bar | core information line dark; Registry search status bar light | B-16 |
| Spin control | light everywhere it appears | B-18 |
| Tab strip | plug-in sheets (FTP, PictView, File Comparator): dark boxes, selected `#2D2D2D` text `#F0F0F0`, others `#262626` text `#AAAAAA`, frame `#464646`; Git Client options: its own underline tabs. Two designs, both dark and legible - acceptable, listed for the coordinator | - |
| Group box / separator | `#101010` (+`#3A3A3A`) lines; menu separators `#1A1A1A` + `#464646` | B-19 |

## Related 511 items

1. **dark-theme-group-box-frames-are-nearly-invisible** - confirmed by measurement: `#101010` on
   `#2D2D2D` = 1.38:1 on every group box I checked (Configuration, ZIP, PictView sheet, Find > Advanced).
   Not a legibility defect (Default is 1.20:1), but in Dark the structure disappears and it differs from
   the menu separator pair. Covered by **B-19**; I recommend fixing it in this feature together with the
   field-frame rule (one line colour, #555555 or the #1A1A1A/#464646 pair), severity 2.
2. **dark-theme-pictview-zoom-dialog-combo-box-shows-a-white** - confirmed: PictView *Zoom To* editable
   combo rest `#9B9B9B`, focused `#FFFFFF` (`pictview-dlg-zoom__dark.png`,
   `pictview-dlg-zoom-combo-focused__dark.png`). It is not PictView-specific: every focused edit and
   editable combo in the core and plug-ins gets the same white frame. Covered by **B-06** (one focused
   field frame rule); the item can close with B-06.
3. **dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do** - at 96 DPI (all captures) the Dark tab
   strips of FTP, PictView and File Comparator look correct: selected tab face `#2D2D2D` with `#F0F0F0`
   text, other tabs `#262626` with `#AAAAAA`, frame `#464646`; the selected tab does not grow upward
   (Default grows it ~2 px) - a small difference, not a defect at 96 DPI. None of the captured sheets has
   tab icons, so the icon inset cannot be judged. The fixed-pixel insets can only be judged at 125 % /
   150 % / 200 %, which the material does not contain - this item stays open as written (no
   evidence for or against from this review).

Outside the Dark scope (seen on the way, same in Default): the plug-in property sheets (FTP, PictView,
File Comparator) show the OS-language buttons *Zrušit* / *Nápověda* next to an English *OK* in an
English UI (`ftp-config-0-general__default.png` too) - a translation matter for the Inbox, not for 512.

## Summary

22 findings: severity 5 - 2 (B-01, B-02); severity 4 - 2 (B-03, B-15); severity 3 - 9 (B-04, B-06,
B-07, B-08, B-10, B-12, B-14, B-20, and B-21 if confirmed); severity 2 - 9 (B-05, B-09, B-11,
B-13, B-16, B-17, B-18, B-19, B-22).

Three most important:
1. **B-01** - Configuration > Confirmations: the checkbox column is a solid black bar; the state of the
   delete / overwrite confirmations cannot be seen.
2. **B-02** - Configuration > Change Drive Menu and Drive Bar: the drive cells are light boxes with
   light letters - the visible-drives picker is unusable.
3. **B-04 + B-06 + B-07 + B-08** (one rule set) - checkboxes in the system accent `#60CDFF`, white focus
   frames, system-blue `#0078D7` selection and white-edged list frames: the program-wide incoherence the
   maintainer reported; fix them as one field / selection / checkbox rule from the palette, together with
   B-03 (black submenu arrows) and B-12 (light line under the Code View / MD View menu bar).

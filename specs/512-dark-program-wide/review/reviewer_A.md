# Reviewer report R-A - 512 Dark program-wide (before captures)

Material: `probe/captures_before/` (Dark captures, Default as the control), `index.tsv` notes, the
*Material* section of `fix-log.md`. Colours were sampled with PIL from the PNG files. Contrast is the
WCAG 2 ratio. Coordinates are in capture pixels (x, y from the top left of the capture).

What is left out on purpose, because it is a capture artefact: the plain captures of native popups
(complete only in `-surface` / `-wmprint`), the blank pages of the Git Client options sheet
(`gitclient-config-0/2/4/6`), the missing tab strip on `ftp-config-0-general` / `-3-operations-1`
(the Default capture has the same gap), `core-config-viewers-and-editors` (only a hint text),
File Comparator configuration pages 1-2 (NOT DRIVEN in Dark: the repaint block is handled by the next
item; not analysed here). The Code View / MD View text areas use the user's *Visual Studio Light*
scheme (checked in `codeview-menu-view-sub-color-scheme-surface`), so they are not a defect. The
Disk Map debug overlay (`StretchBlt`, `WM_PAINT - 1: t1=...`) is Debug-build output, not a theme
problem.

**Who draws it.** Each finding says *program* (the program or a plug-in paints it, or picks the
colours) or *Windows* (a native control or menu drawn by the system theme, which the program styles
through `SetWindowTheme` / system colours, or does not opt in to Dark).

---

### A-01 Confirmations page: the checkboxes of the confirmation list are solid black (state invisible)
- Where: *Configuration > Confirmations*, the tree-list of "Confirm on" / "Show message" items
  (File or directory delete, Non-empty directory delete, File overwrite, ...); captures:
  `core-config-confirmations__dark.png` (Default control `core-config-confirmations__default.png`).
  Drawn by the program (its own check-list control with a state image list).
- What: in Default every row has a checkbox (blue checked / white unchecked). In Dark the column where
  the checkboxes should be is a solid black strip about 12 px wide, x 262-278, from the first item to
  the last. No checkbox and no check mark can be seen. You cannot tell which confirmations are on.
- Measured: strip `#000000` on the list background `#383838` (1.79:1). In the strip there is no other
  colour (35 % black, the rest is the row background). Default: `#005FB8` checked / `#FFFFFF`
  unchecked boxes.
- Why wrong: a control state is lost completely. The user cannot see whether "File or directory
  delete" is confirmed. This is a lost function, not just a look; the only workaround is to switch
  to Default.
- Severity: 5
- Proposal: draw the state images the same way as every other Dark checkbox (see A-07): unchecked = box
  border `COLOR_GRAYTEXT` #969696 on `COLOR_WINDOW` #383838; checked = box `COLOR_HIGHLIGHT` #264F78
  with a check in `COLOR_HIGHLIGHTTEXT` #FFFFFF. The image list mask / background must be
  transparent over `COLOR_WINDOW`.

### A-02 Change Drive Menu page: drive letters of "Select drives that should be visible" are invisible
- Where: *Configuration > Change Drive Menu and Drive Bar*, group *Drives*, the drive-letter strip
  "Select drives that should be visible" (the second strip "followed by separator" is affected less);
  capture `core-config-change-drive-menu-and-drive-bar__dark.png`, control at about x 254-620,
  y 138-156 (Default control: same id `__default`). Drawn by the program (its own drive-chip control).
- What: 25 light boxes in a row, with no letters in them. In Default the same chips show
  `a: b: c: ... z:` in dark text on a light chip. In Dark the chip fill stays light and the text is
  drawn in the Dark text colour, so the text is light on light.
- Measured: chip fill `#F0F0F0`, letter colour `#F0F0F0` (1.00:1). Background of the control `#383838`.
  Default: chip `#F0F0F0` with text `#353586` / black (9.2:1).
- Why wrong: the control cannot be read in Dark (a lost function, the user does not know which drive
  is which). Also a light block in a dark page.
- Severity: 4
- Proposal: chip fill from the palette: unselected `COLOR_WINDOW` #383838, selected
  `COLOR_HIGHLIGHT` #264F78; letters `COLOR_WINDOWTEXT` #F0F0F0 (7.45:1 on #264F78, 10.3:1 on
  #383838). Take both fill and text from the same theme, never a hard-coded light fill.

### A-03 PE Viewer, File Comparator and Disk Map: white native menu bar and white popups in Dark
- Where: PE Viewer, File Comparator and Disk Map windows: the menu bar and every popup and submenu;
  captures `peviewer-window`, `filecomp-window`, `diskmap-window` and all `peviewer-menu-*`,
  `filecomp-menu-*`, `diskmap-menu-*` (`__dark`, including `-surface`). **Drawn by Windows**: native
  `#32768` menus; these plug-ins do not opt in to a dark menu and do not owner-draw.
- What: in a dark window the menu bar is a white strip (y 31-49) with black text. Every popup is the
  light Windows 11 menu (`#F9F9F9`, light-blue hot row, black text). The selected row of the Disk Map
  *Options* popup has a black keyboard frame.
- Measured: menu bar `#FFFFFF` (13.8:1 against the `#2D2D2D` chrome next to it); popup face `#F9F9F9`;
  hot row `#8BD5F9`-family accent; the row under the bar `#F2F2F2` / `#F0F0F0` (see A-04).
- Why wrong: the biggest light surfaces left in Dark. Code View, MD View, Git Client, PictView,
  DB Viewer and Renamer have dark menus, so the same kind of control (a viewer's menu bar) looks
  different from one plug-in to the next.
- Severity: 3
- Proposal: the same dark menus as Code View / MD View (owner-drawn items, `COLOR_MENU` #2D2D2D,
  text `COLOR_MENUTEXT` #F0F0F0, hot `COLOR_MENUHILIGHT` #264F78, disabled #969696). Or use the core's
  `PopupMenuClass` menu bar, which PictView / DB Viewer already use. If this is left to the next item,
  record it as a limit.

### A-04 A light 1-px row under the menu bar of Code View and MD View (and of the native-menu viewers)
- Where: Code View and MD View windows: the row right under the menu bar, across the whole width;
  captures `codeview-window`, `codeview-window-surface`, `mdview-window`, `mdview-window-surface`
  (the maintainer's `mdview_1.png`). Also present under the white native bars of `peviewer-window`,
  `filecomp-window`, `diskmap-window`. **Drawn by Windows**: the non-client line under a menu bar.
  Git Client paints over it (`gitclient-window`: the row is `#2D2D2D`).
- What: one row at y 50 that goes from edge to edge (984 px), between the dark menu bar `#2D2D2D` and
  the content.
- Measured: `#F0F0F0` on `#2D2D2D` (12.1:1) above it.
- Why wrong: a bright line in dark chrome. It is not the same as Git Client, which has no line.
- Severity: 3
- Proposal: paint the row in `COLOR_MENUBAR` #2D2D2D after `WM_NCPAINT` / `WM_NCACTIVATE`, the same as
  `CGcFrame::PaintMenuBarLine` in Git Client. Share one implementation for the three viewers.

### A-05 Black submenu arrows in the owner-drawn menus of Code View, MD View and Git Client
- Where: Code View *View > Color Scheme / Encoding*, MD View *View > Color Scheme / Page Width*, Git
  Client *File > Recent Repositories*, *Repository > Git LFS*, *Actions > Resolve Conflicts*;
  captures `codeview-menu-view-surface`, `mdview-menu-view-surface`,
  `gitclient-menu-repository-surface`, `gitclient-menu-file-surface`,
  `gitclient-menu-actions-surface` (the maintainer's `codeview_2.png`). Drawn by Windows after the
  program's `WM_DRAWITEM`: the program does not draw the arrow, so the system draws its black one.
- What: the "›" at the right of a row that opens a submenu is black on the dark popup. On an
  unselected row it is almost invisible. Black pixels exist only in the arrow cell (right 20 px,
  7 rows per popup).
- Measured: `#000000` on `#2D2D2D` = 1.52:1 (`codeview-menu-view-surface`, Encoding row at
  x 160-180, y 36-54). The core's own popups draw it `#F0F0F0` (12.1:1, `core-menu-left`, *Go To*).
- Why wrong: a glyph that carries meaning (this row opens a submenu) cannot be seen. It also differs
  from the core's popups.
- Severity: 3
- Proposal: draw the arrow in `DarkMenuDrawItem` / `GcDarkMenuDrawItem` (`COLOR_MENUTEXT` #F0F0F0;
  `COLOR_GRAYTEXT` #969696 on a disabled row; `COLOR_HIGHLIGHTTEXT` #FFFFFF on the hot row) and
  exclude the arrow area so the system's arrow is not painted over it.

### A-06 Viewer popups have a light frame and a different separator from the core's popups
- Where: every owner-drawn popup of Code View, MD View and Git Client; captures
  `codeview-menu-*-surface`, `mdview-menu-*-surface`, `gitclient-menu-*-surface`. The popup frame is
  drawn by Windows; the separator is drawn by the program.
- What: a 1-px light-grey rectangle around each popup. The separator is one flat line. The core's
  popups (`core-menu-left`, `pictview-menu-1`, `dbviewer-menu-*`, `renamer-menu-*`) have a dark
  `#1A1A1A` frame and the etched separator pair.
- Measured: frame `#A0A0A0` on `#2D2D2D` (5.27:1); separator `#3A3A3A` (1.21:1). Core: frame
  `#1A1A1A`, separator `#1A1A1A` + `#464646`.
- Why wrong: popups of one program look different from one window to the next. A light frame in dark
  chrome.
- Severity: 2
- Proposal: popup frame `COLOR_BTNSHADOW` #1A1A1A (as the core); the separator is the Dark 3D pair
  `COLOR_BTNSHADOW` #1A1A1A over `COLOR_BTNHIGHLIGHT` #464646 (the 511 rule for etched separators).

### A-07 Checked checkboxes are filled with the system accent (light blue) in every dialog
- Where: every `Button` checkbox in the core's and the plug-ins' dialogs: *Configuration* pages
  (`core-config-general`, `-panels`, `-history`, `-appearance`, `-tabs`, `-drives`, `-views`,
  `-tree-view`, `-hot-paths`, `-internal-viewer`, `-change-drive-menu-and-drive-bar`, `-icon-overlays`),
  `core-dlg-comparedirs`, `core-dlg-find`, `core-dlg-find-advanced` (third state too),
  `core-dlg-changeattr` (third state), `ftp-dlg-connect`, `ftp-config-*`, `sftp-config`, `zip-config`,
  `7zip-config`, `checksum-config`, `codeview-config`, `mdview-config`, `uniso-config`,
  `pictview-config-*`, `filecomp-config-0-general`, `renamer-dlg`, `renamer-config`,
  `gitclient-config-1-page1`, `undelete-dlg-restore`; crop `core-config-general-checkbox-checked`.
  Drawn by Windows (`DarkMode_Explorer` on the button).
- What: the checked box is a bright cyan-blue square with a dark check. The third (indeterminate)
  state is the same blue with a dash.
- Measured: box `#60CDFF` (the user's accent; 7.66:1 on `#2D2D2D`), check `#2D2D2D`. Git Client's own
  checkbox *Show Remote Branches* (`gitclient-window`, x 553-568, y 150-166) is `#264F78` with a white
  check.
- Why wrong: a colour that is not in the palette, and it changes with the user's Windows accent. It
  is the brightest element of every dialog and different from Git Client's checkbox (A-08 and A-01
  add two more checkbox looks).
- Severity: 3
- Proposal: one checkbox rule for Dark: unchecked = 1-px border `COLOR_GRAYTEXT` #969696, inside
  `COLOR_WINDOW` #383838 (the same ring colour as the dark radio glyph `ThemeRadioGlyphSubclassProc`);
  checked / indeterminate = fill `COLOR_HIGHLIGHT` #264F78, a 1-px #969696 border (the fill alone is
  only 1.62:1 on the face) and a check / dash in `COLOR_HIGHLIGHTTEXT` #FFFFFF (8.5:1). Disabled:
  border and mark `COLOR_GRAYTEXT`, no fill.

### A-08 List-view checkboxes use the light theme (white boxes, Default blue)
- Where: list-views with checkboxes: *Configuration > Views*, list *Available Columns*
  (`core-config-views`, x 520-532); *Hot Paths* list (`core-config-hot-paths`, `core-dlg-hotpaths`);
  *Icon Overlays* list (`core-config-icon-overlays`). Drawn by Windows (the list-view's state image
  list made with the light theme).
- What: an unchecked item has a white square, a checked item has the Default-theme blue box. These
  are the most visible light parts of these pages.
- Measured: unchecked `#F3F3F3` with a `#626262` border on `#383838` (10.6:1); checked `#005FB8`
  (Default theme blue, 2.1:1 on `#303030`).
- Why wrong: light glyphs in a dark list. They match neither the dialog checkboxes (A-07) nor Git
  Client.
- Severity: 3
- Proposal: build the state images from the A-07 rule (unchecked #969696 border on #383838, checked
  #264F78 + #FFFFFF check), for example from the dark-themed button part, or draw them yourself.

### A-09 A focused edit / combo box gets a white border and an accent-blue text selection
- Where: any focused edit or editable combo box: *Configuration > General*, "2 s" field
  (`core-config-general-edit-focused`, `-crop`, `-surface`); the target combo of Copy / Move /
  Change Directory / Select / Unselect / Pack (`core-dlg-copy`, `-move`, `-changedir`, `-select`,
  `-unselect`, `-pack`); *Calculate Occupied Space* cluster size (`core-dlg-occupied`); Find "Named"
  (`core-dlg-find`); `filecomp-dlg-compare`, `renamer-dlg` (Mask), `renamer-config`, `codeview-config`
  (Font), `ftp-dlg-connect` (Address), `sftp-config`, `ftp-config-5-advanced`; PictView *Zoom To*
  (`pictview-dlg-zoom-combo-focused`). Drawn by Windows (`DarkMode_CFD`).
- What: at rest the border is mid grey. When focused it becomes pure white. Selected text in the
  field is highlighted with the system accent blue.
- Measured: rest `#9B9B9B` (4.96:1 on `#2D2D2D`); focused `#FFFFFF` (13.8:1); selection `#0078D7`
  with white text (4.5:1). Default: focus = accent `#0067C0`.
- Why wrong: the white focus frame is the brightest line in a Dark dialog (maintainer report 3). The
  selection colour is not in the palette, and the panels and menus use `#264F78`.
- Severity: 3
- Proposal: rest border #9B9B9B (≈ `COLOR_GRAYTEXT`), focused border `COLOR_HOTLIGHT` #66B2FF (the
  palette's accent, 6.15:1 on #2D2D2D; clearly different from rest without being white). Text
  selection `COLOR_HIGHLIGHT` #264F78 / `COLOR_HIGHLIGHTTEXT` #FFFFFF. The same rule for the PictView
  Zoom combo (related item 2).

### A-10 List boxes and list-views have a double frame with a white inner line
- Where: *Configuration* list boxes with their own edit toolbar: *User Menu*, *Colors* "Masks Priority
  List", *Viewers*, *Alternate Viewers*, *Editors*, *Archives Associations*, *Packers* / *Unpackers*
  (`core-config-user-menu`, `-colors`, `-viewers`, `-alternate-viewers`, `-editors`,
  `-archives-associations-in-panels`, `-packers-in-pack-dialog-box`, `-unpackers-in-unpack-dialog-box`);
  `peviewer-config` (both lists), `ftp-config-7-servers`, `ftp-dlg-connect` and `sftp-dlg-connect`
  (bookmarks), `core-config-external-archivers-locations`. Drawn by Windows (client edge of a list
  box / list-view under the light theme).
- What: around the list there is a grey outer line and, just inside it, a white line. This gives a
  bright rectangle around every list.
- Measured: outer `#828790` (3.82:1 on `#2D2D2D`), inner `#FFFFFF` (13.8:1), e.g. `core-config-user-menu`
  x 240-241 at y 300. The tree of *Configuration* and the Find result list have only the outer
  `#828790`; edits and combos `#9B9B9B`.
- Why wrong: a light frame in dark chrome. Field-like controls end up with three different border
  colours.
- Severity: 3
- Proposal: one 1-px border for all field-like boxes (edit, combo, list box, list-view, tree) in the
  rest colour #9B9B9B / `COLOR_GRAYTEXT`, no inner white line (drop the light theme's client edge or
  paint the non-client area in `WM_NCPAINT`).

### A-11 Selection looks four different ways (system accent in list boxes, accent focus frames)
- Where: list-box selection: `ftp-dlg-connect` / `sftp-dlg-connect` (*Quick Connect*),
  `peviewer-config` (*File type*), `ftp-config-7-servers` (*UNIX1*),
  `core-config-external-archivers-locations` (*7-Zip console program*). List-view selection:
  `core-dlg-pluginsmgr` (*7-Zip*), `undelete-dlg-restore` (*C:\*), `checksum-dlg-calculate`. Tree
  selection: the *Configuration* page tree (`core-config-*`). Drawn by Windows (list box with the
  real system highlight; list-view / tree under `DarkMode_Explorer`).
- What: list boxes select with the bright system accent. List-views select with a blue-grey band and
  an accent focus rectangle. The *Configuration* tree selects with a mid-grey band in a cyan accent
  frame. Menus and panels use the palette blue.
- Measured: list box `#0078D7` / `#3A78D7` (white text 4.5:1); list-view `#2D4960` with a `#0078D4`
  focus frame; tree `#626262` with a `#60CDFF` frame (text 5.35:1); menus `#264F78`; panels focus
  `#3A3A3A`.
- Why wrong: the same meaning (the selected item) gets four colours, two of them the user's Windows
  accent, which is not in the palette.
- Severity: 3
- Proposal: selected item = `COLOR_HIGHLIGHT` #264F78 fill with `COLOR_HIGHLIGHTTEXT` #FFFFFF (8.5:1)
  in list boxes, list-views and trees. The focus cue is a dotted / 1-px `COLOR_GRAYTEXT` #969696 frame,
  never the accent. An inactive (unfocused) selection may use `COLOR_BTNHIGHLIGHT` #464646.

### A-12 The default push button has a pure-white frame
- Where: the default button (OK / Connect / Close / Find Now) of nearly every dialog:
  `core-config-*` (OK), `core-dlg-*`, `ftp-dlg-connect` (Connect), `sftp-dlg-connect`,
  `checksum-dlg-*`, `pictview-dlg-zoom`, all plug-in configuration dialogs. Drawn by Windows
  (`DarkMode_Explorer`).
- What: the default button is drawn with a white 1-px frame (bottom edge `#E5E5E5`); the other
  buttons have a grey frame.
- Measured: default `#FFFFFF` (13.8:1 on `#2D2D2D`), others `#9B9B9B` (4.96:1); button face `#333333`.
  Git Client's own buttons (`gitclient-config-1-page1`, *OK*) use the same white.
- Why wrong: a white line in every dialog, the same problem as the focused field (A-09), on the
  control a user looks at most.
- Severity: 2
- Proposal: default button frame `COLOR_HOTLIGHT` #66B2FF (the same "focus / default" colour as A-09),
  other buttons #9B9B9B; face `COLOR_BTNFACE`-near #333333 as now.

### A-13 Spin (up-down) buttons are light
- Where: *Find > Advanced Options* (*At least* / *At most* / *Modified during* spins, the time pickers),
  *Change Attributes* (the three time pickers); captures `core-dlg-find-advanced`, `core-dlg-changeattr`.
  Drawn by Windows (`msctls_updown32` and the date-time picker's own spin, not themed dark).
- What: the up/down button pair at the right of a dark field is a light-grey block with grey arrows.
- Measured: `#F3F3F3` / `#E5E5E5` face (10.6:1 on the `#383838` field), arrows `#9B9B9B`.
- Why wrong: light blocks in dark fields.
- Severity: 3
- Proposal: spin face `COLOR_BTNFACE` #2D2D2D, arrows `COLOR_BTNTEXT` #F0F0F0 (`COLOR_GRAYTEXT` when
  disabled), border like the field (#9B9B9B); e.g. `DarkMode_Explorer` / `DarkMode_CFD` on the up-down
  or owner-draw.

### A-14 Date / time pickers show garbled, doubled text
- Where: *Change Attributes* (Modified / Created / Accessed date and time), *Find > Advanced Options*
  (Modified from / To); captures `core-dlg-changeattr` (x 115-250, y 146-218),
  `core-dlg-find-advanced`. Drawn by Windows (`SysDateTimePick32`) with the program's colours.
- What: the digits look written twice over each other (e.g. "2026" reads like "2025/2026",
  "8:48:13" has broken shapes), with yellow and cyan fringes. In Default the same text is clean.
- Measured: glyph pixels `#FFE8B9` and `#B9E8FF` fringes on the field `#383838`. Default: clean dark
  text on white.
- Why wrong: hard to read; it looks broken.
- Severity: 3
- Proposal: field `COLOR_WINDOW` #383838, text `COLOR_WINDOWTEXT` #F0F0F0 (`COLOR_GRAYTEXT` #969696
  when its checkbox is unchecked), drawn once: set the picker's colours (`DTM_SETMCCOLOR`) /
  dark theme instead of letting a light paint and a dark paint overlap.

### A-15 Undelete: the disk list has a light horizontal scrollbar
- Where: *Undelete* restore dialog, list *Select disk to analyze*, its bottom scrollbar; capture
  `undelete-dlg-restore` (y 270-290). Drawn by Windows (the list-view's scrollbar is not themed dark,
  although Find, Checksum and Icon Overlays lists have dark scrollbars).
- What: a light-grey scrollbar band across the bottom of the dark list.
- Measured: `#F0F0F0` track, `#FFFFFF` edge, thumb `#858585`, frame `#828790`.
- Why wrong: a light bar in a dark list; it differs from every other list's scrollbar.
- Severity: 3
- Proposal: `DarkMode_Explorer` on that list-view, as on the other lists (scrollbar track
  `COLOR_SCROLLBAR` #2D2D2D).

### A-16 Registry Editor *Windows Registry Search*: a light status bar with black text
- Where: Registry Editor *Find* dialog, the status bar at the bottom ("Enter string, decimal number or
  hexadecimal number prefixed by 0x..."); capture `regedt-dlg-find` (y 402-422). Drawn by Windows
  (`msctls_statusbar32` not themed; the core's own status lines are dark).
- What: a light strip across the bottom of the dark dialog, black text.
- Measured: `#F0F0F0` face, text `#000000`.
- Why wrong: a light part in a dark window; the Find dialog of the core has a dark status line
  (`core-dlg-find`).
- Severity: 3
- Proposal: status bar face `COLOR_BTNFACE` #2D2D2D, text `COLOR_BTNTEXT` #F0F0F0, as the core's Find
  window.

### A-17 DB Viewer: light grip and 3D edges, a lavender grid selection with unreadable header text, black toolbar glyphs
- Where: DB Viewer window; capture `dbviewer-window` (Default control `dbviewer-window__default`).
  Drawn by the program (the plug-in's own grid and toolbar band with hard-coded / real system colours).
- What: (a) between the menu bar and the toolbar there is a light vertical band (x 276-281, y 30-52);
  (b) under the toolbar and on the left of the grid there is a classic light sunken edge; (c) the
  focused column header *Id* and the row header of the current row are filled with light lavender,
  and their light text almost disappears; the focus cell has a white frame; (d) the legacy toolbar
  glyphs keep black parts (the binoculars) on the dark bar.
- Measured: (a) `#F0F0F0` ×4, `#A0A0A0`, `#FFFFFF`; (b) `#A0A0A0` / `#696969` (identical in Default -
  the real light system colours); (c) fill `#B6BED2`, text `#DDF0E6` = 1.57:1; (d) `#000400` on
  `#2D2D2D` = 1.50:1.
- Why wrong: light chrome lines and fills in a dark window, unreadable header text (it fails any
  contrast rule), black glyphs on dark.
- Severity: 3
- Proposal: (a)/(b) the band and edges from the Dark 3D pair (`COLOR_BTNSHADOW` #1A1A1A /
  `COLOR_BTNHIGHLIGHT` #464646) or no edge; (c) current row / column header `COLOR_HIGHLIGHT` #264F78
  with `COLOR_HIGHLIGHTTEXT` #FFFFFF (8.5:1), focus cell frame `COLOR_GRAYTEXT`; (d) put the toolbar
  bitmaps through `ThemeAdjustBitmapForDarkMode` as the core does, or use the icon set.

### A-18 Disk Map: the path bar is light (Default look)
- Where: Disk Map window, the bar with the folder path under the menu bar; capture `diskmap-window`
  (y 66-86). Drawn by the program (Disk Map's own header paint, with the real system colours).
- What: a light strip; the path is highlighted with the light-theme gradient caption blue.
- Measured: face `#F0F0F0`, path field `#99B4D1` (1.88:1 to the face), text black. Together with A-03
  (white menu bar) Disk Map has no Dark chrome at all.
- Why wrong: light chrome in Dark.
- Severity: 3
- Proposal: bar face `COLOR_BTNFACE` #2D2D2D, path field `COLOR_HIGHLIGHT` #264F78 (or
  `ACTIVE_CAPTION_BK` #264F78 as in the panels' directory line) with `COLOR_HIGHLIGHTTEXT` #FFFFFF.

### A-19 Group box frames are nearly invisible (related 511 item 1)
- Where: every group box: `core-config-recycle-bin` (crop `core-config-recycle-bin-groupbox`),
  `core-config-language`, `-appearance`, `-change-drive-menu-and-drive-bar`, `-views`,
  `-command-shell`, `-security`, `-viewers`, `-alternate-viewers`, `-packers-*`, `-unpackers-*`,
  `-external-archivers-locations`; `core-dlg-changeattr`, `core-dlg-comparedirs`,
  `core-dlg-find-advanced`, `pictview-config-*`, `dbviewer-config`, `zip-config`, `sftp-config`.
  Drawn by the program (`ThemeGroupBoxSubclassProc`, `EDGE_ETCHED` in the Dark 3D pair).
- What: the frame of a group can hardly be seen; groups run into each other (Recycle Bin page: three
  groups that look like one block).
- Measured: dark line `#101010` (1.38:1 on `#2D2D2D`), light line `#464646` (1.46:1).
- Why wrong: a frame that is not seen cannot group anything. The Default look is also faint
  (`#DCDCDC` on `#F0F0F0`, 1.20:1), but there the caption text carries it.
- Severity: 2
- Proposal: a single 1-px line in `COLOR_WINDOWFRAME` #555555 (1.85:1 - visible, still quiet), or keep
  the etched pair but use `COLOR_BTNSHADOW` #1A1A1A + `COLOR_WINDOWFRAME` #555555. Use the same line
  for the separators of the pages (*Keyboard*, *Mouse*, *Sorting* headings on *Panels*), which are
  drawn with the same pair today.

### A-20 Live switch Default -> Dark leaves the Configuration window light
- Where: *Configuration* open while the theme is switched Default -> Dark; capture
  `core-live-config-to-dark`. Drawn by the program (the switch does not re-theme an open dialog's
  frame and child controls).
- What: only the page area turns dark. The title bar, the dialog face, the page tree, the button
  band and OK / Cancel / Help stay light; the page's own checkboxes and buttons keep the light style.
- Measured: face `#F0F0F0` / `#F3F3F3` (21,431 px of `#F3F3F3`), tree `#FFFFFF`, tree selection
  `#CCE8FF` family; the page `#2D2D2D`. Dark -> Default is clean (fix-log).
- Why wrong: half-light, half-dark window after a switch; the user has to close and open it again.
- Severity: 3
- Proposal: on the switch, send the dark re-theme to every open top-level window of the thread
  (`ThemeApplyChildEnumProc` over the dialog, `DwmSetWindowAttribute` for the title bar, a full
  `RedrawWindow` with `RDW_FRAME | RDW_ALLCHILDREN`).

### A-21 Disabled combo box text is darker than every other disabled text
- Where: *Configuration > General*, "When a new version is found: Notify me only" (crop
  `core-config-general-disabled`); disabled combos in `core-config-viewers` / `-alternate-viewers`
  (External viewer), `core-dlg-find-advanced` (*KB*, *day*), `zip-config` (self-extractor language).
  Drawn by Windows (`DarkMode_CFD` combo).
- What: the disabled combo's text is a dark grey that almost vanishes. The disabled label above it is
  lighter.
- Measured: text ≈ `#646464` on `#333333` = 2.14:1; disabled label `#969696` on `#2D2D2D` = 4.66:1.
- Why wrong: two disabled-text greys next to each other; the combo value cannot be read.
- Severity: 2
- Proposal: disabled text everywhere `COLOR_GRAYTEXT` #969696 (the 511 rule for disabled menu items);
  the combo's face may stay #333333 (4.2:1).

### A-22 Renamer preview: the "New Name" column is dark grey on grey
- Where: *Batch Rename*, the preview list, column *New Name* (x 208-260, rows y 394-442); capture
  `renamer-dlg`. Drawn by the program (the list's custom draw for "name unchanged"). The Default capture
  has no rows, so the Default look could not be compared.
- What: the new names (one.txt, three.txt, two.txt) are dark grey on the list background.
- Measured: text peak `#6D6D6D` on `#383838` = 2.27:1.
- Why wrong: low contrast for content the user must read before renaming.
- Severity: 2
- Proposal: if the grey means "unchanged", use `COLOR_GRAYTEXT` #969696 (3.96:1 on #383838); a changed
  name `COLOR_WINDOWTEXT` #F0F0F0.

### A-23 Colour samples show the light scheme while Dark is active
- Where: *Configuration > Colors* ("ABC" samples for Normal / Focused / Selected ..., both groups) and
  *Configuration > Internal Viewer* (Normal / Selected text colour); captures `core-config-colors`,
  `core-config-internal-viewer`. Drawn by the program.
- What: the samples are white boxes with black / red text (the *Tandem Commander* light scheme), while
  the panels and the viewer use the Dark palette (`#202020` / `#1E1E1E`).
- Measured: sample fill `#FFFFFF` / `#E8E8E8` on the `#2D2D2D` page.
- Why wrong: white blocks on a dark page that also do not show the colours the user sees. This may be
  by design (the page edits the stored scheme, Dark has a fixed palette); the coordinator should
  decide. If by design, the page should say that Dark uses its own colours.
- Severity: 2
- Proposal: in Dark show the Dark panel / viewer colours (`THEME_DARK_PANEL_COLORS`,
  `THEME_DARK_VIEWER_COLORS`), or show the samples with a note, or disable them.

---

## Consistency

The control kinds whose look differs between windows (measured in the before captures):

| Control | Looks found | Where |
|---|---|---|
| Checkbox, checked | `#60CDFF` accent box (system) · `#264F78` + white check (Git Client main window) · Default-blue `#005FB8` (list-view state images) · black strip (Confirmations) | A-07, A-08, A-01 |
| Checkbox, unchecked | `#AAAAAA` border on `#242424` (button) · `#F3F3F3` white box (list-view) · invisible (Confirmations) | A-07, A-08, A-01 |
| Radio | grey ring `#969696`-family, dot `#F0F0F0` (core subclass) - the same everywhere seen | - (fine; checkboxes should follow it) |
| Field border (edit / combo / list / tree) | `#9B9B9B` (edit, combo) · `#828790` (tree, Find result list) · `#828790` + white inner `#FFFFFF` (list boxes, list-views) | A-10 |
| Focus | white `#FFFFFF` frame (edit, combo, default button) · `#0078D4` frame (list-view) · `#60CDFF` frame (tree) · dotted white (core lists, DB Viewer *Font* button) · none (drop-list combo: `core-config-panels-combo-focused` = rest, also in Default) | A-09, A-11, A-12 |
| Selection | `#264F78` (menus, panel progress) · `#0078D7` (list boxes, edit text) · `#2D4960` (list-views) · `#626262` (Configuration tree) · `#3A3A3A` (panel focus) · `#B6BED2` (DB Viewer) | A-11, A-17 |
| Push button | face `#333333`, border `#9B9B9B`, default `#FFFFFF`; Git Client's own buttons the same | A-12 |
| Group box / page separator | etched `#101010` + `#464646` (1.4:1) | A-19 |
| Menu bar | dark `#2D2D2D` (core, Find, Code View, MD View, Git Client, PictView, DB Viewer, Renamer) · white native (PE Viewer, File Comparator, Disk Map) | A-03 |
| Row under the menu bar | `#2D2D2D` (Git Client) · `#F0F0F0` (Code View, MD View, PE Viewer, File Comparator, Disk Map) | A-04 |
| Popup menu | core `PopupMenuClass`: frame `#1A1A1A`, etched separator, white arrows · owner-drawn viewers: frame `#A0A0A0`, flat `#3A3A3A` separator, black arrows · native: light | A-05, A-06, A-03 |
| Spin / up-down | dark (Appearance *Thumbnails*, FTP fields) · light `#F3F3F3` (Find Advanced, date / time pickers) | A-13 |
| Scrollbar | dark everywhere except the Undelete disk list (light) | A-15 |
| Status bar | dark (main window, Find, PictView, Code View) · light (Registry Search) | A-16 |
| Tab strip | core panel tabs (flat, selected `#3A3A3A`-family) · plug-in sheets PictView / FTP / File Comparator (boxed tabs, inactive `#262626` + `#AAAAAA` text, selected `#2D2D2D` + `#F0F0F0`, border `#464646`) · Git Client options (flat text tabs with an underline) | three styles; the sheet tabs are readable (6.5:1 inactive); the difference is a design choice, not a defect of Dark |
| Disabled text | `#969696` (labels, menus) · ≈`#646464` (disabled combo) | A-21 |
| Dialog surface | `#2D2D2D` everywhere except *About* (brand navy `#0A1424`, frame `#646464`) | About is a brand surface, readable; not reported as a defect |

Windows-drawn vs program-drawn, in short: A-03, A-04, A-07, A-08, A-09, A-10, A-11, A-12, A-13, A-15,
A-16, A-21 are parts Windows draws (native menus, non-client line, themed common controls); the fix
is to style them (theme class, system colours, owner-draw or `WM_NCPAINT`). A-01, A-02, A-06
(separator), A-14 (colours), A-17, A-18, A-19, A-20, A-22, A-23 are drawn by the program and its
plug-ins. A-05 is a mix: the program's `WM_DRAWITEM` leaves the arrow to Windows.

## Related 511 items

1. **dark-theme-group-box-frames-are-nearly-invisible** - confirmed, A-19. Measured `#101010` (1.38:1)
   and `#464646` (1.46:1) on `#2D2D2D` on 14 *Configuration* pages and the dialogs listed. On the
   Recycle Bin page the three option groups cannot be told apart. Proposal: one `COLOR_WINDOWFRAME`
   #555555 line (1.85:1), and the same line for the page heading separators. Severity 2.
2. **dark-theme-pictview-zoom-dialog-combo-box-shows-a-white** - confirmed, but not a PictView
   problem. It is the common focused-field rule (A-09). `pictview-dlg-zoom` rest `#9B9B9B`,
   `pictview-dlg-zoom-combo-focused` focused `#FFFFFF` + `#0078D7` text selection. The same white frame
   is on every focused edit / combo in the core and the plug-ins. Fix it once in the field rule
   (focused border `COLOR_HOTLIGHT` #66B2FF, selection `COLOR_HIGHLIGHT` #264F78), not in PictView.
3. **dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do** - the captures are at 96 DPI only, so
   DPI scaling cannot be judged from them. At 96 DPI the sheet tab strips of PictView, FTP and File
   Comparator (`pictview-config-*`, `ftp-config-1/5/6`, `filecomp-config-0-general`) look sound. Inactive
   tabs `#262626` with `#AAAAAA` text (6.5:1), the selected tab `#2D2D2D` with `#F0F0F0` text, border
   `#464646`. The selected tab joins the page without a bottom line. No tab shows an icon in these
   sheets, so the icon inset cannot be seen at all. The selected tab does not visibly grow at 96 DPI.
   The item stays as a check owed at 125 / 150 / 200 % (a person step or a probe at another DPI); the
   captures do not show a defect.

## Summary

23 findings: severity 5: 1 (A-01) · 4: 1 (A-02) · 3: 15 (A-03, A-04, A-05, A-07, A-08, A-09, A-10,
A-11, A-13, A-14, A-15, A-16, A-17, A-18, A-20) · 2: 6 (A-06, A-12, A-19, A-21, A-22, A-23).

Most important:
1. **A-01** - *Configuration > Confirmations*: the confirmation checkboxes are a solid black strip in
   Dark; the user cannot see or check which confirmations (delete, overwrite) are on.
2. **A-02** - *Change Drive Menu and Drive Bar*: the drive letters of the visible-drives control are
   `#F0F0F0` on `#F0F0F0`; the control cannot be read.
3. **A-07 / A-09 / A-11 together** - the accent-coloured checkboxes, white focus frames and four
   selection colours make one "Dark controls" rule set necessary (checkbox, field border / focus,
   selection all from `COLOR_HIGHLIGHT` #264F78, `COLOR_GRAYTEXT` #969696, `COLOR_HOTLIGHT` #66B2FF).

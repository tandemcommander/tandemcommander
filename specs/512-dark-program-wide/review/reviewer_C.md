# Reviewer report C - feature 512, Dark theme (before captures)

Material: `probe/captures_before/` (345 Dark + 346 Default captures, `index.tsv`), the *Material*
section of `fix-log.md`. Colours were sampled from the PNG files with PIL; contrast is the WCAG 2
ratio. "Face" = `COLOR_BTNFACE` #2D2D2D, "input" = `COLOR_WINDOW` #383838. Every capture of the
index was looked at (contact sheets, then full size / zoomed crops of anything suspicious).

**Who draws it.** Each finding says whether the wrong pixels come from the program's own drawing
(owner-draw, custom paint, the core's popup menu, colours the program picks) or from Windows
(native menus, the non-client edge of a control, the visual style of a common control the program
did not switch to a dark theme). For the Windows-drawn ones the program still owns the fix
(choose the dark theme or draw it itself) - they are listed because the user sees them in Dark.

**Not reported (capture artefacts or out of scope, as the brief says):** the 2-3-row plain captures
of the native owner-drawn popups (judged on `-surface` / `-wmprint`); the blank page of
`core-live-config-to-dark` page body; `core-config-viewers-and-editors` (hint text only); File
Comparator configuration pages 1-2 (NOT DRIVEN in Dark - the next item's repaint block);
`core-menu-files-new` and `-parent` are 1x1 px (nothing to judge); `ftp-config-0-general` and
`ftp-config-3-operations-1` lack the tab strip in both themes; all seven `gitclient-config-*`
captures show the *General* tab (or a blank page) - the History, Diff, Commit, Remotes, Passwords
and Advanced pages of Git Client's options were **not reviewed** (the probe did not switch the
Git Client's own tab control); the Code View / MD View text areas show the maintainer's light colour
scheme; the `StretchBlt` / `WM_PAINT - 1: t1=...` boxes in Disk Map are in both themes (a Debug
build trace, not a theme defect - worth a look separately).

---

### C-01 Configuration > Confirmations: the tree's checkboxes are a black bar - the state of every confirmation is invisible
- Where: *Configuration > Confirmations*, the tree "Confirm on" / "Show message" (the program's
  tree with checkbox state images); captures: `core-config-confirmations__dark.png` (Default
  control: `core-config-confirmations__default.png`).
- What: where Default shows a checked / unchecked checkbox in front of each of the ~25 rows
  ("File or directory delete", "Non-empty directory delete", ...), Dark shows one solid black
  column (x 265-290 of the capture) - no box, no check mark. The user cannot see which
  confirmations are on, and cannot see what a click toggled.
- Measured: the checkbox column is #000000 (2970 px of the column sample), the tree background
  #383838; check mark contrast against the black: none (no mark drawn). Default: checked boxes
  #005FB8 with a white mark, unchecked boxes outlined, on white.
- Why wrong: a function (setting safety confirmations) loses its state display in Dark; black
  blocks are also a foreign element in the palette. The state image list is evidently drawn with
  a black mask / background colour that the dark tree does not replace.
- Severity: 5 (the settings cannot be read or set reliably in Dark; workaround: switch to Default
  theme to change them). Please confirm on the live screen - the Default capture by the same
  method shows the boxes, so this is not a capture method artefact.
- Proposal: draw the tree's state images as the Dark checkbox of the program (see C-05): unchecked
  = box border #969696 (`COLOR_GRAYTEXT`) on #383838 (`COLOR_WINDOW`), checked = box #264F78
  (`COLOR_HIGHLIGHT`) with a #F0F0F0 mark; tree background stays #383838.

### C-02 Configuration > Change Drive Menu and Drive Bar: the drive letters of "Select drives that should be visible" are invisible (light text on light boxes)
- Where: *Configuration > Change Drive Menu and Drive Bar*, the letter strip "Select drives that
  should be visible" (the program's own drive-letter control); captures:
  `core-config-change-drive-menu-and-drive-bar__dark.png` (Default:
  `core-config-change-drive-menu-and-drive-bar__default.png`).
- What: each selected (visible) drive is drawn as a #F0F0F0 box, and the letter in it is drawn in
  #F0F0F0 too - the strip shows 24 blank light squares with no letter. The unselected letters
  "y: z:" area is empty dark. The strip below ("followed by separator") shows grey letters on dark
  (readable).
- Measured: box #F0F0F0, letter #F0F0F0 -> 1.00:1 (zoomed crop: no glyph pixels at all in a box);
  gaps between boxes #383838. Frame of the strip #828790 + inner #FFFFFF (see C-09).
- Why wrong: light blocks in dark chrome, and the text is unreadable - the user cannot tell
  which box is which drive.
- Severity: 5 (the setting cannot be read in Dark; workaround: Default theme).
- Proposal: selected drive = #264F78 (`COLOR_HIGHLIGHT`) box with #FFFFFF
  (`COLOR_HIGHLIGHTTEXT`) letter (8.50:1); unselected = #383838 with #F0F0F0 letter; strip frame
  as C-09.

### C-03 Code View, MD View, Git Client: black submenu arrows in the menus
- Where: menu-bar popups of Code View (*View > Color Scheme / Encoding*), MD View (*View > Color
  Scheme / Page Width*), Git Client (*File > Recent Repositories*, *Repository > Git LFS*,
  *Actions > Resolve Conflicts* - disabled); captures: `codeview-menu-view-surface__dark.png`,
  `mdview-menu-view-surface__dark.png`, `gitclient-menu-file-surface__dark.png`,
  `gitclient-menu-repository-surface__dark.png`, `gitclient-menu-actions-surface__dark.png` (and
  their `-wmprint` twins). Program-drawn (owner-draw items of a native #32768 popup; Windows draws
  the arrow with the menu text colour the DC is left with).
- What: on a row that is not selected the submenu arrow is black; on the selected row it is white.
  The disabled *Resolve Conflicts* arrow is black too.
- Measured: arrow #000000 on #2D2D2D -> 1.52:1 (Default: #282828 on #F9F9F9, 14:1). Selected
  row: arrow #FFFFFF on #264F78.
- Why wrong: nearly invisible glyph on the dark face; the core's own popups (`core-menu-left`,
  `pictview-menu-1`) draw the arrow #F0F0F0.
- Severity: 3.
- Proposal: arrow #F0F0F0 (`COLOR_MENUTEXT`) on a normal row, #FFFFFF (`COLOR_HIGHLIGHTTEXT`) on the
  selected row, #969696 (`COLOR_GRAYTEXT`) on a disabled row - the same as the core popup menu.

### C-04 Code View and MD View: a 1-px light line between the menu bar and the content
- Where: Code View and MD View windows, the row directly under the menu bar; captures:
  `codeview-window__dark.png`, `codeview-window-surface__dark.png`, `mdview-window__dark.png`,
  `mdview-window-surface__dark.png`; maintainer's `codeview_2.png`. Windows draws it (the
  non-client line under a native menu bar), the program does not paint over it.
- What: a full-width light line at y 50 under the dark menu bar (y 40-49 #2D2D2D). Git Client has
  no such line (`gitclient-window__dark.png`, row #2D2D2D).
- Measured: #F0F0F0 over 984 px, on a #2D2D2D bar -> 12.08:1.
- Why wrong: a light edge in dark chrome, and Git Client (same kind of window) shows it can be
  avoided.
- Severity: 3.
- Proposal: paint the line #2D2D2D (`COLOR_MENUBAR`), or #1A1A1A (`COLOR_BTNSHADOW`) if a divider
  is wanted, exactly as Git Client does.

### C-05 Checked checkboxes in dialogs are the Windows accent #60CDFF, not the palette
- Where: every dialog checkbox of the core and of the plug-ins that use the program's dark
  checkbox: *Configuration* (General, Panels, Appearance, Drives, History, Tabs, Main Window,
  Tree View, Internal Viewer, ...), Copy/Find/Compare Directories/Change Attributes/Find
  Advanced/Plugins Manager, 7-Zip, Checksum, Code View, MD View, UnISO, ZIP, SFTP, FTP pages,
  PictView pages, File Comparator *General*, Git Client options; captures:
  `core-config-general-checkbox-checked__dark.png`, `core-config-general__dark.png`,
  `core-config-colors__dark.png` (tri-state boxes), `core-dlg-comparedirs__dark.png`,
  `zip-config__dark.png`, `gitclient-config-1-page1__dark.png`.
- What: the checked box is filled light cyan-blue with a dark check mark; the tri-state "don't
  care" boxes of *Colors* and *Find > Advanced* are the same cyan with a dash.
- Measured: fill #60CDFF (with #5DC3F2 edge) on #2D2D2D -> 7.66:1; mark dark (#2D2D2D-ish).
  Unchecked: border #AAAAAA, fill #242424. Git Client's own main-window checkbox ("Show Remote
  Branches", `gitclient-window__dark.png`): fill #264F78, mark #FFFFFF.
- Why wrong: the brightest non-text element of every dialog and a system accent colour outside
  the palette - the maintainer's complaint (3). Inconsistent with Git Client's checkbox, with the
  list-view checkboxes (C-06) and with selections (#264F78).
- Severity: 3.
- Proposal: checked = box #264F78 (`COLOR_HIGHLIGHT`) with border #969696 (`COLOR_GRAYTEXT`,
  4.66:1 on the face - the box outline keeps a 3:1 non-text contrast) and mark #F0F0F0 (7.45:1 on
  the box); unchecked = border #969696, fill #383838 (`COLOR_WINDOW`); indeterminate = #264F78 box
  with a #F0F0F0 dash; disabled = border #555555 (`COLOR_WINDOWFRAME`), mark #969696.

### C-06 List-view checkboxes use the light Windows style: white unchecked boxes, #005FB8 checked boxes
- Where: list views with checkboxes - *Configuration > Views* (Available Columns), *Configuration >
  Hot Paths*, *Configuration > Icon Overlays*; captures: `core-config-views__dark.png`,
  `core-config-hot-paths__dark.png`, `core-config-icon-overlays__dark.png`. Windows draws them
  (the list view's state images come from the light visual style).
- What: an unchecked item ("Separated Extension", "DOS Name (8.3)", "Type") shows a white filled
  box on the dark row; a checked item shows a dark-blue box with a white mark.
- Measured: unchecked box #F3F3F3 (border #626262) on #383838 -> 10.57:1 (a light block);
  checked box #005FB8 on #383838 -> 1.86:1.
- Why wrong: white blocks in a dark list; a third checkbox look next to C-05 (#60CDFF) and Git
  Client (#264F78).
- Severity: 3.
- Proposal: the same checkbox as C-05 (unchecked #383838 with #969696 border, checked #264F78 with
  #F0F0F0 mark), drawn as the list's state image list in Dark.

### C-07 Focused edit and editable combo box get an almost white border
- Where: every single-line edit and every editable combo box when focused: *Configuration >
  General* ("2" seconds), *Find* ("Named"), *Code View Configuration* ("Font"), *Registry Editor
  Configuration*, *Renamer Advanced Options*, *SFTP Configuration*, *Undelete Configuration*,
  *PictView > Zoom To* (combo, related item 2); captures:
  `core-config-general-edit-focused-crop__dark.png`, `core-config-general-edit-focused-surface__dark.png`,
  `core-dlg-find__dark.png`, `codeview-config__dark.png`, `regedt-config__dark.png`,
  `pictview-dlg-zoom-combo-focused__dark.png`, `sftp-config__dark.png`.
- What: the 1-px border of the control jumps from mid grey to white when the control gets focus.
- Measured: rest #9B9B9B (4.96:1 on #2D2D2D), focused #FFFFFF (13.77:1). Default: rest #838383,
  focused accent #0067C0 / #0078D4 (a colour change, not a brightness jump to white).
- Why wrong: a near-white frame is the brightest edge in the dialog - the maintainer's complaint
  (3); the PictView Zoom combo (related item 2) is the same defect and needs the same rule.
- Severity: 3.
- Proposal: one rule for edit, editable combo and drop-down list: rest border #555555
  (`COLOR_WINDOWFRAME`), hot border #969696, focused border #969696 (`COLOR_GRAYTEXT`, 4.66:1 on
  the face, visibly different from rest) - optionally plus a 1-px #264F78 (`COLOR_HIGHLIGHT`)
  inner line; never #FFFFFF. Fill #383838 (`COLOR_WINDOW`).

### C-08 Selected text in edits and combo boxes is the Windows accent blue #0078D7
- Where: every edit with selected text: Copy, Move, Change Directory, Select, Unselect, Pack
  ("left"), Calculate Occupied Space ("4096"), Find ("*.*"), Renamer ("*.*"), Code View
  Configuration ("Consolas"), FTP *Advanced* ("4096"), PictView Zoom ("100"), *Configuration >
  General* ("2"); captures: `core-dlg-copy__dark.png`, `core-dlg-changedir__dark.png`,
  `core-dlg-select__dark.png`, `core-dlg-occupied__dark.png`, `core-dlg-find__dark.png`,
  `renamer-dlg__dark.png`, `codeview-config__dark.png`, `ftp-config-5-advanced__dark.png`,
  `pictview-dlg-zoom-combo-focused__dark.png`, `core-config-general-edit-focused-crop__dark.png`.
  Windows draws it (the edit control's own selection colour).
- What: the selection highlight is a saturated light blue with white text.
- Measured: #0078D7 on #383838 -> 2.61:1; text #FFFFFF on #0078D7 4.50:1.
- Why wrong: off-palette; the panels, menus and Git Client select with #264F78.
- Severity: 2.
- Proposal: selection #264F78 (`COLOR_HIGHLIGHT`) with #FFFFFF (`COLOR_HIGHLIGHTTEXT`, 8.50:1).

### C-09 List boxes have a light frame: #828790 outer line + a white inner line
- Where: every list box and the "editable list box" of the program: *Configuration* -
  Alternate Viewers, Viewers, Editors, Colors (Masks Priority List), Archives Associations in
  Panels, Packers / Unpackers in Pack / Unpack Dialog Box, User Menu, External Archivers
  Locations, Change Drive Menu letter strips; *Portable Executable Viewer Configuration* (both
  lists); *FTP > Servers*; *Connect to FTP Server* and *Connect to SFTP Server* (Bookmarks);
  captures: `core-config-colors__dark.png`, `core-config-alternate-viewers__dark.png`,
  `core-config-user-menu__dark.png`, `core-config-external-archivers-locations__dark.png`,
  `peviewer-config__dark.png`, `ftp-config-7-servers__dark.png`, `ftp-dlg-connect__dark.png`,
  `sftp-dlg-connect__dark.png`. Windows draws it (the light-style non-client border of the list
  box: #828790 + the 1-px client pad that stays white).
- What: the list is framed by a mid-grey line and, inside it, a white 1-px line on all four sides.
- Measured: outer #828790 (3.82:1 on #2D2D2D), inner #FFFFFF next to the #383838 list body
  (13.77:1 on the face). Default: the same #828790 + #FFFFFF, invisible there because the body is
  white.
- Why wrong: a white rectangle around every list - a light frame in dark chrome; the Configuration
  tree next to it has #828790 only, the list views have no white line.
- Severity: 3.
- Proposal: list frame 1 px #555555 (`COLOR_WINDOWFRAME`), the pad #383838 (`COLOR_WINDOW`), i.e.
  the same frame as the edits at rest (C-07).

### C-10 List box selection is the Windows accent #0078D7
- Where: list boxes: *External Archivers Locations* ("7-Zip console program"), *PE Viewer
  Configuration* ("File type"), *FTP > Servers* ("UNIX1"), *Connect to FTP Server* / *SFTP*
  ("Quick Connect"); captures: `core-config-external-archivers-locations__dark.png`,
  `peviewer-config__dark.png`, `ftp-config-7-servers__dark.png`, `ftp-dlg-connect__dark.png`,
  `sftp-dlg-connect__dark.png`.
- What: the selected row is filled with saturated accent blue.
- Measured: #0078D7 (859 px of the row) on #383838 -> 2.61:1, text #FFFFFF 4.50:1.
- Why wrong: off-palette; inconsistent with panels / menus (#264F78), list views (C-12) and tree
  (C-11).
- Severity: 2.
- Proposal: #264F78 (`COLOR_HIGHLIGHT`) with #FFFFFF text; a focused row may add a 1-px #969696
  focus rectangle.

### C-11 Configuration tree: selection is grey #626262 with a #60CDFF accent frame
- Where: the page tree on the left of *Configuration* (all 30 pages); captures:
  `core-config-colors__dark.png` (row "Colors"), every `core-config-*__dark.png`. Windows draws it
  (the tree's dark visual style).
- What: the selected page is a light-grey bar framed by a 1-px cyan line.
- Measured: fill #626262 (1.92:1 on #383838), frame #60CDFF (7.66:1 on #2D2D2D).
- Why wrong: a fourth selection look; the cyan frame is the same system accent as C-05.
- Severity: 2.
- Proposal: selected = #264F78 with #FFFFFF text when the tree has focus; without focus #3A3A3A
  (`COLOR_3DLIGHT`, the panels' "focused" fill) with #F0F0F0 text; no accent frame.

### C-12 List views: selection #2D4960 with a #0078D4 frame
- Where: *Plugins Manager* (row "7-Zip"), *Undelete* disk list (row "C:\"), *Verify MD5*,
  *Calculate Checksums*; captures: `core-dlg-pluginsmgr__dark.png`, `undelete-dlg-restore__dark.png`,
  `checksum-dlg-verify__dark.png`, `checksum-dlg-calculate__dark.png`. Windows draws it (dark
  Explorer list-view style).
- What: the selected row is a muted blue with a bright blue 1-px frame.
- Measured: fill #2D4960 (1.25:1 on #383838), frame #0078D4.
- Why wrong: close to, but not, the palette selection; frame is the accent.
- Severity: 2.
- Proposal: #264F78 fill, #FFFFFF text, no accent frame (focus = 1-px #969696 dotted or solid).

### C-13 Group box frames are nearly invisible (#101010 on #2D2D2D)
- Where: every group box - *Configuration > Recycle Bin, Language, Appearance, Change Drive Menu,
  Views, Command Shell, Security, Viewers, Alternate Viewers, Archivers pages*; *Find > Advanced
  Options*; *ZIP* ("When SFX language changes"); *SFTP* ("Permissions column"); *PictView
  Configuration* pages; *Database Viewer Configuration*; *Undelete*; captures:
  `core-config-recycle-bin-groupbox__dark.png`, `core-config-recycle-bin__dark.png`,
  `core-config-appearance__dark.png`, `zip-config__dark.png`, `sftp-config__dark.png`,
  `pictview-config-0-appearance__dark.png`, `undelete-dlg-restore__dark.png`. Related item 1.
- What: the group frame is a 1-px black-ish line that almost merges with the face; the groups read
  as loose text.
- Measured: #101010 (`COLOR_3DDKSHADOW`) on #2D2D2D -> 1.38:1 (Default #DCDCDC on #F0F0F0 1.20:1 -
  Default is subtle too, but there the white label background and the light page make the box
  readable).
- Why wrong: the frame is darker than the face while every other Dark edge (separators settled in
  511: etched #1A1A1A / #464646) uses the pair; group boxes look different from separators of
  the same dialog.
- Severity: 3.
- Proposal: draw the group frame as the etched pair of the 511 separators: #1A1A1A
  (`COLOR_BTNSHADOW`) + #464646 (`COLOR_BTNHIGHLIGHT`) one pixel inside, or a single #555555
  (`COLOR_WINDOWFRAME`, 1.85:1) line - the same choice as the separators so both look alike.

### C-14 Up-down (spin) buttons are light
- Where: spin buttons next to edits and time pickers: *Change Attributes* (three time pickers),
  *Find > Advanced Options* (File size "At least" / "At most", "Modified during", the two time
  pickers); likely also *Configuration > Appearance* (Thumbnails size); captures:
  `core-dlg-changeattr__dark.png`, `core-dlg-find-advanced__dark.png`. Windows draws them (light
  visual style of the up-down control).
- What: a light-grey two-button block with grey arrows at the right end of a dark field.
- Measured: #F3F3F3 / #F0F0F0 / #E5E5E5 (12.41:1 on #2D2D2D), arrows #9B9B9B.
- Why wrong: light blocks inside dark inputs.
- Severity: 3.
- Proposal: buttons #2D2D2D (`COLOR_BTNFACE`) with #555555 border, arrows #F0F0F0 (`COLOR_BTNTEXT`),
  disabled arrows #969696, hot #3A3A3A.

### C-15 Disabled date / time pickers draw embossed, smeared text
- Where: *Change Attributes* - "Modified", "Created", "Accessed" date and time fields (unchecked =
  disabled); *Find > Advanced Options* - "Modified from" / "To"; captures:
  `core-dlg-changeattr__dark.png` (zoom on "8:48:13"), `core-dlg-find-advanced__dark.png`.
- What: the disabled text is drawn twice with a 1-px offset (the classic "embossed" disabled
  look): a light glyph plus a grey shadow, which reads as blurred / doubled digits. Default shows
  flat grey text.
- Measured: glyph colours #A1A1A1 / #838383 with light fringes #FFE8B9 / #B9E8FF on #383838 (the
  shadow #838383 3.09:1, the highlight 4.54:1 - two overlapping images).
- Why wrong: 511 settled that disabled text in Dark is flat #969696; this control still embosses.
- Severity: 3.
- Proposal: flat #969696 (`COLOR_GRAYTEXT`) disabled text, no shadow, on #383838 (3.96:1) or on
  the face #2D2D2D (4.66:1) if a disabled field uses the face.

### C-16 Combo boxes: fill #333333 (not #383838) and disabled text #6D6D6D
- Where: drop-down list combos everywhere: *Configuration > Panels* ("As they are stored on the
  disk"), *Configuration > General* disabled "Notify me only", Pack / Unpack, 7-Zip, FTP pages;
  captures: `core-config-panels-combo-rest__dark.png`, `core-config-general-disabled__dark.png`,
  `core-dlg-pack__dark.png`, `7zip-config__dark.png`.
- What: the combo body is a third grey (#333333), neither the input colour of the edits next to
  it (#383838) nor the face; a disabled combo's text is dark grey.
- Measured: combo fill #333333, edit fill #383838; disabled combo text #6D6D6D on #333333 ->
  2.44:1, border #404040.
- Why wrong: an edit and a combo in the same row look like different materials; disabled text
  below the palette's #969696.
- Severity: 2.
- Proposal: combo body #383838 (`COLOR_WINDOW`) like edits, border as C-07; disabled text #969696
  (`COLOR_GRAYTEXT`), disabled border #404040 -> #555555 is fine.

### C-17 Code View / MD View / Git Client popups: light #A0A0A0 frame and single-line separators
- Where: the native owner-drawn popups of Code View, MD View, Git Client (all `-surface` /
  `-wmprint` captures, e.g. `codeview-menu-view-surface__dark.png`,
  `mdview-menu-view-surface__dark.png`, `gitclient-menu-file-surface__dark.png`); maintainer's
  `codeview_2.png`. The frame is the popup window's non-client border (Windows draws it); the
  separators are drawn by the program.
- What: the popup has a 1-px light-grey outline; separators are one flat line. The core's popup
  menu (main menu, Find, PictView, DB Viewer, Renamer) has a #1A1A1A outline and etched
  separators.
- Measured: frame #A0A0A0 on #2D2D2D -> 5.27:1 (core popup frame #1A1A1A, 1.26:1); separator
  #3A3A3A single line (core: #1A1A1A + #464646). The selection bar is inset 3 px and has a
  2-tone #264F78 / #264E78 edge (harmless).
- Why wrong: a light edge around dark menus and two different popup looks in one program.
- Severity: 2.
- Proposal: frame #1A1A1A (`COLOR_BTNSHADOW`) as the core popup; separators the etched pair
  #1A1A1A / #464646 (as settled in 511).

### C-18 PE Viewer, File Comparator, Disk Map: light native menu bar and light popups in Dark
- Where: the menu bars and every popup of PE Viewer, File Comparator, Disk Map; captures:
  `peviewer-window__dark.png`, `filecomp-window__dark.png`, `diskmap-window__dark.png`, all
  `peviewer-menu-*`, `filecomp-menu-*`, `diskmap-menu-*` captures (e.g.
  `filecomp-menu-view-surface__dark.png`). Windows draws them (standard menus; the windows did
  not opt into a dark menu).
- What: a white menu bar strip across the top of a dark window, and the full Windows 11 light
  popups (#F9F9F9 body, #E5E5E5 frame, black text).
- Measured: bar #FFFFFF with a #F2F2F2 bottom row (13.77:1 against the #2D2D2D / #1E1E1E window
  below); popup body #F9F9F9, frame #E5E5E5 - identical to the Default capture.
- Why wrong: the largest light surfaces left in Dark; Code View / MD View / Git Client show the
  program can paint these bars dark.
- Severity: 3.
- Proposal: menu bar #2D2D2D (`COLOR_MENUBAR`), text #F0F0F0, hot / selected #264F78; popups as the
  core popup menu (body #2D2D2D, frame #1A1A1A, text #F0F0F0, disabled #969696, etched
  separators, arrow #F0F0F0).

### C-19 Disk Map window is not themed: light path bar and light chrome
- Where: Disk Map window; captures: `diskmap-window__dark.png`, `diskmap-window-surface__dark.png`
  (identical to `diskmap-window__default.png` apart from the title bar). Program-drawn (the
  plug-in's own path bar).
- What: the path bar under the menu is the Windows light inactive-caption blue with black text,
  framed in light lines; the whole window looks the same as in Default.
- Measured: path bar #99B4D1 (6.43:1 against #2D2D2D), text #000000, edges #F0F0F0 / #FFFFFF /
  #A0A0A0. (The palette sets `COLOR_INACTIVECAPTION` = #2D2D2D, so Disk Map uses a fixed value
  rather than the system colour.)
- Why wrong: a light strip in a dark window; ignores the palette entirely.
- Severity: 3.
- Proposal: path bar #2D2D2D (`COLOR_BTNFACE`) or #264F78 when active, text #F0F0F0, separators
  #1A1A1A / #464646; the treemap content may stay as is.

### C-20 DB Viewer: the selected cell and the column header highlight are light grey-blue with white text (1.6:1)
- Where: Database Viewer grid - the "Id" header cell, the row selector and the focused cell "1"
  of the selected row; captures: `dbviewer-window__dark.png` (Default:
  `dbviewer-window__default.png`). Program-drawn.
- What: the focused cell, its column header and its row selector are filled light grey-blue, and
  the text on them is the Dark text colour (white) - "Id" and "1" are almost invisible.
- Measured: fill #B6BED2 (same as Default), text #F0F0F0 -> 1.63:1 (#FFFFFF 1.86:1). Default: dark
  text on #B6BED2.
- Why wrong: unreadable text; a light block in a dark grid; the fill is not from the palette.
- Severity: 4 (the current cell's value cannot be read; workaround: move the cursor / use Default).
- Proposal: focused cell / header / selector #264F78 (`COLOR_HIGHLIGHT`) with #FFFFFF text (8.50:1);
  the focus rectangle of the cell #969696.

### C-21 DB Viewer: light scrollbars, light sunken frame and a light rebar band separator
- Where: Database Viewer window; captures: `dbviewer-window__dark.png`. Windows draws the
  scrollbars and the client edge (light style / real system colours); the band separator is the
  plug-in's rebar.
- What: (a) the grid's vertical and horizontal scrollbars are the light Windows scrollbars; (b)
  the grid's sunken frame is drawn in the light 3D colours - a light line along the top under the
  toolbar and a white line on the right and bottom; (c) a light vertical double line between the
  menu band and the toolbar band.
- Measured: scrollbar track #F0F0F0 (12.08:1 on #2D2D2D), arrows #A4A4A4; frame top #F0F0F0 /
  #A0A0A0 / #696969, right and bottom #E3E3E3 / #FFFFFF; band separator #F0F0F0 x4 + #A0A0A0 +
  #FFFFFF. PE Viewer and File Comparator in the same Dark show dark scrollbars.
- Why wrong: light edges in dark chrome; scrollbars inconsistent with the other viewers.
- Severity: 3.
- Proposal: dark scrollbars as PE Viewer (track #171717 / #2D2D2D, thumb #555555 - #969696
  arrows); client edge in the Dark 3D pair #1A1A1A (`COLOR_BTNSHADOW`) / #464646
  (`COLOR_BTNHIGHLIGHT`); band separator #1A1A1A / #464646.

### C-22 File Comparator: the right pane's frame is light, the left pane's is dark
- Where: File Comparator window, frame around the right file view; captures:
  `filecomp-window__dark.png`, `filecomp-window-surface__dark.png`.
- What: the right view has a light left edge and a white right and bottom edge; the left view
  has the dark pair. Same kind of view, two looks side by side.
- Measured: right pane: left edge #A0A0A0, right / bottom edge #FFFFFF (13.77:1 on #2D2D2D); left
  pane: #1A1A1A / #464646.
- Why wrong: a white line along the bottom and right of the window; inconsistent panes.
- Severity: 2.
- Proposal: both panes #1A1A1A / #464646 (the Dark 3D pair); if the right edge marks the active
  pane, mark it with #264F78 instead of white.

### C-23 Registry Editor > Search Windows Registry: light status bar
- Where: *Windows Registry Search* dialog, the status line at the bottom ("Enter string, decimal
  number or hexadecimal number prefixed by 0x..."); captures: `regedt-dlg-find__dark.png`.
  Windows draws it (a status bar control with the light style).
- What: a full-width light strip with black text under a dark dialog.
- Measured: #F0F0F0 with #000000 text and #FFFFFF edges (strip 12.08:1 against the face).
- Why wrong: light chrome; the core and Git Client status bars are dark.
- Severity: 3.
- Proposal: status bar #2D2D2D (`COLOR_BTNFACE`), text #F0F0F0, top divider #1A1A1A / #464646, size
  grip dots #969696.

### C-24 Undelete: light horizontal scrollbar under the disk list
- Where: *Undelete > Select disk to analyze* list; captures: `undelete-dlg-restore__dark.png`.
  Windows draws it.
- What: a light horizontal scrollbar (with a grey thumb line) across the bottom of the dark list.
- Measured: #F0F0F0 track, #858585 thumb (identical to Default).
- Why wrong: light chrome inside a dark list; Registry Search and Checksum lists in the same
  build have dark scrollbars.
- Severity: 2.
- Proposal: the dark scrollbar of the other lists (track #171717, thumb #555555 / arrows #969696).

### C-25 Renamer: the "New Name" column text is dark grey on dark (2.3:1)
- Where: *Batch Rename* preview list, column "New Name" (names unchanged by the rule); captures:
  `renamer-dlg__dark.png` (the Default capture shows no rows - no control).
- What: the new names are drawn in a dark grey that is hard to read on the list background.
- Measured: text ~#6D6D6D (stems) on #383838 -> 2.27:1.
- Why wrong: below the palette's grey text #969696 (3.96:1 on #383838) - a colour chosen for a white
  list was kept.
- Severity: 3.
- Proposal: unchanged / dimmed names #969696 (`COLOR_GRAYTEXT`); changed names #F0F0F0.

### C-26 Default push button frame is almost white
- Where: the default button of every dialog (OK / Connect / Close): Copy, Move, Create
  Directory, Change Attributes, Find Advanced, all *Configuration* pages, plug-in configurations;
  captures: `core-dlg-copy__dark.png` (OK), `core-dlg-pack__dark.png`, `sftp-dlg-connect__dark.png`.
  Program-drawn (the program's dark push button).
- What: the default button's rounded border is near white; other buttons have a mid-grey border.
- Measured: default border #E5E5E5 on #333333 -> 10.03:1; normal border #8B8B8B -> 3.71:1; fill
  #333333.
- Why wrong: the same "near-white edge" as C-07; it pulls the eye in every dialog.
- Severity: 2.
- Proposal: default / focused button border #969696 (`COLOR_GRAYTEXT`, 4.66:1) and fill #383838
  (`COLOR_WINDOW`) so it still stands out; normal buttons keep the #8B8B8B border on #333333 (or
  #555555 `COLOR_WINDOWFRAME` if the edits move to #555555 at rest, C-07). Same rule as C-07: focus
  = #969696, never white.

### C-27 Live switch Default -> Dark leaves Configuration's frame, tree and buttons light
- Where: *Options > Theme > Dark* while *Configuration* is open; captures:
  `core-live-config-to-dark__dark.png` (the main window behind, `core-live-main-to-dark__dark.png`,
  switches fully).
- What: only the page area turns dark; the dialog's title bar, face, the page tree, the separator
  line and OK / Cancel / Help stay light; on the page the disabled checkboxes and *Change Icon...*
  stay light too.
- Measured: dialog face / tree #F0F0F0 / #FFFFFF next to the dark page #2D2D2D / #383838 (274204
  pixels differ from the Default capture - all inside the page). Dark -> Default is clean
  (fix-log).
- Why wrong: half-light dialog until it is reopened.
- Severity: 3.
- Proposal: on the theme change, re-theme and repaint the whole Configuration dialog (frame, tree,
  buttons, the current page), the same as the reverse direction already does.

### C-28 DB Viewer menu: the First / Last icons are dark blue on dark (1.25:1)
- Where: DB Viewer, menu 1 > submenu of row 3 (Previous / Next / First / Last); captures:
  `dbviewer-menu-1-sub-row3__dark.png` (Default: `dbviewer-menu-1-sub-row3__default.png`).
  Program-drawn (the plug-in's legacy bitmaps in the core popup).
- What: the "First" and "Last" arrows are navy on the dark face and nearly vanish.
- Measured: #00309C on #2D2D2D -> 1.25:1.
- Why wrong: a light-theme bitmap left unchanged in Dark.
- Severity: 1.
- Proposal: a Dark variant of the bitmap (glyph #66B2FF `COLOR_HOTLIGHT` or #F0F0F0), or the
  Fluent 2 icon set's dark arrows.

---

## Consistency

Control kinds whose looks differ across windows in Dark (the target in palette terms after each):

- **Checkbox** - four looks: dialog #60CDFF fill + dark mark (C-05); list view #F3F3F3 unchecked /
  #005FB8 checked (C-06); Git Client main window #264F78 + white mark; Configuration >
  Confirmations tree - black, no box (C-01). Target: #264F78 box, #969696 border, #F0F0F0 mark.
- **Selection** - six colours: panels / menus / Git Client #264F78; edit text #0078D7 (C-08);
  list box #0078D7 (C-10); list view #2D4960 + #0078D4 frame (C-12); tree #626262 + #60CDFF frame
  (C-11); DB Viewer #B6BED2 (C-20). Target: #264F78 / #FFFFFF everywhere.
- **Input frame** - edit rest #9B9B9B / focused #FFFFFF; combo #9B9B9B; list box #828790 + white
  (C-09); tree #828790; list view none. Target: one frame (#555555 rest, #969696 focus).
- **Input fill** - edits #383838, combos #333333 (C-16), lists #383838.
- **Push button** - two families: rounded (#8B8B8B border, default #E5E5E5, fill #333333) and the
  flat 3D "menu buttons" (*Options ▾*, *More ▾*, *Add ▸*, browse ▸, *Font ▸*, *Change ▸*,
  *Other ▸*, *Rename ▾*) with #1A1A1A / #555555 edges and square corners (`core-dlg-copy__dark.png`,
  `core-dlg-comparedirs__dark.png`, `renamer-dlg__dark.png`, `dbviewer-config__dark.png`,
  `ftp-config-7-servers__dark.png`). In Default the two are also different, so this is mild; if
  touched, the menu buttons should take the rounded border of the others.
- **Up-down** - light (C-14) next to dark edits.
- **Group box** - #101010 frame (C-13) while separators of the same pages are the etched pair.
- **Popup menu** - core popup (#1A1A1A frame, etched separators, light arrows); viewer owner-draw
  popups (#A0A0A0 frame, flat #3A3A3A separators, black arrows - C-03, C-17); native light popups
  of PE Viewer / File Comparator / Disk Map (C-18).
- **Menu bar** - core / PictView / DB Viewer / Renamer / Git Client dark without a line; Code View
  / MD View dark with a #F0F0F0 line under it (C-04); PE Viewer / File Comparator / Disk Map white
  (C-18).
- **Scrollbar** - dark (panels, PE Viewer, File Comparator, Registry Search, Checksum lists, Find)
  vs light (DB Viewer C-21, Undelete C-24).
- **Status bar** - dark (main window, Code View, PictView, Git Client) vs light (Registry Search
  C-23).
- **3D frame of a view** - dark pair (most) vs light system 3D (DB Viewer C-21, File Comparator
  right pane C-22).
- **Tab strip** - property sheets (FTP, PictView, File Comparator): dark, unselected #262626 with
  #AAAAAA text, selected #2D2D2D joined to the page, edges #464646 - consistent among themselves;
  Git Client uses its own underline tabs (by design, fine).
- **Disabled text** - flat #969696 in menus (511) but embossed in date / time pickers (C-15) and
  #6D6D6D in disabled combos (C-16).
- **Title bar (Windows draws)** - resizable plug-in windows (*Calculate Checksums*, *Verify MD5*,
  *Batch Rename*, *Windows Registry Search*) get a warm-tinted caption #281D1A / #271D1D, Code View
  #211F24, the rest #202020. This is the DWM caption (backdrop tint) - noted, not a finding.

## Related 511 items

1. **dark-theme-group-box-frames-are-nearly-invisible** - confirmed: every group box in the core
   and the plug-ins is #101010 on #2D2D2D (1.38:1), e.g. `core-config-recycle-bin-groupbox__dark.png`,
   `zip-config__dark.png`, `pictview-config-0-appearance__dark.png`. It is my C-13 and belongs to this
   feature: it is the same "edge" decision as the separators settled in 511, so fix it with the
   etched pair #1A1A1A / #464646 (or #555555) in the same round.
2. **dark-theme-pictview-zoom-dialog-combo-box-shows-a-white** - confirmed: the editable combo of
   *Zoom To* goes from #9B9B9B to #FFFFFF when focused (`pictview-dlg-zoom-combo-focused__dark.png`).
   Not PictView-specific: the core's own focused edits and editable combos do exactly the same
   (*Configuration > General*, *Find*, *Renamer*, plug-in configurations). Covered by C-07 - one rule
   for all, then this item is closed by it.
3. **dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do** - only judgeable at 96 DPI, which
   is all the captures show. At 96 DPI the Dark tab strips of FTP, PictView and File Comparator
   look correct: text centred, selected tab #2D2D2D joined to the page, unselected #262626 with
   #AAAAAA text, edges #464646, no light pixels (`ftp-config-1-defaults__dark.png`,
   `pictview-config-0-appearance__dark.png`, `filecomp-config-0-general__dark.png`); none of the
   captured sheets has tab icons, so the icon inset cannot be seen at all. The fixed-pixel insets
   can only show their fault at 125-200 % scaling - this needs captures at a higher DPI (or a code
   check of the insets against the DPI); nothing in the 96-DPI material argues for or against it.
   I would keep it as its own item, not part of this feature's visual fixes.

---

Summary: 28 findings - severity 5: 2 (C-01, C-02); severity 4: 1 (C-20); severity 3: 15 (C-03,
C-04, C-05, C-06, C-07, C-09, C-13, C-14, C-15, C-18, C-19, C-21, C-23, C-25, C-27); severity 2: 9
(C-08, C-10, C-11, C-12, C-16, C-17, C-22, C-24, C-26); severity 1: 1 (C-28).

Three most important: **C-01** (Configuration > Confirmations - the checkboxes of the tree are a
black bar, the confirmation settings cannot be read in Dark), **C-02** (Change Drive Menu - the
visible-drive letters are #F0F0F0 on #F0F0F0, unreadable), **C-20** (DB Viewer - current cell and
header white text on #B6BED2, 1.6:1). After those, the maintainer's own three: C-03 / C-04 (viewer
menus), C-05 / C-07 (accent checkboxes, white focus frames) - each one program-wide rule.

# Consolidated report C1 - feature 512, Dark theme program-wide

Coordinator C1 (maintainer decision 1c). Inputs: `reviewer_A.md` (23 findings), `reviewer_B.md` (22),
`reviewer_C.md` (28), the before material (`probe/captures_before/`, `index.tsv`), `fix-log.md`
(*Measurement before*, *Material*), the palette `src/common/themes_palette.h`
(`THEME_DARK_SYSCOLORS`) and the code that draws each part (cited per finding). Disagreements were
settled by re-sampling the captures with PIL (scratch work outside the repository) and by reading
the code; what that showed is quoted where it matters.

Conventions: contrast = WCAG 2 ratio. "Face" = `COLOR_BTNFACE` #2D2D2D, "input" = `COLOR_WINDOW`
#383838. **L1** = the rest line `COLOR_WINDOWFRAME` #555555, **L2** = the focus / emphasis line
`COLOR_GRAYTEXT` #969696, **pair** = the Dark 3D pair `COLOR_BTNSHADOW` #1A1A1A (dark side) /
`COLOR_BTNHIGHLIGHT` #464646 (light side). Every colour below is a `THEME_DARK_SYSCOLORS` entry read
through `ThemeSysColor` / `ThemeSysColorBrush` (core) or `SalamanderGeneral->GetThemeSysColor(Brush)`
(plug-ins) unless the row says "explicit".

---

## 1. Palette table (one rule per control kind and state)

The table is binding for I1, I2 and I3. A fix that needs a colour or a look not in this table goes
back to C1 first (guard G2).

### 1.1 Surfaces and text (existing, settled by 028 / 049 / 511 - restated so that the rows below can refer to them)

| Kind / state | Fill | Line | Text / mark | Entries | Contrast | Reason |
|---|---|---|---|---|---|---|
| Dialog / page face | #2D2D2D | - | #F0F0F0 | `COLOR_BTNFACE`, `COLOR_BTNTEXT` | 12.08:1 | 028 / 049 |
| Input surface (edit, list, tree, field) | #383838 | - | #F0F0F0 | `COLOR_WINDOW`, `COLOR_WINDOWTEXT` | 10.29:1 | 049: inputs lighter than the face |
| Disabled text (labels, checkbox / radio labels, edits, combos, menu items) | - | - | #969696 flat, drawn once (never etched) | `COLOR_GRAYTEXT` | 4.66:1 on face, 3.96:1 on input | 511 rule extended to every disabled text |
| Secondary / dimmed content text (e.g. "unchanged" names) | - | - | #969696 | `COLOR_GRAYTEXT` | 3.96:1 on input (028 target for secondary text: >= 3:1) | one grey for "less important" |
| Selection, focused (menus, lists, grids, chips, date segments) | #264F78 | - | #FFFFFF | `COLOR_HIGHLIGHT`, `COLOR_HIGHLIGHTTEXT` | 8.50:1 | the panels' and menus' selection; never the system accent |
| Selection, unfocused (lists, trees) | #464646 | - | #F0F0F0 | `COLOR_BTNHIGHLIGHT`, `COLOR_WINDOWTEXT` | 8.28:1 (fill 1.24:1 on input) | `COLOR_3DLIGHT` #3A3A3A proposed by C is 1.03:1 on input - invisible |
| Focus rectangle (classic controls, tabs, list items) | - | dotted, `DrawFocusRect` with text colour `COLOR_BTNTEXT` on face | - | - | - | follows `UISF_HIDEFOCUS` (keyboard cues) |

### 1.2 Lines and frames

| Kind / state | Fill | Line | Text / mark | Entries | Contrast | Applied by | Reason |
|---|---|---|---|---|---|---|---|
| **Group box frame** | face | 1-px rectangle L1 #555555 (replaces the etched `#101010`/`#3A3A3A`) | label `COLOR_BTNTEXT`, disabled `COLOR_GRAYTEXT`, face behind the label | `COLOR_WINDOWFRAME` | 1.85:1 (before 1.38:1) | `ThemeGroupBoxSubclassProc` (themes.cpp:780): `FrameRect` with L1 instead of `ThemeDrawEdge(EDGE_ETCHED)` | visible yet quiet; the same line as the dialog separators and the field rest border - one "structure line" |
| **Dialog separator** (`SS_ETCHEDHORZ` / `SS_ETCHEDVERT` / `SS_ETCHEDFRAME`, also the 2-px `WS_EX_STATICEDGE` separators of 511) | face | one 1-px L1 line at the top / left (a frame: L1 rectangle); the second row is face | - | `COLOR_WINDOWFRAME` | 1.85:1 | `ThemeEtchedLineSubclassProc` (themes.cpp:460), both the client and the `WM_NCPAINT` path | group boxes and separators are the same structural role in one page (A-19, C-13) |
| **Content view frame** (viewer panes, grids, File Comparator panes, DB Viewer grid) | - | sunken pair: top/left #1A1A1A, bottom/right #464646 | - | `COLOR_BTNSHADOW`, `COLOR_BTNHIGHLIGHT` | 1.26 / 1.46:1 | the plug-in's own frame paint (I3) | what File Comparator's left pane already draws; a view is chrome, not a field |
| Main window chrome (rebar, command line, status / information line, panel edges) | - | as 044 / 418 | - | - | - | unchanged | settled; no reviewer found it broken |

### 1.3 Option controls

| Kind / state | Fill (inside the glyph) | Border | Mark | Entries | Contrast | Applied by | Reason |
|---|---|---|---|---|---|---|---|
| **Radio** (existing, 049) unchecked | #383838 | 1-px ring #969696 | - | `COLOR_WINDOW`, `COLOR_GRAYTEXT` | ring 4.66:1 on face | `ThemeRadioGlyphSubclassProc` (themes.cpp:850) | settled; the checkbox joins this family |
| Radio checked | #383838 | ring #969696 | dot #F0F0F0 | + `COLOR_BTNTEXT` | dot 10.29:1 on the inside | same | settled |
| Radio disabled | #2D2D2D | ring #969696 | dot #969696; label flat #969696 (511 etch remap) | `COLOR_BTNFACE`, `COLOR_GRAYTEXT` | 4.66:1 | same | settled |
| **Checkbox** unchecked | #383838 | 1-px square #969696, 13 px at 96 DPI scaled `MulDiv(13, dpi, 96)` (as the radio glyph) | - | `COLOR_WINDOW`, `COLOR_GRAYTEXT` | border 4.66:1 on face | **new**: checkboxes (`BS_CHECKBOX`, `BS_AUTOCHECKBOX`, `BS_3STATE`, `BS_AUTO3STATE`; not `BS_PUSHLIKE`, not owner-draw) are stripped to classic drawing like radios and get the radio subclass generalised to a square glyph; the pure geometry / ink rules in `src/common/themes_controls.h` with saltests | spec clarification: the monochrome family of the radio buttons, no accent |
| Checkbox checked | #383838 | #969696 | check mark #F0F0F0, 2-px stroke at 96 DPI (scaled) | + `COLOR_BTNTEXT` | 10.29:1 on the inside | same | state carried by the mark, exactly as the radio dot |
| Checkbox indeterminate | #383838 | #969696 | horizontal bar #F0F0F0, about half the box wide, 2 px high (scaled), centred | `COLOR_BTNTEXT` | 10.29:1 | same | the classic "dash" in the radio family |
| Checkbox disabled (any state) | #2D2D2D | #969696 | mark / bar #969696; label flat #969696 (`ThemeDisabledEtchRemap`, as the radio) | `COLOR_BTNFACE`, `COLOR_GRAYTEXT` | 4.66:1 | same | as the disabled radio; fixes B-10's #CCCCCC labels at the same time |
| Checkbox focused | as its state | as its state | the classic dotted focus rectangle round the label (drawn by the classic paint, as for radios) | - | - | same | one focus cue for option controls |
| Checkbox hot | no hot look (as the radio) | | | | | | the classic family has none; FR-003 "hot where the control kind shows one" |
| **List-view / tree state-image checkboxes** (Configuration Views, Hot Paths, Icon Overlays, Confirmations tree, Find's names list, settings import, archiver locations) | same glyph as the dialog checkbox: unchecked / checked, drawn on #383838, centred in the 16-px (scaled) cell | #969696 | #F0F0F0 | as above | as above | `CreateCheckboxImagelist` (gui.cpp:3817) dark path - border `COLOR_GRAYTEXT` instead of `COLOR_WINDOWFRAME`, bitmap deselected before `ImageList_Add` (F-07) - installed for every `LVS_EX_CHECKBOXES` list view in Dark, also when the style is set after theming (F-11) | one checkbox look in the whole program |
| Git Client's own band toggle (`gbiToggle`) | the checkbox rule above in Dark (not High Contrast) | | | | | gcwidgets.cpp:1412 (I1) | today #264F78 + white mark - a fourth look |

### 1.4 Push buttons

| Kind / state | Fill | Border | Text | Entries | Contrast | Applied by | Reason |
|---|---|---|---|---|---|---|---|
| **Native push button** rest | as Windows draws it (#333333 - explicit, not a palette entry: the `DarkMode_Explorer` face, which the program does not repaint) | 1-px L1 #555555 (Windows' #8B8B8B-#9B9B9B ring remapped) | as Windows (`#F0F0F0`-family) | `COLOR_WINDOWFRAME` | border 1.69:1 on the button, 1.85:1 on the face | **new** post-paint subclass for `BS_PUSHBUTTON` / `BS_DEFPUSHBUTTON` (not owner-draw, not `BS_PUSHLIKE` checkboxes / radios): native paint into a memory DC, then the outline ring (outer 1-2 px, neutral pixels lighter than the face) remapped by brightness to the state's target; pure remap rule in `themes_controls.h` with saltests | the same rest line as fields and lists |
| Native push button default **or** focused | as Windows | 1-px L2 #969696 (replaces #FFFFFF / #E5E5E5) | as Windows | `COLOR_GRAYTEXT` | 4.27:1 on the button | same | one focus / emphasis line; never white (A-12, C-26) |
| Native push button hot / pressed | as Windows (lighter face) | as its rest / default state | as Windows | | | same | Windows' face change is the hover cue |
| Native push button disabled | as Windows | `COLOR_BTNHIGHLIGHT` #464646 | as Windows | | | same | the disabled border of fields |
| **Core owner-drawn button** (`CButton`, gui.cpp: *Options* ▾, *More* ▾, browse ▸, *Font* ▸, split buttons of the core and the plug-ins that use it) | face `COLOR_BTNFACE` | Dark: flat 1-px L1, focused or default L2 - no 3D bevel; pressed / checked: L2 and the face `COLOR_3DLIGHT` #3A3A3A | glyph and label `COLOR_BTNTEXT`, disabled `COLOR_GRAYTEXT`; split line L1 | `COLOR_BTNFACE`, `COLOR_WINDOWFRAME`, `COLOR_GRAYTEXT` | as above | `CButton::PaintFrame` (gui.cpp:1759) / `PaintDrop` Dark branch | one push-button look per row of a dialog (B-17) |

### 1.5 Fields

| Kind / state | Fill | Border | Text | Entries | Contrast | Applied by | Reason |
|---|---|---|---|---|---|---|---|
| **Text box** (Edit, incl. edits with scrollbars) rest | #383838 | 1-px L1 #555555 | #F0F0F0 | `COLOR_WINDOW`, `COLOR_WINDOWFRAME`, `COLOR_WINDOWTEXT` | border 1.85:1 on face, 1.57:1 on the fill | **new** `WM_NCPAINT` post-paint of the non-client border in Dark (edits with `WS_BORDER` / `WS_EX_CLIENTEDGE`), `RedrawWindow(RDW_FRAME)` on focus change; added to the Edit branch of `ThemeApplyChildEnumProc` (themes.cpp:1345) | calm; SC-004 needs the rest line >= 1.5:1 away from the focus line - #9B9B9B vs #969696 is 1.06:1, so the rest must move |
| Text box focused | #383838 | 1-px L2 #969696 | #F0F0F0 | `COLOR_GRAYTEXT` | 4.66:1 on face; 2.52:1 to rest; every channel < #A0A0A0 (SC-004) | same | maintainer report 3: no near-white focus line |
| Text box hot | as rest (no hover look) | | | | | same | the focus line stays unique |
| Text box disabled | #2D2D2D | `COLOR_BTNHIGHLIGHT` #464646 | #969696 flat | `COLOR_BTNFACE`, `COLOR_BTNHIGHLIGHT`, `COLOR_GRAYTEXT` | text 4.66:1 | `ThemeFlatDisabledEditSubclassProc` (049) + the border | the 049 flat-disabled look, with a border |
| Text selection inside a text box / editable combo | target #264F78 / #FFFFFF | | | `COLOR_HIGHLIGHT` | 8.50:1 | **not reachable** - see F-21 (limit) | stays the system highlight |
| **Combo box**, editable and drop-down list, rest | editable: #383838 (as `DarkMode_CFD` draws); drop-down list: as Windows draws (#333333 - explicit, the selector face shared with push buttons) | 1-px L1 | #F0F0F0 | `COLOR_WINDOWFRAME` | as text box | **new** ComboBox `WM_PAINT` post-paint of the 1-px outline in Dark (themes.cpp:1400 branch) | one field border; the drop-list face stays Windows' (decision D5) |
| Combo box focused (the combo or its edit has focus, or the list is dropped) | as rest | 1-px L2 | as rest | `COLOR_GRAYTEXT` | as text box | same | gives the drop-list the focus cue it lacks (B-09) |
| Combo box disabled | #2D2D2D | #464646 | #969696 flat, arrow #969696 | `COLOR_BTNFACE`, `COLOR_BTNHIGHLIGHT`, `COLOR_GRAYTEXT` | 4.66:1 | **new** own paint of a disabled combo (as `ThemeFlatDisabledEditSubclassProc`) | today #646464 / #6D6D6D text, 2.1-2.4:1 |
| PictView *Zoom To* and every other editable combo | the combo rule | | | | | the core's theming of the plug-in dialog - no PictView-specific code | related 511 item 2 |
| **Spin / up-down** (`msctls_updown32`, also the date-time picker's own spin) | buttons #383838 (the field's) | outline and divider L1 | arrows #F0F0F0, disabled #969696; hot: fill `COLOR_BTNHIGHLIGHT` #464646 | `COLOR_WINDOW`, `COLOR_WINDOWFRAME`, `COLOR_WINDOWTEXT` | arrows 10.29:1 | **new** branch for `msctls_updown32` in `ThemeApplyChildEnumProc`: a theme class only if it renders exactly this (measured), else own paint; the grayscale remap is NOT enough (the native #9B9B9B arrow would land near #808080, 2.9:1) | light blocks inside dark fields (A-13, B-18, C-14) |
| **Date / time picker** | #383838 | the field border rule | text #F0F0F0; the edited segment #264F78 / #FFFFFF; disabled text #969696 flat, drawn once | `COLOR_WINDOW`, `COLOR_WINDOWTEXT`, `COLOR_HIGHLIGHT(TEXT)`, `COLOR_GRAYTEXT` | 10.29 / 8.50 / 3.96:1 | `ThemeGrayscaleRemapSubclassProc` (themes.cpp:1076): keep as "chromatic" only pixels near the real `GetSysColor(COLOR_HIGHLIGHT)` (the segment block, mapped to `COLOR_HIGHLIGHT`), remap every other pixel by brightness (ClearType fringes too, as 511 did for the hot key control), and a disabled etched rendering through the 511 etch rule; pure rule in `themes_controls.h` with saltests | doubled / fringed digits (A-14, C-15) |

### 1.6 Lists, trees, grids, tabs, bars

| Kind / state | Fill | Frame / line | Text / mark | Entries | Contrast | Applied by | Reason |
|---|---|---|---|---|---|---|---|
| **List box / list view / tree in a dialog** (incl. the Configuration page tree, the core's edit-list boxes, the drive picker strips) | #383838 | the 2-px client edge repainted: outer 1-px L1, inner 1-px #383838 (no white line); no focus change of the frame (the item's focus rectangle is the cue) | #F0F0F0 | `COLOR_WINDOWFRAME`, `COLOR_WINDOW` | 1.85:1 | **new** `WM_NCPAINT` post-paint for `ListBox`, `SysListView32`, `SysTreeView32` with `WS_EX_CLIENTEDGE` (single `WS_BORDER`: one L1 line) - the technique of the 511 `WS_EX_STATICEDGE` separator path | one field family (A-10, B-08, C-09) |
| List / tree selection focused | #264F78 | - | #FFFFFF | `COLOR_HIGHLIGHT(TEXT)` | 8.50:1 | target only: list boxes limit (F-21), list views / trees Inbox (F-22) | today #0078D7 / #2D4960 + #0078D4 / #626262 + #60CDFF |
| List / tree selection unfocused | #464646 | - | #F0F0F0 | `COLOR_BTNHIGHLIGHT` | 8.28:1 | same | |
| Scrollbar (every window with scrollbars) | `DarkMode_Explorer` (existing 028 / 049 rule: track #171717-family, thumb as Windows' dark style) | | | | | `ThemeApplyChildEnumProc` / `SetWindowTheme(L"DarkMode_Explorer")` on the window that owns the bar (DB Viewer grid, Undelete list: I3 / I2) | one scrollbar look |
| **Grid** current cell / its column and row header (DB Viewer) | #264F78 | focus cell frame #969696 | #FFFFFF | `COLOR_HIGHLIGHT(TEXT)`, `COLOR_GRAYTEXT` | 8.50:1 | dbviewer `renpaint.cpp:29,145` (hard-coded `RGB(182,190,210)`) | selection rule |
| **Property-sheet tab strip** (511) | selected = face, others `COLOR_APPWORKSPACE` #262626 | outline `COLOR_BTNHIGHLIGHT` #464646 | selected `COLOR_BTNTEXT`, others `COLOR_INACTIVECAPTIONTEXT` #AAAAAA | as listed | 12.08 / 6.51:1 | `ThemePaintSheetTabs` (themes.cpp:1664) unchanged in colour; the fixed pixel insets (selected-tab growth 2/2/2/1 px, icon inset 6 px, focus inset 3 px) scaled by the tab control's DPI (F-20) | settled by 511; Git Client's own underline tabs stay its design (all three reviewers accept) |
| **Status bar** (any `msctls_statusbar32`, and plug-in status bars drawn by the plug-in) | face | part edges `ThemeDrawEdge(BDR_SUNKENOUTER)`, grip `COLOR_3DLIGHT` / `COLOR_BTNSHADOW` | `COLOR_BTNTEXT` | | 12.08:1 | `ThemeStatusBarSubclassProc` (044); Registry Editor's own `CStatusBar` (finddlg.cpp) follows the same colours (F-28) | one status bar look |
| **Toggle chip strip** (Configuration > Change Drive Menu, `IDL_CHD_DRIVES` / `IDL_CHD_SEPARATORS`) | off: `COLOR_WINDOW`; on: `COLOR_3DFACE` (#2D2D2D); caret item: `COLOR_HIGHLIGHT` | strip frame: list rule | off: `COLOR_GRAYTEXT` (3.96:1); on: `COLOR_WINDOWTEXT` (12.08:1); caret: `COLOR_HIGHLIGHTTEXT` (8.50:1) | | | dialogs5.cpp `WM_DRAWITEM` (the `(HBRUSH)(COLOR_3DFACE + 1)` real brush becomes `ThemeSysColorBrush(COLOR_3DFACE)`) | mirrors Default exactly (subtle chip, the letter colour carries the state) |
| Path / caption bar inside a window (Disk Map) | active `COLOR_ACTIVECAPTION` #264F78, inactive `COLOR_INACTIVECAPTION` #2D2D2D | edges: pair | `COLOR_CAPTIONTEXT` #FFFFFF / `COLOR_INACTIVECAPTIONTEXT` #AAAAAA | | 8.50 / 5.93:1 | DiskMap `GUI.DirectoryLine.h:362-432` (`GetSysColor` -> `SalamanderGeneral->GetThemeSysColor`, same indexes) | the panels' directory line rule |
| Legacy toolbar / menu bitmaps of plug-ins | | | glyphs adapted by `ThemeDarkAdaptBitmap` (`themes_bitmap.h`, 427) | | | the plug-in's own toolbar creation | existing 029 / 427 rule |
| Rebar band grip / separator in a plug-in window | | the 418 look (grip middle repainted in the Dark colours, never hidden) | | | | the plug-in's rebar `NM_CUSTOMDRAW` | 418 |

### 1.7 Menus

| Kind / state | Fill | Line | Text / glyph | Entries | Contrast | Applied by | Reason |
|---|---|---|---|---|---|---|---|
| Menu bar row (core and every dark menu bar) | `COLOR_MENUBAR` #2D2D2D; hot / open item `COLOR_MENUHILIGHT` #264F78 | - | `COLOR_MENUTEXT` #F0F0F0; hot `COLOR_HIGHLIGHTTEXT` | | 12.08 / 8.50:1 | core `CMenuBar`; plug-ins' `DarkMenuDrawItem` (codeview / mdview `darkmenu.cpp`), `GcDarkMenuDrawItem` | settled |
| The 1-px row between a **native** menu bar and the client | `COLOR_MENUBAR` (merges into the bar) | - | - | | 0 light pixels | `PaintMenuBarLine` technique of Git Client (gcframe.cpp:3861, after `WM_NCPAINT` / `WM_NCACTIVATE`) in every window with a dark native menu bar | FR-001; Git Client keeps it |
| Popup face | `COLOR_MENU` #2D2D2D | | | | | | settled |
| Popup frame | program-drawn popups (core `CMenuPopup`): 1-px `COLOR_BTNSHADOW` #1A1A1A | | | | | menu3.cpp (unchanged) | 511 settled; the native popups' frame: F-06 (Inbox) |
| Popup separator | - | two rows: `COLOR_BTNSHADOW` #1A1A1A over `COLOR_BTNHIGHLIGHT` #464646 | - | | | core menu3.cpp (unchanged); viewers' owner draw changes from one `COLOR_3DLIGHT` row to this pair (F-04) | one popup look |
| Item text normal / selected / disabled / disabled on the selected row | normal face, selected `COLOR_HIGHLIGHT` | | `COLOR_MENUTEXT` / `COLOR_HIGHLIGHTTEXT` / `COLOR_GRAYTEXT` / `COLOR_INACTIVECAPTIONTEXT` | | 12.08 / 8.50 / 4.66 / 5.93 on #2D2D2D | `ThemeMenuDisabledInkIndex` (themes_menu.h, 511) | settled |
| **Submenu arrow** | - | - | **the row's text ink**: normal `COLOR_MENUTEXT` #F0F0F0, selected `COLOR_HIGHLIGHTTEXT` #FFFFFF, disabled `COLOR_GRAYTEXT` #969696, disabled on a selected row (where a menu highlights disabled rows) `COLOR_INACTIVECAPTIONTEXT`; drawn by the owner draw at the right edge and the arrow cell excluded (`ExcludeClipRect`) so the system draws no black arrow | as listed | 12.08 / 8.50 / 4.66:1 (SC-002 >= 4.5) | `DarkMenuDrawItem` (codeview + mdview `darkmenu.cpp`), `GcDarkMenuDrawItem` (gcdarkmenu.cpp); one pure rule `ThemeMenuArrowInkIndex(disabled, selected)` added to `src/common/themes_menu.h` (header-only, plug-ins include it) with saltests | FR-002; the core's arrows already follow it |
| Check mark / radio bullet in a menu | | | the row's text ink | | | existing | settled |

---

## 2. Findings

Severity by `.claude/skills/tandem-backlog/reference.md` §3. Status: `fix` (severity <= 5, drawn by the
program - project rule 11), `inbox: <why>`, `limit: <why>`, `next item`, `artefact` (with evidence).
Within a package ordered by severity.

### Package I1 - the plug-ins' own dark menus and viewer chrome

#### F-01 Black submenu arrows in the menus of Code View, MD View and Git Client
- Where: Code View *View > Color Scheme / Encoding*, MD View *View > Color Scheme / Page Width*, Git
  Client *File > Recent Repositories*, *Repository > Git LFS*, *Actions > Resolve Conflicts*
  (disabled); captures `codeview-menu-view-surface`, `mdview-menu-view-surface`,
  `gitclient-menu-{file,repository,actions}-surface` (+ `-wmprint`); the maintainer's `codeview_2.png`.
- Merged from: A-05, B-03, C-03.
- Measured: arrow #000000 on #2D2D2D = 1.52:1 on normal and disabled rows (selected row: #FFFFFF);
  fix-log row MENU-ARROW. Who draws: the system, after the program's `WM_DRAWITEM`, because
  `DarkMenuDrawItem` / `GcDarkMenuDrawItem` draw no arrow.
- Rule: 1.7 *Submenu arrow* (the row's text ink, system arrow excluded).
- Severity 3. Status **fix**. Sites: `src/plugins/codeview/darkmenu.cpp`, `src/plugins/mdview/darkmenu.cpp`
  (keep the two byte-identical), `src/plugins/gitclient/gcdarkmenu.cpp`, rule in `src/common/themes_menu.h`.

#### F-02 A light 1-px row under the menu bar of Code View and MD View
- Where: Code View and MD View windows; captures `codeview-window(-surface)`, `mdview-window(-surface)`;
  the maintainer's `mdview_1.png`.
- Merged from: A-04 (part), B-12, C-04.
- Measured: #F0F0F0 across 984 px (fix-log VIEW-LINE), 12.08:1 to the bar. Who draws: Windows (the
  non-client row under a native menu bar); Git Client paints it over (`CGcFrame::PaintMenuBarLine`).
- Rule: 1.7 *row between a native menu bar and the client* = `COLOR_MENUBAR`.
- Severity 3. Status **fix**. Sites: `src/plugins/codeview/viewer.cpp`, `src/plugins/mdview/viewer.cpp`
  (the Git Client technique after `WM_NCPAINT` / `WM_NCACTIVATE`, also on resize and DPI change; Dark only).

#### F-03 White native menu bar and light popups: the core's internal viewer (= PE Viewer), File Comparator, Disk Map
- Where: `peviewer-window`, `filecomp-window`, `diskmap-window` and every `peviewer-menu-*`,
  `filecomp-menu-*`, `diskmap-menu-*` capture; also the row under those bars (VIEW-LINE 967 / 984 /
  984 px).
- Merged from: A-03, A-04 (part), B-14, C-18.
- Measured: bar #FFFFFF, row under it #F2F2F2 / #F0F0F0, popups #F9F9F9 with black text - identical
  to Default.
- **Who draws it** (checked in the code): the bar and popups are native `HMENU`s drawn by Windows,
  but every one of them is **created by the program**: the core's internal viewer loads one shared
  `ViewerMenu` (`src/viewer.cpp:1538`, `LoadMenu(IDM_VIEWERMENU)`, plus the inserted coding submenu)
  and passes it to every viewer window (`src/viewer2.cpp:259`); PE Viewer is that same window class
  "Salamander's Viewer Window" (M2's note), so it is the core's menu, not PE Viewer's; File
  Comparator loads its own (`src/plugins/filecomp/filecomp.cpp:1013`); Disk Map loads its own
  (`src/plugins/diskmap/DiskMap/GUI.MainWindow.h:116`). The program's existing technique reaches all
  three with documented APIs only - items to `MFT_OWNERDRAW`, `MENUINFO.hbrBack` for the bar and the
  popups, `WM_MEASUREITEM` / `WM_DRAWITEM`, the menu-bar row repaint of F-02, release on a switch to
  Default (`DarkMenuRelease`) - exactly what Code View / MD View do. So this is **not a limit** in
  the sense of the spec's clarification (that was for menus the program cannot reach).
- Note: the core's internal viewer is the program's most used viewer (F3 on a text file), so the
  white bar is not a plug-in corner case. It was not in the material catalogue (gap M-1).
- Rule: 1.7 entirely (bar, row under it, popups, separators, arrows, check marks).
- Severity 3. Status **fix - scope decision R1 for the run** (recommended: fix in this feature).
  The work: a core copy of the dark-menu owner draw for `CViewerWindow` (colours from
  `ThemeSysColor`; the shared `ViewerMenu` is converted once while Dark is active and released on the
  switch to Default; dynamic changes - the coding submenu, `SetMenuDefaultItem` bold items, check /
  radio items - must keep working) and the plug-in owner draw for File Comparator and Disk Map (a
  copy of `codeview/darkmenu.cpp`, as MD View already has, or one header-only implementation under
  `src/plugins/shared/` that codeview / mdview could later adopt - I1 decides, one rule set either way).
  Fallback if the run judges it too large: **inbox** "Dark menus for the native-menu windows (internal
  viewer / PE Viewer, File Comparator, Disk Map)", severity 3, with this analysis.
  Package I1 (the owner of the dark-menu technique, so that one agent keeps one menu look).

#### F-04 Viewer popups use a flat one-row separator, the core's popups the etched pair
- Where: every popup of Code View, MD View, Git Client (`*-menu-*-surface`) vs the core's
  `core-menu-left`, `pictview-menu-1`, `dbviewer-menu-*`.
- Merged from: A-06 (separator), B-13 (separator), C-17 (separator).
- Measured: viewers one row `COLOR_3DLIGHT` #3A3A3A (1.21:1); core #1A1A1A over #464646 (re-sampled:
  rows 47/48, 200/201, ... of `core-menu-left__dark`). Who draws: the program (`DarkMenuDrawItem`
  line 319, `GcDarkMenuDrawItem` line 396).
- Rule: 1.7 *Popup separator*.
- Severity 2. Status **fix**. Sites: the three dark-menu files above.

#### F-05 Git Client's own toggle checkbox is a fourth checkbox look
- Where: Git Client main window *Show Remote Branches* and the other band toggles (`gitclient-window`,
  x 553-568, y 150-166).
- Merged from: A-07 (note), C-05 (note), C *Consistency*.
- Measured: checked = filled #264F78 with a white mark; the core's checkboxes will be monochrome.
- Rule: 1.3 *Checkbox* (Dark, not High Contrast). Who draws: Git Client (`gcwidgets.cpp:1412`,
  `gbiToggle`).
- Severity 2. Status **fix**. Package I1 (it already works in Git Client).

#### F-06 The native popups of Code View, MD View and Git Client have a light #A0A0A0 frame
- Where: every `-surface` / `-wmprint` popup capture of the three windows.
- Merged from: A-06 (frame), B-13 (frame), C-17 (frame).
- Measured: a 1-px #A0A0A0 rectangle (5.27:1) - re-sampled on `codeview-menu-view-surface__dark`:
  rows 0 / 199 and columns 0 / 184 are #A0A0A0 throughout; the core's popups #1A1A1A.
- Who draws: Windows - the non-client frame of the system menu window (`#32768`), in the real
  `COLOR_BTNSHADOW`. Owner-drawn items and `MENUINFO` do not reach it.
- Rule: 1.7 *Popup frame* (target #1A1A1A).
- Severity 2. Status **inbox**: reaching the frame needs a thread hook that catches the creation of
  the system's menu window and subclasses its non-client paint in three plug-ins - documented APIs,
  but a technique the program uses nowhere, on a window it does not own, for a legible (5.3:1)
  1-px line; too risky for this feature. Source `review:512`.

### Package I2 - the core's control theming (`src/themes.cpp`, `src/common/themes_controls.h` + saltests, the Configuration pages' own controls)

#### F-07 Configuration > Confirmations: the tree's checkboxes are one black strip
- Where: `core-config-confirmations` (Default control shows the boxes).
- Merged from: A-01, B-01, C-01.
- Measured: #000000 strip about 16 px wide over every row, no other colour inside (re-sampled: row
  120 x 240-320: #383838 63 px, #000000 16 px).
- Who draws: the program. Root cause by reading the code: `CreateCheckboxImagelist`'s Dark path
  (`src/gui.cpp:3828-3870`) selects `hBitmap` into `hMemDC` before the loop (line 3824), and inside the
  loop `hOldBmp = SelectObject(hMemDC, hBitmap)` returns `hBitmap` itself, so line 3864 re-selects it:
  the bitmap is still selected into a DC when `ImageList_Add` (line 3865) reads it, and the image
  list gets black images. The light path deselects (`hOldBitmap`). The same function feeds the
  Confirmations tree (`dialogs5.cpp:1720`), Find's names list icons (`finddlg2.cpp:1075`) and the Dark
  list-view state images (`themes.cpp:1467/1481`) - all black in Dark. The implementer confirms on
  the build before fixing (measure first).
- Rule: 1.3 *List-view / tree state-image checkboxes*.
- Severity 5 (the state of the delete / overwrite confirmations cannot be seen; workaround: Default).
  Status **fix**.

#### F-08 Configuration > Change Drive Menu and Drive Bar: the visible-drive chips are light with light letters
- Where: `core-config-change-drive-menu-and-drive-bar`, strip *Select drives that should be visible*.
- Merged from: A-02, B-02 (chips; its frame part is F-13), C-02.
- Measured: chip #F0F0F0, letter #F0F0F0 (1.00:1).
- Who draws: the program - `dialogs5.cpp` `WM_DRAWITEM` of `IDL_CHD_DRIVES` / `IDL_CHD_SEPARATORS`
  fills the "on" chip with `(HBRUSH)(COLOR_3DFACE + 1)` (the real light system brush) while the text
  comes from `ThemeSysColor`.
- Rule: 1.6 *Toggle chip strip*.
- Severity 4 (A 4, B / C 5: a rarely used page, a workaround exists; unsure -> the lower value).
  Status **fix**.

#### F-09 Checked checkboxes are filled with the Windows accent
- Where: every dialog checkbox of the core and the plug-ins (Configuration pages, Find, Find >
  Advanced, Change Attributes, Compare Directories, Pack, Plugins Manager, 7-Zip, Checksum, Code View,
  MD View, UnISO, ZIP, SFTP, FTP, PictView, File Comparator, Renamer, Undelete, Git Client options);
  crop `core-config-general-checkbox-checked`.
- Merged from: A-07, B-04, B-05, C-05.
- Measured: checked / indeterminate #60CDFF (the user's accent), dark mark; unchecked #242424 with an
  #AAAAAA border; radios next to them monochrome. Who draws: Windows (`DarkMode_Explorer` on the
  button, themes.cpp:1343), with the accent the program cannot recolour.
- Rule: 1.3 *Checkbox* (the radio family).
- Severity 3. Status **fix** (SC-003).

#### F-10 Disabled checkbox labels are nearly as bright as enabled ones
- Where: `core-config-user-menu` (*Submenu*, *Separator*, *Execute through shell* ...),
  `core-config-packers-in-pack-dialog-box`, Plugins Manager, SFTP *Connect* (*Save password*).
- Merged from: B-10 (checkbox part).
- Measured: label #CCCCCC (re-sampled: 288 px of #CCCCCC on the User Menu page, 0 px of #969696).
- Who draws: Windows (`DarkMode_Explorer` disabled checkbox text).
- Rule: 1.1 *Disabled text* via 1.3 *Checkbox disabled*: falls out of F-09 (classic drawing + the 511
  etch remap of the radio subclass); no separate code.
- Severity 3. Status **fix** (with F-09).

#### F-11 List-view checkboxes keep the light Windows glyphs
- Where: Configuration *Views* (Available Columns), *Hot Paths*, *Icon Overlays*.
- Merged from: A-08, B-04 (list part), C-06.
- Measured: unchecked #F3F3F3 box (10.6:1 light block), checked #005FB8 (Default blue).
- Who draws: Windows (native state images). Root cause by reading: `ThemeApplyChildEnumProc` swaps
  the state images only for list views that already have `LVS_EX_CHECKBOXES`, but dialogs are themed
  in `NotifDlgJustCreated` (`src/common/winlib.cpp:748`), which runs **before** the dialog's own
  `WM_INITDIALOG`, where these pages set the style (`dialogs4.cpp:1510`, `:3291`, `dialogs6.cpp:2620`,
  `dialogs2.cpp:783`, also `cfgimpdlg.cpp:295`, `packac.cpp:1709`). Had the swap run, the glyphs would
  be black (F-07).
- Rule: 1.3 *List-view state-image checkboxes*. I2 chooses the mechanism: re-apply the dialog
  theming once after `WM_INITDIALOG` returns (winlib / sheets / winliblt - idempotent, Dark only; it
  would also catch F-28 / F-30 if they share the cause) or a list-view subclass reacting to
  `LVM_SETEXTENDEDLISTVIEWSTYLE`.
- Severity 3. Status **fix**.

#### F-12 Text boxes and combo boxes: white focus border, no focus cue on drop-lists
- Where: every focused edit / editable combo (Configuration *General* "2 s", Copy / Move / Change
  Directory / Select / Unselect / Pack targets, Find *Named*, Calculate Occupied Space, Code View
  *Font*, SFTP, FTP *Advanced*, Renamer, Registry Editor configuration, File Comparator *Compare*,
  PictView *Zoom To*); drop-lists (Configuration *Panels*, Pack, Unpack, 7-Zip, FTP).
- Merged from: A-09 (border), B-06, B-09, C-07, C-16 (fill part); related 511 item 2.
- Measured: rest #9B9B9B, focused #FFFFFF (13.77:1); drop-list rest = focused #9B9B9B; drop-list face
  #333333 vs edit #383838 (fix-log FIELD and ZOOM-COMBO-FOCUS rows).
- Who draws: Windows (`DarkMode_CFD`).
- Rule: 1.5 *Text box* and *Combo box* (rest L1, focused L2; the drop-list face stays - decision D5).
- Severity 3. Status **fix** (SC-004).

#### F-13 List boxes, list views and the Configuration tree: light two-tone frame
- Where: Configuration *User Menu*, *Colors* (Masks), *Viewers*, *Alternate Viewers*, *Editors*,
  *Archives Associations*, *Packers* / *Unpackers*, *External Archivers Locations*, the page tree,
  the drive strips; PE Viewer configuration, FTP *Servers*, FTP / SFTP *Connect* bookmarks.
- Merged from: A-10, B-08 (and B-02's frame), C-09.
- Measured: outer #828790 (3.82:1), inner #FFFFFF (13.77:1) - re-sampled at
  `core-config-views__dark` row 128 (#828790) under the list.
- Who draws: Windows (the light-style client edge; `DarkMode_Explorer` has no dark list border).
- Rule: 1.6 *List box / list view / tree in a dialog*.
- Severity 3. Status **fix**.

#### F-14 Spin (up-down) buttons are light
- Where: `core-dlg-find-advanced`, `core-dlg-changeattr` (also the date-time pickers' spins),
  `core-config-appearance` (*Thumbnails size*).
- Merged from: A-13, B-18, C-14.
- Measured: face #F3F3F3 / #F0F0F0 / #E5E5E5, arrows #8A8A8A-#9B9B9B.
- Who draws: Windows (`msctls_updown32` - `ThemeApplyChildEnumProc` has no branch for it).
- Rule: 1.5 *Spin*.
- Severity 3. Status **fix**.

#### F-15 Date / time pickers draw doubled, fringed digits
- Where: `core-dlg-changeattr` (Modified / Created / Accessed), `core-dlg-find-advanced` (From / To).
- Merged from: A-14, C-15.
- Measured: glyph pixels #A1A1A1 / #838383 with #FFE8B9 / #B9E8FF fringes on #383838.
- Who draws: the program's remap of the native rendering (`ThemeGrayscaleRemapSubclassProc`,
  `keepChromatic` TRUE for the date picker keeps the ClearType fringes; the disabled native text is
  etched, then remapped into two greys).
- Rule: 1.5 *Date / time picker*.
- Severity 3. Status **fix**.

#### F-16 Group box frames (and dialog separators) are nearly invisible
- Where: every group box (Configuration *Recycle Bin* (crop `core-config-recycle-bin-groupbox`),
  *Language*, *Appearance*, *Change Drive Menu*, *Views*, *Command Shell*, *Security*, the viewer and
  archiver pages; Find > Advanced, Change Attributes, Compare Directories; ZIP, SFTP, Undelete,
  PictView, DB Viewer configuration) and the etched separators of the pages.
- Merged from: A-19, B-19, C-13; related 511 item 1.
- Measured: top / left #101010 (1.38:1), bottom / right #3A3A3A (1.21:1) - `ThemeDrawEdge(EDGE_ETCHED)`
  is a sunken 1-px pair `COLOR_3DDKSHADOW` / `COLOR_3DLIGHT` (themes.cpp:157); re-sampled at
  `core-config-views__dark` rows 104 / 127.
- Who draws: the program (`ThemeGroupBoxSubclassProc`, `ThemeEtchedLineSubclassProc`).
- Rule: 1.2 *Group box frame* and *Dialog separator* (L1, 1.85:1). `ThemeDrawEdge` itself is NOT
  changed (it draws the status bar, panels and other chrome).
- Severity 2 (A / B 2, C 3). Status **fix** (FR-005, SC-005).

#### F-17 Disabled combo box text is darker than every other disabled text
- Where: `core-config-general-disabled` (*Notify me only*), `core-config-viewers` / `-alternate-viewers`,
  `core-dlg-find-advanced` (*KB*, *day*), `zip-config`.
- Merged from: A-21, B-10 (combo part), C-16 (text part).
- Measured: text #646464-#6D6D6D on #333333 = 2.1-2.4:1; border #404040.
- Who draws: Windows (`DarkMode_CFD` disabled combo).
- Rule: 1.5 *Combo box disabled*.
- Severity 2. Status **fix**.

#### F-18 The default (and focused) push button has a white frame
- Where: OK / Connect / Close / Find Now of nearly every dialog (`core-config-*`, `core-dlg-*`,
  `ftp-dlg-connect`, `sftp-dlg-connect`, `checksum-dlg-*`, `pictview-dlg-zoom`, plug-in configurations).
- Merged from: A-12, B-17 (default part), C-26.
- Measured: default #FFFFFF / #E5E5E5 (10-13.8:1), others #8B8B8B-#9B9B9B, face #333333.
- Who draws: Windows (`DarkMode_Explorer`).
- Rule: 1.4 *Native push button* (rest L1, default / focused L2). Decision R2 for the run: this also
  dims the rest border of every push button (#9B9B9B -> #555555) so that buttons, fields and lists
  share one line family.
- Severity 2. Status **fix**.

#### F-19 The core's owner-drawn buttons (menu / browse / split) are square 3D buttons next to flat ones
- Where: *Options* ▾ (Copy, Move), *More* ▾ (Compare Directories), *Rename* ▾ (Renamer), *Add...* ▾
  (FTP), *Font* ▸ (Configuration *Appearance*, *Internal Viewer*, File Comparator, DB Viewer), the
  ▸ / ... browse buttons (Configuration *Editors*, *Packers*, *User Menu*, Registry Editor,
  Change Directory), *Other* ▸ (FTP *Servers*).
- Merged from: B-17 (shape part), C *Consistency* (push button).
- Measured: top/left #464646 + #3A3A3A, bottom/right #1A1A1A + #555555, face #2D2D2D, square corners.
- Who draws: the program (`CButton::PaintFrame`, `src/gui.cpp:1759`, classic 3D pens).
- Rule: 1.4 *Core owner-drawn button*.
- Severity 2. Status **fix** (Dark branch only; the Default 3D look stays).

#### F-20 Sheet tab strip: fixed pixel insets do not scale with DPI
- Where: the property-sheet tab strips (FTP, PictView, File Comparator configuration).
- Merged from: A / B / C *Related 511 item 3* (no defect visible at 96 DPI; no tab has an icon).
- Measured: by reading `ThemePaintSheetTabs` (themes.cpp:1704-1741): the selected tab grows by
  2 / 2 / 2 / 1 px, the icon inset is 6 px, the focus inset 3 px - all unscaled. The material is
  96 DPI only, so no capture can show it.
- Rule: 1.6 *Property-sheet tab strip* (insets `MulDiv(n, GetDpiForWindow(hTab), 96)`; a pure inset
  function in `themes_controls.h` with saltests at 96 / 120 / 144 / 192).
- Severity 2. Status **fix** by code, with the visual check at 125 / 150 / 200 % owed as a line of
  the *Manual checks owed before the next release* item (unless the run can drive a probe at another
  DPI).

#### F-21 Text selection in edits / combos and list-box selection use the system accent
- Where: selected text in every edit and editable combo (Copy, Move, Find, Select, Pack, Occupied
  Space, Renamer, Code View config, FTP *Advanced*, PictView Zoom, Configuration *General*); list-box
  selection (External Archivers Locations, PE Viewer configuration, FTP *Servers*, FTP / SFTP *Connect*).
- Merged from: A-09 (selection part), A-11 (list-box part), B-07, C-08, C-10.
- Measured: #0078D7 with white text (4.50:1).
- Who draws: Windows - user32's edit and list box draw the selection with the **real**
  `GetSysColor(COLOR_HIGHLIGHT)`, and they draw it immediately on every selection change through their
  own DC, outside `WM_PAINT` (so a paint-time remap cannot follow it). `WM_CTLCOLOREDIT` /
  `WM_CTLCOLORLISTBOX` set only the normal text and background.
- Rule: 1.1 *Selection, focused* (target).
- Severity 2. Status **limit**: no documented per-control selection colour for edits and list boxes;
  reaching it needs the undocumented system-colour hook the program deliberately avoids (049) or
  recreating every list box as owner-drawn in the resources of the core and the plug-ins (a change
  of a different size, outside this feature).

#### F-22 List views and trees select with Windows' dark-theme colours and an accent focus frame
- Where: Plugins Manager, Undelete disk list, Checksum *Calculate* / *Verify* (list views);
  the Configuration page tree (every `core-config-*`).
- Merged from: A-11 (list-view / tree part), B-11, C-11, C-12.
- Measured: list views #2D4960 with a #0078D4 frame; tree #626262 with a #60CDFF frame (5.35:1 text).
- Who draws: Windows (`DarkMode_Explorer` list-view / tree style).
- Rule: 1.6 selection rows (target #264F78 / #464646, no accent frame).
- Severity 2. Status **inbox**: the documented route is the parent's `NM_CUSTOMDRAW` (clearing
  `CDIS_SELECTED` and painting the palette selection) in every dialog that hosts a list view or tree -
  core and plug-ins, several of which already answer custom draw (Find results, Plugins Manager,
  Checksum); doing it for the tree alone would leave the list views with a second look. Both today are
  dark and legible. Source `review:512`.

#### F-23 Configuration > Colors / Internal Viewer: the samples show the light scheme in Dark
- Where: `core-config-colors`, `core-config-internal-viewer`.
- Merged from: A-23.
- Measured: sample fills #FFFFFF / #E8E8E8 on the #2D2D2D page.
- Who draws: the program; the samples show the stored (non-Dark) scheme the page edits, while Dark
  uses its fixed panel / viewer palettes (`THEME_DARK_PANEL_COLORS`, `THEME_DARK_VIEWER_COLORS`).
- Rule: none - content, not chrome.
- Severity 2. Status **inbox**: a maintainer question (should Dark show its own colours, disable the
  page, or say that Dark ignores the scheme?), not a palette rule. Source `review:512`.

#### F-24 Live switch Default -> Dark with Configuration open leaves the dialog light
- Where: `core-live-config-to-dark`.
- Merged from: A-20, B-20, C-27.
- Measured: tree #FFFFFF, frame / buttons light; Dark -> Default clean (fix-log LIVE rows).
- Status **artefact** (an unreachable state). Evidence: the probe posted `CM_THEME_DARK` to the main
  window while the modal Configuration had it disabled (`dark512_core.ps1:801`, and its own note "the
  main window is disabled while Configuration is open"); the only callers of `SetThemeMode` are the
  main menu's theme commands (`src/mainwnd3.cpp:3891/3897`), which a user cannot reach while
  Configuration is open, and Configuration has no Apply button. FR-009 still matters for the
  **non-modal** windows a user can keep open while switching (internal viewer, Find, Code View, MD
  View, PictView, Git Client, File Comparator) - none was captured that way (gap M-6).

### Package I3 - other plug-ins' own code

#### F-25 DB Viewer: the current cell and its headers are light grey-blue with light text
- Where: `dbviewer-window` (header *Id*, the row selector, the focused cell).
- Merged from: A-17 (c), B-15 (header part), C-20.
- Measured: #B6BED2 with #F0F0F0 text = 1.63:1.
- Who draws: DB Viewer - hard-coded `RGB(182, 190, 210)` (`src/plugins/dbviewer/renpaint.cpp:29`, `:145`).
- Rule: 1.6 *Grid* current cell / headers.
- Severity 4 (the value of the current cell cannot be read). Status **fix**.

#### F-26 DB Viewer: light scrollbars, light sunken grid frame, light rebar band separator
- Where: `dbviewer-window`.
- Merged from: A-17 (a, b), B-15 (scrollbar / frame / grip), C-21.
- Measured: scrollbar #F0F0F0 / #E3E3E3; frame #A0A0A0 / #696969 / #FFFFFF; band separator #F0F0F0 x4 +
  #A0A0A0 + #FFFFFF.
- Who draws: Windows (the grid's scrollbars and client edge, not themed) and DB Viewer's rebar.
- Rule: 1.6 *Scrollbar*, 1.2 *Content view frame*, 1.6 *Rebar band grip* (418: repaint, never hide).
- Severity 3. Status **fix**.

#### F-27 Disk Map: the path bar keeps the light system colours
- Where: `diskmap-window(-surface)`.
- Merged from: A-18, B-22, C-19.
- Measured: band #99B4D1, black text, edges #F0F0F0 / #FFFFFF / #A0A0A0.
- Who draws: Disk Map with the real `GetSysColor` (`src/plugins/diskmap/DiskMap/GUI.DirectoryLine.h:362-432`).
- Rule: 1.6 *Path / caption bar*. (Its menu bar: F-03.)
- Severity 3. Status **fix**.

#### F-28 Registry Editor *Windows Registry Search*: light status bar
- Where: `regedt-dlg-find`.
- Merged from: A-16, B-16 (status part), C-23.
- Measured: #F0F0F0 face, #000000 text, #FFFFFF / #A0A0A0 edges.
- Who draws: Registry Editor's own `CStatusBar` (`src/plugins/regedt/finddlg.cpp:16-80`, a bitmap it
  paints itself) - not the system status bar, so the core's `ThemeStatusBarSubclassProc` does not
  apply (the reviewers took it for Windows-drawn).
- Rule: 1.6 *Status bar*.
- Severity 3. Status **fix**.

#### F-29 DB Viewer: black legacy toolbar glyphs
- Where: `dbviewer-window` (binoculars and other glyphs).
- Merged from: A-17 (d).
- Measured: #000400 on #2D2D2D = 1.50:1.
- Who draws: DB Viewer's toolbar bitmap, not adapted.
- Rule: 1.6 *Legacy toolbar bitmaps* (`ThemeDarkAdaptBitmap`, `themes_bitmap.h`, 427).
- Severity 2. Status **fix**.

#### F-30 Undelete: the disk list has a light horizontal scrollbar
- Where: `undelete-dlg-restore`.
- Merged from: A-15, B-16 (scrollbar part), C-24.
- Measured: track #F0F0F0, edge #FFFFFF, thumb #858585 (identical to Default).
- Who draws: Windows (the list view's scrollbar not in the dark style - likely the F-11 cause: the
  list is created / re-styled after the dialog was themed; I3 confirms).
- Rule: 1.6 *Scrollbar*.
- Severity 2. Status **fix** (if F-11's re-apply after `WM_INITDIALOG` covers it, I3 only verifies).

#### F-31 Renamer: the *New Name* column is dark grey on the list
- Where: `renamer-dlg` preview list.
- Merged from: A-22, C-25.
- Measured: #6D6D6D on #383838 = 2.27:1.
- Who draws: Renamer's custom draw with the real `GetSysColor(COLOR_GRAYTEXT)` (`src/plugins/renamer/preview.cpp:359`,
  also `:361`, `:695`, `dialogs.cpp:79`, `renamer.cpp:500` use real system colours).
- Rule: 1.1 *Secondary / dimmed content text* (#969696, 3.96:1).
- Severity 2 (A 2, C 3; unsure -> lower). Status **fix**.

#### F-32 File Comparator: the right pane's frame is light, the left pane's dark
- Where: `filecomp-window(-surface)`.
- Merged from: C-22.
- Measured: right pane left edge #A0A0A0, right / bottom #FFFFFF; left pane #1A1A1A / #464646
  (re-sampled at y 300: `...464646 2D2D2D 2D2D2D 2D2D2D A0A0A0 393939...`).
- Who draws: File Comparator (one pane's edge with the real 3D colours; `controls.cpp` handles the
  dark static edge for the other).
- Rule: 1.2 *Content view frame*.
- Severity 2. Status **fix**.

#### F-33 DB Viewer menu: the First / Last icons are navy on the dark face
- Where: `dbviewer-menu-1-sub-row3`.
- Merged from: C-28.
- Measured: #00309C on #2D2D2D = 1.25:1.
- Who draws: DB Viewer's legacy menu bitmaps in the core's popup; the shared glyph rule of 029
  (`ThemeDarkAdaptGlyphColor`, themes_palette.h) leaves saturated colours whose maximum channel is
  >= 120 unchanged (#9C = 156).
- Severity 1. Status **inbox**: the fix is the program-wide glyph-adaptation rule of 029 (or a Dark
  bitmap for one plug-in); changing the rule re-colours every legacy glyph in the program. Source
  `review:512`.

#### F-34 PictView popups: the last rows (Recent Directories' arrow, separator, *Exit*) are missing in Dark
- Where: `pictview-menu-1`, `pictview-menu-3` (and their `-selected-row*` twins).
- Merged from: B-21.
- Status **artefact (provisional)**. Evidence: the cut falls in the middle of an item - *Recent
  Directories* has its text but not its arrow - which is a paint caught in progress, not a rule
  (a rule would skip whole items); the `-selected-row16` capture of the same popup has content down to
  row 389 vs 383 in the plain one; DB Viewer's *File* popup (`dbviewer-menu-1`) is cut at the same row
  (86) in **both** themes. The core's own popups (`core-menu-left`, 420 px) are complete in Dark.
  The after probes must capture these popups only after two successive captures are equal (gap M-4);
  if the rows are still missing then, this becomes a **fix** in `src/menu3.cpp` (I2), severity 3.

#### F-35 File Comparator configuration, page *Colors* (and page 2) in Dark
- Where: `filecomp-config-1-colors`, `filecomp-config-2-*` - NOT DRIVEN in Dark (the repaint block),
  captured in Default.
- Merged from: none (all three reviewers left it out as instructed).
- Status **next item** (`file-comparator-settings-the-colors-page-blocks-a-repaint-in`, Next #2). The
  sheet's tab strip and page 0 follow this palette (1.6), so the next item starts from them.

### Totals

| Package | fix | inbox | limit | artefact | next item | total |
|---|---|---|---|---|---|---|
| I1 | 5 (F-01..F-05; F-03 subject to R1) | 1 (F-06) | 0 | 0 | 0 | 6 |
| I2 | 14 (F-07..F-20) | 2 (F-22, F-23) | 1 (F-21) | 1 (F-24) | 0 | 18 |
| I3 | 8 (F-25..F-32) | 1 (F-33) | 0 | 1 (F-34, provisional) | 1 (F-35) | 11 |
| **all** | **27** | **4** | **1** | **2** | **1** | **35** |

Every reviewer finding maps to an F: A-01..A-23, B-01..B-22, C-01..C-28 (73) are all listed in a
*Merged from* line above.

---

## 3. Disagreements and decisions

| # | Point | Reviewers | Decision | Reason |
|---|---|---|---|---|
| D1 | Checked checkbox look | A, B, C: fill #264F78 with a light mark; B alt.: move radios to #264F78 too | **monochrome radio family**: #383838 inside, #969696 border, #F0F0F0 mark | the spec's clarification (monochrome family of the radio buttons); the radio is settled (049 / 511); one family without changing the settled control |
| D2 | Checkbox mark colour | A #FFFFFF, B / C #F0F0F0 | #F0F0F0 (`COLOR_BTNTEXT`) | the radio dot's colour |
| D3 | Focus border of fields | A, B: `COLOR_HOTLIGHT` #66B2FF; C: #969696 | **#969696** (L2); rest moves to #555555 (L1) | SC-004: every channel below #A0A0A0 excludes #66B2FF (G 178, B 255); >= 1.5:1 from rest excludes keeping rest #9B9B9B (1.06:1); #555555 / #969696 = 2.52:1. `COLOR_HOTLIGHT` is the link colour - a second blue would bring back the accent look the maintainer rejected |
| D4 | Default push button | A, B: #66B2FF; C: #969696 | **#969696** | one focus / emphasis line for fields and buttons (D3) |
| D5 | Drop-list combo face | B, C: #383838 like edits; A: not raised | **keep Windows' #333333** | Windows 11 draws a drop-list as a selector in the push-button face; repainting the face means replacing the native drawing of every enabled combo for a severity-2 difference; the focus cue (B-09) is added |
| D6 | Group box line | A, B: single #555555; B alt., C: etched pair #1A1A1A / #464646 | **single L1 #555555**, and the dialog separators follow | the pair's lines are 1.26:1 / 1.46:1 - the pair does not reach FR-005's visibility; C's own condition "the same choice as the separators" is met |
| D7 | Popup frame | B: #555555 for all popups incl. the core; A, C: #1A1A1A | **keep #1A1A1A** (core, 511) | settled; the native frame is F-06 (Inbox) |
| D8 | Row under a native menu bar | A: #2D2D2D; B: #1A1A1A or face; C: #2D2D2D or #1A1A1A | **`COLOR_MENUBAR`** | Git Client's existing rule (FR-001 "Git Client keeps its dark line") |
| D9 | Unfocused selection | A: #464646; C: #3A3A3A | **#464646** | #3A3A3A is 1.03:1 on the input fill |
| D10 | Spin fill | A, B, C: face #2D2D2D (B: or the field) | **#383838 (the field's)** | the date picker's spin sits inside the field; a buddy spin reads as part of its field |
| D11 | Severity, drive picker | A 4; B, C 5 | 4 | rare page, workaround; §3 "unsure -> the lower value" |
| D12 | Severity, viewer arrows | B 4; A, C 3 | 3 | the arrow is a cue, the submenu still opens on hover / Right |
| D13 | Severity, DB Viewer current cell | B, C 4; A 3 | 4 | unreadable text = "function does not work" band |
| D14 | Severity, group box / Renamer column | C 3; A (B) 2 | 2 | lower value when unsure; status is `fix` either way |
| D15 | Live switch with Configuration | A, B, C: severity 3 defect | **artefact** | unreachable (F-24) |
| D16 | PictView popup rows | B: "verify" | **artefact (provisional)** + re-capture | F-34 evidence |
| D17 | Registry search status bar - who draws it | A, B, C: Windows | **the plug-in** (`CStatusBar`, its own bitmap) | finddlg.cpp; decides the package (I3) |
| D18 | Edit / list-box selection | A, B, C: change to #264F78 | **limit** | F-21 |
| D19 | Tab strip designs (sheet vs Git Client underline) | A, B, C: acceptable | no finding | two deliberate designs, both dark and legible |
| D20 | Dialog face of *About* (brand navy) | A: not a defect | no finding | brand surface (`tools/brand`) |

---

## 4. Related items

| Item | Covered by | Recommendation |
|---|---|---|
| `dark-theme-group-box-frames-are-nearly-invisible` (511) | **F-16** | **fixed here** (L1 #555555, 1.85:1 vs 1.38:1 before; dialog separators the same). The closing report says fixed once the checkers accept F-16. |
| `dark-theme-pictview-zoom-dialog-combo-box-shows-a-white` (511) | **F-12** | **fixed here** by the program-wide field rule (focused border #969696), no PictView-specific code; the combo's text selection stays the system blue (F-21, limit) - the closing report should say so, so the maintainer does not read the remaining blue as the item's defect. |
| `dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do` (511) | **F-20** | **fixed here by code** (DPI-scaled insets, saltests of the inset function); the visual check at 125 / 150 / 200 % stays owed (no material above 96 DPI, and no shipped sheet has tab icons) - one line in *Manual checks owed before the next release*. The item can be closed only after that check. |
| `file-comparator-settings-the-colors-page-blocks-a-repaint-in` (Next #2) | **F-35** | **stays open** for the next item; nothing of it is fixed here. Its pages 1-2 have no Dark material (NOT DRIVEN); the next item needs a Dark capture of them once the repaint block is gone, judged against this palette (checkbox, field, group box rules apply there too). |

---

## 5. Material gaps for the after runs

| # | Gap | What the probes must capture |
|---|---|---|
| M-1 | **The core's internal viewer** (F3 on a text file) is not in the catalogue - only its PE Viewer use | the window and every menu-bar popup with the coding submenu (`-surface` / `-wmprint` as for the other native menus), Dark and Default; the VIEW-LINE row; it decides F-03 |
| M-2 | Git Client options: only the *General* page was captured (`gitclient-config-0..6` show the tab strip or *General*) | select each page through Git Client's own tab control (not a `SysTabControl32` - the probe's tab switch did nothing) and capture all seven |
| M-3 | `core-menu-files-new` and `-parent` are 1x1 px | capture *Files > New* after its shell-filled submenu has items (wait and retry until the popup is larger than 30 x 20) |
| M-4 | PictView popups (`pictview-menu-1`, `-3`) missing rows in Dark; DB Viewer *File* popup cut in both themes | capture a popup only after two successive captures are pixel-equal (or after a fixed settle time); F-34 depends on it |
| M-5 | `core-dlg-usermenu` page body blank | capture after the page has painted (same settle rule); it shows edit-list boxes, browse buttons and checkboxes in all states |
| M-6 | Live switch only with the modal Configuration (unreachable) | switch Default -> Dark -> Default with **non-modal** windows open: internal viewer, Find window, Code View, MD View, PictView, Git Client, File Comparator; capture each after each switch (FR-009, the I1 menu conversion and release) |
| M-7 | Checkbox lists not captured: Find's names list (`finddlg2.cpp`, icons from `CreateCheckboxImagelist`), the settings import list (`cfgimpdlg.cpp`), the archiver locations auto-configuration list (`packac.cpp`) | capture each in Dark with a checked and an unchecked row (F-07 / F-11 reach them) |
| M-8 | Control-state crops missing | focused checkbox; disabled checked checkbox; indeterminate checkbox (crop); default + focused push button and a focused non-default one; focused drop-list combo; disabled combo; focused list box with a selection and the same unfocused; focused edit with selected text; a spin hot if drivable (else NOT DRIVEN) |
| M-9 | `ftp-config-0-general` and `ftp-config-3-operations-1` lack the tab strip in both themes | recapture after the sheet has painted (settle rule) - F-20 is checked on these strips |
| M-10 | Everything is at 96 DPI | if the hidden desktop can run the program at another DPI (a per-monitor DPI or `--dpi` seam), capture the sheet tab strips, checkboxes, spins and the viewer menus at 150 %; otherwise record NOT DRIVEN and the person-step line (F-20) |
| M-11 | Default control set for SC-006 | the after runs must repeat every Default capture with the same ids, so that the Default-unchanged comparison covers every changed site (push buttons, fields, lists, group boxes, checkboxes, menus) |
| M-12 | Disk Map debug overlay (`StretchBlt`, `WM_PAINT - 1: t1=...`) in both themes | not a Dark matter; note it so checkers do not report it again (a Debug-build trace) |

Outside the Dark scope, seen by B: the plug-in property sheets show OS-language *Zrušit* / *Nápověda*
next to an English *OK* (also in Default) - a translation leftover for the Inbox (`leftover:512`), not
this feature.

---

## 6. Consistency guards (every implementation agent keeps these)

- **G1 Default untouched.** Every new paint, remap or subclass returns to the native path unless
  `IsDarkThemeActive()` (plug-ins: `SalamanderGeneral->IsDarkThemeActive()`); High Contrast and the
  Classic icon set draw exactly as before. A subclass installed in Dark is removed or inert in
  Default; a live switch back must leave nothing changed (menus released, image lists restored).
- **G2 No colour outside the palette table.** Colours come from `THEME_DARK_SYSCOLORS` through
  `ThemeSysColor(Brush)` / `GetThemeSysColor(Brush)`; never `GetSysColor` (it is the light table) and
  never a literal RGB, except the two explicit Windows-drawn faces named in 1.4 / 1.5. A need for a
  new colour or look goes back to C1.
- **G3 One look per control kind.** Checkbox = the radio family; field / list border = L1 rest, L2
  focus; structure lines = L1; selection = `COLOR_HIGHLIGHT` / `COLOR_HIGHLIGHTTEXT`; disabled text =
  `COLOR_GRAYTEXT` flat; menus = 1.7 in the core and in every plug-in. A fix for one dialog that would
  give its control a different look is not allowed - fix the rule's site instead.
- **G4 The system accent never appears** in a program-drawn or program-remapped pixel in Dark
  (#60CDFF, #0078D7, #0078D4, #005FB8 families); only F-21 / F-22 leave Windows' own selection until
  their items.
- **G5 Pure rules in headers with saltests.** Geometry, ink and remap decisions go into
  `src/common/themes_controls.h` (new, header-only, `<windows.h>` only) and the menu arrow rule into
  `src/common/themes_menu.h`; plug-ins include the headers, never copy the numbers. No change to the
  plug-in interface (FR-012).
- **G6 DPI.** Every new glyph size, inset and stroke scales with the control's DPI
  (`MulDiv(n, dpi, 96)`, `GetDpiForWindow` / the DC's `LOGPIXELSY` as the radio does); no new fixed
  pixel inset.
- **G7 Keyboard cues and focus.** Focus rectangles and accelerator underlines follow
  `WM_QUERYUISTATE` (`UISF_HIDEFOCUS`, `UISF_HIDEACCEL`) as the native control would.
- **G8 Leave alone what the edge cases name**: push-like checkboxes / radios, owner-drawn buttons and
  lists (except the program's own `CButton`, F-19), system dialogs (Open / Save, Browse, colour /
  font pickers), native popups' frames (F-06).
- **G9 Never hide chrome to avoid light pixels** (418): repaint grips, edges and lines in the palette;
  do not remove bands, borders or gripper styles - it moves the layout.
- **G10 No repaint loops, no GDI leaks.** Post-paint overlays use the `WM_PAINT` / `WM_NCPAINT` they
  are given (no `InvalidateRect` from inside a paint); brushes from the theme cache, own pens /
  bitmaps deleted; the probes' idle-CPU and GDI-count rows must stay flat.
- **G11 Measure before fixing.** Each root cause quoted above (F-07, F-11, F-28, F-30) is a reading of
  the code: confirm it on the build first, and record a negative control that fails before the fix.
- **G12 One owner per file.** I1 owns `src/plugins/{codeview,mdview,gitclient,filecomp,diskmap}` menu
  code and `src/viewer*.cpp` menu code (F-03); I2 owns `src/themes.cpp`, `src/gui.cpp`, `src/dialogs*.cpp`,
  `src/common/winlib.cpp` / `sheets.cpp`, `src/plugins/shared/winliblt.cpp` and the two headers; I3 owns
  the remaining plug-in files (Disk Map's path bar is I3, its menu I1). A change outside one's files
  goes through the run.

---

## What the run must decide

- **R1** - F-03 scope: dark owner-drawn menus for the core's internal viewer (= PE Viewer), File
  Comparator and Disk Map in this feature (recommended; documented technique, the largest light
  surface left) or one Inbox item.
- **R2** - F-18: the push-button rest border dims from #9B9B9B to #555555 in every dialog (one line
  family with fields and lists) - a visible change of every dialog; confirm, or keep the rest border
  as Windows draws it and change only the default / focused one (then the browse ▸ buttons next to
  fields will be brighter than the fields).
- **R3** - F-16: the dialog separators (511's etched lines) change together with the group boxes -
  a revision of a 511 decision, justified by FR-005 / SC-005.
- **R4** - the Inbox items to add at the end (`review:512`): F-06, F-22, F-23, F-33, and the
  translation leftover (*Zrušit* / *Nápověda*); F-34 only if M-4 confirms it.
- **R5** - re-capture the material gaps M-1..M-9 in `after1` (and a corrected `before` of M-1, M-2,
  M-4, M-5 from the kept HEAD0 build `%TEMP%\tc512_before_build`) so that the checkers have a before
  image for every finding.

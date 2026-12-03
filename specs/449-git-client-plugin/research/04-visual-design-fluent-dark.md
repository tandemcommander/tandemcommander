# Research 04 - Visual design of the Git window: SourceTree's layout, Tandem Commander's look (Fluent 2, Light and Dark)

Prefix: `DSN`. Research agent 4 of feature 449. Read-only research; no file other than this one was
written. Colour contrast figures were computed with the WCAG 2 relative-luminance formula (the same
formula as `SalTabContrastRatio`, `src/common/saltabs.h:229`); Fluent icon availability was measured
against the pinned package `@fluentui/svg-icons@1.1.344` (the version `tools/brand/fluent-icons/README.md`
pins) with HTTP HEAD-style requests to `unpkg.com/@fluentui/svg-icons@1.1.344/icons/<name>_<size>_<variant>.svg`.

## Scope of this research

How the Git window should *look and be drawn*: the SourceTree layout of the two screenshots
(`temp/git_client/git_client.png`, `temp/git_client/git_client_file_changes.png`) rebuilt in Tandem
Commander's current visual language - the Default (light) and Dark themes of features 028 / 049 / 418,
the Fluent 2 icon set of features 416 / 417 - and how to keep it right under High Contrast and at
125-200 % scaling. It covers: how the program themes its windows today and what a plug-in can reuse
through the plug-in interface (110); the icon pipeline and a full icon inventory for the Git window
with concrete Fluent UI System Icons names (measured as present or missing); a colour token table for
Light, Dark and High Contrast with computed contrast ratios (selection, badges, graph lanes, diff,
status glyphs, banners); typography, metrics and DPI; the pane layout with ASCII mock-ups; and which
parts must be custom-painted and at what cost. Git behaviour, the plug-in architecture, threading,
keyboard shortcuts for commands and settings beyond the look are other agents' topics; they are
touched only where the look depends on them.

## Findings

### F1 - The screenshots, measured (SourceTree for Windows, 100 % scale assumed)

| Region | Measurement in `git_client.png` (1911 x 1249 px) | Notes |
|---|---|---|
| Title + menu | Blue custom title bar (SourceTree's own chrome) with the menu inside it, y 0-30 | Not native chrome; Tandem Commander uses the DWM title bar (dark via `DWMWA_USE_IMMERSIVE_DARK_MODE`) |
| Repository tabs | y 33-55, `tandemcommander x  +  v` | Chrome-like tabs; the active tab white |
| Toolbar | y 58-115 (about **57-60 px**), icons about **22 px**, label **below** the icon, Segoe UI 9 pt | Groups: Commit Pull Push Fetch / Branch Merge / Stash Discard Tag ... right-aligned Git-flow Remote Terminal Explorer Settings; Stash and Discard drawn disabled (grey) |
| Sidebar | x 0-400 (about 375 px content), WORKSPACE rows 25 px, section headers (BRANCHES ...) with a 16 px icon and caps text, a search box 24 px | Selected row ("History") = full-width blue band with white text |
| Filter bar | y 118-140 (22-25 px): `All Branches v`, `[x] Show Remote Branches`, `Date Order v`, `Author Name` search, `Jump to:` | Native-looking combos and checkbox |
| History header | y 143-160 (**about 18-20 px**): Graph, Description, Date, Author, Commit | |
| History rows | **19 px** pitch (170 -> 189) | Selected row: blue band, bold white text; the graph node of HEAD is a hollow ring; ref badges (chips): branch icon + name, light-blue fill, blue 1 px border; an overflow chip `...` |
| Graph | 2 lanes visible (blue, pink), about 12 px lane pitch, filled dots | Lines are anti-aliased |
| Lower split | y 697-1249; left 400-1155 (changed files), right 1157-1911 (commit details) | About 45 / 55 vertical split under the history |
| File list | **24 px** row pitch, 16 px status tiles (orange pencil = modified, green + = added) | Header row: file path + gear v + ... |
| Details | `Commit:`, `Parents:` (a link), `Author:`, `Date:`, `Committer:` in bold labels, message body, a 40 px avatar photo (Gravatar) | Localised date ("ctvrtek 3. prosince 2026") |
| Staging (`git_client_file_changes.png`) | Grey header bands 28 px: *Staged files (1 files)* [Unstage All] [Unstage Selected]; *Unstaged files (1 files)* [Stage All] [Stage Selected]; rows 24 px with a per-row `-` / `+` square button at the right | Status tiles: green `+` (added), purple `?` (untracked) |

### F2 - This repository, measured (density inputs)

`git rev-list --count HEAD` = **3,014** commits; `git for-each-ref refs/heads` = **139** local branches;
`refs/remotes` = **453** remote refs; **15** tags; 0 stashes; subjects (last 2,000): mean **61**
characters, longest **329**. Consequences: the sidebar needs a filter box and collapsed sections by
default (139 + 453 rows); a commit can carry several chips (HEAD + local + remote + tags), so chips need
an overflow rule; the Description column must ellipsize.

### F3 - How Tandem Commander themes itself today (code)

**Model.** Two themes, `THEME_MODE_DEFAULT` / `THEME_MODE_DARK` (`src/themes.h:18-19`). The single
predicate is `IsDarkThemeActive()` = Dark selected **and** High Contrast off (`src/themes.cpp:67-74`):
High Contrast always wins. The Default theme is a strict passthrough to system colours; a window never
darkened is never touched (`THEME_DARKENED_PROP`, `src/themes.cpp:31-33, 234-248`).

**Default (light) colours on this machine** (measured with `GetSysColor`, Windows 11 10.0.26300, apps in
light mode): `COLOR_WINDOW` FFFFFF, `COLOR_WINDOWTEXT` 000000, `COLOR_BTNFACE` F0F0F0, `COLOR_BTNTEXT`
000000, `COLOR_HIGHLIGHT` **0078D7** / `COLOR_HIGHLIGHTTEXT` FFFFFF, `COLOR_GRAYTEXT` 6D6D6D,
`COLOR_HOTLIGHT` 0066CC, `COLOR_BTNSHADOW` A0A0A0, `COLOR_3DLIGHT` E3E3E3, `COLOR_INFOBK` FFFFE1,
`COLOR_MENUHILIGHT` 3399FF.

**Dark chrome palette** (`src/common/themes_palette.h:22-49`, the `ThemeSysColor` table): WINDOW
**383838** (56), WINDOWTEXT F0F0F0, BTNFACE **2D2D2D** (45), BTNTEXT F0F0F0, BTNSHADOW 1A1A1A,
BTNHIGHLIGHT 464646, 3DLIGHT 3A3A3A, 3DDKSHADOW 101010, HIGHLIGHT **264F78** / HIGHLIGHTTEXT FFFFFF,
GRAYTEXT 969696, HOTLIGHT 66B2FF, APPWORKSPACE 262626, INFOBK 323232, MENU 2D2D2D. Rule of 049: input
surfaces (COLOR_WINDOW 383838) sit *lighter* than the face (2D2D2D), enforced by saltests
(`themes_palette.h:14-16`). Contrast floors of 028 (SC-005): text >= 4.5:1, secondary/disabled >= 3:1
(`themes_palette.h:12-13`).

**Dark panel palette** (`themes_palette.h:58-92`): item background **202020**, focused item 3A3A3A,
hover (`ITEM_BK_HIGHLIGHT`) 303030, text F0F0F0, selected text FF6E6E (Salamander's red selection),
caption 264F78. **Dark viewer palette** (`themes_palette.h:96-100`): **1E1E1E** background, DCDCDC text,
selection 264F78. The light panel scheme "Salamander" (`src/salamdr1.cpp:525-576`) uses system colours
with **red** selected names and a grey (E8E8E8) focus bar - not the Windows blue selection.

**What the program paints itself, by control** (`ThemeApplyChildEnumProc`, `src/themes.cpp:1156-1363`):

| Control | Dark technique | Reference |
|---|---|---|
| Top-level frame | `DwmSetWindowAttribute(DWMWA_USE_IMMERSIVE_DARK_MODE)` - dark title bar | `themes.cpp:234-248` |
| Push buttons, checkboxes | `SetWindowTheme(L"DarkMode_Explorer")` | `themes.cpp:1192-1193` |
| Radio buttons, group boxes | visual style stripped (classic) + subclass repainting glyph / frame dark | `themes.cpp:1171-1191` |
| Edit | `DarkMode_CFD` (dark border); `DarkMode_Explorer` when it has scroll bars; disabled edits repainted flat | `themes.cpp:1195-1213` |
| ComboBox / ComboBoxEx | `DarkMode_CFD` (the drop-down list needs its own `SetWindowTheme` - 427 trap in File Comparator, `src/plugins/filecomp/controls.cpp:696-710`) | `themes.cpp:1250-1254` |
| ListBox, ScrollBar, any window with `WS_VSCROLL`/`WS_HSCROLL` | `DarkMode_Explorer` (dark scroll bars) | `themes.cpp:1214-1218, 1352-1360` |
| ListView | `DarkMode_Explorer` + `ListView_SetBkColor/TextBkColor/TextColor` = COLOR_WINDOW / WINDOWTEXT (383838 / F0F0F0); header `DarkMode_ItemsView` + a subclass that repaints every header item (`ThemePaintDarkHeaderItem`, CDRF_SKIPDEFAULT, incl. the 407 sort chevron); checkbox state images regenerated | `themes.cpp:1284-1341, 1039-1154` |
| TreeView | `DarkMode_Explorer` + `TreeView_SetBkColor/TextColor` | `themes.cpp:1342-1347` |
| Status bar | whole repaint by subclass | `themes.cpp:1241-1249` |
| Date picker, hot-key control | grayscale remap of the native rendering | `themes.cpp:1255-1264` |
| Progress bar | classic + `PBM_SETBKCOLOR/BARCOLOR` | `themes.cpp:1265-1283` |
| Tooltips | classic + `TTM_SETTIPBKCOLOR/TEXTCOLOR` (INFOBK / INFOTEXT) | `themes.cpp:1393-1411` |
| Rebar | same `WS_BORDER | RBS_BANDBORDERS` and grips in both themes; `RB_SETCOLORSCHEME` 464646 / 1A1A1A in Dark; grip middle repainted in `ThemeRebarCustomDraw` (418) | `themes.cpp:260-292, 294-` |
| Menus (core) | owner-drawn by the program's own `CMenuBar` / `CMenuPopup` (`src/menubar.cpp`, `src/menu3.cpp` use `ThemeSysColor`) | - |
| Native `HMENU` in plug-in windows | owner-drawn locally (`src/plugins/codeview/darkmenu.h`, `src/plugins/mdview/darkmenu.h`, feature 037; per-DPI fonts since 424) | - |
| Toolbar glyphs | SVG icon sets rasterized per theme (416); legacy bitmaps adapted (`ThemeDarkAdaptColor`, `themes_palette.h:115-142`; 427 `themes_bitmap.h`) | - |

The program deliberately does **not** call the undocumented `SetPreferredAppMode` (`themes.cpp:1118-1121`),
so anything native that only that API darkens stays light: native `HMENU` popups (hence the owner-drawn
menus), the shell's context menus, the common file dialogs' own chrome, `MessageBox` from `user32`. A
`DarkMode_ItemsView` header keeps black label text (hence the repaint).

**Run-time theme switch.** `SetThemeMode` (`themes.cpp:1523-1557`) repoints the palettes, swaps the main
window class brush, runs `ColorsChanged(TRUE, FALSE, TRUE)` - which reaches plug-ins as
`PLUGINEVENT_COLORSCHANGED` (`src/plugins/shared/spl_base.h:481`) - rebuilds rebar bands, re-applies
`ThemeApplyToDialog` to the main window, `SWP_FRAMECHANGED` and redraws. Feature 427 made PictView and
File Comparator rebuild their chrome on that event (live switch both ways); the 036 contract allows a
plug-in window to adopt a new theme only on reopen (`specs/036-plugin-dark-theme/contracts/plugin-theme-api.md`,
"Versioning"), but 427 set the better precedent.

**What a plug-in can call** (`src/plugins/shared/spl_gen.h:3488-3545`, interface 105/106):
`IsDarkThemeActive`, `GetThemeSysColor`, `GetThemeSysColorBrush`, `ThemeApplyToDialog`,
`ThemeApplyToTopLevel`, `ThemeHandleCtlColor`, `ThemeSubclassPropSheetFrame`. **Not exported**:
`ThemeApplyToWindowTree` (re-theme late-created children - a plug-in calls `ThemeApplyToDialog` on the
parent instead), `ThemeApplyToTooltip` (a plug-in must strip the tooltip's visual style and set its
colours itself), `ThemePaintDarkHeaderItem` (reached only through `ThemeApplyToDialog`'s listview
subclass), the active **icon set** (Fluent 2 / Classic, `GetActiveIconSet`), the **panel tab style**
(Square / Rounded, 423), the SVG renderer (`CreateSetSVGIcon`, `RenderSVGImage`, `src/svg.cpp:179-347`)
and the panel colour scheme's identity (only `GetCurrentColor(SALCOL_*)`, `spl_gen.h:1565`). A plug-in
also has no High Contrast query (it can call `SystemParametersInfo(SPI_GETHIGHCONTRAST)` itself).

**GUI services a plug-in gets from the core** (`src/plugins/shared/spl_gui.h`): `CreateMenuPopup`
(:2068), `CreateMenuBar`, `CreateToolBar` (:2102) - the program's own theme-aware menus and toolbar
(DBViewer uses both: `src/plugins/dbviewer/dbviewer.cpp`). The core toolbar draws a label only **to the
right** of the icon (`TLB_STYLE_TEXT` + `TLBI_STYLE_SHOWTEXT`, `spl_gui.h:1182-1229`; layout
`src/toolbar2.cpp:290, 520`) - there is no "label under the icon" style, and `TLB_STYLE_VERTICAL`
excludes text. These services are system-DPI (the core is system-aware, see F5).

**File Comparator's diff colours** are a user-configurable table with light defaults
(`src/plugins/filecomp/filecomp.cpp:447`, `dialogs2.cpp`), not a Dark palette: 427 themed its chrome
but its change colours stay what the user configured. There is no shared "diff palette" in the tree.

**Rules from earlier features that bind the Git window**:
- 407: in Dark the header is painted by the program; a probe must check **painted pixels**, not format
  bits (`find_sort_probe.ps1` hashes PrintWindow captures in both themes).
- 418: the same chrome, grips and layout in both themes - never hide or drop chrome in Dark to avoid
  light pixels; colour it instead.
- 049: input surfaces lighter than the face in Dark; listview headers repainted with light labels.
- 416 / 417: every icon of the set has a hand-made dark variant used verbatim; no colour equal to an
  image-list transparent key (`#FF00FF`, `#F0F0F0`, `#2D2D2D`); outline colours >= 3:1 against the face
  of their theme and legible on the menu highlight (`tools/brand/fluent-icons/check_iconset.py:5-20`);
  a new plug-in of the tree needs its id in `SalIconSetPluginId` and a set icon + dark (CLAUDE.md).
- 427: a `TB_ADDBITMAP` bitmap keeps the system face as its background key; a rebar band keeps the colours
  it was inserted with; a probe capture reads the window surface (repaint with `RDW_UPDATENOW`).

**High Contrast.** Under HC `IsDarkThemeActive()` is FALSE, so the Light code paths run with system
colours. Only the tab strip reads `IsThemeHighContrast()` (`src/tabwnd.cpp:1096`); the SVG icon sets do
not adapt to HC (`src/svg.cpp:143` keys only on `IsDarkThemeActive`), i.e. light-theme Fluent icons are
drawn on an HC background (their white paper underlay / halo keeps them visible on black, not verified on
screen here).

**Windows 11 chrome.** No `DWMWA_WINDOW_CORNER_PREFERENCE`, no `DWMWA_SYSTEMBACKDROP_TYPE` (Mica), no
`DwmExtendFrameIntoClientArea` anywhere in `src/` (grep). Top-level windows get Windows 11's default
rounded corners from DWM; the client area is painted opaque with GDI.

### F4 - The icon system (416 / 417)

- **Format and pipeline.** Icons are 16 x 16 viewBox SVGs, generated by `tools/brand/fluent-icons/gen_fluent.py`
  (toolbar, 95 + 95 dark) and `gen_fluent_plugins.py` (plug-ins, 33 + 33) from Fluent UI System Icons
  1.1.344 (MIT, pinned by sha512; the package is not vendored, the build never runs the generator).
  Output committed under `src/res/iconsets/fluent/` (+ `dark/`, `plugins/`, `plugins/dark/`) and
  deployed as `iconsets\fluent\` beside the exe.
- **Palette and roles** (`gen_fluent.py:20-31`): Light ink 242424, blue 0F6CBD, red C50F1F, green 107C10,
  folder FFCF5C / A86F00, paper FFFFFF, archive E3D5FA / 7A3FC8, blue fill CFE4FA, drive fill E2E2E2;
  Dark ink E8E8E8, blue 62ABF5, red FF7A7A, green 6CCB5F, folder E5B443 / FFD97A, paper 454545, archive
  4D3F6E / C3A3FF, blue fill 264A70, drive fill 4C4C4C; plug-ins add greenFill DFF6DD / 28452A and
  onAccent FFFFFF / 1E1E1E. Roles: ink, blue, red, green, folder, doc, arch, blueduo, drive, greenduo.
  Outline icons get a paper underlay (their `_filled` shape) or a 1 px halo (FFFFFF / 1E1E1E) so they
  stay legible on the dark-blue menu highlight. Badges: a 12 px glyph on a cut-out plate in the
  bottom-right corner, or a filled accent disc with a glyph cut in (417).
- **Rasterization.** The vendored, **patched** nanosvg (`src/common/dep/nanosvg/`; 416 fixed its arc
  sweep handling) at draw time, scaled by the **system** DPI (`src/svg.cpp:184, 241`); a hand-made dark
  file is drawn verbatim, otherwise the light file is adapted (`ThemeDarkAdaptSVGImage`). Icon sizes
  follow `IconSizes[ICONSIZE_16]` = 16 / 20 / 24 / 32 at 100 / 125 / 150 / 200 % (`src/consts.h:1641`).
- **Plug-ins.** The core draws a shipped plug-in's set icon (bar, menus, manager, Change Drive, tabs) by
  its id; the plug-ins' **own windows, toolbars and menu items are unchanged** (417 limits). A plug-in
  has no API to rasterize the set's SVGs or to learn the active set - the Git window must carry its own
  icons and its own rasterizer (nanosvg is header-only, so a plug-in project can compile it).
- **Fluent availability, measured** (sizes present in 1.1.344; r = regular, f = filled):
  - all of 12/16/20/24: `add_circle`, `arrow_circle_down`, `arrow_circle_up`, `arrow_sync`,
    `arrow_counterclockwise`, `dismiss_circle`, `globe`, `server`, `search`, `edit`, `question_circle`,
    `prohibited`, `warning`, `error_circle`, `lock_closed`, `lock_open`, `add`, `subtract`, `chevron_down`,
    `chevron_right`, `chevron_up`, `person`, `person_circle`, `people`, `filter`, `arrow_up`, `arrow_down`,
    `info`, `dismiss`, `arrow_clockwise`, `split_vertical`, `split_horizontal`, `circle`, `record`,
    `square`, `cube`, `eye`, `checkmark`, `toolbox`, `panel_right`, `calendar`, `clock`, `link`, `open`.
  - 16/20/24: `branch`, `branch_fork`, `branch_compare`, `merge`, `arrow_split`, `arrow_download`,
    `arrow_upload`, `cloud_arrow_down`, `cloud_arrow_up`, `cloud`, `cloud_sync`, `cloud_archive`, `archive`,
    `archive_multiple`, `box`, `stack`, `arrow_undo`, `tag`, `tag_multiple`, `tag_add`, `tag_lock`, `flow`,
    `code`, `folder_open`, `open_folder`, `folder_link`, `panel_left`, `panel_left_text`,
    `panel_left_expand`, `settings`, `history`, `document_edit`, `document_bullet_list`,
    `task_list_square_ltr`, `add_square`, `subtract_square`, `rename`, `arrow_swap`, `copy`,
    `square_multiple`, `question`, `eye_off`, `storage`, `database`, `more_horizontal`,
    `text_bullet_list_tree`, `list`, `arrow_sort`, `document_split_hint`, `layout_row_two`,
    `layout_column_two`, `checkbox_indeterminate`, `document_add`, `document_dismiss`, `document_copy`,
    `document_lock`, `document_error`, `shield_error`, `square_hint`, `link_multiple`, `circle_off`,
    `box_search`, `window_dev_tools`, `arrow_import`, `arrow_export`, `send`.
  - 20/24 only (need scaling to 16): `drawer`, `drawer_arrow_download`, `drawer_add`, `box_arrow_up`,
    `box_multiple`, `tray_item_add`, `arrow_reset`, `cube_tree`, `branch_fork_link`, `branch_fork_hint`,
    `arrow_circle_down_double`, `arrow_counterclockwise_dashes`, `checkmark_square`, `copy_select`,
    `person_tag`, `text_word_count`, `column_triple`, `tab_add`, `lock_multiple`.
  - 20 only: `window_console`, `warning_shield`, `arrow_curve_up_right`, `panel_bottom`.
  - **absent**: `git`, `git_branch`, `merge_branch`, `arrow_merge`, `merge_variant`, `diff`, `cherry`,
    `whitespace`, `arrow_fetch` - Fluent has **no Git logo, no cherry-pick and no diff glyph**.

### F5 - Fonts, DPI, metrics

- **UI font.** The core's GUI font is the *icon title* font (`GetSystemGUIFont`, `src/mainwnd1.cpp:1379-1391`):
  Segoe UI 9 pt on Windows 11. "Segoe UI Variable" is not used anywhere (grep); the About wordmark uses
  "Segoe UI" (`src/logo.cpp:50`). The panel font is user-configurable.
- **Monospace.** The Code Viewer defaults to **Consolas** and deliberately moved away from Cascadia Mono
  ("hand-hinted for ClearType at the sizes a viewer uses", `src/plugins/codeview/config.cpp:19-22, 38,
  179-192`); the FTP log uses Consolas (`src/plugins/ftp/fs1.cpp:105`); the Markdown viewer's CSS lists
  `Consolas, 'Cascadia Mono', monospace`.
- **DPI.** The process is **system-DPI aware** (`<dpiAware>true</dpiAware>`, `src/manifest.xml:43`).
  Feature 424 made the Code / Markdown Viewer windows **per-monitor v2** per thread
  (`TcWebEnterPerMonitorDpiThread`, `SetThreadDpiAwarenessContext`, `src/common/webhost/webhost.cpp:43-72`),
  with `WM_DPICHANGED`, per-DPI menu fonts and `GetSystemMetricsForDpi`. Core GUI services (menus,
  toolbar, SVG icons) scale by the system DPI only.
- **Tab strip metrics** (404/423): 29 px at 96 DPI with Segoe UI 9 pt (`SalTabStripHeight`,
  `src/common/saltabs.h:197-198`); colours mixed from the theme's face/shadow/highlight/text
  (`SalTabStripColorsGet`, :163-172); Square is the default style (:182-183); HC never mixes.
- **No antialiasing library in use for shapes**: no GDI+ or Direct2D in the core (grep; PictView's
  `wiawrap.cpp` only); 404 anti-aliases tab shapes by rasterizing nanosvg paths into a DIB and
  `AlphaBlend`.

### F6 - Computed contrast (WCAG 2) of the proposed tokens

Base surfaces (Light / Dark): content FFFFFF / 202020, sidebar F7F7F7 / 262626, chrome F0F0F0 / 2D2D2D,
diff FFFFFF / 1E1E1E.

| Pair | Light | Dark |
|---|---|---|
| Primary text on content (000000 / F0F0F0) | 21.00 | 14.30 |
| Primary text on chrome | 18.43 | 12.08 |
| Primary text on sidebar | - | 13.28 |
| Secondary text (GRAYTEXT 6D6D6D / 969696) on content | 5.17 | 5.51 |
| Secondary text on chrome | 4.54 | 4.66 |
| Section header (5C5C5C / A8A8A8) on sidebar | 6.24 | 6.36 |
| Focused selection text FFFFFF on 0078D7 / 264F78 | **4.50** (exactly the floor) | 8.50 |
| Unfocused selection text on CCE4F7 / 37373D | 16.01 | 10.37 |
| Hover text on E5F3FF / 303030 | 18.60 | 11.58 |
| Link 0066CC / 66B2FF on content | 5.57 | 7.28 |
| Toolbar text on hot E1E1E1 / 3D3D3D | 16.06 | 9.53 |
| Toolbar text on pressed D2D2D2 / 4A4A4A | 13.89 | 7.78 |
| Disabled toolbar label A0A0A0 on F0F0F0 / 7A7A7A on 2D2D2D | 2.29 (fails 3:1) | 3.21 |
| Disabled label GRAYTEXT 6D6D6D on F0F0F0 / 8C8C8C on 2D2D2D | 4.54 | 4.10 |

**Graph lanes.** A single palette for both themes is possible only inside the luminance window
0.143-0.30 (3:1 against both FFFFFF and 202020). Measured: Fluent shared-colour candidates 0F6CBD,
C239B3, CA5010, 8764B8, 038387, D13438, 986F0B, 4F6BED, E3008C, 7A7574 reach 4.5-5.4 on white but only
**3.03-3.62 on 202020 and 2.45-2.93 on the Dark hover (303030)**; 13A10E is 3.42 on white; 00A89E fails
on white (2.96). A **per-theme palette with the same hue order** does far better:

| # | Hue | Light | on FFFFFF | on CCE4F7 (unfocused sel.) | on E5F3FF (hover) | Dark | on 202020 | on 1E1E1E | on 303030 (hover) | on 264F78 (focused sel.) | on 37373D |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | blue | 0F6CBD | 5.38 | 4.10 | 4.77 | 4FA3F7 | 6.14 | 6.28 | 4.97 | 3.20 | 4.46 |
| 2 | magenta | B4009E | 6.11 | 4.66 | 5.41 | E67CDA | 6.41 | 6.56 | 5.19 | 3.34 | 4.65 |
| 3 | green | 0E7A0D | 5.51 | 4.20 | 4.88 | 54C24F | 7.14 | 7.31 | 5.79 | 3.72 | 5.18 |
| 4 | orange | C43E00 | 5.20 | 3.97 | 4.61 | F7894A | 6.70 | 6.85 | 5.43 | 3.49 | 4.86 |
| 5 | purple | 6B48C8 | 6.20 | 4.73 | 5.49 | B49BF0 | 6.90 | 7.06 | 5.59 | 3.60 | 5.00 |
| 6 | teal | 00777A | 5.36 | 4.08 | 4.74 | 3CC6C9 | 7.85 | 8.03 | 6.36 | 4.09 | 5.69 |
| 7 | red | C50F1F | 6.07 | 4.62 | 5.37 | FF6B6B | 5.87 | 6.01 | 4.76 | 3.06 | 4.26 |
| 8 | gold | 8A6300 | 5.43 | 4.14 | 4.81 | D6AE2E | 7.72 | 7.90 | 6.26 | 4.03 | 5.60 |
| 9 | indigo | 3B57D4 | 6.00 | 4.57 | 5.31 | 8DA2FF | 6.78 | 6.94 | 5.50 | 3.54 | 4.92 |
| 10 | pink | BF0077 | 6.03 | 4.60 | 5.34 | FF6FB5 | 6.36 | 6.50 | 5.15 | 3.31 | 4.61 |

On the **Light focused selection (0078D7)** every light lane is **1.16-1.38** - invisible - so the
selection fill must not cover the graph, or the lanes need a halo (see Rec7).

**Ref badges (chips).** Text on chip fill and chip border on the row background:

| Chip | Light fill / text / border | text:fill | border:bg | Dark fill / text / border | text:fill | border:bg |
|---|---|---|---|---|---|---|
| Local branch | DCEBFA / 0F548C / 0F6CBD | 6.49 | 5.38 | 1B3A5C / A9D3FF / 4A90D9 | 7.45 | 4.87 |
| Current branch (HEAD) | 0F6CBD / FFFFFF bold / 0F6CBD | 5.38 | 5.38 | 1F6FBF / FFFFFF bold / 1F6FBF | 5.14 | 3.17 |
| Remote branch | EBEBEB / 424242 / 8A8A8A | 8.43 | 3.45 | 3A3A3A / D6D6D6 / 7A7A7A | 7.83 | 3.80 |
| Tag | FFF4CE / 5C4300 / B08B00 | 8.45 | 3.21 | 3D3514 / F2D16B / A88B1C | 8.21 | 4.95 |
| Stash | EFE6FB / 5B2C9E / 7A3FC8 | 7.56 | 6.23 | 3A2E55 / D4BFFF / 9070D8 | 7.46 | 4.26 |
| Detached HEAD | FDE7E9 / A4262C / C50F1F | 6.15 | 6.07 | 4A1F22 / FFA8AB / D9525A | 7.58 | 4.12 |

Chip fills alone are 1.03-1.43 against their row (by design - the border and text carry the contrast);
a chip on the Light focused selection reads only by its fill (DCEBFA on 0078D7 = 3.71); its text drawn
directly on the selection would be 1.75 (0F548C on 0078D7) - so chips keep their own fill on selected rows.

**Diff.**

| Element | Light (fg on bg) | ratio | Dark (fg on bg) | ratio |
|---|---|---|---|---|
| Context line | 1F1F1F on FFFFFF | 16.48 | D4D4D4 on 1E1E1E | 11.25 |
| Added line | 1F1F1F on E6FFEC | 15.60 | D4D4D4 on 1D3324 | 9.13 |
| Added word (intra-line) | 1F1F1F on ABF2BC | 12.68 | E8E8E8 on 2C5A39 | 6.52 |
| Removed line | 1F1F1F on FFEBE9 | 14.37 | D4D4D4 on 3D2124 | 9.83 |
| Removed word | 1F1F1F on FFC0BA | 10.60 | E8E8E8 on 6E2E34 | 8.15 |
| Hunk header | 0550AE on DDF4FF | 6.68 | 9CC9FF on 1D2D44 | 8.08 |
| Line numbers (context) | 57606A on F6F8FA | 6.00 | 939393 on 252526 | 4.98 |
| Line numbers (added) | 57606A on D1F8D9 | 5.52 | 939393 on 1A2B1F | 4.85 |
| Line numbers (removed) | 57606A on FFD7D5 | 4.85 | 939393 on 33201F | 5.00 |
| `+` marker | 116329 on E6FFEC | 7.00 | 7EE2A0 on 1D3324 | 8.56 |
| `-` marker | 82071E on FFEBE9 | 9.16 | FF9492 on 3D2124 | 6.87 |
| Search hit | 1F1F1F on FFF8C5 | 15.29 | 1E1E1E on D7BA7D | 8.90 |

(A first attempt with GitHub's line-number grey 6E7781 gave 3.45-4.27 - below the floor - hence 57606A;
Dark 858585 gave 4.04-4.16, hence 939393.)

**Status tiles** (filled rounded square, glyph cut in; tile vs row background, glyph vs tile):

| Status | Light tile | tile:bg = glyph(FFFFFF):tile | Dark tile | tile:bg (202020) | glyph(1E1E1E):tile |
|---|---|---|---|---|---|
| Added | 107C10 | 5.37 | 6CCB5F | 8.03 | 8.21 |
| Modified | BC4B09 | 5.06 | F7A35C | 8.03 | 8.22 |
| Deleted | C50F1F | 6.07 | FF7A7A | 6.45 | 6.60 |
| Renamed | 0F6CBD | 5.38 | 62ABF5 | 6.72 | 6.88 |
| Copied | 00777A | 5.36 | 3CC6C9 | 7.85 | 8.03 |
| Untracked | 7A3FC8 | 6.23 | C3A3FF | 7.76 | 7.94 |
| Ignored | 707070 | 4.95 | A0A0A0 | 6.23 | 6.38 |
| Conflicted | DA3B01 | 4.56 | FF8C5A | 7.10 | 7.26 |
| Type change | 8A6300 | 5.43 | D6AE2E | 7.72 | 7.90 |

On the Light focused selection a tile drops to 1.19 (107C10 on 0078D7) - a 1 px HIGHLIGHTTEXT ring
(FFFFFF on 0078D7 = 4.50) restores it; Dark tiles stay >= 3.36 on 264F78.

**Banners and ahead/behind.** Light warning 1F1F1F on FFF4CE 14.98 (icon 8A6100 5.03); error 1F1F1F on
FDE7E9 13.96 (icon A80000 6.67); success on DFF6DD 14.41; info on EBF3FC 14.72. Dark warning F3F2F1 on
433519 10.66 (icon FCE100 9.03); error on 442726 12.01 (icon F1707B 4.70); success on 393D1B 10.11; info
on 1F3048 11.93. Ahead chip 0F548C on DCEBFA 6.49 / A9D3FF on 1B3A5C 7.45; behind 8A4B00 on FDEBD3 5.83 /
F5C07A on 45300F 7.55.

## Recommendations

### Rec1 - Follow Tandem Commander's theme, live (MVP)

The Git window has no theme setting of its own: Light when the program is in Default, Dark when
`IsDarkThemeActive()`, system colours under High Contrast. It reacts to `PLUGINEVENT_COLORSCHANGED`
(posted to the Git window's thread if it runs on its own) and to `WM_SYSCOLORCHANGE` /
`WM_SETTINGCHANGE` (HC and accent changes) by re-resolving its token table, re-rasterizing icons,
calling `ThemeApplyToTopLevel` + `ThemeApplyToDialog` on the frame (re-themes native children and their
scroll bars; restores Light because of `THEME_DARKENED_PROP`), re-applying its own list colours **after**
that call (it sets listviews to COLOR_WINDOW, see Rec3), re-theming its tooltips itself, and redrawing with
`RDW_UPDATENOW`. Reason: 427 showed users expect a live switch; the 036 "on reopen" allowance would make
the Git window the odd one out.

### Rec2 - One token table, derived from the theme (MVP)

All painting reads named tokens resolved once per theme change; no literal colour in drawing code; Light
tokens that have a system colour equivalent use `GetThemeSysColor` (so a user's Windows colours still
flow through in Default), fixed hex values only where Windows has no slot. The table:

| Token | Light | Dark | High Contrast |
|---|---|---|---|
| `bg.content` (history, file lists, details) | FFFFFF (COLOR_WINDOW) | **202020** (= Dark panel item background) | COLOR_WINDOW |
| `bg.code` (diff) | FFFFFF | **1E1E1E** (= Dark viewer background) | COLOR_WINDOW |
| `bg.sidebar` | F7F7F7 (WINDOW/BTNFACE 50 %) | 262626 (APPWORKSPACE) | COLOR_WINDOW |
| `bg.chrome` (menu, toolbar, filter bars, pane headers, status bar) | F0F0F0 (COLOR_BTNFACE) | 2D2D2D | COLOR_BTNFACE |
| `bg.input` (search boxes, commit message) | FFFFFF | 383838 (COLOR_WINDOW, 049 rule) | COLOR_WINDOW |
| `line.splitter` / pane border (1 px) | D1D1D1 | 464646 (= 418 band border highlight) | COLOR_WINDOWTEXT |
| `text.primary` | 000000 (WINDOWTEXT) | F0F0F0 | COLOR_WINDOWTEXT |
| `text.secondary` (date, counts, hints) | 6D6D6D (GRAYTEXT) | 969696 | COLOR_GRAYTEXT (HC: WINDOWTEXT if GRAYTEXT fails 4.5) |
| `text.section` (BRANCHES, TAGS ...) | 5C5C5C, semibold caps | A8A8A8 | COLOR_WINDOWTEXT |
| `sel.focus.bg` / `.fg` | 0078D7 / FFFFFF (HIGHLIGHT) | 264F78 / FFFFFF | COLOR_HIGHLIGHT / HIGHLIGHTTEXT |
| `sel.nofocus.bg` / `.fg` | CCE4F7 / 000000 | 37373D / F0F0F0 | COLOR_HIGHLIGHT / HIGHLIGHTTEXT (+ dotted border) |
| `hover.bg` | E5F3FF | 303030 (= Dark panel hover) | none (no fill; HC uses focus/selection only) |
| `link` | 0066CC (HOTLIGHT) | 66B2FF | COLOR_HOTLIGHT |
| `focus.ring` (1 px, keyboard cues only) | 000000 | F0F0F0 | COLOR_WINDOWTEXT |
| `tb.hot` / `tb.pressed` | E1E1E1 / D2D2D2 | 3D3D3D / 4A4A4A | HIGHLIGHT / HIGHLIGHT + frame |
| `tb.disabled.text` | 6D6D6D (not A0A0A0: 2.29) | 8C8C8C | COLOR_GRAYTEXT |
| graph lanes 1-10 | F6 Light column | F6 Dark column | all COLOR_WINDOWTEXT, lanes told apart by position |
| chips | F6 chip table | F6 chip table | no fill, 1 px WINDOWTEXT border, WINDOWTEXT text; HEAD chip = HIGHLIGHT fill |
| diff | F6 diff table | F6 diff table | no tints; `+`/`-` gutter markers, changed words underlined + HIGHLIGHT/HIGHLIGHTTEXT |
| status tiles | F6 tile table | F6 tile table | outline tile in WINDOWTEXT, glyph WINDOWTEXT |
| banners | F6 banners | F6 banners | COLOR_INFOBK / INFOTEXT + 1 px WINDOWTEXT border |

The tokens live in one header of the plug-in (pure data + a saltests-style contrast test, like
`themes_palette.h` + `TestIconSet416`), so every pair of F6 is a unit-tested floor.

### Rec3 - Content background in Dark: the panels' 202020, not the dialogs' 383838 (MVP)

The Git window is a working surface like the file panels and the viewers, not a dialog. Lists on
383838 (what `ThemeApplyToDialog` gives a listview) would look like a property page and make the
1-px splitters and chips weaker. So: call `ThemeApplyToDialog` (scroll bars, header repaint, edits,
combos), then set the history / file-list / tree colours to `bg.content` again, and paint rows ourselves
(Rec12). Inputs (search boxes, commit message) stay 383838 - the 049 convention "inputs lighter than the
face" - which also marks them as editable.

### Rec4 - Layout: SourceTree's, measured in DIP (MVP)

All sizes are device-independent pixels at 96 DPI, scaled by the window's DPI.

**History view (Light)**

```
+-------------------------------------------------------------------------------------------------------+
| [icon] tandemcommander - Git                                              (DWM title bar)  _  []  X     |
+-------------------------------------------------------------------------------------------------------+
| File  Edit  View  Repository  Actions  Tools  Help                                       menu bar  20   |
+-------------------------------------------------------------------------------------------------------+
| [#] tandemcommander  x | [#] other-repo  x |  +                                     repo tab strip 29   |
+-------------------------------------------------------------------------------------------------------+
|  (+)    (v)2  (^)1  (cloud) | (Y)    (><)  | (drawer)  (undo)  (tag)      (flow) (cloud) (>_) (dir) (gear)|
| Commit  Pull  Push  Fetch   | Branch Merge | Stash    Discard  Tag      Git-flow Remote Term Explorer Set.|  toolbar 56
+----------------------+--------------------------------------------------------------------------------+
| WORKSPACE            | [All Branches v] [x] Show Remote Branches [Date Order v]  [Author...  ] Jump to [   ]| filter 28
|   [e] File Status  3 +--------+---------------------------------------------+-------------+--------+-----+
| # [h] History        | Graph  | Description                                 | Date        | Author | Commit | hdr 22
|   [s] Search         |  (o)   | [Y main][c origin/main][+1] backlog: GitHub | 3 Dec 16:25 | P. St. | 3a69435| row 20
| [Filter...       (s)]|   *    | [c origin/448-tabs...] [448] Panel tabs are | 3 Dec 09:53 | P. St. | 202f93d|
| v [Y] BRANCHES       |   *    | [c origin/447...] [Y 447-installer...] [447]| 2 Dec 07:20 | P. St. | 4f5d1d2|
|     (o) main    ^1   |   *-+  | [446] merge main                            | 1 Dec 23:10 | P. St. | e51a781|
|         448-tabs...  |   * |  | [446] The internal viewer finds accented ...| 1 Dec 23:09 | P. St. | 7eabd53|
| > [T] TAGS        15 |   | *  | backlog(app): 1 changes (body)              | 1 Dec 20:54 | P. St. | 0726e47|
| > [c] REMOTES        +--------+------------------------+------------------+-------------+--------+--------+
| > [=] STASHES        | [By status v] [list v] (6 files) (s) | [+] backlog/items/a-.../desc.md  [gear v] [...] | pane hdr 28
| > [L] SUBMODULES     | [M] backlog/BACKLOG.md               | Commit: 3a694356f58d... [3a69435] (copy)        |
|                      | [+] backlog/items/a-webview2-.../desc| Parents: 202f93dc (link)   (PS) initials 32     |
|                      | [+] backlog/items/prohlizec-.../desc | Author: Pavel S. <...>  Date: Thu 3 Dec 16:25   |
|                      | [+] backlog/items/the-rendering-...  | ------------------------------------------------ |
|                      |                                      | @@ -0,0 +1,42 @@                       (mono)  |
|                      |                                      |    1 + # WebView2 helper process exit ...       |
+----------------------+--------------------------------------+-------------------------------------------------+
| main  ^1 v0 | 3,014 commits | git 2.51.1 | LFS 3.7.1 | idle                                    status bar 22  |
+-------------------------------------------------------------------------------------------------------+
```

**File Status view (Light)** - the lower and upper split become the staging area (second screenshot):

```
+----------------------+--------------------------------------+-------------------------------------------------+
| WORKSPACE            | [Pending, by path v] [list v]   (s)  | [M] src/foo.cpp                  [gear v] [...] |
| # [e] File Status  2 | Staged files (1)  [Unstage All] [Unstage Selected] | Hunk 1: lines 10-17   [Unstage hunk]|
|   [h] History        | [+] README - Kopie (2).md        (-) |   10   10    unchanged line                     |
|   ...                |                                      |   11       - removed line                       |
|                      |--------------------------------------|        11  + added line   (word highlight)      |
|                      | Unstaged files (1)  [Stage All] [Stage Selected]   |                                    |
|                      | [?] README - Kopie.md            (+) |                                                 |
+----------------------+--------------------------------------+-------------------------------------------------+
| (PS) [ Summary of the change (50 | 72 ruler)                                                            ] |
|      [ body ...                                                                                          ] |
|      [ ] Amend last commit   [ ] Push changes immediately to origin/main     [Commit options v]  [ Commit ] |  commit box
+-------------------------------------------------------------------------------------------------------+
```

| Element | Size (DIP) | Rule |
|---|---|---|
| Window | default 1280 x 800 or 85 % of the monitor's work area, minimum **720 x 480** | placement persisted per window, multi-monitor safe |
| Menu bar | core menu height (font + 6, about 20) | |
| Repo tab strip | 29 (= `SalTabStripHeight`) | Square style (TC default), see Q20 |
| Toolbar (large) | 56: 6 + 24 icon + 3 + label line (about 16) + 7; button min width 56, label + 16 otherwise; group separator 9 | Compact mode 28: 16 icon, label right or none |
| Sidebar | default **240**, min 160, max 40 % of width; collapses below 120 when dragged; toggle in View menu | rows 22, section header 26, search box 24 |
| Filter bar | 28 (controls 22) | |
| List header | 22 | dark header painted by the core's repaint |
| History row | **20** Normal (Compact 18, Comfortable 24) | = max(font height + 5, 18) |
| File-list row | 22 (16 tile + 6) | SourceTree 24 |
| Pane header band | 28 | staging headers, file header with gear / ... |
| Status bar | 22 | |
| Splitters | 5 hit area, 1 visible line (`line.splitter`); double-click = default ratio | persisted (ratios, not pixels) |
| Upper / lower split (history / lower area) | default 55 / 45; each min 120 | |
| Lower left / right | default 40 / 60; changed files min 200, details+diff min 280 | |
| Details block over the diff | auto height (content), max 40 % of the right pane, collapsible | |
| Graph column | lane pitch 14, node diameter 8 (HEAD: ring 10, 2 px), line 2 (1.5 at 100 % with AA); width user-resizable, default 6 lanes; lanes past the width clipped with a 6 px fade | |
| Ref chip | height row - 4 (16), radius 3, padding 4, icon 12, gap 3; max 50 % of the Description width, then a `+N` chip with a tooltip | |
| Status tile | 16 (Normal), radius 3, glyph 10-12 cut in | |
| Avatar | none in the list; 32 initials circle in details (Q13) | |

**Narrow windows** (progressive collapse, in this order): toolbar labels hide (icons only, tooltips keep
the name) below 1000 DIP; the right toolbar group folds into a `>>` overflow; the history columns hide
Author, then Date, then Commit when Description would get < 200; the sidebar collapses to hidden below
900 DIP (toggle restores it as an overlay); below 760 DIP the lower area stacks vertically (files above
details/diff). Nothing is ever cut mid-character; texts ellipsize at a whole character (CLAUDE.md rule
097/098/101).

### Rec5 - Toolbar: SourceTree's large icons with labels below, in Fluent 2 (MVP), compact option (Phase 2)

The maintainer asked for SourceTree's layout; the toolbar is its most recognizable part, and the labels
make Git verbs learnable. Tandem Commander's own toolbars are 16 px icon-only, so a *large* toolbar is
new in the program - acceptable because it is a separate window. Implementation: a custom toolbar
window of the plug-in (icon over label, hot / pressed / checked / disabled / drop-down states, keyboard
focus, tooltips, overflow chevron, per-button badge for Pull/Push counts) - the core's `CGUIToolBar`
cannot place labels under icons (F3). Disabled buttons stay visible (SourceTree greys Stash / Discard) and
use `tb.disabled.text` (6D6D6D, not the 2.29:1 A0A0A0) and the icon's disabled rendering (all shapes in
the disabled colour, as `RenderSVGImage` does for `!enabled`, `src/svg.cpp:225-235`). Pull and Push carry a
small count badge (behind / ahead) at the icon's top-right corner, `accent` fill, like SourceTree.

### Rec6 - Icons: a Git part of the Fluent 2 set, generated like 416/417 (MVP)

- **Pipeline.** A generator `tools/brand/fluent-icons/gen_fluent_git.py` (same pinned package, same
  `PAL`/`ROLES`, paper underlay / halo, badge composition, hand-made dark variants) writes
  `src/plugins/gitclient/res/icons/<Name>.svg` + `dark/<Name>.svg`; the plug-in embeds them as `RCDATA`
  (no loose files to go missing; the core's `CSVGSprite::LoadSVGResource` is the precedent, `src/svg.cpp:380`)
  and rasterizes with the vendored, patched nanosvg at the window's DPI. Toolbar-large icons are generated
  from the **24 px** Fluent glyph (designed for that grid), lists/menus from **16 px**, chips/tiles from
  **12 px** where Fluent has it; 20/24-only glyphs are scaled to 16 like `gen_fluent.py` already does for
  "a few 20 px ones". `check_iconset.py` gains the Git folder (every name the code asks for exists in light
  and dark, no transparent-key colour, nanosvg-parsable, >= 3:1 outline on the face and the menu
  highlight); saltests rasterize every file at 16/20/24/32/48 (coverage + contrast, like `TestIconSet416`).
- **The plug-in's own icon** goes into the core set (`src/res/iconsets/fluent/plugins/gitclient.svg` +
  `dark/`, `SalIconSetPluginId` 31 -> 32 ids) - a CLAUDE.md standing rule (417).
- **Icon set "Classic"**: the plug-in cannot read the setting (F3); the Git window uses Fluent 2 in both
  cases unless the interface gains a getter (Q04).

**Icon inventory** (role colours from `gen_fluent.py`; "in set" = the glyph already ships in
`src/res/iconsets/fluent/` for another button):

| UI element | Fluent glyph (sizes in 1.1.344) | Used at | Role | Status |
|---|---|---|---|---|
| **Toolbar** | | | | |
| Commit | `add_circle` (12-24) | 24 / 16 | green | new (SourceTree's (+)) |
| Pull | `arrow_circle_down` (12-24) | 24 / 16 | blue | new |
| Push | `arrow_circle_up` (12-24) | 24 / 16 | blue | new |
| Fetch | `cloud_arrow_down` (16-24) | 24 / 16 | blue | new (SourceTree uses a dashed circle; `arrow_circle_down_double` is 20/24 only and reads like Pull) |
| Branch | `branch` (16-24) | 24 / 16 | ink | new |
| Merge | `merge` (16-24) | 24 / 16 | ink | new |
| Stash | `drawer_arrow_download` (20/24) | 24 / 16 scaled from 20 | arch-like purple | new; `archive` is avoided - it means Pack in TC |
| Discard | `arrow_undo` (16-24) | 24 / 16 | red (destructive) | new |
| Tag | `tag` (16-24) | 24 / 16 | ink | in set as `ChangeAttributes` (tag) - same glyph, Git meaning; acceptable in a separate window |
| Git-flow | `flow` (16-24) | 24 / 16 | ink | new |
| Remote | `cloud` (16-24) | 24 / 16 | blueduo | new |
| Terminal | own `@console` (TC's `CommandShell`) at 16; `window_console` (20 only) for 24 | 24 / 16 | ink | in set (16); 24 needs `window_console` scaled 20 -> 24 or the own drawing re-drawn on a 24 grid |
| Explorer | `open_folder` (16-24) | 24 / 16 | folder | in set as `OpenActiveFolder` |
| Show in panel (TC) | `panel_left_text` (16-24) | 24 / 16 | blue | new (TC-specific action) |
| Settings | `settings` (16-24) | 24 / 16 | ink | in set as `Configuration` |
| Refresh | `arrow_clockwise` | 16 | blue | in set as `Refresh` |
| Overflow `>>` | `chevron_double_right`* / `more_horizontal` | 16 | ink | `more_horizontal` measured |
| **Sidebar** | | | | |
| File Status | `document_edit` (16-24) | 16 | doc | new |
| History | `history` (16-24) | 16 | ink | in set as `RestoreSelection` (history) |
| Search | `search` (12-24) | 16 | ink | in set as `FindFilesAndDirectories` |
| Branches (section) / local branch row | `branch` | 16 | ink | new |
| Current branch row | `branch` + filled `circle` 6 px plate badge, or bold text + `record` | 16 | blue | own composition |
| Tags | `tag_multiple` (16-24); row `tag` | 16 | ink | new |
| Remotes | `cloud` (16-24); remote row `cloud`, remote branch `branch` | 16 | blueduo | new |
| Stashes | `stack` (16-24); stash row `drawer` (20/24, scaled) | 16 | arch-like | new |
| Submodules | `folder_link` (16-24) | 16 | folder | new; `cube_tree` (20/24) is the alternative |
| Worktrees (Phase 2) | `folder_arrow_right` (16-24) | 16 | folder | in set (`ChangeDirectory`) |
| Ahead / behind | `arrow_up` / `arrow_down` (12-24) | 12 | blue / gold | in set (16) |
| **File status glyphs** (tile = rounded square 16, glyph cut in, F6 colours) | | | | |
| Added | `add_square_filled` (16-24) | 16 | green tile | new (the Fluent filled square with + is SourceTree's look) |
| Modified | tile + `edit` (12) | 16 | orange tile BC4B09 / F7A35C | own composition |
| Deleted | `subtract_square_filled` (16-24) | 16 | red tile | new |
| Renamed | tile + `arrow_right` (12) | 16 | blue tile | own composition |
| Copied | tile + `copy` (16, scaled to 11) | 16 | teal tile | own composition |
| Untracked | tile + `question` (16, scaled) | 16 | purple tile | own composition (SourceTree purple ?) |
| Ignored | outline tile + `eye_off` (16, scaled) or `prohibited` (12) | 16 | grey | own composition |
| Conflicted | `warning_filled` (12-24) - a **triangle**, not a tile | 16 | DA3B01 / FF8C5A | new; the shape differs so it is not colour-only |
| Type change | tile + `arrow_swap` (16, scaled) | 16 | gold tile | own composition |
| Submodule changed | tile + `folder_link` (scaled) | 16 | blue tile | own composition |
| LFS-tracked (overlay) | `cloud` 12-px-plate badge bottom-right (417 badge technique) or text badge "LFS" | 16 | blue | own composition; `document_cloud` is **absent** |
| LFS locked by me / by others | `lock_closed` (12) badge | 16 | ink / red | new |
| Skip-worktree / assume-unchanged | `circle_off` (16) badge | 16 | grey | new (Phase 2) |
| **Stage / unstage** | | | | |
| Per-row stage `+` / unstage `-` | `add` / `subtract` (12) inside a 16 px square hover button | 16 | ink | new (SourceTree's square buttons) |
| Stage hunk / lines | `add_square` / `subtract_square` (16) | 16 | ink | new |
| **Panes, menus, misc** | | | | |
| Sort | `arrow_sort` | 16 | ink | new |
| List / tree mode | `list` / `text_bullet_list_tree` | 16 | ink | new |
| Pane gear / more | `settings` + `chevron_down`; `more_horizontal` | 16 | ink | in set / new |
| Copy SHA | `copy` | 16 | ink | in set (`ClipboardCopy`) |
| Open / view file | `open` / `glasses` | 16 | ink | in set (`View` = glasses) |
| Side-by-side / unified diff | `document_split_hint` / `layout_row_two` | 16 | ink | new |
| Banner icons | `warning`, `error_circle`, `info`, `checkmark_circle` (12-24) | 16 | gold / red / blue / green | new |
| Close tab / banner, new tab | `dismiss`, `add` | 12/16 | ink | in set (`New_Insert` = add) |
| Avatar fallback | `person` (12-24) | 32 | ink on lane colour | new |
| Cherry-pick | **no Fluent glyph** - `arrow_curve_up_right` (20 only) or an own cherry drawing | 16 | ink | own drawing needed |
| Interactive rebase / reorder | `arrow_sort` / `branch_compare` | 16 | ink | new |
| Compare branches | `branch_compare` | 16 | ink | new |
| Blame / annotate | `person_tag` (20/24, scaled) | 16 | ink | new |
| **Plug-in icon** | `branch_fork` (16-24), blueduo, optionally a small orange plate badge | 16 / 32 | blueduo | new in core `plugins\` (417 rule) |

`*` `chevron_double_right` was not measured; `more_horizontal` is.

### Rec7 - Graph: per-theme 10-colour palette, anti-aliased, selection that keeps it readable (MVP)

Use the F6 per-theme palette, lane colour = hue index of the lane (lane 0 always blue = the first-parent
chain of HEAD's branch, like SourceTree). Nodes: filled circle; HEAD: 2 px ring + centre dot; merge
commits: same node (a larger node is noise); the "Uncommitted changes" pseudo-row: dashed ring in
`text.secondary`. Lines 2 DIP, anti-aliased (Q07). Selection: the focused-selection fill starts **after**
the graph column; the graph cell of the selected row gets `sel.nofocus.bg` (Light 4.10-4.73, Dark
4.26-5.69 for every lane) - otherwise Light lanes fall to 1.16-1.38 on 0078D7 (Q08). Colour is never the
only cue: nodes on the first-parent chain are on lane 0, and the tooltip of a node names the branch.

### Rec8 - Ref chips (MVP)

Types and colours as in F6: local branch (blue outline), current branch (filled blue, bold, first),
remote branch (grey, `cloud` icon), tag (yellow, `tag` icon), stash (purple), detached HEAD (red). Order:
HEAD branch, other local, remote (a remote branch that equals a local one at the same commit is
merged into the local chip as `main` + small cloud glyph, like SourceTree's `main  origin/main` pair can
be shortened - Q11), tags. Overflow `+N` with a tooltip listing all. On a selected row chips keep their own
fill (+ a 1 px HIGHLIGHTTEXT ring on the Light focused selection). Rendered by code (rounded rect, AA),
icons from the Git set at 12 DIP.

### Rec9 - Diff view: custom-painted, GitHub-like palette, Consolas (MVP)

A custom window (not WebView2, not RichEdit): unified diff in MVP (side-by-side Phase 2), two line-number
gutters, `+`/`-` marker column (meaning without colour), line tints and intra-line word highlights from
F6, hunk header band with *Stage hunk* / *Discard hunk* buttons in File Status, selection of lines for
partial staging, Ctrl+C copies the text without markers, horizontal scroll or soft wrap (toggle), tab width
4 (setting), whitespace markers off by default. Font: **Consolas** at the panel font's size by default,
configurable (CodeView's choice and reasoning, F5). Binary / LFS pointer / image files show a centred
placeholder message, not garbage. Under HC no tints: markers + underline + HIGHLIGHT for changed words.
Reason for GDI: exact theme tokens, no WebView2 data-folder / DPI-mode conflicts (424's `0x8007139F`
trap), fast for 10k-line diffs, partial staging needs line hit-testing anyway.

### Rec10 - Status glyphs, staging rows, banners, ahead/behind (MVP)

- Tiles and shapes per Rec6/F6 (the conflict triangle and the ignored outline differ by shape, not only
  colour). Every row also has a text status available: tooltip ("Modified"), and an optional status
  column / letter (M A D R C U ? !) for screen readers (MSAA name "Modified: src/foo.cpp").
- Staging rows: per-row `+`/`-` square button appears on hover and on the focused row (always visible in
  HC), `Space` stages/unstages the selection, the header bands carry *Stage All* / *Stage Selected* /
  *Unstage All* / *Unstage Selected* as flat buttons (the core's themed buttons via `ThemeApplyToDialog`).
- Banners (merge / rebase / cherry-pick / revert in progress, conflicts, detached HEAD, LFS missing,
  git missing): one strip under the toolbar, F6 colours, icon + text + action buttons (*Continue*,
  *Abort*, *Resolve*), never modal.
- Ahead/behind: sidebar row suffix `^1 v2` in small secondary text with chip fills (F6), and count badges
  on Pull / Push; the status bar repeats them.

### Rec11 - Typography (MVP)

UI text: the program's GUI font (`SPI_GETICONTITLELOGFONT`, Segoe UI 9 pt), re-created per DPI. Bold
(600/700) for: the HEAD row's subject (SourceTree), the current branch in the sidebar, labels
`Commit:`/`Author:` in details, section headers (semibold caps, letter-spaced 0.5 DIP is not needed).
Commit SHA and diff in the monospace font. No Segoe UI Variable: the program does not use it, and its GDI
named instances render differently from Segoe UI at 9 pt next to TC's windows (Q19).

### Rec12 - Native controls with custom row painting; fully custom only where unavoidable

| Part | Implementation | Dark needs | Cost |
|---|---|---|---|
| Frame + title bar | native window + `ThemeApplyToTopLevel` | DWM attribute | S |
| Menu bar + menus + context menus | core `CreateMenuBar` / `CreateMenuPopup` (themed, keyboard) - or own owner-drawn `HMENU` if the window is per-monitor v2 (darkmenu technique of 037/424) | owner-drawn | S (core) / M (own) |
| Repo tab strip | custom window reusing the 404/423 rules (`saltabs.*` mix, metrics) | tokens | M |
| Large toolbar | custom window (Rec5) | all states painted | M |
| Filter bar (combos, checkbox, search edits) | native + `ThemeApplyToDialog`; combo drop-down list themed separately (427 trap) | DarkMode_CFD / Explorer | S |
| Sidebar | native TreeView (`DarkMode_Explorer`, colours) + `NM_CUSTOMDRAW` for section headers, badges, bold current branch, filter highlight | custom draw items | M |
| History list | native ListView `LVS_REPORT | LVS_OWNERDATA` (virtual, 100k+ rows) + `NM_CUSTOMDRAW` painting whole rows (`CDRF_SKIPDEFAULT`): graph, chips, columns, selection; header via the core's dark repaint | full row paint (the `DarkMode_Explorer` selection rectangle would otherwise differ from our tokens) | L |
| Changed-files list / tree | ListView (list mode) and TreeView (tree mode) + custom draw (tiles, hover +/- buttons, path dimming of the folder part) | as above | M |
| Details pane | custom painted header block (labels, links, copy buttons, initials) + read-only multiline Edit for the message (selection, copy, scroll bar dark via `DarkMode_Explorer`) | tokens | M |
| Diff view | fully custom window (Rec9) | tokens | XL |
| Commit message box | native multiline Edit (+ cue banner) with an overlay ruler at 50/72 columns and a subject-length counter | DarkMode_Explorer (scroll bars) | S-M |
| Banners | custom strip | tokens | S |
| Status bar | native `msctls_statusbar32` (the core's dark subclass via `ThemeApplyToDialog`) or custom | - | S |
| Tooltips | native, themed by the plug-in (strip style + `TTM_SETTIP*COLOR` from `GetThemeSysColor(COLOR_INFOBK/INFOTEXT)`) - the core helper is not exported | own call | S |
| Dialogs (clone, branch, merge, tag, settings ...) | standard plug-in dialogs: `ThemeApplyToDialog` + `ThemeHandleCtlColor` (036 pattern) | - | S each |

Keeping ListView / TreeView native keeps keyboard navigation, type-ahead, MSAA/UIA names, the header,
virtual mode and the core's dark header repaint; only the pixels of each row are ours.

### Rec13 - DPI: per-monitor v2 for the Git window (MVP)

The Git window is a large, long-lived, text-dense window that users move between monitors; system-DPI
bitmap stretching would blur it. Follow 424: the Git window's thread enters per-monitor v2, handles
`WM_DPICHANGED` (suggested rectangle, fonts, metrics, icon re-rasterization from SVG, list row heights,
splitter positions as ratios). Trap: the core's menu bar, popup menus and toolbar are system-DPI - in a
PMv2 window they would be mis-scaled on a second monitor, so a PMv2 Git window needs its own owner-drawn
menus (the CodeView/MdView darkmenu technique with per-DPI fonts) - Q21.

### Rec14 - High Contrast (MVP)

Under HC: every token maps to a system colour (Rec2 column), no tints, no hover fills, graph in
`COLOR_WINDOWTEXT`, chips as outlines, status tiles outlined, icons rendered **monochrome** in
`COLOR_BTNTEXT` (all shapes recoloured - the opposite of the dark adaptation, a few lines in the
rasterizer), focus rectangles always visible. Re-evaluate on `WM_SYSCOLORCHANGE` / `WM_SETTINGCHANGE`.

### Rec15 - Focus, keyboard and accessibility (MVP)

- `F6` / `Shift+F6` cycle the panes (sidebar -> history -> files -> details/diff -> commit box), `Tab`
  moves inside a pane; the focused pane shows `sel.focus` colours, the others `sel.nofocus`.
- Focus rectangle: 1 px `focus.ring`, inset 1 DIP, shown only with keyboard cues (`WM_UPDATEUISTATE` /
  `UISF_HIDEFOCUS`), in both themes (never the XOR `DrawFocusRect` on a tinted row, which can vanish on
  264F78).
- Every toolbar button and per-row button has a tooltip and an accessible name; owner-painted content of
  native lists exposes its text through the item text (MSAA reads `LVITEM` text, so the ListView's
  virtual items must return real strings even though we paint them).
- No meaning by colour alone (WCAG 1.4.1): markers, shapes, text.

### Rec16 - Windows 11 chrome: native DWM frame, no Mica (MVP)

Keep the DWM title bar (dark via `ThemeApplyToTopLevel`) and Windows' default rounded corners; no Mica /
acrylic backdrop - the client is GDI-painted opaque, Mica would need transparent painting across every
control, and the main window does not use it either (consistency, 418's spirit).

### Rec17 - Probes and tests for the look (MVP)

A hidden-desktop probe (`tools/run_on_hidden_desktop.ps1`, the product's registry key backed up and
restored) opens the Git window on a fixture repository (commits with merges, 3+ lanes, local/remote
branches, a tag, a stash, all file states incl. a conflict and an LFS file) in Default and Dark, and
**checks painted pixels** (407): PrintWindow captures, per region the share of "light" pixels in Dark
(<= a small threshold, as 427's 109,871 -> 167), the graph lane colours sampled at node centres, chip
border and text pixels against the token table (+-8 per channel), the dark header labels, the scroll
bars, a live switch Default -> Dark -> Default with the whole-window capture equal to a fresh start
(427's "0 px"), and negative controls (the probe must fail on a build with a light token injected).
saltests: every token pair of F6 meets its floor (text 4.5, non-text 3.0), every Git icon has a dark
variant and rasterizes with coverage, the lane palette's adjacent hues differ by >= a fixed delta-E.

## Candidate requirements

- **DSN-R01** The Git window MUST use the Dark look exactly when Tandem Commander's `IsDarkThemeActive()`
  is TRUE, the Light look in the Default theme, and system colours under Windows High Contrast; it MUST
  NOT have its own theme setting unless the clarify phase decides otherwise (DSN-Q01).
- **DSN-R02** A theme switch in Tandem Commander (either direction) MUST repaint every open Git window
  completely without reopening it; a probe capture after Default -> Dark -> Default MUST equal a fresh
  Default start pixel for pixel (excluding time-dependent text).
- **DSN-R03** In the Dark theme, no region of the Git window (title bar, menu bar, menus, tab strip,
  toolbar, sidebar, filter bar, list headers, lists, scroll bars, splitters, details, diff, commit box,
  status bar, tooltips, dialogs) MUST show light chrome; a probe MUST measure the light-pixel share per
  region from painted pixels (rule 407), not from styles.
- **DSN-R04** The Git window MUST have the same chrome, rows, sizes and layout in Light and Dark (rule
  418): no element hidden, removed or resized in one theme only.
- **DSN-R05** Every text colour pair the Git window paints MUST reach >= 4.5:1 (WCAG 2) against its
  background in Light and Dark, secondary and disabled text >= 3:1 *and* the disabled toolbar label
  >= 4.5:1 in Light (6D6D6D, not A0A0A0); a unit test MUST check every pair of the token table.
- **DSN-R06** Non-text indicators (chip borders, status tiles, graph lanes and nodes, focus rectangle,
  splitter grip on hover) MUST reach >= 3:1 against every background they are drawn on (content,
  hover, unfocused selection) in both themes.
- **DSN-R07** Graph lanes MUST use a per-theme palette of at least 10 hues in a fixed order with every
  lane >= 3:1 on the content, hover and unfocused-selection backgrounds; on a focused-selection row the
  graph MUST stay legible (>= 3:1), e.g. by excluding the graph cell from the selection fill.
- **DSN-R08** Every icon of the Git window MUST come from the Git part of the Fluent 2 set and MUST have
  a hand-made dark variant used verbatim in Dark; a check script MUST fail when a light or dark file is
  missing, unparsable by the vendored nanosvg, or uses an image-list transparent key colour.
- **DSN-R09** Icons MUST be rasterized from vector at the window's current DPI (no bitmap stretching) at
  100, 125, 150, 175 and 200 %; the large toolbar from 24 px Fluent glyphs, lists from 16 px.
- **DSN-R10** The plug-in MUST have a Fluent 2 plug-in icon + dark variant in `src/res/iconsets/fluent/plugins/`
  and its id in `SalIconSetPluginId` (standing rule 417).
- **DSN-R11** The toolbar MUST show, in this order and grouping, Commit, Pull, Push, Fetch | Branch,
  Merge | Stash, Discard, Tag ... (right-aligned) Git-flow, Remote, Terminal, Explorer, Settings, each
  with an icon and a label below it, a tooltip and an accessible name; disabled commands MUST stay
  visible and greyed.
- **DSN-R12** Pull and Push MUST show the behind / ahead counts of the current branch as badges when
  non-zero.
- **DSN-R13** The window MUST mirror SourceTree's panes: repository tabs; toolbar; a sidebar with
  WORKSPACE (File Status, History, Search), a filter box and the collapsible sections BRANCHES, TAGS,
  REMOTES, STASHES, SUBMODULES; a history list with Graph | Description | Date | Author | Commit; a lower
  area with the changed files (left) and details + diff (right).
- **DSN-R14** Every splitter position, the sidebar width, column widths and the window placement MUST be
  persisted and restored; a double-click on a splitter MUST restore its default.
- **DSN-R15** On a window narrower than the layout needs, the Git window MUST collapse progressively
  (labels, right toolbar group, history columns, sidebar, lower stacking) and MUST NOT clip text
  mid-character or overlap controls down to its minimum size (720 x 480 DIP).
- **DSN-R16** Ref chips MUST distinguish current branch, local branch, remote branch, tag, stash and
  detached HEAD by colour **and** icon/weight; when chips would take more than half of the Description
  width the rest MUST collapse into a `+N` chip whose tooltip lists all refs.
- **DSN-R17** File states (added, modified, deleted, renamed, copied, untracked, ignored, conflicted,
  type change, LFS, locked) MUST each have a distinct glyph; conflicted MUST differ by shape, and every
  state MUST be available as text (tooltip and accessible name).
- **DSN-R18** The diff view MUST show added / removed lines with background tints **and** `+` / `-`
  markers, intra-line changed words highlighted, two line-number gutters and hunk headers, in the
  monospace font (default Consolas, configurable), with the Light and Dark colours of the token table.
- **DSN-R19** Under High Contrast the Git window MUST use only system colours, render icons
  monochrome in the button-text colour, draw chips and tiles as outlines and keep every state
  distinguishable without colour.
- **DSN-R20** The Git window MUST be per-monitor DPI aware: moving it to a monitor with another scale
  MUST re-layout fonts, row heights, icons and metrics without blur or clipping (if DSN-Q21 = A).
- **DSN-R21** Keyboard: `F6` / `Shift+F6` MUST cycle the panes; every action of the toolbar and of the
  per-row buttons MUST be reachable from the keyboard; the focus rectangle MUST be visible in both
  themes when keyboard cues are on.
- **DSN-R22** Selection MUST use a focused colour in the focused pane and a distinct unfocused colour in
  the other panes, both meeting DSN-R05.
- **DSN-R23** Banners for merge / rebase / cherry-pick / revert in progress, conflicts and detached HEAD
  MUST appear inline (non-modal) with an icon, text and their actions, in the warning / error colours of
  the token table.
- **DSN-R24** The Git window MUST NOT load avatars or any other image from the network unless
  `PRIVACY.md` is updated in the same change (standing rule 083) and the maintainer chose it (DSN-Q13).
- **DSN-R25** Tooltips, combo drop-down lists and scroll bars of every control the Git window creates,
  also late-created ones (inline editors, pop-ups), MUST follow the theme.
- **DSN-R26** History rows MUST be one line, ellipsized at a whole character, with the HEAD commit's row
  in bold and the uncommitted-changes pseudo-row drawn distinctly (dashed node, secondary text).
- **DSN-R27** The history list MUST stay responsive with 100,000 commits (virtual list; painting only
  visible rows) - the look must not require per-row windows.

## Risks and traps

- **Light pixels the probe never sees.** Hover, pressed, disabled, drop-down-open and focus states are
  not driven on the hidden desktop (416/417 limits: menus, hot states, 125-200 % were release-checklist
  lines). Plan probe seams to force states, and put the rest on the *Manual checks owed* item.
- **`ThemeApplyToDialog` overwrites list colours** (COLOR_WINDOW 383838) and is the only exported way to
  re-theme children - so the Git window must re-apply its own `bg.content` *after* every call, also on
  each theme switch; forgetting it gives a 383838 list after the first switch.
- **`DarkMode_Explorer` ListView selection/hot rectangles** are drawn by the theme (light-ish translucent
  boxes) unless the row is fully painted with `CDRF_SKIPDEFAULT`; partial custom draw mixes both looks.
- **Dark header labels** come only from the core's listview subclass (049/407); a header created outside
  a listview, or a listview created after `ThemeApplyToDialog`, stays black-on-dark - call it again after
  creating late children (`ThemeApplyToWindowTree` is not exported).
- **Tooltips** are `WS_POPUP`, never reached by `ThemeApplyToDialog`'s child sweep, and the core helper is
  not exported - every tooltip must be themed by the plug-in (049 finding).
- **Combo drop-down lists** need their own `SetWindowTheme` (427, File Comparator `controls.cpp:696-710`).
- **Checkbox labels** ("Show Remote Branches") were reported black in Dark on another Windows build
  (Inbox item `dark-checkbox-labels-other-windows-builds`) - not reproducible here; a risk for the filter bar.
- **DPI mixing.** A per-monitor v2 window using the core's system-DPI menu/toolbar services is mis-scaled on
  a second monitor (424 had to own its menus); conversely a system-aware Git window is blurry on mixed-DPI
  setups. Decide early (DSN-Q21).
- **WebView2 for the diff** would inherit 424's trap (environments of different DPI modes on one user data
  folder fail with `0x8007139F`) and the binding contract of `architecture/11-webview2-integration.md` - a
  reason for the GDI diff.
- **Icons**: 16 px glyphs scaled to 12 (chips) and 20 px glyphs scaled to 16 blur at 100 %; nanosvg must be
  the vendored, patched copy (416: upstream ignored the arc sweep flag - circles drawn as two arcs vanished,
  e.g. `add_circle`, `arrow_circle_*` are exactly such glyphs); transparent keys `#FF00FF` / `#F0F0F0` /
  `#2D2D2D` must never be colours if any image list is involved; generator scripts must be written with the
  editor (Bash here-documents ate backslashes in 123/417/418).
- **Icon-set mismatch.** With "Icon style = Classic" the main window shows Classic icons while the Git window
  shows Fluent 2 - the plug-in cannot read the setting without an interface addition (append-only ABI,
  contract + `spl_vers.h` history, version 110 -> 111).
- **Tab style mismatch.** The panel tabs follow *Tab style* (Square/Rounded, 423); the plug-in cannot read
  it either - same interface question.
- **Colour-only meaning**: red/green diff and coloured lanes fail for ~8 % of men with colour-vision
  deficiency; markers, shapes and positions are mandatory, not decoration.
- **Light focused selection is exactly 4.50:1** (white on 0078D7) - any lighter accent the user's Windows
  colours produce (Default theme passes system colours through) can fall below; bold text on the selected
  HEAD row helps; do not draw secondary (grey) text on the focused selection - use HIGHLIGHTTEXT for all
  text of a selected row.
- **Performance**: anti-aliased graph and chips per visible row; cache pens/brushes/rasterized icons per
  theme and DPI; never create GDI+ objects per pixel row; measure scroll at 60 Hz on the 3,014-commit
  history and a synthetic 100k one.
- **Translations**: toolbar labels and button captions grow (de/fr/nl/es); widths must be computed from
  text; new UI strings break `build.cmd full` until the two-stage `.slt` refresh runs in the same run
  (CLAUDE.md); DeepL register pins.
- **Privacy**: Gravatar/remote avatars would be new network communication (MD5/SHA-256 of e-mail addresses
  to a third party) - `PRIVACY.md` in the same change (083).
- **Probes share the product's registry key** - back up and restore; no real keyboard/clipboard on the
  hidden desktop (Ctrl+C in the diff = NOT DRIVEN, a person step).
- **High Contrast icons** in the core are not adapted (F3) - if the Git window does monochrome HC icons it
  will look different from the main window under HC (better, but different); a backlog finding for the
  core, not this feature (severity <= 5? measure first).

## Open questions for the clarify phase

### DSN-Q01 — Theme source
**Question**: Should the Git window simply follow Tandem Commander's theme (Default/Dark, HC wins), or have its own theme choice?
**Why it matters**: Scope of settings, testing matrix and consistency with the rest of the program.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Follow the program's theme, live | One code path per theme; no setting; consistent with every other plug-in window |
| B | Own setting: Follow program / Light / Dark | One more setting and probe dimension; a Dark Git window next to a light main window |
| C | Follow Windows "app mode" | Diverges from TC's own switch; needs the registry/UISettings read; inconsistent |

### DSN-Q02 — Toolbar style
**Question**: Should the main toolbar copy SourceTree (large ~24 px icons with labels below) or use Tandem Commander's compact style?
**Why it matters**: The most visible part of the "same layout as SourceTree" request; the core toolbar cannot do labels below, so A means a custom toolbar.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Large with labels below (default) + a "compact" option in Phase 2 | Custom toolbar window (M); 56 DIP height; learnable verbs |
| B | Compact only (16 px, icon-only or label right, core `CGUIToolBar`) | Cheapest; looks like TC, less like SourceTree; 28 DIP |
| C | Large only, no option | No compact mode for small screens |

### DSN-Q03 — Toolbar customisation
**Question**: May users rearrange / hide toolbar buttons?
**Why it matters**: Customisation needs a dialog, persistence and translations.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No in MVP; fixed SourceTree set; Later maybe | Smallest scope |
| B | Hide/show per button (context menu) | Small persistence work |
| C | Full customisation like TC's toolbars | Large; reuses nothing (core toolbar cannot do labels below) |

### DSN-Q04 — Icon style "Classic"
**Question**: When the user selected Configuration > Appearance > Icon style = Classic, what should the Git window show?
**Why it matters**: The plug-in cannot read the setting today; a getter is an append-only interface change (110 -> 111).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Always Fluent 2 (Classic has no Git icons) | No ABI change; a visible style mix for Classic users |
| B | Add `GetActiveIconSet()` to the interface; Classic -> monochrome rendering of the same glyphs | Contract + `spl_vers.h` history; a second rendering path |
| C | Draw a Classic-like Git set | Large art work for a minority setting |

### DSN-Q05 — Plug-in icon
**Question**: Which icon represents the Git Client plug-in (Plugins bar, menu, manager)?
**Why it matters**: Brand recognition vs set consistency; trademark/licence of the Git logo.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Fluent `branch_fork` in blue duotone (417 style) | Consistent with the set; recognisable as "branches" |
| B | The Git logo (Jason Long, CC BY 3.0; "Git" trademark of the Software Freedom Conservancy) restyled flat | Instant recognition; licence attribution; style mismatch |
| C | `branch_fork` with a small orange (Git-orange F05032) plate badge | Recognition + consistency; badge must pass check_iconset |

### DSN-Q06 — Graph palette
**Question**: Use the proposed per-theme 10-hue lane palette (same hue order, different lightness per theme)?
**Why it matters**: A single shared palette reaches only ~3:1 on the Dark background and < 3:1 on Dark hover (measured).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Per-theme palette (F6), fixed order, lane 0 = blue | 5.2-8.0:1 everywhere except selection; unit-tested |
| B | One shared palette for both themes | Simpler; Dark contrast 3.0-3.6, fails on hover |
| C | User-configurable lane colours | Settings UI + validation; Later |

### DSN-Q07 — Graph rendering technique
**Question**: How should graph lines, nodes and chips be anti-aliased?
**Why it matters**: Plain GDI draws jagged 2 px diagonals; the project uses no GDI+/Direct2D today.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | GDI+ (system `gdiplus.dll`, Windows API, no vendoring) for the graph cell and chips | Smooth, simple API; one new system dependency in a plug-in only |
| B | Direct2D DC render target | Fastest, per-monitor friendly; more code (COM, device loss) |
| C | nanosvg paths rasterized into a DIB + AlphaBlend (404's tab technique) | No new dependency; heavier per row; custom path building |
| D | Plain GDI, no AA | Cheapest; jagged at 100 % |

### DSN-Q08 — Selected row and the graph
**Question**: On the focused-selection row, should the blue fill cover the graph cell?
**Why it matters**: Light lanes are 1.16-1.38:1 on 0078D7 - invisible on the selected row.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Selection fill starts after the graph; the graph cell gets the unfocused-selection tint | Lanes stay continuous and >= 4.1:1; slightly different from SourceTree |
| B | Full-row fill, lanes and nodes get a 1 px white halo | SourceTree-like; halo noise on every selected row |
| C | Full-row fill, no treatment | Lanes vanish on the selected row (fails DSN-R07) |

### DSN-Q09 — Selection colour convention
**Question**: Should lists in the Git window use the Windows/Explorer blue selection or Tandem Commander's panel convention (grey focus bar, red selected names)?
**Why it matters**: Familiarity for TC users vs SourceTree/Windows users; the panel scheme is user-configurable (Norton blue etc.).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Windows blue (COLOR_HIGHLIGHT / Dark 264F78), focused and unfocused variants | Matches SourceTree and TC's dialogs; independent of the panel scheme |
| B | The panel's current colour scheme (`GetCurrentColor(SALCOL_*)`) | Feels like the panels; a Norton scheme makes the Git window navy |
| C | Blue in Light, panel colours in Dark | Inconsistent |

### DSN-Q10 — Content background in Dark
**Question**: Which background do the history / file lists / details use in Dark?
**Why it matters**: Visual weight and consistency with panels vs dialogs.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 202020 (panels), diff 1E1E1E (viewer), inputs 383838 | Matches the file panels and viewers; must re-apply after `ThemeApplyToDialog` |
| B | 383838 (what `ThemeApplyToDialog` sets) | Zero extra code; looks like a dialog list, weaker chips |
| C | 1E1E1E everywhere | Darkest; diff and lists equal; differs from panels |

### DSN-Q11 — Ref chip style
**Question**: How should ref badges look?
**Why it matters**: The densest information in the history; SourceTree uses mostly one blue style.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Typed colours (current filled blue, local blue outline, remote grey, tag yellow, stash purple, detached red) + icons | Scannable; matches F6 contrast table |
| B | SourceTree-uniform light-blue chips, type only by icon | Closer to SourceTree; types harder to tell apart |
| C | Text-only prefixes without chips | Cheapest, cramped |

### DSN-Q12 — Local + remote chip merging
**Question**: When `main` and `origin/main` point at the same commit, show two chips or one combined chip?
**Why it matters**: With 139 local and 453 remote refs (measured) duplicates dominate the Description column.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One chip `main` with a small cloud glyph ("in sync with origin") | Saves width; tooltip lists both |
| B | Two chips as SourceTree does | Faithful; wider |
| C | User option | More settings |

### DSN-Q13 — Avatars
**Question**: Should the Git window show author avatars?
**Why it matters**: Gravatar/GitHub avatars mean network requests carrying hashed e-mail addresses (PRIVACY.md change); SourceTree shows photos.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Local initials circle (colour from a hash of the e-mail, lane palette) in details only; no network | No privacy change; lively look |
| B | No avatars at all | Simplest |
| C | Gravatar opt-in (default off) with cache | PRIVACY.md update, network code, settings, offline behaviour |

### DSN-Q14 — Diff palette
**Question**: Use the proposed GitHub-like diff colours, or the File Comparator's user-configured colours?
**Why it matters**: File Comparator's table has light defaults and is not theme-aware; reuse means a Dark mismatch.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The proposed per-theme palette (F6), not configurable in MVP | Consistent, tested contrasts |
| B | Read File Comparator's colours | Users' customisation carried over; Dark broken unless 427-style work in filecomp |
| C | Proposed palette + colour settings in Phase 2 | Settings UI later |

### DSN-Q15 — Diff font
**Question**: Which monospace font does the diff use by default, and is it configurable?
**Why it matters**: Readability; consistency with the Code Viewer.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Consolas, size = panel font size, configurable in the plug-in settings | Same reasoning as CodeView (ClearType hinting) |
| B | Cascadia Mono | Ligature-free modern look; softer at 9-10 pt (CodeView moved away from it) |
| C | Follow CodeView's configured font | Coupling between plug-ins (no API for it) |

### DSN-Q16 — Diff technology
**Question**: Build the diff view as a custom GDI window, or reuse WebView2 (like the Code Viewer)?
**Why it matters**: The single most expensive UI part (XL); partial staging needs line hit-testing.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Custom GDI window | Exact tokens, fast, no 424 DPI-mode trap; all editing behaviour hand-written |
| B | WebView2 page | Syntax highlighting "for free"; binding contract 11, data-folder/DPI conflicts, slower start, script lockdown |
| C | RichEdit | Cheap start; poor control over gutters/tints; Dark quirks |

### DSN-Q17 — Syntax highlighting in the diff
**Question**: Should diff lines be syntax-highlighted?
**Why it matters**: Big effort in a GDI diff; contrast must hold on tinted lines.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Not in MVP; Phase 2 if wanted | Keeps the diff scope bounded |
| B | MVP for common languages | Needs a tokenizer and a per-theme syntax palette checked on 4 backgrounds |
| C | Never | Simpler forever |

### DSN-Q18 — Density
**Question**: Which list densities are offered?
**Why it matters**: SourceTree's rows are 19-24 px; TC users like dense lists.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Normal (history 20 / files 22 DIP) only in MVP; Compact/Comfortable in Phase 2 | One metric set to test |
| B | Compact + Normal from the start | Two probe baselines |
| C | Follow the panel font size | Couples to the panel font; rows grow with a big panel font |

### DSN-Q19 — UI font
**Question**: Which UI font does the Git window use?
**Why it matters**: Consistency with the rest of the program vs a "Windows 11" look.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The program's GUI font (icon-title font, Segoe UI 9 pt) | Identical to TC's dialogs and tabs |
| B | Segoe UI Variable Text | Win11-XAML look; differs from every other TC window; GDI quirks |
| C | The panel font | User-configurable; may be a monospace / large font |

### DSN-Q20 — Repository tab strip look
**Question**: Should the repository tabs look like Tandem Commander's panel tabs (Square by default) or like SourceTree's tabs?
**Why it matters**: The plug-in cannot read the *Tab style* setting (Square/Rounded) without an interface addition.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | TC's Square style (the default), drawn by the plug-in with the `saltabs` rules | Consistent for most users; Rounded users see a mix |
| B | Add a getter for *Tab style* and follow it | ABI change; perfect consistency |
| C | Native tab control | Light-only parts in Dark (no dark tab theme), looks foreign |

### DSN-Q21 — DPI awareness of the Git window
**Question**: Should the Git window be per-monitor v2 aware (like the viewers since 424) or system-aware like the main window?
**Why it matters**: Sharpness on mixed-DPI setups vs reuse of the core's system-DPI menus/toolbar.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Per-monitor v2 on the Git window's thread; own owner-drawn menus (darkmenu technique) | Sharp everywhere; own menu code (M) |
| B | System-aware; core menus and services | Less code; blurry when moved to a monitor of another scale |

### DSN-Q22 — High Contrast behaviour
**Question**: Under Windows High Contrast, should the Git window drop all custom colours (system colours only, monochrome icons)?
**Why it matters**: Accessibility; the core's Fluent icons do not adapt to HC today.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | System colours only, monochrome icons, outlines, markers | Correct HC; a small rasterizer recolour path |
| B | Keep the Light tokens under HC | Ignores the user's HC choice; may be unreadable on HC black |

### DSN-Q23 — Status glyph style
**Question**: How are file states shown in file lists?
**Why it matters**: Recognition (SourceTree users) vs compactness (VS Code letters).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Filled 16 px tiles with a cut-in glyph (SourceTree-like), conflict as a triangle | Familiar; needs own compositions (Rec6) |
| B | Coloured letters (M A D R C U ? !) | Cheapest; less SourceTree-like |
| C | Tiles + a letter column | Both; wider rows |

### DSN-Q24 — Narrow windows
**Question**: Is the progressive collapse (labels -> right toolbar group -> columns -> sidebar -> stacked lower area) acceptable, with a 720 x 480 DIP minimum?
**Why it matters**: Laptops at 150 % have ~1280 x 800 DIP; SourceTree just clips.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Progressive collapse, minimum 720 x 480 DIP | More layout code, tested at 4 widths |
| B | Fixed larger minimum (1024 x 640), no collapse | Simpler; unusable on small screens |
| C | Scrollable window | Unusual for a desktop tool |

### DSN-Q25 — Where the diff lives in the History view
**Question**: In the History view, where is the diff of the selected file shown?
**Why it matters**: The screenshot's lower-right pane shows commit details; the diff location defines the lower split.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Lower right: details block on top (collapsible, auto height) and the diff below it | Everything visible at once; one more splitter |
| B | Lower right with tabs *Details* / *Diff* | Less vertical space pressure; an extra click |
| C | Three columns: files / diff / details | Needs a wide screen |

### DSN-Q26 — Sidebar section icons
**Question**: Should the sidebar's section and row icons be coloured (role colours) or neutral ink?
**Why it matters**: 139 + 453 rows; colour noise vs scannability.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Neutral ink, colour only for state (current branch blue, ahead/behind chips) | Calm, SourceTree-like |
| B | Role colours for every section | Livelier; colour carries no meaning |

### DSN-Q27 — Banners
**Question**: How are repository states (merge/rebase in progress, conflicts, detached HEAD) presented?
**Why it matters**: Users must not miss a half-finished merge; modals interrupt.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Inline banner under the toolbar with actions (Continue / Abort / Resolve) | Visible, non-modal |
| B | Status bar text only | Easy to miss |
| C | Modal dialog on open | Interruptive |

### DSN-Q28 — Window chrome effects
**Question**: Should the Git window use Windows 11 Mica / custom title bar like SourceTree's blue one?
**Why it matters**: Look vs consistency with the main window (which uses neither).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Standard DWM title bar (dark in Dark), default rounded corners, no Mica | Consistent; no transparency work |
| B | Mica backdrop | Transparent painting across GDI controls; inconsistent with TC |
| C | Custom-drawn title bar with the tabs in it (SourceTree) | Large non-client work, snap layouts, accessibility risks |

### DSN-Q29 — Menu bar
**Question**: Should the Git window have a classic menu bar (File / Edit / View / Repository / Actions / Tools / Help) like SourceTree?
**Why it matters**: Discoverability and keyboard access vs vertical space.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, always visible | Mirrors SourceTree; F10/Alt access |
| B | Hidden, shown on Alt | Saves 20 DIP; less discoverable |
| C | No menu bar; a "..." menu button | Modern; diverges from SourceTree and TC |

### DSN-Q30 — Commit message ruler
**Question**: Should the commit box show a 50/72-column guide and a subject-length counter?
**Why it matters**: Git convention (short subject); visual noise for those who do not care.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes: faint ruler at 72, the subject counter turns warning-gold past 50 (setting to hide) | Helpful default; one overlay paint |
| B | No | Cleaner |
| C | Only the counter | Minimal |

### DSN-Q31 — Disabled commands in the toolbar
**Question**: Show unavailable commands greyed (SourceTree) or hide them?
**Why it matters**: Layout stability (418's spirit) vs clutter.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Greyed, layout never moves; tooltip says why it is unavailable | Stable layout |
| B | Hidden when unavailable | Layout jumps between repositories/states |

### DSN-Q32 — Truncated description vs chips
**Question**: When chips and subject compete for width, which wins?
**Why it matters**: Long branch names (`origin/447-installer-silent-simple`) eat the subject.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Chips capped at 50 % of the column; long chip names ellipsized in the middle (`origin/447-...-simple`), rest in `+N` | Subject always readable |
| B | Chips always full, subject gets the rest | SourceTree-like; subject can vanish |
| C | Refs in a separate column | Wider table; easier scanning |

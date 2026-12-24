---
title: Dark theme: calmer panel, bright corners of buttons, light FTP wait window
type: bug
status: in-progress
severity: 4
area: panels-ui
source: manual
who: agent
created: 2026-12-24
updated: 2026-12-24
verified: 2026-12-24 9a6349fea
effort: L
feature: 550
related: []
depends-on: []
reason: -
---

# Dark theme: calmer panel, bright corners of buttons, light FTP wait window

## Problem

In the Dark theme every push button of a dialog has three pixels in each corner that are clearly brighter than its outline. The outline looks like four
lines with lit dots at the corners, not like one smooth rounded line.

The small window FTP shows while it waits (*Downloading the list of files and directories ...*) is light in the Dark theme: light background and black text under a
dark title bar, with a dark progress bar.

The file list of the panel is too bright in the Dark theme: names and all other columns are 240 on 32 (14.3 : 1) and the icons of the shell are drawn in full
colours (yellow folders, white documents). Names, sizes and dates ask for the same attention.

## Evidence

- Reported by the maintainer with a picture of the *Quick Rename* dialog (100 %) and an edited one that shows the wanted look; the two were compared pixel by
  pixel: 36 pixels differ, three in each corner of three buttons. Offsets are from the corner of the button's window:

  | Button | Pixel | Now | Wanted |
  |---|---|---|---|
  | default / focused | (2,2) | `#D9D9D9` | `#969696` |
  | default / focused | (3,2), (2,3) | `#AFAFAF` | `#969696` |
  | others | (2,2) | `#878787` | `#555555` |
  | others | (3,2), (2,3) | `#727272` | `#555555` |

  The straight parts of the outline are `#969696` and `#555555`; every other pixel is the same in both pictures.
- Cause: `ThemePushRingSubclassProc` (`src/themes.cpp`) lets Windows draw the button and recolours the outline by `ThemeRemapPushRing`
  (`src/common/themes_controls.h`, feature 512, F-18) only in a band of 2 pixels along the edges. Windows leaves one pixel free and draws the outline in the second
  one, so the inner pixels of the rounded corner are the third: outside the band, they keep the colour of Windows. Checked by drawing the theme part
  (`DarkMode_Explorer::Button`, normal and default) into memory: the values of Windows there are `DA`, `AF`, `AF` and `88`, `72`, `72`.
- In this picture the wanted look is exactly: in the corners a pixel brighter than the outline's colour gets the outline's colour, a darker one stays.
- FTP wait window: reported by the maintainer with a picture. Two window classes of `src/plugins/ftp/dialogs2.cpp`: `CWaitWindow` (connecting, logging in, sending or
  aborting a command, closing) and `CListWaitWindow` made from it (a listing: path, times, status, progress). Their window class is registered with
  `(HBRUSH)(COLOR_3DFACE + 1)` (`fs1.cpp`, `CWaitWindow::RegisterUniversalClass`), so Windows erases them with the light system colour, and `CWaitWindow` draws its
  text in `GetSysColor(COLOR_BTNTEXT)`. The program offers `IsDarkThemeActive`, `GetThemeSysColor`, `GetThemeSysColorBrush` and `ThemeApplyToTopLevel` for this
  (`spl_gen.h`, features 036 and 049); these windows do not use them for their background and text. Read in the code, not run.
- Other windows of shipped plug-ins that ask Windows for a light colour directly (`GetSysColor`, `COLOR_... + 1`; a search, not judged one by one): gitclient, zip,
  pictview, renamer, filecomp, regedt, ftp. Some handle the theme next to it.
- Not measured: other scalings, hot / pressed / disabled buttons, buttons the program or a plug-in draws by another way.
- Panel: the maintainer's brief of 2026-12-24 (*variant E, the second version with lighter icons*), checked against the code at `91f0775c`: the palette `THEME_DARK_PANEL_COLORS`
  (`src/common/themes_palette.h`, 34 entries), the colour of the other columns (`src/fileswn4.cpp`, *set colors for the remaining columns*) and the single place all
  icons of the panel go through (`StateImageList_Draw`, called only by `CFilesWindow::DrawIcon`) are as it says. The contrasts of its tables were computed again and
  agree. No plug-in of the tree asks for one of the text or frame colours that change (`SALCOL_*`). Nothing was built or run.
- The brief in Czech with five pictures is on the maintainer's machine only: `.git/tandem-batch/item13-panel/` (copy of
  `temp/tandem-commander-tlumeny-dark-panel/`). The pictures show real folders: they are looked at, never committed. Where this item and the brief differ, the brief
  counts; where a picture and a table differ, the table counts.

## Expected

- At 100 % the corners of default, focused and other push buttons in Dark have the colours of the column *Wanted*; no other pixel of the button changes.
- At 125, 150, 200 % and in the states hot, pressed, disabled and focused no pixel of the corners is brighter than the outline of that state.
- The text of a button is never touched, also in a small or narrow button; the painting stays as fast (only the band and the corners are visited).
- The same in the core and in the plug-ins, wherever their push buttons take this drawing; push buttons drawn by another way are looked at and given the same look
  when they show the same fault.
- Both FTP wait windows have the background and the text colour of the program's dark dialogs, with the dark title bar and progress bar they have now; the texts
  that change while the window is open (time, status, path) are repainted without a light flash and leave no remains of the old text. All their texts stay shown.
- The other places of the search are judged; a window that is light in Dark by the same fault gets the same correction.
- The Default (light) theme and High Contrast are unchanged. `saltests` checks the rule with the values of the table; the pixels are read from a real dialog, and
  from both FTP wait windows with a local test server that answers slowly.

**The panel, only while `IsDarkThemeActive()`:** names readable but calmer, the other columns step back, the icons are dimmed slightly: they do not glow, yellow stays yellow and the kind of a file is seen at once.
Unchanged: every background, the path line, the tabs (except their folder icon), bars, menus, command line, dialogs, viewer, Find window, icons in windows of plug-ins,
thumbnails of pictures, overlay marks of icons. The Default theme does not change by one pixel; in High Contrast nothing is dimmed.

- The colours, the rules and the check values are in *Approach*; they are binding.
- `saltests`: `DP_COUNT` stays 34 and the contrast checks pass; contrast at least 4.5 : 1 for 142 on 32, 158 on 48, 158 on the tint of `SalQFTint`, 176 on 45; the icon
  calculation gives the check values; the choice of the column's colour for every row of the rules, for *Ext* and for a mask with its own and with the default colour.
- In the running program (Dark): in an ordinary row no pixel of text in the other columns has a channel above 142, in the name none above 200; the eight states of
  picture 04; icons dimmed in Brief, Detailed, Icons, Tiles, Thumbnails and Tree; no icon returns to full colours after the background reading; Dark - Default - Dark
  while running gives the right icons, texts and tab each time; an archive and a plug-in panel (SFTP) have dimmed icons and columns; the separate column *Ext* has the
  colour of the name; an encrypted file keeps its green in all columns.
- Default: pictures of the panel before and after are the same pixel by pixel, with cursor, selection and tabs.
- Painting a panel full of icons is not measurably slower than before. At 125 and 150 % the edges of dimmed icons have no light or dark fringe.
- All values of the look (colours, saturation and opacity of the icons) stand at one place, one per line with a comment, so that a later correction is a change of a
  number.

## Decisions

- The corners look as in the maintainer's edited picture (the column *Wanted* of the table in Evidence) (2026-12-24)
- The light FTP wait window is corrected in this item too (2026-12-24)
- The panel of the Dark theme gets the calmer look of the maintainer's brief, variant E, in this item (2026-12-24)
- The three parts (buttons, FTP wait windows, panel) are one feature and are not split; each part is a commit of its own, so that the look of the panel can be taken back alone (2026-12-24)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - the same as every item planned with this batch (2026-12-24)

## Approach

**Entries of `THEME_DARK_PANEL_COLORS` that change** (order and number stay, all others stay, also `ICON_BLEND_FOCUSED` and every background):

| Entry | Now | New |
|---|---|---|
| `ITEM_FG_NORMAL` | 240, 240, 240 | 200, 200, 200 |
| `ITEM_FG_FOCUSED` | 255, 255, 255 | 232, 232, 232 |
| `ITEM_FG_HIGHLIGHT` | 240, 240, 240 | 158, 158, 158 |
| `ITEM_FG_SELECTED` | 255, 110, 110 | 232, 108, 108 |
| `ITEM_FG_FOCSEL` | 255, 128, 128 | 244, 136, 136 |
| `FOCUS_ACTIVE_NORMAL` | 240, 240, 240 | 219, 219, 219 |
| `FOCUS_ACTIVE_SELECTED` | 255, 160, 160 | 232, 148, 148 |
| `ICON_BLEND_SELECTED` | 255, 128, 128 | 216, 104, 104 |
| `ICON_BLEND_FOCSEL` | 255, 96, 96 | 216, 80, 80 |
| `THUMBNAIL_FRAME_FOCUSED` | 240, 240, 240 | 219, 219, 219 |
| `THUMBNAIL_FRAME_SELECTED` | 255, 110, 110 | 232, 108, 108 |

**New constants** in `themes_palette.h`, not in `CurrentColors` (`NUMBER_OF_COLORS` stays: it reaches the registry, the import and the Colors page): other columns 142;
other columns while quick search tints the panel 158; column header and information line 176; sort arrow 149, its shadow 116; saturation of icons 205 / 256 (80 %); opacity of
icons 210 / 256 (82 %). These two alone decide how strong the dimming is; the check values below follow from them.

**Colour of the other columns (Detailed view)**

| Situation | Colour |
|---|---|
| ordinary or selected item, `FullRowSelect` off | 142 |
| row of the cursor, `FullRowHighlight` on (default) | `ITEM_FG_HIGHLIGHT` (158) |
| ordinary item, `FullRowSelect` on | 142 |
| cursor or selected item, `FullRowSelect` on | the colour of the name as now, not dimmed |
| panel tinted by quick search | 158 in place of 142 |

- The separate column *Ext* (`COLUMN_ID_EXTENSION`) belongs to the name and is not dimmed: without `FullRowSelect` `ITEM_FG_NORMAL` or the colour of the mask, with it the
  colour of the name. So the colour is chosen for each column, inside the loop.
- Highlighting by masks goes first: a mask with its own `NormalFg` (no `SCF_DEFAULT`) colours the columns too, as now; with the default one the table counts. The same for
  `HighlightFg` in the row of the cursor: 158 only when both `HighlightFg` and `NormalFg` are the default.
- `..` is an ordinary folder; columns of plug-ins are dimmed like the built-in ones; hidden items: text as others, icon with half opacity as now.
- `DRAWFLAG_MASK`, `DRAWFLAG_DRAGDROP` and an item with `TrackingSingleClick` keep what they do now.
- The decision is a pure function in a header of `src/common/`.

**Icons: dimmed when drawn, not when read.** A drawing flag (such as `IL_DRAW_DIM`) in `src/iconlist.h`, set in `StateImageList_Draw`, handled in `DrawALPHA` and
`AlphaBlend`; `CIconList::ReplaceIcon` stays. With the flag `IL_TYPE_NORMAL` goes through `DrawALPHA` too (as `DrawOnBk` does). Background: `panelBk` when given, else
`ITEM_BK_NORMAL`. Dim first, then tint for cursor, selection or hidden. `AlphaBlend` tints where `alpha > 127`: that test uses the original alpha. `IL_TYPE_XOR`,
`IL_DRAW_MASK` and the branch for 256 colours stay. Nothing is recognised by its look; overlay marks stay in full colours. One pixel, `gray` from
`GetGrayscaleFromRGB`: each channel = gray + (channel - gray) * 205 / 256, limited to 0..255; alpha = (alpha * 210 + 128) / 256.

| Input R, G, B, A | Dimmed | On background 32 |
|---|---|---|
| 255, 217, 110, 255 | 247, 218, 132, 209 | 207, 183, 113 |
| 244, 178, 8, 255 | 231, 179, 43, 209 | 194, 151, 40 |
| 250, 250, 250, 255 | 251, 251, 251, 209 | 210, 210, 210 |
| 98, 171, 245, 255 | 111, 169, 228, 209 | 95, 143, 191 |
| 0, 0, 0, 255 | 0, 0, 0, 209 | 5, 5, 5 |
| 255, 217, 110, 128 | 247, 218, 132, 105 | 119, 107, 72 |
| 255, 255, 255, 0 | 255, 255, 255, 0 | 32, 32, 32 |

The first one in the other states: cursor 167, 155, 120; selected 211, 143, 108; selected under the cursor 211, 131, 96; hidden 118, 106, 71.

**Tab**: `TabIconFromList` (`src/tabwnd.cpp`) dims a temporary copy; the shared list stays. **Header and information line** use `ThemeSysColor(COLOR_BTNTEXT)`, which the
whole program shares and which stays: the header texts in `src/filesbx2.cpp`, the arrow `HHeaderSort` in `src/salamdr1.cpp` (its own map only; the glyph colours are used
further in that function), `CStatusWindow::Paint` in `src/stswnd.cpp` for `!isDirectoryLine` only; hot and flashing colours stay.

**Look at**: colours derived from `ITEM_FG_NORMAL` (lines and arrows of the tree in `src/fileswnt.cpp`, the tint of quick search, the text of an empty panel). History
entries to read first: 244, 404, 416, 454, 512 and `specs/028-*`, `specs/049-*`. No new text of the program, no new option, no change of the Colors page.

## Log

- 2026-12-24 — created (source manual)
- 2026-12-24 — added to Approach
- 2026-12-24 — added to Decisions
- 2026-12-24 — moved to Next position 1
- 2026-12-24 — verified at 9a6349fea: corners: the theme part drawn into memory at 96-288 dpi, inner corner pixels 87/72 (rest) and D9/AF (default) lie outside the band; FTP window and panel palette confirmed in the code
- 2026-12-24 — run started, feature 550

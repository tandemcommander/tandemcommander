# Fix log - 550-dark-calmer-panel

Backlog item `dark-push-buttons-have-too-bright-corners`. Three parts, a commit each: **A** the corners of push buttons,
**B** the FTP wait windows and other light places of plug-ins, **C** the calmer panel. HEAD at the start: `9a6349fea`.

## Measured before (what is wrong at HEAD)

- **Buttons.** The theme part `DarkMode_Explorer::Button` drawn into memory at 96, 120, 144, 192 and 288 dpi: the outline is always
  one pixel, the second one from the edge, and the arc of a corner reaches the third. Inner pixels of the corner as Windows draws them:
  at rest (2,2) = 87, (3,2) and (2,3) = 72, (4,2) = 40 (hex); hot 79 / 50; pressed 86 / 6D; disabled 3C / 3B under a ring of 40; default D9 / AF /
  4D under a ring of FF. The recolouring looked only at a band of two pixels, so (2,2), (3,2), (2,3) kept these values.
- The text of a button stays at least 3 px from every edge (45 sizes, 4 texts, drawn into memory).
- **FTP wait windows** and the **panel**: see the table of the probe below (*before*).

## What was done

- **A.** `ThemeRemapPushRing` (`src/common/themes_controls.h`) limits the five pixels of the arc in each corner to the colour of the outline (a darker one
  stays), and only when an outline was found.
- **B.** `CWaitWindow` / `CListWaitWindow` erase themselves with the face of the program's dark dialogs, write in its text colour and let the program colour their
  controls. The other places are judged below.
- **C.** Palette values, constants and the pixel rule in `src/common/themes_palette.h`; the choice of a column's colour in `src/common/themes_panel.h`; the icon
  is dimmed while it is drawn (`IL_DRAW_DIM`), never in the lists.

## Light places of plug-ins (the search of the item), judged

| Place | Judged |
|---|---|
| ftp `dialogs3/4/6.cpp`: list views after a change of system colours | light in Dark after WM_SYSCOLORCHANGE: corrected |
| filecomp `controls.cpp` (tooltip), pictview `render1.cpp` (tooltip) | light: corrected |
| pictview `print.cpp` (around the paper of the preview) | light: corrected; the paper stays white |
| zip `dialogs.cpp`, `dialogs3.cpp`, `prevsfx.cpp` | light: corrected |
| diskmap `GUI.ToolTip.h`, `GUI.LogWindow.h` | light: corrected |
| diskmap main window, map, path line; filecomp main window, view, split, header | erase nothing with their class brush: no fault |
| gitclient, regedt (find), renamer, pictview (transparency colour), ftp (hidden window) | not visible or themed next to it: no fault |
| zip `selfextr` | a program of its own without themes: not changed |
| plug-ins that are off | not shipped: not looked at |

Push buttons drawn another way: push-like check boxes of PictView and of the core are drawn by Windows whole (outline 9B, corners 87 / 72 - not brighter than
their outline); `CButton` of the core has a square frame. No fault.

## Findings fixed on the way (severity 5 or less)

1. The band of the outline was scaled with the DPI (3 px at 125 and 150 %, 4 px at 200 %), but the outline is one pixel in the second row at every scaling: the
   inside of a hot button was recoloured and the band could reach the text. Now a constant 2 (`THEME_PUSH_RING_BAND`); checked in `saltests`.
2. `CIconList::Copy` read the source with the row width of the target: a list of fewer than four images got a scrambled picture. Nobody copied so until
   now (the tab's icon is the first). It uses the width of the source.
3. The macro `GetCOLORREF(rgbf)` had no parentheses around its argument. Parenthesised.
4. `.ico` files all showed the icon of the first one when the program the user chose for them is a Store app (so on Windows 11 with *Photos*):
   `CAssociations::ReadAssociations` replaced the record "icon in the file" by the app's `@{...}` resource, which is not read as an icon. The record keeps "in the
   file" now; a commit of its own. Probe `many` (400 different `.ico` files): the first line of icons has 65 colours before and 438 after, no other picture of the
   dark and default parts changed. `judge550.py` expects this one difference; the pictures
   without the fix were identical in Default and all 400 dimmed icons followed the rule in Dark.

## Attempts

1. First build of part C: the probe ended with *Cast to smaller type causing loss of data* in `DrawBriefDetailedItem` for a row coloured by a highlighting
   mask: `GetCOLORREF(a == NULL ? b : c)` cast the pointer `a` (finding 3 above). Written as two calls. The unit tests cannot see this place; the probe has the row
   `ROW coloured by a mask`.
2. The same probe: the folder on the tab was scrambled (finding 2 above).
3. Painting time, Release, whole panel of 32 x 32 icons (medians of 15 paintings, two runs): before 5.23 / 5.28 ms, after 5.77 / 5.87 ms, **+11 %**; the
   Detailed view 2.24 / 2.27 -> 2.36 / 2.42 ms, **+6 %**. Not "not measurably slower". The dimming cost 6 us for a 32 x 32 icon, seven times the plain
   blending. Keeping the last pixel helped only icons of one colour. Now `SalDrawDimmedIconRow` (`src/common/salicondim.h`) dims and blends four pixels at a
   time with SSE2, which every x64 processor has: 1.7 us against 0.85 us of the plain blending, the results compared with the plain calculation for all
   16.7 million colours (benchmark) and for a grid of colours, every alpha, five backgrounds and every length of a row (`saltests`).

## Measured after

Probe: `probe/run550.ps1` on the hidden desktop, portable copies of the build of `9a6349fea` and of this tree; judged by `probe/judge550.py`, its output is
`probe/result_judge.txt`, FAIL rows: **0**. Pictures: `evidence/`.

| | before | after |
|---|---|---|
| Default theme: panel in every view and state, 100 / 125 / 150 %, archive, SFTP, FTP windows, buttons | - | the same pixel by pixel; only `.ico` files show their own icons (finding 4) |
| Dark, name / extension / other columns | 240 / 240 / 240 | 200 / 200 / 142; on the cursor line 232 and 158; quick search 158 |
| Dark, a row coloured by the user's mask | green | the same pixels |
| Dark, icons (every view, archive, SFTP, 400 icons read in the background) | up to 255 | up to 219, every pixel within 2.8 of the rule |
| Dark, header and information line | 240 | 176 |
| Dark - Default - Dark | - | the same pixels as at the start |
| FTP wait windows, light pixels | 88 % and 83 %, background 240 | at most 1.8 % (the text), background 45 in all 140 pictures, while the texts change |
| Corners of push buttons, inner pixels | D9 / 87 | 96 / 55, no other pixel changed; program and FTP plug-in |
| Painting, Release, two runs: 32 x 32 icons | 5.32 / 5.33 ms | 5.28 / 5.24 ms |
| Painting, Release, two runs: Detailed | 2.33 / 2.33 ms | 2.30 / 2.33 ms |

NOT DRIVEN (owed to a person): a button under a real mouse; dialogs on a monitor really scaled to 125, 150, 200 % (the hidden desktop keeps them at 100 %; the
drawing of Windows was measured in memory at 96 to 288 dpi and is checked in `saltests`); High Contrast; the look of the whole on the maintainer's monitor; the light
places of plug-ins other than the FTP wait windows (the table above: ZIP, Disk Map, PictView, File Comparator, the list views of FTP after a change of the system
colours) - read in the code, no picture was taken.

## Places that take their colour from the normal text colour of the panel (T020)

| Place | With 200 instead of 240 |
|---|---|
| tint of quick search (`fileswn0.cpp`, `SalQFTint`) | the same tint, checked in `saltests`; the panel of quick search is compared in the probe |
| directory tree: guides and expanders (`fileswnt.cpp`) | mixed from text and background, a little calmer; picture `dark_tree` looked at |
| text of an empty panel (`filesbx1.cpp`), text over the panel while it reads (`stswnd.cpp`, `DrawText` over `HNormalBkBrush`) | 200 on 32, contrast 9.7 : 1; wanted, it is text of the panel |

The colours of the user (*Colors*, a scheme of their own) and High Contrast: `IsDarkThemeActive()` is FALSE in High Contrast (`src/themes.cpp`), so none of the
places above changes there; read in the code, not driven.

## Choices and limits

- Single-click mode, Full Row Select off, the item under the mouse: its other columns are 142 as those of the rows around it (only the name is hot, as before).
- The name of a selected item during quick search has a contrast of 4.35 : 1 (4.93 before): the colour is the maintainer's. Told in the closing report.
- Disk Map's log window takes the theme when it is shown. Switching the theme while it is open leaves its list and title bar as they were until it is shown
  again (severity 2, not changed).

## Review

1. Independent review (2026-12-24), no MUST. It repeated the probe, the painting times and the buttons (168 cases of its own) and let the judge fail on the pictures
   *before* (81 FAIL rows). SHOULD: (1, severity 4) the `.ico` commit changes the Default theme against FR-014 - the exception is in the spec, the judge expects it; (2, severity 3)
   the panel commit also held the documents of the other parts - they are a commit of their own now; (3, severity 3) the contrast of a selected name during quick search -
   SC-004 corrected; (4, severity 3) the other plug-in windows were never seen running - named above and in the checklist. NOTE: Disk Map's log window, the
   single-click row (both under *Choices and limits*), the name of a probe in T007 (corrected).
2. The helpers `agy` and `codex` were asked for a second review; both were at their usage limit and answered nothing.

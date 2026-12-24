# Closing report - 550-dark-calmer-panel
Backlog item: dark-push-buttons-have-too-bright-corners - Dark theme: calmer panel, bright corners of buttons, light FTP wait window
Outcome: closed

## What changed

- **Buttons (Dark).** The pixels of a push button's rounded corners are no brighter than its outline, in every state and at every scaling, in the program and
  all its plug-ins.
- **FTP wait windows (Dark).** The windows shown while the FTP client connects and reads a listing are dark, as every other window. The search for other
  light places corrected list views of the FTP client after a change of the system colours, tooltips of File Comparator, PictView and Disk Map, the surroundings of
  the paper in PictView's print preview, three windows of ZIP and the log window of Disk Map.
- **Panel (Dark).** Names are 200 instead of 240, the columns other than Name and Ext 142 (158 on the cursor line and in quick search), the column header and the
  information line 176, the sort arrow 149; the cursor's frame, the selected and the selected-and-focused colours are softer; icons keep 80 % of their colour and 82 %
  of their opacity, thumbnails of pictures stay as they are. Rows coloured by the user's own highlighting keep their colours.
- The Default theme is as before (only `.ico` files show their own icons, below), and so is High Contrast by the code. Nothing new is stored and no setting was added.

The numbers of the look stand together in `src/common/themes_palette.h`.

## Measurements (before / after, commands)

`powershell -File specs/550-dark-calmer-panel/probe/run550.ps1 -Before <portable build of 9a6349fea> -After <portable build of this tree> -Work <folder> -Out <folder> -Parts '<parts>'`,
then `python probe/judge550.py <folder>`; the table is in `fix-log.md`, *Measured after*, the rows in `probe/result_judge.txt`, pictures in `evidence/`.

## Checks

- Encoding guard `TOTAL: 0`, probe captures 0 findings, `build.cmd full` SUCCEEDED, `saltests` 778,772 checks, 0 failed.
- `translator.vcxproj` Release|Win32 built from scratch.
- Probe: FAIL rows 0; the Default theme is the same pixel by pixel in every compared picture, apart from the icons of `.ico` files.
- The panel's commit was taken back alone in a copy of the tree: no conflict in the sources, and that state builds.
- Painting, Release: 32 x 32 icons 5.3 ms before and after, Detailed 2.3 ms before and after.

## Reviews (findings and what was done)

One independent review without a MUST; its four SHOULD and three of its notes are corrected or recorded (`fix-log.md`, *Review*). The two outside helpers were at their usage limit.

## Owed to a person (the lines added to the release checklist)

One line, *The calmer Dark theme (feature 550)*: the look of the Dark panel, buttons under a real mouse and at a real scaling of 125, 150 and 200 %, the
windows of ZIP, Disk Map, PictView and File Comparator that were corrected by reading the code only, High Contrast.

## For the maintainer to know

- With the brief's red for selected items (232,108,108) the name of a selected item has a contrast of 4.35 : 1 during quick search; the goal for text is 4.5 : 1 and it
  was 4.93 before. The value was kept, because it is a decision.
- Disk Map's log window that is open while the theme is switched follows when it is shown again.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

1. The recoloured band of a button's outline grew with the scaling and could reach the inside; it is two pixels at every scaling.
2. `CIconList::Copy` scrambled an image copied from a narrower list.
3. The macro `GetCOLORREF` had no parentheses around its argument.
4. `.ico` files all showed the icon of the first one when they are opened by a Store app (Photos).

## New Inbox items (slug - title)

None.

## CHANGELOG entry (there is no `[Unreleased]` section; the maintainer adds it)

- **The Dark theme is calmer to read** (feature 550): in the panels names are a softer white and the other columns, the column header and the
  information line step back, so the eye finds the names first; the frame of the cursor and the red of selected items are softer, and icons are shown with a little
  less colour. The corners of buttons no longer shine, and the windows of the FTP client shown while it connects and reads a folder are dark, too, as are a few
  tooltips and windows of File Comparator, PictView, Disk Map and ZIP. The Default theme, High Contrast, your own colours and highlighting stay as they were.
- **All `.ico` files showed the same icon** (feature 550): when icon files are opened by a Store app, such as Photos of Windows 11, every one of them showed the
  icon of the first. Each shows its own now.

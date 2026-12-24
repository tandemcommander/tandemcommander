# Research - 550

**R1 Band of the push button.** Decision: constant 2, corners by a rule of their own. The theme part `DarkMode_Explorer::Button` was drawn into memory at 96, 120, 144,
168, 192, 240 and 288 dpi: the outline is always one pixel in the second pixel, the arc reaches the third. Alternatives: a wider band (recolours the inside of a hot
button and can reach the text), scaling the band (today: wrong from 125 %).

**R2 Corner pixels.** Decision: (2,2), (3,2), (2,3), (4,2), (2,4) from each corner; neutral and brighter than the outline's target -> target, else kept. (4,2) matters
only for a pressed button (`6D` against `55`). (3,3) is the inside. Text of a label starts 3 pixels from an edge at the earliest (45 sizes x 4 texts measured), so
pixels with x = 2 or y = 2 are never text.

**R3 FTP windows.** Decision: `WM_ERASEBKGND` fills with `GetThemeSysColorBrush(COLOR_BTNFACE)` in Dark, else the class brush as before; `ThemeHandleCtlColor` answers
`WM_CTLCOLOR*` for the static texts (`CStaticText` paints through the parent's erase and `WM_CTLCOLORSTATIC`). The class brush stays: the theme can change while the
program runs.

**R4 Colour of a column.** Decision: pure function in `src/common/themes_panel.h`, asked inside the loop of the columns. Outside Dark it always answers "as before".
Masks: `SCF_DEFAULT` in `NormalFg` / `HighlightFg` says "default".

**R5 Icons.** Decision: flag `IL_DRAW_DIM` for `CIconList::DrawOnBk`, set in `StateImageList_Draw` when `IsDarkThemeActive()`; the background is the panel's tint or
`ITEM_BK_NORMAL`. `IL_TYPE_NORMAL` then goes through `DrawALPHA`. Alternatives: dimming when an icon is read (the lists are shared with windows that must stay in full
colours; a change of the theme would need all icons read again).

**R6 Tab icon.** Decision: a list of one icon, copy, dim in place, `GetIcon`. `ClearIcons` already drops it at a change of colours.

**R7 Drag picture.** Its icon goes through `StateImageList_Draw` and is dimmed; its mask and its text colours follow the row without columns dimmed.

**R8 Other light places of shipped plug-ins.** Corrected: File Comparator's tooltip (`controls.cpp`), three list views of FTP after a change of colours (`dialogs3.cpp`,
`dialogs4.cpp`, `dialogs6.cpp`), PictView's print preview and tooltip, ZIP's icon and text panels, comment editor and link, Disk Map's tooltip. No fault: Git Client and
Registry Editor (light branch only), Renamer (code in comments), File Comparator's transparent key, PictView's image colour, FTP's hidden window, ZIP's self-extractor
(a program of its own without themes).

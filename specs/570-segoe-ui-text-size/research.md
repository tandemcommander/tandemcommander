# Research: Segoe UI everywhere, the Windows text size

## R1 What Windows reports (measured in Windows Sandbox, text size set in Settings; `probe/result_windows_text_size.txt`)

| Text size | message, menu, status, icon title font at 96 / 144 DPI | what running programs get |
|---|---|---|
| 100 % | 12 / 18 px | |
| 125 % | 15 / 23 px | `WM_SYSCOLORCHANGE`, then `WM_SETTINGCHANGE` with wParam 0x2A, 0x1023, 0x22; the metrics are already new at the first of them |
| 150 % | 18 / 27 px | the same |
| 225 % | 27 / 41 px | the same |

`TextScaleFactor` written to the registry alone changes nothing. **Decision**: the size is read from the system fonts (`SPI_GETNONCLIENTMETRICS`,
per DPI), never from the registry. *Alternative*: the registry value - it can disagree with what is drawn.

## R2 One limit

**Decision**: no interface font is higher than 18 px at 96 DPI (13.5 points), scaled by the DPI; the core limits it in `saldpi.cpp` (the only place that
reads the fonts), plug-ins through the same header. A size below normal that a user set stays for menus and panels; dialogs keep 9 points at least.

## R3 Dialogs

A template takes whole points. 100 % -> 9, 125 % -> 11, 150 % -> 13. *Alternatives*: the point size 0x7FFF ("the message font of Windows") follows Windows
exactly, but knows no maximum and takes the face from Windows; fonts set after the dialog exists leave the layout of the template behind.

**Decision**: the templates say Segoe UI, 9 points (what a tool reads there is what is shown at 100 %); a copy with another size is made in memory only when
the size differs. Only a template in Segoe UI is changed: plug-ins of others and those not shipped keep what they have.

**Fit to the screen**: base units of Segoe UI at 96 DPI are 7 x 15 (9 pt), 8 x 20 (11), 9 x 23 (13). The highest dialogs in a translation: 691 px at 9 points,
911 at 11, 1,043 at 13; a screen of 1366 x 768 has 728 without the task bar. So about 15 dialogs need less than 13 points there. At 1920 x 1080 with 150 %
one (ZIP's self-extractor settings), at 1366 x 768 with 125 % 15 dialogs of each language (180 of 3,084 templates) do not fit at 9 points, though they did in Tahoma 8 (its line is 1.2 of its
size, Segoe's 1.33): there the text goes down to 7 points. The size is chosen from the template: dialog units x base units + frame against the work area.

## R4 Windows' property sheet (File Comparator, FTP, PictView)

The frame is a template of comctl32 (Tahoma 8). Microsoft's MFC replaces its font in the callback `PSCB_PRECREATE`, for which comctl32 keeps the buffer twice
as large. **Decision**: the same; pages are given as templates in memory, all of one size.

## R5 Texts that do not fit (`tools/translate/fit.py` with Segoe UI, all scalings)

English 4 at 9 points, 64 at 9 to 13; Czech 21 / 180, German 16 / 120, Hungarian 46 / 131, Russian 65 / 134, Chinese 0 / 9 - nearly all by 1 to 4 dialog
units. **Decision**: `fit.py` measures 7 to 13 points; the English templates get the missing units in the `.rc` files, the translations by `translate.relayout`.

## R6 What is not shipped

`sfx7zip` and `setup/remove` are built by no script, `selfextr` is not in the solution, and no `.sfx` is in a release; ZIP therefore offers no self-extracting
archive. The maintainer's decision names the self-extractors: their sources change; they are compiled as far as their projects allow. The uninstaller
`remove` is replaced by the installer and not part of any decision: unchanged (item `retire-never-built-legacy-utilities-and-dead-vendored-trees`).

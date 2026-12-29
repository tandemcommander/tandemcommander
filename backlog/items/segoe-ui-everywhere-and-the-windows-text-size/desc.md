---
title: One modern font, Segoe UI, everywhere, following the Windows text size
type: improvement
status: in-progress
severity: 4
area: panels-ui
source: manual
who: both
created: 2026-12-29
updated: 2026-12-29
verified: 2026-12-29 3696ac7a0
effort: L
feature: 570
related: [dialog-texts-on-screen-153-155, plug-in-windows-blurry-on-another-scaling]
depends-on: []
reason: -
---

# One modern font, Segoe UI, everywhere, following the Windows text size

## Problem

The program mixes three fonts. Menus, panels, tabs, the status bar and tooltips use the font of Windows (Segoe UI 9), the windows of the Git client too; every dialog uses Tahoma 8 (`MS Shell Dlg` in the templates), and some texts the program draws itself use Microsoft Sans Serif 8 (the stock font `DEFAULT_GUI_FONT`). The dialogs look dated next to the rest and their text is smaller.

The dialogs also ignore the text size a user sets in Windows (Settings > Accessibility > Text size, 100-225 %): their font size is fixed in the templates.

## Evidence

Counted at db7d9971d. The places with an old font:

- **Core dialogs**: 116 in `src/lang/lang.rc`, 2 in `src/salamand.rc` (`IDD_MSGBOX` - every message of the program, `src/msgbox.cpp`; `IDD_SPLASH`), all `FONT 8, "MS Shell Dlg"`, which `DS_FIXEDSYS` turns into Tahoma.
- **The Configuration window**: its frame is a template built in memory, `CTreePropDialog::Execute` (`src/common/sheets.cpp` ~1538, `MS Shell Dlg 2`, 8 points); the heading of a page is drawn with `DEFAULT_GUI_FONT` x 1.2 (~789).
- **The splash screen**: `CSplashScreen` (`src/logo.cpp` ~162) creates `MS Shell Dlg 2`, 8 points.
- **Fallbacks to `DEFAULT_GUI_FONT`**: `src/gui.cpp` ~107 and ~443 (progress bar), `src/common/themes_darkmenu.h` ~170 and its copies in Code Viewer, Markdown Viewer and Git client.
- **Shipped plug-ins, about 140 dialogs**: FTP 45, ZIP 17, PictView 17, SFTP 10, Registry Editor 9, Renamer 9, Database Viewer 6, Undelete 6, File Comparator 5, UnCAB 4, Checksum 3, Code Viewer 3, 7-Zip 2, Markdown Viewer 2, PE Viewer 1, UnISO 1, Disk Map 1. Some are in `lang.rc2`, Disk Map's in `DiskMap/Resources/`.
- **Texts plug-ins draw themselves**: `SystemFont` of FTP (`src/plugins/ftp/fs1.cpp` ~82, used in `dialogs2.cpp`), the manual mode of Renamer (`rendlg.cpp` ~1078), `ANSI_VAR_FONT` in PictView (`render1.cpp` ~1546, ~2881); Registry Editor replaces the font of a template of Windows by `MS Shell Dlg` (`dialogs.cpp` ~349-384).
- **Programs of their own**: the self-extractors of ZIP (`src/plugins/zip/selfextr/language/*/main.rc`, 5 dialogs in 9 languages) and 7-Zip (`src/sfx7zip/resource.rc`, 3), the uninstaller (`src/setup/remove/remove.rc`, 3 - not checked whether it is still shipped).

Tried on 2026-12-29 (`attachments/`: a comparison of two windows in both themes, and the trial change that swaps the font of a template in memory; it is an experiment, not a proposal for the code):

- Configuration, Copy, Change Attributes and Find in Czech, both themes: laid out right with Segoe UI 9, no cut text seen. The windows grow by about 15 % (Configuration 740x497 -> 846x567 at 100 %).
- Texts measured with `tools/translate/fit.py` (257 dialogs, 2,103 texts per language, all scalings, only the face and size changed): nothing cut with Tahoma; with Segoe UI 9 0 to 68 texts per language do not fit (Czech 21, German 16, Hungarian 46, Russian 65, Ukrainian 68, Chinese 0). The automatic layout of `fit.py` makes room for all of them, one Dutch dialog gets 8 units wider.
- Not measured: the English texts, any text size above 100 %, plug-in dialogs on the screen.

## Expected

- No window of the program or of a shipped plug-in shows a text in Tahoma, Microsoft Sans Serif or another old interface font; dialogs, messages, headings, the splash screen and texts drawn by the code use Segoe UI like the menus and panels. A checker in the build refuses a new place with an old font (a place that must stay is marked with its reason).
- The text size of Windows is followed by the whole interface in the same way, up to a sensible maximum; at the maximum every dialog still fits its screen and no text is cut, in all languages and at every display scaling.
- At 100 % text size all texts fit in English and the 11 translations, in both themes; `tools/translate/fit.py` and its tests measure with the new font.
- Fonts with a purpose of their own stay: fixed-width fonts of the viewers and editors, and fonts the user chose.

## Decisions

- Every place with an old font changes, not only the dialogs: also texts the program and its plug-ins draw themselves - the goal is one consistent look (2026-12-29)
- The old font is not kept as a setting; everything goes to Segoe UI (2026-12-29)
- Everything follows the text size set in Windows, up to a sensible maximum (2026-12-29)
- The maximum is 150 % of the normal text; a larger text size of Windows counts as 150 % - large dialogs must still fit common screens (2026-12-29)
- One maximum for everything: menus, panels, tabs and bars have it too, though they follow Windows without a limit today - the whole program keeps one size (2026-12-29)
- The self-extracting archives of ZIP and 7-Zip change as well, both the font and the text size, like the program (2026-12-29)
- A change of the text size in Windows while the program runs shows at once in the main window, in a dialog when it is opened next (2026-12-29)

## Approach

- Measure first what Windows reports at a text size of 125, 150 and 225 %: whether `SPI_GETNONCLIENTMETRICS` / `SystemParametersInfoForDpi` already contain it (then menus and panels follow it today and `src/saldpi.cpp` is the one place to limit it) or `TextScaleFactor` (`HKCU/Software/Microsoft/Accessibility`) must be read.
- One place that decides face and size; the templates take their size from it when a dialog is made (`CDialog` in `winlib.cpp`, `SalDialogBoxParamU8` in `saltextu8.h`, the property sheets, and winliblt for the plug-ins). Dialog units grow with the font, so the layout follows by itself; what the code counts in pixels does not (`_TPD_*` in `sheets.cpp`, columns, `SalDpiScaleDialog`).
- `SalDialogTemplateTitle` and the page sizes of `CTreePropDialog::Execute` read the original template; stored window sizes were stored with the old font.
- Simplified Chinese: Segoe UI has no Chinese glyphs, Windows takes them from another font; measure heights and widths there.
- Large text on a small screen is the limit: Configuration at 1366x768.

## Notes

- Severity 4: no function is broken, but it concerns every dialog of the program, and users who need larger text cannot get it there.
- For a person: the look on a real screen, a change of the text size while the program runs, two monitors of different scaling.
- The items `translations-clipped-labels-*` were counted with Tahoma 8; the measurement above found no cut text any more (feature 549), so they may be done already - verify them before work on them.
- Older plug-ins of third parties keep the font of their own templates.

## Log

- 2026-12-29 — created (source manual)
- 2026-12-29 — edited Problem
- 2026-12-29 — edited Evidence
- 2026-12-29 — edited Expected
- 2026-12-29 — edited Decisions
- 2026-12-29 — edited Approach
- 2026-12-29 — edited Notes
- 2026-12-29 — attached tahoma-segoe-light.png (113.3 KB)
- 2026-12-29 — attached tahoma-segoe-dark.png (110.8 KB)
- 2026-12-29 — attached trial-font-in-memory.patch (6.8 KB)
- 2026-12-29 — moved to Next position 1
- 2026-12-29 — the maintainer answered four questions: maximum, menus and panels, self-extractors, change while running
- 2026-12-29 — verified at 3696ac7a0: counted at HEAD: 116+2 core and about 140 plug-in dialogs in MS Shell Dlg 8; Windows Sandbox: SPI_GETNONCLIENTMETRICS carries the text size, templates do not
- 2026-12-29 — run started, feature 570

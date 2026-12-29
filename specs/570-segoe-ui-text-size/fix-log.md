# Fix log - 570-segoe-ui-text-size

## Before (main, 3696ac7a0)

- `grep` over the templates: 116 in `src/lang/lang.rc`, 2 in `src/salamand.rc`, about 140 in the shipped plug-ins, all `FONT 8, "MS Shell Dlg"` with
  `DS_FIXEDSYS` = Tahoma 8. Stock fonts: `sheets.cpp`, `gui.cpp` (2), `themes_darkmenu.h`, `codeview` / `mdview` / `gitclient` dark menu, `ftp/fs1.cpp`,
  `renamer/rendlg.cpp`, `pictview/render1.cpp` (2).
- Windows Sandbox (`probe/sbx570.ps1`, `probe/textsize570_in.ps1`, `probe/result_windows_text_size.txt`): research R1.
- Texts that do not fit in Segoe UI: research R5. Sizes of the dialogs: research R3.

## Analyze

No CRITICAL or HIGH finding; one MEDIUM (story 3 cannot be tried on a real archive) went into the assumptions of the spec.

## What changed

- `src/common/saluitext.h` (pure rule, `saltests`), `saluifont.h` (fonts of Windows, copies of templates), `saluistub.h` (self-extractors, no CRT). winlib, winliblt, the
  property sheets and `sheets.cpp` create their dialogs through it; the core reads the fonts of Windows limited to 150 %.
- Templates of the core and of the shipped plug-ins: `FONT 9, "Segoe UI", 400, 0, 0x1`. Texts drawn by plug-ins take their font from the same header.
- 146 coordinates in 66 English dialogs of 13 `.rc` files, all translations laid out again (22 modules, 11 languages); two texts shortened (Czech, French).
- `tools/check_ui_fonts.py` (step of `build.cmd`, tests in `tools/test_check_ui_fonts.py`): `main` 370 findings, this branch 0, 5 marked places.

## Measurements

| What | How | Result |
|---|---|---|
| Rule of the font | `saltests` | see *Checks* |
| Every text at every size | `tools/test_translate_fit.py` (English + 11 languages, 61 combinations of points and scaling) | 48 tests OK |
| Windows creates all dialogs | `probe/dialogs570.py`, `probe/result_dialogs570.txt` | 3,090 dialogs, 36,942 controls, 23,819 texts at 100 / 125 / 150 / 225 %: 0 findings; 225 % = 150 % |
| Screens | the same, 7 simulated work areas | all fit, one exception: *Deviations* |
| Running program, both themes, English / Czech / German, 100 / 150 / 225 %, one run at 144 DPI | `probe/run570.ps1` (Debug seam) | all pass, pictures looked at (not committed: they show drives of the machine) |
| Real setting, changed while running | `probe/sbx570.ps1` + `probe/change570_in.ps1` in Windows Sandbox | *Findings fixed on the way* |

A first run of `dialogs570.py` reported 40 to 61 cut texts, all check boxes of FTP dialogs. They are parked outside the client area on purpose
(the user never sees them); the probe leaves such controls out.

## Deviations

- What Windows draws itself - title bars, native menus of plug-ins in the light theme, system boxes - follows Windows without the limit of 150 %.
- ZIP's dialog of self-extractor settings is 2,100 px high at 7 points on 3840 x 2160 at 350 % (work area 1,992). It was about as high in Tahoma 8.
- The self-extractors are compiled and their templates measured; no `.sfx` is shipped, so no real archive was tried.

## Findings fixed on the way

- The font of the splash window was made before the scaling was known.
- **A larger text while the program runs hid the drive bar** (severity 5): the rebar has `RBS_AUTOSIZE`; when its bars got higher it kept its height by moving the drive bar behind the last
  button of the toolbar. `SetEnvFont` takes the style away while it changes the heights.
- **The Configuration window kept the size of a large text** after the return to 100 % (severity 3): its smallest size was stored as if the user had chosen it. The smallest size is not stored any more.

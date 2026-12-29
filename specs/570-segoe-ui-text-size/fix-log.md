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
- `tools/check_ui_fonts.py` (step of `build.cmd`, tests in `tools/test_check_ui_fonts.py`): `main` 370 findings, this branch 0, 9 marked places.

## Measurements

| What | How | Result |
|---|---|---|
| Rule of the font | `saltests` | see *Checks* |
| Every text at every size | `tools/test_translate_fit.py` (English + 11 languages, 61 combinations of points and scaling) | 48 tests OK |
| Windows creates all dialogs | `probe/dialogs570.py`, `probe/result_dialogs570.txt` | 3,090 dialogs, 36,942 controls, 23,819 texts at 100 / 125 / 150 / 225 %: 0 findings; 225 % = 150 % |
| Screens | the same, 7 simulated work areas | all fit, one exception: *Deviations* |
| Running program, both themes, English / Czech / German, 100 / 150 / 225 %, one run at 144 DPI | `probe/run570.ps1` (Debug seam) | all pass, pictures looked at (not committed: they show drives of the machine) |
| Windows of the Git Client (made by code, in no resource), 11 languages + English | `probe/git570.ps1` (Debug seams), `probe/result_git570.txt` | review 1, M1: Options 536 x 1002 (German 1109) at 150 % did not fit; now every form and the window of an operation fit 1366 x 728, at 100 % every size is as before |
| Real setting, changed while running | `probe/sbx570.ps1` + `probe/change570_in.ps1` in Windows Sandbox | first run 2 of 6 FAIL (*Findings fixed on the way*), last run 6 of 6: main window at once, an open Configuration lives, the next one is larger, 225 % = 150 %, back at 100 % as before |
| Windows open while the size changes, against windows opened at that size | `probe/live570.ps1` (Debug seam), `probe/result_live570.txt` | review 2, M1 and S1; now 50 PASS: every child in its place, 100 / 150 / 225 / 100 %; status bars after a change of the scaling; GDI objects |
| The same with the real setting | `sbx570.ps1 -In change570_in.ps1 -Only windows`, `probe/result_change570_windows.txt` | first runs: File Comparator (headers, views, combo box) and once the bars of the main window had the old size; now 30 of 30, the main window three times |

A first run of `dialogs570.py` reported 40 to 61 cut texts, all check boxes of FTP dialogs. They are parked outside the client area on purpose
(the user never sees them); the probe leaves such controls out.

## Deviations

- What Windows draws itself - title bars, native menus of plug-ins in the light theme, system boxes - follows Windows without the limit of 150 %.
- ZIP's dialog of self-extractor settings is 2,100 px high at 7 points on 3840 x 2160 at 350 % (work area 1,992). It was about as high in Tahoma 8.
- The self-extractors are compiled and their templates measured; no `.sfx` is shipped, so no real archive was tried.

## Findings fixed on the way

- The font of the splash window was made before the scaling was known.
- **A larger text while the program runs hid the drive bar** (severity 5): it ended behind the last button of the toolbar. Seen in the sandbox only.
  - Attempt 1, without `RBS_AUTOSIZE` while the heights change: no effect (a small program with a rebar grows correctly by itself) - taken back.
  - Cause, by a log of the rebar's messages with call stacks in the sandbox: after the last `WM_SETTINGCHANGE` Windows posts every window with a frame its size from before the change
    (`SetWindowPos` with `SWP_ASYNCWINDOWPOS`, flags 0x413E, no caller in the process); the rebar went 77 -> 96 -> 77 -> 70 px, two rows instead of three. Not caused by the font: older versions have it too.
  - Fix: `src/common/salrebar.h`, the rebar leaves out a posted size; main window, PictView, Database Viewer, File Comparator (the last one NOT DRIVEN, the same two lines).
    Sandbox before: rows 3 -> 2, after: 77 -> 96 -> 77 px. `run570.ps1` posts the old size itself: 96 -> 96, 66 -> 66, 33 -> 33.
- **The Configuration window kept the size of a large text** after the return to 100 % (severity 3): its smallest size was stored as if the user had chosen it. The smallest size is not stored any more, a size the user chose stays.

## Review

**Second opinion (`agy`, read only, before review 1)**: eleven claims, each checked in the code. Taken: the table of shared fonts had 24 places and then served
the last font - 64 now. The rest was unreachable (`PSH_MODELESS` is used nowhere, the property sheet of `sheets.cpp` is only a base class) or older than 570.

**Review 1** (independent agent, refute-first): 1 MUST, 2 SHOULD, 5 NOTE.

- **M1, fixed**: the forms and the progress window of the Git Client took the text size with no look at the screen, and its strips, rows and buttons had fixed heights that cut
  the letters. A form now grows whole with its text, as a dialog of a template does, and takes a smaller text where it would not fit (`CGcForm::Layout`, `CGcProgressWnd::Layout`,
  `SalUiWorkArea`); it is wide enough for the names of all its pages. Strips, rows, chips, columns and the start page grow by the height of the line (`GcRowDip`, `GcTextDip`).
  The windows of the other shipped plug-ins were looked through for the same: their heights come from the font.
  Pictures showed two more, fixed: the letter in the tile of a file was cut, the count over an icon without a label covered the next icon - both keep their size.
- **S1, fixed**: `check_ui_fonts.py` refuses a dialog from a template in memory that is not one of the rule (`DialogBoxIndirectParam` and its kin); it found 3 places, marked with the reason.
- **S2, fixed**: `dialogs570.cpp` gives the stubs of the self-extractors the text size too (it said 9 points at every size before).
- N1 (a wrong number in `research.md`), N2 (a page of a property sheet is always given in writable memory), N3 (File Comparator lays out again only when its font changed): fixed.
- N4 (Find of Registry Editor, Disk Map keep the size until opened again): within the decision "a dialog when opened next". N5 (temporary folders): removed at the end of the run.

**Review 2** (independent agent, refute-first): 1 MUST, 1 SHOULD, 4 NOTE. The fixes of review 1 hold, except N3.

- **M1, fixed** (severity 5): File Comparator, open while the text size changes, cut its texts. The shared font told every window but the first that nothing had changed; the band of the
  combo box kept its height and the label its width. A window compares with the font of its own combo box now and gives the band its new sizes (`CRebar::TextWidth`).
- **S1, fixed**: open windows of PictView and Database Viewer got the font but kept their bars (`SalRebarBandNeeds`, `salrebar.h`). A status bar never takes its height from `WM_SETFONT`
  (measured: 23 px with fonts of 12 to 48 px); `SalUiStatusBarFont` gives it `SB_SETMINHEIGHT` - PictView, Find, Auto Configuration. That answers N1 too: it was the control, not the seam.
- Looked for the same everywhere: the histogram of PictView (its toolbar), the line above the results of Find (cut at 22 of 31 px) - fixed; the menu bar of Batch Rename keeps its font with its dialog.
- **Found by the repeated check with the real setting** (`change570_in.ps1 -Only windows`): Windows posts the headers, views and the combo box of File Comparator their old size, too: headers 19 of 29 px
  high, views 33 px too high. They take sizes only from their window now (`SalRebarOwnSize`). The seam does not show it.
  - The title bar and the menu get their new height after all messages and no `WM_SIZE` follows: the views reached 13 px below the window, their horizontal scroll bars were hidden. File Comparator
    looks at its client area once more 500 ms later (`TIMER_FRAMECHANGED`).
  - One run in three showed it in the main window as well: the menu bar 23 of 33 px and the drive bar 22 of 31 px high, the names of the menus cut at the bottom. The bars inside a rebar refuse a posted
    size like the rebar itself (`salrebar.h`), and the main window lays itself out once more after 500 ms when its font changed (`IDT_TEXTSIZESETTLED`).
- New probe `live570.ps1`: every child of a window that was open during the change stands where it stands in a window opened at that size, 100 / 150 / 225 / 100 %, seven kinds of windows, two File
  Comparators at once.
- N2, fixed: `check_ui_fonts.py` takes `.Get()` only from a `CSalUiTemplate` of the same file and sees `PSP_DLGINDIRECT`. N3, N4 (`git570.ps1`: pictures in mode `Window` can miss the content of a form;
  it checks places, not whether a text fits): known limits of the probe; the texts of the forms were looked at in the pictures of review 1 and by the reviewer.

**Review 3** (independent agent, refute-first): 1 MUST, 1 SHOULD, 2 NOTE. The fixes of review 2 hold in everything it drove (posted sizes, minimised, maximised, full screen, 60 changes in a row).

- **M1, fixed** (severity 4, new with 570): the status bar of Find and Auto Configuration has the font of its dialog now, so it is scaled with it when the dialog comes to a monitor of another
  scaling - but kept its height: 23 px at 200 %, the text cut. `SalUiStatusBarFont` is called again after the scaling and tells the height.
- **S1, fixed** (severity 3, new with 570): the subclass on top of the rebar of File Comparator kept winliblt from giving the control its own procedure back at `WM_DESTROY`: one GDI object left by
  every closed window. The rebar, the combo box and its edit (N1) refuse a posted size in their own `WindowProc` (`SalRefusePostedSize`). The views are attached over the subclass, not under it, so
  they give it back; the other bars are windows of an own class.
- N2: `live570.ps1` got the modes `dpi` and `gdi`; before the fix 23, 23, 23, 23, 23 px and a growing count.

**Review 4** (independent agent, refute-first): no MUST, 1 SHOULD (severity 3), 5 NOTE (severity 1-2). The fixes of review 3 hold; `dialogs570.py`, `git570.ps1` and the tests repeated with the same
results; no GDI object left by File Comparator, PictView, Database Viewer and Find; a real 225 % in the sandbox has the size of 150 %. By the maintainer's rule for a round with findings of severity
1-3 only, nothing more is changed: they are the Inbox item `tooltips-of-open-windows-do-not-follow-the-text-size` (tooltips keep the font they were made with; rounding after several scalings;
translated texts of the self-extractors not measured). Pixel for pixel of SC-003 is meant without the title bar, which Windows draws.

## Checks (final tree)

- Full Debug build and full Release build (own folder) succeed; `translator.vcxproj` Release|Win32 rebuilt from scratch.
- `saltests`: 801,778 checks, 0 failed. `check_encoding.py --strict` and all `check_*.py` of the build: 0 findings.
- `test_translate_fit.py`, `test_cfg_stretch.py`, `test_check_ui_fonts.py`: OK. `dialogs570.py`: 0 findings at 100 / 125 / 150 / 225 %.
- `run570.ps1`: 14 PASS (`probe/result_run570.txt`); `git570.ps1`: 15 PASS (`probe/result_git570.txt`); `change570_in.ps1` in the sandbox: 6 PASS (`probe/result_change570.txt`),
  with `-Only windows` 30 PASS; `live570.ps1`: 50 PASS (`probe/result_live570.txt`).

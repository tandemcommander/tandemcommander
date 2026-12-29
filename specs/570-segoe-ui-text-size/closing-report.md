# Closing report - 570-segoe-ui-text-size

Backlog item: segoe-ui-everywhere-and-the-windows-text-size - One modern font, Segoe UI, everywhere, following the Windows text size
Outcome: closed

## What changed

- **One rule for the interface font** (`src/common/saluitext.h`, `saluifont.h`, `saluistub.h`): Segoe UI in the text size of Windows, at most 150 %. winlib, winliblt, the property sheets and the
  Configuration window create their dialogs through it; what the core and the shipped plug-ins draw takes its font from it. A dialog that would not fit the screen gets a smaller text.
- **Templates**: every dialog of the core, the shipped plug-ins and the self-extracting archives says `FONT 9, "Segoe UI", 400, 0, 0x1`. 146 coordinates in 66 English dialogs, all 11 translations
  laid out again, two texts shortened (Czech, French).
- **Git Client**: its windows are made by code; forms, strips, rows, chips and columns grow with the text and fit the screen.
- **A change while the program runs** shows at once in the main window, in a dialog when it is opened next; the bars keep their rows and open viewers,
  File Comparator and Git windows their layout (`src/common/salrebar.h`).
- **Build check** `tools/check_ui_fonts.py` with tests; `tools/translate/fit.py` measures with the new font at every text size and scaling.
- `CHANGELOG.md`: two entries. `CLAUDE.md`: one standing rule. `PRIVACY.md`, `README.md`: no change needed.

All six maintainer decisions are followed.

## Measurements (before / after, commands)

| What | before | after |
|---|---|---|
| `tools/check_ui_fonts.py` | 370 findings | 0 (9 places marked with a reason) |
| `probe/dialogs570.py`: Windows creates 3,090 dialogs with 36,942 controls at 100 / 125 / 150 / 225 % | - | 0 findings; 225 % = 150 % |
| `probe/git570.ps1`: windows of the Git Client, English + 11 languages, 150 % on 1366 x 728 | Options 536 x 1002 (German 1109) did not fit | 15 PASS, 0 FAIL |
| `probe/run570.ps1`: the running program, both themes, 100 / 150 / 225 % | - | 14 PASS, 0 FAIL |
| `probe/sbx570.ps1` + `change570_in.ps1`: the real setting changed while running, Windows Sandbox | dialogs stayed small, the drive bar was hidden | 6 PASS, 0 FAIL |
| the same with `-Only windows`: main window, File Comparator, PictView, Database Viewer, viewers, Git window open during the change | texts cut, bars and views of the old size | 30 PASS, 0 FAIL |
| `probe/live570.ps1`: every child of an open window against a window opened at that size; status bars after a change of the scaling; GDI objects | - | 50 PASS, 0 FAIL |

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict` TOTAL: 0; `build.cmd full` (Debug) and `build.cmd full rebuild release portable` (own folder): BUILD SUCCEEDED; `translator.vcxproj` Release|Win32 from scratch: OK.
- `saltests` 801,778 checks, 0 failed; `test_translate_fit.py` 48 tests OK; `test_check_ui_fonts.py` OK.

## Reviews (findings and what was done)

- `agy` as a second opinion before review 1: eleven claims, one taken (the table of shared fonts).
- Review 1: 1 MUST (windows of the Git Client did not look at the screen and cut texts), 2 SHOULD, 5 NOTE - fixed.
- Review 2: 1 MUST (File Comparator open during a change), 1 SHOULD (bars of PictView and Database Viewer), 4 NOTE - fixed; the repeated check with the real setting found bars and views that got their old size back - fixed.
- Review 3: 1 MUST (status bar of Find and Auto Configuration after a change of the scaling), 1 SHOULD (a GDI object of every closed File Comparator), 2 NOTE - fixed.
- Review 4: no MUST; 1 SHOULD of severity 3 and NOTEs of severity 1-2 - one Inbox item, by the maintainer's rule.

## Owed to a person (the lines added to the release checklist)

- [ ] The new font on your own screen (feature 570): look through the main window, Configuration, Copy, Find, Plugins Manager, a message and the Git window at *Settings > Accessibility > Text size* 100 % and 150 %, in Default and Dark - everything is in Segoe UI, no text is cut, every dialog fits the screen, and menus and panels at 200 % are no larger than at 150 %.
- [ ] Changing the text size while the program runs (feature 570): with File Comparator, PictView, Database Viewer and the Git window open change the text size to 150 % and back - the main window and the open windows take the new size, the menu bar, drive bar and headers are whole, the bars stay in their rows; a dialog opened next has the new size.
- [ ] Two monitors of different scaling with a text size of 150 % (feature 570): drag the main window, Find and Configuration from one to the other and back - texts and status bars are whole on both.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A larger text while the program runs hid the drive bar behind the toolbar (older than this feature).
- The Configuration window kept the size of a large text after the return to 100 %.
- The font of the splash window was made before the scaling was known.
- The toolbar of the histogram of PictView and the line above the results of Find were cut after a change of the text size.

## Limits

- Title bars, native menus of plug-ins in the light theme and system boxes are drawn by Windows and follow it without the limit of 150 %.
- ZIP's dialog of self-extractor settings does not fit 3840 x 2160 at 350 % (2,100 px, work area 1,992); it was about as high before.
- No `.sfx` is shipped, so the self-extractors were compiled and their dialogs measured, not tried as real archives.
- Plug-ins of others keep the font of their templates.
- Existing probes of the Git Client that use the shared registry key were not run.

## New Inbox items (slug - title)

- `tooltips-of-open-windows-do-not-follow-the-text-size` - Tooltips of open windows do not follow a change of the text size

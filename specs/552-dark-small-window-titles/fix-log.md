# Fix log - 552 dark small window titles

## Measured before (0.7.0, commit a7e00ebf0; portable Release build, hidden desktop)

`probe/run552.ps1 -Before <portable build>`; rows in `probe/results/run_before_*.txt`, pictures in `evidence/`.

| Case | Dark | Default |
|---|---|---|
| wait (Calculate Occupied Space, "Reading directory tree...") | **FAIL**: flag 0 from the first sight, title bar `#F3F3F3` over `#2D2D2D` | PASS |
| save (Save Configuration) | **FAIL**: flag 0 | PASS |
| import at the start (the stored theme is the other one) | **FAIL**: main window light, `#F3F3F3` | **FAIL**: main window dark, `#202020` |
| exec (an external archiver runs; no title bar) | **FAIL**: frame `E3E3E3 FFFFFF F0F0F0` | PASS |
| switch (windows open while the theme is switched) | **FAIL**: 7 windows keep the old bar - Disk Map, Code Viewer (2), DB Viewer, Markdown Viewer, two boxes / dialogs | **FAIL**: the same 7 |

`probe/border552.ps1` (test windows with the styles of the program): the attribute changes a title bar `#F3F3F3` -> `#202020` and does nothing for the frame of a window
without one (3 light pixels of WS_EX_DLGMODALFRAME in both states); the splash screen's border is one grey pixel `#646464` - left as it is.

## Changes

- `CWaitWindow::Create` (`dialogs3.cpp`): `ThemeApplyToTopLevel` right after `CreateEx`. One place, about 30 callers (audit.md).
- PictView `CProgressDlg` (`wiawrap.cpp`): themed as the other raw dialogs. Its window needs a scanner: checked by reading and by the build check, owed to a person.
- `salamdr1.cpp`: `ReadLookBeforeLoad` is called a second time when the configuration to load is known. The icon set of an import is right at once too (before: rebuilt afterwards, 416;
  that correction stays, it costs nothing when nothing differs).
- `CExecuteWindow` (`pack3.cpp`): WM_NCPAINT / WM_NCACTIVATE draw the frame in Dark (`ThemePaintPopupFrame`).
- `themes.cpp`: windows that take part are marked; `ThemeSyncOpenWindows` after a switch and after a change of High Contrast sets their title bars and asks dialogs to theme
  their controls again by a registered message, answered by `CCommonDialog` and winliblt's `CDialog`. The interface of the plug-ins is unchanged.
- `tools/check_dark_titles.py` + test, run by `build.cmd`; 7 places marked `// title theme: <reason>`.

## Measured after (Debug portable build of the branch)

`probe/results/run_after_*.txt`: every row PASS - wait `#202020`, frame `555555 2D2D2D 2D2D2D 2D2D2D`, import right in both directions, 27 rows of the case `switch` and 15 of the case `sheet` right in each theme.
Default: the pictures of the wait window and of the archiver window are identical to the pixel before and after (SC-002). Closed circle of a switch: the picture of the
Calculate Checksums dialog after there-and-back equals the one before (Dark), in Default it differs only in the focus.

## Found on the way

- Automation (`abortpalette.cpp`, `guiform.cpp`) has no theming at all; the plug-in is `off` (not built, not shipped), so nothing is changed; named in audit.md.
- The first version of the probe stopped the reading thread at one fixed moment and found no wait window on the faster cached tree (NOT DRIVEN); it now tries several moments.

## Checks

Not driven: the PictView progress window (needs a scanner), a change of High Contrast (a setting of the whole computer, the maintainer works on it).

- `build.cmd` (Debug x64): `BUILD SUCCEEDED`; `saltests: 778877 checks, 0 failed`; `check_encoding.py --strict` TOTAL 0; `check_cp_texts`, `check_probe_captures`, `check_dark_titles` TOTAL 0.
- `src/common/` and `src/vcxproj/` are unchanged (no rebuild of `translator.vcxproj` needed); no text of the program changed (no `.slt` refresh).

## Review

**Round 1** (independent agent, refute-first): the reported defect is fixed, confirmed by its own run of dark0 and dark1. Two MUST findings, both accepted:

- M1 (severity 4, measured): a property sheet (PictView's configuration) opened in Default kept its light title bar after a switch to Dark, and in the other direction its frame and pages
  kept the dark look: `ThemeSubclassPropSheetFrame` returned before the frame was marked, and neither the frame nor the pages answered the message.
  Fixed: the frame is marked first, `ThemeSyncOpenWindows` posts the message to the pages too, `CCommonPropSheetPage` and winliblt's `CPropSheetPage` answer it. Probe case `sheet` added.
  The pictures of that case showed one more fault: after a switch to Dark a check box of a page stood on a white bar, its text unreadable. A small test program (a sheet with one
  check box) showed the cause: Windows keeps the background of a tab page once it was painted (`F9F9F9`); switching the tab texture off gives `F0F0F0`, only WM_THEMECHANGED to
  the page gives the page's own colour (`2D2D2D`, and `F9F9F9` on the way back). `ThemeSyncOpenWindows` posts it to the pages first.
  Case `sheet` before: 3 of 5 windows keep the old bar in each direction; after: all right, the pictures in both directions look the same as a sheet opened in that theme (compared by eye).
- M2 (severity 4, measured): `check_dark_titles.py` did not know `SalCreateWindowExU8`, `CWindow::Create` and Disk Map's `MyCreateWindow`.
  Fixed; the negative control of the test covers seven sources, the main window and Disk Map among them.

SHOULD and NOTE findings:

- S1 one theme call covered every window of a function: the call must now follow its window, before the next titled one is made. Fixed.
- S2 the main window was repainted twice by a switch: fixed for the main window.
- S3 two committed result files were of the first probe version: all results are measured again with the final code.
- N1 the Find and Go to dialogs of the Code Viewer and the Markdown Viewer answer the message now; N2 `audit.md` names the missing boxes.

**Round 2** (another independent agent): no MUST. It measured the item, M1 (PictView's sheet, and the options of the File Comparator, which it drove through three pages) and N1 again:
all right after, wrong before. Three SHOULD and four NOTE findings, severity 1-3, none a regression; not fixed here, recorded in Inbox:

- S1 the content of an open Git Client form (Clone) keeps the old look after a switch, as in 0.7.0; S3 the same for the Colors page of the File Comparator:
  `open-git-client-forms-and-file-comparator-colours-keep-the`.
- S2, N1, N2, N3 ways to write a window that `check_dark_titles.py` accepts although it would stay light, its test outside the build, the probe judging titles only:
  `the-title-bar-check-accepts-some-windows-that-would-stay`.
- N4 the changelog and the history entry: written at closing.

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

`probe/results/run_after_*.txt`: every row PASS - wait `#202020`, frame `555555 2D2D2D 2D2D2D 2D2D2D`, import right in both directions, 18 of 18 windows right after each switch.
Default: the pictures of the wait window and of the archiver window are identical to the pixel before and after (SC-002). Closed circle of a switch: the picture of the
Calculate Checksums dialog after there-and-back equals the one before (Dark), in Default it differs only in the focus.

## Found on the way

- Automation (`abortpalette.cpp`, `guiform.cpp`) has no theming at all; the plug-in is `off` (not built, not shipped), so nothing is changed; named in audit.md.
- The first version of the probe stopped the reading thread at one fixed moment and found no wait window on the faster cached tree (NOT DRIVEN); it now tries several moments.

## Checks

Not driven: the PictView progress window (needs a scanner), a change of High Contrast (a setting of the whole computer, the maintainer works on it).


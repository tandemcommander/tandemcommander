# Closing report - 552-dark-small-window-titles
Backlog item: dark-theme-small-wait-and-progress-windows-keep-a-light - Dark theme: small wait and progress windows keep a light title bar
Outcome: closed

## What changed

- The wait window ("Reading directory tree, press ESC to cancel..." and about 30 other places that use it) has a dark title bar in the Dark theme from its first frame.
- The scan progress window of PictView is dark (by reading; it needs a scanner).
- A start that imports a stored configuration opens in the theme of that configuration (before: the main window kept the title bar of the other theme).
- The window of a running external archiver has a dark frame.
- Windows open while the theme is switched follow it: title bars, dialogs with their controls, property sheets with their pages, the Find and Go to dialogs of both WebView2 viewers.
- `tools/check_dark_titles.py`, run by `build.cmd`, refuses a window or dialog with a title bar that is not themed; an exception is marked `// title theme: <reason>`.
- `audit.md` lists the window creations of the core and the shipped plug-ins with a verdict.

## Measurements (before / after, commands)

`powershell -File specs/552-dark-small-window-titles/probe/run552.ps1 -Before <portable 0.7.0> -After <portable build> -Work <folder>`; rows in `probe/results/`.

| Case | Before | After |
|---|---|---|
| wait window, Dark | title `#F3F3F3` | `#202020` |
| save, import, archiver, Dark | 3 rows FAIL | 0 |
| import, Default | 1 row FAIL | 0 |
| switch, each theme | 7 rows FAIL | 0 (27 PASS) |
| property sheet and Find open during a switch, each theme | 3 rows FAIL | 0 (15 PASS) |

Default theme: the pictures of the wait window and of the archiver window are the same pixel by pixel before and after.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict` `TOTAL: 0 finding(s)`; `check_dark_titles.py` `TOTAL: 0` (132 places in 1103 files), its test OK.
- `build.cmd` and `build.cmd portable` `BUILD SUCCEEDED`; `saltests` 778,877 checks, 0 failed. `build.cmd full portable` succeeded with the first version of the code.
- `src/common/`, `src/vcxproj/` and the texts of the program are unchanged: no `translator.vcxproj` rebuild, no `.slt` refresh.
- Not driven: the scan progress window (a scanner), a change of High Contrast.

## Reviews (findings and what was done)

Two independent reviews. Round 1: two MUST (property sheets did not follow a switch; the build check missed three ways a window is made) and five smaller findings, all fixed.
Round 2: no MUST; its smaller findings (severity 1-3) are the two Inbox items below. Details: `fix-log.md`, *Review*.

## Owed to a person (the lines added to the release checklist)

One check: the wait window on a real desktop, the scan progress window of PictView with a scanner, a change of High Contrast with windows open.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

1. A start that imports a configuration showed the title bar of the wrong theme.
2. A check box of a property sheet stood on a white bar, its text unreadable, after a switch to Dark (Windows keeps the painted background of a tab page until WM_THEMECHANGED).

## New Inbox items (slug - title)

- open-git-client-forms-and-file-comparator-colours-keep-the - Open Git Client forms and File Comparator colours keep the old look
- the-title-bar-check-accepts-some-windows-that-would-stay - The title bar check accepts some windows that would stay light

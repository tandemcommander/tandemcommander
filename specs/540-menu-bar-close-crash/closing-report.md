# Closing report - 540-menu-bar-close-crash
Backlog item: db-viewer-a-click-on-its-menu-bar-while-the-program-closes - DB Viewer: a click on its menu bar while the program closes crashes in CMenuBar
Outcome: closed

## What changed

- Cause: the window's own thread carried out `WM_CLOSE` inside its menu loop; the window's `WM_DESTROY` deleted the menu objects whose loops
  were still running. Not a race with the main thread, and not only in Database Viewer: PictView, Batch Rename and Find too.
- `src/common/salmenuloop.h`, `menu.h`, `menu1.cpp`, `menu2.cpp`, `menubar.cpp`: a close request ends the menu without a command and is carried out
  after it; a loop whose window is gone leaves at once; menu objects are deleted when no menu code of the thread is on the stack.
- `finddlg1.cpp`, `mainwnd3.cpp`: Find and the main window keep a sent close until the menu ended. `toolbar1.cpp`: a toolbar deleted under its
  drop-down menu is not touched. `plugins3.cpp`: plug-ins get all of it through the same services; the interface stays 113.
- `CMenuWindowQueue`: menus of other threads get the close notice posted; no flag read outside the lock.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Closing a window while its menu was open crashed the program** (feature 540): with a menu of Database Viewer, PictView, Batch Rename or
  Find open, closing the window from outside (the program's exit, the taskbar, Task Manager) ended in a crash report or left a hanging part
  of the program behind, and the main window ignored the request. Now the menu closes first and the window after it. Limit: a dialog or
  message box of a viewer that is open at that moment is not covered.

## Measurements (before / after, commands)

`tools/run_on_hidden_desktop.ps1` with `probe/menuclose_probe.ps1 -Exe <exe> -Only <rows>` (four windows, the main window; popup, submenu, bar,
context menu, toolbar menu; close posted, by `SC_CLOSE`, sent, by the program's exit):
- before (af9251cb8): the five rows of normal use and PV-BAR-post PASS; all other close rows crash, hang or lose the close;
- after: 50 of 50 PASS. `probe/result_before.txt`, `probe/result_after.txt`, table in `fix-log.md`.

## Checks

`build.cmd` (Debug) succeeded; `saltests` 777144 checks, 0 failed; encoding guard `TOTAL: 0 finding(s)`. No UI string changed.

## Reviews

- Review 1: 2 MUST (Find's context menu, the main window's sent close), fixed. Review 2: no MUST, one SHOULD (PictView's toolbar menu), fixed.
  Review 3 (only the last commit): no MUST, no SHOULD; a freed toolbar button older than this feature, fixed.
- Outside helper `codex` (additional): 7 findings, 5 taken.

The maintainer's decision "stop rules count ten" is a rule of the procedure, not of what is built (the spec says so); the limits were not reached.

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: closing with a menu open by a real mouse, the taskbar and Task Manager. The CHANGELOG
entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The main window's close request was lost while its menu was open (3); a toolbar deleted under its drop-down menu (5); a toolbar button freed when the drive bar is
  rebuilt under its menu (4, by reading); the unlocked flag of the
  list of open menus (3); a replayed key would have been translated twice (1).

## New Inbox items

None.

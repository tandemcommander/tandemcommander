# Fix log: 540-menu-bar-close-crash

## Measured before (af9251cb8, Debug)

- Not a race of two threads: the window's own thread dispatches `WM_CLOSE` inside its menu loop, `WM_DESTROY` deletes the menu bar and
  the menu whose loops are on the stack (`research.md` R1).
- Probe `probe/menuclose_probe.ps1` (`probe/result_before.txt`):

| Row | Before | After |
|---|---|---|
| DB / PV / RN / FI -POP-post, -sys, -send (a popup open; close posted, from the taskbar's command, sent) | crash (access violation, report) | PASS |
| DB / PV / RN / FI -POP-exit (the program closes) | crash | PASS (4 runs) |
| DB / RN / FI -BAR-post, -send, PV-BAR-send (the bar's loop without a popup) | the thread never ends, the program does not answer (a Debug box of GetDC) | PASS |
| PV-BAR-post | PASS | PASS |
| DB-SUB-post, -send (a submenu open) | crash | PASS |
| DB / PV -CTX-post, -send (a context menu) | the thread never ends, the program cannot exit | PASS |
| MW-POP-post, -sys (the main window's own menu open) | the close request is lost, the program stays | PASS, exit 0 |
| XT-MENUS (menus of two threads closed by one of them) | the 5 rounds pass; the close with a menu open at its end crashes | PASS (4 runs) |
| normal use: DB / PV / RN / FI -USE, DB-CMD | PASS | PASS |
| *-END (the program that served the rows exits with 0) | - | PASS |

- XT-MENUS did not reproduce a crash of the cross-thread call itself (`DispatchCloseMenu`, R5): that part of the fix rests on reading the code.

## What was done

- `src/common/salmenuloop.h` (pure, saltests `menuloop540_tests.inc`): the messages that end a menu loop, the depth, the deferred deletes.
- `menu1.cpp` / `menu2.cpp` / `menubar.cpp`: a close request ends the menu and is replayed after it; a loop whose window is gone leaves at
  once; objects are deleted when no menu code of the thread is on the stack; a menu of another thread gets the close notice posted.
- `plugins3.cpp`, `finddlg1.cpp`, `mainwnd3.cpp`: menu bars and menus are destroyed through `SalDestroyMenuBar` / `SalDestroyMenuPopup`; Find's
  `WM_USER_CLOSEFIND` waits for the end of the menu.
- Interface unchanged (113), no UI string changed: no `.slt` refresh.

## Checks

- `build.cmd` (Debug): BUILD SUCCEEDED. `saltests`: 777132 checks, 0 failed. `check_encoding.py --strict`: TOTAL: 0 finding(s).
- Registry key restored and identical after every probe run. One run on the old build outlasted the time limit of the hidden-desktop
  wrapper; the probe ended by itself and restored the key (hash compared).

## Findings fixed on the way

- A replayed message went through `TranslateMessage` first; for a key that would add a second `WM_CHAR`. The replay does not translate now
  (it was used only for mouse messages, for which translating does nothing). Severity 1.
- The main window's close request was lost while its own menu was open (rows MW-*). Severity 3; the same change fixes it.

## Known limits

- A dialog or message box of a viewer open while the viewer is closed is not covered (R6).
- A plug-in's own code after `Track` still runs when its window was closed by a *sent* `WM_CLOSE`; Database Viewer and PictView do nothing there.

## Review

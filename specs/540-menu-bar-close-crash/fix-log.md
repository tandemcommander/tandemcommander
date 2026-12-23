# Fix log: 540-menu-bar-close-crash

## Measured before (af9251cb8, Debug)

- Not a race of two threads: the window's own thread dispatches `WM_CLOSE` inside its menu loop, `WM_DESTROY` deletes the menu bar and
  the menu whose loops are on the stack (`research.md` R1).
- Probe `probe/menuclose_probe.ps1` (`probe/result_before.txt`):

| Row | Before | After |
|---|---|---|
| DB / PV / RN / FI -POP-post, -sys, -send (a popup open; close posted, from the taskbar's command, sent) | crash (access violation, report) | PASS |
| DB / PV / RN / FI -POP-exit (the program closes) | crash | PASS (4 runs before review 1, 1 after each review) |
| DB / RN / FI -BAR-post, -send, PV-BAR-send (the bar's loop without a popup) | the thread never ends, the program does not answer (a Debug box of GetDC) | PASS |
| PV-BAR-post | PASS | PASS |
| DB-SUB-post, -send (a submenu open) | crash | PASS |
| DB / PV -CTX-post, -send (a context menu) | the thread never ends, the program cannot exit | PASS |
| FI-CTX-post, -send, -exit (the context menu of the found files; rows added after review 1) | the thread never ends; exit: leaks reported | PASS |
| PV-TB-post, -send, -exit (the drop-down menu of a toolbar button; rows added after review 2) | the thread never ends; exit: leaks reported | PASS |
| MW-POP-post, -sys, -send (the main window's own menu open) | the close request is lost, the program stays | PASS, exit 0 |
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
- After review 1: `SalMenuLoopPostAfter` keeps a window's own close message until the menu's loops are off the stack; Find uses it for
  `WM_USER_CLOSEFIND` and `IDCANCEL` (what `WM_CLOSE` becomes in a dialog), the main window for `WM_USER_CLOSE_MAINWND`.
- Interface unchanged (113), no UI string changed: no `.slt` refresh.

## Checks

- `build.cmd` (Debug): BUILD SUCCEEDED. `saltests`: 777144 checks, 0 failed. `check_encoding.py --strict`: TOTAL: 0 finding(s).
- Registry key restored and identical after every probe run. One run on the old build outlasted the time limit of the hidden-desktop
  wrapper; the probe ended by itself and restored the key (hash compared).

## Findings fixed on the way

- A replayed message went through `TranslateMessage` first; for a key that would add a second `WM_CHAR`. The replay does not translate now
  (it was used only for mouse messages, for which translating does nothing). Severity 1.
- The main window's close request was lost while its own menu was open (rows MW-*). Severity 3; the same change fixes it.
- `CMenuWindowQueue` read its flag `UsingData` outside the critical section, so an activation could skip closing the menus or leave a
  closed one in the list. The flag is gone: windows are taken out of the list one by one and told outside the section. Severity 3, by reading.

- A toolbar button's drop-down menu closed with its window: `CToolBar::WindowProc` ran on in the deleted toolbar. Before 540 the thread hung in
  the menu; with the menu ending the program ended with 0xC0000409. It stops now when its window is gone. Severity 5 (review 2). Row PV-TB-send
  exercises it (-post and -exit close after the toolbar's code); on c2035b343 it failed 3 of 3 times in the reviewer's run, on the build before
  540 it fails for the older reason (the hung loop).
- The same code wrote into the button it had before the menu; the drive bar is rebuilt when a drive appears while its menu is open, so the button
  may be freed. It takes the button again by its index now. Severity 4, older than 540, by reading (review 3); no row drives it.

## Known limits

- A close request of the main window that comes while a modal box is open above a menu of the same thread is kept until both ended; it was
  refused as busy before. The question about closing is asked as always. No way to such a box was found.
- PictView's histogram window has the same toolbar and is fixed by the same line; its row was not driven.
- A dialog or message box of a viewer open while the viewer is closed is not covered (R6).
- A plug-in's own code after `Track` still runs when its window was closed by a *sent* `WM_CLOSE`; Database Viewer and PictView do nothing there
  (rows DB / PV -CTX-send). The core's Find has none of this: it never closes inside a menu.

## Review

- Outside helper `codex` (read-only, a9e8c47e0; not a round): 7 findings. Taken: Find deleted under its context menu; `WM_USER_CLOSEFIND`
  posted again and again under a modal box; a menu deleted while it is being initialized was still opened; `UsingData`; `WM_TIMER`
  dropped by the replay. Not taken: a stale `WM_USER_CLOSEMENU` (Windows drops messages of a destroyed window, the bar ignores one
  outside its loop); `WM_CLOSE` goes behind messages already in the queue (as a click outside the menu does since ever).
- Review 1 (independent agent, a9e8c47e0): 2 MUST, attempt 1 for both.
  1. A sent `WM_CLOSE` with the context menu of Find's results open crashed (the dialog object deleted under `OnContextMenu`). Fixed:
     `IDCANCEL` inside a menu loop is kept until the menu ended. Rows FI-CTX-*.
  2. A sent `WM_CLOSE` of the main window was lost with its menu open. Fixed the same way. Row MW-POP-send.
  SHOULD: the missing probe rows (added), *Known limits* corrected. NOTE: the endless re-post (fixed, see above); a character replayed
  through the code page (characters are not replayed now); no negative control for the cross-thread call (stays, said above).
- Review 2 (independent agent, c2035b343): no MUST. SHOULD (severity 5): a sent `WM_CLOSE` with PictView's toolbar menu open ended the program -
  fixed with rows, see above. NOTE: the guard of the main window under a modal box (kept, *Known limits*); a key replayed to the window behind the
  menu (keys are not replayed now); no negative control for the cross-thread call (stays). It also drove the Change Drive menu, the shell menu
  nested in it and Batch Rename's drop-down button: all PASS, the first two fail on the build before.
- Review 3 (independent agent, only 315b6b560): no MUST, no SHOULD. NOTE: the freed button (severity 4, fixed, see above); which row proves the toolbar
  line (2, said above); a wait of the probe whose result was not used (1, fixed); a toolbar whose window alone is destroyed under its menu keeps
  two flags (1, left: no way to it found).

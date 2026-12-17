# Research - 513 File Comparator's Colors page in Dark

## R1 What blocks the repaint

- Decision: it is a crash during the page's creation, not a paint loop.
- Rationale: `probe/stack_before_DARK1.txt` (cdb, non-invasive) - main thread in
  `CCallStack::HandleException` over `CPropPageColors::ItemChanged` (dialogs2.cpp, the
  `SetWindowText(..., LoadStr(ColorItems[i].Buttons[j].TextID))` line) ← `UpdateColors` ←
  `DialogProc` ← `CPropSheetPageProc` (default branch) ← COMCTL32 button ← `SetWindowTheme` ←
  `ThemeApplyChildEnumProc` ← `ThemeApplyToDialog` ← `CPropSheetPageProc` (`WM_INITDIALOG`, before
  the page's own handler). The crash report of that run: `access violation: read on
  0x0000001BFFFFFFFF`, call-stack messages `CPropPageColors::DialogProc(0x4E, 0x6F, ...)`,
  `UpdateColors(-1)`, `ItemChanged(-1)` - `WM_NOTIFY` from control 111 = `IDB_LINENUM1`. 33 crash
  reports of 2026-12-17 (the 511/512 probe runs) hold the same `ItemChanged(-1)` stack.
- Idle CPU 0 ms and "the program answers" in the 511 note: the probe's cross-process repaint waited
  on a thread sitting in the crash handler; the "answers messages" observation was wrong.

## R2 Where to fix

- Decision: in File Comparator's page (break + guards).
- Alternatives: move `ThemeApplyToDialog` after the page's `WM_INITDIALOG` in `winliblt.cpp` -
  rejected: shared by every plug-in's pages since feature 036, would change when controls created
  during init get themed and how the first paint looks in all of them; outside the item.
  Guard only `i < 0` without the `break` - rejected: after init, every button notification (custom
  draw on each paint, page kill-active, apply) would still re-run the colour refresh (repaints and
  a posted palette message per notification), a waste and a loop risk.

## R3 Is the fall-through intended upstream?

- Decision: no - the `PSN_SETACTIVE` branch ends with `break` inside the `if`, the other codes run
  into `WM_SYSCOLORCHANGE` without any comment; nothing in the page needs a colour refresh on
  `PSN_KILLACTIVE` / `PSN_APPLY` / `NM_CUSTOMDRAW`. The explicit refresh points remain: item change,
  colour picked, *Default*, system colour change.

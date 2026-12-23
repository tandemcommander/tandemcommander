# Fix log - 536 per-monitor DPI awareness

Backlog item `per-monitor-dpi-awareness`. Base: `main` at 483d331ea. The machine has one 96-DPI monitor;
the change of the scaling is driven by the message Windows sends (`WM_DPICHANGED`), sent by the probe.

## Before

`probe/result_before.txt`: PASS 2, FAIL 11. The windows are system aware (1), `WM_DPICHANGED` is ignored,
no bar, font or icon changes. Gap confirmed at HEAD: `src/manifest.xml` says `dpiAware` only.

## What was built

- `src/common/saldpiscale.h` (pure rules), `src/saldpi.h/.cpp` (thread mode, DPI queries, metrics, fonts,
  one set of icons and fonts per scaling), `src/common/saldpisystem.h` (`CSalSystemDpiScope` for plug-ins).
- The manifest stays system aware: a plug-in's own thread starts in the process default and is still scaled
  by Windows. The core's window threads enter per-monitor v2 with `SalDpiEnterThread()`.
- Main window, Find and internal viewer rebuild themselves on `WM_DPICHANGED`; dialogs that place their own
  controls use `SalDpiScaleDialog`; the others are left to Windows.
- Stored sizes stay in pixels of the system scaling (`SalDpiBase()`): no registry change.

## Attempts and defects found on the way

1. Find lost its font at the second change (the old font was looked up from the template after the first
   change had deleted it): `SalDpiScaleDialog` takes the font it made itself as the old one.
2. Moving the main window can bring a second `WM_DPICHANGED` inside the first: widths are scaled before the
   move and the outer call stops when the inner one did the work.
3. The probe's own rectangle for Find was smaller than its minimum size: rectangle corrected, not the product.

## After

| Check | Result |
|---|---|
| probe, default theme (`probe/result_after.txt`) | PASS 19, FAIL 0 |
| probe, dark theme (`probe/result_after_dark.txt`) | PASS 19, FAIL 0 |
| the same probe on the build before (negative control) | 9 FAIL |
| 100 %: place of every child window, before / after | 60 lines identical |
| 424 probe (viewers), main window awareness now 2 | PASS 7, FAIL 0 |
| saltests | 776730 checks, 0 failed |
| `check_encoding.py --strict` | TOTAL: 0 |

One of 12 pictures of Find at 100 % lacked the text "Files" of the menu bar (first run only; 11 others, all
later runs included, have it). Not reproduced; taken as a race of the capture.

## Findings fixed on the way (severity 5 or less)

- The 424 probe counted every old crash report as new: `$before` and its parameter `$Before` are the same
  variable in PowerShell. Renamed.

## Limits

- Windows a plug-in opens on its own thread are unchanged: right size, blurry on a monitor whose scaling
  differs from the one at sign-in. Plug-in dialogs on the main thread are per-monitor aware.
- A change while a dialog is open: the update dialog's and the logo's heading font and a wait window keep
  the size they were opened with. The configuration dialog on another monitor than the main window uses the
  main window's toolbar icons; its View page writes open widths back unscaled.
- Custom column widths a plug-in keeps itself are not scaled.
- 100 % <-> 150 % returns exactly; through a third scaling a place may differ by 1 px (rounding).

## NOT DRIVEN (owed to a person)

Real monitors with different scaling, a change in Settings, an RDS reconnect: caption, system menus and
standard dialog controls are scaled by Windows only on a real change.

## Review

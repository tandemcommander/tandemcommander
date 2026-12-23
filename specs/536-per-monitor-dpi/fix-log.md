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
| probe, default theme (`probe/result_after.txt`) | PASS 23, FAIL 0 |
| probe, dark theme (`probe/result_after_dark.txt`) | PASS 23, FAIL 0 |
| the same probe on the build before (negative control) | 9 FAIL |
| 100 %: place of every child window, before / after | 60 lines identical |
| 424 probe (viewers), main window awareness now 2 | PASS 7, FAIL 0 |
| saltests | 776733 checks, 0 failed |
| `check_encoding.py --strict` | TOTAL: 0 |

One of 12 pictures of Find at 100 % lacked the text "Files" of the menu bar (first run only; the 11 others,
all later runs included, have it). Not reproduced, cause not known.

## Findings fixed on the way (severity 5 or less)

- The 424 probe counted every old crash report as new: `$before` and its parameter `$Before` are the same
  variable in PowerShell. Renamed.

## Limits

- Windows a plug-in opens on its own thread are unchanged: right size, blurry on a monitor whose scaling
  differs from the one at sign-in. Plug-in dialogs on the main thread are per-monitor aware.
- A change while a dialog is open: the update dialog's and the logo's heading font and a wait window keep
  the size they were opened with.
- Custom column widths a plug-in keeps itself are not scaled.
- The widths of the top toolbar's bands are converted directly between scalings: with three different ones
  (sign-in, start monitor, restored monitor) a stored band width may move by 1 px per start. Column widths do not.
- A theme or icon-set change replaces image lists a Find window still paints with until it gets the message:
  so before this feature too (one set then, one per scaling now).
- An icon read in progress when the scaling changes may still read the old or new icon size; its result is
  discarded and the icon read again.
- 100 % <-> 150 % returns exactly; through a third scaling a place may differ by 1 px (rounding).

## NOT DRIVEN (owed to a person)

Real monitors with different scaling, a change in Settings, an RDS reconnect: caption, system menus and
standard dialog controls are scaled by Windows only on a real change.

## Review

### Review 1 (independent agent) - 1 MUST, 3 SHOULD, 5 NOTE; `codex` (static, second opinion) - 7 findings; `agy` not run (quota)

| Finding | Severity | Done |
|---|---|---|
| M1 file icons of the panels lost after every change: the emptied cache stayed "valid", the refresh did not read | 6 | `RebuildForDpi` marks the cache not valid and removes the pending "reading finished"; probe rows ICONS144 / ICONS96 |
| S1 the icon reader awake while associations and simple icons are replaced | 4 | put to sleep again after `ColorsChanged` |
| S2 the button strip above lists in Configuration not laid out again | 3 | `CToolbarHeader` has a scaling of its own; probe row CONF HEADER |
| S3 FTP Logs window: place read on the main thread | 3 | `CSalSystemDpiScope` |
| N1 Views page wrote old widths back | 3 | scaled to the current scaling when stored |
| N2 open quick rename kept the deleted font | 2 | `OnPanelFontReplaced` |
| N3 one character mapping for viewers of different sizes | 2 | per window |
| N4 the missing "Files" text explained without proof | 2 | wording corrected |
| N5 no probe rows for some windows open during a change | 1 | listed as a person's check |
| codex 1 image lists replaced under Find by a theme change | - | as before the feature, see Limits |
| codex 2 user-menu icons destroyed under an open Find menu | 6 | icons retired till the next rebuild; the reload waits for the menu (`UMIconsReloadPending`) |
| codex 3 pens and brushes shared with other threads destroyed by a change of the scaling | 6 | kept: they do not depend on it |
| codex 4 `IconSizes` read by a running extraction | 5 | result is discarded, see Limits |
| codex 5 moving a viewer cleared the selection | 5 | only the layout is made again; probe row VIEW SELECT |
| codex 6 static array of icon names shared by threads | 5 | `thread_local` |
| (negative control) the four new probe rows on the build before these fixes | - | all 4 FAIL, `probe/result_negative_control.txt` |
| codex 7 column widths drift with three scalings | 4 | the stored width is remembered (`SalDpiKnownBase`, saltests with a control) |

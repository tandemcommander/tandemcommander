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
| the first version of the probe on the build before (negative control) | 9 FAIL |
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
- A panel of a plug-in's file system (FTP) lists again when the scaling changes; when that fails or is cancelled
  its icons stay the simple ones until the next refresh. A quick rename in progress is closed. Thumbnails keep
  their size in pixels.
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
| N2 open quick rename kept the deleted font | 2 | `OnPanelFontReplaced`; in practice the new layout closes the edit (as any resize of the panel does), see review 2 |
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

### Review 2 (independent agent) - no MUST, 1 SHOULD (3), 8 NOTE (1-3); `codex` on the fixes of review 1 - 5 findings

The agent's own probe (six view modes, archive and plug-in panels, quick search, minimized, 24 changes without a
leak, viewer in text / wrap / hex) passed on this build; 15 of its icon rows fail on the build before the fixes.

| Finding | Severity | Done |
|---|---|---|
| R2-1 the progress bar kept the dialog's former font | 3 | `WM_SETFONT` taken |
| R2-2 quick rename is closed, not re-fonted | 2 | recorded above and in Limits |
| R2-3 plug-in file system: refresh failed = simple icons | 3 | Limits |
| R2-4 a second change inside `RebuildForDpi` | 2 | widths scaled once, from the scaling they are for |
| R2-5 / codex 1 icons retired for one rebuild only | 6 | kept until a rebuild that finds no user menu open; also for a colour change |
| R2-6 `ToolBar` used after the control was destroyed | 2 | checked |
| R2-7 strip painted outside its own scaling | 2 | only `HIcon` items use the thread's size there, the strip has none: no change |
| R2-8 Find's status bar text after a change | 2 | a person's check (Windows may scale it) |
| R2-9 windows without a probe row | 1 | a person's check |
| codex 2 Find opening the user menu between the test and the reload | 6 | the icons are replaced inside the reader's critical section |
| codex 3 a wide column stored at a high base scaling cut to 2000 px | 4 | the limit is 2000 px at 100 % |
| codex 4 button strip too low when scaled down from 150 % | 3 | the strip grows |
| codex 5 viewer scrolled beyond the longest line after a change | 3 | limited again |

The row VIEW SELECT failed once with 54612 pixels while these fixes were checked. Cause found: the caption, which
Windows paints active or inactive (measured apart: the client area differs by 0 pixels in six changes, in both
themes). The row now compares the client area and reports the caption on its own; on the build before the fixes
it still fails with every pixel of the selection.

### Review 3 (independent agent, the fixes of review 2) - no MUST, 1 SHOULD (3), 5 NOTE (1-2)

Its own run of the probe: 23 PASS, 0 FAIL. The findings come from reading, none was reproduced. All are of severity
3 or less: not fixed, recorded in the Inbox item `small-leftovers-of-review-536`; the reviews end here.

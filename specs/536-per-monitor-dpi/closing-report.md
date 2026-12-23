# Closing report - 536-per-monitor-dpi

Backlog item: per-monitor-dpi-awareness - Per-monitor DPI awareness (blurry UI on RDS and mixed-DPI setups)
Outcome: closed

## What changed

- The main window with its panels, bars and menus, the core's dialogs, Find and the internal viewer are per-monitor aware (v2) and lay
  themselves out again when the scaling changes: another monitor, a change in Settings, a reconnected remote session.
- Icons, fonts and sizes exist once per scaling (`src/saldpi.h/.cpp`, `src/common/saldpiscale.h`).
- The process default stays system aware, so windows plug-ins open on their own threads behave as before. No change of the plug-in
  interface, the registry, the network or the installer.
- `architecture/11` and `13` describe the new state.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **The program was blurry on a monitor with another display scaling** (feature 536): moving Tandem Commander to a monitor with another
  scaling, changing the scaling in Settings or reconnecting a Remote Desktop session from another computer made Windows stretch the whole
  window. The main window, dialogs, Find and the internal viewer now redraw themselves sharp for the new scaling. Windows some plug-ins
  open on their own (File Comparator, PictView and others) keep the right size but may still be blurry there.

## Measurements

`probe/dpi536_probe.ps1`; the change is driven by sending `WM_DPICHANGED` on a machine with one 96-DPI monitor.

| | Before | After |
|---|---|---|
| probe, Default theme | 2 PASS, 11 FAIL | 23 PASS, 0 FAIL |
| probe, Dark theme | - | 23 PASS, 0 FAIL |
| the four rows added after review 1, on the build before those fixes | 4 FAIL | 4 PASS |
| place of every child window at 100 % | 60 lines | identical |

## Checks

Encoding guard TOTAL: 0; Debug x64 build succeeded; saltests 776733 checks, 0 failed; 424 viewers probe 7 PASS, 0 FAIL.

## Not reached

- Real monitors with different scaling and Remote Desktop were not driven (see *Owed to a person*).
- The *first step* of the item, a sentence in the administrator guide, is replaced by the implementation; the guide does not exist yet
  (`administrator-guide-deployment-policies-security`), `architecture/13-enterprise-readiness.md` says what it should contain.
- Remaining limits: `fix-log.md`, *Limits*.

## Reviews

Three independent rounds: 1 MUST (panel icons lost after a change, fixed), then none, then none. Two extra static readings by `codex`
(12 findings: fixed or recorded as limits). `agy` was at its quota.

## Owed to a person

Four lines in `manual-checks-owed-before-the-next-release`: change in Settings, two monitors, plug-ins, Remote Desktop.

## Findings fixed on the way (severity 5 or less)

- The 424 probe counted old crash reports as new.

## New Inbox items

- `small-leftovers-of-review-536` - Small leftovers of the third review of feature 536 (display scaling)
- `plug-in-windows-blurry-on-another-scaling` - Plug-in windows on their own threads are blurry on a monitor with another scaling

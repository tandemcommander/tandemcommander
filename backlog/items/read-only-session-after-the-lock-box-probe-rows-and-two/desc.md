---
title: Read-only session after the lock box: probe rows and two small polish steps
type: improvement
status: open
severity: 3
area: enterprise
source: review:473
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Read-only session after the lock box: probe rows and two small polish steps

## Problem

Since feature 473 a session that read the settings without the configuration lock (the user chose
*Cancel* in the lock box while another copy of the same user held it) is read-only: it never saves
the settings and says so once. Review 5 of 473 left three small points:

1. Four gates of the read-only session have no row of the feature's probe: `DeleteOldConfigurations`
   returning at once, the critical-shutdown backup skipped, a removed plug-in's settings key kept,
   and *Options > Import settings* refusing. The import refusal was driven only by rows the reviewer
   wrote for itself; the other three were checked by reading the code.
2. At a critical shutdown (`WM_QUERYENDSESSION` with `ENDSESSION_CRITICAL`) a read-only session still
   enters the lock before deciding to do nothing; if the other copy still holds it, the 20 s lock box
   can appear while Windows ends the program after about 5 s. Not a regression - the code before 473
   waited there without a bound.
3. The import wizard refuses in a read-only session only at *Apply*, after the user went through
   every page.

## Evidence

Review 5 in `specs/473-user-namespace-mutexes/fix-log.md` (section *Review*, findings S1, N1, N3).
At commit d322c108: `src/mainwnd2.cpp` `CMainWindow::DeleteOldConfigurations` (early return),
`src/mainwnd3.cpp` `WM_QUERYENDSESSION` critical branch (`LoadSaveToRegistryMutex.Enter()` before the
`cfgOK` test), `src/plugins1.cpp` plug-in key deletion (`canDelPluginRegKey`), `src/cfgimport.cpp`
`CCfgImpRun::Apply` (refusal with `IDS_CFGREADONLY`), `src/cfgimpdlg.cpp` `CfgImpRunWizard` (the
other-instance check at its start). Probe `specs/473-user-namespace-mutexes/probe/mutexsquat_probe.ps1`
(rows TIMEOUT / SAVEDROP show how to make a session read-only: hold
`TandemCommander\TandemCommanderLoadSaveRegistry` in the user namespace, answer Cancel). The reviewer's
import rows used the Debug seam `TC_CFGIMPORT_AUTORUN` (IMPCTL normal session: applied; IMPRO
read-only: `NOT APPLIED: <IDS_CFGREADONLY>`); the control row leaves a `before-import-*.reg` file in
the user's settings-backup folder that the probe must remove.

## Expected

- The probe of 473 has rows for the import refusal (with a normal-session control) and, where a probe
  can reach them, for the other gates; the rest recorded as checked by reading.
- A read-only session tests the flag before it enters the lock at a critical shutdown (no wait, no box).
- The import wizard tells a read-only session at its start that the import is not possible, next to
  the other-instance check, instead of after the last page.

## Log

- 2026-12-13 — created (source review:473)
- 2026-12-13 — moved to Next

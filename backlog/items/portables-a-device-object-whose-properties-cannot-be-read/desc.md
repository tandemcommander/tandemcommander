---
title: Portables: a device object whose properties cannot be read hangs the program
type: bug
status: in-progress
severity: 7
area: panels-ui
source: measure:433
who: agent
created: 2026-11-30
updated: 2026-11-30
verified: 2026-11-30 371826ed
effort: S
feature: 434
related: []
depends-on: []
reason: -
---

# Portables: a device object whose properties cannot be read hangs the program

## Problem

When the Portable Devices plug-in lists a device folder and the device cannot describe one object in it
(`IPortableDeviceProperties::GetValues` fails for that object - a transient device error, a phone that
locks its storage while the folder is open), the whole program hangs: the main window stops responding
and has to be killed. The panel never shows the folder or an error.

## Evidence

- Measured in feature 433 (branch `433-portables-file-ops`) with the simulated device of the Debug build:
  `specs/433-portables-file-ops/probe/wpd433_probe.ps1 -Portable -Only LIST-FAIL` (a device folder holding
  `~failprops.txt`, whose properties the simulated device refuses) - `LIST-FAIL END FAIL: WM_NULL False`,
  the process was ended by the probe (`specs/433-portables-file-ops/probe/result_diag.txt`).
- Cause (by reading): `CWpdBaseContentEnumerator::MoveNext` (`src/plugins/portables/wpdfscontentlevel.cpp`)
  ends the listing with the failure, so `CFxPluginFSInterface::ListCurrentPath` (`src/plugins/portables/fxfs.cpp`)
  returns FALSE. The core (`CFilesWindow::ChangeAndListPathOnFS`, `src/fileswn2.cpp` after the
  `ListCurrentPath` call: "path isn't o.k.; we'll try shortening it in the next cycle pass") then asks
  `GetCurrentPath` and calls `ChangePath` again with that same path, expecting the plug-in to shorten a path
  it could not list (spl_fs.h, `ChangePath`: "shortens the path ... when the path cannot be listed
  (ListCurrentPath returns FALSE for it)"). `CFxPluginFSInterface::ChangePath` builds the enumerators again,
  succeeds for the same path, and the loop never ends.
- Upstream code (Open Salamander's Portables framework); reached more often since feature 433, whose
  operations refresh the device panel after every copy, move, delete and rename.

## Expected

A device folder that cannot be listed whole is not shown as if it were, and the program never hangs: the
framework remembers the path whose listing failed and its next `ChangePath` for it shortens the path (as
the contract asks), with the device's error shown once. A probe row (`LIST-FAIL` of feature 433's probe,
run by default) passes: the program stays responsive.

## Notes

Severity 7: a hang (the program must be killed) in an unusual scenario. Not fixed inside feature 433 by
stop-rules rule 11 (severity 6 or more is its own feature). The simulated device of the Debug build
(`TC_WPD_FAKE_DEVICE`, `src/plugins/portables/wpdfake.cpp`) reproduces it with a `~failprops*` name.

## Log

- 2026-11-30 — created (source measure:433)
- 2026-11-30 — moved to Inbox
- 2026-11-30 — moved to Next position 1
- 2026-11-30 — verified at 371826ed: reproduced at 371826ed: wpd433_probe -Portable -Only LIST-FAIL on the Debug portable build, END row WM_NULL False (hang)
- 2026-11-30 — run started, feature 434

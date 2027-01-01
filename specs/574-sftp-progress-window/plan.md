# Implementation Plan: SFTP - a window with the progress of a transfer

**Branch**: `574-sftp-progress-window` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)

## Summary

Copy and Move of the SFTP plug-in run in a worker thread; the main thread shows one window with the progress of the file and of the whole, the speed, the time left and the number of the file.
Numbers come from a header of pure rules. What the transfer does with the files does not change.

**Maintainer decisions followed**: percent of the file and the whole, speed, time left and number of files; only the window, no transfers in the background, no queue, one file at a time; done directly after 573.

Why a worker, and neither of the two ways the item names: [research.md](research.md) R1.

## Technical Context

**Language/Version**: C++20, WinAPI
**Primary Dependencies**: none new
**Storage**: nothing stored
**Testing**: `saltests` (counting), the hostile suite and the harness of the plug-in, a probe of the program (`sftp574_probe.ps1`), the probe of 573, the fit of all texts
**Target Platform**: Windows 11 x64
**Performance Goals**: at most 10 % slower than before (SC-005)
**Constraints**: cancel within 1.5 s; the plug-in interface does not change; no user data at risk
**Scale/Scope**: about 700 new lines, `operats.cpp` changed in the places that show a box or know a number of bytes

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - nothing vendored |
| II Backward compatibility | PASS - no stored data, the same files and messages |
| III Incremental modernization | PASS |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | PASS - words and look of the program's own Copy window |

Re-checked after the design: PASS.

## Structure

- `src/common/salxferprogress.h` (new), `src/saltests/xfer574_tests.inc` (new), `saltests.cpp`
- `src/plugins/sftp/transfer.h/.cpp` (new) - the worker, the window, the boxes of the worker; `vcxproj`
- `src/plugins/sftp/operats.cpp` - boxes through one function, the tree of the download, the count of the upload, the numbers
- `src/plugins/sftp/session.h/.cpp`, `sshlink.h/.cpp` - the thread that owns the session, the confirmed writes
- `src/plugins/sftp/listing.h/.cpp` - a panel item knows whether its size is known
- `src/plugins/sftp/lang/` - the dialog and its texts; `translations/*/sftp.*`, `tools/translate/runtime_texts.tsv`
- `specs/574-sftp-progress-window/probe/`; the press of *Cancel* in the probe of 573
- `CHANGELOG.md`, `specs/FEATURE-HISTORY.md`

## Order of work

1. Counting with its tests.
2. Worker, boxes and window; the session with one thread.
3. Numbers of download and upload; tree and count.
4. Texts and translations; the fit.
5. Probe, old probe, speed before and after; consultants; review.

Checks: [quickstart.md](quickstart.md). No contract and no data model: no interface and no stored data.

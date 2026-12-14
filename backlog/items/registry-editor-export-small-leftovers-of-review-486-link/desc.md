---
title: Registry Editor Export: small leftovers of review 486 (link folder, error text, probe)
type: bug
status: open
severity: 1
area: data-safety
source: review:486
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Registry Editor Export: small leftovers of review 486 (link folder, error text, probe)

## Problem

Feature 486 made the Registry Editor's Export write into a temporary file next to the target and
replace the target only when the export is complete. Its third review found only small points
(severity 1-3), left here by the maintainer's rule for low-severity review rounds:

1. `PRIVACY.md` ("in the folder you export to") and the help page `using_export.htm` ("in the same
   folder") do not say that for a target that is a file symbolic link the temporary file is made in
   the folder of the file the link leads to.
2. A target name that is an existing folder still shows "Target file name is already used for a
   directory." through `Error()`, which appends whatever the last system error was - the stale text
   486 removed from the export messages.
3. The probe does not read the path shown in the overwrite question (only the static label "Name:"
   is captured), so "the question shows the full path" (review 2 of 486) is checked only by reading.
4. Between closing the reserved temporary file and `reg.exe /y` writing it by name, a third party
   with delete rights in that folder and the right to create symbolic links could swap the name -
   the same pattern as feature 105; no privilege boundary is crossed in the normal setup.

## Evidence

Review 3 of feature 486 at commit fbabe410 (record: `specs/486-regedt-export-safe-replace/fix-log.md`,
section *Review 3*):

- 1: `PRIVACY.md`, *Temporary files*, the Registry Editor paragraph;
  `src/plugins/regedt/help/hh/regedt/using_export.htm`, *Replacing an existing file*;
  `src/plugins/regedt/export.cpp`, `ExportKey` (`SalReplaceTargetOfLinkW`).
- 2: `src/plugins/regedt/export.cpp`, `ExportKey`: `Error(IDS_FILENAMEISDIR)` (pre-existing).
- 3: `specs/486-regedt-export-safe-replace/probe/regexport486_probe.ps1`, `FileState` / `Serve-Export`
  record `WinDesc` of the question, whose name control is not read.
- 4: `src/plugins/regedt/export.cpp`, `ExportKey`: `CloseHandle(hTmp)` before `RunExportTool`.

## Expected

1. Both texts name the link case (the folder of the file the link leads to).
2. `ErrorL(ERROR_SUCCESS, IDS_FILENAMEISDIR)` - no unrelated system text.
3. A probe row reads the question's file name and expects the full path (e.g. `dot.reg` for a typed
   `dot.reg.`, backslashes for a typed `C:/.../x.reg`).
4. Decide whether the reserve-then-write window matters (e.g. keep the reserved handle open without
   delete sharing is not possible while reg.exe writes by name); otherwise record it as accepted.

## Notes

- Not a regression of 486: points 2 and 4 existed in other forms before; points 1 and 3 are
  documentation and test coverage.

## Log

- 2026-12-14 — created (source review:486)
- 2026-12-14 — moved to Next

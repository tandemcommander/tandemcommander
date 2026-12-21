---
title: The compiler refuses code-page Windows file calls in the plug-ins
type: tech-debt
status: in-progress
severity: 5
area: encoding
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: 2026-12-21 4fb089cbe
effort: L
feature: 521
related: [plugin-encoding-scan-strict-in-build]
depends-on: []
reason: -
---

# The compiler refuses code-page Windows file calls in the plug-ins

## Problem

The plug-ins receive names in UTF-8 as well and have the same trap as the core: a plain Windows file call
compiles and fails only with accented, Chinese or long names.

## Evidence

A rough text count at f48b4167 over the 21 shipped plug-ins finds 74 such calls: shared plug-in code 24,
Renamer 10, FTP 8, Registry Editor 7, ZIP 7, PictView 5, Checksum 3, Undelete 3, File Comparator 2,
Portables 2, DB Viewer, Folders and PE Viewer 1 each. The count includes fallbacks and harmless calls;
they are not sorted, and the compiler was not used.

## Expected

Shipped plug-ins, the shell extension and the helper programs are compiled with the same ban as the core,
with marked exceptions. Places that pass a user's path are converted. A plug-in that is off is reported,
not failed.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Reuse the header of the core item through the property sheets of the plug-ins. Compile and sort first;
then one plug-in after another. Plug-ins that are built as Unicode need nothing. Keep plug-ins of other
authors unaffected: the header is not part of the public plug-in SDK.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — dependency forbid-code-page-windows-file-calls-in-the-core done in feature 520
- 2026-12-21 — verified at 4fb089cbe: at 4fb089cbe no plug-in includes salnocpcalls.h and check_cp_calls scans the core only; a text scan finds about 280 listed-function calls in the 21 shipped plug-ins (e.g. checksum misc.cpp CreateFileA fallback)
- 2026-12-21 — run started, feature 521

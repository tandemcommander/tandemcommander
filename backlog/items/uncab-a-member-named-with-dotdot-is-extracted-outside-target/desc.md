---
title: UnCAB: a member named with .. is extracted outside the target folder
type: bug
status: in-progress
severity: 8
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 1f4c7f56
effort: M
feature: 479
related: [uncab-a-cabinet-whose-entry-name-is-refused-fails-without]
depends-on: []
reason: -
---

# UnCAB: a member named with .. is extracted outside the target folder

## Problem

UnCAB only decodes the stored name (`CabNameToU8`) and appends it to the target with
`SalPathAppend`; a cabinet member named with `..` components is written outside the chosen folder
on *Unpack* (or F5 of a folder holding such entries), and `a.txt:s` creates an NTFS stream inside
the target. The next-cabinet name from the header is appended to the cabinet's folder unchecked,
so `..` makes the plug-in open a file elsewhere as the next volume (read only).

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-002

Verified at 1c165131 by reading:
- `src/plugins/uncab/uncab.cpp:215` `CabNameToU8` (decoding only); `:1786` `fdintCOPY_FILE` ->
  `:1152` `UnpackFile`, `:1185` `SalPathAppend(TargetDir, fileName + RootLen)`, `:1229`
  `SafeFileCreate`.
- `src/salamdr3.cpp:26` `SalPathAppend` strips one leading backslash and checks nothing else.
- Next cabinet: `uncab.cpp:1732`, `:1837-1845`, `:414-436`, `:527-538`.
- Drive and UNC names fail as invalid paths; only relative `..` escapes.

## Expected

Member names are cleaned by `SalArcCleanItemPath` at listing (`ListFile`) and again in
`UnpackFile`; NextCAB / NextDISK are accepted only as a plain file name (no separator, no `:`, no
`..`), otherwise the volume is refused with a message. A probe with crafted cabinets passes, with
a negative control on the old build.

## Notes

Severity 8 by the security mapping (shipped, default, extracting an untrusted file); .cab is less
common than .zip, so 7 is arguable. The NextCAB part alone would be 2-3.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 1f4c7f56: reproduced at 1f4c7f56: probe cab479 9 FAIL - ..\..\esc.txt written 2 folders above the target by Alt+F9 and F5, a.txt:s wrote a stream, CON / t.txt. created; ..\evil.cab next name not read (Open fails, error 123) but shown as a confusing error
- 2026-12-14 — run started, feature 479

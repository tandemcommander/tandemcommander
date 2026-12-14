---
title: ZIP: a member named with .. is extracted outside the target folder
type: bug
status: in-progress
severity: 8
area: archives
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 1a968776
effort: M
feature: 481
related: []
depends-on: []
reason: -
---

# ZIP: a member named with .. is extracted outside the target folder

## Problem

The ZIP plug-in cleans member names with its own `CZipCommon::ProcessName`, which keeps `..`
components (and trailing dots and device names). Unpacking a crafted .zip - the whole archive
(Alt+F9, context menu *Unpack*) or a folder whose entries are `x/../../f` - joins the name to the
target folder, and the core's path canonicalization resolves the dots, so a file is created or
overwritten outside the chosen folder (for example in a Startup folder when the depth is guessed).
Feature 087's rule (`SalArcCleanItemPath`) is used by 7-Zip and UnISO, not by ZIP.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-001

Verified at 1c165131 by reading (the analyses were made at c2e33e6a; no change of these sites since):
- `src/plugins/zip/common.cpp:1660-1787` `CZipCommon::ProcessName` - strips leading separators,
  turns control characters and `*?<>|":` into `_`, keeps `..`.
- `src/plugins/zip/extract.cpp:208` `UnpackWholeArchive` -> `:407` `MatchFilesToMask` (every
  name) -> `:1942` `ExtractFiles` (the temporary-folder step is commented out, `:1986-1991`) ->
  `:1415` `ExtractSingleFile` (join at `:1469-1479`, `:1530` `CheckAndCreateDirectory`,
  `:1781` `SafeCreateCFile`).
- `src/safefile.cpp:95` `SafeFileCreate` has no containment check; `src/common/salpath.cpp:203`
  `SalCanonicalizePathW` resolves `..` and refuses only above the drive root.
- Absolute, drive, UNC, `\\?\` and alternate-stream forms are already neutralised (`:` becomes
  `_`); only relative `..` escapes. F3 (`UnpackOneFile`, `extract.cpp:171-181`) uses only the last
  component and is safe.

## Expected

Every member name is made safe by `SalArcCleanItemPath` where the listing reads it and again where
`ExtractSingleFile` joins it to the target (the security boundary, as in 087); nothing is ever
written outside the target folder. A probe with crafted members (`..\`, `../`, trailing dot, `CON`)
passes on the new build and fails on the old `zip.spl` (negative control).

## Notes

Severity 8: a write outside the target folder from an untrusted file, shipped, default settings.
`ProcessName` also feeds delete / add / update matching (`add.cpp:1443/1505`, `del.cpp:63`,
`common.cpp:2159`): cleaning changes a member's identity there, and two stored names may clean to
one - reuse 087's collision handling (`specs/087-7zip-2603-rar/contracts/item-names.md`). Not
measured end to end yet: the run builds the crafted archive first.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 1a968776: reproduced at 1a968776: probe zip481 Alt+F9 and panel Copy of a crafted zip wrote a/escape1-3.txt two levels above the target
- 2026-12-14 — run started, feature 481

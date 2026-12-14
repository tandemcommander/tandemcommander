---
title: TAR: a .gz stored name with .. is extracted outside the target folder
type: bug
status: in-progress
severity: 8
area: archives
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 89cbd960
effort: M
feature: 478
related: [a-gz-file-whose-stored-name-is-too-long-for-windows-refuse, tar-wtf8-names-read-in-code-page]
depends-on: []
reason: -
---

# TAR: a .gz stored name with .. is extracted outside the target folder

## Problem

For a .gz holding plain data the TAR plug-in uses the gzip header's stored original name; only `:`
is replaced, so a stored name with `..` components (with either separator), joined to the target in
`UnpackStream`, writes outside the chosen folder on *Unpack* (the `*.*` mask matches it) or on F5 of
the listed member. Tar and cpio member names go through `SalTarNormalizeNameU8`, which clamps `..`
but keeps `:` (NTFS streams inside the target), trailing dots and spaces, and device names.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-017 (part 3, ADS and trailing dots) - the `..` escape through the gzip stored
name was found next to it while verifying this analysis; neither report names it.

Verified at 1c165131 by reading:
- `src/plugins/tar/gzip/gunzip.cpp:1095-1127` - only `:` becomes `_` ("FIXME: Remove all invalid
  characters"); `fileio.cpp:163` `SetOldName`.
- `src/plugins/tar/untar.cpp:3133` `GetStreamHeader` (length check only); `:3205` `UnpackStream`,
  join at `:3247-3250`, then `SafeFileCreate`; `:678` `UnpackWholeArchive` -> `:756`
  `DoUnpackArchive`; `names.cpp:95` `IsNamePresent` -> `AgreeMask`.
- `src/common/saltarlink.h:47` `SalTarNormalizeNameU8`; `untar.cpp:2345`, `:1060-1105`
  `WriteOutData`.
- F3 is safe: the core passes a cleaned name (`src/fileswn5.cpp:884-888`).

## Expected

The gzip stored name is reduced to its last component and made safe (`SalArcCleanItemName`), or
ignored in favour of the archive's own name as `gzip -d` does; every tar / cpio path component goes
through `SalArcCleanItemName` after normalization (listing and extraction). A probe with crafted
.gz names and tar members with `:`, a trailing dot and `CON`; negative control on the old build.

## Notes

The `..` escape is the severity 8; the `:` / trailing-dot part alone would be 3 (it stays inside the
target). The probe should confirm that `AgreeMask("*.*")` matches across a separator (by reading it
does). The decision of the related too-long-name item may pick "use the archive's name", which
fixes both.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 89cbd960: reproduced at 89cbd960 by probe name478: gz stored name ..\..\x lands 2 levels above target (Unpack and F5); tar/cpio a:b writes an NTFS stream, t. / CON kept
- 2026-12-14 — run started, feature 478

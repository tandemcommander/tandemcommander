---
title: PictView Exif highlights: crafted Canon maker notes can give two entries one number
type: bug
status: open
severity: 2
area: pictview
source: review:485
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

# PictView Exif highlights: crafted Canon maker notes can give two entries one number

## Problem

PictView's Exif window lets the user highlight entries; the highlights are stored by a number per
entry. Since feature 485 (libexif 0.6.26) the numbers of Canon maker-note values come from
`SalExifNoteNumber` (`src/common/salexifnoteid.h`), which follows a value's position inside a run
of entries with the same tag. In Canon maker notes that no camera of the 91 sample photos writes,
but a crafted file can hold, the numbering is not exact:

- the same Canon tag stored as two entries in a row: the position keeps counting into the second
  entry, while libexif 0.6.20 restarted it at 0 for every entry - later counter numbers can then
  differ from the ones 0.6.20 gave (a highlight stored before 485 may mark another entry);
- the same tag again later, not right after its first entries: the position restarts, so a value
  only 0.6.26 lists can get the same number as the value at that position in the first run -
  highlighting one highlights both;
- a Canon entry 0.6.20 counted but 0.6.26 drops (an invalid format, rejected by the new loader)
  followed by an array of the same tag could shift the later counter numbers.

Only the highlight marking is affected (no crash, no data written).

## Evidence

At commit 5ce8a769 (branch `485-pictview-libexif-update`): `src/common/salexifnoteid.h`
`SalExifNoteNumber` (the `RunStart` / `PrevTag` logic, position = index - RunStart). Found by the
reviews of feature 485 (`specs/485-pictview-libexif-update/fix-log.md`, *Review*, review 1 NOTE 2
and NOTE 3, review 2 NOTE 2). The listing comparison over the 91 real photos
(`specs/485-pictview-libexif-update/probe/result_listings.txt`) shows none of these cases: the
one dropped Canon entry (`28-hex_value.jpg`, Focal Length) is not followed by an array of its tag.

## Expected

Every Canon maker-note value gets the number libexif 0.6.20 gave it (for a value 0.6.20 listed)
or a number no other value of the same block has (for a value only 0.6.26 lists), also for a tag
stored in several entries.

## Approach

Number by the Canon entry and the value index inside it instead of by runs of equal tags: EXIF.DLL
(`src/plugins/pictview/exif/exif.c`, `EnumExifData`) can read the entry index and the value count
from `ExifMnoteDataCanon` (`entries`, `mnote_canon_entry_count_values`) and pass both to the
rule; the new-only number can include the entry index. Add the crafted cases to `TestExifNoteId485`
in `src/saltests/saltests.cpp`.

## Notes

Severity 2: crafted files only, and the effect is a wrong or shared highlight mark in the Exif
window. Not verified with a crafted file in the GUI.

## Log

- 2026-12-14 — created (source review:485)
- 2026-12-14 — moved to Next

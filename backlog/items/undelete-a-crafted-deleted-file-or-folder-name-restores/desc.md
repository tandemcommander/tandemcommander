---
title: Undelete: a crafted deleted file or folder name restores outside the target folder
type: bug
status: in-progress
severity: 6
area: other-plugins
source: review:491
who: agent
created: 2026-12-15
updated: 2026-12-16
verified: 2026-12-16 75d2f4c2
effort: S
feature: 506
related: []
depends-on: []
reason: -
---

# Undelete: a crafted deleted file or folder name restores outside the target folder

## Problem

Undelete restores (Copy / Move out of its panel) a deleted file or folder under the name read from the
volume or image. That name is not checked for path separators: a crafted image whose deleted file is
named `..\..\x.txt` (or `a/../../../x.txt`) is written outside the folder the user chose, two folders up.
NTFS, FAT and exFAT long names are equally exposed; folder names take the same route. F3 is safe: the
core's disk-cache check of feature 477 refuses such a name.

## Evidence

Found by the independent review of feature 491 (review 1, S1), measured at 05c958e4 on branch
491-undelete-stream-names with that feature's probe on a generator variant that renames the file:
- a deleted file named `..\..\tc491rev_fnbs.txt` restored with Copy into `<case>\x\out` was written to
  `%TEMP%\tc491_un\c_fnbs\tc491rev_fnbs.txt`; `a/../../../tc491rev_fnfs.txt` did the same;
- F3 of the same file: refused by the core with "Unable to put file to temporary directory." (477).
- Route at 15c9864d: `src/plugins/undelete/fs2.cpp` `CFileList::AddFile` - `item->Name =
  DupStr(di->FileName->FNName)` unchecked; `CopyFileList` -> `CopyFile` / `CopyDir` -> `AppendPath` ->
  `SalamanderGeneral->SalPathAppend(buffer, name, MAX_PATH)`.
- Undelete is on in `plugins.cfg`; opening an image needs no elevation.

## Expected

A deleted file or folder whose name read from the volume is not one name (empty, `\`, `/`, `:`, only
dots and spaces - `SalCacheTmpNameIsOneComponentU8` of `src/common/salcachename.h`) is never joined to
the target as it is: it is refused with a Skip / Skip all / Cancel box (or offered the existing damaged-
name dialog to rename it), on restore of files and of folders. saltests for the decision; a probe image
with such names (feature 491's `make_images491.py` writes NTFS records).

## Decisions

- Stability and security come first; no regression is acceptable: test the fix explicitly and in detail - every case of Expected measured before and after the fix, the regression probes of the whole area (every earlier feature's probe that touches the changed code), negative controls, and an independent review that re-runs the measurements and looks for regressions; each result recorded in the fix-log - the maintainer's request (2026-12-15)

## Notes

Distinct from feature 491, which decided the names of a file's NTFS streams (`"<file>:<stream>"`); this
is the file's or folder's own name. Not verified for FAT / exFAT images (same `AddFile` route).

## Log

- 2026-12-15 — created (source review:491)
- 2026-12-15 — moved to Next position 4
- 2026-12-16 — added to Decisions
- 2026-12-16 — verified at 75d2f4c2: reproduced at 75d2f4c2: new probe undel506 on NTFS, FAT12 LFN and exFAT images - files and folders named ..\..\x, a/../../x and nested .. restored outside the target (51 FAIL rows)
- 2026-12-16 — run started, feature 506

---
title: The real long-path limit is lower than 32,766 units and attribute checks misread it
type: bug
status: new
severity: 3
area: long-paths
source: measure:529
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# The real long-path limit is lower than 32,766 units and attribute checks misread it

## Problem

The shared length rule (`src/common/salpathfits.h`, feature 518: `SAL_PATHFIT_EXTENDED`, used by
`SalPathJoinFitsU8` / `SalPathNameRoomU8` of 529) accepts a path of up to 32,766 UTF-16 units less
the long form's prefix (32,762 for `C:\...`). Windows refuses less: the limit is 32,767 units of
the NT form `\Device\HarddiskVolumeN\...`, so for `C:` on `HarddiskVolume3` a path may have at most
32,746 units, and fewer on a volume with a longer device name. A path in that band (16+ units) is
judged "fits" by the program and then refused by Windows with error 206 ("The filename or
extension is too long") - nothing is cut or lost, but the program's own refusal and the automatic
renames that size a name to the room do not see it coming (the FTP client's automatic rename of a
name that does not fit sized it to 61 units where 45 would have fitted, and failed).

Second finding: in that band (measured: 32,751..32,766 units counted with `\\?\`) `GetFileAttributesW`
answers **0** and leaves the last error untouched (`GetFileAttributesExW` even returns TRUE), not
`INVALID_FILE_ATTRIBUTES`; from 32,767 units it answers `INVALID_FILE_ATTRIBUTES` with error 3. Every
check of the form `GetFileAttributes(p) != INVALID_FILE_ATTRIBUTES` - the core's
`SalGetFileAttributes` included - reads such a path as "it exists". In the FTP client the first
create attempt of `DoCreateFile` / `DoCreateDir` (`src/plugins/ftp/operats5.cpp`) then asks the user
whether to overwrite or resume a file that does not exist (the overwrite fails with 206 - nothing is
lost, the question is false). Feature 529 stopped the automatic rename's endless loop on it by never
taking error 206 of the create for a taken name (`operats5.cpp`, both rename loops).

## Evidence

- Measured at 21a670947 + the 529 branch (Windows 11, `C:` = `\Device\HarddiskVolume3`), native
  `CreateFileW` with the `\\?\` prefix in a folder of 32,600 units under `%TEMP%`: paths of
  32,720..32,746 units created, 32,747..32,767 refused with 206. Review 2 of 529 (counted with the
  `\\?\` prefix, parent of 32,580 units): `GetFileAttributesW` 0xFFFFFFFF / error 2 up to 32,750,
  **0x0 with the last error unchanged** (set to 5 before, still 5 after) for 32,751..32,766,
  0xFFFFFFFF / error 3 from 32,767. Numbers in `specs/529-ftp-local-long-paths/fix-log.md`, sections
  *Review 1 follow-up* and *Review 2*.
- The FTP probe row EDGE-OVER of 529 with "If Cannot Create File" = automatic rename: the disk
  thread spun in `DoCreateFile` -> `SalGetFileAttributes` (stacks taken with `cdb -pv`), the program
  did not end; fixed in 529 by `operats5.cpp` never taking error 206 for a taken name (a first
  attempt to fix `SalGetFileAttributes` by testing the last error was a no-op - the call leaves it
  untouched - and was reverted).
- Direct `GetFileAttributesW(...) != INVALID_FILE_ATTRIBUTES` checks remain, e.g.
  `src/common/salsafereplace.h` (~136), `src/plugins/shared/splfiledlg.h` (~327),
  `src/common/salfolderpick.h` (~197), `src/common/salshelllink.h` (~311) - not verified whether a
  path past the real limit can reach them.

## Expected

The program's length rule matches what Windows accepts on the path's volume (or keeps a margin
that covers the longest device name), so a refusal is the program's own message before anything
starts; every existence check treats an answer of 0 from `GetFileAttributesW` as "not there" (an existing
object always has at least `FILE_ATTRIBUTE_NORMAL`), starting with the core's `SalGetFileAttributes`;
the FTP client's first create attempt never asks about overwriting a file that is not there.

## Notes

- Changing `SAL_PATHFIT_EXTENDED` touches every caller of feature 518's rule (Recycle Bin, copy,
  FTP, Batch Rename); a margin (for example 32,767 - 64) is simpler than asking the volume's
  device name (`QueryDosDeviceW`), but refuses paths Windows would take on short device names.
- No data loss found: the system refuses, nothing is cut.

## Log

- 2026-12-22 — created (source measure:529)

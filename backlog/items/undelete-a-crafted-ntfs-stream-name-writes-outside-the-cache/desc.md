---
title: Undelete: a crafted NTFS stream name writes outside the cache or the restore target
type: bug
status: in-progress
severity: 6
area: other-plugins
source: review:477
who: agent
created: 2026-12-14
updated: 2026-12-15
verified: 2026-12-15 8ce80b3f
effort: S
feature: 491
related: []
depends-on: []
reason: -
---

# Undelete: a crafted NTFS stream name writes outside the cache or the restore target

## Problem

Undelete copies a deleted file's named NTFS streams by appending `':' + stream->DSName` to the
target path (the disk-cache copy on F3, the restore target on Copy). The stream name is read from
the MFT unchanged. On a crafted NTFS volume or image, a stream named `\..\..\Startup\x.bat` makes
the path `...\name.txt:\..\..\Startup\x.bat`, which Windows normalizes to a file two folders up:
F3 writes outside the cache, a restore writes outside the chosen target folder. The core's
disk-cache check of feature 477 sees only the base name and cannot catch it.

## Evidence

Found by the independent review of feature 477 (review 1, S1). At 96b9be0c:
- `src/plugins/undelete/fs2.cpp:929-938` (in the copy routine near `CopyFile`): `*pathend = ':'`,
  then `lstrcpyn(pathend + 1, stream->DSName, 3 * MAX_PATH)`, after `AllocFileNameInCache` /
  `AppendPath` (`fs2.cpp:857`, `:1161`) built the base path.
- `src/plugins/undelete/library/ntfs.h:397-411`: `DSName` = the stream name read from the
  attribute, unchecked.
- Windows behaviour measured by the reviewer:
  `[IO.File]::WriteAllText("$env:TEMP\rev477\a\b\f.txt:\..\..\esc.txt", 'x')` created
  `...\rev477\a\esc.txt`; `GetFullPath('C:\T\SAL1.tmp\name.txt:\..\..\x.txt')` = `C:\T\x.txt`.
- Undelete is on in `plugins.cfg`; an image needs no elevation (see the related item).

## Expected

A stream name that holds `\`, `/` or `:` (or is empty after the colon) is never appended: the
stream is skipped with a message (or the file is refused), on F3 and on restore. A pure check
(reuse or mirror `SalCacheTmpNameIsOneComponentU8` of `src/common/salcachename.h` for the stream
part) with saltests; a test image with such a stream if one can be built.

## Notes

Not driven: no crafted NTFS image was built; the path behaviour was measured with a plain file
path only. Distinct from the related item, which is about bounds checks of the on-disk structures.

## Log

- 2026-12-14 — created (source review:477)
- 2026-12-14 — moved to Next
- 2026-12-15 — related item undelete-trusts-on-disk-ntfs-fat-and-exfat-structures done in feature 489
- 2026-12-15 — verified at 8ce80b3f: reproduced at 8ce80b3f: probe undel491 on NTFS images, F3 wrote TEMP\tc491_esc_bs.txt, Copy wrote target\..\tc491_esc_bs.txt (also /), 13 FAIL rows
- 2026-12-15 — run started, feature 491

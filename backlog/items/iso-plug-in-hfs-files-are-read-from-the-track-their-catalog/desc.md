---
title: ISO plug-in: HFS+ files are read from the track their catalog record index names
type: bug
status: in-progress
severity: 6
area: archives
source: review:500
who: agent
created: 2026-12-15
updated: 2026-12-16
verified: 2026-12-16 0ff74b6a
effort: ?
feature: 505
related: []
depends-on: []
reason: -
---

# ISO plug-in: HFS+ files are read from the track their catalog record index names

## Problem

`CISOImage::UnpackFile` picks the track - and with it the file system that extracts the file - by
`GetTrackFromExtent(fp->Extent)`, as if `CFilePos::Extent` were a disc sector. For an HFS+ file the HFS+
reader stores the file's catalog record index there (`CHFS::ListRecord`, `filePos->Extent`). In an image
with more than one track (a mixed-mode or enhanced CD with an HFS+ part, a multi-session image), the index
can name another track than the one the HFS+ part was listed from: the file is then handed to another
track's file system (an audio track, another session's ISO 9660 part) or that track does not open - the
file fails to extract, or, in the worst case, another reader writes something else under its name and the
unpack counts it as extracted.

## Evidence

At 43669080 (branch 500-uniso-hfs-hard-links): `src/plugins/uniso/isoimage.cpp` `CISOImage::UnpackFile`
(`BYTE track = GetTrackFromExtent(fp->Extent);` then `Tracks[track]->FileSystem`); `src/plugins/uniso/hfs.cpp`
`CHFS::ListRecord` (`filePos->Extent = recordIndex; // # of record in catalog file`). Feature 336's history
entry already notes "HFS+ / UDF `CFilePos::Extent` is not a disc address (only ISO 9660 ...)". Found by
review 2 of feature 500 (`specs/500-uniso-hfs-hard-links/fix-log.md`, *Review*, NOTE N4); feature 500
changes only which index a hard link carries (its iNode file's). Not measured: no image with an HFS+ part
on a track other than the first, or with more catalog records than the next track's start sector, was
tried.

## Expected

An HFS+ (and, if it shares the trait, UDF) file is extracted by the file system of the track it was
listed from, whatever its `Extent` holds; a file whose track cannot be told is refused (counts as not
extracted), never handed to another track's reader.

## Decisions

- Stability and security come first; no regression is acceptable: test the fix explicitly and in detail - every case of Expected measured before and after the fix, the regression probes of the whole area (every earlier feature's probe that touches the changed code), negative controls, and an independent review that re-runs the measurements and looks for regressions; each result recorded in the fix-log - the maintainer's request (2026-12-15)

## Notes

- Measure first: build a mixed-mode image (data track with an HFS+ part, then audio tracks) or a
  multi-session image whose HFS+ catalog has more records than the second track's start sector, and
  unpack an HFS+ file; check UDF's `Extent` the same way.
- Severity 6 because it is not measured; if another reader can write wrong content that counts as
  extracted, it is a narrow data-loss case (7-8).

## Log

- 2026-12-15 — created (source review:500)
- 2026-12-15 — moved to Next position 3
- 2026-12-16 — added to Decisions
- 2026-12-16 — verified at 0ff74b6a: reproduced at 0ff74b6a: iso505_probe 8 FAIL - HFS+ files of a later session written with another session data, mixed-mode files not extracted
- 2026-12-16 — run started, feature 505

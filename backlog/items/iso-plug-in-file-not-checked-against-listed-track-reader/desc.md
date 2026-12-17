---
title: ISO plug-in: an extracted file is not checked against its listed track reader kind
type: tech-debt
status: new
severity: 2
area: archives
source: review:505
who: agent
created: 2026-12-16
updated: 2026-12-17
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# ISO plug-in: an extracted file is not checked against its listed track reader kind

## Problem

Feature 505 reads a non-ISO 9660 file (HFS+, UDF, Xbox) by the track it was listed from
(`CFilePos::ListedTrack`) and refuses an ISO 9660 record whose sector lies in a track whose reader
does not take disc addresses. Review 2 of 505 left three hardening notes (none reachable with a
well-formed image, each severity 1-3):

1. **No kind check against the listed track** (review 2, NOTE 4): the rule assumes the track table
   is the same at listing and at extraction. An `.img` whose `.ccd` sidecar is added or removed
   between the two (`img.cpp` `processCCDFile`) can change it; then `ListedTrack` may name a track
   of another reader kind, and a plain `CISO9660` track does not check `fp->Type` - it would read an
   HFS+ catalog record index as a sector. Not a regression (the old sector rule had the same
   dependence). Hardening: refuse a non-ISO 9660 file whose listed track has no reader of its kind.
2. **Theoretical Xbox refusal** (NOTE 3): an ISO 9660 record of another session pointing into an
   `fsXbox` track that starts at sector 0 would have been read right before 505 (`CXDVDFS` reads
   `block = fp->Extent` raw, `xdvdfs.cpp`); 505 refuses it. No real disc has that layout.
3. **Wording** (NOTE 5): the refusal shows "Unknown track type." - a poor description of "this file
   points into a track that cannot read it"; for `fsAPFS` the earlier "unsupported APFS" box is no
   longer shown for such a file. One box per refused file, ignoring silent mode, is the plug-in's
   existing pattern.

## Evidence

- `specs/505-uniso-hfs-listed-track/fix-log.md`, section *Review*, review 2 (NOTEs 3, 4, 5).
- `src/plugins/uniso/isoimage.cpp` (feature 505), `CISOImage::UnpackFile`: `SalIsoReadTrack(...)`
  then the S1 check `SalIsoTrackTakesDiscAddress(IsoReaderKind(Tracks[track]->FSType))` - applied
  only to ISO 9660 records; a non-ISO file goes to `Tracks[ListedTrack]->FileSystem` unchecked.
- `src/common/salisotrack.h`: `SalIsoReadTrack`, `SalIsoTrackTakesDiscAddress`.

## Expected

A non-ISO 9660 file whose listed track's reader is not of its kind (an HFS+ record on a track
without an HFS+ reader, a UDF file on one without a UDF reader, an Xbox file on a non-Xbox track) is
refused (not written, counted as not extracted), as an ISO 9660 record pointing into the wrong track
is; optionally a clearer message than "Unknown track type." (a new UI string: the two-stage `.slt`
refresh). Every probe of `specs/505-uniso-hfs-listed-track/probe/regress505.ps1` unchanged.

## Notes

- Severity 2: none of the cases is reachable with a well-formed image whose track table does not
  change between listing and extraction.

## Log

- 2026-12-16 — created (source review:505)
- 2026-12-17 — related item iso-plug-in-earlier-session-hfs-lost-without-session-folders done in feature 509

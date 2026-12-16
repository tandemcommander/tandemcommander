---
title: ISO plug-in: an earlier session HFS+ part is lost when session folders are off
type: bug
status: in-progress
severity: 7
area: archives
source: review:505
who: agent
created: 2026-12-16
updated: 2026-12-16
verified: 2026-12-16 e983772a
effort: S
feature: 509
related: []
depends-on: []
reason: -
---

# ISO plug-in: an earlier session HFS+ part is lost when session folders are off

## Problem

With the ISO plug-in's option "Show Session As Directory" off (registry value
`Show Session As Directory` = 0 under `Plugins Configuration\UnISO`; the default is on), a disc
image of more than one session lists only its last data track. That is by design for ISO 9660:
a later session's directory carries the earlier sessions' files. It is not so for an HFS+ part
(or a UDF part) of an earlier session: no later session refers to it, so its files are neither
listed nor extracted - and the listing is not marked incomplete, so Unpack with "Delete archive
after unpacking" extracts the last session's files and **deletes the image**, with the earlier
session's HFS+ files only in it. Narrow (a non-default option, a multi-session image whose
earlier session has an HFS+ or UDF part), but the user's data is lost. Pre-existing; found by
review 1 of feature 505 (finding S2).

## Evidence

- `src/plugins/uniso/isoimage.cpp` at 1a0d3333, `CISOImage::ListTracks`, the `else` branch of
  `if (Options.SessionAsDirectory && Session.Count > 1)`: `OpenTrack(LastTrack)` +
  `ListDirectory(path, -1, ...)`, then every other track is marked
  `leftOut = Session.Count <= 1 && Tracks[track]->FSType != fsData` - in an image of more than one
  session every other track is `SAL_ISO_TRACK_NOT_TRIED` (does not mark the listing), the
  comment says "by design: its directory holds the earlier sessions' files" (feature 334).
- Feature 505's probe `specs/505-uniso-hfs-listed-track/probe/iso505_probe.ps1`, row R-FLAT:
  `ms2.nrg` (session 1 = ISO 9660 + HFS+ hybrid TC505A, session 2 = hybrid TC505B) with the option
  off - only `ISO (TC505B)` and `HFS (TC505B)` are extracted and the image is DELETED (the row
  expects that, as the behaviour of HEAD; session 1's `HFS (TC505A)` tree - 703 files - is gone).
- `specs/505-uniso-hfs-listed-track/fix-log.md`, section *Review*, review 1, S2.

## Expected

With session folders off, a whole unpack of a multi-session image whose earlier session holds a
file system part the last session's directory cannot carry (HFS+, UDF, APFS, Xbox - anything but
ISO 9660) marks the listing incomplete: the image is kept (the Unpack reports it as not all
extracted), as feature 334 does for the other left-out tracks. ISO 9660-only earlier sessions
keep today's behaviour (image deleted when everything listed was extracted).

## Approach

In the flat branch, mark an earlier track `SAL_ISO_TRACK_LEFT_OUT` when its `FSType` has a
non-ISO 9660 part (a pure rule in `src/common/salisotrack.h` with `saltests` checks, as
`SalIsoTrackMarksListing`); or list those parts (as session-folder mode does) under their own
folders. A probe row as 505's R-FLAT, expecting the image KEPT; the regression probes of the
area (`specs/505-uniso-hfs-listed-track/probe/regress505.ps1`).

## Notes

- Severity 7: data loss in a narrow scenario (a non-default option).
- Listing the earlier parts instead changes what the flat view shows - a behaviour change the
  plan should weigh against keeping the image.

## Log

- 2026-12-16 — created (source review:505)
- 2026-12-16 — related item iso-plug-in-hfs-files-are-read-from-the-track-their-catalog done in feature 505
- 2026-12-16 — moved to Next position 3
- 2026-12-16 — verified at e983772a: reproduced at e983772a: iso505_probe R-FLAT (ms2.nrg, Show Session As Directory 0) extracts 704 files of session 2 only, image deleted, session 1 HFS+ tree lost
- 2026-12-16 — run started, feature 509

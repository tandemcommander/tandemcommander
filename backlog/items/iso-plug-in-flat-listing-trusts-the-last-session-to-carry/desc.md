---
title: ISO plug-in: flat listing trusts the last session to carry earlier ISO 9660 sessions
type: decision
status: new
severity: 5
area: archives
source: measure:509
who: person
created: 2026-12-16
updated: 2026-12-16
verified: -
effort: ?
feature: -
related: []
depends-on: []
reason: -
---

# ISO plug-in: flat listing trusts the last session to carry earlier ISO 9660 sessions

## Problem

With the ISO plug-in's "Show Session As Directory" off (non-default), a multi-session image lists only its
last data track. Feature 334 takes an earlier ISO 9660-only session as carried by the last session's ISO
9660 directory (a burner that imports the previous session repeats its records), and feature 509 kept that
for ISO 9660-only tracks (its item's *Expected*). When the last session did **not** import the earlier one
(written as a new volume; a crafted image; or a last track with no ISO 9660 part, e.g. UDF only), the
earlier session's files are in no listing, the listing is not marked incomplete, and Unpack with "Delete
archive after unpacking" deletes the image with those files in it. Feature 509 marks only earlier tracks
with a UDF / HFS+ / APFS / Xbox part.

## Evidence

- `src/common/salisotrack.h` `SalIsoFlatTrackOutcome` (feature 509): `parts == SAL_ISO_PARTS_ISO9660` with
  more than one session -> `SAL_ISO_TRACK_NOT_TRIED` (not marked); used by `CISOImage::ListTracks`
  (`src/plugins/uniso/isoimage.cpp`, the flat branch).
- `specs/509-uniso-flat-earlier-hfs/probe/iso509_probe.ps1`, row R-FLATQ: `ms.nrg` (session 1 = plain ISO
  9660 TC505Q with `q.bin`, session 2 = hybrid TC505B that does not import session 1) with the option off
  extracts the 704 files of session 2 and DELETES the image - `q.bin` (6 MB) is lost. The row expects
  that (unchanged behaviour, the control of 509). Row R-FLATS likewise for a UDF + ISO 9660 last session.
- `specs/509-uniso-flat-earlier-hfs/spec.md`, *Clarifications* (Q3).

## Expected

The maintainer decides whether the flat listing should check that the last session really carries an
earlier ISO 9660 session (and mark the listing incomplete when it does not), accepting the cost below - or
keep feature 334's assumption.

## Notes

- Found while measuring feature 509 (its controls R-FLATQ / R-FLATS); narrow - a non-default option and a
  disc whose last session does not import the earlier one.

## Question

With session folders off, should an earlier ISO 9660-only session whose files the last session's directory
does not refer to keep the image after a whole Unpack (the listing marked incomplete)?

## Options

- **A - check coverage**: after the flat listing, mark the listing when no listed ISO 9660 file or folder
  of the last session lies in an earlier ISO 9660 track's sectors (as feature 336's `MarkUncoveredStreams`
  does for Form 2 streams). Keeps the image of a non-importing disc; but a disc whose later session
  deliberately dropped all of an earlier session's files (multi-session "delete") would also keep its
  image and report "not all extracted", and a partly carried session (some files dropped) is not told from
  a carried one.
- **B - always mark earlier ISO 9660 sessions in flat mode**: simplest, fails closed; every multi-session
  image unpacked whole with session folders off keeps its image and reports "not all extracted", even a
  normal importing disc.
- **C - keep 334's assumption** (today): nothing changes; a non-importing image loses its earlier
  session's files on Unpack with delete in the non-default flat view.

## Recommendation

A: it keeps the user's data in the case that loses it today and changes nothing for a normal importing
disc; the dropped-files case only keeps an image (no data lost).

## Log

- 2026-12-16 — created (source measure:509)

---
title: ISO plug-in: a damaged NRG CUEX track order is read without a mark
type: bug
status: new
severity: 3
area: archives
source: review:502
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: [iso-plug-in-an-nrg-daox-chunk-applies-track-entries-read]
depends-on: []
reason: -
---

# ISO plug-in: a damaged NRG CUEX track order is read without a mark

## Problem

Since feature 502 the ISO plug-in reads an NRG (Nero) CUEX chunk as Nero's 8-byte index records, one
track per track number from its index 1 record. Two damaged orders are read without marking the listing
incomplete: a track number that has records but no index 1 record gives no track (the DAOX chunk's
entry for it then names a track the table does not have and is skipped silently, so the track is never
listed), and a track number that repeats after another one (1, 2, 1) makes a third track. A whole unpack
with "Delete archive after unpacking" could then delete such an image although one of its tracks was
never listed. Only damaged or crafted images; the 16-byte pairing before 502 went equally wrong on them.

## Evidence

- `src/common/salnrgcdtext.h` `SalNrgCuexDecode` (feature 502, branch `502-nrg-cuex-index-records`): a
  record makes a track only for index 0x01; only an adjacent repeat of the last track number is folded.
- `src/plugins/uniso/nrg.cpp` `readDAOX`: an entry whose track number is past the table
  (`SalNrgDaoTrackInRange`) is skipped with `continue`, no mark.
- Review 1 of feature 502, NOTEs 1 and 2 (`specs/502-nrg-cuex-index-records/fix-log.md`, section *Review*).

## Expected

A CUEX chunk whose track numbers are not each given exactly one index 1 record in order (a track without
index 1, a track number seen again after another) is treated as damaged: no track from it, the listing
marked incomplete (as feature 501's skipped chunks), so a whole unpack keeps the image; well-formed
chunks read as in 502.

## Notes

- Related: `iso-plug-in-an-nrg-daox-chunk-applies-track-entries-read` (another DAOX-side damage case).
- A `saltests` case and a crafted image per order are enough; `nrg502_probe.ps1` / `img502.py` can carry
  the images.

## Log

- 2026-12-15 — created (source review:502)

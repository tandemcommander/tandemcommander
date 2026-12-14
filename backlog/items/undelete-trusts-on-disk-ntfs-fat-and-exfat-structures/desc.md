---
title: Undelete trusts on-disk NTFS, FAT and exFAT structures of an image or volume
type: bug
status: in-progress
severity: 7
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 a46564b5
effort: L
feature: 489
related: [iso-plug-in-a-fuzzing-pass-over-the-hfs-iso-9660-joliet-and]
depends-on: []
reason: -
---

# Undelete trusts on-disk NTFS, FAT and exFAT structures of an image or volume

## Problem

Undelete's snapshot parsers index arrays and copy memory with values read from the disk without
bounds checks. An NTFS extension record's base-record number indexes the MFT array unchecked and a
pointer is written there; attribute offsets and lengths are not checked against the record (a
length of 0 loops forever, length minus data-runs offset wraps to about 4 GB and is copied); the FAT
array is sized from the FAT size but indexed by clusters valid for the cluster count (marks are
OR-ed and added past its end); an exFAT cluster-chain cycle hangs. A crafted disk image (or a
crafted USB stick scanned while the program runs elevated) corrupts the heap or hangs the program.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-005

Verified at 1c165131 by reading:
- `src/plugins/undelete/library/ntfs.h` `CMFTSnapshot::ParseRecord` - `:245` (UpdateOffset),
  `:266-281` (BaseRecord indexes `MFT[]`, a pointer is stored), `:299-484` (attribute walk; `:428`
  RunsSize; `:466` resident `memcpy` of AttrLength; `:483-484` the only offset check, after the
  add).
- `fat.h:249-253` (FAT array size) vs `:760-763` `IsValidCluster`; writes past the array at
  `:1252` and `:1677`, reads at `:455` and `:841`; `volume.h:355-359` (data-sector underflow, no
  FAT-size versus cluster-count check).
- `exfat.h:765-780` `GetClusterChainLen` (no cycle limit), `:805` allocation.
- Reach: the Connect dialog's image box is pre-filled with the focused file
  (`dialogs.cpp:442-453`) and `RootPathFromFull` treats any existing file as an image
  (`fs2.cpp:109-118`); an image needs no elevation, raw volumes need admin.
- Not a defect: `dataruns.h` `CRunsWalker::GetNextRun` does check the runs against RunsSize
  (~`:285-300`), contrary to the analysis.

## Expected

Every index, offset and length read from the disk is checked before use (base record below the MFT
item count; attribute, name and data-runs offsets and lengths inside the record; length at least
16; the update-sequence array inside the record; FAT entries covering the cluster count + 2, or
the volume is refused; total sectors at least the overhead; exFAT chain length capped at the
cluster count). A bad structure skips the record or refuses the volume with the existing
damaged-volume message. Pure checks in a header with saltests; a mutation pass over small NTFS,
FAT and exFAT images.

## Notes

Severity 7 rather than 8: a memory write, but only after the deliberate "open a disk image in
Undelete" action (or an elevated scan of a crafted stick). The `GetRunValueSigned` shift by more
than 8 bytes is undefined behaviour only (a garbage cluster number) - tidy it in the same item.
Measuring first: a crafted .img with a huge base-record number should crash today.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at a46564b5: reproduced at a46564b5: crafted NTFS images crash (base record, parent ref, USA offset, empty MFT) or hang (attr length 0) the Debug build; probe undel489
- 2026-12-14 — run started, feature 489

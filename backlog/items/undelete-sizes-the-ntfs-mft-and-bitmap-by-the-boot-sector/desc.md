---
title: Undelete sizes the NTFS MFT and bitmap by the boot sector, not the image
type: bug
status: new
severity: 3
area: other-plugins
source: review:489
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Undelete sizes the NTFS MFT and bitmap by the boot sector, not the image

## Problem

Undelete's NTFS loader bounds the size of the $MFT and of the cluster bitmap by the volume size the
boot sector claims (`NumberOfSectors`), not by what the image file or volume really holds. A small
crafted image (1 MB) with a boot sector claiming terabytes and a $MFT data size to match makes the
plug-in allocate a pointer array or a bitmap of gigabytes: the result is a low-memory refusal or a
long zero fill before the listing, not memory corruption (feature 489 made every read and write
bounded; before it there was no bound at all).

## Evidence

- Review 1 of feature 489, NOTE N1 (`specs/489-undelete-disk-structures/fix-log.md`, *Review*).
- `src/plugins/undelete/library/ntfs.h` at the 489 branch: `CMFTSnapshot::Update` -
  `QWORD volumeBytes = this->Volume->NTFSBoot.NumberOfSectors * ...BytesPerSector` bounds
  `mft->Streams->DSSize`, and `MFTItems = DSSize / BytesPerMFTRecord` sizes the `MFT` array;
  `LoadClusterBitmap` - `bitmapBytes = min(stream->DSSize, (volumeClusters + 7) / 8)` with
  `volumeClusters` from the same sector count.
- `src/plugins/undelete/library/volume.h`: since review 2 of 489 `CVolume::ImageBytes` holds an
  image's real size (0 for a volume) and the exFAT directory loader stops at the image's end
  (`SalReadableClusters` in `src/common/salundeletedisk.h`); since review 5 `CVolume::MediaBytes`
  holds the image's size or a volume's length (`IOCTL_DISK_GET_LENGTH_INFO`) and bounds the FAT and
  exFAT directory read budget. The NTFS loader uses neither yet.

## Expected

The MFT array and the bitmap are never larger than what the image or volume really holds can
describe (e.g. the $MFT records the real bytes can contain), so a crafted boot sector cannot make
the plug-in allocate or fill gigabytes. A truncated image (a partial copy) that lists today keeps
listing what it holds - it is not refused because its boot sector claims more than the file has.

## Notes

- Severity 3: a crafted image only; the outcome is a refusal or a delay, no corruption or crash.
- The trap: capping by refusal would turn a truncated but useful image into an error; cap the
  allocation (records past the real end simply cannot be read), not the volume.

## Log

- 2026-12-15 — created (source review:489)

# Implementation Plan: Undelete checks every on-disk NTFS, FAT and exFAT value before using it

**Branch**: `489-undelete-disk-structures` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/489-undelete-disk-structures/spec.md`

## Summary

The Undelete plug-in's snapshot parsers (`src/plugins/undelete/library`) use values read from a
volume or a disk image as indexes, offsets and lengths without checking them; crafted images crash
or hang the program (measured at a46564b5, `fix-log.md`). A header-only rule set
`src/common/salundeletedisk.h` decides from the raw values whether a structure can be used:
boot-sector geometry of NTFS / FAT / exFAT, the MFT record's update-sequence array, base-record and
parent numbers, every attribute of a record, data-run field widths, cluster-chain length with cycle
detection (each cluster once, capped), exFAT directory sizes, and a bounded LZNT1 decompressor. The
plug-in applies it: `volume.h` refuses a bad boot sector with the existing "Unrecognized volume
type" box; `ntfs.h` refuses a bad $MFT with "the first record is damaged", skips a damaged record,
bounds `IsValidRef`, keeps one data kind per stream, reads whole records inside its buffer;
`dataruns.h` refuses fields over 8 bytes; `stream.h` decompresses with the bounded rules; `fat.h`
sizes the FAT array for every entry its loader writes and walks chains by the distinct length;
`exfat.h` reads FAT entries only inside the FAT, caps and de-cycles chains, checks contiguous
directories, keeps the second directory pass within the first pass's count, stops recursion at
200 levels; both bitmap loaders read at least one cluster per step and at most the bitmap the
volume needs.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (MSVC v143, `/std:c++latest`)
**Primary Dependencies**: none new; the plug-in already includes header-only rules of `src/common/` (`salfatname.h`, `salnumbername.h`)
**Storage**: N/A (read-only parsing of a volume / image)
**Testing**: `saltests` (`undel489_tests.inc`, pure rules); GUI probe `probe/undel489_probe.ps1` on the hidden desktop with 32 images from `probe/make_images489.py` (well-formed NTFS, FAT12 x2, FAT32, exFAT and 27 mutations)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (DLL `.spl`)
**Performance Goals**: checks are O(1) per value or O(attributes) per record; the chain walk (Brent's cycle detection) is O(chain length) with O(1) memory - at most ~3 FAT reads per cluster
**Constraints**: plug-in ABI unchanged; no new UI string (existing `IDS_ERRORVOLUMETYPE`, `IDS_MFTRECORDDAMAGED`, read errors); no `.slt` refresh; well-formed volumes read as before
**Scale/Scope**: 7 plug-in headers + 1 new common header + saltests + probe

## Constitution Check

- I Build reproducibility: no dependency, header-only rules - PASS.
- II Backward compatibility: well-formed images restore as before (probe base rows); the limits are the file systems' own - PASS.
- III Incremental modernization: checks at the sites, no restructuring of the parsers - PASS.
- IV Windows commitment: unchanged - PASS.
- V Plugin architecture preservation: no change to `spl_*.h` / `LAST_VERSION_OF_SALAMANDER` - PASS.
- VI UI consistency: existing message boxes only - PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/489-undelete-disk-structures/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/salundeletedisk.md
├── fix-log.md
├── probe/ (make_images489.py, undel489_probe.ps1, results)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salundeletedisk.h                  # new: the pure rules
src/saltests/undel489_tests.inc, saltests.cpp  # TestUndeleteDisk489
src/plugins/undelete/library/volume.h          # boot-sector checks (NTFS, FAT, exFAT)
src/plugins/undelete/library/ntfs.h            # Update, ParseRecord, IsValidRef, LoadClusterBitmap
src/plugins/undelete/library/dataruns.h        # run field widths
src/plugins/undelete/library/stream.h          # LZNT1 unit decompression
src/plugins/undelete/library/fat.h             # FAT array, chain walks
src/plugins/undelete/library/exfat.h           # GetFATItem, chains, directories, bitmap
```

**Structure Decision**: rules in `src/common/` (header-only, the plug-in cannot compile a `.cpp` of
`src/common`), consumers in the plug-in's library headers.

## Complexity Tracking

None.

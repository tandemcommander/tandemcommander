# Implementation Plan: ISO plug-in - HFS+ hard links extract with their data

**Branch**: `500-uniso-hfs-hard-links` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/500-uniso-hfs-hard-links/spec.md`

## Summary

The ISO plug-in's HFS+ reader (`src/plugins/uniso/hfs.cpp`, `CHFS::ListDirectory` / `ListRecord`) lists
a file hard link's record (type `hlnk`, creator `hfs+`, empty forks) as an empty file, and the iNode files
of the metadata folder "<4 x U+0000>HFS+ Private Data" at the HFS+ root. The fix:

1. Pure rules in `src/common/salhfscatalog.h` (FR-006, `saltests`): `SalHfsFileLinkKind` (a file record
   is a file hard link / a directory hard link / neither, and its link number), `SalHfsINodeName` (a
   catalog name `iNode<decimal n>`), `SalHfsIsPrivateDataFolder` (the metadata folder record, the same
   test feature 332's class uses), `CSalHfsINodeIndex` (link number -> catalog record index, the first
   record of a number wins).
2. `CHFS::ListDirectory`'s first pass (feature 349's folder collection) also finds the metadata folder;
   a second pass indexes its intact file records named `iNode<n>`. The metadata folder's ID goes into
   329's set of left-out folders, so everything inside it is skipped silently (FR-003).
3. `CHFS::ListRecord`: a file hard link is listed with its iNode record - size, date, read-only, and
   `CFilePos::Extent` = the iNode's record index, so `UnpackFile` (Unpack, Copy, View) extracts the
   iNode's data with 338 / 339 unchanged (FR-001, FR-002). A link without an intact iNode (or whose iNode
   is itself a link) and a directory hard link are not listed and mark the listing incomplete (FR-004,
   FR-005) - a whole unpack fails, the image is kept, no message (as 332).

Maintainer decisions followed: none (the item has no `## Decisions`). No UI string, no plug-in API, no
stored data, no network change.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new (WinAPI; the plug-in's own HFS+ reader)
**Storage**: N/A
**Testing**: `saltests` (pure rules), GUI probe `specs/500-uniso-hfs-hard-links/probe/iso500_probe.ps1`
on the hidden desktop; regression probes of 332, 339, 349
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (uniso)
**Performance Goals**: one extra pass over the catalog's records; iNode lookup by binary search
**Constraints**: header-only rule for the plug-in (`src/common/` header, as 332 / 339); no new UI text
**Scale/Scope**: one reader file, one header, one test block, one probe

## Constitution Check

- I Build reproducibility: no new dependency, nothing vendored. PASS
- II Backward compatibility: images without hard links list exactly as before (probe H-SEED, regression
  probes); the plug-in ABI is untouched. PASS
- III Incremental modernization: a local fix in the reader plus a tested header rule. PASS
- IV Windows commitment: unchanged. PASS
- V Plugin architecture preservation: no interface change. PASS
- VI UI consistency: no UI change. PASS

Data safety (`CLAUDE.md`): a link without its data never counts as extracted (fails closed: listing
incomplete, image kept).

## Project Structure

### Documentation (this feature)

```text
specs/500-uniso-hfs-hard-links/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── fix-log.md
└── probe/  mkimg500.sh, img500.py, iso500_probe.ps1, result_*.txt
```

### Source Code (repository root)

```text
src/common/salhfscatalog.h        # the pure rules (feature 500 block)
src/plugins/uniso/hfs.h           # CHFS members: metadata folder ID, iNode index
src/plugins/uniso/hfs.cpp         # ListDirectory passes, ListRecord link resolution
src/saltests/saltests.cpp         # TestHfsLinks500
```

**Structure Decision**: the existing plug-in and shared-header layout; no new files in `src/`.

## Complexity Tracking

None.

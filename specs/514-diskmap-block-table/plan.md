# Implementation Plan: Disk Map works with a folder of any number of files

**Branch**: `514-diskmap-block-table` | **Date**: 2026-12-20 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/514-diskmap-block-table/spec.md`

## Summary

`CRegionAllocator` (`Utils.CRegionAllocator.h`) holds the map's cushions and rows in 1 MB blocks; the
block pointers are in an array of 256 without a bound check. Measured at `add99271`: a map of
6,000,000 files ends the process with heap corruption `0xC0000374` (46 blocks per 1,000,000 files).
Failed memory requests of the scan and of the layout are not handled either (50 of 58 end the process).

1. **Block store**: take over Open Salamander's `a201fa3` - a growing vector of owned blocks, reuse
   after `FreeAll(FALSE)` kept, a failure is `std::bad_alloc` and leaves the store as it was.
2. **Layout**: `CDiskMap::PrepareView` catches it in one place: the unfinished map is dropped, the
   blocks are released, the selection is cleared, the window shows the message. A pixel buffer that
   could not be allocated ends the same way (it showed "File search cancelled...").
3. **Scan**: every request of `PopulateDir` and what it calls (the names, the file array, the log
   lines, the converted paths) throws `std::bad_alloc`; `PopulateThreadProc` catches it, marks the root;
   `OnDirPopulated` deletes the root and the window shows the message. The search handle and the item
   being added are owned by guards, so nothing leaks.
4. **Message**: `IDS_DISKMAP_NOMEMORY_TITLE` in the free slot 47 of the existing first string bundle,
   drawn where "File search cancelled..." is, with the existing Ctrl+R footer.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20, MSVC v143, plug-in `diskmap.spl`
**Primary Dependencies**: none new (`<memory>`, `<vector>`, `<new>`)
**Storage**: N/A
**Testing**: `saltests` (`TestDiskMapBlocks514`, the block store with 64-byte blocks); harness
`probe/diskmap_nomem_harness.cpp` (the plug-in's sources in a console program: 6 M files; every
allocation failed in turn); hidden-desktop probe on a portable copy (the map before/after, the message)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (plug-in)
**Performance Goals**: the layout of 1 M files not slower than before (within 10 %)
**Constraints**: ordinary maps pixel-identical; no message box (feature 143)
**Scale/Scope**: one plug-in, one new string

## Constitution Check

- I Build reproducibility: no build change - PASS.
- II Backward compatibility: no stored data, no interface change - PASS.
- III Incremental modernization: the upstream fix plus handling of its failure - PASS.
- IV Windows commitment - PASS.
- V Plugin architecture preservation: the plug-in interface untouched - PASS.
- VI UI consistency: one string, translated by the two-stage refresh - PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/514-diskmap-block-table/
├── spec.md, plan.md, research.md, quickstart.md, tasks.md, fix-log.md, closing-report.md
├── checklists/requirements.md
└── probe/   harness source, build_harness.cmd, GUI probe, results
```

### Source Code (repository root)

```text
src/plugins/diskmap/DiskMap/Utils.CRegionAllocator.h     # the block store
src/plugins/diskmap/DiskMap/TreeMap.CDiskMap.h           # PrepareView, OnDirPopulated, the mark
src/plugins/diskmap/DiskMap/TreeMap.TreeData.CTreeMap.h  # drop an unfinished layout
src/plugins/diskmap/DiskMap/TreeMap.FileData.*           # the scan
src/plugins/diskmap/DiskMap/Utils.CZString.h, System.CLogger.h  # names and log lines
src/plugins/diskmap/DiskMap/GUI.DiskMapView.h            # the message
src/plugins/diskmap/DiskMap/Resources/DiskMap.*          # the string
src/saltests/saltests.cpp                                # the rule test
translations/*/diskmap.slt, .origin                      # the refresh
```

**Structure Decision**: plug-in local change; no data model and no contracts (no interface changes).

## Complexity Tracking

None.

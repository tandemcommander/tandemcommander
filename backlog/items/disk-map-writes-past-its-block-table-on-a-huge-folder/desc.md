---
title: Disk Map writes past its block table when it scans a very large folder
type: bug
status: in-progress
severity: 7
area: other-plugins
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: 2026-12-20 add99271
effort: S
feature: 514
related: []
depends-on: []
reason: -
---

# Disk Map writes past its block table when it scans a very large folder

## Problem

Disk Map keeps the tree of scanned files in blocks of 1 MB and stores the block pointers in a fixed
array of 256. Nothing checks the bound. A scan that needs a 257th block writes past the array and
corrupts memory; the program can crash or stop responding.

## Evidence

By reading at f48b4167: `src/plugins/diskmap/DiskMap/Utils.CRegionAllocator.h`, `MAX_BLOCK_COUNT 256`,
`BYTE* _blocks[MAX_BLOCK_COUNT]`, and `Allocate`, which writes `_blocks[_blockCount]` and then
increments the count without a check. Used by `TreeMap.CDiskMap.h`. The plug-in is on in `plugins.cfg`.

Open Salamander fixed the same defect in commit `a201fa3` (2026-10-10, "[DiskMap] Remove region
allocator's 256-block limit"): the blocks are kept in a growing vector, and their reuse after
`FreeAll(FALSE)` is preserved. Its message describes memory corruption and an unresponsive program on
a large volume. Not reproduced here.

## Expected

The number of blocks is limited only by memory. A failed allocation ends the scan with a message and
corrupts nothing. Block reuse after `FreeAll(FALSE)` still works.

## Approach

Take over the upstream change (same licence, GPLv2) and keep its copyright. Test the allocator alone
with a small block size, so that the 257th block is reached in milliseconds; the test must fail on the
code before the fix. Check that every caller handles a NULL result.

## Notes

How many files fill 256 blocks was not measured.

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — moved to Next
- 2026-12-20 — verified at add99271: harness of the plug-in sources: a map of 6,000,000 files ends with heap corruption 0xC0000374 (46 blocks per 1,000,000 files); 47 of 55 failed scan allocations and all 3 of the map crash
- 2026-12-20 — run started, feature 514

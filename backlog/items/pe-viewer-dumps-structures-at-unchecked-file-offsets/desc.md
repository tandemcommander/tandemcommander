---
title: PE Viewer dumps structures at file offsets it never checks against the file size
type: bug
status: open
severity: 4
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# PE Viewer dumps structures at file offsets it never checks against the file size

## Problem

PE Viewer turns RVAs and raw pointers from the file into addresses without checking them against
the mapped size (a signed cast of the raw-data pointer, a resource walk that ignores the file size,
a debug-directory count taken from the byte size). A catch-all SEH handler per dumper turns faults
into an "EXCEPTION" line, so the program does not crash, but readable process memory outside the
file can be printed into the dump, and the debug loop can write output several times the file
size.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-019

Verified at 1c165131 by reading:
- `src/plugins/peviewer/pefile.cpp:104-152` `CPEFile::ImageDirectoryOffset` (`(int)PointerToRawData`),
  `:1005-1013` `CDebugDirectoryDumper::DumpCore` (count = Size), `~:1192-1205`
  `CNTDumperWithExceptionHandler::Dump` (`__except(EXCEPTION_EXECUTE_HANDLER)`), `:265-283`
  (`Machine` read outside any SEH, at most 1 byte past a page-aligned end).
- `dump_res.cpp:115-245` `DumpResDirectory` (recursion capped at level 2); `BinaryReader.h:157-172`
  `TryReadUntil` reads at the end pointer.

## Expected

One helper "range [offset, offset+length) inside the file" (64-bit, unsigned) is used for every
header, section, directory, resource and debug entry; the debug count is Size / entry size, capped
by what fits; `TryReadUntil` tests the pointer before reading; the SEH stays as a last net. A pure
helper with saltests.

## Notes

The mapping would give 7 for an out-of-bounds read, but the catch-all SEH removes the crash; what
is left is a disclosure of process memory to the same user in their own viewer plus a large dump -
hence 4. Measure: a PE whose resource directory points 1 MB before the mapping should print foreign
bytes today.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

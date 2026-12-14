---
title: DB Viewer reads past a DBF record when field lengths exceed the record size
type: bug
status: in-progress
severity: 7
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 36bfabfd
effort: S
feature: 482
related: []
depends-on: []
reason: -
---

# DB Viewer reads past a DBF record when field lengths exceed the record size

## Problem

The DBF header's field lengths are summed into each field's position in the record but never
compared with the header's record size; the viewer allocates exactly the record size and
`GetCellText` reads at the field position (up to 65,535 bytes for a character field, 4-8 bytes for
numeric and date types). A crafted .dbf viewed with F3 shows heap bytes beyond the record in the
grid or crashes the program.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-018

Verified at 1c165131 by reading:
- `src/plugins/dbviewer/dbflib/dbflib.cpp:213-264` (open: `pos += len`, no check), `:274` (the
  dBASE 7 variant); `:220/:274` header-length underflow gives a huge field count, then `calloc`
  fails (a refusal, not corruption).
- `src/plugins/dbviewer/parser.cpp:202` `malloc(recordSize)`; `CParserInterfaceDBF::GetCellText`
  `:580-760` reads `Record + posInRecord`.
- `cDBF::GetMemoField` (`dbflib.cpp:565-687`) has no caller; its dBASE III branch copies without
  the buffer bound (`:618`) and decrements the size pointer instead of the value (`:628`).
- Reach: `dbviewer=on`, viewer for `*.csv;*.dbf` (`dbviewer.cpp:596`).

## Expected

On open, a file is refused (invalid format) when any field's position + the bytes its type reads
exceed the record size, when the record size is 0, or when the header length is shorter than header
+ terminator; the field count is bounded by the header length. A pure rule with saltests.
`GetMemoField` removed, or fixed, in the same change.

## Notes

Severity 7: an out-of-bounds read or crash from an untrusted file, shipped, default F3.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 36bfabfd: reproduced at 36bfabfd: ASan harness over the plug-in dbflib.cpp + the GetCellText read widths, 7 crafted DBF files give heap-buffer-overflow
- 2026-12-14 — run started, feature 482

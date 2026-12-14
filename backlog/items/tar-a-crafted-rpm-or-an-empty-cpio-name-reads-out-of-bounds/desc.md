---
title: TAR: a crafted .rpm (F3) or an empty cpio name reads out of bounds
type: bug
status: in-progress
severity: 7
area: archives
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 5c88c416
effort: S
feature: 488
related: []
depends-on: []
reason: -
---

# TAR: a crafted .rpm (F3) or an empty cpio name reads out of bounds

## Problem

The RPM viewer (F3 on .rpm, registered by default) prints index entries at an offset and count
taken from the file without checking them against the section it read, and sizes its allocations
from the header without limits - heap bytes appear in the dump or the program crashes.
`ReadCpioName` accepts a name size of 0 and then reads `buffer[0xFFFFFFFF]` (a crash) before a
`strcpy` into a 0-byte block; it is reached by opening a crafted .cpio or .rpm in the panel.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-017 (parts 1 and 2), TC-SEC-056

Verified at 1c165131 by reading:
- `src/plugins/tar/rpm/rpmview.cpp:691` `RPMReadHeader` (`new TIndex[IndexCount]`,
  `new unsigned char[SectionSize]`, `long j = SectionSize`), `:848` `PrintIndexEntry` (no bounds;
  string types read until a NUL).
- `src/plugins/tar/untar.cpp:2563` `ReadCpioName` refuses only a size above 10000; callers `:2643`,
  `:2699`, `:2756`; `fileio.cpp:179` returns a non-NULL block for a 0-byte read.
- `tardll.cpp:297` `AddViewer("*.rpm")`.
- TC-SEC-056 (`uncompress.cpp`): `memset(PrefixTab, 0, 256)` clears 128 entries and `MaxBitsNumber`
  below 9 is not refused - all indices stay inside the 65536-entry tables and the decode stack is
  guarded, so only stale table bytes can reach the output; no memory-safety defect.

## Expected

The viewer checks offset + count x element size against the section size (strings: a NUL inside
the section), caps the index count and section size by the file size and reports a damaged header;
`ReadCpioName` refuses a size of 0 and copies with the known length. Fixtures for both. While
there: `memset` of the whole `PrefixTab` and refusing `MaxBitsNumber < 9` (severity 1).

## Notes

Severity 7: an out-of-bounds read or crash from an untrusted file in a default plug-in.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 5c88c416: probe at 5c88c416: F3 on crafted rpm crashes (access violation) or prints heap bytes, huge sizes hang; cpio name size 0 (newc, odc, binary, rpm payload) crashes on open
- 2026-12-14 — run started, feature 488

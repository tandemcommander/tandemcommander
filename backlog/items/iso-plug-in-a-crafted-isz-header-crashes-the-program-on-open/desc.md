---
title: ISO plug-in: a crafted ISZ header crashes the program on open
type: bug
status: in-progress
severity: 7
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 1b83c114
effort: S
feature: 484
related: []
depends-on: []
reason: -
---

# ISO plug-in: a crafted ISZ header crashes the program on open

## Problem

The ISZ reader takes the sector size, chunk-pointer width, chunk count and block size from the
header unchecked. A sector size of 0 is an integer divide by zero on open (a crash). An int
overflow of count x width allocates a small pointer table and then reads gigabytes past it (an
access violation). A width of 0 reads before the table. When the pointer-table allocation fails,
the block table is freed but its pointer is kept: the image is used after free and freed twice.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-07; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-016

Verified at 1c165131 by reading - `src/plugins/uniso/isz.cpp` `CISZFile::CISZFile`:
- `nBlocks = header.nblocks` (90, int); `size = nBlocks * header.ptr_len` (99, int overflow - e.g.
  width 255 x 16,843,010 blocks gives size 254 with a 674 MB block table); reads past `pChunks` at
  118-134; `block_size / sect_size` (137); `free(pBlocks)` without NULL (104) while `IsOK()` tests
  `pBlocks` (`BlockedFile.cpp:237`) and `~CBlockedFile` frees it again (229).
- `BlockedFile.cpp:46/52/119/125` allocate block sizes uncapped (allocation box only; inflate stays
  within its output).
- Detection by `IsZ!` at offset 0 (`isoimage.cpp:898-909`); .isz default (`uniso.cpp:428`,
  `:468-472`).

## Expected

The header is refused (the existing no-header message) unless the sector size is 512 or 2048 (or
greater than 0 and dividing the block size), the pointer width is 1-4, the block count is greater
than 0, the block size is within a plausibility cap, count x width computed in 64 bits lies inside
the file, and count x block size is consistent with the total sectors. Every failure path leaves
`pBlocks` NULL. Saltests for a header-only ISZ geometry check; probe rows (sector size 0, width 0,
overflowing count); valid ISZ images still open.

## Notes

Severity 7: a crash and an out-of-bounds read from an untrusted file in a default plug-in; the
use-after-free needs the pointer-table allocation to fail, i.e. the user answering Ignore in the
core's out-of-memory box. TC-SEC-016's "nBlocks == 0 writes pBlocks[-1]" is unreachable and its
"32-bit nBlocks * sizeof" is `size_t` on x64.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — related item iso-plug-in-a-crafted-dmg-writes-past-the-adc-decoder-buffer done in feature 475
- 2026-12-14 — verified at 1b83c114: reproduced at 1b83c114: hidden-desktop probe, ISZ with sector size 0 and with width 255 x 16843010 chunks crash the program (bug report); width 0/5, 0 chunks, inconsistent geometry not refused
- 2026-12-14 — run started, feature 484

---
title: ISO plug-in: a crafted DMG image writes past the ADC decoder's buffer
type: bug
status: in-progress
severity: 8
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 9639564f
effort: M
feature: 475
related: [iso-plug-in-a-fuzzing-pass-over-the-hfs-iso-9660-joliet-and]
depends-on: []
reason: -
---

# ISO plug-in: a crafted DMG image writes past the ADC decoder's buffer

## Problem

The DMG reader's ADC (Apple Data Compression) decoder trusts its token stream: literal runs and back
references are copied with no check of the input left, the output left or the history already
produced. A crafted image writes attacker-chosen bytes past the heap block sized from the block
table, reads up to 64 KiB before it (that memory ends up in the viewed or extracted file) and reads
past the input buffer. Opening the file is enough, and the DMG path is chosen by the `koly` footer,
not by the extension, so a file named .iso, .img or .bin reaches it too. The plist parser around it
has no NUL terminator (`strstr` runs off the heap block and can then zero bytes beyond it), and an
underflowing plist size becomes `malloc(0)` followed by a 4 GiB `ReadFile`.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-01; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-003

Verified at 1c165131 by reading (`dmg.cpp` unchanged since the upstream import):
- `src/plugins/uniso/dmg.cpp:307-395` `CDMGFile::CADCBlock::CADCBlock` - `malloc` at 317/323,
  loop at 342, `memcpy` at 347, `src = out - ofs` at 356/376, copies at 360/368/380/388.
- `dmg.cpp:141-165` `CDMGFile::CDMGFile` - `plistSize -= ofs` (149, also 145), `malloc(plistSize+1)`
  (151), `ReadFile((DWORD)plistSize)` (159), `plist[plistSize] = -1` (165); `strstr` and zeroing at
  175-248; `realloc` with a negative count at 256-261 (the core's out-of-memory box).
- `BlockedFile.cpp:370-372` `LoadBlock` (no check on the ADC block); `isoimage.cpp:875-895`
  `CISOImage::Open` (content detection); `uniso.cpp:428`, `:462-466` (.dmg is a default panel
  archiver and viewer extension).
- A crafted input (from the verification): file = [ADC stream at 0][XML plist][512-byte footer
  `koly`, plist offset at +32, size 0 at +40]; the plist's `blkx` data decodes to a `mish` record
  with one ADC entry (outSize one 512-byte sector, inSize 1290) and an end entry; the ADC stream is
  ten literal runs of 128 bytes. Opening the file decodes sector 0 and writes 768 chosen bytes past
  the 512-byte block; back-reference tokens multiply the output about 22 times the input.

## Expected

The decoder checks before each token that its bytes are in the input, that the offset is not
greater than the bytes produced and that the length fits the output left; a violation refuses the
block with the existing block-error message and leaves no half-filled cache entry; a block must
produce exactly its output size. The block table is validated before use (type, sizes capped by a
plausibility limit and the image's size, input range inside the file). The plist is NUL-terminated
and an offset or size that underflows or lies outside the file is refused before allocating.
Saltests for a header-only ADC decoder in `src/common`; probe rows with crafted DMGs; valid DMGs
(ADC, zlib, bzip2) still open.

## Notes

Severity 8: a heap write with attacker-chosen content, reachable by opening an untrusted file in a
default-on plug-in, in the main process. The plist `malloc(0)` + 4 GiB `ReadFile` path needs
measuring (the kernel probably refuses the range before copying); fix the arithmetic either way.
Large allocation failures show the core's Abort / Retry / Ignore box (allochan, feature 403), so
caps are also needed against denial of service. Consider sharing the block-table validation with
the ISZ item (`CBlockedFile`).

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 9639564f: reproduced at 9639564f: crafted DMG probe (hidden desktop, Debug) - ADC overflow HEAP CORRUPTION at dmg.cpp(317), plist past/mish short: memory box, others silent
- 2026-12-14 — run started, feature 475

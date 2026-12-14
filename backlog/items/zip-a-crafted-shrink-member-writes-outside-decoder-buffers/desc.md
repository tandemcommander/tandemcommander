---
title: ZIP: a crafted Shrink (method 1) member writes outside the decoder's buffers
type: bug
status: in-progress
severity: 8
area: archives
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 03259f55
effort: M
feature: 480
related: [establish-the-licence-of-the-info-zip-derived-reduce-decoder, sbom-and-vendored-cve-check-per-release]
depends-on: []
reason: -
---

# ZIP: a crafted Shrink (method 1) member writes outside the decoder's buffers

## Problem

The Unshrink (LZW) decoder is Info-ZIP 5.20's `unshrink.c` 1.21 (1995) without the later bounds
checks. A crafted method-1 member can raise the code size past 13 bits (negative codes,
`mask_bits[17]` read past its end), build a parent chain that the decode loop follows below the
stack area, or fill the dictionary so that the free-code search runs past `parent[HSIZE]` and the
64 KiB block and then writes `parent[freecode]` / `Value[freecode]` there - heap memory written out
of bounds when such a member is extracted, tested or viewed.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-004, TC-SEC-046 (Info-ZIP part)

Verified at 1c165131 by reading:
- `src/plugins/zip/unshrink.cpp` `Unshrink`: `++codesize` without a cap; `do { *newstr-- = ... }
  while (curcode != BOGUSCODE)` without a `newstr >= stack` check or an iteration limit;
  `while (parent[freecode] != FREE_CODE) ++freecode;` without `freecode < HSIZE`; `short` code
  and free-code variables.
- Layout parent 16K / Value 8K / stack 8K inside the 64 KiB `SlideWindow`
  (`extract.cpp:1966`); dispatched from `extract.cpp:918` `UnShrinkFile`.
- TC-SEC-046 names only the age of the other Info-ZIP decoders; spot checks of `unreduce.cpp`
  (6-bit `Slen` against `f_array[64]`) and `explode.cpp:368/505` (distances masked) found no defect.

## Expected

The decoder refuses a stream with a code size above 13, a code >= HSIZE, a chain longer than HSIZE
or a full dictionary (as Info-ZIP 6.0 does) and reports a data error; it never reads or writes
outside its tables. Crafted fixtures for each condition, plus valid PKZIP 1.x shrunk files that
still extract byte-identically.

## Notes

Severity 8: the user opens a common container (.zip) and the attacker chooses the method; 7 would
be arguable as a rare method. Exploitability not measured. While there: a short mutation pass over
explode / unreduce / inflate64. Replacing the Info-ZIP decoders would also settle the licence item.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 03259f55: still present at 03259f55: HEAD unshrink.cpp in a guard harness - self-linked orphan wrote 256 KiB below the window (AV), full dictionary searched forever / wrote 4 KiB before it, code size 16 accepted and read 32 KiB before it
- 2026-12-14 — run started, feature 480

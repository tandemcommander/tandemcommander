---
title: ZIP: a crafted Implode member makes the decoder read past its input buffer
type: bug
status: in-progress
severity: 7
area: archives
source: measure:480
who: agent
created: 2026-12-14
updated: 2026-12-15
verified: 2026-12-15 7ec78f9c
effort: S
feature: 490
related: []
depends-on: []
reason: -
---

# ZIP: a crafted Implode member makes the decoder read past its input buffer

## Problem

When the compressed data of an Implode (method 6) member ends before the decoder has produced
the uncompressed size the header claims, the ZIP plug-in's `Explode` does not stop: it keeps
reading "input" from the heap behind its 16 KiB input buffer until it has produced that many
bytes. The uncompressed size comes from the archive, so a crafted archive can make it read
arbitrary amounts of process memory: the program crashes with an access violation when the read
reaches unmapped memory, and until then heap contents are decoded into the file being
extracted. Deflate / Deflate64 read one byte past the buffer in the same situation when the data
ends exactly on a 16 KiB boundary (the byte is discarded; no crash seen). Found by the mutation
pass of feature 480 (task T010).

## Evidence

Measured at 03259f55 (the code is unchanged on branch 480-zip-unshrink-bounds):

- `src/plugins/zip/extract.cpp:491` `Refill()`: at the end of the compressed data
  (`BytesLeft == 0`, line 498) it sets `Input->Error = IDS_EOF` and returns without resetting
  `NextByte` / `BytesLeft`.
- `src/plugins/zip/inflate.h:147` `NextByte()` (the release `__forceinline` version; the debug
  one in `inflate.cpp:257` is the same): after `Refill` it does `BytesLeft--` (0 wraps to
  0xFFFFFFFF) and `*NextByte++` - from then on it reads forward without ever calling `Refill`
  again.
- `src/plugins/zip/explode.cpp:223` `NEEDBITS` returns only for an input error other than
  `IDS_EOF`; `explode_lit` / `explode_nolit` loop `while (s > 0)` (lines 320, 456) with `s` =
  the header's uncompressed size, so the over-read continues until that size is produced.
- Reachable: Unpack / Copy / view of a member with method 6 -> `extract.cpp:1819`
  `case CM_IMPLODED` -> `ExplodeFile` (826) -> `Explode` (853); plug-in `zip=on`.
- Harness: `specs/480-zip-unshrink-bounds/probe/mutate480/` compiles `explode.cpp`,
  `unreduce.cpp` and `inflate.cpp` verbatim with AddressSanitizer, the 16 KiB input buffer and
  the 64 KiB window as separate heap blocks, `Refill` as in `extract.cpp`. Result in
  `specs/480-zip-unshrink-bounds/probe/result_mutate.txt`: run 1 (as the plug-in) - Explode
  `heap-buffer-overflow READ of size 1 ... 0 bytes to the right of 16384-byte region` in
  `NextByte` from `explode_lit` / `explode_nolit`, in most cases whose data ends early; Unreduce
  and Inflate: no finding. Run 2 (zeros handed out after the end of the data): no finding in any
  of the three decoders. A Deflate stream cut to exactly 16384 bytes: ASan reports the same
  one-byte read from `inflate_codes` (`inflate.cpp:416`).

## Expected

At the end of the compressed data every decoder of the plug-in stops reading: `Refill` (or
`NextByte`) never lets a read go past the input buffer - for example `Refill` points `NextByte`
at a small zero-filled buffer when it reports `IDS_EOF`, and `Explode` treats `IDS_EOF` as
the end of the member (the data error the user already sees for damaged data, the partial file
deleted as for other data errors). A `saltests` check or the feature 480 harness shows the
over-read gone (ASan clean on run 1), and valid imploded members still extract byte-identically.

## Notes

- Severity 7: a crash (or heap contents written into the extracted file) in an unusual
  scenario - a crafted or truncated archive using the rare Implode method.
- `extract.cpp:1284` has a second `Refill`-like path that sets `IDS_EOF`; check it with the
  fix. The self-extractor stub (`src/plugins/zip/selfextr/`) and `zip2sfx` carry their own
  copies of the decoders - not checked by the harness.
- No valid Implode or Reduce streams were available to the harness (7-Zip cannot create them);
  the Explode cases are complete Shannon-Fano trees followed by random data.

## Log

- 2026-12-14 — created (source measure:480)
- 2026-12-14 — related item zip-a-crafted-shrink-member-writes-outside-decoder-buffers done in feature 480
- 2026-12-14 — moved to Next
- 2026-12-15 — verified at 7ec78f9c: still present at 7ec78f9c: 480 ASan harness rerun, explode 51 heap-buffer-overflow reads past the 16 KiB input buffer (NextByte from explode_lit/nolit); Refill, VerifyRefill, InflateBufferRefill leave NextByte at the end
- 2026-12-15 — run started, feature 490

# Research - 480-zip-unshrink-bounds

## R1 Which checks, and from where

- **Decision**: Info-ZIP 6.0's four refusals - code size above 13 after an escape 256,1; a chain longer than the
  stack (`newstr < stack`); a chain that meets a free node; no free code when a new one is needed - plus an
  explicit `code < 8192` check (unreachable once the code size is capped, kept as defence).
- **Rationale**: the item asks for 6.0's behaviour. 7-Zip's decoder (vendored, `ShrinkDecoder.cpp`) also
  refuses a chain through a free node and a stack overflow, so valid real-world files cannot depend on them.
- **Alternatives**: 7-Zip's lenient full-dictionary rule (stop adding codes) - rejected, the item names 6.0's
  refusal; libarchive - not vendored.

## R2 What stays as 5.20 did it

- **Decision**: the partial clear clears every leaf in 257..8191 (5.20 and 7-Zip; 6.0 stops at the last code
  used); an escape with a value other than 1 / 2 is ignored (5.20 and 6.0; 7-Zip refuses); any free code is a
  KwKwK reference (5.20, 6.0; 7-Zip only the next code); a trailing partial code is decoded when at least one
  byte was read for it, an escape at the end ends decoding.
- **Rationale**: FR-007 - the output of every valid stream stays the old decoder's; the cases above change
  nothing for valid streams but each alternative could reject or alter some.

## R3 Error reporting

- **Decision**: `SalUnshrink` returns `SAL_UNSHRINK_BAD_*` (several values, one per rule, for tests);
  the plug-in's `Unshrink` returns 3 for all of them and `UnShrinkFile` shows `IDS_ERRCOMPDATA` through
  `ProcessError(..., PE_NORETRY | DialogFlags, &SkipAllDataErr)`, as for a truncated stream.
- **Rationale**: the same Skip / Cancel / Skip all path as Explode and Reduce data errors; no new string.

## R4 Valid streams without PKZIP 1.x

- **Decision**: a reference encoder in saltests that mirrors the decoder's dictionary (the next free slot,
  code-size escapes when a code no longer fits, a partial clear when no slot is free, an optional forced clear
  every N codes, never a self-linked or orphaned code). Checked three ways: round trip with the new decoder,
  the instrumented old decoder gives the same bytes without any out-of-table access, and 7-Zip tests the
  probe's archives built from the same encoder.
- **Rationale**: no PKZIP 1.x archive exists in the tree or offline; nothing leaves the machine (stop-rules
  §2.12). Real PKZIP archives are a release-checklist line.

## R5 Mutation pass (item notes)

- **Decision**: a harness compiles the plug-in's `explode.cpp`, `unreduce.cpp`, `inflate.cpp` verbatim with
  stub headers (as the measurement harness did), the slide window and output between no-access guard pages
  and AddressSanitizer for the heap tables; seeds: random streams for Explode / Reduce, 7-Zip Deflate64
  archives mutated byte-wise for Deflate64; a per-stream timeout catches hangs.
- **Rationale**: a short pass as the notes ask, without touching the plug-in's build.

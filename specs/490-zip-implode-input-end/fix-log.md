# Fix log - 490-zip-implode-input-end

Backlog item `zip-a-crafted-implode-member-makes-the-decoder-read-past-its` (severity 7, source measure:480).
Maintainer decisions: none.

## Measurement at HEAD 7ec78f9c (before any change)

- `python specs/480-zip-unshrink-bounds/probe/mutate480/mutate480.py <root> %TEMP%\tc490m\before <vcvars64.bat> 300`:
  explode 300 cases, **51 findings** (26 `heap-buffer-overflow READ of size 1` in `NextByte` from
  `explode_nolit`, 25 from `explode_lit`, "0 bytes to the right of 16384-byte region"); unreduce 0,
  inflate 0 - identical to 480's `result_mutate.txt`.
- Sites at HEAD (searched by name): `Refill` (`extract.cpp`) sets `Error = IDS_EOF` / the `SafeRead`
  result / `IDS_MACERROR` and returns with `NextByte` / `BytesLeft` unchanged; `NextByte()` (`inflate.h`
  release, `inflate.cpp` debug) then does `BytesLeft--` (0 -> 0xFFFFFFFF) and reads on. Explode's
  `NEEDBITS` (`explode.cpp`) ignores `IDS_EOF`; `explode_lit` / `explode_nolit` loop until the declared size.
- Same pattern, Inflate only (one byte read behind the buffer, then `NEEDBITS` returns 4):
  `VerifyRefill` (`extract.cpp`, the classic-password check) and `InflateBufferRefill` (`common.cpp`,
  `InflateBuffer`: the add path and the self-extractor comment text).
- Not affected: Unreduce's `NextByte2` and the Unshrink input check the error after `Refill` before reading;
  the self-extractor stub (`selfextr/inflate.cpp`) checks `InPtr >= InEnd` before every read and has no
  Explode; `zip2sfx`'s copy likewise (checked by the review).
- Reachable: Unpack / Copy / view of a method 6 member -> `CZipUnpack::ExplodeFile` -> `Explode`; `zip=on`.

## Fixtures

- `probe/mkimplode490.py`: a test Implode encoder (non-uniform complete code sets, so codes are shorter than
  the decoder's look-up width; greedy LZ77; matches with the extra length byte). Valid members: lit8k_text,
  lit4k_code, nolit8k_mixed, nolit4k_random, nolit4k_zeros, lit8k_one (1 byte), lit8k_boundary16k (exactly
  16,384 compressed bytes, ends on a byte boundary with a 7/8-bit literal code: the decoder must look one
  byte past the end). `short490.zip`: trees and a few codes, then the data ends; declared size 200 MB.
  `mixed490.zip`: the short member, then a stored `ok.txt`.
- `7z t` (7-Zip, an independent decoder): `valid490.zip` -> `Everything is Ok`, 7 files, 351,097 bytes;
  `short490.zip` / `mixed490.zip` -> `Data Error : short.bin`.
- The sample texts are read as of commit 7ec78f9c (`git show`), so the corpus does not change when the
  decoders' sources do (a first after-run read the edited `explode.cpp` / `inflate.cpp` and its inflate
  family differed in 62 cases only because the corpus differed - discarded).

## Before (probe and harness)

- GUI probe `zip490_probe.ps1` on the unchanged Debug build (`result_before.txt`): **PASS 4 / FAIL 6** -
  VALID-UNP / VALID-COPY pass (7 of 7 identical); SHORT-UNP, SHORT-COPY, MIXED-UNP: the program ends with
  `access violation: read on 0x0000000110616000` in `CZipUnpack` (crash box), a garbage `short.bin` left
  in the target, MIXED: `ok.txt` never extracted.
- Harness `probe/mutate490/mutate490.py ... 300 --old` (`result_harness_before.txt`): explode 51 findings;
  unreduce 0; inflate 0; **valid lit8k_boundary16k: heap-buffer-overflow** (a valid stream ending exactly
  at 16 KiB reads one byte behind the buffer for its look-ahead; the other 6 valid members identical);
  cut (Deflate / Deflate64 cut at 16,384 bytes, Deflate cut at 32,768): 3 findings in `inflate_codes`.

## Change

- `inflate.h` / `inflate.cpp`: `InputAtEnd(decompress, error)` sets the error and points the input at
  `INPUT_END_PAD` (4) read-only zero bytes (`static const`); every further refill calls it again.
- `extract.cpp` `Refill`: the end of the data, a read error, the MAC read error and the MAC mismatch go
  through `InputAtEnd`; a successful read still sets `Error = 0` as `Error = SafeRead(...)` did.
  `VerifyRefill`: `InputAtEnd(IDS_EOF)`. `common.cpp` `InflateBufferRefill`: `InputAtEnd(1)`.
- `explode.cpp` `NEEDBITS`: returns 4 also for `IDS_EOF` when a read empties the zero block (the fourth
  byte past the end); a valid stream needs at most 2 (longest single request 9 bits, at least one real bit
  left when the last code is asked for). `ExplodeFile` maps 4 + `IDS_EOF` to *Error in compressed data*.

## After

- `build.cmd` -> BUILD SUCCEEDED.
- GUI probe (`result_after.txt`): **PASS 10 / FAIL 0** - VALID 7/7 identical, no box; SHORT-UNP /
  SHORT-COPY: one *Error in compressed data.* box (Skip / Skip All / Cancel), Skip, target empty, the
  program alive, exit 0, no crash report; MIXED-UNP: the box, Skip, `ok.txt` identical. Registry restored,
  identical SHA-256.
- Harness, same corpus before and after (sample texts pinned to 7ec78f9c; before = `--old` against a
  detached worktree of 7ec78f9c, after = this tree):
  - before (`result_harness_before.txt`): explode 51 findings, valid boundary 1, cut 3; unreduce / inflate 0.
  - after (`result_harness_after.txt`, 300 per family): **0 findings in every family**; explode return
    codes {0: 127, 2: 1, 4: 172}; valid 7/7 identical (lit8k_boundary16k included); cut: 3 x return 4.
  - after, 2,000 per family (`result_harness_after_2000.txt`): 0 findings; valid 7/7 identical.
  - FR-005: the unreduce (300) and inflate (310) families give **identical R lines** (return code, output
    bytes, output hash) before and after. Explode: of the 249 cases that did not crash before, 46 differ:
    45 returned 0 before and 4 now - each a short stream with a large declared size (e.g. 135 data bytes,
    70,000 declared; before 70,016 bytes "decoded" from the stale buffer, now the data error); 1 (case 159:
    4 KiB, no literal tree, 25 data bytes, 100 declared) returns 0 both times with other garbage - its data
    ends within the 3 tolerated look-ahead bytes, which are now zeros instead of stale bytes (the CRC check
    rejects either).
- Negative control (T013, `result_harness_negative.txt`, rerun on the pinned corpus from a detached
  worktree of 4be9c880 with the condition reverted there): the fix with Explode's new `NEEDBITS` condition
  removed (only the zero block): no ASan finding, unreduce / inflate / valid / cut identical to the fix, but **96 explode cases return 0 instead of 4 and decode
  62,398,051 bytes from the zeros** up to their declared sizes - the condition is what stops the decoder
  (in the plug-in a declared size up to 4 GiB of garbage). The before run is the negative control of the
  zero block.
- Encoding guard: `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- saltests: not run - no change in the core or `src/common/` (the rule lives in the plug-in, research R3).

## Deviations / accepted

- The read-error, MAC-read-error and MAC-mismatch paths of `Refill` are changed by inspection only: no
  seam injects a read error or a wrong AES authentication code into the harness or the probe (analyze C2).
  They now end in the same `InputAtEnd` as the tested end-of-data path.
- Translations: no UI string, menu or dialog changed - no `.slt` refresh.

## Findings fixed on the way

- A **valid** Implode stream whose data ends exactly on the 16 KiB buffer boundary with a last code shorter
  than the look-up width read one byte behind the buffer for its look-ahead (harness, valid
  lit8k_boundary16k, before) - fixed by the same zero block; now identical, no finding.
- `VerifyRefill` and `InflateBufferRefill` let Inflate read one byte behind their input - fixed with
  `InputAtEnd` (inside the item's "every decoder of the plug-in").

## Review 1 (refute-first agent, 2026-12-15)

No MUST, no SHOULD. The reviewer re-ran the harness (old code from a worktree of 7ec78f9c: 51 / 1 / 3
findings; this branch: 0; unreduce / inflate identical) and three negative controls of its own: the new
Explode check with the old `Refill` (51 over-reads remain - the zero block is needed); the zero block
without the check (96 cases decode 62,398,051 bytes - the check is needed); a 1-byte zero block (no
look-ahead: `lit8k_boundary16k` fails - the allowance is needed and the valid family tests it). Look-ahead
bound: a valid stream reads at most 1 byte past its end. NOTES and what was done:

1. Contract item 4 overstated the limit: `get_tree` reads the tree descriptions with `NextByte` without a
   check (up to 257 zero bytes per tree, always in bounds) - contract reworded.
2. (pre-existing) A malformed tree description makes `get_tree` return 4 with `Error == 0`; `ExplodeFile`
   took the else branch (`DEC_CANCEL`, `*errorID = 0`). Severity 4 (a damaged member dropped without a
   message) -> fixed here, see *Findings fixed on the way*.
3. The stored negative-control result predated pinning the sample texts - rerun on the pinned corpus
   (identical explode numbers, other families now identical to the fix).
4. Contract item 1 said a refill leaves `Error` unchanged (`Refill` sets 0 on success, as before) -
   reworded; `zip2sfx` named in the measurement.

### Finding 2 fixed (review 1, severity 4)

- Fixture `badtree490.zip` (`mkimplode490.py`): an Implode member whose literal tree description gives 255
  codes, then a stored `ok.txt`; `7z t` -> `Data Error : badtree.bin`. Probe row BADTREE-UNP.
- Before (build of 4be9c880, `result_badtree_before.txt`): **FAIL** - no box at all; the member is silently
  left out, `ok.txt` extracted.
- Change: `ExplodeFile` case 4 also goes to the data-error box when `Input->Error == 0` (only `get_tree`
  returns 4 without an input error; Inflate's 4s always carry an error).
- After: `build.cmd` BUILD SUCCEEDED; full probe (`result_after.txt`) **PASS 12 / FAIL 0** - BADTREE-UNP:
  one *Error in compressed data.* box, Skip, `ok.txt` identical; every earlier row unchanged.

## Review 2 (refute-first agent, 2026-12-15)

No MUST, no SHOULD (severity 1-3 notes only -> no further review round). The reviewer re-ran the harness at
1,000 cases per family on one corpus: old code 230 explode crashes + valid boundary 1 + cut 3; this branch 0
in every family, valid 7/7 identical; unreduce / inflate result files byte-identical old vs new. The
review-1 change of `ExplodeFile` cannot hide a cancel or an I/O error: return 4 with `Error == 0` comes only
from `get_tree` (`SafeRead` never returns 0 on failure; `huft_build` returns 0-3; flush / user break 5).

1. Contract item 2 said every further refill points at the zero block again - true after the end of the
   data; after a read or MAC error `Refill` would read again, but no decoder refills after such an error
   (only `get_tree` reads unchecked, and the trees lie in the first 16 KiB chunk). Contract reworded.
2. The read-error and MAC paths stay untested by a seam - already recorded under *Deviations*.

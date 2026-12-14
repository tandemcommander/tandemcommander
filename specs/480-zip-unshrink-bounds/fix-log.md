# Fix log - 480-zip-unshrink-bounds

Backlog item `zip-a-crafted-shrink-member-writes-outside-decoder-buffers` (severity 8, source
analysis:2026_12_13, TC-SEC-004 / TC-SEC-046 Info-ZIP part). No maintainer decisions.

## Measurement before (main 03259f55)

Harness `probe/before/harness.cpp`: the HEAD `src/plugins/zip/unshrink.cpp` copied verbatim and compiled
with stub headers (`precomp.h`, `dbg.h`, ... in the same folder; `inflate.h` copied from the tree), the
64 KiB slide window between two 256 KiB guard zones (0xEE) of one `VirtualAlloc`, input in memory, output
collected by the flush callback; one process per stream, killed after 20 s.

```text
cl /nologo /EHa /O1 /std:c++latest harness.cpp unshrink.cpp /Fe:harness.exe   (vcvars64)
harness.exe <case>
```

Result (`probe/result_before_harness.txt`):

| Case | Stream | HEAD |
|---|---|---|
| valid | A B 257 | ret 0, "ABAB" |
| codesize | A, (256,1) x7 -> 16 bits, 0x8001, B | ret 0 (accepted); one output byte 0xEE read from the guard 32 KiB before the window |
| selfloop | A B 257, (256,2), B 257 (self-linked orphan 257 -> 257) | the chain walk wrote all 256 KiB of the guard below the window, then an access violation |
| orphan | A B C 258, (256,2), D 257 (parent 258 cleared) | ret 0, 9 bytes of garbage, in bounds |
| full | A + 7935 codes fill 257..8191, then 40,000 more | the free-code search never ends (the `short` index wraps over 128 KiB): a hang |
| fullplant | A + 7936 codes, one free-looking short 0x2000 planted 4 KiB before the window | `parent[freecode]` written there (bytes 41 00) |

Reachability: `zip=on`; `extract.cpp` `CM_SHRINKED` -> `CZipUnpack::UnShrinkFile` -> `Unshrink` on extract,
test and view (the one caller; `Unshrink` has no other consumer in `src/`).

## Decisions

See the spec's *Clarifications*: full dictionary refused (item), a chain reaching a cleared node refused
(Info-ZIP 6.0, 7-Zip), the existing data-error message, unknown escapes ignored, the old partial-clear range.

## Implementation

- `src/common/salunshrink.h` (new, header-only - the ZIP plug-in cannot compile a `.cpp` of
  `src/common`): `SalUnshrink(tables, readByte, writeByte)`, the 5.20 decoder rewritten with `int`
  codes and five refusals - `BAD_CODESIZE` (a 256,1 escape at 13 bits), `BAD_CODE` (a code >= 8192
  cannot occur at <= 13 bits; kept as a guard), `BAD_CHAIN` (a chain longer than the 8 KiB stack:
  self-linked or looping nodes), `BAD_FREE_NODE` (a chain reaching a cleared node, or KwKwK of the
  escape code), `BAD_FULL` (a new code with no free slot). Valid-stream behaviour is 5.20's: the
  partial clear over the whole range 257..8191, unknown escape values ignored, KwKwK for any free code,
  an escape at the end ends the stream, the trailing bits of the last byte ignored.
- `src/plugins/zip/unshrink.cpp`: `Unshrink()` is an adapter (tables in the 64 KiB slide window,
  `static_assert`ed; reader = `NextByte2` with `Input->Error` -> read error; writer = `OutBuf` + `Flush`);
  returns 0 OK, 1 input error, 2 output error, 3 bad data. `partial_clear`, `READBITS` and the
  `#pragma runtime_checks` are gone.
- `src/plugins/zip/extract.cpp` `CZipUnpack::UnShrinkFile`: result 3 -> the existing
  `IDS_ERRCOMPDATA` box (Skip / Skip all / Cancel) as the end-of-data branch; the missing `break` of
  `case 2` added (it was the last case, so no behaviour changed). The caller deletes the partial file on
  any non-OK result, as before.
- No UI string, resource or plug-in list changed (no `.slt` refresh, `build.cmd` without `full`).

## Tests (`saltests`, `src/saltests/unshrink480_tests.inc`, 55 checks)

- An instrumented copy of the 5.20 decoder (`LegacyUnshrink480`) throws on every index outside its
  tables; the new decoder runs on tables between two 64 KiB guard zones.
- One fixture per refusal, each failing on the old decoder (violation or garbage) and refused by the new
  one with the bytes decoded before it: code size 16 / 14 (13 accepted), self-loop, orphan, two-node loop,
  full dictionary (and the longest chain: 7935 KwKwK codes, a 7936-byte string, accepted), plus the edge
  cases (unknown escape, escape at the end - also at 13 bits with padding bits set, consecutive escapes,
  first code 300 / 256, empty / one-byte / cut input, read and write failures).
- Round trips through the reference encoder (`unshrink480_encoder.inc`): text 160 KiB (code size 13, >= 3
  clears), forced clears every 997 / 40 codes, random 200 KiB, mixed, all byte values - new decoder ==
  data == old decoder (no violation).
- Campaign of 10,000 random / mutated streams: `4463 accepted, 5537 refused, 0 guard hits, 0 mismatches`.
- Mutants of the decoder (`probe/mutants/`, `result_mutants.txt`): 10 / 10 caught (each refusal removed,
  the 6.0 clear range, escape at the end, unknown escape refused, KwKwK last byte, first-code byte, the
  KwKwK-of-escape check). M6 survived the first run; the 13-bit escape-at-end fixture was added for it.

## 7-Zip cross-check (`probe/mkshrink480.cpp`, `probe/result_7z.txt`)

`7z t` (7-Zip's own ShrinkDecoder): `valid480.zip` (5 members from the encoder) - Everything is Ok, so the
encoder's streams are real Shrink streams. codesize / selfloop / orphan / loop2 / mixed - Data Error, as we
refuse them. `full480.zip` - **OK in 7-Zip**: 7-Zip stops adding codes when the dictionary is full; we refuse
it as the item asks (Info-ZIP 6.0 does too). PKZIP never writes such a stream (it clears first), the old
decoder hung or wrote outside its buffer on it, so refusing it loses nothing that ever worked.

## GUI probe (`probe/zip480_probe.ps1`, hidden desktop, registry backed up and restored identical)

| Build | Result |
|---|---|
| before: main 03259f55 `zip.spl` (worktree build) in a copy of the Debug tree | PASS 8 / FAIL 10: SELFLOOP-UNP, SELFLOOP-COPY, MIXED-UNP crash (0xC0000005); LOOP2-UNP, FULL-UNP hang (progress window stays); CODESIZE / ORPHAN decode garbage and end with "CRC does not match" |
| after: this branch, Debug | PASS 18 / FAIL 0: valid archive 5 / 5 members identical (Unpack and Copy), each crafted member one *Error in compressed data* box with Skip, no file left, no crash, no hang; the mixed archive extracts its stored member after Skip |

## Timing (FR-010, `probe/timing480.cpp`, `/O2`, `result_timing.txt`)

new / old = 0.87 (text 2 MiB), 0.86 (random 1 MiB), 1.02 (zeros 4 MiB): PASS (limit 1.5).

## Mutation pass over the other legacy decoders (T010, `probe/mutate480/`, `result_mutate.txt`)

`mutate480.py` copies `explode.cpp`, `unreduce.cpp`, `inflate.cpp` (+ `inflate.h`, `config.h`) verbatim next
to stub headers and compiles them with `/fsanitize=address`; the 16 KiB input buffer and the 64 KiB window are
separate heap blocks and `Refill` behaves as `extract.cpp` `Refill()` (at the end of the data: `Error =
IDS_EOF`, `NextByte` / `BytesLeft` untouched). Corpora: Explode - complete Shannon-Fano trees (literal tree
when flag bit 2) + random / mutated data, random trees, short data with a large size; Reduce factors 1-4 -
random, empty follower sets + random / mutated; Deflate and Deflate64 - zlib and 7-Zip (`-mm=Deflate64`)
streams of five inputs, mutated (byte / bit changes, cuts, insertions), and random streams. A crash restarts
the process after the case; no progress for 20 s counts as a hang.

```text
python specs/480-zip-unshrink-bounds/probe/mutate480/mutate480.py <root> <work> <vcvars64.bat> 300
HARNESS480_PAD_EOF=1 python ... 20000
```

| Run | Explode | Reduce | Inflate / Deflate64 |
|---|---|---|---|
| 1: as the plug-in, 300 cases each | 51 crashes: `heap-buffer-overflow READ of size 1` in `NextByte` from `explode_lit` / `explode_nolit`, 0 bytes after the input buffer | 0 findings | 0 findings |
| 2: zeros after the end of the data, 20,000 cases each | 0 findings | 0 findings | 0 findings |
| extra: Deflate stream cut at exactly 16384 bytes | - | - | one-byte read after the buffer in `inflate_codes` (discarded) |

Finding: at the end of the compressed data `Refill` leaves `NextByte` at the buffer end and `NextByte()`
wraps `BytesLeft` to 0xFFFFFFFF; `Explode`'s `NEEDBITS` ignores `IDS_EOF` and loops until the header's
uncompressed size is produced, so a crafted Implode member reads the heap behind the buffer (crash or heap
contents in the extracted file). Severity 7 (a crash in an unusual scenario, reference.md §3) - by stop-rules
rule 11 an *Inbox* item, not fixed here: `zip-a-crafted-implode-member-makes-the-decoder-read-past-its`
(source `measure:480`, related to this item). Reduce and Inflate showed no out-of-bounds access, hang or
crash apart from the one discarded byte of the same root cause (in the same item).

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: real PKZIP 1.x Shrink archives extract
byte-identically to `7z x`, a damaged copy shows one data-error box (the run had only its own encoder's
streams, confirmed by 7-Zip).

## Checks (T011, step 6)

- `python tools/check_encoding.py --strict` (all new files staged): `TOTAL: 0 finding(s)`.
- `.\build.cmd` (Debug x64): `BUILD SUCCEEDED`, exit 0 (no UI strings, resources or plug-in lists changed).
- `saltests.exe`: `saltests: 658330 checks, 0 failed`, exit 0.
- GUI probe after: PASS 18 / FAIL 0 (above); the item's measurement repeated by the guarded `saltests`
  fixtures (each HEAD case refused, guards intact) and by the probe's before / after.

## Review

Round 1 (independent agent, refute-first): **no MUST**. It re-ran saltests (658330 / 0), wrote its own
PKZIP-like encoder that does create orphans and self-linked orphans (6,863 / 415 over 60 inputs, 35,925
clears) - new decoder == old decoder == data, `7z t` OK; fuzzed 100,000 code-aligned streams under ASan
(clean; accepted streams identical to the old decoder; bytes before a refusal identical); all 10 mutants
caught plus one of its own (no `lastfreecode` reset after a clear). Callers: only `UnShrinkFile`.
- SHOULD: `src/plugins/zip/unshrink.cpp` started with two UTF-8 BOMs - **fixed** (one BOM; rebuilt,
  `BUILD SUCCEEDED`).
- NOTE: a full dictionary is refused while 7-Zip accepts it - as the item and the spec decide (above); real
  PKZIP archives are the person check.
- NOTE: the `static_assert` in `unshrink.cpp` uses `64 * 1024` rather than `SLIDE_WINDOW_SIZE`
  (`typecons.h` is not included there); both allocation sites use `SLIDE_WINDOW_SIZE` = 64 KiB - kept,
  severity 0.
- NOTE: CHANGELOG / FEATURE-HISTORY owed at closing - done in the closing commit.
No MUST finding, so no second round (stop-rules rule 11 and the low-severity rule).

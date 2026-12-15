# Research - 490 ZIP decoders stop at the end of the data

## R1 What the decoder sees at the end of the data

- Decision: a refill that has no data to hand out (end of the member's compressed size, a read error, an
  AES authentication failure) calls `InputAtEnd(decompress, error)`: `Error = error`,
  `NextByte` = a read-only block of `INPUT_END_PAD` (4) zero bytes, `BytesLeft = INPUT_END_PAD`.
- Rationale: `NextByte()` (release `__forceinline` and debug) decrements `BytesLeft` and dereferences
  after every `Refill`, without looking at the error. With the zero block it always reads inside a valid
  object, and every further refill hands out the block again - no decoder can leave it, whatever it does
  with the error. Zero bytes are what Info-ZIP's `readbyte` effectively supplies for look-ahead and what
  the 480 harness's run 2 used (no finding in 20,000 cases per decoder).
- Alternatives: checking the error inside `NextByte()` (changes the hot path of Inflate, still needs a
  value to return); making `NextByte` refuse with `BytesLeft` 0 (the decoders do not check a return
  value). Rejected.
- The block is `const` (read-only section): a decoder never writes its input; an accidental write would
  fault instead of corrupting a shared buffer. One block for all threads - it is only read.

## R2 When Explode stops

- Decision: Explode's `NEEDBITS` returns 4 when the input error is not `IDS_EOF` (as before), and for
  `IDS_EOF` once `BytesLeft` is 0 after a read, i.e. when the decoder has asked for the fourth byte past
  the end. `ExplodeFile` maps 4 + `IDS_EOF` to the existing data-error box.
- Rationale: the decoder legitimately looks ahead past the last byte - `DECODEHUFT` asks for the table's
  look-up width (at most 9 bits: `bb` 9, `bl` 7, `bd` 7/8; literal and extra bits 8; `bdl` 6/7) although the
  last code may be shorter. A valid stream has at least one real bit left when it asks, so it reads at most
  2 bytes past the end. 3 tolerated bytes keep a margin; the fourth means the data ended before the
  declared size. Treating `IDS_EOF` as an error at once would refuse valid members whose last code needs
  look-ahead (measured: probe row VALID, harness corpus).
- `get_tree` reads the tree descriptions with `NextByte` directly (at most 257 bytes, no check): with the
  zero block those reads stay in bounds; the next `NEEDBITS` stops.
- Work after the end is bounded: each loop iteration consumes at least one bit, so at most 3 bytes = 24
  iterations after the end.

## R3 Where the rule lives and how it is tested

- Decision: `InputAtEnd` in the plug-in's `inflate.cpp`, not a header under `src/common/`.
- Rationale: the rule acts on the plug-in's `CInputManager` and decoders; the 480 harness compiles
  `explode.cpp`, `inflate.cpp` and `unreduce.cpp` verbatim with AddressSanitizer, so with its refill calling
  the same `InputAtEnd` it tests the shipped code, not a copy. The plug-in's `Refill` differs from the
  harness's only in where the data comes from.
- Tests: (1) the 480 mutation corpus as the plug-in feeds it - 0 findings; (2) a Deflate stream cut at
  16,384 bytes; (3) valid Implode streams of a test encoder (`mkimplode490.py`), each confirmed by `7z t`,
  decoded byte-identically, including one whose data ends exactly at 16,384 bytes with a last code that
  needs look-ahead; (4) the GUI probe (Unpack / Copy, valid, short, mixed) on the hidden desktop, before
  and after.

## R4 Other sites

- `Unreduce` (`NextByte2`) and the Unshrink input check the error after `Refill` before reading - safe
  already; with the zero block nothing changes for them.
- Inflate's stored-block copy checks the error after `Refill` - safe; its `NEEDBITS` returns 4 at any error
  (now after reading a zero byte instead of the byte behind the buffer).
- `VerifyRefill` (classic-password check, Inflate) and `InflateBufferRefill` (`InflateBuffer`: archive
  comment of a self-extractor, the add path) had the same one-byte read; both call `InputAtEnd`.
- Self-extractor stub `selfextr/inflate.cpp`: its non-`EXT_VER` `NEEDBITS` checks `InPtr >= InEnd` before
  reading; the `EXT_VER` `NextByte` returns 0 at a failed disk change; it has no Explode. Out of scope.

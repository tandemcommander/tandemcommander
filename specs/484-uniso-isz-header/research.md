# Research - 484 ISZ header

## R1 Where the reader trusts the header (measured at 1b83c114)

- `isz.cpp` `CISZFile::CISZFile`: `nBlocks = header.nblocks` (int); `malloc(nBlocks * sizeof(BlockInfo))`;
  `size = nBlocks * header.ptr_len` (DWORD - wraps); the loop reads `pCurChunk[header.ptr_len - 1]` (width 0:
  index -1) and shifts by `(ptr_len - 1) * 8` (width >= 5: a shift of 32 or more bits, undefined);
  `(header.block_size / header.sect_size)` divides by a sector size of 0; the pointer-table allocation failure
  frees `pBlocks` without clearing it - `IsOK()` (`BlockedFile.cpp`) then says OK and `~CBlockedFile` frees it
  again.
- Reachable: `CISOImage::Open` (`isoimage.cpp`) builds a `CISZFile` for any file starting with `IsZ!` whose
  last 512 / 4 bytes are not a DMG footer; `.isz` is a default extension of the plug-in's panel archiver and
  viewer (`uniso.cpp`). The plug-in is on in `plugins.cfg`.
- Probe at HEAD (`result_before`): sector size 0 and 255 x 16,843,010 end the program (bug report).

## R2 Rule placement

- Decision: header-only `src/common/salisz.h`, included by `isz.cpp` as `../../common/salisz.h` (as
  `dmg.cpp` includes `saldmg.h`) and by saltests.
- Rationale: CLAUDE.md - pure decisions in `src/common` with saltests; plug-ins use header-only rules.
- Alternative: extend `saldmg.h` - rejected: a different container; only the limits are alike.

## R3 Limits

- Sector size: > 0 and dividing the chunk size (the item's wider reading; 512, 2048 and e.g. 2352 pass).
- Chunk size: 1 .. 64 MiB (`SAL_DMG_MAX_BLOCK_OUT` of 475).
- Pointer width: 1 .. 4 (a stored size then fits 30 bits, every shift < 32).
- Chunk count: 1 .. 2^26 (the reader's `int nBlocks`, and the table read in one 32-bit `ReadFile`:
  2^26 x 4 = 256 MiB).
- Pointer table: `ptr_offs + count x width <= file size` in 64 bits.
- Image: `total_sectors x sect_size` (<= 2^48) with `(count - 1) x chunk < image <= count x chunk`
  (count x chunk <= 2^26 x 2^26 = 2^52, no overflow); last chunk = image - (count - 1) x chunk (1 .. chunk).
- Compressed chunk stored size <= 128 MiB (`SAL_DMG_MAX_BLOCK_IN` of 475); stored and zero chunks unchecked.
- Alternative: a sector size of exactly 512 or 2048 - rejected: would refuse a consistent image the reader
  can read (e.g. a 2352-byte-sector ISZ), and the item allows the wider rule.

## R4 Failure paths

- Decision: one cleanup - every failure after the block table exists frees it and sets `pBlocks = NULL`;
  the pointer table is freed on every path. `IsOK()` then reports the failure and the destructor finds NULL.

## R5 Valid test images

- No real ISZ image is in the repository or on the machine; `isz484.py` writes ISZ images to the format the
  reader reads (48-byte packed header, XOR-ed pointer table, zlib streams with header, bzip2 streams with the
  `ISz` magic). The first version padded the last chunk to the full chunk size - main refused it (inflate
  must end exactly at the last chunk's shorter size): real writers store the last chunk short, and so does
  the generator now. A check with a real UltraISO image is owed to a person.

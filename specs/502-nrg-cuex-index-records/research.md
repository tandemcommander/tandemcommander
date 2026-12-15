# Research - 502-nrg-cuex-index-records

## R1. Nero's CUEX layout

- Decision: 8-byte records `mode/ctl (1) | track (1, BCD; 0 = lead-in, 0xAA = lead-out) | index (1, BCD) |
  0 (1) | sector (4, big-endian, signed LBA)`; per session one chunk: lead-in, per track index 0 then index
  1..n, lead-out.
- Rationale: libmirage's `NRG_CUE_Block` (as recorded by feature 350's research and review 2, which built
  real-layout images with `imgrev.py`, now `img350.py` kinds `idx2` / `idx20`).
- Alternatives: keep the 16-byte pairing (the defect); decode by DAOX only (the code's structure is "CUEX
  makes, DAOX fills by number" - a larger change).

## R2. Which record makes a track

- Decision: a record of index 1 (`0x01`) whose track byte is neither 0x00 nor 0xAA and differs from the last
  track made; its sector is the extent offset.
- Rationale: the old pairing took exactly this record when every track had index 0 and 1 (16-byte header =
  lead-in + track 1 index 0; entry k = track k index 1 + track k+1 index 0 / lead-out; bytes 4..7 = the
  first record's sector), so images without index points keep their extent offsets bit for bit. Index 1 is
  `0x01` in BCD and binary; track numbers are only compared, so BCD decoding is never needed.
- Alternatives: one track per distinct track number seen anywhere (a track without index 1 would need a
  sector from elsewhere - guessing); decoding BCD (unneeded).

## R3. Chunks that are not in the record layout

- Decision: a chunk with no qualifying index 1 record is read as before (16-byte header skipped, one track
  per whole 16 bytes, sector from bytes 4..7).
- Rationale: the item's *Expected* - the probe images of 329 / 331 / 350 (and 351 / 499 / 501) list as
  before; they hold zero bytes (every record track 0, index 0). A real Nero chunk always has index 1 records.
- Alternatives: no tracks from such a chunk (breaks every earlier probe, contradicts *Expected*); rewriting
  the earlier probes' generators (changes recorded regressions).

## R4. Bounds

- Decision: keep `SalNrgChunkFits`, `SalNrgCuexSizePlausible` (checked before reading, so the read buffer is
  at most 79,216 bytes), and `SalNrgCuexTotalPlausible` with the number of tracks the chunk really adds
  (records: the decoded count; old layout: the entry count); new: more than 99 tracks from records =
  damaged -> skipped, listing incomplete (`SAL_NRG_CUEX_MAX_TRACKS`).
- Rationale: 350 / 501 notes ("a new reader must keep those bounds"); Red Book's 99 tracks.
- Alternatives: tightening the image-wide bound to 99 (shared with ETNF / ETN2 since 501 - out of scope).

## R5. Reading

- Decision: the chunk is read whole into a heap buffer (size already bounded), a short read marks the
  listing incomplete and adds no track (as 501).
- Rationale: decoding needs the whole chunk before tracks are added (the old-layout fallback is decided
  by the whole chunk, the 99-track and total bounds by the decoded count).

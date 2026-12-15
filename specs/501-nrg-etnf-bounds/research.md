# Research: NRG ETNF chunk bounds

## R1 - The reader's shape

- Decision: rewrite `readETNF` after `readETN2` (feature 365): `SalNrgChunkFits` → per-chunk entry bound →
  image-wide bound → entries read one by one (`SAL_NRG_ETNF_ENTRY` bytes on the stack, read length checked)
  → seek to the chunk's declared end.
- Rationale: the item's *Expected* names the CUEX reader's checks; `readETN2` already has the same structure
  for the 32-byte form, so both track-at-once readers read alike.
- Alternatives: keep the one buffer and cap its size - still reads the claimed bytes at once and needs a cap
  anyway; rejected.

## R2 - Per-chunk bound

- Decision: at most `SAL_NRG_ETN_MAX_ENTRIES` (99) entries an ETNF chunk, the bound ETN2 has since 365; a
  larger chunk is skipped. `SalNrgEtnChunkPlausible(size, v2)` generalises `SalNrgEtn2ChunkPlausible`, which
  keeps its existing checks by calling it.
- Rationale: libmirage reads one ETNF chunk a session; a session (a disc) has at most 99 tracks.

## R3 - Image-wide bound

- Decision: `SalNrgEtnTotalPlausible(tracks, entries)` - the image's track count after the chunk stays
  within `SAL_NRG_CUEX_MAX_IMAGE_ENTRIES` (4,950 + 99), checked by both ETNF and ETN2 readers.
- Rationale: measured - 96 MiB of back-to-back 99-entry chunks hung the window for 180 s (ETNF 766 MB, ETN2
  508 MB). Feature 350 met the same pattern for CUEX (review 3) and bounded the image's tracks; using the same
  bound means one bound for the whole track table and never refuses a real disc (99 tracks). A tighter
  ETN-only count (99) would need a separate counter of ETN tracks, since CUEX tracks of a DAO session count in
  `GetTrackCount()` too; rejected as more state for no user-visible gain.

## R4 - Behaviour on skip / short read

- Decision: skipped silently (no box, no incomplete mark), short read stops the reader with the tracks already
  made kept; `ReadNRGRoot` seeks to the declared end regardless (369).
- Rationale: identical to `readCUEX` / `readETN2`.

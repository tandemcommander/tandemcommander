# Fix log - 502-nrg-cuex-index-records

Backlog item `iso-plug-in-nrg-cuex-index-records-are-paired-into-wrong` - ISO plug-in: NRG CUEX index
records are paired into wrong tracks. The item has no `## Decisions` section.

## Measurement before (HEAD0 1f862e42, `main`)

- Site at HEAD: `src/plugins/uniso/nrg.cpp` `readCUEX` - skips `SAL_NRG_CUEX_HEADER` (16) bytes, then
  `SalNrgCuexEntryCount(Size)` entries of 16 bytes, one `CAudioTrack` each, `ExtentOffset = getDWord(data + 4)`
  (the sector of the first record of each 16-byte pair). Caller chain: panel Enter / Alt+F9 on an `.nrg` ->
  `CISOImage::Open` -> `ReadSessionNRG` -> `ReadNRGRoot` (chunk loop) -> `readCUEX`; `readDAOX` then fills
  `GetTrack(number - 1)` by DAOX track number and `readSINF` adds each session's track count.
- Build: `.\build.cmd` (Debug x64) -> BUILD SUCCEEDED.
- Probe `probe/nrg502_probe.ps1` (built on 365's `iso365_probe.ps1`; seeds by 365's `mkimg365.sh` in WSL
  Ubuntu, images by `probe/img502.py`: two disc-at-once sessions, a CUEX / DAOX / SINF chunk each, CUEX in
  Nero's 8-byte record layout), run with `tools\run_on_hidden_desktop.ps1`:
  `probe/result_before.txt` - PASS 7, FAIL 3 (rows incl. END rows):
  - C-DPLAIN (control, index 0/1 only): PASS - both sessions extracted, image deleted.
  - R-DIDX3 (data track 1 with index 1..3): FAIL - only `Session 01/a.txt`; "Error reading directory
    structure at sector #00002CDA. Incomplete content of ISO image."; image kept.
  - R-DIDX99 (index 1..99): FAIL - nothing extracted; "Error reading directory structure at sector
    #00002D4C" and "Unknown track type.".
  - C-APLAIN (control, audio session 1 + data session 2): PASS - `Session 02/b.txt`, image kept.
  - R-AIDX (audio tracks with index 1..3): FAIL - nothing; "Error reading directory structure at sector
    #00002CF7".
  So the item's multi-session shift (only reasoned in the item) is measured: session 2's DAOX entry fills an
  extra track of session 1 whose extent offset comes from session 1's records.
- Earlier probes build CUEX chunks of zero bytes (329, 350 kinds ok/odd/zero/short/inside/many, 351, 499,
  501) - not Nero's layout (every record track 0, index 0). The item's *Expected* wants them to list as
  before -> a chunk with no index 1 record of a track keeps the old 16-byte reading (spec Clarifications).

## Decisions of the run

(see spec.md *Clarifications*) - records read by `SalNrgCuexDecode`; a chunk without a track's index 1
record keeps the 16-byte reading; more than 99 tracks a chunk = damaged (skipped, incomplete); the
image-wide bound unchanged; no BCD decoding needed.

## Implementation

- `src/common/salnrgcdtext.h`: `SAL_NRG_CUEX_MAX_TRACKS`, `SalNrgCuexTrack`, `SalNrgCuexLayout`,
  `SalNrgCuexDecode` (contract `contracts/cuex-decode.md`); the header comment's CUEX bullet and the
  `SAL_NRG_CUEX_HEADER` / `ENTRY` notes now say the 16-byte pairing is the old reading for non-record chunks.
- `src/plugins/uniso/nrg.cpp` `readCUEX`: fits + `SalNrgCuexSizePlausible` checked first (as before), then
  the chunk is read whole into a heap buffer (at most 79,216 bytes; a short read or no memory -> no track,
  incomplete, continue after the chunk), decoded; too many -> skipped + incomplete; the image-wide bound
  (`SalNrgCuexTotalPlausible`) checked with the tracks the chunk really adds (records: the decoded count;
  old layout: the entry count) -> else skipped + incomplete; tracks added (`ExtentOffset` = the index 1
  sector, or bytes 4..7 of each 16-byte entry for the old layout); the next chunk follows the chunk.
  Behaviour differences beyond the item: a chunk past the image-wide bound is now read before it is skipped
  (at most 79 KB a chunk; 350's N-MANY: 1,270 such chunks still answer after 0.6 s, as before); a short read
  in the middle of a chunk now adds none of its tracks (before: the entries read so far) - both fail-safe,
  the listing is marked incomplete either way.
- `src/saltests/saltests.cpp`: `TestNrgCuexRecords502` (22 checks): 2 tracks of index 1..99 -> 2, 20 of
  index 1..10 -> 20, one track of index 0,1,2 (40 bytes) -> 1, lead-in / lead-out never tracks, zero /
  "ABCDEFGH" / empty -> not records, trailing partial record ignored, repeated index 1 -> one track, index 0
  without index 1 -> none, negative sector kept, 99 tracks ok / 100th -> too many, the largest chunk 350
  admits -> 99 tracks, and 1..99 tracks of index 0 and 1 give exactly the old pairing's count and sectors.

## Measurement after

- `.\build.cmd` -> BUILD SUCCEEDED (no diagnostics in the changed files after touching them and rebuilding).
- saltests: 659,765 (501) -> **659,787 checks, 0 failed**.
- Negative control: `SalNrgCuexDecode` mutated to always answer "not records" (the old pairing for every
  chunk) -> saltests **13 failed** (every record-layout check and the equivalence check); restored, rebuilt,
  0 failed.
- `probe/nrg502_probe.ps1` after -> `probe/result_after.txt`: **PASS 10, FAIL 0** (before 7 / 3): R-DIDX3,
  R-DIDX99 extract `Session 01/a.txt` and `Session 02/b.txt`, image deleted, no window; R-AIDX extracts
  `Session 02/b.txt`, image kept (audio not extracted), no window; controls pass.
- Regressions (this build): 350 `probe/regress_350.txt` 20 / 0 (N-IDX2 2 tracks, N-IDX20 20, N-ODD 2,
  N-MANY 2 tracks, answering after 0.6 s - as 501 recorded); 365 `regress_365.txt` 22 / 0; 369
  `regress_369.txt` 10 / 0; 501 `regress_501.txt` 24 / 0.
- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- FR-007: `git diff main...HEAD -- src` changes only `salnrgcdtext.h`, `nrg.cpp`, `saltests.cpp`; no string,
  no other chunk reader, no plug-in interface header. No UI string -> no `.slt` refresh.

## Review

Review 1 (refute-first, independent agent): **no MUST, no SHOULD**.
- Its own negative control: `uniso.spl` built from 1f862e42 in a separate worktree, put into a copy of the
  feature build, committed `nrg502_probe.ps1` -> PASS 7, FAIL 3 (same messages / sectors as
  `result_before.txt`); the feature build 10 / 0; saltests 659,787 / 0; registry restored identical.
- Extra regression it ran: feature 351's `iso351_probe.ps1` 10 / 0 (its `nrg_undesc` image takes the kept
  old 16-byte reading with a non-zero sector). It checked that the CUEX chunks of 329 / 350 / 351 / 499's
  generators all have index byte 0 (old reading).
- NOTE 1 (a track number without an index 1 record dropped silently, DAOX then skips its entry) and NOTE 2
  (a non-adjacent repeat 1, 2, 1 makes three tracks): damaged images only, not regressions (the pairing went
  equally wrong) - severity 3; by the maintainer's rule for a review round of only severity 1-3 findings,
  Inbox item `iso-plug-in-a-damaged-nrg-cuex-track-order-is-read-without-a` (review:502), not fixed here.
- NOTE 3 (a chunk past the image-wide bound is now read, at most 79 KB, before it is skipped): accepted,
  recorded above (N-MANY unchanged at 0.6 s).
- NOTE 4 (the spec's User Story 2 named the probes of 329, 351, 499 too): spec corrected - 351 run by the
  reviewer (10 / 0); 329 and 499 not run - their chunks are zero bytes and take the unchanged old reading
  (covered by 350's ok / odd / zero kinds, 351's run and the saltests equivalence check); a later probe run
  was not possible while the maintainer's own Tandem Commander was running (the probes refuse then).
- NOTE 5 (`result_before.txt` written by the probe under its scratch name): rows identical; the reviewer's
  negative control reproduces them with the committed probe.
- NOTE 6 (no CHANGELOG / FEATURE-HISTORY entry yet): written at closing.

## Owed to a person

- A real Nero (DAO) image of a disc with index points - ideally multi-session - opens with exactly its tracks
  and both sessions (the run had only crafted images; line of the release checklist).

## Findings fixed on the way

- none.

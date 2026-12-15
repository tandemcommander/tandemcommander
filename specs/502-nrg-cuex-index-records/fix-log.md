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

(see spec.md *Clarifications*)

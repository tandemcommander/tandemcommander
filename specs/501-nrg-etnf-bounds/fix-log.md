# Fix log - 501-nrg-etnf-bounds

Backlog item `iso-plug-in-an-nrg-etnf-chunk-claiming-a-huge-size` (source review:350, analysis:2026_12_13
TC-SEC-043). No maintainer decisions on the item.

## Measurement at 3d0d02b9 (before)

- Site: `src/plugins/uniso/nrg.cpp` `readETNF` - `new BYTE[header->Size]` + `ZeroMemory`, no
  `SalNrgChunkFits`, `header->Size / 0x14` tracks, `Read` count unchecked (`CBufferedFile::Read` returns FALSE
  past the end, so a chunk past the end costs the allocation only; a chunk within the image builds every track).
- Reachable: a panel opens a `.nrg` → `CISOImage::ReadSessionNRG` → `ReadNRGRoot` → `readETNF` for every
  `ETNF` chunk; default configuration (UnISO on).
- Build: `.\build.cmd` → BUILD SUCCEEDED (Debug x64 of 3d0d02b9).
- Probe (new, `probe/nrg501_probe.ps1` + `probe/img501.py`, built on 350's probe; hidden desktop):
  `powershell -File tools\run_on_hidden_desktop.ps1 -Log ...\result_before_log.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\nrg501_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before -Lib specs\098-long-path-overruns\probe\fix_probe_lib.ps1 -OutFile ...\result_before.txt"`
  → `probe/result_before.txt`: PASS 8, FAIL 8 (rows RUN + END each):

  | Row | Before |
  |---|---|
  | E-OK (2 audio tracks, ETNF) | PASS, opened, "Copy 2 files", 92 MB |
  | E-ODD (chunk 4 bytes longer) | PASS |
  | E-T99 (99 tracks) | PASS, "Copy 99 files" |
  | E-PAST (claims 0x40000000, 47 KB file) | FAIL: peak 1097 MB, then "Unknown file format" |
  | E-HUGE (claims 0xFFFFFFF0) | FAIL: peak 4169 MB, then "Unknown file format" |
  | E-INSIDE (96 MiB zero ETNF chunk within the image) | FAIL: window not answering after 180 s (867 MB) |
  | E-MANY (99-entry ETNF chunks for 96 MiB) | FAIL: not answering after 180 s (766 MB) |
  | E-ETN2MANY (99-entry ETN2 chunks for 96 MiB) | FAIL: not answering after 180 s (508 MB) |

  Registry restored, identical (SHA-256 1CC8F22D...).

## Decisions

- Per-chunk bound 99 entries (as ETN2 since 365); image-wide bound = the CUEX reader's 4,950 + 99 tracks
  (research R3). Skips are silent (as the siblings).
- E-ETN2MANY: `readETN2` has the per-chunk bound but no image-wide one - finding on the way, severity 4
  (memory / hang from a crafted file, no data loss), fixed here (stop-rules rule 11).
- speckit-analyze: 0 CRITICAL / HIGH; LOW C1 (closing work not in tasks - the skill's step 8 does it) and
  U1 (the "image size unreadable" edge case has no probe row - a local file always has a size) accepted.

## Implementation

- `src/common/salnrgcdtext.h`: `SalNrgEtnChunkPlausible(size, v2)` (at most 99 whole entries; 
  `SalNrgEtn2ChunkPlausible` now calls it with `v2` true - same results, its 365 checks unchanged) and
  `SalNrgEtnTotalPlausible(tracks, entries)` (= `SalNrgCuexTotalPlausible`: the image's tracks stay within
  4,950 + 99, no wrap).
- `src/plugins/uniso/nrg.cpp` `readETNF`: rewritten as `readETN2` - `SalNrgChunkFits` (else seek past the
  claimed size, as before 501 for the other readers), per-chunk and image-wide bounds (else seek to the
  declared end), entries read one by one into a 20-byte stack buffer with the read length checked, decoded
  exactly as before (start / start + length / mode at 0x0B / sector at 0x0C), seek to the declared end.
  No allocation sized by the image any more.
- `readETN2`: the image-wide bound added before its loop.
- `src/saltests/saltests.cpp`: 20 checks (per-chunk ETNF sizes incl. the probe's 0x40000000 / 0xFFFFFFF0 /
  96 MiB, ETN2 equivalence, totals at / past the bound, no wrap).

## After

- `.\build.cmd` → BUILD SUCCEEDED (the uniso warning C4267 at `audio.cpp:57` is feature 499's line, shown
  because the header change recompiled the plug-in; not this feature's code - noted only).
- `saltests.exe` → `saltests: 659765 checks, 0 failed`.
- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- clang-format: the changed lines are formatted (`--lines` on the new checks: no diff; the remaining
  differences of the three files are older lines).
- Probe `probe/result_after.txt` (same command, from `specs\501-nrg-etnf-bounds\probe`): PASS 16, FAIL 0;
  registry restored, identical.

  | Row | Before | After |
  |---|---|---|
  | E-OK / E-ODD / E-T99 | PASS | PASS (2 / 2 / 99 tracks) |
  | E-PAST | 1097 MB | 76 MB, 0.5 s, "Unknown file format" (as before: the list ends at the file's end) |
  | E-HUGE | 4169 MB | 76 MB, 0.5 s, "Unknown file format" |
  | E-INSIDE | hung 180 s | opens, "Copy 2 files", 76 MB, 0.5 s |
  | E-MANY | hung 180 s | 77 MB, 2.5 s, not opened (the bound filled by 51 zero chunks, ok's table skipped) |
  | E-ETN2MANY | hung 180 s | 77 MB, 2.4 s, not opened |

- Negative control: `probe/result_before.txt` is the same probe on the build of 3d0d02b9 - the five bound
  rows fail there (above), so the probe tells the fix from the defect.

## Findings fixed on the way

- `readETN2` image-wide track bound (E-ETN2MANY: hung 180 s before, 2.4 s after) - see Decisions.

## Review

### Review 1 (refute-first agent) - no MUST

- Confirmed: every clause of *Expected*; decoding unchanged; no decisions on the item; saltests 659,765 / 0;
  full probe 16 / 0; its own negative control (main's `uniso.spl` swapped into a copy of the build): E-PAST
  1108 MB, E-HUGE 4170 MB, E-INSIDE not answering after 180 s.
- **SHOULD** (severity 2, the probe): `if (Want (...) -or $k -eq 'ok')` passed `-or ...` to `Want` as
  arguments, so with `-Only` leaving out E-OK no `ok.nrg` was made and every bound row failed against a
  peak of -1. **Fixed**: `if ((Want (...)) -or $k -eq 'ok')`; E-OK is added to `-Only` only when an E- row
  is asked for. Checked: `-Only D-...` (below) made ok.nrg and ran only the D rows.
- **NOTE 1** (judged severity 4 - CLAUDE.md "a safe-to-delete check fails closed", 098): a chunk the
  bounds skip gives no tracks but did not mark the listing incomplete, so a whole unpack with "Delete
  archive after unpacking" deleted the image although tracks it may describe were not extracted. The
  same for `readCUEX` (350) and `readETN2` (365). **Fixed**: `iso->ListingLeftOut.SetIncomplete()` on
  the bound skip and on a short read inside the chunk in all three readers (as `readSINF`, 369); the
  spec's clarification changed (it said "silent, as the siblings"), FR-007 added. A chunk that does not
  fit the image is unchanged: the chunk list then ends at the file's end and the plain-image fallback
  takes over (item `iso-plug-in-a-failed-nrg-table-read-leaves-its-tracks-for`).
  - New probe rows D-FIT / D-ETNF / D-ETN2 / D-CUEX (Unpack + delete, two Mode 1 data tracks from
    feature 334's `mkimg334.sh`, built as 369's rows): on the build of 410bc91a (no mark) -
    `probe/result_before_review1.txt` PASS 5 / FAIL 3 (D-ETNF, D-ETN2, D-CUEX: image deleted); after
    the fix - `probe/result_after_review1.txt` PASS 24 / FAIL 0 (images kept, both files extracted).
- **NOTE 2** (the image-wide bound is 51 x a disc's tracks, shared with CUEX): accepted, as research R3.
- After the fixes: `.\build.cmd` BUILD SUCCEEDED; saltests 659,765 / 0; regressions
  `probe/regress_350.txt` 20 / 0, `probe/regress_369.txt` 10 / 0, `probe/regress_365.txt` 22 / 0;
  registry identical in every run.

### Review 2 (refute-first agent) - no MUST, no SHOULD

- Re-measured on the branch build: saltests 659,765 / 0; probe 24 / 0 (E-PAST / E-HUGE 76 MB, the bound
  rows answering within 2.6 s); its own negative control (410bc91a's `uniso.spl` in a copy of the build):
  D-ETNF / D-ETN2 / D-CUEX fail (image deleted), D-FIT passes - the D rows prove the mark and D-FIT that a
  well-formed ETNF image is not marked. Callers: `ReadNRGRoot` ignores the readers' results and seeks to
  each declared end; `Incomplete` is read only by `UnpackWholeArchive` (`ret = FALSE`, no window).
  A short read inside a fitting chunk cannot happen (`CBufferedFile::Read` fills the whole count).
- NOTE 1 (severity 2): no positive control unpacks a well-formed DAO (CUEX + DAOX) data image - the CUEX
  marks are shown not to hit real images only by code reading → Inbox
  `iso-plug-in-no-probe-unpacks-a-well-formed-dao-data-nrg` (review:501; the maintainer's rule: a round
  with only severity 1-3 findings closes the run).
- NOTE 2: the short-read marks cannot be driven by a probe (fail-safe) - accepted.
- NOTE 3: a chunk that does not fit the image still gives no mark (older behaviour, the plain-image
  fallback; item `iso-plug-in-a-failed-nrg-table-read-leaves-its-tracks-for`) - already recorded.

# Fix log - 509-uniso-flat-earlier-hfs

Backlog item `iso-plug-in-earlier-session-hfs-lost-without-session-folders` (source review:505, S2).
Maintainer decisions: none.

## Measurement before (main at e983772a)

- `.\build.cmd` (Debug x64) -> exit 0.
- `powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc_measure_rflat.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\505-uniso-hfs-listed-track\probe\iso505_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label measure -Only R-FLAT,R-MS"`
  - R-FLAT (ms2.nrg: session 1 = hybrid TC505A ISO 9660 + HFS+, session 2 = hybrid TC505B; "Show Session As
    Directory" = 0): `files 704 (want 704); image kept: False` - only `ISO (TC505B)/top.txt` and the
    `HFS (TC505B)` tree are extracted; the image is DELETED with session 1's `ISO (TC505A)` / `HFS (TC505A)`
    trees (704 files) in it only. PASS as 505 wrote the row (the behaviour of HEAD) = the defect.
  - R-MS (session folders on): 705 files, deleted - control.
  - Registry restored, identical.
- Reachable: UnISO configuration "Show Session As Directory" off -> Unpack (Alt+F9) of the image with
  "Delete archive after unpacking". `CISOImage::ListTracks` (flat branch) marks every other track of a
  multi-session image `SAL_ISO_TRACK_NOT_TRIED`; `SalIsoTrackMarksListing` never marks a NOT_TRIED data
  track whose content is not lost.

## Decisions of the run

- Mark, not list (spec Clarifications, research R1).
- Parts other than ISO 9660 = UDF, HFS+, APFS, Xbox, alone or in a hybrid; unknown enum -> other (R2).
- ISO 9660-only earlier sessions unchanged (item *Expected*); the case of an earlier ISO 9660 session the
  last session does not carry goes to the Inbox as a decision (T011).

## Implementation

- `src/common/salisotrack.h`: `SAL_ISO_PARTS_NONE / ISO9660 / OTHER`, `SalIsoFlatTrackOutcome(sessions, parts)`.
- `src/plugins/uniso/isoimage.cpp`: `FlatParts(ETrackFSType)` (every value named, default OTHER), the flat
  branch of `CISOImage::ListTracks` marks each other track by `SalIsoFlatTrackOutcome(Session.Count, FlatParts(...))`
  instead of `Session.Count <= 1 && FSType != fsData`.
- `src/saltests/saltests.cpp`: `TestIsoFlatTrack_509` - the outcome table, unknown bits and negative masks,
  and every FSType class x 1..3 sessions x lost / not lost against the old expression through
  `SalIsoTrackMarksListing` (only "more sessions + a part other than ISO 9660" changes, and the old rule did
  not mark it).
- Consumers enumerated: `SalIsoFlatTrackOutcome` / `FlatParts` are used only in the flat branch;
  `CISOImage::ListTracks` is called only by `CISOImage::ListImage` (listing for the panel, Unpack, F5 / F3 -
  every way reads the same `ListingLeftOut`). The session-folder branch and the fall-back branch (the last
  data track did not open) are unchanged.

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED`.
- `saltests` -> `saltests: 660240 checks, 0 failed` (main: 660,065 + 175 new).
- Rule mutants (each built and run, then the file restored from HEAD):
  - the old outcome (`NOT_TRIED` for any part with sessions > 1): **10 failed**;
  - unknown bits taken as carried (`(parts & OTHER) == 0 -> NOT_TRIED`): **2 failed**.

## Probe iso509_probe (hidden desktop)

`powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\509-uniso-flat-earlier-hfs\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\509-uniso-flat-earlier-hfs\probe\iso509_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"`

| Row | Image | after (this build) | main's plug-in (`result_negative_main.txt`) |
|---|---|---|---|
| R-FLAT | ms2.nrg (earlier ISO 9660 + HFS+ hybrid), flat | 704 files, KEPT - PASS | 704 files, DELETED - FAIL |
| R-FLATH | ms5.nrg (earlier HFS+ only), flat | 704 files, KEPT - PASS | DELETED - FAIL |
| R-FLATV | msv.nrg (earlier UDF + ISO 9660), flat | 704 files, KEPT - PASS | DELETED - FAIL |
| R-FLATQ | ms.nrg (earlier ISO 9660 only), flat - control | 704 files, DELETED - PASS | PASS |
| R-FLATS | msu.nrg (earlier ISO 9660 only, last UDF + ISO), flat - control | 4 files, DELETED - PASS | PASS |
| R-MS2 | ms2.nrg, session folders on - control | 1408 files, DELETED - PASS | PASS |
| R-F5 | ms2.nrg flat, F5 of HFS (TC505B)\top.txt | TOPB, no box - PASS | PASS |

after **PASS 14, FAIL 0**; main's plug-in **PASS 11, FAIL 3** (exactly the three defect rows). Registry
restored and identical in both runs. Main's plug-in: `isoimage.cpp` of `main` built into this tree and the
program copied without debug files to `%TEMP%\tc509mainexe\Debug_x64` (uniso.spl SHA-256 9E9F50C4...);
the fixed `uniso.spl` CA9A50E4....

R-FLAT here is 505's row with the expectation turned (505 recorded the deletion as the behaviour of HEAD).
505's own `iso505_probe` is not in `regress505.ps1` (analyze C1); its flat row is re-expressed here, its
session-folder row R-MS2 and copy row R-F5 are re-run here.

## Review

### Review 1 (independent agent, refute-first)

No MUST finding in the code; the fix is correct for the item. Findings:

- **M1** (to close, not a code defect): the regression round was incomplete - round 1
  (`probe/regress_summary_round1.txt`) ran only 322 / 322_main and 329: from 21:37:44 the maintainer's own
  copies ran (his portable edition, briefly also the installed one and a copy of this build), and every
  probe refuses while any tandemcommander.exe runs. -> regression round 2 below, run when no copy ran.
  Registry: the portable edition never touches HKCU; 329 restored the key identical (hash 088CC7D4...) before
  the installed copy started; the key's state at round 2's start was exported to
  `%TEMP%\tc509_key_before_regress.reg` (SHA-256 AB741BA6...) and a watcher
  (`%TEMP%\tc509_watch.log`) logged every foreign copy during the probes.
- **S1** (fixed): an earlier ISO 9660-only track was taken as carried even when the listed last track has
  no ISO 9660 part (HFS+ / UDF / APFS alone) - nothing can carry it, its files were lost for certain. Now
  `SalIsoFlatTrackOutcome(sessions, parts, listedParts, afterListed)` leaves it out; probe row R-FLATI
  (msh.nrg: plain ISO 9660 session 1, HFS+-only session 2) KEPT (main's plug-in: DELETED).
- **S2** (done): the Inbox item `iso-plug-in-flat-listing-trusts-the-last-session-to-carry` raised to
  severity 7 and its text narrowed to what is left (an ISO 9660 track before a listed ISO 9660 directory
  that does not refer to it).
- **N1** (fixed): an ISO 9660-only track *after* the listed track (a later session `CheckForISO` passed over)
  was exempt too; now left out (`afterListed`). saltests only - no fixture builds such a track.
- **N2** (done): a comment at 505's `iso505_probe.ps1` R-FLAT row: it fails from 509 on by design; its
  current form is 509's R-FLAT.
- **N3** (accepted, spec Assumption 3): multi-session UDF bridge discs keep their image after a flat whole
  unpack.
- **N4** (noted): `FlatParts` is a static of the plug-in; saltests test the rule per class of parts, the
  enum mapping was checked by hand (reviewer and run) against `isoimage.h` `ETrackFSType`.

Checks after the review-1 fixes: `.\build.cmd` `BUILD SUCCEEDED`; `saltests` **660,382 checks, 0 failed**;
encoding guard `TOTAL: 0 finding(s)`. Mutants: S1 condition dropped (`listedParts` not checked) **6 failed**;
N1 condition dropped (`afterListed` not checked) **6 failed**. iso509 after **PASS 16, FAIL 0**
(`result_after.txt`, label after-review1); main's plug-in **PASS 12, FAIL 4** (`result_negative_main.txt`:
R-FLAT, R-FLATH, R-FLATV, R-FLATI - exactly the defect rows). Registry restored and identical in both.

## Regression probes, round 2 (build with the review-1 fixes; review 1 M1)

`specs\505-uniso-hfs-listed-track\probe\regress505.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -MainExe %TEMP%\tc509mainexe\Debug_x64\tandemcommander.exe -OutDir specs\509-uniso-flat-earlier-hfs\probe -Img366 %TEMP%\tc505img366 -Img367 %TEMP%\tc505img367`
(all 47 probes of 505's set, each with this build and right after with main's plug-in), in two parts:
`probe/regress_summary_round2.txt` (22:05 - 00:05, stopped by the 2 h limit of a background command in
`358_main`) and `probe/regress_summary_round2b.txt` (358 - 502 again). The interrupted `358_main` left the
key in its probe state: restored at 00:06 from its backup `tc358_backup.reg` (no copy of the program ran;
the state at the interruption exported to `%TEMP%\tc509_key_at_interrupt.reg` first) - identical, SHA-256
AB741BA6... = the state exported before the round.
Watcher `%TEMP%\tc509_watch.log` (every 3 s, every tandemcommander.exe outside this build and the main copy):
no foreign copy from 22:01 to 01:26.

Compared row by row (`cmp509.py`: every row's verdict, and the text of every row that does not pass, with
times, dates, pids and hashes masked): **47 pairs identical, 0 different**. Rows that do not pass, the
same in both builds and recorded by earlier features (505's tables): 330 RD-EXT / RD-REC / RD-ZERO /
UD-EXT / UD-TAG / XD-EXT; 334 S-RAW; 335 C-VCD / C-VCDREAL / M-FORM2 / S-VCD; 336 C-VCDCOV / M-FORM2COV /
S-VCDCOV / S-VCDCOV2 / S-VCDPART; 336f MF-FORM2COV; 337 the 20 synthetic-stream rows of 367; 352 R-ABS;
363 R-SIU; 366 C-F1SUB / C-MIXED / C-NOXA; 368 G-BIG (NOT DRIVEN, needs a 4 GB seed); 401 IS-HLINK /
IS-LOOP. No row that passes with main's plug-in fails with this branch's.

### Review 2 (independent agent, refute-first; previous findings given)

No MUST, no SHOULD. The reviewer re-ran saltests (660,382 / 0), iso509 with this build (its rows PASS, image
kept for R-FLAT / R-FLATV / R-FLATI, R-FLATQ deleted, registry identical) and with main's plug-in (R-FLAT,
R-FLATI FAIL - the defect), and compared all 47 regression pairs itself (only volatile texts differ: CPU
times, dates in a box, fixture volume dates, working set). M1 of review 1 confirmed closed.

- **N1** (done): the area's regression runner did not include 509's probe. `regress505.ps1` now runs
  `iso509_probe.ps1` as key `509` (with a comment that 505's own R-FLAT expects the pre-509 deletion).
  Checked: `regress505.ps1 -Only 509` -> `509: Rows: PASS 16, FAIL 0` (132 s), registry identical.
- **N2** (noted, pre-existing): the probe ignores the xorriso hybrids' known box "Cannot read sector
  #00000160." (the same with main's plug-in, 505's `$KnownBox`); a new box with the same text would not be
  seen. Not 509's.

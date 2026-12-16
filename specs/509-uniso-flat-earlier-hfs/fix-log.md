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

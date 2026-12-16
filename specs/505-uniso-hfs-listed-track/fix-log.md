# Fix log - 505-uniso-hfs-listed-track

Backlog item `iso-plug-in-hfs-files-are-read-from-the-track-their-catalog` - ISO plug-in: HFS+ files are
read from the track their catalog record index names.

Maintainer decision (binding): stability and security first, no regression - every case of *Expected*
measured before and after, the regression probes of the whole area, negative controls, an independent
review that re-runs the measurements; each result recorded here.

## Measurement before (HEAD 0ff74b6a, Debug x64)

Sites at HEAD: `src/plugins/uniso/isoimage.cpp` `CISOImage::UnpackFile` (`BYTE track =
GetTrackFromExtent(fp->Extent)`, then `Tracks[track]->FileSystem->UnpackFile`); `hfs.cpp`
`CHFS::ListRecord` (`filePos->Extent = recordIndex`); `udf.cpp` `CUDF::AddFileDir`
(`filePos->Extent = icb->Location + ExtentOffset`) and `CUDF::UnpackFile` (`fp->Extent - ExtentOffset`,
its own track's offset); `xdvdfs.cpp` (`filePos->Extent = de->StartSector`, volume-relative);
`udfiso.cpp` `CUDFISO::UnpackFile` (dispatch on `fp->Type` to `ISO` / `UDF` / `HFS` without a NULL check).

Reachability: Alt+F9 Unpack (`CPluginInterfaceForArchiver::UnpackWholeArchive` -> `CISOImage::ExtractAllItems`
-> `UnpackFile`), F5 / F3 from the panel (`uniso.cpp` `UnpackArchive` / `UnpackOneFile` ->
`CISOImage::UnpackFile`). Default configuration (UnISO on, "Show Session As Directory" on).

Probe `probe/iso505_probe.ps1` (new; seeds `probe/mkimg505.sh` in WSL Ubuntu - xorriso 1.5.6 and
genisoimage, both fetched without root into the home folder as features 322-500 did; NRG images and the
ISO 9660 relocation by `probe/img505.py`):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\505-uniso-hfs-listed-track\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <probe>\iso505_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before -Lib specs\098-long-path-overruns\probe\fix_probe_lib.ps1"
```

(the before run was made from a scratch copy of the same three probe files before the branch existed).
Result `probe/result_before.txt`: **PASS 10, FAIL 8** (rows R-SEED / R-UDF and the 8 END rows pass;
each RUN row but the two controls fails):

| Row | Before |
|---|---|
| R-SEED (control: one hybrid) | PASS, 704 files, image deleted |
| R-MIX (hybrid + audio track from 352, one session) | FAIL: 358 HFS+ files missing (m/e0344.., m/zz.txt - record index >= 352 -> the audio track), no box, image kept |
| R-MS (plain ISO 9660 3174 sectors + hybrid session 2) | FAIL: HFS+ a/one.txt = 4 zero bytes (session 1's sector 6), image DELETED; the HFS+ folder at the root instead of Session 02 |
| R-MS2 (hybrid A + hybrid B from 352) | FAIL: both HFS+ folders at the root; session 2's a/one.txt / top.txt = ONEA / TOPA, image DELETED |
| R-SAME (hybrid A + B tree under volume name TC505A) | FAIL: 704 of 1408 files, both HFS+ parts merged in "HFS (TC505A)", 88 overwrite questions, image kept |
| R-FLAT (ms2, session folders off) | FAIL: HFS (TC505B)/a/one.txt = ONEA, top.txt = TOPA, image DELETED |
| R-F5 (F5 of HFS (TC505B)\top.txt, folders off) | FAIL: TOPA |
| R-F5MIX (F5 of HFS (TC505A)\m\zz.txt) | FAIL: "Audio tracks cannot be extracted.", nothing copied |
| R-UDF (control: plain ISO + UDF hybrid session 2) | PASS, 5 files, image deleted |

The data-loss case the item feared is real: R-MS, R-MS2, R-FLAT write other data under the file's name,
count it as extracted and delete the image.

UDF: shares the trait (its `Extent` is meaningful only to the listing track's reader), but in well-formed
images the old rule lands on the listing track (R-UDF). Xbox: the same trait, no tool to make an image.

## Findings on the way

- F1 (severity 4): in "Session NN" mode `CUDFISO::ListDirectory` lists a session's HFS+ part at the image
  root (`sprintf(path, "\\HFS (%s)", ...)` overwrites the session prefix; the ISO 9660 / UDF / label-less
  HFS+ branches append). Two sessions with one HFS+ volume name merge (R-SAME). Fixed in this feature.
- F2 (severity 3): `CUDFISO::UnpackFile` dereferences `ISO` / `UDF` / `HFS` without a NULL check - a file
  routed to a hybrid track whose part of that kind did not open would crash. Fixed (refused).

## Analyze

speckit-analyze: CRITICAL 0, HIGH 0. C1 (MEDIUM): FR-002 names View (F3), the probe drives Unpack and F5 -
accepted: F3 extracts through `UnpackOneFile` -> `CISOImage::UnpackFile` as F5 does (`uniso.cpp`), so R-F5 /
R-F5MIX cover its path. T1 (LOW): "10 rows" = RUN rows, the probe's total counts END rows too - no change.

## Implementation

- `src/common/salisotrack.h` `SalIsoReadTrack` (new pure rule): an ISO 9660 file -> `SalIsoTrackOfExtent`
  (unchanged rule); any other file -> its listed track; -1 when there are no tracks or the chosen track is
  < 0, >= the track count or > 255.
- `isoimage.h`: `CFilePos::ListedTrack` (default -1), `CISOImage::GetOpenedTrack()`.
- `hfs.cpp` `ListRecord`, `udf.cpp` `AddFileDir`, `xdvdfs.cpp` (file add), `iso9660.cpp` `AddFileDir`
  (also the El Torito boot image entry, which goes through it): `ListedTrack = Image->GetOpenedTrack()`.
- `isoimage.cpp` `CISOImage::UnpackFile`: `int track = SalIsoReadTrack(...)`; `track < 0 || !OpenTrack(track)`
  -> the existing `Error(IDS_UNKNOWN_TRACK_TYPE)`, `UNPACK_ERROR`, before any file is created. The track is
  an `int` now (was a `BYTE` from `GetTrackFromExtent`; above 255 refused, no wrap).
- `udfiso.cpp` `CUDFISO::UnpackFile`: `fp == NULL` and a NULL part (`ISO` / `UDF` / `HFS`) refused with
  `Error(IDS_UNKNOWN_TRACK_TYPE)` (= `UNPACK_ERROR`) - F2.
- `udfiso.cpp` `CUDFISO::ListDirectory`: `\HFS (<name>)` built into `partPath`, made safe, appended to
  `path` - F1. In a single-session listing `path` is empty there, so the folder is the same as before.
- Not changed: `GetTrackFromExtent` (still used by `FileIsForm2`, feature 336's coverage and `CUDF::UnpackFile`'s
  per-extent track of the file data - disc addresses after the UDF reader's own mapping); the commented-out
  track code of `rawfs.cpp` / `xdvdfs.cpp`. No UI string, no plug-in API, no stored data.

## Checks

- Encoding guard `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- `.\build.cmd`: `BUILD SUCCEEDED` (the C4267 warnings of uniso are main's, the same lines in the main build).
- `saltests`: 660,059 checks, 0 failed (`TestIsoReadTrack_505`: 22 checks).
- clang-format (VS 2022 LLVM) `--dry-run` warnings per changed file equal main's (salisotrack.h 0, isoimage.cpp
  3, udfiso.cpp 0, isoimage.h 0, hfs.cpp 0, udf.cpp 4, xdvdfs.cpp 1, iso9660.cpp 6, saltests.cpp 1413) - no new.

## Measurement after

`probe/result_after.txt` (same command, `-Label after`): **PASS 18, FAIL 0** - every RUN row passes:
R-SEED 704 files deleted; R-MIX 704 files (was 346), kept (the audio track, 334); R-MS 705 files under
`Session 02\HFS (TC505B)`, one.txt = ONEB, deleted; R-MS2 1408 files, session 2 = B contents; R-SAME 1408
files in two folders, no question (was 704 + 88 questions + an END failure with 274 left open); R-FLAT
one.txt / top.txt = ONEB / TOPB; R-F5 TOPB; R-F5MIX zz.txt = ZZA; R-UDF 5 files. Registry restored, identical.

## Negative controls

- Rule mutants (`salisotrack.h` changed temporarily, `saltests` rebuilt, the header restored from a copy
  and rebuilt - `saltests` 0 failed again):
  - A: the sector rule for every file (`discAddress` ignored) -> **7 failed**;
  - B: no refusal (the range check removed) -> **4 failed** (listed track 2, -7, 256 and disc track 256;
    a listed -1 returns -1 by itself).
- The plug-in of main (`uniso.vcxproj` of a detached worktree of `main` at 0ff74b6a, Debug x64,
  `OPENSAL_BUILD_DIR=%TEMP%\tc505mainbuild`) placed into a copy of this build (`%TEMP%\tc505mainexe`):
  see *Regression probes* (iso505 `_main`).
- iso505 with main's plug-in (`probe/result_negative_main.txt`): **PASS 10, FAIL 8** - the same rows fail as
  in `result_before.txt` (R-MIX, R-MS, R-MS2, R-SAME + its END row, R-FLAT, R-F5, R-F5MIX); the probe catches
  the defect.

## Regression probes (maintainer decision: the whole area, before and after)

`probe/regress505.ps1` runs each probe through the hidden desktop: after = this branch's build
(`regress_<NNN>.txt`), before = the same build with main's `uniso.spl` (`regress_<NNN>_main.txt`, the
negative-control copy above). Per-row verdicts compared row by row - **identical in all 15 runs**, and the
text of every failing row identical too (times and dates masked):

| Probe | after | main | Note |
|---|---|---|---|
| 322 | 18 / 0 | 18 / 0 | |
| 329 | 14 / 0 | 14 / 0 | |
| 330 | 24 / 6 | 24 / 6 | RD-EXT, RD-REC, RD-ZERO, UD-EXT, UD-TAG, XD-EXT: feature 400 made the walk go on after an unreadable folder (`zlast/z.txt` extracted now) - 330's expectations predate it (400's fix-log) |
| 332 | 16 / 0 | 16 / 0 | |
| 333 | 20 / 0 | 20 / 0 | |
| 334 | 23 / 1 | 23 / 1 | S-RAW: 335's intended change (history of 335 / 336: "334 23 / 1") |
| 336 | 39 / 5 | 39 / 5 | the VCD coverage rows: 366 / 367 read Form 2 files 2324 bytes a sector and mark partial coverage - 336's expected contents predate them |
| 336 -FoldersOff | 5 / 1 | 5 / 1 | MF-FORM2COV, the same cause |
| 339 | 20 / 0 | 20 / 0 | |
| 349 | 10 / 0 | 10 / 0 | |
| 356 | 56 / 0 | 56 / 0 | |
| 366 (images `img366.py` from 335 reviewer 3's vcdimager data, `%TEMP%\tc505img366`) | 21 / 3 | 21 / 3 | C-MIXED, C-NOXA, C-F1SUB: 367's mixed-form reading (690,228 bytes vs 366's 608,256) |
| 368 | 24 / 0 (+1 NOT DRIVEN) | 24 / 0 (+1) | G-BIG needs `-BigSeed` (a 4 GB seed) - not run, as in 368's own regressions |
| 400 | 48 / 0 | 48 / 0 | |
| 500 | 8 / 0 | 8 / 0 | |

No row that passed before fails after. The failing rows are older features' intended changes that the
probes' expectations predate (each named in its feature's record); they are not this feature's, and the
features that changed them recorded it - no Inbox item.

## Review

### Review 1 (independent agent, refute-first)

- **M1 (MUST)**: the regression set missed probes that reach the changed code - UDF 358-364, 377, 378;
  Xbox 402; multi-session 340, 352-355, 365, 370, 499, 501, 502; other unpacks 327, 328, 335, 337, 338,
  367, 401, 403, 475, 484, 492. The reviewer ran 402 (10 / 0), 377 (12 / 0), 378 (22 / 0) on both builds
  and 358 (52 / 0) on the branch before the maintainer's program started. -> `regress505.ps1` extended
  with all of them (+ 367's `iso337_r367_probe`, key `337r`) and `-MainExe` (each probe right after with
  main's plug-in); results in *Regression probes, round 2* below.
- **S1 (SHOULD, severity 5 - fixed here)**: an ISO 9660 record whose disc sector lies in a track whose
  reader takes the number as its own (an HFS+-only track: a catalog record index; UDF-only; Xbox) was
  handed to that reader - another file's content written under the name. Fixed: `SalIsoTrackTakesDiscAddress`
  (`salisotrack.h`, reader kinds ISO 9660 / raw / audio / own; 6 `saltests` checks) and
  `IsoReaderKind(FSType)` in `isoimage.cpp`; `CISOImage::UnpackFile` refuses such a file (the existing
  `Error(IDS_UNKNOWN_TRACK_TYPE)`, `UNPACK_ERROR`, nothing written). Every type with an ISO 9660 part
  (CUDFISO / CISO9660, also fsUDF_HFS whose missing ISO part refuses by F2), fsData and fsAudio keep the
  sector rule. New probe row **R-XISO** (`ms4.nrg`: session 1 = hyb_a with every ISO 9660 descriptor wiped
  - `img505.py wipeiso`, sectors 16..128: xorriso keeps a copy of the set at sector 48 - so an HFS+-only
  track listed as `Session 01\TC505A`; session 2 = hyb_c whose `TOP.TXT` record points to sector 6 -
  `img505.py setext`):
  - before S1 (plug-in of commit 1a0d3333, built in a detached worktree `%TEMP%\tc505_s1pre`,
    `probe/result_xiso_before_s1.txt`): **FAIL** - `Session 02/ISO (TC505B)/TOP.TXT` written with
    **ONEA** (session 1's HFS+ record 6 = a/one.txt), no box, the image **deleted**;
  - main (`result_negative_main.txt`): FAIL - session 1's HFS+ tree in the wrong place, the image deleted;
  - after (`result_after.txt`): **PASS** - 1406 HFS+ files, TOP.TXT not written, one box
    "Unknown track type.", the image **kept**.
- **S2 (SHOULD, severity 7 - pre-existing, Inbox)**: with "Show Session As Directory" off only the last
  track is listed and earlier tracks are not marked left out (334's design for ISO 9660), so an earlier
  session's HFS+ / UDF part is lost when "Delete archive after unpacking" deletes the image (R-FLAT shows
  it, expecting HEAD's behaviour). -> Inbox item
  `iso-plug-in-earlier-session-hfs-lost-without-session-folders` (source `review:505`).
- **NOTE 1**: R-F5MIX's END row was flaky (a copy progress window still open when the first `Serve`
  ended). -> `Copy-Row` now serves until no window but the main one is left for 3 s (at most 60 s).
- **NOTE 2**: the new `Error` calls ignore silent mode - as the existing calls of the plug-in; recorded only.
- **NOTE 3**: T017 open - done at closing.

Checks after the S1 fix: encoding guard `TOTAL: 0 finding(s)`; `.\build.cmd` `BUILD SUCCEEDED`;
`saltests` **660,065 checks, 0 failed**. iso505 (with R-XISO and the new `Copy-Row`): after **PASS 20,
FAIL 0**; main **PASS 11, FAIL 9** (the 8 of before + R-XISO).

## Regression probes, round 2 (review 1 M1; build with the S1 fix)

`probe/regress505.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -MainExe %TEMP%\tc505mainexe\Debug_x64\tandemcommander.exe`
(images of 367: `img367.py %TEMP%\rev335c\data %TEMP%\tc505img367`, `-Img367`): every probe of the area whose rows
reach `CISOImage::UnpackFile` or a changed reader, each run with this branch's build and right after with main's
plug-in. Compared row by row (`%TEMP%\tc505_scratch\cmp505.py`: every row's verdict, and the text of every
failing row with times and dates masked) - **identical in all 32 pairs**:

| Probe | after | main | Failing rows (both builds) |
|---|---|---|---|
| 327 | 77 / 0 | 77 / 0 | |
| 328 | 20 / 0 | 20 / 0 | |
| 335 | 28 / 4 | 28 / 4 | M-FORM2, S-VCD, C-VCD, C-VCDREAL - 336's intended change, recorded since 336 (340, 351, 365 fix-logs) |
| 337 | 54 / 20 | 54 / 20 | the 20 synthetic-stream rows 367 recorded as its intended change (367, 368 fix-logs) |
| 337r (367's `iso337_r367_probe`) | 74 / 0 | 74 / 0 | |
| 338 | 24 / 0 | 24 / 0 | |
| 340 | 14 / 0 | 14 / 0 | |
| 352 | 21 / 1 | 21 / 1 | R-ABS - 365's intended change (FEATURE-HISTORY 365: "R-ABS now extracts both sessions and deletes the image") |
| 353 | 16 / 0 | 16 / 0 | |
| 354 | 28 / 0 | 28 / 0 | |
| 355 | 40 / 0 | 40 / 0 | |
| 358 | 52 / 0 | 52 / 0 | |
| 359 | 14 / 0 | 14 / 0 | |
| 360 | 50 / 0 | 50 / 0 | |
| 361 | 24 / 0 | 24 / 0 | |
| 362 | 34 / 0 | 34 / 0 | |
| 363 | 23 / 1 | 23 / 1 | R-SIU - expects 330's "the walk ends at the unreadable folder"; 400 made it go on (`ZLAST/Z.TXT` extracted), as 330's RD-* rows |
| 364 | 28 / 0 | 28 / 0 | |
| 365 | 22 / 0 | 22 / 0 | |
| 367 (`-ImgDir %TEMP%\tc505img367`) | 40 / 0 | 40 / 0 | |
| 370 | 16 / 0 | 16 / 0 | |
| 377 | 12 / 0 | 12 / 0 | |
| 378 | 22 / 0 | 22 / 0 | |
| 401 | 8 / 2 | 8 / 2 | IS-LOOP, IS-HLINK - 492 changed them by design and replaced them with `iso492_probe` (FEATURE-HISTORY 492) |
| 402 | 10 / 0 | 10 / 0 | (Xbox) |
| 403 | 16 / 0 | 16 / 0 | |
| 475 | 40 / 0 | 40 / 0 | (DMG) |
| 484 | 34 / 0 | 34 / 0 | (ISZ) |
| 492 | 12 / 0 | 12 / 0 | |
| 499 | 12 / 0 | 12 / 0 | |
| 501 | 24 / 0 | 24 / 0 | |
| 502 | 10 / 0 | 10 / 0 | |

No row that passes with main's plug-in fails with this branch's. Not run: 368's G-BIG (needs a 4 GB seed,
`-BigSeed`; NOT DRIVEN as in 368's own regressions) - single-track, one ISO 9660 file: `SalIsoReadTrack` gives
track 0 by both rules.

The 15 probes of the first round re-run with the S1 build (`regress_<NNN>.txt` overwritten; the `_main` files
of the first round kept - main did not change): **identical to main in all 15**, the same counts and failing
rows as the first-round table above. In all, **47 probe runs pair-identical**, no row that passes with main's
plug-in fails with this branch's.

### Review 2 (independent agent, refute-first)

No MUST, no SHOULD. Re-ran: iso505 on the branch build **20 / 0** (R-XISO: 1406 files, TOP.TXT not written,
one "Unknown track type." box, image kept); pre-S1 plug-in R-XISO **FAIL** (TOP.TXT = ONEA, image deleted);
main's plug-in R-MIX / R-MS2 / R-FLAT FAIL as recorded; `saltests` 660,065 / 0; encoding guard 0; clang-format
warnings equal main's; the 47 regression pairs' counts equal. S1 judged right and complete: all 15
`ETrackFSType` values mapped correctly; ISO 9660 records exist only on ISO 9660-kind tracks, so no legitimate
file is newly refused (`fsUnknown` / `fsAPFS` already failed in `OpenTrack`; `fsUDF` read the data sector as
a file entry - never a correct extraction). `ListedTrack` is always the track being listed (`ListTracks`
opens each track before `ListDirectory`). F1's buffers fit, F2 returns `UNPACK_ERROR`.

NOTEs (each severity 1-3; a round with only such findings closes the run - they go to the Inbox):
1. the UDF misrouting case is not shown on an image (well-formed images give the same track by both rules -
   R-UDF; only a crafted NRG would differ) - covered by `saltests` (`SalIsoReadTrack(2, false, 709, 0) == 0`);
   recorded;
2. only the `fsHFS` branch of S1 is probed (R-XISO); `fsUDF` / `fsXbox` by reading the code - recorded;
3. an ISO 9660 record pointing into an `fsXbox` track starting at sector 0 was read right before and is
   refused now (no real disc has that layout);
4. no reader-kind check of a non-ISO file against its listed track (a `.ccd` sidecar added or removed between
   listing and extraction changes the track table; the old rule had the same dependence);
5. "Unknown track type." describes the S1 refusal poorly.
NOTEs 3-5 -> Inbox item `iso-plug-in-file-not-checked-against-listed-track-reader` (source `review:505`,
severity 2).

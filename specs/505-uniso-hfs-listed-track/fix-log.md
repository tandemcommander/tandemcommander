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

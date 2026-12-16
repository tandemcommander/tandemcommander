# Closing report - 505-uniso-hfs-listed-track
Backlog item: iso-plug-in-hfs-files-are-read-from-the-track-their-catalog - ISO plug-in: HFS+ files are read from the track their catalog record index names
Outcome: closed

## What changed

- Every file the ISO plug-in lists records the track it was listed from (`CFilePos::ListedTrack`, set by
  the HFS+, UDF, Xbox and ISO 9660 readers from `CISOImage::GetOpenedTrack()`).
- `CISOImage::UnpackFile` picks the reading track by `SalIsoReadTrack` (`src/common/salisotrack.h`): an
  ISO 9660 record by the track its first sector lies in (the old rule), every other file (HFS+, UDF, Xbox)
  by its listed track. A track that cannot be told is refused with the existing "Unknown track type."
  message - nothing written, the file counts as not extracted, the image is kept.
- Review 1 (S1): an ISO 9660 record whose sector lies in an HFS+-only, UDF-only or Xbox track is refused
  (`SalIsoTrackTakesDiscAddress`, `IsoReaderKind`) - that reader took the sector number as its own and wrote
  another file under the name.
- Fixed on the way: F1 (severity 4) - in "Session NN" mode a hybrid track's HFS+ part was listed at the image
  root, and two sessions with one HFS+ volume name merged; now `Session NN\HFS (<name>)`. F2 (severity 3) -
  `CUDFISO::UnpackFile` dereferenced a missing ISO / UDF / HFS part; now refused.
- No UI string, no plug-in API change, no stored data, no public claim.

## Measurements (before / after, commands)

`specs/505-uniso-hfs-listed-track/probe/iso505_probe.ps1` through `tools\run_on_hidden_desktop.ps1`
(command lines in `fix-log.md`; crafted NRG images of xorriso ISO 9660 + HFS+ hybrids, an audio track,
a UDF session):

- before (HEAD 0ff74b6a): PASS 10, FAIL 8 - mixed-mode CD: 358 HFS+ files not extracted; two sessions: the
  later session's HFS+ files written with the first session's sectors (`one.txt` = 4 zero bytes) or with the
  first session's files (ONEA / TOPA), the image deleted; one volume name in both sessions: 88 overwrite
  questions; F5 of an HFS+ file: the wrong content or "Audio tracks cannot be extracted.".
- after: **PASS 20, FAIL 0** (10 RUN rows with R-XISO, each with its END row).
- R-XISO with the plug-in before the S1 fix: FAIL - `Session 02/ISO (TC505B)/TOP.TXT` written with ONEA,
  the image deleted; after: refused with one box, the image kept.
- main's plug-in (negative control): PASS 11, FAIL 9.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- `.\build.cmd`: `BUILD SUCCEEDED` (uniso's C4267 warnings are main's).
- `saltests`: 660,065 checks, 0 failed (`TestIsoReadTrack_505`: 28 checks); rule mutants: sector rule for
  every file -> 7 failed, no refusal -> 4 failed.
- Regression probes of the whole ISO area (maintainer decision): 47 probes (`probe/regress505.ps1`: 322, 327,
  328, 329, 330, 332, 333, 334, 335, 336, 336 -FoldersOff, 337, 337 (367's port), 338, 339, 340, 349, 352-356,
  358-368, 370, 377, 378, 400-403, 475, 484, 492, 499, 500, 501, 502), each with this build and with main's
  plug-in, compared row by row: **identical in all 47**. The rows failing in both are earlier features'
  intended changes that those probes' expectations predate (each named in `fix-log.md`).
- clang-format `--dry-run` warnings per changed file equal main's.

## Reviews (findings and what was done)

- Review 1: M1 (regression set missed probes of the area) - 32 probes added, all run before and after,
  identical; S1 - fixed (above), probe row R-XISO; S2 (severity 7, pre-existing: with "Show Session As
  Directory" off an earlier session's HFS+ part is lost when the image is deleted) - Inbox; NOTE 1 (flaky
  END row of the F5 probe) - `Copy-Row` serves until idle; NOTE 2 (refusal box ignores silent mode, as the
  plug-in's existing calls) - recorded; NOTE 3 (T017) - done at closing.
- Review 2: no MUST, no SHOULD; re-ran the measurement and the negative controls; five NOTEs of severity
  1-3 (unprobed UDF / Xbox branches recorded; a reader-kind check of non-ISO files, an Xbox corner case and
  the refusal wording) - Inbox.

## Owed to a person (the lines added to the release checklist)

- 1 check added to `manual-checks-owed-before-the-next-release`: a real mixed-mode / enhanced CD with an
  HFS+ part and a real multi-session Mac / PC hybrid disc image - unpack whole and copy one HFS+ file with
  F5; every HFS+ file with its own content, a later session's HFS+ part under its "Session NN" folder.
- The CHANGELOG entry below (no `## [Unreleased]` section exists; versions are the maintainer's).

CHANGELOG entry:

```text
- **The ISO plug-in extracted HFS+ files of a multi-track disc image from the wrong track** (feature 505):
  in a mixed-mode CD or a multi-session image (NRG, CloneCD) an HFS+ file was not extracted, or written with
  another session's data, and "Delete archive after unpacking" then deleted the image. Every file is now read
  by the track it was listed from; a file whose track cannot be told is refused and the image kept. A later
  session's HFS+ part is now listed under its "Session NN" folder. Still open: with "Show Session As
  Directory" off, an earlier session's HFS+ part is not listed.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- F1 (4): a hybrid's HFS+ part listed at the image root in "Session NN" mode (`CUDFISO::ListDirectory`).
- F2 (3): a missing hybrid part dereferenced in `CUDFISO::UnpackFile`.
- Review 1 S1 (5): an ISO 9660 record pointing into a track that does not read disc addresses.

## New Inbox items (slug - title)

- `iso-plug-in-earlier-session-hfs-lost-without-session-folders` - ISO plug-in: an earlier session HFS+
  part is lost when session folders are off (severity 7, review:505)
- `iso-plug-in-file-not-checked-against-listed-track-reader` - ISO plug-in: an extracted file is not
  checked against its listed track reader kind (severity 2, review:505)

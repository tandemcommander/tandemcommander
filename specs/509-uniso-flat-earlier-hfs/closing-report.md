# Closing report - 509-uniso-flat-earlier-hfs
Backlog item: iso-plug-in-earlier-session-hfs-lost-without-session-folders - ISO plug-in: an earlier session HFS+ part is lost when session folders are off
Outcome: closed

## What changed

- With the ISO plug-in's "Show Session As Directory" off (non-default), the listing of a multi-session image
  (NRG, CloneCD) shows only the last data track. An earlier track whose file system has a part no later
  session refers to - HFS+, UDF, APFS or Xbox, alone or in a hybrid - now leaves the listing incomplete, so
  a whole Unpack fails at its end and "Delete archive after unpacking" keeps the image. Before, the image was
  deleted with that session's files in it.
- Review 1 (S1, N1): an ISO 9660-only track is left out too when the listed last track has no ISO 9660 part
  (nothing can carry it), or when it lies after the listed track.
- Earlier ISO 9660-only sessions before a listed ISO 9660 directory: unchanged (the item's *Expected*;
  feature 334's design).
- Pure rule `SalIsoFlatTrackOutcome` and `SAL_ISO_PARTS_*` in `src/common/salisotrack.h` (saltests
  `TestIsoFlatTrack_509`); `FlatParts` and the flat branch of `CISOImage::ListTracks` in
  `src/plugins/uniso/isoimage.cpp`. Panel listing, F3 / F5, boxes, messages unchanged; no UI string, no
  plug-in interface change, no stored data, no network.
- Maintainer decisions: none (the item had none).

CHANGELOG entry (the tree has no `## [Unreleased]` section - it carries the prepared 0.6.1 - so the
maintainer adds it under the release's heading):

```text
- **With "Show Session As Directory" off, unpacking a multi-session disc image could delete it with an
  earlier session's files** (feature 509): when the ISO plug-in lists only the last session (a non-default
  option), an earlier session's HFS+, UDF, APFS or Xbox part is not shown - and Unpack with "Delete archive
  after unpacking" deleted the image with those files in it. Such an image is now kept and the unpack
  reports that not everything was extracted; so is one whose earlier ISO 9660 session cannot be reached
  through the last session. Still open: an earlier ISO 9660 session that the last session's ISO 9660
  folder tree does not include is still taken as included.
```

## Measurements (before / after, commands)

Probe (hidden desktop; crafted NRG images from 505's seeds + `mkimg509.sh`; the product key backed up and
restored identical every run):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\509-uniso-flat-earlier-hfs\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\509-uniso-flat-earlier-hfs\probe\iso509_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after-review1"
```

- Before (main at e983772a, 505's `iso505_probe -Only R-FLAT,R-MS`): R-FLAT extracts session 2's 704
  files and DELETES the image (session 1's 704 files lost).
- After: `iso509_probe` **PASS 16, FAIL 0** - R-FLAT (earlier hybrid HFS+), R-FLATH (HFS+ only), R-FLATV
  (UDF + ISO 9660), R-FLATI (ISO 9660 before an HFS+-only last session) KEPT; controls R-FLATQ, R-FLATS
  DELETED as before; R-MS2 (folders on) and R-F5 (one file) unchanged.
- Negative control, main's plug-in (`%TEMP%\tc509mainexe`): **PASS 12, FAIL 4** - exactly the four defect
  rows.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED`.
- `saltests` -> `660382 checks, 0 failed`; rule mutants: 10, 2, 6, 6 checks fail.
- Regression probes of the ISO area (`specs\505-uniso-hfs-listed-track\probe\regress505.ps1`, 47 probes,
  each with this build and main's plug-in): **47 pairs identical**; the rows that do not pass are the same in
  both and recorded by earlier features (fix-log, *Regression probes, round 2*). `iso509_probe` is now in
  that runner (key `509`).

## Reviews (findings and what was done)

- Review 1: no code MUST; M1 regression round incomplete (the maintainer's copies ran; round 2 run - 47
  pairs identical); S1 ISO 9660 track with no ISO 9660 directory listed - fixed (R-FLATI); S2 the Inbox
  item's severity - raised to 7; N1 track after the listed one - fixed; N2 505's R-FLAT comment - added;
  N3 accepted; N4 noted.
- Review 2: no MUST / SHOULD; re-ran saltests, the probe and its negative control, compared all 47 pairs;
  N1 the runner lacked 509's probe - added; N2 a known box the probe ignores (pre-existing) - noted.

## Owed to a person (the lines added to the release checklist)

None (every probe row was driven). The maintainer adds the CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Review 1 S1 / N1 (same mechanism as the item, fixed in its rule).

## New Inbox items (slug - title)

- `iso-plug-in-flat-listing-trusts-the-last-session-to-carry` - ISO plug-in: flat listing trusts the last
  session to carry earlier ISO 9660 sessions (decision, severity 7).

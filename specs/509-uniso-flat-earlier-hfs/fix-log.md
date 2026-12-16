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

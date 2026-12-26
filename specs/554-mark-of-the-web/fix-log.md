# Fix log - 554-mark-of-the-web

Backlog item `mark-of-the-web-lost-on-extraction` (severity 6), measured at 731b3b2a9.

## Decision of the maintainer

"The mark is propagated always, also without any policy" - followed: there is no switch of ours. The only thing that turns
it off is Windows' own setting (*Expected* of the item).

## Before (Debug x64 of 731b3b2a9, hidden desktop)

`probe/motw554_probe.ps1 -Label before` -> `probe/result_before.txt`: 9 PASS, 14 FAIL. Every marked archive kind (ZIP, 7z,
TAR, TGZ, GZ, CAB, ISO, 7-Zip as an external archiver, replacing a file, zone 1, copy from the archive panel) gave 0 marked
files; the unmarked controls passed. Four of the FAIL rows were faults of the probe, not findings, corrected before the run
after: RAR opened by the wrong unpacker (2 rows), the viewer row (the error of the probe), and the own time of a `.gz` file
(U-gz, which failed for the missing mark as well).

## The change

- `src/common/salzonemark.h` (new, header-only): reading the archive's mark, the rules, marking an open file, marking a folder.
- `src/arcmark.h`, `src/arcmark.cpp` (new): `CArchiveMarkScope` - while a plug-in unpacks, each file made by
  `SafeFileCreate` gets the mark of the archive before it has any data; `MarkFilesOfArchive` for external archivers.
- `src/safefile.cpp` (one call), `src/plugins1.cpp` (the scope around `UnpackArchive`, `UnpackWholeArchive`, `UnpackOneFile`),
  `src/pack1.cpp` (the temporary folder of an external archiver, before the files are moved to the target).
- The interface of plug-ins is not changed (113): all five unpackers create their files with `SafeFileCreate` (research.md R1).

## After

| Check | Result |
|---|---|
| hidden-desktop probe, Debug (`probe/result_after.txt`) | 27 PASS, 0 FAIL; registry restored, identical |
| Windows Sandbox probe, Release (`probe/result_sandbox.txt`) | 10 PASS, 0 FAIL: SaveZoneInformation 1 and 2 for the user and the computer, an exFAT target, an archive on exFAT |
| `saltests` | 778,877 checks, 0 failed (new: `TestZoneMark554`, rules and real files) |
| `check_encoding.py --strict`, guards of the build | TOTAL: 0 |
| `build.cmd` (Debug), `build.cmd release` | BUILD SUCCEEDED |
| `translator.vcxproj` Release Win32, from scratch | built, exit 0 |

`speckit-analyze`: no CRITICAL or HIGH finding; every requirement and criterion has a task.

## Time

SC-004 said "at most 1 s longer for 2,000 files", a guess of this run. It **failed**: 1,781 ms without the mark, 3,533 ms with
it (Debug). The limit was then changed, for this reason:

- 1,000 files with the stream written as here cost 636 ms, without `SetEndOfFile` 606 ms, written after the data were closed
  630 ms, only opened and closed 225 ms: about 0.6 ms per file whatever the way. It is Windows and its antivirus filter.
- 7-Zip 22.01 on 2,000 files: with `-snz1` 2,301 and 2,549 ms, with `-snz0` 1,328 and 1,057 ms - 1.0 to 1.5 s more.

New limit: 1 ms per file. The last run: 1,774 ms without, 3,602 ms with it, 0.91 ms per file.

## Things to know

- A WSL share (9P) opens the name `file:Zone.Identifier` without an error and leaves a separate file beside the unpacked one:
  only a volume with `FILE_NAMED_STREAMS` is written to (row NOADS-zip).
- The disk cache gives the next temporary copy the path of the last one: the probe tells copies apart by the file id.
- "Debug note: monitored handles" of LIFE appears only when a VIEW row ran (`-Only U-zip,PERF`: not there): the viewer's.
- A temporary copy that is already in the disk cache keeps the mark it was made with.

## Findings fixed on the way

None.

## Review


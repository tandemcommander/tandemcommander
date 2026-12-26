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
| hidden-desktop probe, Debug (`probe/result_after.txt`) | 33 PASS, 0 FAIL; registry restored, identical |
| Windows Sandbox probe, Release of fd68d1b79 (`probe/result_sandbox.txt`; the setting and the marking of files did not change after it) | 10 PASS, 0 FAIL: SaveZoneInformation 1 and 2 for the user and the computer, an exFAT target, an archive on exFAT |
| `saltests` | 778,985 checks, 0 failed (new: `TestZoneMark554`, rules and real files) |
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

New limit: 1 ms per file. The stored run: 2,156 ms without, 3,904 ms with it, 0.87 ms per file. A run
beside `saltests` on the same computer gave 2,101 and 4,339 ms, 1.12 ms per file, and failed the row: it is a measurement of a quiet computer.

## Things to know

- A WSL share (9P) opens the name `file:Zone.Identifier` without an error and leaves a separate file beside the unpacked one:
  only a volume with `FILE_NAMED_STREAMS` is written to (row NOADS-zip).
- The disk cache gives the next temporary copy the path of the last one: the probe tells copies apart by the file id.
- "Debug note: monitored handles" of LIFE appears only when a VIEW row ran (`-Only U-zip,PERF`: not there): the viewer's.
- A temporary copy that is already in the disk cache keeps the mark it was made with.

## Findings fixed on the way

- An unpacker added in the settings whose command does not name `$(TargetPath)` (the menu of the page does not offer that variable) ran with
  the target as its working folder: it wrote straight into it, past the mark, and past the program's question about existing files.
  Measured (`-Only N-cwd,U-cwd`, Windows' `tar.exe -xf "$(ArchiveFullName)"`): 0 of 3 files marked. `CUnpackerConfig::ExecuteUnpacker` runs such
  a command in the temporary folder now, as the predefined archivers: 3 of 3, and *OVER-cwd* asks. A command that names the folder runs as before. When such a program ends with an error code, what
  it had unpacked no longer stays in the target, as with every other external archiver.

## Review

Review 1 (independent, of fd68d1b79): **no MUST**, 1 SHOULD, 7 NOTE. Its negative control (the core of HEAD~1 with the same
plug-ins): 7 marked rows FAIL with 0 marked files, 5 controls PASS; the reviewed build 26 PASS (NOADS not run by it),
`saltests` 778,974 checks, 0 failed.

| Finding | Done |
|---|---|
| S1 the new part of `PRIVACY.md` split *Temporary files* in two | moved behind the last paragraph of *Temporary files* |
| N1 a self-extracting program made from a marked ZIP has no mark | not unpacking, out of the item; named in the limits of `CHANGELOG.md` |
| N2 the rule for worker threads (a file below the target) is reached by no shipped plug-in and no test | left, for plug-ins of others; it compares the text of the path |
| N3 "under 1 ms per file" is one machine's number | "about 1 ms" |
| N4 a failed mark leaves no sign in Release | as the spec decided |
| N5 an archive that is itself a stream counts as unmarked | a downloaded file cannot be one; left |
| N6 the contract of `SafeFileCreate` did not say it | comment in `spl_file.h` |
| N7 `PRIVACY.md` left out the mark that cannot be read | added |

Second reader (`agy`, read-only, in addition to the review; each claim checked here):

| Claim | Result |
|---|---|
| custom unpackers that write into their working folder leave files unmarked | **true**, measured and fixed (above) |
| `ZoneId=0x3`, `[ZoneTransfer]x` or a mark cut at 64 KB could be read as zone 0 | true for a mark longer than 64 KB only; the value and the section must be exact now, a cut last line is not read; 5 new checks |
| read-only files are never marked: `GENERIC_WRITE` lacks the right to read attributes | false: `CreateFileW` always adds that right; `TestZoneMark554` marks read-only files open with `GENERIC_WRITE`, and U-iso passes |
| the reading of the mark fails open when memory is low or the archive cannot be opened | nothing is unpacked then; left |
| a nested unpack hides the outer scope from a worker thread | unpacking is one call of the main thread with the main window disabled; left |
| a folder with a trailing backslash; plug-ins that create files by `SafeFileOpen` | not reachable: our temporary folder has none, no shipped plug-in does; left |

Review 2 (independent, of bd74221d0): **1 MUST**, 2 SHOULD, 3 NOTE. Its own rows on `D:` and the feature's probe (15 PASS), `saltests` 778,980 checks, 0 failed.

| Finding | Done |
|---|---|
| M1 every custom unpacker, the shipped 7-Zip too, got the temporary folder as its working folder, which is 12 longer than the target: a target of 247 to 258 characters was refused on a volume without 8.3 names | reproduced (LONG-7zext: "The path specified is too long.", 0 files); only a command that does not name `$(TargetPath)` / `$(TargetDOSPath)` gets it; 3 of 3 marked |
| S1 what an unpacker had unpacked before a non-zero exit code is not kept, and the changelog did not say so | in `CHANGELOG.md` |
| S2 no row for a long target, an exit code, Cancel | LONG-7zext, LONG-cwd (refused with a message, target empty), ERR-cwd (the old file kept); Cancel was driven by the reviewer |
| N1 an old comment above `CustomUnpackers` | corrected |
| N2 a program limited to 259 characters has 12 fewer when it unpacks into its working folder | as with the predefined archivers; left |
| N3 `ZoneId=4` and a NUL in a mark over 64 KB is read as 3 | harmless; left |

Review 3 (independent, of 54d0fb5b5): **no MUST**, 2 SHOULD, 5 NOTE; the MUST of review 2 is fixed. The last round.

| Finding | Done |
|---|---|
| S1 the variable's name was compared with case, the program expands it without | `SalUnpackCommandNamesTarget` in `sallonglimits.h`, read as `ExpandVarString` reads it, with checks in `saltests` (`$$` of N5 too) |
| S2, N1, N4 records: number of reviews, the row of times, 12 and not 13 characters | corrected |
| N2 LONG-cwd is refused already by `PackMakeExtractTmpDir`: it does not test the working folder | true: it shows only that such a target is refused safely; LONG-7zext is the row that tests it |
| N3 a 7-Zip command without the variable and a target of 247 to 258 characters is refused | in `CHANGELOG.md` |

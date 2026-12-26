# Fix log - 555-custom-unpacker-as-before

Backlog item `custom-unpacker-with-a-bare-archive-name-unpacks-nothing` (severity 5), a regression of feature 554, measured at 28cbc3956.

## Decision of the maintainer

"Everything has to be repaired and working ... feature 554 must not cost anything that worked before it" - followed: a command that does not name its
target runs exactly as before 554.

**Deviation from *Expected*, for the maintainer to judge.** *Expected* also asks that "existing files are asked about" and that "an existing file is still never
replaced without the question". For commands that do not name `$(TargetPath)` this is **not** so any more: the program the user added decides about existing
files by its own switches, as in 0.7.0 and every version before. The question came with 554, which ran such commands in a temporary folder - and that folder is the cause of
the regression and of the further differences below, so both cannot hold for every command. The decision goes before *Expected* (rule 3.0 of the skill). 554 is not in any
released version. The questions stay for commands that name the target, the predefined archivers and plug-ins; a user who wants them adds `$(TargetPath)` to the command.

## Measured before the fix

New rows of `specs/554-mark-of-the-web/probe/motw554_probe.ps1` (its `.DESCRIPTION`): 21 commands without `$(TargetPath)` against five targets, long targets, an
error code, Cancel. Debug x64, hidden desktop. `probe/result_before554.txt` (731b3b2a9), `probe/result_before555.txt` (28cbc3956).

| Case | before 554 | 554 |
|---|---|---|
| bare name, target empty or the archive's folder | 3 of 3 files, no mark | 0 files, "Exit code 1" |
| the same into another folder | error | error |
| full name, path + name, short full name | 3 of 3, no mark | 3 of 3, marked |
| a program that ends with code 1 | 3 of 3 kept | 0 kept |
| Cancel after the files were unpacked | 3 of 3 kept | 0 kept |
| 7-Zip without the variable, target of 250, 257, 258 characters | 3 of 3 | refused, "The path specified is too long." |
| another program, target of 250 characters | refused | refused |

A fault of the probe: rows `old` pressed End, which chose `doc554.txt` and not the archive; corrected after the first run of 731b3b2a9, so those rows of
that file say nothing.

## The first design, dropped

A temporary folder with the command rewritten (`../` or `..\` before the bare name, `-o"$(TargetPath)"` for 7-Zip, a folder named `~A`, what an error or Cancel left
moved). It passed 109 of 116 rows on the first run, the other 7 were faults of the probe. A second reader (`agy`, read-only) then named 22 cases against it. They were checked in the
code; the first answer (a second run in the target after a failure, more rules on the text) grew with every case. The session that supervises the batch proposed to run the command
as before 554 and to carry the mark over afterwards; that removes the cause and was taken.

| Point of the second reader | First design | Now |
|---|---|---|
| 1 `..` used for output or cleanup leads one folder lower | true | as before 554 |
| 2 a name in the archive equal to that of the temporary folder | true, 1 in 16 for `~0` to `~F` | no such folder |
| 3 the bare name put into a shell variable or joined with `$(ArchivePath)` | true | as before 554 |
| 4 only newer, skip, rename (`-u`, `-n`, `-aou`, `patch`) do not see the existing files | true | as before 554 |
| 5 a detached program (`start`) loses its folder | not so: the job of the run ends it with the command since 084, measured on 731b3b2a9 | as before 554 |
| 6, 19, 20 the place of `-o` in a 7-Zip command | only for `$(SevenZipExecutable)`: a space missing after the program, `-o"v1..2"` | the command is not changed |
| 7, 11, 17, 18 quotes, brackets, prefixes around the name | true for some (`\"$(ArchiveFileName)\"` in `bash -c`) | the command is not changed |
| 8 list files, scripts, `*.zip` given by a relative name | true | as before 554 |
| 9, 10, 21, 22 `/` or `\` | true for some | the command is not changed |
| 12 the name inside a shell's `$( )` | not so: such a text never expanded | - |
| 13 `..\$(ArchiveFileName)` with a target below the archive | true | as before 554 |
| 14 paths 3 to 6 characters longer | true | as before 554 |
| 15 the 128-character limit | the check measured the user's command | the command is not changed |
| 16 `\"` in a 7-Zip command | true | the command is not changed |

## The change

- `CUnpackerConfig::ExecuteUnpacker` (`src/packers.cpp`): every command runs as at 731b3b2a9 - the same call of `PackUniversalUncompress` with the target as the working folder.
  `src/pack1.cpp` is as 554 left it. Around a command that does not name its target there is a `CArchiveTargetWatch`.
- `CArchiveTargetWatch` (`src/arcmark.cpp`): reads the archive's mark (with the Windows setting of 554) before the run; without one it does nothing.
- `CSalZoneWatch` (`src/common/salzonewatch.h`, new): what a program writes into a folder while it runs gets the mark - by the reported changes, or by a search for
  changed files when those are lost (`research.md` R2).
- `CHANGELOG.md`: the limits that are gone removed, the ones that hold named.

## Limits

- A file another program writes into the target folder while the unpacker runs gets the mark as well.
- What a program writes outside the target folder gets no mark: as before 554.
- The files are in the target without the mark until the program has ended.
- When the system loses the changes (a full buffer) the folder is searched whole, and a file the program only renamed cannot be told from a new one; nor can one it moved into a new folder.
- A file overwritten through a memory mapping with the same size, or whose change time a program sets back, may be missed; no unpacker is known to do so.
- 16,000 files took 3.4 s on a local disk, 8,000 files 24 s over loopback SMB (review 1), without a window.

## Review

**Review 1** (independent, refute-first, stand-alone programs around the header, real tar / 7-Zip / PowerShell): the run itself equals 731b3b2a9. Two MUST, both on what gets the mark.

| Finding | Severity | Done |
|---|---|---|
| M1 the watch replaced a stricter mark, or the mark of another download that ended in the folder | 5 | a file whose own mark has the same or a higher zone is left alone; `TestZoneWatch555` |
| M2 the user's old file that the unpacker only renames (`7z -aot`, `tar --backup`) got the mark | 4 | renames and moves are followed; `TestZoneWatch555`, probe row `X-aot` |
| S1 the watch lasted until the error message was closed | 4 | `PackExecute` ends it with the program |
| S2 `CHANGELOG.md` did not say plainly that the program does not ask | 3 | said, with the way to be asked |
| S3 the tests missed links, removals | 3 | junctions (also in a new folder), renames, other marks added |
| S4 no GUI run of the fixed build yet; the program gone during a probe | - | the run was spoilt by a fault of the probe (below); its program was ended by this session so that the probe ended and restored the registry |
| N1, N2, N4, N5 | 2 | *Limits*; FR-005 made exact |
| N3 no time limit while a read of the folder is cancelled | 2 | left: the buffer belongs to the system until then |
| N6 comments in `saltests.cpp` | 1 | put right |

**Review 2** (independent, stand-alone programs, Windows' tar, Git's tar, 7-Zip, bash): the run equals 731b3b2a9, no further difference. One MUST, in the fix of M1.

| Finding | Severity | Done |
|---|---|---|
| M1 a damaged mark a file brings with it (a WIM holds such streams, 7-Zip restores them) counted as the Internet and kept the archive's mark away; Windows reads it as a local file | 6 | a file's own mark counts only when Windows reads it for certain (`SalZoneOfValidText`), anything else is replaced; 14 texts in `TestZoneWatch555` |
| S1 a file deleted and one of the same name moved in from elsewhere counted as a move | 4 | the file numbers of the changes decide (`ReadDirectoryChangesExW`); without them it is new |
| S2 `PRIVACY.md` did not say what the watch marks | 3 | said |
| N1 the watch ran during questions before the start | 3 | it starts right before the program; the message that a program could not be started is still inside |
| N2 the user's old file moved into a new folder is marked | 2 | left, in the header comment and *Limits* |
| N3 no test that "new" goes along with a move | 2 | a folder from elsewhere renamed in the target |

## Faults of the probe met on the way

- The rows `old` first pressed End and chose `doc554.txt`; then the file after `..`, which was a folder in some rows. Now the first file after the folders is chosen.
- The rows `start` expected files: 731b3b2a9 unpacks none either (the job of the run).

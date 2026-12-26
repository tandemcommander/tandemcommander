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

## After

On the final code of the program (f1e567749; only tests and texts changed later), Debug x64, hidden desktop; commands: `quickstart.md`. `probe/result_after.txt`, `probe/result_before554.txt` (two runs of 731b3b2a9: the second one repeats the rows whose
expectation was corrected; every FAIL there is a missing mark, the files are unpacked).

| Check | Before 554 (731b3b2a9) | Before the fix (28cbc3956) | After |
|---|---|---|---|
| 554 probe whole, 163 rows | all files, no mark | the table above | PASS 163, FAIL 0 |
| bare name, target empty or the archive's folder | 3 of 3, 0 marked | 0 | 3 of 3, 3 marked |
| 7-Zip without the variable, 250, 257, 258 characters | 3 of 3, 0 marked | refused | 3 of 3, 3 marked |
| exit code 1, Cancel | 3 of 3 kept, 0 marked | 0 kept | 3 of 3 kept, 3 marked |

| Older probe | Result |
|---|---|
| 204 unpack into a short-name folder | PASS 22, FAIL 0 |
| 176 pack over an existing file | PASS 12, FAIL 0 (paste rows not driven: no clipboard there) |
| 153 changed archive member | every verdict PASS |
| 113 read error in a ZIP | 37 PASS, 0 FAIL |
| 093 command line | PASS 63, FAIL 0 |
| 524 byte limits | PASS 79, FAIL 0 (before: 2 FAIL, see *Findings fixed on the way*) |

`saltests` 779,194 checks, 0 failed; with the fix of review 4 S1 or of N1 taken out 1 fails each. `build.cmd` BUILD SUCCEEDED, `translator.vcxproj` (Release, Win32) from scratch exit 0.

## Limits

- A file another program writes into the target folder while the unpacker runs gets the mark as well.
- What a program writes outside the target folder gets no mark: as before 554.
- The files are in the target without the mark until the program has ended.
- When the system loses the changes (a full buffer) the folder is searched whole, and a file the program only renamed cannot be told from a new one; nor can one it moved into a new folder.
- A file written through a hard link that lies outside the target gets no mark (the program wrote outside the target).
- With several threads that rename folders into each other and delete at once, Windows can leave out the change that a moved folder has arrived (review 5: 3 files in 4,200 random runs).
- A file overwritten through a memory mapping or a handle with a frozen write time with the same size, or whose change time a program sets back, may be missed; no unpacker is known to do so.
- A file of the user's moved out of the target, changed there and moved back while the program runs is taken for a plain move and gets no mark.
- The same for a file of the user's with two hard links, written through one that is deleted then: the other one gets no mark.
- Some of the user's own files can get a mark they need not have: old files moved to another folder while another thread writes there (3 to 5 of 2,500), every such move on a network folder, a
  backup made as a hard link; and everything the program renamed when the folder is searched (also after a short 8.3 name was met). A mark too many, never one too few.
- On a network folder the changes come without file numbers: a rename is told by its place among them, so another deletion reported right between the old and
  the new name can hide a new file (review 3 met up to 2 of 3,000 with two threads deleting on purpose).
- A file's own mark of 4,096 bytes or more is replaced by the archive's, whatever its zone.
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

**Review 3** (independent, stand-alone programs, real tar, 7-Zip, bash, a loopback network folder, about 2,600 random marks compared with Windows): the run equals 731b3b2a9,
no user data can be lost. Two MUST.

| Finding | Severity | Done |
|---|---|---|
| M1 a rename that changes only the letter case (`tar -xf a.tar & ren Pkg pkg`) dropped the mark of a whole new folder: Windows reports it as removed, old name, new name | 6 | what is known of an entry that goes is kept by its file number and name (`Gone`); the third event finds it. Four cases in `TestZoneWatch555` |
| M2 a mark with a control character before `[x]` or `ZoneId` counted as valid, Windows reads it as local | 5 | any control character, and any line that does not start with a letter, makes a mark damaged; 9 texts in `TestZoneWatch555`. 2,226 random texts we take for valid: 0 read otherwise by Windows |
| S1 with several threads a deletion between the old and the new name made a new file an old one (19 to 23 of 3,000) | 4 | the file number decides for a rename too; 0 of 3,000 in 4 runs, 0 of 1,500 in `TestZoneWatch555` |
| S2 tests for the above | 3 | added |
| N1 a very long own mark, N2 a file moved out and back | 2 | *Limits* |
| N3 an aborted call did not count as lost | 1 | it does |

The reviewer's own programs, repeated with the changed header: 41 of 42 cases good, the one left is N2.

**Review 4** (independent; 3,700 more marks compared with Windows, negative controls, memory running out, short names, network folder): **no MUST**, no further difference from
731b3b2a9, no loss of user data.

| Finding | Severity | Done |
|---|---|---|
| S1 a subfolder moved out of a folder unpacked aside and moved in counted as the user's old one | 4 | an entry below a new folder is new, also when something in it changed; `TestZoneWatch555`; 7-Zip with the reviewer's command: marked |
| S2 a rename by a short (8.3) name dropped the mark, the changes are kept by the long name | 4 | a name that can be a short one: the folder is searched (`SalZoneHasShortName`); 13 names and a real rename in `TestZoneWatch555`; tar with the reviewer's command: marked |
| N1 what is known of an entry that was gone was used again after it had come back | 2 | then the folder is searched; both cases of the reviewer good |
| N2 marks on the user's own files | 2 | *Limits* |
| N3 memory running out could leave `Finish`, or leave files unmarked without a word | 1 | 102 points of failure: 0 let the exception out, 0 silent |

The programs of reviews 3 and 4, repeated on a local disk with and without short names and on a loopback network folder: what is left is in *Limits*.

**Review 5** (independent, on the final code; 2,400 random runs with one thread and 4,200 with several, local and over the network, real tar and 7-Zip with real short names, 147 points where the
memory runs out, 2,400 start and finish cycles): **no MUST**, the run equals 731b3b2a9, no loss of user data. With 50,000 files of the user in the target the search takes 40 to 222 ms on a local
disk, up to 2.9 s over the network; usual archives do not cause one.

| Finding | Severity | Done |
|---|---|---|
| S1 the test for S1 of review 4 passed with the old header too | 3 | the change of the folder itself is made before the last move; negative control below |
| N1, N2, N3 a frozen write time, a hard link from outside, a change Windows leaves out | 2, 1, 2 | *Limits* |
| N4 `PRIVACY.md` did not say that a file only renamed can get the mark | 1 | said |
| N5 no test of the search after an entry came back | 1 | added; the long comment line stays |

Its random test left one folder on the maintainer's drive D: that Windows refuses to delete (`D:\tc555rev5_z`, an entry whose name holds backslashes); nothing of the program makes such a name.

**Found while fixing review 3:** the header of review 2 did not compile in the core at all (`ReadDirectoryChangesExW` is in the headers only for Windows 10 1709 and newer, the core is compiled
for an older version), only in `saltests`; the full build after review 2 was still to come. The function is now taken by its name.

## Findings fixed on the way

- **Debug build, Dark theme: a second start that hands its folder to the running program stopped at "monitored handles remained opened" (27).** Severity 2, older than 554: rows
  `HAND-SHORT` and `HAND-C600` of the 524 probe FAIL in the same way on 731b3b2a9 and on 71c428697. The brushes the splash screen makes in Dark were not released when the program ends before its
  own graphics. A Release build has no such check and showed nothing. `ReleaseThemeGraphics()` at that exit (`src/salamdr1.cpp`); the rows: PASS 4, FAIL 0.

## Faults of the probe met on the way

- The rows `old` first pressed End and chose `doc554.txt`; then the file after `..`, which was a folder in some rows. Now the first file after the folders is chosen.
- The rows `start` expected files: 731b3b2a9 unpacks none either (the job of the run).

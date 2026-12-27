# Fix log - 557-mark-without-freeze

Backlog item `window-freezes-while-unpacked-files-get-the-mark` (severity 5), found by the verification of features 554 and 555; measured at 618b2aaa3.

## Decisions of the maintainer

This is the record of two runs: 556 (2026-12-26 and 27, stopped after ten reviews; everything down to *Why the run stopped*) and 557 (the section
*The second run* at the end). 557 took over the work of the branch `556-mark-without-freeze` (tip 530d89294); names with 556 became 557, commits are those of that branch.

"Everything has to be repaired and working" and "It does not matter when the work ends; ... stability and
security come first" (2026-12-26). Followed: every point of *Expected* has a change and a measurement below. What cannot be told at all (who wrote a
file; the folder a program computes for itself) is on the safe side where possible - the file gets the mark and the wait window says so. The item's text also has "a documented
limitation is not a repair"; the session that wrote it down corrected during this run that this clause is its own wording, not the maintainer's.

## Measured before the change

`probe/mark557_probe.ps1`, Debug x64 of 618b2aaa3, hidden desktop, 8,000 files of 200 bytes in 8 folders; local = `%TEMP%`, network =
`\\localhost\C$`. `probe/result_before.txt`, rows whose probe was wrong in it: `probe/result_before_rows_corrected.txt` (1,000 files).

| Row | before | after |
|---|---|---|
| cwd (command without `$(TargetPath)`), local: longest time the window does not answer / whole | 11,483 ms / 14.9 s | 6 ms / 7.0 s |
| tp (with it), local | 8,921 ms | 14 ms / 6.9 s |
| 7z (predefined archiver), local | 8,898 ms | 18 ms / 9.2 s |
| cwd, network | 64,439 ms / 89.2 s | 7 ms / 39.9 s |
| tp, network | 32,440 ms / 53.5 s | 18 ms / 35.2 s |
| 7z, network | 29,710 ms / 75.1 s | 14 ms / 62.7 s |
| zip (plug-in), local / network, 1,000 files | 22 / 22 ms; 1.9 / 8.0 s | with 8,000 files: 36 / 42 ms; 13.9 / 68.0 s |
| four files another program wrote meanwhile | marked, nothing said | marked, the wait window says it |
| through a junction of the target | 1 of 3 marked | 3 of 3 |
| to a folder the command / its batch file names | 0 of 3 | named by the command 3 of 3; known only to the batch file 0 of 3 (stated) |
| files that deny writing a stream | 0 marked, no message | one message with the number |
| Cancel, a file that does not open | not possible | ends 0.6 s / 0.4 s after it, one message with the number |

## The design

`research.md` R1 to R6. A worker thread (`CArchiveMarkRun`, `src/arcmark.*`) lives from before the program starts to the end of the marking; the wait window of
the archiver stays, answers and has a working Cancel. The rules are header-only and tested without the GUI: `salzonework.h` (progress, threads, walk),
`salzonewatch.h` (what changed), `salcmdpaths.h` (paths a command names), `salzonerun.h` (one run).

Rejected by measurement or reasoning (R1): marking the unpacker's process by a group in its token (stays on the files), the change journal (administrators only),
a watch of the whole disk (every program's files) - this one was taken after review 3, with the measurement given there.

## Findings on the way

- A `ReadDirectoryChangesW` call ends when the thread that issued it ends: one thread for both steps.
- On a local disk the marker files of 555 are not needed: the pending read is cancelled and the rest read; the target's folder time is no longer touched by them.
  On a network the time of the server is still asked by one file; the time of the folder is put back.
- The program makes and removes its own `PACK*.tmp` folder in the target in every version, also when the unpacker cannot be started: the time of the target
  moves without any mark too. The row *TIMES* compares both; point 6 of the item (folder times) is otherwise confirmed as a fault of the older tool: the stored
  times are on the disk, 4 of 4, local and network.
- A file in the temporary folder was named by that folder in the message, which is gone when the user reads it: the name below the target is told.
- An abandoned thread could end before it was told to remove the temporary folder: it is let go only when the run is over.

## Removal of the temporary folder

It ran on the main thread and followed links: a junction an unpacker made in the temporary folder led the removal out of it. Now, when the unpack is cancelled while the files get the mark or before the
program runs, every folder is opened by handle without
following a link, the final path of the open handle has to be below the temporary folder, and what is deleted is deleted by that handle (`SalZoneRemoveFolder`).
`TestZoneRemove557` covers junctions, folder and file symlinks and read-only files, local and over `\\localhost`; negative control: the older removal with the same test
fails 4 checks. After any other end the older `RemoveTemporaryDir` removes the folder as before; it takes a link away as a link since 212. `TestZoneRemoveRace557` exchanges a folder for a junction to the user's files after it was listed and before its files are deleted: 200 of 200 files
stay; negative control, the same code without the check of the final path: 0 of 200.

## ReFS

A change of letter case only is reported there without the new name and with file number 0. The two halves of a rename are counted: not equal at the end = the
watch does not know everything and the folder is searched by time. With number 0 a second rename or removal inside an open rename does the same.

The Sandbox after review 4 showed more: ReFS does not know `ReadDirectoryChangesExW` at all (error 1), so there every change comes without a number and without attributes. Two rules leaned on
them: what was moved out of a place was not followed (now a removal and, as the next report, an entry of the same name in another folder are a move), and a file made in a folder that may not be
listed was a failure (now it is asked by itself). Two more checks failed only because the tests ran without a pause between two runs.

## Second opinion (`agy`, read only, three parts)

Each claim was checked in the code; what was right is fixed:

| Claim | Done |
|---|---|
| The thread could miss its end when it was let go before it took the first step (`Go` is one event): the temporary folder stays, 5 s at the end of the program | `End` flag, checked after each step |
| The number of threads went down before the thread's own objects were gone | goes down as the last thing |
| No memory while the run is set up: unmarked files without a word | counted as a failure, told at the end |
| Number 0 of ReFS and two renames at once | search of the folder |
| A file whose reparse tag cannot be read was taken for a plain file | taken for a link, not touched |
| Two threads at one file with two names (hard links) could keep each other's temporary attributes | one at a time |
| A folder the command names in `%TEMP%` was skipped when the folder above was watched with the folders of the system left out | searched |
| Scripts by a relative path, `cmd /c "un a.zip"`, `C:\a.zip,D:\out`, `pkg_$name`, `!var!`, `-o..`, `-C/d/out`, `.\..\out`, `%CD%`, `$PWD` | read |
| `"D:\Work 2"` that is not there watched `D:\Work` | a path that begins with its quotes is whole |
| An exit code other than 0 is reported and the files get no mark | wrong: the marking runs before the code is judged |
| `FILE_READ_ATTRIBUTES` is missing in two calls | no change needed: `CreateFileW` always adds it |
| Processes the unpacker leaves behind write after the end | the wait for the job stays as in 555; a process that leaves the job on its own cannot be told |

## Faster marking by the built-in plug-ins on a network

ZIP plug-in, 2,000 files, twice: local 3.5 / 3.5 s, network 16.2 / 16.2 s before and after asking the volume only once per folder: the question costs nothing
measurable, the write of the stream does. Marks written later by threads would save about 0.7 of 8 ms per file, and would leave files without a mark when the program
ends in between: not done, security first.

## Review 1 (independent, refute-first): rejected, 3 MUST

| Finding | Severity | Done |
|---|---|---|
| M1 files marked and counted twice when a watched folder lies in another (archive above the target, nested named folders) | 6 | every place belongs to one watch, by the path Windows gives; one above leaves the other out; a file has one turn in a run |
| M2 an archive on a share without the right to write: the whole share searched after every unpack, a message about files of others | 6 | there the reports of the server are read until a second of quiet, nothing is searched, a file the user may not write to is not a failure; the archive itself never is |
| M3 what a command with `$(TargetPath)` writes beside the archive or into the folder it runs in: no mark | 5 | both are watched for every added command; the note of the wait window was shown for them already |
| S1 quadratic time and memory of the parser on a long line (48 KB: 20 s, 1.1 GB) | 4 | a path has at most 128 words and 32 shorter forms, each is kept once, Cancel ends the reading |
| S2 no test of the race in the removal, the log said there was | 4 | `TestZoneRemoveRace557`, see above |
| S3 a named folder that may not be listed: a false message | 3 | nothing is said when the user cannot write there either |
| N2 `set A=%A%%A%` doubles without a limit; N3 limits reached silently; N4 a silent server asked for every path; N5 a word that is only an extension | 1-3 | 32,767 characters as Windows; 2,000 / 20,000 paths, 8 scripts deep; such a server is asked once; fixed |
| N1 the section *Measured after* | 3 | below |

Found while fixing: a target renamed by the unpacker, with another folder made in its place, was followed under its new name only: now both are searched. Tests:
`TestZonePlaces557` (local and over `\\localhost`), probe rows ABOVE, ASIDE, ROSHARE.

## Review 2 (independent, on e5ca272fc): rejected, 3 MUST

| Finding | Severity | Done |
|---|---|---|
| M1 a sign of a regular expression in a script (`"\\\\|"`, `"\\\\{"`) was read as the root of the disk: the whole disk watched, files of other programs marked | 7 | strict beginnings of a path in scripts; a place everybody writes to is watched only for what is made right in it |
| M2 a junction in the target brought the folders of the programs' data back | 6 | no link leads there (`LinkExcept`) |
| M3 folders on a server that a script names were searched: messages about files of others | 5 | watched like the others; a file of another user that refuses the mark is no failure |
| S1 Cancel was silent about a named file, a ninth folder, a junction | 5 | one rule, see below |
| S2 a folder in the programs' data that the command names was skipped when it was there | 4 | watched |
| S3, S5 the test whether the user may write (`CanAdd`, `foreign`) hid real failures | 4 | replaced by who owns the file (`SalZoneIsOthers`) |
| S4 a false message for a named folder that may be read only | 3 | the folder that cannot be listed is a failure only when its time changed |
| N1 to N5 the second of quiet on a slow server, a junction in the archive's folder, silent limits, a message after a second Cancel, no test of nested exclusions | 1-3 | 32 folders instead of 8, tests; what stays open is below |

## Review 3 (independent, on 1ef5f0058): rejected, 3 MUST

| Finding | Severity | Done |
|---|---|---|
| M1 `set PATH=...;%PATH%` in a script used up the 32 watches; the target of the script got no mark, without a word | 6 | scripts are not read; a list is no folder; no limit of places |
| M2 `..\Unpacked` in a script was no longer followed | 5 | scripts are not read, see below |
| M3 the open handle of a watched folder kept the user's script from renaming a folder above it: exit code 7, nothing unpacked | 6 | no folder is held any more, see below |
| S1 a false message for a file another program holds open with delete access ("~$" files of Word) | 4 | the stream is opened with `FILE_SHARE_DELETE` |
| S2 the archive in the root of a disk or in the profile: what was unpacked beside it a second time had no mark | 5 | the folder of the archive is looked at whole wherever it is, except `%TEMP%` itself and the folders of the system |
| S3 the folders of the system were compared as text: the profile behind a junction brought the programs' data back | 4 | also where Windows says they are |
| S4 `call second`; N5 a script of one long line | 4, 1 | scripts are not read |
| N1 a file in a named folder that may not be listed: no mark, no message | 2 | marked |
| N2 on a server the user's own files have another owner | 3 | then a file is of others only when the user may not make files there |
| N3 a server that does not report changes: a message every time | 3 | searched |
| N4 a link to a place everybody writes to is searched whole | 2 | meant so: the link says where |

The supervising session pointed out that "a documented limitation is not a repair" is its own wording, not the maintainer's, and that the item asks for a command with a fixed folder
only "as far as its command says where; what stays open is stated". Its advice, weighed and followed: **no script is read any more**. Three reviews had 9 MUST, nearly all from guessing in texts.
What a script writes to a folder of its own was never marked before; the changelog states it.

## Review 4 (independent, on 22e8959eb): rejected, 1 MUST

| Finding | Severity | Done |
|---|---|---|
| M1 `PRIVACY.md` said that of a disk, a share and the profile only what is made right in them counts; the target, the archive's folder and a folder named whole count whole | 4 | the sentence says when it is so |
| S1 the list of places doubled with each rename of a folder there and back: 26 renames 6 s and 62 MB, 32 without an end | 4 | each place is known once |
| S2 a file moved out of a place and then renamed there, itself or by a folder above it: no mark, no message | 3 | what is known is followed also outside of the places; what is deleted there is forgotten, so a new file of another program at its name gets no mark |
| S3 no *Measured after* | 3 | filled at the closing, on the last code |
| N1 research, data model, one answer of the spec described the first design | 2 | corrected |
| N2 the watched folder is itself a place (nothing above it may be listed) and is renamed: no mark, no message | 2 | the open handle tells where it is now |
| N3 a local target named also as `\\localhost\D$\...` is counted twice in the wait window | 1 | left: the files are marked right, only the number shown while it goes on is higher |
| N4 no test that the temporary folder is left out of the watch | 1 | added |
| N5 on a disk of a driver whose paths have no letter form the temporary folder was not removed | 2 | compared in the form of the system there (reasoned, no such disk at hand) |

## Review 5 (independent, on d7ad2000d and the first repair for ReFS): rejected, 1 MUST

| Finding | Severity | Done |
|---|---|---|
| M1 `PRIVACY.md`: nothing is said about a FAT or exFAT disk, and links to the folders of the system are not followed | 3 | both said, the second also in the changelog and below |
| S1 on a server (no file numbers there either) what is moved out of a place loses the mark | 3 | followed as on ReFS, limits below |
| S2 every added command makes the program look for links in the whole target: 238,000 folders 30 s on a network, 4 to 15 s on a disk | 3 | left, the cost is stated in the changelog and is an item of its own (Inbox): a link that was there before is known in no other way, and looking for links while the unpacker still runs is not safe - a folder that is open for reading refuses the rename of a folder above it, so the unpacker or its script would fail. The window answers and can be cancelled meanwhile |
| N1 the watched folder is a place, is renamed and made again: the new one was not looked at | 2 | both are searched by time |
| N2 files an unpacker with other rights writes to the target refuse the mark: no message | 2 | left and stated: the same rule keeps false messages away for files of others |
| W1 the first repair for ReFS took any later file of the same name for a moved one, also of another program | 5 | the two reports have to follow each other |

## Review 6 (independent, on 9f45a182f): rejected, 1 MUST

| Finding | Severity | Done |
|---|---|---|
| M1 `-o"%APPDATA%"` and `-o"%USERPROFILE%"`: folders of the programs' data that were already there are left out, and nothing says so | 4 | the rule stays (marks on the files of every running program would be the price), stated in `PRIVACY.md`, the changelog, the header and below |
| S1 the two files on a server that tell its clock are not in `PRIVACY.md`, *Temporary files* | 2 | added |
| N1 the other side of the rule for moves without file numbers was not stated | 2 | stated below |
| N2 the way without file numbers was tested in the Sandbox only | 1 | the tests of the places run once more with the numbers switched off (`CSalZoneWatch::NoNumbers`) |

## Review 7 (independent, on 45797998e): rejected, 1 MUST

| Finding | Severity | Done |
|---|---|---|
| M1 below a named folder above the profile (`C:\Users`, `C:\`), or with the archive there, the whole profile was left out, also the user's own documents, without a word | 4 | only the folders of the system, of the programs' data and of temporary files are left out |
| S1 also with file numbers (NTFS) a file moved out lost the mark when another thread changed something between the two reports: 959 of 1,000 | 3 | found by its number, whatever comes between |
| S2 the files that tell the clock of a server were described too narrowly in `PRIVACY.md` | 2 | corrected |
| N1 to N6 sentences of `PRIVACY.md` and of the changelog | 1-2 | the section rewritten in five short paragraphs |
| N7 a file in a new folder touched by another program after the end (a scanner) was passed over | 2 | no upper limit of the time any more |

## Review 8 (independent, on 811b9247a): rejected, 1 MUST

| Finding | Severity | What was done |
|---|---|---|
| M1 two sentences of `PRIVACY.md` promised too much: a file moved out is not followed into the folders of the system, of programs, of their data and of temporary files, to the Recycle Bin or to another disk; a link to `%TEMP%` in its usual place is not followed | 3 | both sentences, the changelog, the headers and the lists below corrected |
| S1 a folder or file that was there before, moved out of the target, written to outside and moved back, was taken for only moved: `new.exe` in it had no mark and there was no message | 4 | the number of what goes out is remembered; what comes back is new. Checks for a folder, one with a known file, a file, and by way of the programs' data; replaced by the rule of review 9 |
| N1, N2 a folder above the profile named in part; the folder of temporary files fitted two rules of the text | 1 | said in `PRIVACY.md` |
| N3 to N5 sentences of this file, of the plan and of the research | 1 | corrected |

Found at the same time, a fault of a test: the row for moves with other writers, new after review 7, expected 1,500 of 1,500 on the real ReFS disk of the Sandbox as well (1,447 there, the limit
stated below). The test now asks whether the changes come with file numbers.

## Review 9 (independent, on ea71493fc): rejected, 2 MUST

| Finding | Severity | What was done |
|---|---|---|
| M1 a folder that comes to the target from outside was taken for only moved when it had a followed file in it: `tar -xf a.tar readme.txt & md stage & move readme.txt stage & tar -xf a.tar -C stage app.exe & move stage pkg` left `pkg\app.exe` without the mark, and no message | 5 | one rule instead of cases: when something leaves, `IsSeen` keeps whether all that is written to it and below it was reported where it was; else it is new where it comes and is searched by time. It holds for moves and for a rename to the name of a place |
| S1 the same when what goes out is a place or has one in it (the target by way of the programs' data) | 4 | the same rule |
| N4 the same when the watched folder is the place itself (nothing above it may be listed) | 2 | there every move into the place is taken for new (`Whole`) |
| M2, N1, N3 `PRIVACY.md`: a system folder with the target or the archive in it is not left out; which folders everybody writes to; a followed new folder is followed with all that comes to it | 2 | corrected |
| N2 `AppData\LocalLow` was not among the folders of the programs' data | 2 | added |
| N5 every folder at the root whose name begins with `$` was taken for the Recycle Bin | 1 | only `$Recycle.Bin` |

Found by the same rule, not by the review: an existing sub-folder of a place where only new things count (the archive right in `%TEMP%`), written to and then moved to the target, was taken for only moved.

A random test finds what single cases do not (first written by the reviewer): files and folders are made, written to and moved between the target, a folder of the user and the programs' data. 900 rounds with
3,274 files written in the run and lying in the target at the end: 35 without the mark before the rule, 0 after it. A shorter one with fixed numbers is in saltests
(`TestZoneMoves557`, 45 rounds, with and without file numbers); it also checks that a file nobody touched has no mark. A wider one (names
used again, the folder above the target and the target itself moved, the archive in `%TEMP%`, above the target or elsewhere, a named folder): 960 rounds, 1,394 files in the target, none without the
mark, none marked that nobody touched.

## Second opinion after review 9 (`agy`, read only)

Asked for orders of reports after which a file written in the run and lying in a place is not found. Each was traced in the code before it was repaired:

| Finding | Severity | What was done |
|---|---|---|
| On ReFS and servers: the target goes away and a prepared folder is renamed to its name (`stage` -> `app`, a usual way to install): the report of the removal was taken for the first half of the rename, the files had no mark | 5 | only a rename whose first half was seen is one; else what comes is new |
| A place where only new things count is replaced by a renamed folder with a followed file in it: its other files were not found | 3 | the name of a place counts as well |
| A place in the target (the archive in `D:\me`, the target `D:\`): the programs' data in it was left out, though the target counts whole | 4 | nothing in the target is left out, whichever other place it is in |
| A folder with the programs' data in it renamed: what was written there meanwhile was not looked for | 2 | such a folder is searched |
| A file reached by another hard link outside, written to there and moved in | 2 | a change reported elsewhere under the same number makes it new |
| A folder in other letters comes to the name of a folder above a place | 3 | the names are compared without regard to letters. Read from the disk at first: the tests on ReFS showed that the folder opened for it stopped a rename above it |
| A folder renamed after a program used its short name | 2 | the places are searched |
| Folders above a place renamed one by one from the inside: each step doubled the places, 20 steps would never end | 3 | at 1,000 places the watch gives up and they are searched |
| Written through another hard link of a file that stays in the place | 1 | stated below |

The random test again, with the folders named in other letters: 960 rounds, 1,361 files in the target, none missing.

## Second opinion, second round (`agy`, read only, on 7690da958)

Asked the same again, and for hangs, races and crashes; and PRIVACY.md against the code. What was true:

| Finding | Severity | What was done |
|---|---|---|
| At the end of a run on a server the thread of the run read the list of places while the watch could still add one (a renamed place): memory that was given back could be read, a crash | 5 | the list is copied under a lock |
| On a disk where others write without a stop the watch would never end: a new report was preferred to the sign to end | 3 | at most three more reports are read; what was there at the end is in the first two |
| A folder of the target moved to a place where only new things count (`%TEMP%`), then written to | 3 | such a folder is new there |
| A place that came with a folder above it, under other letters, and was renamed itself | 2 | its new name is new as well |
| ReFS and servers: a rename of something else between the halves of a rename | 2 | the places are searched |
| A folder renamed when one **below** it had been used by its short name | 2 | the places are searched |
| A followed file that gets a name like a short one | 2 | it stays followed |
| A named path the program makes, reached by a link of the target too: the links in it were not looked at; the same for a named folder in what a link leads to | 3 | they are |
| A named file that becomes a folder; a named link to nowhere whose target the program makes | 2 | both are searched |
| A named path that the program makes a link to the folders of Windows, of programs or their data: all of them would be searched | 4 | left out, as for the links in the target |
| `"D:\100% done\out"`, `D:\{a}\b`: the sign ended the path, only the folder above it counted; `-destD:\out`; `"& {... D:\out}"` | 4 | read, beside the shorter forms |
| A target that cannot hold marks: Cancel said that files stay without it | 1 | says nothing |
| When the watch could not tell any more, what it had followed out of the places before was forgotten | 3 | it is marked |

Not repaired: links on a server that shows them as folders in themselves without an end (every program goes round in them; Cancel ends it).

### After a folder was moved the places are searched as well

Reviews 7 to 9 and both rounds of the second opinion found, each, new orders of moves and renames of folders. So the result no longer depends on the watch alone: when a folder was moved or
renamed in the places, to them or above them, the places are also searched by the time of the last change at the end, as when the watch cannot tell (advice of the session that watches the batch).
The exact following stays, and the tests check it alone (`OnlyWatch`), because it knows what the search cannot: what was moved out of the places, and what comes to a place where only new things count, which is not
searched (every program writes there). Without a moved folder nothing changes: a file the program only renamed (7-Zip `-aot`, a backup) has no mark; in a run with one, such a file in the places gets it.
The test writes a file by a hard link in an order the watch takes for "nobody wrote to it", and moves a folder: found with the search, not without it.

Faults of the tests found on the way: two controls did not fail (a switch before a path of the disk the command runs on, the short name of a folder whose name another **new** folder takes) - the tests did not reach their
case, corrected. With ten tests at once the rename of the target in the network part failed 24 times in 300: the folder was still open for a moment (it went at the next try, 50 ms later), the test waits for it now. Without
file numbers a moved-out file was missed under load on a busy disk (0 times with them): the stated limit, the tests take it as such.

## Review 10 (independent, on 97d4d35a5): rejected, 2 MUST

| Finding | Severity | What was done |
|---|---|---|
| M1 a named folder that was not there, or a named file, is written to and then renamed (`md P\stage & ... & ren P\stage Tool`): no mark, no message; both were only looked at by their old names after the end | 4 | they are watched as well (`AddName`, up to 100, not the programs the command starts), so what is written there is followed as in any other place |
| M1, second part: what is written through a link of the target and then moved out of the folder it leads to | 3 | not followed: links made in the run are not known before its end. Stated in `PRIVACY.md` and below |
| M2 a followed file or folder that is renamed by letter case only, outside the places, lost the mark | 3 | the first of the three reports took what was known; the second is recognised by it. On ReFS, which leaves the third one out, it is taken as still there |
| S1, S2 `PRIVACY.md`: what counts and what is lost sight of when the watch cannot tell (a short name) | 2 | said |
| S3 a file with only an attribute changed gets the mark when the places are searched | 1 | said |
| N1 `D:\it's\out` without quotes was read as `D:\it` | 1 | read whole |
| N2 the limit of ReFS and servers holds for a named folder as for the target | 1 | said below |

The random test of the reviewer on the repaired code, 700 rounds each: with file numbers 0 missing of 2,246 in the places and 0 of 269 moved out (2 of 315 before); the watch alone 0 of 2,150 and 0 of 271; without file numbers 0 of
2,158 and 0 of 2,229. With hard links between the folders 4 of 2,366 and 3 of 351: the stated limit.

This was the tenth review with a MUST finding, the limit of the run (stop-rules 3, row 3). The repairs above are tested, but nobody independent has read them.

### Where the files are looked for

1. Places: the target, the folder of the archive, every folder the command line names. A named file that was there is compared before and after (change time and file number); a named
   path that was not there is searched when it is there after the end. Links are followed from the target only, never into the folders of the system and of the programs' data.
2. **One watch for a disk or share, at its root**; only what happens in the places is kept. An open folder cannot be renamed by its parent, the root is in nobody's way. A place that is
   renamed or moved, itself or a folder above it, is followed; what comes to its name is new; what was written in a place and then moved out of it is followed too, on the same disk and
   not into the folders of the system, of programs, of their data, of temporary files or the Recycle Bin. What comes to a place from where not all
   that was written to it was reported is new, also when it was there before.
3. When the watch cannot tell (too many changes, a short name, half of a rename on ReFS) the places are searched by time (FR-005, FR-007). The folder for the watch is the highest one
   on the same volume that the user may list, so a share whose root is closed and a mounted volume work; that a server really reports is checked by a file of our own, as before.
4. Of a path that the command does not name whole (`D:\%RANDOM%`) the last whole folder is a place; when everybody writes there (a disk, a share, the profile or a folder above it), and always of `%TEMP%`
   and the folders of the system and of the programs' data, only what is made right in it and in new folders counts. Below a place above them these are left out; the profile is not.
5. Cancel: everything outside of the temporary folder is done first, that folder last. Cancelled before the first part ended = the message; after it = nothing without the mark is left,
   because the temporary folder goes.

R1 had rejected a watch of the whole disk because it brings every program's files. Now they are dropped when they are read. Measured (`probe/root557.cpp`, Debug, 10 s, files written into the target, 8
threads of another program making, renaming and deleting files beside it):

| Disk | Other program | Written / marked | Changes lost | Memory (peak) | CPU of our process |
|---|---|---|---|---|---|
| C: (system) | none | 5,800 / 5,800 | no | 10.3 MB | 2.3 s |
| C: | about 1,900 files/s | 5,600 / 5,600 | no | 9.8 MB | 5.6 s |
| D: | none | 6,800 / 6,800 | no | 8.8 MB | 1.0 s |
| D: | about 4,200 files/s | 6,300 / 6,300 | no | 8.5 MB | 4.4 s |

`probe/base557.cpp`: a `subst` letter, the letter taken away meanwhile, a mapped share, the share disconnected meanwhile (it is not held: `net use /delete` works), a folder above renamed twice: all marked, no message.
A disk that is to be ejected is held by the open root exactly as the target folder held it in 555 and as the unpacker holds it, until the marking ends.

Negative controls: 59 changes of the code, each breaks one rule (36 of them added after reviews 4 to 10 and the second opinions); 57 make the tests fail on NTFS, one (half of a rename) only shows on ReFS, in the Sandbox, and one no longer shows: a named file that becomes a folder is found by the watch as well since review 10
(`any-later-name` sometimes passes with ten tests at once: the other tests' changes come between). The control for a folder
that comes to a name above a place did not fail at first and showed a fault: the whole folder was searched, not only the place; corrected.

### What stays open, as the item asks to state it

- Of the paths a command names that are files or are not there yet, the first 100 are watched; the others are only looked at by their names after the end.
- A file only renamed or moved in the places gets the mark in a run that also moved or renamed a folder there, or where the watch could not tell.
- What a script or a program writes to a folder that the command line does not name; `cd` in the command line is not followed.
- How a command line is written that neither reading of it knows (review 2 of 557 below): a path put together by a variable of the command itself, by `for`, by a script.
- When the program is closed right after an unpack was cancelled, it ends only when the temporary folder is gone, however long that takes; only when the server does not answer for 5 seconds it ends
  before, and what is left there (`PACK*.tmp`, without marks) stays. The same when Windows ends the program.
- A command of very many different paths without quotes takes long to read before the unpacker starts (4,000 characters of `/c/a0 /c/a1 ...` 14.5 s: every path is looked for on the disk with its shorter forms). The
  window answers and Cancel ends it.
- Where only the time can tell (the watch lost changes, a folder was moved, a link of the target): a file made by a copying program that keeps the time of its source and is older than
  the start (`copy`, `xcopy`, `robocopy`) is not found. While the watch tells, it is.
- What is written through a link of the target and then moved out of the folder the link leads to.
- A folder reached only by a link that is not in the target. A file of a place that is written to by the name another hard link gives it elsewhere.
- On ReFS and on servers, which give no file numbers: a file moved out of the places to a folder that is none when it gets another name in the same step, or when a change of another
  program is reported between the two halves of the move.
- A link in the target that leads to the folders of Windows, of programs and of their data, with the folder of temporary files where Windows puts it (review 2, M2). Files of another user in the target that refuse the mark: no message.
- An existing sub-folder of a disk, share, profile or folder above it when the command names it only in part.
- A file moved out of the places into the folders of Windows, of programs, of their data or of temporary files, to the Recycle Bin, or to another disk (a copy and a delete): no mark there, no message. A system folder that has a place in it is not left out.
  The same when the target folder itself is moved there, and on ReFS and servers when the target, or a folder the command names, is moved to another folder under another name.
- An existing sub-folder of a folder of the system, of programs or of their data (`%APPDATA%`, `%TEMP%`, ...) when the command names just that folder or the archive is in it, and all of them when it names a folder
  above them (`%USERPROFILE%`) or the archive is there: every program writes there. `"%APPDATA%\Tool"` is covered whole, and so is each of them as the target.
- On ReFS and on servers: a file of another program that is made as the very next change after the unpacker deleted one of the same name gets the mark, also out of the places.

## Checks of the older probes after review 2

554 probe: 163 PASS, 0 FAIL (X-parent-empty and -same now expect the mark: the command names that folder). Its row PERF-zip failed once with the reviewer working on
the same machine: 1,842 ms without and 3,955 ms with the mark for 2,000 files, limit 1 ms per file; repeated with nothing else running: 1,795 and 3,458 ms
(0.83 ms per file), PASS.

## `tar.exe` in the Sandbox

On the ReFS disk of Windows Sandbox the Windows `tar.exe` sometimes ends with exit code 1 although all files are there (rows JUNC, FIXED and FIXEDBAT). Its own text, caught there:
`./J/: Refusing to overwrite archive: Input/output error`. It takes a folder it unpacks for the archive it reads; it compares their file numbers, and those of 64 bits are not unique on ReFS
(so says the documentation of `GetFileInformationByHandle`). Which row it hits depends on what was made on the disk before.

Not of this feature: the build before the change (618b2aaa3) in the same procedure ends with the same code in the row FIXED, 3 of 3 times. By itself, without the program, it was not provoked
(2,480 runs in simple folders, 240 of them while `CSalZoneRun` watched, all exit 0). The probe tries such a row a second time and says so.

## Faults of the probe

- It pressed Cancel of a progress window; the row ARCPATH chose `mine.txt` (End = the last file) and unpacked that ("Exit code 2"); the row FIXEDNET had `$` unescaped;
  the row TIMES expected the target's time to stay (see above). All corrected; the results of the old build for them are in `result_before_rows_corrected.txt`.

## Translations (stop-rules 2.13)

New strings: `IDS_PACK_MARKING`, `IDS_PACK_MARKNOTE`, `IDS_PACK_MARKFAILED`, `IDS_PACK_MARKSTOPPED` (11075 to 11078, module `salamand`). Dry run: 4 gaps in each of the 11
languages, as expected. Merge: 6,974 characters, 0 validation failures; all 44 texts then written by hand and pinned (`_feature_557`), with the words the module
uses (adresář, répertoire, fichero, 目录). `translate.slt --verify`: 312 files byte-exact. No dialog changed; the only other lines are the version stamp of the files.

## Why the run stopped (2026-12-27)

Ten independent reviews found something that had to be repaired, the limit of a run (stop-rules 3, row 3). The findings of the tenth are repaired in fd6641de5 and tested, but that commit has not been
read by an independent reviewer, so it does not go to `main`. Nothing of the item is known to be missing apart from "What stays open".

Checked on fd6641de5 (the program itself built as Release in a folder of its own):

- `saltests --zone557` on NTFS: 14,278 checks, 0 failed; on ReFS in Windows Sandbox 14,088, 0 failed; the probe there 20 PASS, 0 FAIL, FIXEDNET not driven (no network path). `tar.exe` ended with code 1 once and passed at the second try.
- Random moves (the reviewer's test, 4,200 rounds): see Review 10. Negative controls and the source checks: as above, 0 findings.

Checked on the commits before it, not repeated: the older probes on 97d4d35a5, all 0 FAIL (554: 163 PASS, 524: 79, 204: 22, 176: 12, 153: 11, 113: 37, 093: 63 + 140 + 29, 479: 28, 492: 12); `build.cmd full`, all of saltests and test_translate_fit on 9f45a182f; `translator.vcxproj` from
scratch on 1ef5f0058; the probe with 1,000 files on a local disk and over the network on 22e8959eb; 8,000 files on an earlier commit (cwd-L 5 ms, cwd-N 7 ms without an answer at most).

What a next run has to do (SKILL.md 4.6 brings this work over):

1. an independent review of the whole, fd6641de5 first;
2. on the final code: `build.cmd full`, all of saltests, the translator from scratch, test_translate_fit, the probe with 8,000 files and in the Sandbox (`probe/result_after.txt`, `probe/result_sandbox.txt`), the 554 and 524 probes;
3. the section *Measured after* and the column "after" of the first table, T016 to T018 of `tasks.md`, and the closing steps.

To be deleted by a person (the removal was refused): `D:\tc556rev2` to `D:\tc556rev10`, whole.

## The second run (557, 2026-12-27)

At its start the sites of the item on `main` (1c6f9aeaf) were those of 618b2aaa3: `git diff` of `src` is empty, so the measurements before the change hold. Code, tests, probe, public texts and translations of 556
were taken over by a three-way patch without a conflict; `git diff 556-mark-without-freeze -- src translations` shows only the number of the feature.

### Findings fixed on the way

- The new number changed the seed of the random test of the command line from 556 to 557, and this one found a fault: of `//\  D/` (two slashes, a backslash, a space) the parser made the path `\\`, a server without a name. Severity 1:
  Windows refuses it. Repaired (`salcmdpaths.h`: no server begins with a slash, no shorter form of a network path is without the share); 200,000 random lines instead of 20,000 in saltests; 4 million in a
  program of its own: 101 such paths before, 0 after.

### Review 1 (independent, on 74e2bb63d): rejected, 2 MUST

| Finding | Severity | What was done |
|---|---|---|
| M1 a named folder that is not there yet and is written with a backslash at its end (`-o"D:\new\"`): when it was renamed, or a file moved out of it, no mark; a false message when a folder of the target was renamed too; made a link to the programs' data, files there got the mark | 4 | the exact path has no backslash at its end (`SalZoneExactPath`); the rows of review 10 run with and without it, with a renamed folder of the target, a file moved out and the link. Without the repair 21 checks fail, with it 0 of 14,449 |
| M2 saltests: 1 failed | 3 | the finding above, repaired meanwhile |
| N1 the limit of 100 named paths is not under *What stays open* | 1 | added there |

The reviewer's measurements besides: 1,250 rounds of random moves with a named folder, 0 of 3,691 files in the places and 0 of 405 moved out without the mark; 120 runs with writers, renames and Cancel at random times without a crash, a hang or
a silent file.

### Review 2 (independent, on 0348b9e10): rejected, 4 MUST

The reviewer ran real programs (7-Zip, `tar`, PowerShell, batch files, a stand-in for `rar`) with 193 spellings of a command between `Prepare` and `Finish`, in four ways each (a new folder, one that
was there, one renamed afterwards, a file moved out of it).

| Finding | Severity | What was done |
|---|---|---|
| M1 a named folder or file right in the root of a disk (`-oD:\new`), not there yet: not watched. Renamed or a file moved out of it: no mark | 4 | the loop in `AddName` stopped one step early |
| M2 a name with `,` `;` `&` `)` or an apostrophe before a sign that is no letter, without quotes or inside `cmd /c "..."`: cut there, the files got no mark | 5 | the command is read a second way, see below |
| M3 `-oE:`, `rar x a E:`, `-oE:new` not read | 4 | the same |
| M4 quotes in the middle of a path: `C:\"Program Files"\...` made the whole disk a place, `-oD:\"my new"\in` was not read | 4 | the same; of such a path no folder is guessed any more |
| SHOULD: `\\?\UNC\...`, `-oold\..\..\new`, `-o/new`, `^&`, `%NAME:~0,-1%`, the back quote, doubled quotes and typographic quotes of PowerShell | 3 | all read |
| NOTE N1 copying programs keep the time of the source | 2 | *What stays open* |
| NOTE N2 `tool "-xf a.tar -C D:\new -v"` | 1 | the text way finds the folder |

One rule for all spellings instead of more exceptions: `SalCommandNames` reads the command as the program gets it (`SalCmdArguments`: quotes taken out wherever they stand; `SalCmdPathOf`: what one argument
names, alone or behind a switch), what is behind `cmd /c` as cmd.exe takes it apart (`SalCmdSplit`: the first and the last quote, `^`, `&`, `|`, brackets), what is behind PowerShell by its rules
(`SalPowerShellWords`), and as a text in which paths stand, as before. What either finds counts.

The reviewer's 193 cases with the repaired code: every new spelling is marked in all four ways. What is left are limits stated above: a file moved out of a folder of a server under another name in the same step (5
rows), an existing sub-folder of a disk named with a mask (`-oE:\*`, 1 row), files of others in a folder that is only guessed (`%`, `$`, `!`, `{` in the name) or in the root of a disk that is itself the target.

`saltests --zone557`: 14,558 checks, 0 failed; the table `TestCommandNames557` has the spellings, a run in the root of a disk letter has M1 to M4. With the old loop and the old reading 6 checks of
the run fail. Command lines of 32,000 characters made of 25 hard pieces in pairs, 1,250 of them: 265 ms at most.

### Review 3 (independent, on 455f9245d): rejected, 1 MUST

| Finding | Severity | What was done |
|---|---|---|
| M1 a named folder with a dot or a space at the end of a part of its name (`-o"D:\Corp. Inc.\a"`, `-oD:\new.`): Windows takes the dot away, 7-Zip keeps it, so the wrong folder was watched | 3 | both readings are looked at (`SalZoneLiteralPath` beside `SalZoneExactPath`); which one the program does is not known |
| S1 Cancel and then closing the program at once: it waited 5 seconds for the removal of the temporary folder, the rest stayed in the target without marks | 3 | it waits as long as the removal goes on (`CSalZoneProgress::GetAllSteps`); new row QUITDROP |
| N1 PERF-zip of the 554 probe failed while the machine was busy | 2 | measured again with nothing else running, below |
| N2 quadratic time for a long argument | 1 | `SalCmdPathOf` goes through a switch once |
| N3 `CArchiveMarkRun::Left` not read | 1 | removed |

QUITDROP, 16,000 files over `\\localhost`: the build of 455f9245d ended 6.8 s after the close and left 5,256 files, none marked; the repaired one ended after 11.9 s and left none.
The harness of the second reviewer with the cases of both (227 cases, each in up to four ways): the dots and spaces are marked in all ways; only the six rows of the limits named under review 2 are left.
`saltests --zone557`: 14,684 checks, 0 failed.

The 554 probe was first run by this session without its parameter `-Long`, so that six rows were missing; they were run afterwards on the repaired code: LONG-7zext, -cwd, -7zv250, -7zv258, -7zvf, -7zvs PASS.
PERF-zip: 2,442 ms without and 4,511 ms with the mark (1.03 ms per file, FAIL, limit 1) while a Release build, the whole saltests and the reviewer ran; 1,779 and 3,473 ms (0.85 ms, PASS) with nothing else running.

### Review 4 (independent, on ae9d8d5e6): accepted, 0 MUST

| Finding | Severity | What was done |
|---|---|---|
| S1 the time limit of a test (5 s for the longest commands) fails on a busy machine | 2 | 30 s |
| S2 the last commit took the BOM from five source files (a script of this session) | 1 | put back, in three files of `probe/` too |
| N1 a command of very many different paths is slow to read | 1 | *What stays open* |
| N2 *Measured after* missing | 1 | below |
| N3 the program lives on without a window while the temporary folder goes | 1 | stated under *What stays open*; a new copy of the program starts meanwhile |

No code of the program changed after it: only the BOM, the limit of the test and the documents.

### Measured after

Debug x64 of the final code, hidden desktop, nothing else running; `probe/result_after.txt`, 35 rows, 0 FAIL. The longest time without an answer with 8,000 files: 36 ms local, 42 ms network (before 11.5 s and 64.4 s).
The rows of the table above are filled from it.

The marking alone, the function of 555 against the one of 557, 8,000 files in 8 folders over `\\localhost`, three times each in turn: 22.1, 22.5, 22.4 s before, 11.0, 10.8, 11.0 s after (49 %). A command without
`$(TargetPath)` was marked twice before: the 64.4 s of the window are now about 15 s of marking beside the unpacking.

| Check | Result |
|---|---|
| `check_encoding.py --strict` and the other source checks | 0 findings |
| `build.cmd full` Debug, `build.cmd full release` (own folder) | succeeded |
| `translator.vcxproj` Release Win32 from scratch | succeeded |
| `saltests`, whole | 793,561 checks, 0 failed |
| `test_translate_fit.py`; `translate.slt --verify` | 46 tests OK; byte-exact; dry run 0 gaps in 11 languages |
| Windows Sandbox, ReFS and exFAT (`probe/result_sandbox.txt`) | 23 PASS, 0 FAIL; FIXEDNET not driven there (no network), it passes on the host |
| 554 probe with `-Long`, whole, final code | 163 PASS, 0 FAIL; PERF-zip 1,764 ms without and 3,530 ms with the mark (0.88 ms per file) |
| 204, 176, 153, final code | 22, 12 and 11 PASS, 0 FAIL |
| 524, 113, 093 (three), 479, 492 | 0 FAIL, on 455f9245d |

What changed after 455f9245d: which names a command names are watched, the wait at the end of the program, one unused member. Release, translator and Sandbox ran on ae9d8d5e6, whose code is the final one.

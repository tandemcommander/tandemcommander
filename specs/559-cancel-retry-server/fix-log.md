# Fix log: 559-cancel-retry-server

Made from backlog item `unpack-repeated-after-cancel-leaves-or-deletes-an-empty` (three parts, one feature). State of each part at its end; what is missing is
said in *Open*.

## Before (Debug x64 of `900b0ee3b`, the code of `a1736cb45`; 2026-12-27)

**Part 1** (measured by the verification of 558 on that code): DOC-L, DOC-N (a document saved in the temporary folder after *Cancel* was deleted), OTHERPROG and
SWAPNEW (an empty folder of another copy of the program, or one the user put in place of ours, was deleted) FAIL.

**Part 2**: `SafeFileWrite`, *Retry* after a write error, opened the target again with `CREATE_ALWAYS`: the beginning was emptied and the position left at its old
place, so the file ended with zeros at its beginning and no message. The negative control of `reopen559_tests.inc` does what the old code did and shows it.
Two places did `dlgRet |= DIALOG_SKIP` on a variable that was never set.

**Part 3**, `freeze559_probe.ps1`: the target on a loopback share reached through a relay that passes nothing on for 20 s; the stack of the main thread after 6 s:

| Row | Result | Main thread |
|---|---|---|
| F-cwd-ok (silence begins with OK) | FAIL: no window, no *Cancel*, gap 272 s in one run, not free before the server was back | `CFilesWindow::Unpack` -> `CheckAndCreateDirectory` -> `SalGetFileAttributes` -> `GetFileAttributesW` -> `ZwQueryAttributesFile` |
| F-tp-run (the unpacker runs) | PASS: gap 273 ms, free 3,451 ms after *Cancel* | |
| F-tp-mark (the unpacker has ended) | PASS: gap 252 ms, free 3,311 ms after *Cancel* | |
| F-tp-move, F-7z-move (files are moved) | FAIL: the window answers (gap 148 ms), *Cancel* is there but never frees the program | `MoveFiles` -> `CDialog::Execute` -> `NtUserWaitMessage` (the worker of the move hangs in the call) |

So there are two causes: calls to the target made by the main thread itself (before and between the phases that 557 and 558 repaired), and a progress window that
waits for its worker without an end.

## Part 1: the clean-up after Cancel

One rule in place of the retries that listed the folder again and again (`src/common/salzonework.h`, `salzonerun.h`, `arcmark.cpp`):

- when the unpacker and everything it started have ended, the content of the temporary folder is listed **once**; only what was listed is deleted, and only when it
  still is the same file (number), unchanged (size, times), and nobody has it open for writing;
- new target folders are remembered by their number right after they are made and go only when they still are those and empty;
- a second unpack stops the pending clean-up of the first one's new folders and takes nothing over. An empty folder may stay then (row TWICE and `NEW-twice` of 558
  were adapted to it).

Checks: `saltests --clean559` 589 checks, 0 failed (with 200 files exchanged by a user during the removal: all 200 there). `clean559_probe.ps1` on the Debug build,
rows for a local disk (L) and a share (N), registry identical after both runs:

| Rows | Result |
|---|---|
| DOC, PLAIN, USERDIR, TWICE, SWAPNEW, LIFE | PASS 11 of 11, 84 s; gaps 237 and 252 ms |
| REMADE, OTHERNAME, OTHERPROG, F7COPY, CLOSE, LIFE | PASS 11 of 11, 101 s; closing the program while the folder is held for good takes 1.9 s |

The hard links of the target (severity 1, rows LINKS of 557) are not changed; the reason is `research.md` R7.

## Part 2: Undelete after Retry

`src/common/salreopen.h`: the file is opened again as it is (`OPEN_EXISTING`), must be the same file by number and hold at least what was written; then the position is
set. Otherwise the error is shown again and *Retry* never ends with a damaged file. `safefile.cpp` uses it everywhere it opened again; the two unset variables are set.
Checks: `TestReopen559` with the old behaviour as the negative control, in the 589 checks above.
`undelete559_probe.ps1` through the real window (Undelete of a 384 MB file from an exFAT image; the write in its second half fails on a byte locked by the
probe): RETRY PASS - the message once, the file has the same SHA-256 as the original; CANCEL PASS - *Retry* while the byte is still locked shows the message again,
*Cancel* then leaves no damaged file; LIFE PASS. 24 s, registry identical.

## Part 3: a server that stops answering

Two causes were measured (table above): the main thread makes a call to the server itself, and a progress window waits for its worker without an end. The first one is
the same in every place, so it has one rule, `CSalAnswering` in `src/common/salanswer.h`: while an object of it exists, the disk calls of its thread (the wrappers of
`salfileio`) run on a helper thread, one after another. A call that takes more than 150 ms is waited for by a function of the program (`PackWaitForAnswer`,
`pack3.cpp`): the window answers at once, after one second there is "Checking path ... press the ESC key to cancel" with *Cancel*. In that second what is typed stays
for later, as when the call was made directly. After *Cancel* the call gets 3 s to end; then it is left alone, every further call fails at once with
`ERROR_CANCELLED` (the operation ends by its usual ways, its messages and dialogs are not shown: the user has just cancelled), what the late call still brings (a
folder made, a file opened, a process started) is undone by the helper thread, and clean-ups run there when the server is back.

| Where | What was done |
|---|---|
| Unpack by Alt+F9 and F5, steps before, between and after the unpacker and the move | the scope in `fileswn7.cpp`, `pack1.cpp`, `pack3.cpp` |
| The move of the unpacked files | `CProgressDialog::SetMayLeaveWorker`: 4 s after *Cancel* the window ends and the worker is left alone; the temporary folder is removed only after that worker has ended |
| Copy and Move from a panel, a drop, from a plug-in's file system, the check of the target | `ParsePath`, `SalSplitWindowsPath`, the building of the list (`BuildScriptMain`, `BuildScriptMain2`, also for *Change Attributes* and *Convert*), only when a server is involved |
| A panel: every check of a path | `SalCheckPath` on the main thread |
| A panel: the listing of a folder on a server | `CPanelListing` (`fileswn3.cpp`): read by parts on the helper thread, Esc or the wait window ends it. The main window does not answer while a folder is read, as ever: a listing that is not whole must not be painted |
| The question to a share before a connection | `CheckAndConnectUNCNetworkPath` |

Found on the way and repaired here: after a silence the copy did not start for more than 5 minutes, also when the server was back long ago: the main thread hung in
`CheckAndConnectUNCNetworkPath` -> `FindFirstFileW`.

Two more things were found by the rows and repaired:

- *Cancel* while the files get the mark (a command without `$(TargetPath)`): the program went on to the move, asked the silent server again and a second *Cancel* was
  needed. A step that has not ended after *Cancel* now gives up the calls of the whole operation (`CSalAnswering::GiveUp`).
- `FindClose` on the main thread would wait for a `FindNextFile` that was left alone: such places use `SalFindClose`.

Measured with `freeze559_probe.ps1` on the Debug build (silence 20 s, 1,500 files; limit for a gap 1,000 ms, for "free after *Cancel*" 5,000 ms):

| Row | Result |
|---|---|
| F-cwd: ok, run, mark | PASS: gap 158 / 260 / 258 ms, free 3,025 / 3,411 / 3,366 ms after *Cancel* (before: ok hung for 272 s) |
| F-tp: ok, run, mark, move | PASS: gap 199 / 263 / 237 / 237 ms, free 3,039 / 3,425 / 3,276 / 4,561 ms (before: move was never free) |
| F-7z: ok, run, mark, move | PASS: gap 156 / 262 / 238 / 239 ms, free 3,027 / 3,406 / 3,278 / 4,552 ms |
| F-tp-P (the target is open in the other panel): ok, run, mark, move | gap 143 / 261 / 249 / 251 ms, free 3,043 / 7,767 / 7,708 / 8,842 ms: the panel is read again after the unpack, a wait of its own with its own *Cancel* |
| all F rows | a local unpack works during the silence; no `PACK*` folder is left once the server is back (0 to 2.9 s); every moved file has the mark |
| B (silence 5 s, nobody cancels), 11 rows | PASS: 1,500 of 1,500 files, all marked, no message, no folder left; gap 28 to 156 ms |
| COPY-ok, COPY-run | PASS: gap 141 / 296 ms, free 3,103 ms after *Cancel* / the main window can be used all the time (before: more than 5 minutes) |
| PANEL (three runs, the panel read again during the silence) | PASS: the window "Reading directory" is there with its *Close*; the program is free 7.7 and 8.3 s after the first click of the probe, of which 4 s are clicks beside the button (before: gap 42,097 ms, up to 199 s in the runs on the way, nothing to cancel). When the first question is one of the checks of the path, the main window answers meanwhile: gap 192 ms, free 3,256 ms. PANEL-back (silence 5 s, nobody cancels): read 31 ms after the server is back |
| Q (closed during the silence; Release build) | the window is gone at once. Windows keeps the rest of the process until the call it still waits in has ended (30 s and more, no program can change it); whether that harms anybody is measured by the row now: see *Checks* |
| WATCH (the automatic refresh, whose watch is begun by another thread now) | PASS: calls to disks in 4 s while nothing happens / a file is added / nothing happens: local 0 / 161 / 0, server 0 / 33 / 0 |
| LIFE | PASS, no crash report, registry identical after every run |

Limits, measured or by reading the code:

- A copy that is **already running** in its own window: the main window answers and can be used all the time (gap 296 ms), the window of the copy stays until the
  server is back or Windows ends the call. It is another cause (a worker in a call on an open file, no wait of the main window) and is as before.
- While a panel **reads a folder** of a silent server, the main window itself does not answer, as ever; the window "Reading directory ..., press ESC" (it has a thread of
  its own) comes after 2 s, and Esc or its *Close* ends the reading 3 s later. The Esc key is not driven (no keyboard on the hidden desktop), *Close* is.
- Plug-ins (ZIP and the other archives they unpack, FTP and SFTP), packing into an archive on a server, and *Delete* make their calls by themselves; not changed.
- In a Debug build, a program closed while such a call still waits shows its box about "monitored handles"; a Release build has no such box.

## The panel: what held it, one after another

The row PANEL failed several times after it had passed once: which call meets the silence first depends on what Windows still remembers from the server. Found by the
stacks and repaired: the helper thread held the lock of the Debug handle list during `CreateFileW` / `FindFirstFileW` (`handles.cpp`, Debug only); the process had its
current folder on the server and changing it closes a handle there (`ReadDirectory` no longer sets it for a server); the questions about the volume and the kind of the
drive in `SetPath` and `ReadDirectory` (`CReadingServer`); `FindClose`. The last failures (gap 143 s and 199 s) had two causes of their own:

- the window "Reading directory" is shown only while the main window is the foreground one. Windows says "none" while a window whose thread waits is being activated, so
  a user who came back to the program would not have seen the only way to cancel (and it never came on the hidden desktop). It is shown then too, and when the
  program becomes active during the wait;
- the probe waited for the main window to answer before it let the server answer again. It does not any more.

## Review

**Review 1** (independent, 2026-12-27 19:03-19:15, on `110bd750b`): 4 MUST, all repaired.

| Finding | Severity | What was done |
|---|---|---|
| M1 a document saved after *Cancel* was deleted when the unpacker ended more than 10 s later: the folder was listed late and everything in it counted as the unpacker's | 6 | the time of the end is always noted (`arcmark.cpp`), a late list takes only what is older (`ListTemp`); check: `TestCleanUsers559` with `late` |
| M2 `CPanelListing::Close` used a NULL pointer when *Cancel* came before the first part | 6 | handled |
| M3 `SalCheckPath` returned another error than "cancelled by the user" after *Cancel* | 5 | `ERROR_USER_TERMINATED` |
| M4 *Cancel* was forgotten when the call still succeeded | 5 | `IsGivenUp` is asked after each step (`fileswn7`, `fileswn8`, `fileswn9`, `fileswna`, `pack3`) |
| S1 short names and named streams were still asked for directly | 5 | `SalGetShortPathName` and `CheckFileOrDirADS` through the scope |
| S3 a dialog open over the main window could be used during the wait | 4 | disabled meanwhile |
| S4 a listing made one trip to the helper thread per file | 3 | read by parts (500 entries or 50 ms) |
| S5 no checks for "Cancel, but the call succeeds" and `GiveUp` | 3 | added to `answer559_tests.inc` |
| N1-N5 (the list of marks opens files before FINISH; two unknown file numbers count as equal; a second unpack waits 200 ms only for the clean-up; clean-ups are not waited for at the end of the program; one more listing request per check of a path) | 1-2 | not changed: nothing is lost by them, a file or an empty folder stays in doubt |

**Review 2** (independent, 2026-12-27 19:30-19:35, on `a2cac9428`): 1 MUST, 4 SHOULD, 4 NOTE; no way to lose data found. All of it was repaired except N2.

| Finding | Severity | What was done |
|---|---|---|
| M1 after *Cancel* in `SetPath` the main thread asked the same server directly: the watch of the folder (`FindFirstChangeNotificationW`) and the icon of the drive. Measured at the same time by PANEL-2 on the Release build: the window was there, 44 clicks on its *Close* did nothing | 6 | a server that was given up is not asked again: `DriveType` stays "remote", no watch is begun; the watch is begun through the scope by a thread that stays (`CWatchThread`, `snooper.cpp`; Windows ends a watch, and reports a change, when the thread that began it ends: a panel would be read again without an end); `GetDriveTypeNotAsking` for the icon and the other places; `RefreshDiskFreeSpace` asks through `CReadingServer` |
| S1 `FindClose` on the main thread after *Cancel* | 5 | on the helper thread |
| S2 an Esc pressed before, or still held, cancelled the reading of a slow server | 5 | earlier presses are forgotten, a held key counts after its release |
| S3 *Cancel* could be lost, or a part of a listing shown without the question | 3 | the reader gets it and asks as before; one *Cancel* is enough for the steps that follow within a second |
| S4 no check of the listing by parts | 3 | `answer559_tests.inc`: 1,203 files, two listings at once, 20 closed early |
| N1 a listing read on outside of its scope loses what was read ahead | 2 | said in `salfileio.h`; no caller does it |
| N2 a document saved within the first second after *Cancel* counts as the unpacker's when the folder is listed late | 2 | not changed: the times of a server and of this computer can differ by that much |
| N3 a server given up without a question prolonged the second | 2 | it does not any more |
| N4 the window "Reading directory" had no *Close* when the first window of that kind had none | 2 | each window has its own |

**Review 3** (independent, reading only, on `55f0fe618`): 1 MUST; the watch thread, the listing, `SetPath` and Undelete after *Retry* found right.

| Finding | Severity | What was done |
|---|---|---|
| 1 MUST the Tree view (Alt+1) read the silent server directly: the expanded folders at every refresh, a folder being opened, the reveal of a path | 6 | `CTreeReadWait` holds the scope (`CReadingServer::Open`), the other questions of the tree ask through `CReadingServer`; after *Cancel* nothing more is asked. When the panel's own folder was given up, the expanded folders are not read and stay remembered for the next refresh; when *Cancel* comes while they are read, they are closed, as Esc does since 454 (review 14 there). Row TREE |
| 2 no saltests check of `CPanelListing` / `CWatchThread` | 3 | recorded: they need the program; the rows PANEL, TREE and WATCH drive them, and `answer559_tests.inc` checks the scope under them |
| 3 a move that overwrites: *Cancel* during the questions about the target was seen only after the target had been deleted | 4 | asked right before `SalDeleteFile` (`worker.cpp`) |
| 4 a list that is not whole after *Cancel* has no sign | 3 | recorded, not changed |
| 5 Undelete, *Restore Encrypted Files*: *Cancel* in the message of a write error left the incomplete file | 3 | every file that was not finished is removed (it was made, or emptied with the user's consent, by the restore itself) |
| 6 within the second after *Cancel* the other panel on the same root is refused too and goes to another folder | 2-3 | recorded: under one second, not prolonged; else the user would have to cancel once more at once |
| 7 *Cancel* counts for a root: a mapped drive and the share under it, or two shares of one server, are cancelled one by one | 2 | recorded: whether two roots are one server cannot be told without asking it |
| 8 `ERROR_NOT_READY` after *Cancel* asked for the attributes once more | 2 | not after *Cancel* |
| 9 the watch thread could sleep over a question | 1 | it looks again before it waits |
| 10 `ChangeDirectory` asks while it holds the data of the snooper | 1 | recorded: the snooper waits meanwhile, nothing else does |

**Found by the new row TREE** (severity 4, repaired): in 2 of 27 rows on the Release build the user had to press *Close* twice: the server was given up while the panel
began its watch, and more than a second later, at the end of the same refresh, the tree asked for its own watch (`SnoopTreeWatch`). A server that was given up is now not
asked again to the end of the same step, however long that takes (`JustGivenUp`, the time of the message being handled), besides the second for what follows. The rows
count the windows that had to be closed: at most one.

**Row Q** failed only by its own condition: it wanted an exit code of the closed program during the silence. Windows keeps the process, as running (259), until its call to
the server ends. What the user meets is right and is what the row asks now: the window is gone, the program starts again, the old process ends when the server is back.

**Review 4** (independent, reading and `saltests --clean559`, on `277d67a0f`): 2 MUST, 3 SHOULD, 2 NOTE; the nested scopes, the state of the tree, `JustGivenUp`,
`worker.cpp` and the watch thread found right. All repaired.

| Finding | Severity | What was done |
|---|---|---|
| M1 Undelete removed an unfinished file by its path: another disk put in under the same letter meanwhile, or a file somebody made there, was deleted (new since the repair of finding 5 of review 3; `fs2.cpp` did it since ever) | 6 | `CSalMadeFile` (`salreopen.h`): the file is opened, its volume and number are compared with those noted when it was made, and it is removed through that handle; in doubt it stays. In `restore.cpp` and `fs2.cpp`; 15 checks in `reopen559_tests.inc` |
| M2 on a slow server that works, a tap on Esc meant for something else (the command line) ended a reading the user had not started: the tree was closed, or the panel went to another folder, before any window said that Esc cancels | 4 | Esc ends a call only when that window is on the screen (`IsSafeWaitWindowShown`), or at once when the user opened the folder of the tree (454, FR-013). An Esc pressed earlier while a folder is listed brings the question "stop reading?", as before 559 |
| S1 *Load Selection* with a nested row, the focus after a refresh in another spelling, *Focus* of Find on the folder of the panel in another spelling asked directly | 4 | through `CReadingServer` |
| S2 a link in a local tree that leads to a server | 3 | with an expanded link the tree is always read through the scope |
| S3 `TreeRevealMissing`: *Cancel* of the first questions took the panel elsewhere | 3 | the panel stays |
| N1, N2 `Close` given up was not noted; `FindClose` in the look into folders | 1 | done |

The Esc key itself is NOT DRIVEN (there is no keyboard on the hidden desktop): a step for a person.

**Review 5** (independent, on `6de272a97`): 1 MUST, 1 SHOULD, 3 NOTE; `CSalMadeFile`, `CPanelListing`, `CTreeReadWait`, `CReadingServer`, the new target folders and all four decisions found right.

| Finding | Severity | What was done |
|---|---|---|
| M1 a folder the user moves into the temporary folder was deleted with all its files when the folder is listed late, after every unpack that ended well too (the move can ask questions for minutes): a move keeps the creation time of the folder and all the times of its files. Also in `main` | 5 | what the program has left is noted right at its end, before the marks and the move (`CSalZoneRemover::Note`, only the folders are read; also for an archive without a mark); what is not in the note stays. When there is no note (the server did not answer, the program had not ended), a folder that was changed later is left alone whole. `TestCleanUsers559`: 24 checks failed before, 0 after |
| S1 a read-only file that the move had touched and the user skipped stayed, with the temporary folder | 3 | taken for ours when it is read-only and its size and its times but that of the change are those of the note. Limit: on a server without file numbers a file renamed there and back by the move stays |
| N1 Undelete on a target without file numbers: an unfinished file stays also after a plain *Cancel* | 2-3 | recorded, wanted: in doubt it stays |
| N2 file numbers of FAT belong to the place in the folder | 1 | recorded, no way to it found |
| N3 SC-005, the clean-up is not smaller by lines | 1 | recorded: not reached. The rules of the maintainer ("nothing is lost") needed more than the code before had |

**Found by the whole set on the Release build** (rows F-tp-run and F-tp-P-move, 2 of 42; each again in 3 of 5 and 3 of 5 tries on the Debug build). Both repaired; then 10 of 10 tries PASS.

| Found | Severity | Cause and repair |
|---|---|---|
| After *Cancel* on a silent server one file, or a folder with 130 files, of the cancelled program stayed in the target for good | 3 | Windows keeps the ended program until its last call to the server ends; that call is done when the server is back, so its file is newer than the end of the program. The thread of the unpack notes when the program still ran and when it was gone; over a network what it did in that time is told by the table below. `TestCleanTable559` |
| The main window did not answer for 5 s, to the return of the server: a panel on the silent server left after *Cancel* of the move | 5 | the thread that watches the folders asks the server for the next change (`FindNextChangeNotification`) and closes watches while it holds the data the main thread waits for. Both are done by other threads now (`CWatchThread::Next`, `SafeFindClose`). Limit: a panel in a local folder that is a link to a server asks as before |

**Review 6** (independent, on `47cd18b42`): 2 MUST, 2 SHOULD, 4 NOTE; the threads, `pack3.cpp`, the marks and the watch of folders found right. The rule "what is the unpacker's" had been changed after
reviews 1, 5 and 6, each time for one case. It was settled over the whole table below and written once (`CSalZoneRemover::Note` and `List`); `TestCleanTable559` drives every row.

| Finding | Severity | What was done |
|---|---|---|
| M1 *Cancel* of a big unpack to a local disk left the file that was being written (5.7 GB) for good when the unpacker needed more than a second to end; on FAT everything stayed | 5 | what is there is noted at once when the program is told to end, with the one file it still has open for writing; the same on local disks and servers |
| M2 a document saved in the moment a silent server came back was deleted | 5 | a file with something in it that was written in that moment stays, unless it is the one the program had open |
| S1 a folder moved in between the end and the note | 4 | the note leaves out folders changed after the end |
| S2 missing tests | 3 | the table |
| N1 the last handle of a watch could be closed by the thread that holds the shared data | 2 | closed by the thread that asked |
| N2 an earlier round of the closing thread can end a wait of up to 200 ms too soon | 1-2 | recorded |
| N3, N4 the time of the note; no note when a folder cannot be read | 1 | recorded; without a note the times decide |

## What is the unpacker's: the table

The item says which way doubt goes: something left behind is accepted, a deleted thing of the user is not. "The end" is the moment the program ended or was told to (one second of doubt: the last files of a
program can get a time a little later). "The last call": a program that is told to end does so only when its last call to a slow disk or a silent server is done, at most one. The note cannot be made while a
server is silent; when the server is back, the last call and the note can come in either order.

| Who | What | When | Local disk, server | FAT, exFAT (no change time) | Server silent at the end (no note) |
|---|---|---|---|---|---|
| unpacker | finished files, folders | before the end | go | go | go |
| unpacker | the file it had open (Windows tells which: only its own processes have it open) | written, or its old time set, by the last call | goes; stays when the note came after it | the same, but an old time set before the note: goes | stays: cannot be told from a saved document |
| unpacker | a new empty file or folder | the last call | goes | goes | goes, with what is beside it |
| unpacker | a read-only file our move touched and the user skipped | after the end | goes | goes | - |
| user | anything put there | before the end | goes (FR-001: cannot be told) | goes | goes |
| user | a new file; a document edited; one replaced by an editor | after the end | stays | stays | stays |
| user | a file or folder moved in, with all its old times | after the end, also before the note is made | stays | stays | stays |
| user | a document saved, also the file made last, also one kept open for writing by an editor all the time | in the moment of the last call | stays | stays | stays |
| user | the file the unpacker had open, edited | after the end | stays | stays | stays |
| both | two things that can be the last call | the same moment | both stay | both stay | both stay |
| unpacker | what is beside a file the user has put into a folder of the unpacker | after the end | goes; stays when the note came after it | goes | stays |

Accepted, because nothing is lost by it: one new empty file or folder the user makes in the moment of the last call goes when it is the only such thing. Not told on FAT: a file or folder made during the unpack
and moved in while the note is read (moments after the end).

**Found by the probe on that rule**: `F-tp-run` left the 130 files of one folder in 7 of 14 runs. The server was back, `tar` made its last file before the note reached that folder, the note left the folder
out as changed after the end, and `List` never looked into it. The table had the note only before the last call. Now the note keeps the names of such folders and `List` judges them as without a note;
`TestCleanTable559` drives both orders (30 combinations). `F-tp-run` then: 14 of 14 runs PASS.

**M1 measured with the real 7-Zip** (a small program with the same headers, a local disk, three files of 6 GB from a `.7z`, ended after 3, 8, 12 and 16 s; two of 6 GB from a ZIP after 2, 6 and 9 s):
7-Zip was gone up to 6.8 s after it was told to end, and the temporary folder was gone whole in all 7 runs, 0.05 to 0.6 s after that.

**Review 7** (independent, on `fecd8a484`): 1 MUST, 2 SHOULD, 4 NOTE; the findings of review 6 are gone (its own measurement: a program that needed up to 24 s to end, 6 of 6 whole), `NotedLater`, the threads and the
marks found right.

| Finding | Severity | What was done |
|---|---|---|
| M1 a document an editor keeps open for writing was taken for the file of the unpacker and deleted | 5 | Windows is asked which processes have the file open (`NtQueryInformationFile`, measured: it answers on a local disk and on a share); only a file that nobody but the processes of the unpacker has open is theirs. With that N1 is gone (two open files) and N4 too (the file is no longer opened without write sharing) |
| S1 a user's copy with an old time, moved in at the moment of the last call, was deleted | 3 | the old time decides nothing any more; one file of `tar` can stay after a silent server |
| S2 tests | 3 | rows for a document open for writing, the old copy, the later edited file; the folder with two possible last calls |
| N2 a creation time set by the unpacker | 2 | gone with S1 |
| N3 the program closed while the unpacker needs more than 5 s to end: the temporary folder stays | 2 | recorded: something left behind, nothing lost |

After these repairs: `TestClean559` 2,738 checks, 0 failed (36 combinations of the table). The real 7-Zip with three files of 6 GB, a document kept open for writing beside them and saved after *Cancel*, 5 runs on a
local disk and 5 on a share: the files of 7-Zip were gone in all 10 (it ended up to 88 s after it was told to), the document stayed in all 10. `F-tp-run` and `F-7z-run` 8 times each: 16 of 16 PASS.

**Review 8** (independent, on `855376aef`): **no MUST, no SHOULD**, 3 NOTE. Its own measurement: the real 7-Zip on a local disk and a share, 6 of 6 whole, the document kept each time; seven negative controls fail, two did not.

| Finding | Severity | What was done |
|---|---|---|
| N1 the end of the unpacker noticed late (a long marking of the target): an edit of the half-written file in that time was taken for the unpacker's | 2 | when nobody has looked for ten seconds the file stays (`SAL_ZONE_END_SEEN`) |
| N2 no test that a file open also in an editor, or replaced by one, stays | 2 | `TestCleanHeld559`, with N1 |
| N3 an edit in the second after the end | 1 | the second of doubt of the table |

## The whole set, once, on the final code (`5dfb8ad19`, Release x64)

| Check | Result |
|---|---|
| `freeze559_probe.ps1 -Rounds 2` (a server that stops answering) | PASS 42, FAIL 0 |
| `clean559_probe.ps1` | PASS 21, FAIL 0 |
| `undelete559_probe.ps1` | PASS 3, FAIL 0 |
| `mark558_probe.ps1` / `mark557_probe.ps1` / `motw554_probe.ps1` | PASS 63 / 34 / 163, FAIL 0 |
| `undelnames_probe.ps1` (114) | PASS 32, NOT DRIVEN 4, FAIL 1: the row `dup` still expected that a name of 334 bytes is refused; since 528 both files are restored. Expectation corrected, the row PASS |
| `saltests` | 794,315 checks, 0 failed |
| guards `tools/check_*.py` and tests | 29 ok |
| Release x64 full from scratch on `855376aef`, then brought up to date; Debug `build.cmd full`; `translator.vcxproj` Release Win32 from scratch (`855376aef`) | succeeded |

The maintainer's registry key was identical after every probe.

## Notes

- **The maintainer's registry key**: one probe run was ended by its time limit while the probe itself went on; that one had started without the key and deleted it at
  its end. The key was imported from the copy made before the run; SHA-256 27B7AD2C... is the one recorded before the first probe of the feature. `run_probe.ps1` now waits
  for a probe that outlived its limit before it compares and restores.
- One probe folder was made in the root of `D:` at the beginning and was removed; since then everything is in `%TEMP%\tc559`.

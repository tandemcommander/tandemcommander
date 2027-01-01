# Fix log: SFTP - a window with the progress of a transfer

## Measured before (02d4c3f14)

Read in the code: every copy and move of the plug-in shows only the small waiting window of the program (`WaitText` in `operats.cpp`): the name of the file and its amount, no bar, no speed, no count
of files. It comes again for every file.

## Analyze

Two runs in one: no CRITICAL or HIGH finding; MEDIUM: T005 did not name the life of the file system object during the transfer - added; LOW: SC-004 named in T011.

## The consultants on the plan

codex:

| said | done |
|---|---|
| `AlreadyInPlugin` is no barrier against posted messages (menu command of a plug-in, drop, change of path): the file system could be closed under the worker | the file system refuses to close and a second operation is refused while the worker runs; its end is waited for before the object is released; requests of other threads are refused |
| the timer of the file system reads the session before `Keepalive` | the timer asks for the owner first |
| a thread of its own for the window instead | no: a disabled main window without messages is "not responding" after 5 s (research R1) |
| a question must be released by a cancel; a question in the first 500 ms at once | the main thread is the one that shows it, so it cannot wait for nobody; the wait of the first 500 ms ends with a question too |
| cancel between the last byte and the replacement | either end is right then: the file is whole. No new steps, the order of the safe replacement stays as it is |
| move: same size is not the same file; resume trusts the part that is there | as before this feature and not a part of it; the size is asked from the server directly before the removal |
| a cancelled listing is a success with a part of the names | the tree marks such a folder as open and the transfer ends by the cancel |
| `SalCreateFileEx` may show a box of its own | only when a renaming of an 8.3 name fails; that box belongs to the main window, which is disabled, and works from any thread - as in the program's own copy |
| 100 % only at the end | done |

agy (13 points; where codex said the same, the row above holds):

| said | done |
|---|---|
| 1 `CancelRequested` stays set after a clean cancel and ends the next request of a healthy session | `CSFTPSession::SetTransfer` clears it at the start and after the worker has ended |
| 1 the time for cleaning up after a cancel is 2 s in the link; a cancel between the removal of the old remote file and the rename | as feature 573 measured and decided it; not changed here, the limit of 1.5 s is measured by the probe |
| 2 a question within the first 500 ms; the offer to delete left temporary files | the wait ends with a question too, its time does not count; the offer stays on the main thread before the worker, with its small window that can be cancelled |
| 3 posted messages of the program (`WM_USER_POSTMENUEXTCMD`, `WM_USER_END_SUSPMODE`, ...) | the loop does not take `WM_USER` and above out of the queue, except for the window itself; they come after the transfer, as when the main thread copied. Timers of other file systems run, ours asks for the owner |
| 4 the critical shutdown of Windows ends the program in the middle of a transfer | as before this feature (the main thread did not even answer) |
| 5 the connect worker registers no call stack | the worker of the transfer runs in `CallWithCallStack`, then `OPENSSL_thread_stop` |
| 6 `GetSafeWaitWindowClosePressed` is always FALSE on a worker: `CheckCancel`, `StopWaiting`, `ListDir` | `CheckCancel` asks the transfer; the other two ask `IsCancelRequested` as well |
| 6 `GetErrorText` gives one of 10 shared buffers | used at once to compose the text, never handed over as it is |
| 7 the list is older than the download: size, links, folders | the size of a link is that of its target; the early end of a file and the removal of a source ask the server again; the depth limit holds in the planning too |
| 8 the count before an upload must follow the rules of the upload | the same functions decide what a link is, the same depth; the size is corrected when the file is opened |
| 9 writes carry no size; the second transfer in place; the offset | `Size` is set, only confirmed writes are told; `FileAgain`; `FileStartsAt` |
| 10 the window takes the focus from the window the files were dropped on | `dropTarget` is handed on, `ActivateDropTarget` |
| 11 keys from the first 500 ms press Cancel; enable before destroy; `WM_QUIT` | the keys are removed before the window is shown, a held Enter, Space or Esc is ignored; enabled first; posted again |
| 12 a download in place (no temporary file possible) removes the old file on a cancel | as before this feature |
| 13 the design is right; a loop that only paints would be cleaner | see 3 |

## The consultants on the finished diff

Every point was looked up in the code. "Before" = it was so before this feature.

codex:

| said | done |
|---|---|
| 1 after *Cancel* a move still removes a source (also agy 1.3: and an emptied folder) | corrected: nothing is removed after a stop - checked before the size is asked, before the removal on the server, before `DeleteFileW`, `Rmdir` and `RemoveDirectoryW`; the result of a stopped operation is never "done". No data could be lost by it (the copy was whole) |
| 2 a folder read before the transfer may be a link when its turn comes, a move would remove files elsewhere | corrected: in a move the folder is asked again (`lstat`) before its content is touched |
| 3 the source of a move is judged by its size only; a local source is removed by its name | before; as decided in 138 and 139, not part of this item |
| 4 without a temporary file the target is written in place, a stop leaves a part | before (139, said in the log); what could be improved is agy 1.2 |
| 5 closing by force frees the session under the transfer (also agy 2.2) | `Run` does not touch the session after `EndNow` any more. The object of the file system itself is freed under its own call then, before as well: only the critical shutdown of Windows closes by force, the program ends directly after it |
| 6 during a question the main thread may use the connection (also agy 2.1) | corrected: the connection stays with the worker for the whole transfer. Change of path, listing, delete, rename, disconnect and a second transfer are refused; only the timer that keeps the connection alive may use it while the worker waits. Panels do not refresh during a copy (`BeginStopRefresh`) |
| 7 *Cancel* does not close an open question | nothing to stop: the window is disabled under the question, whose own *Cancel* is there; `EndNow` answers it |
| 8 a stop at a silent server may show a box | wanted since 573: a temporary file that stays is named; within 1.5 s (rows `STOP-*-up`) |
| 9 the timer reads the session while the worker writes (also agy 2.3) | corrected: the owner is asked first |
| 10 a box of the core from the worker when an 8.3 name cannot be moved aside (also agy 2.5) | decided in the plan, see above |
| 11 100 % before the end is confirmed (also agy 3.2) | corrected: 99 % at most until the file is over; tests changed |
| 12 a local file that grows between the counting and its turn takes from the rest of the plan | known limit: the rest is right again when its folder is over; no percent goes back or over 100 |
| 13 a selected item whose path is too long stays in the whole (also agy 3.3) | corrected, also for the two early ends of `UploadDirRecursive` |
| 14 the percent of a file that ended between two looks | corrected: `EndFile` sets 100 when nothing was missing |
| 15 sums over 4 PB (also agy 3.5) | not reachable |
| 16 a held Enter answers a question in the first half second | before: the question came at once as well |
| 17 Esc within the first half second is lost | known limit: the window is not there yet; the next Esc works |
| 18 a held title bar or an open menu of the window delays its end | corrected, measured by the row `HOLD`: the program never became free while the menu was open; now the menu or the hold ends when the worker has ended or asks |
| 19 no window can be made (also agy 4.1) | corrected: the transfer is stopped and the user told; spec amended |
| 20 after a stop the planning goes on through what was listed | no request and no local listing after a stop; a few microseconds |
| 21 `ResumeThread` fails | not reachable for a thread just made |

agy (what codex said too is above):

| said | done |
|---|---|
| 1.1 a stop during the confirmation, then the old file on the server is removed and the new one cannot take its name | corrected: asked before the temporary file takes the name and again directly before the old file is removed (a server without `posix-rename`) |
| 1.2 a stop while the remote file is opened, then the local file is emptied (only where no temporary file can be made) | corrected: asked after the open, the local file is not touched |
| 2.4 a question when the program ends; a question after a stop | corrected: answered by *Cancel* without a box when the program ends; no overwrite or resume question after a stop |
| 3.1 a link to a local file is listed with 0 bytes: 100 % at once | corrected: the size of what it leads to is asked, in the plan and at its turn; `FileSize` starts the percent anew |
| 3.4 a broken link counted as known in the plan and unknown in its turn | corrected |
| 3.6 only empty folders: "Reading folders..." until the end | corrected |
| 4.2 the focus after the window | the program does it: its main window gives the focus to the panel when it becomes active (`WM_ACTIVATE`) |
| 5.1 a wait that fails never ends | corrected |
| 5.2 no memory for a folder | corrected |

## The first runs of the probe

- `saltests`, run while the program was built and four copies of it worked: 801,820 checks, 2 failed, one of them `TestCleanTable559` ("\d is still there"), which depends on the time of the disk. Run alone:
  801,820 checks, 0 failed. It was the load.
- `MOVE-up END`, 6.0 s to close the program (limit 6): in the same minute. Measured since in every row: 1.3-1.5 s alone and with two copies, 3-4 s with four, the same in rows without any transfer window
  (`SHORT` 1.4 s). Nothing of the transfer is waited for. Since then at most two copies run at once.
- `RATE-*` expected the time left later than 0.8 s after the first look; the first look is made at 0.5 s. The row was wrong, not the program. `TRUE-down`: program and probe opened the file of numbers at once.

## Translations

16 new texts per language (2,684 characters to DeepL), read back in all eleven; what sounded wrong is pinned in `translations/ui-overrides.json` (`_feature_574`). `IDS_UPLOADINGFILE` is gone with its pins.
37 controls of the window were widened. Merge run again at the end: 0 gaps, 0 validation failures, no file changes; `slt --verify` byte-exact (312 files); `test_translate_fit.py` 48 tests OK with the line of speed
and time measured as one text, as the window writes it.

## The probe of 573 with the new program

Debug x64 portable of `6883023a3`, two groups at once: **40 rows, 0 failed** (`CANCEL-*`, `KEEP-*`, `TIMEOUT-*`, `REPLACE-*`, `SHORT-*`, `RENAME-*`, `NAMES`, `AGREED`: `mlkem768x25519-sha256`).
A stop makes the program free in 156-1,004 ms in a download, 156-1,424 ms in an upload; at the silent server the upload names the temporary file it could not remove, as decided in 573.

## Speed (SC-005)

Release x64 portable, this program and the one before the change (`02d4c3f14`) in turn, nothing else of the run at work; milliseconds from *OK* until the program is free, the best of two:

| case | this | before |
|---|---|---|
| 200 MB, fast line, down / up | 1,036 / 2,647 | 1,035 / 2,436 |
| 200 MB, 60 ms, down / up | 12,630 / 8,843 | 12,627 / 8,844 |
| 500 files of 20 kB, fast line, down / up | 1,206 / 1,146 | 1,218 / 1,233 |
| 500 files of 20 kB, 60 ms, down / up | 122,639 / 153,714 | 122,758 / 153,739 |
| 200 folders with one small file each, 60 ms, down / up (one round) | 98,530 / 74,030 | 98,093 / 73,986 |

The 200 MB upload on the fast line was 9 % slower at first and was repeated five times: best 2,610 against 2,560, median 2,811 against 2,801 - the disk of the server, not the program.

## The probe of 574 with the final code

Debug x64 portable of `6883023a3`: `WINDOW-*`, `RATE-*`, `HOLD`, `QUESTION-*`, `STOP-*`, `LINKS`, `TRUE-*`, `MOVE-*`, `RESUME`, `SHORT`, `LOOK-*`: 20 rows, 0 failed. Shown bytes at a silent line: 13,216,000 down, 13,203,200 up, the
same as on the other side. The program closes in 1.4-1.5 s. Pictures: `probe/window_light_english.png`, `probe/window_dark_english.png` (looked at: nothing private).

Hostile suite: 772 of 772, 232 of 232 with each of the two fixed MACs, 4,348 of 4,348 with failing memory. Unit harness of the plug-in: 300 passed.

Negative control: the row `WINDOW-down` with the program before the change fails (no window seen, no numbers), as it must.

## The whole

`build.cmd full` (Debug x64): exit 0. `saltests` alone: 801,822 checks, 0 failed. `translator.vcxproj` (Release|Win32) from scratch in a folder of its own: built. `check_encoding.py --strict`: `TOTAL: 0 finding(s)`.

## Review

One round, an independent agent (refute first, code of `b549657b9`): **no MUST**, one SHOULD and six NOTEs, all of severity 1-3. By the maintainer's rule for such a round nothing more is changed; what is worth doing is one item,
`sftp-small-leftovers-of-the-transfer-window`.

| found | where it goes |
|---|---|
| S1 (3) *Cancel* of a move at a silent server may show "Cannot delete ..." when the stop hits the question for the size (2 of 24 rounds); the same code before | the item, 1 |
| N1 (3) a move asks once more about each folder: +8.7 % with 60 folders at 60 ms (limit 10 %); `research.md` R7 said "the same number" | text corrected; the item, 2 |
| N2 (2-3) a download stopped after its last byte still replaces the old local file with the whole new one; before as well. So "a stop replaces nothing" holds for uploads only | the item, 3 |
| N3 (2) nothing is copied until the tree is read, no count meanwhile | allowed by the spec; the item, 4 |
| N4 (2) the whole may stand too high for a while after wrong sizes, as it never goes back | the item, 5 |
| N5 (1) a second copy during a question is refused without a word | as intended, reached only by a posted message |
| N6 (2) closing by force at the critical shutdown | known, before as well (see codex 5) |

The reviewer's own runs: 44 checks, 200,000 random transfers without a percent that goes back or over 100, four broken headers each caught by the checks; `HOLD`, `LINKS`, closing and a second copy during a question; six moves
stopped at random times: nothing lost, no half file. The title bar held by the *Move* command ends with the transfer.

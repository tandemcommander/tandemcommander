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

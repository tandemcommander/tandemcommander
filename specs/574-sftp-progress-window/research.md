# Research: the window of an SFTP transfer

## R1 Where the transfer runs

**Decision**: the transfer runs in a worker thread, the window in the main thread, like the program's own Copy (`CProgressDialog`).

The item names two other ways; both were looked at first:

| way | why not |
|---|---|
| the window in a thread of its own, the transfer stays in the main thread | The main window waits and takes no message. A window of another thread that has it as its owner shares its input queue: one click on the main window blocks the keyboard and mouse of the progress window too. Without an owner it disappears behind the main window, which Windows calls "not responding" after 5 s. |
| messages are let through in the waiting of the link | Dragging or holding the title bar runs a loop of Windows inside the message: the transfer would stand still, and the time-out would end a healthy connection (FR-011). A box of the program that opens from a timer does the same. A long flush of the disk freezes the window. |

What the main thread does meanwhile is what it does during every dialog a plug-in shows from a method of its file system (the questions of this very transfer):
`AlreadyInPlugin` is above zero, so refreshes wait (`BeginStopRefresh`), the program refuses to close (`mainwnd3.cpp`, *cannot unload the plugin while we are in it*), the
main window is disabled. New is only that it lasts longer, and that the timer of the keep-alive comes while the connection is used by another thread, see R3.

## R2 The first half second

**Decision**: the main thread waits up to 500 ms for the end or a question of the worker and takes no message. Only then the window is shown and the messages go through.

Today keys pressed during a short copy stay in the queue and are used after it. With a disabled main window they would be thrown away. So a short transfer behaves exactly as before.

## R3 The connection belongs to one thread

`CSshLink` is used by one thread at a time. While the worker runs, `CSFTPSession` knows its thread: `NoRequest`, the gate of every request (feature 140), and `Keepalive` answer "no" to any other.
They change nothing of the session then, not even its last error text, which the worker may be reading. A second transfer is refused while one runs (a drop on the main window).

## R4 Questions of the worker

Every box of the transfer goes through one function. In the worker it hands the call over (an event and the request) and waits; the main thread shows the box above the window, or above the main
window while the progress window is not there yet. Called from the main thread (delete, attributes) it shows the box directly. The clock of the speed stands meanwhile.

`SalCreateFileEx`, `SalCreateDirectoryEx`, `GetErrorText`, `PrintDiskSizeU8`, `PrintTimeLeftU8` may be called in any thread (`spl_gen.h`); the log of the plug-in has its lock; the texts are
loaded in the connect worker already. The selection of the panel and the enumerator of an upload are for the main thread only: both are read whole before the worker starts.

## R5 Counting

Header of pure rules, `src/common/salxferprogress.h`, with `saltests`. Time is given by the caller.

- **Plan**: files and bytes known before the transfer, and a number of parts whose size is not known. Percent of the whole = done / plan, only when nothing is unknown and the plan is above 0.
- **A file** begins with its size (or "unknown") and its offset. Bytes add to the file and the whole. What exceeds the size makes the file and the plan larger. At its end, whole or not,
  the rest that did not come leaves the plan. The offset of a resumed file leaves the plan at once: it is no work of this operation.
- A percent shown never goes back within a file and within the operation: the largest one shown is kept, and 100 is shown only when nothing is left.
- **Speed**: bytes of the last 10 s of working time, in steps of 250 ms; known after 1 s of work. The clock stands during a question and before the first file.
- **Time left**: rest / speed, rounded as the program's own Copy does; a new value is taken at most every 0.5 to 10 s, sooner only when it differs by more than half. None without a speed or with an unknown part.

## R6 Uploads count what the server confirmed

`CSFTPSession::Write` says how much was sent. The link tells each write the server answered well (`TakeWrites`) to a function of the caller; so the numbers move during the close of the file as well,
where a slow line spends its last seconds. Downloads count what `Read` gave.

## R7 Reading the folders first

**Decision**: before a download the selected folders are listed, each once, into a tree that the transfer then uses. A folder that cannot be listed is left open and is listed in its turn, with the
messages of today: no message moves to another place. A link is asked about once as well, and the answer is kept.

The number of requests is the same as before in a copy, so the whole does not take longer; the first file comes later. A move asks once more about each folder (is it still one, and not a link?): 60 folders with
one small file each at 60 ms took 44.5 s instead of 40.9 s. Measured in `fix-log.md`. The protections do not read the tree: a source is removed only
when the server tells the same size *now*, a folder only when the server finds it empty.

Before an upload the local folders are counted (names and sizes, links are not entered, as the transfer does it).

## R8 The window

Dialog `IDD_TRANSFER` of the plug-in, made by `SalCreateDialogParamU8`, themed by `SFTPThemeDlgMsg` as the plug-in's other dialogs; bars and texts from `AttachProgressBar` and `AttachStaticText`, which
know Dark, scaling and UTF-8. The words are those of the program's own Copy window and have translations in all languages already ("speed: %s/s", "time left: %s", "%s of %s copied").

It is refreshed by a timer of 100 ms from a copy of the numbers; the worker never waits for the window.

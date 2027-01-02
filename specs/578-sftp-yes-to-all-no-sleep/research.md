# Research: the question, and the sleep

## 1. Which window

**Decision**: a window of the plug-in, drawn like `IDD_OVERWRITE` of the core (same caption, labels, buttons, order), in two templates: a download, and an upload with the sentence about hard links, ACL and extended attributes.

- `DialogOverwrite` of the program has *Yes* as its default button and no room for that sentence; `DialogQuestion` has the same default. The item forbids a default that changes a file, and a flag for it would be a change of the
  plug-in interface, which belongs to the maintainer.
- `SalMessageBoxEx` has no combination with five buttons.
- Both sides are known where the question is asked, so size and date cost no question to the server.

## 2. What *All* holds for

**Decision**: `CSftpOverwriteAnswers` keeps one answer for ordinary files, one for files of the server whose owner has no right to write, and one for files whose rights the server does not tell. *All* given for one of the last two covers the ordinary files too. The rest of the item's list is decided at other places already, before or after this question:
two sources for one target (`WasWritten`, `CRemoteWritten::Has`) before it, a read-only local file and lost streams after it. The question about continuing is only asked while nothing was answered for all.

*Skip All* ends both. A link counts as the file behind it.

**Alternative**: *All* also for read-only files of the server, as one *Yes* does today: against the words of the item. Asking about each of them: an upload over a Git repository would ask thousands of times.

## 3. How the sleep is prevented

**Decision**: `SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED)` on the worker of the transfer, taken back before a question is handed over and at the end. The request belongs to the thread: it cannot outlive it, whatever way
the transfer ends (`EndNow` waits for the worker). After *Cancel* it is not asked for again when a question was open.

**Alternative**: a power request with a reason text (`PowerCreateRequest`): only an administrator sees the text, and a handle has to be closed on every way out.

Measured at 7885edb1b: `CallNtPowerInformation(SystemExecutionState)` answers without rights, but it tells the state of the whole computer: another program held it at 1, with and without our request. So the probe records what the program
asks of Windows and what Windows answers (`TC_SFTP_PROBE_AWAKE`, debug builds).

**Limit**: with modern standby on battery Windows ends such requests a few minutes after the screen went off.

## 4. The consultants about the plan

codex: nine points, checked one by one. True and done: nothing on the stack of the worker may be read after the box when the file system was closed by force (`ShowBox` of today did); *All* and a read-only file of the server; *Cancel* is
"failed", not "skipped"; no new request after a cancel. Known limits: hard links of the server, modern standby. Not followed: a link or device of the server is written through after *All* as after *Yes* (the item does not name it); *All*
in the question about continuing. agy: six points, among them again the stack of the worker, read-only files and links. What both said about the finished diff: `fix-log.md`.

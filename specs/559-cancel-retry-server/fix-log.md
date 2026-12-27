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

Checks: `saltests --clean559` 396 checks, 0 failed (with 200 files exchanged by a user during the removal: all 200 there). `clean559_probe.ps1` on the Debug build,
rows for a local disk (L) and a share (N), registry identical after both runs:

| Rows | Result |
|---|---|
| DOC, PLAIN, USERDIR, TWICE, SWAPNEW, LIFE | PASS 11 of 11, 84 s; gaps 237 and 252 ms |
| REMADE, OTHERNAME, OTHERPROG, F7COPY, CLOSE, LIFE | PASS 11 of 11, 101 s; closing the program while the folder is held for good takes 1.9 s |

The hard links of the target (severity 1, rows LINKS of 557) are not changed; the reason is `research.md` R7.

## Part 2: Undelete after Retry

`src/common/salreopen.h`: the file is opened again as it is (`OPEN_EXISTING`), must be the same file by number and hold at least what was written; then the position is
set. Otherwise the error is shown again and *Retry* never ends with a damaged file. `safefile.cpp` uses it everywhere it opened again; the two unset variables are set.
Checks: `TestReopen559` with the old behaviour as the negative control, in the 396 checks above. The window itself is NOT DRIVEN by a probe yet.

## Notes

- **The maintainer's registry key**: one probe run was ended by its time limit while the probe itself went on; that one had started without the key and deleted it at
  its end. The key was imported from the copy made before the run; SHA-256 27B7AD2C... is the one recorded before the first probe of the feature. `run_probe.ps1` now waits
  for a probe that outlived its limit before it compares and restores.
- One probe folder was made in the root of `D:` at the beginning and was removed; since then everything is in `%TEMP%\tc559`.

# Closing report - 559-cancel-retry-server

Backlog item: unpack-repeated-after-cancel-leaves-or-deletes-an-empty - Unpack and Undelete: no lost file after Cancel or Retry, no hang on a server
Outcome: closed

## What changed

- **Clean-up after an unpack by an external program** (`salzonework.h`, `salzonerun.h`, `arcmark.*`, `pack3.cpp`): what the program has left in its temporary folder is noted once, when it ends or is told to;
  only what is on that list, is the same file and was not changed since is deleted, and the one last call the program still finishes. What the user saves, edits, copies or moves there stays. The rule is
  written over a table of all cases (`fix-log.md`, *What is the unpacker's*), with a test for every row. Of a new target folder only the folders this unpack
  made itself go, and only when they are empty.
- **Undelete** (`restore.cpp`, `fs2.cpp`, `salreopen.h`): *Retry* after a write error goes on in the same file; when it does not hold what was written, the error is shown again. A file that could not be
  finished is removed only when it is still the one Undelete made. *Skip All* returns only *Skip*.
- **A server that stops answering** (`salanswer.h`, `salfileio.cpp`, the panel, the Tree view, copy and move, the watch of folders in `snooper.cpp`): the calls the main thread needs are made by a helper thread;
  the window answers, says what it waits for and has *Cancel*; the program can be closed. What a late call still makes is undone when the server is back.
- `CHANGELOG.md`. `PRIVACY.md` and `README.md` were checked: no fact there changes. No text of the program is new.

## Measurements (before / after, commands)

`fix-log.md`. The main window did not answer: unpack 272 s, copy more than 5 minutes, a panel up to 199 s -> 0.26 s at most in the rows of unpack and copy; a panel that reads a folder is ended by its own window.
Undelete after *Retry*: a file that began with zeros -> the right content.

## Checks (encoding guard, build, saltests, probes - with numbers)

Encoding guard TOTAL: 0, all 29 guards and their tests ok; `build.cmd full` Debug and Release, `translator.vcxproj` from scratch succeeded; `saltests` 794,315 checks, 0 failed. Probes once on the final Release:
`freeze559` 42, `clean559` 21, `undelete559` 3, `mark558` 63, `mark557` 34, `motw554` 163 rows without a FAIL; `undelnames` (114) 32 rows and one whose expectation was older than feature 528, corrected.
The real 7-Zip with 6 GB files, *Cancel* on a local disk and on a share: nothing of it left in 10 of 10 runs, the document open beside it kept in 10 of 10.

## Reviews (findings and what was done)

Eight independent reviews (12 MUST in the first seven, all repaired; the last one without a MUST or SHOULD). Tables in `fix-log.md`, *Review*.

## Owed to a person (the lines added to the release checklist)

One line: the Esc key ends the reading of a panel and of the Tree view on a server that does not answer (there is no keyboard on the hidden desktop; *Close* of the same window is driven).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

The Tree view and the thread that watches the folders waited for a silent server; a folder moved into the temporary folder was deleted; *Cancel* during the questions of an overwriting move came after the target had
been deleted; the lock of the Debug handle list was held during a call.

## Limits

The window of a copy that already runs stays until the server or Windows ends the call; while a panel reads a folder, the main window does not answer, but Esc or *Close* ends it; plug-ins, packing to a server and
*Delete* there wait as before; a panel in a local folder that is a link to a server asks for its changes as before; a server silent for more than 5 minutes can keep the temporary folder; on a server that was silent at the end the file the unpacker was just writing stays (it cannot be told from a document saved then). SC-005 (less code) was not reached.

## New Inbox items (slug - title)

None.

Test data: the folder `%TEMP%\tc559` of this run was removed whole; nothing of this run is left in the root of a drive.

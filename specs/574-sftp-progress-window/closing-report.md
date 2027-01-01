# Closing report - 574-sftp-progress-window

Backlog item: sftp-window-with-the-progress-of-a-transfer - SFTP: a window with the progress of a transfer
Outcome: closed

## What changed

*Copy* and *Move* between an SFTP panel and the disk show one window from the first file to the last, in both directions: the name of the file, percent and bar of the file and of the whole, how much of how much,
the speed, the time left, and "File 3 of 20". Before there was a small window with the file name only, a new one for every file.

- The transfer runs on a thread of its own (`src/plugins/sftp/transfer.h`, `transfer.cpp`); the window stays in the main thread, can be moved and answers at a silent server.
- The numbers are what has arrived or what the server has confirmed (`src/common/salxferprogress.h`). A resumed file starts at its offset, a skipped or failed one leaves the rest right, waiting for an answer is no speed.
- Questions and errors are shown above the window. *Cancel*, Esc and the close button stop the transfer; afterwards no source of a move is removed and no file on the server replaced.
- A transfer shorter than half a second shows no window. Delete, attributes and F3 keep their small window.

The three decisions of the maintainer are followed: the content of the window, the window only (no queue, no parallel files), done after the change to libssh.

## Measurements (before / after, commands)

- The item: the row `WINDOW-down` of `probe/sftp574_probe.ps1` fails with the program before (no window, no numbers) and passes now, both ways.
- Stop: free in 0.8-1.4 s in every row, also at a silent server; the window answers at once.
- Speed (Release, both programs in turn): 200 MB, 500 files and 200 folders, fast line and 60 ms, both ways - equal within the noise (`fix-log.md`, *Speed*). A move of folders asks once more about each: 60 folders with
  one small file each at 60 ms 44.5 s instead of 40.9 s.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict`: `TOTAL: 0 finding(s)`; `build.cmd full`: exit 0; `translator.vcxproj` from scratch: built
- `saltests`: 801,822 checks, 0 failed (44 of them new)
- `sftp574_probe.ps1`: 20 rows, 0 failed; `sftp573_probe.ps1`: 40 rows, 0 failed
- Hostile suite: 772 of 772, 2 x 232 of 232, 4,348 of 4,348 with failing memory; unit harness of the plug-in 300 passed
- Translations: 11 languages, 0 gaps, `test_translate_fit.py` 48 OK, `slt --verify` byte-exact

## Reviews (findings and what was done)

Both consultants on the plan and on the finished diff (38 points, each with its answer in `fix-log.md`). One independent review: no MUST, one SHOULD and six NOTEs of severity 1-3; they are one Inbox item.

## Owed to a person (the lines added to the release checklist)

One line: dragging from the SFTP panel into Explorer, and the title bar held with a real mouse.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The size of a link on the server was that of the link, not of the file behind it, and so was compared and shown wrongly.

## New Inbox items (slug - title)

- sftp-small-leftovers-of-the-transfer-window - SFTP: small leftovers of the transfer window - a box after Cancel, one more request per moved folder

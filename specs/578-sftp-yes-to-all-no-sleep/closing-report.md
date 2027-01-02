# Closing report - 578-sftp-yes-to-all-no-sleep

Backlog item: sftp-yes-to-all-and-no-automatic-sleep-during-a-transfer - SFTP: "yes to all" for existing files, and no automatic sleep during a transfer
Outcome: closed

## What changed

1. The question about an existing file, in a download and an upload, a copy and a move, offers *Yes*, *All*, *Skip*, *Skip All* and *Cancel*, with sizes and dates of both files, like the program's own. *Skip* is the default. After *All* no
   existing file of the operation is asked about again, and a partly downloaded one is overwritten whole. *Cancel* stops the transfer (it skipped the rest before).
2. While a transfer works, Windows is asked not to let the computer fall asleep; the screen may turn off. It ends with the transfer and while a question waits.

Both decisions of the maintainer are followed. One thing to know: *All* does not cover read-only files of the server, but such a file is asked about **once** more - *All* in that window, which says "read-only", covers the other read-only ones
of the same operation. Asking about each would mean hundreds of questions over a Git repository.

Limits: newer notebooks (*Modern Standby*) end such a request on battery some minutes after the screen went off; hard links of a server cannot be noticed; a server with full Unicode case folding takes `straße` and `strasse` for one name.

`PRIVACY.md` and `README.md` state nothing that changed. No change of the plug-in interface.

## Measurements (before / after, commands)

- `probe/sftp578_probe.ps1`: a copy over 7 existing files asked 7 times -> once; an upload over 6 asked 6 times -> once. 26 of the first 29 rows failed with the program before; all 34 pass now.
- A request to stay awake: none before; now on while data move, off during a question and after each end (done, error, *Cancel*, lost connection).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict`: TOTAL: 0 finding(s); `build.cmd full`, `build.cmd portable`, `build.cmd`: BUILD SUCCEEDED; `src/common` and `src/vcxproj` unchanged, so `translator.vcxproj` was not needed
- `saltests`: 801,893 checks, 0 failed; harness of the plug-in 328 of 328; `test_translate_fit.py` 48 tests
- Probes on the last code: 574 20 rows, 575 35, 576 9, 577 6, 578 34; 0 failed

## Reviews (findings and what was done)

- agy and codex about the plan and about the finished diff: seven points repaired (`fix-log.md`).
- Review 1: 1 MUST (*All* at a link that leads nowhere covered read-only files), 2 SHOULD, 3 NOTE: repaired but one outside the item. Review 2: no MUST, no SHOULD, 4 NOTE of severity 1-2.

## Owed to a person (the lines added to the release checklist)

Two lines in `manual-checks-owed-before-the-next-release`: a long transfer with a short sleep setting, and an open question; the tooltip and a letter typed before the question.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A box read the stack of the worker after a forced close.
- A move to a server that does not tell two forms of an accented letter apart left one of two files.

## New Inbox items (slug - title)

- sftp-small-leftovers-of-the-second-review-of-578 - SFTP: small leftovers of the second review of 578 (message after Cancel, names with other case rules, one probe row)

## Left on the computer

Nothing: the run's own folder `%TEMP%\tc578`, two folders of failed harness builds and the containers of the probe of 574 were removed; Docker Desktop is stopped, as it was before.

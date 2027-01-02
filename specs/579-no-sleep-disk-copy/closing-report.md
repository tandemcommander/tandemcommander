# Closing report - 579-no-sleep-disk-copy

Backlog item: no-automatic-sleep-during-copying-on-disks - Copying on disks: no automatic sleep of the computer while an operation works
Outcome: closed

## What changed

While an operation of the progress window works (copy, move, delete, attributes, conversion), Windows is asked not to let the computer fall asleep by itself. The screen may turn off; the user's own sleep, a closed lid and a shutdown are not
prevented. The request ends with the operation, and while it is paused, waits in the queue, its menu or a question is open, and after *Cancel*. Every window has a request of its own, and it is made again after the computer wakes.

The maintainer's decision is followed. The worker is unchanged; `PRIVACY.md`, `README.md`, texts, stored values and the plug-in interface state or hold nothing that changed.

Limits: newer notebooks (*Modern Standby*) end such a request on battery some minutes after the screen went off; the box of Windows about rights, when deleting to the Recycle Bin, is not noticed as a question.

## Measurements (before / after, commands)

- `probe/awake579_probe.ps1`: nothing was asked of Windows before (14 rows fail); all 17 rows pass now. A copy of 30 files makes two calls, as one of a single file does: nothing is added for a file, so copying is not slower.
- `result_after.txt` is the run of all rows on the last code; `requeue` failed there because its first copy was too short, and passed with a longer one (`result_after_requeue.txt`).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `build.cmd`: BUILD SUCCEEDED; `translator.vcxproj` Release Win32 from scratch: built; `dialogs.cpp` compiled as Release; `check_encoding.py --strict`: TOTAL: 0 finding(s)
- `saltests`: 801,914 checks, 0 failed (before the last three lines in `dialogs.cpp`, which it does not contain)

## Reviews (findings and what was done)

- agy and codex about the plan, the finished diff, and codex about the last three lines: two points of the plan and one of the diff repaired (`research.md`, `fix-log.md`).
- Review 1: no MUST, 1 SHOULD (an operation sent back to the queue kept the request) repaired, 3 NOTE. Six mutants fail the rows they should.

## Owed to a person (the lines added to the release checklist)

One line in `manual-checks-owed-before-the-next-release`: a long copy with a short sleep setting, the same paused and with an open question, and the user's own sleep.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- *Pause*, *Cancel*, *Yes* and a quick *Minimize* stopped the operation for good.
- An operation sent back to the queue from its menu could run on for a moment.

## New Inbox items (slug - title)

- queue-of-operations-loses-a-start-at-the-wrong-moment - Queue of copy operations: a start that comes at the wrong moment is lost or comes twice

## Left on the computer

Nothing: `%TEMP%\tc579` was removed, also the reviewer's part of it.

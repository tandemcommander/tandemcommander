# Closing report - 577-sftp-sleep-of-computer

Backlog item: sftp-sleep-of-the-computer-ends-a-transfer - SFTP: a sleep of the computer ends a transfer whose connection still works
Outcome: closed

## What changed

1. A sleep of the computer, or a program that was stopped, no longer counts as silence of the server: what was left of the time-out is left still. A dead connection ends after it, *Cancel* works as before.
2. Before a downloaded temporary file takes the place of the old one, and before a move removes the file on the server, the identity of the local file is compared where the disk tells one. Another file is left
   alone, the old file and the source stay, and an existing message tells it.

No new text, no change of the library, of the plug-in interface or of what goes over the network; `PRIVACY.md` stays true.

Limits: the instant between the comparison and the action; a file on FAT made anew with the same number, size and date; a file system that gives a file another number at each open would refuse a good download over an
old file (none is known).

## Measurements (before / after, commands)

- `hostile_packets_server.py <client> sleep-` (the client is suspended for 3 s, time-out 1 s): 0 of 7 rows -> 7 of 7.
- `probe/sftp577_probe.ps1`: 3 of 6 rows failed (the old file overwritten by a file of somebody else, the source removed twice) -> 6 pass.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict`: `TOTAL: 0 finding(s)`; `build.cmd full` and `build.cmd portable`: BUILD SUCCEEDED; `src/common` and `src/vcxproj` unchanged, so `translator.vcxproj` was not needed
- `saltests`: 801,893 checks, 0 failed; harness of the plug-in 319 of 319
- Hostile suite: 837 rows, 2 x 297, 8,318 with failing memory; every row passes. In the whole run `sleep-dead-again-and-again` ended after 3.5 s and its row expected 3.9 s at least: the row was calculated wrongly,
  corrected and passed three times
- Probes on the last build: `sftp575_probe.ps1` 35 rows, `sftp576_probe.ps1` 9 rows, `sftp577_probe.ps1` 6 rows; 0 failed

## Reviews (findings and what was done)

One question to each consultant about the finished diff: four findings repaired (a sleep counted too much in the second rule of the wait; FAT; the clean-up; *Cancel* before the removal), three recorded as limits.
One independent review: no MUST, no SHOULD, four NOTE of severity 1-2 (`fix-log.md`, *Review*).

## Owed to a person (the lines added to the release checklist)

Two lines: a copy and a move to a FAT32 or exFAT stick; a real sleep during a download.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

Those of the consultants.

## New Inbox items (slug - title)

None.

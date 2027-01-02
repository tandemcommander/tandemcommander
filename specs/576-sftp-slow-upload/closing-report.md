# Closing report - 576-sftp-slow-upload

Backlog item: sftp-healthy-slow-upload-given-up-and-last-gaps-of-575 - SFTP: a healthy slow upload is given up, and the last narrow gaps of 575
Outcome: closed

## What changed

All six points were shown first (points 1-5 driven, point 6 read and then driven through a seam of the Debug build) and are repaired:

1. What the server has taken is a sign of life and counts at once, up to four writes since its last answer to one. Answers that are here are taken before each part of an upload.
2. An answer counts as it comes, at most what it may have; empty messages and bytes behind the data or names do not count.
3. *Delete*, *Change Attributes* and *Change Owner* ask about a folder again after its listing, and before the date of a folder is set.
4. A move to the server compares the identity of the local file where the disk tells one.
5. *Resume* compares and reads through one open file of the server.
6. A partial download whose identity is unknown stays, and the message names it with its full path. The temporary file of a replaced file is compared too.

No new text, no change of the library, of the plug-in interface or of what goes over the network; `PRIVACY.md` stays true.

Limits (`fix-log.md`, *The consultants on the finished change* and *Review*): a parent folder exchanged for a link, a file exchanged between the comparison and its removal, a file on the server with another beginning and
the same last 4 kB; more than 128,000 bytes in front of a renewal of the keys on a line that has become slow; a server that confirms nothing can hold an upload about 20 minutes, *Cancel* ends it at once.

## Measurements (before / after, commands)

- Rows of `hostile_packets_server.py` with a time-out of 1 s: upload after a quick download at 200 kB/s and 4 kB/s, one answer and one listing of 32,000 bytes at 4 kB/s: time-out after 1.1-4.2 s -> whole.
- `probe/sftp576_probe.ps1`: 5 of 9 rows failed (a file of another folder deleted or changed, another local file deleted, a file joined from two) -> 9 pass.
- Speed against the program before, Debug, in turn: see *Checks*.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict`: `TOTAL: 0 finding(s)`; `build.cmd full` and `build.cmd portable`: BUILD SUCCEEDED; `src/common` and `src/vcxproj` unchanged, so `translator.vcxproj` was not needed
- `saltests`: 801,893 checks, 0 failed; harness of the plug-in 307 of 307
- Hostile suite: 830 of 830, 2 x 290 of 290, 8,318 of 8,318 with failing memory
- Probes on the last build: `sftp573_probe.ps1` 40 rows, `sftp574_probe.ps1` 20, `sftp575_probe.ps1` 35, `sftp576_probe.ps1` 9; 0 failed (CANCEL-DOWN-STALL of 573 after the repair of the row, below)
- Speed (at most 10 % more): on the last build, best of 6: fast upload of one big file 2,515 / 2,456 ms, download 1,187 / 1,158 ms, many files up 1,143 / 1,143 ms, down 1,000 / 1,009 ms. On the first version of the link,
  best of 2: slow line, big file down 12,716 / 12,616 ms, up 8,842 / 8,839 ms, many files down 122,655 / 122,659 ms; many files up one round only, 153,783 / 155,551 ms (the run reached its time limit).

## Reviews (findings and what was done)

Both consultants on the plan and on the finished diff (each claim with its answer in `fix-log.md`); their findings led to the simpler rule of the link. Two independent reviews: the first one MUST (a slow upload was given up when
the server renewed the keys), repaired with a row of its own, and 3 NOTE; the second no MUST, no SHOULD, 3 NOTE of severity 1-3, recorded as limits.

## Owed to a person (the lines added to the release checklist)

One line: *Change Owner* of a folder (its menu is not driven on the hidden desktop; the lines are the same as in *Change Attributes*, which is driven).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

Those of the consultants and the reviews. The row RESUME-CUT of the probe of 575 cuts at the first close now, because the second one is gone. The row CANCEL-DOWN-STALL of
the probe of 573 stopped the line 1.5 s after the start, when a fast machine has the 200 MB whole (1.2 s): it slows the line first now, like the row for the upload; 3 of 3 runs pass.

## New Inbox items (slug - title)

None.

The run's own folder `%TEMP%\tc576` and its containers were removed; Docker Desktop and WSL are stopped, as they were before.

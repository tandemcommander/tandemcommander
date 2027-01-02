---
title: SFTP: a sleep of the computer ends a transfer whose connection still works
type: bug
status: in-progress
severity: 4
area: sftp
source: review:576
who: agent
created: 2027-01-02
updated: 2027-01-02
verified: 2027-01-02 4788dbd9b
effort: S
feature: 577
related: []
depends-on: []
reason: -
---

# SFTP: a sleep of the computer ends a transfer whose connection still works

## Problem

1. The computer sleeps during a transfer for longer than the time-out (30 s by default) and wakes up while the connection to the server still lives. The transfer ends at once with "The server did not answer in time": the time of the sleep counts as time the server was silent, and the connection is given up before it is looked at once.
2. Two narrow gaps next to the ones feature 576 has closed: when a downloaded file takes the place of an old one, the temporary file is not compared once more; when a download is a move, only the size of the local file is compared before the file on the server is removed. Another program would have to put its own file there in that moment.

## Evidence

Main 489766b05, found by both consultants in the last reading of feature 576, read in the code, not driven yet.

1. `src/plugins/sftp/sshlink.cpp` `OnWait`: `Deadline` is a time of `GetTickCount64`, which goes on during a sleep; `Crumbs` takes at most 1,000 ms between two looks for that reason, `Deadline` does not. The library calls `OnWait` before it polls the line again.
2. `operats.cpp` `DownloadOneFileImpl` (the call of `SalReplaceWithTempW`, about 1270) and `RemoveMovedFile` (about 1440); the identity of the temporary file is known there since 576.

## Expected

1. A sleep does not count as silence of the server: after it the connection has at least as much of the time-out left as before. A dead connection still ends after the time-out, *Cancel* works as before. Shown by a row whose clock jumps (a seam of the test build or the suspended test client), before and after; the computer of the maintainer is never put to sleep.
2. Both places compare the identity where the disk tells one; not known = as today. A file of somebody else is never put over the old one and is never the reason to remove the source; the user is told as in the neighbouring cases.

The hostile suite, the probes 575 and 576 and the full build pass.

## Notes

- One small item, one run, nothing beside these points. Ordered by the maintainer on 2027-01-01 as the end of the audit.
- Not needed: the speed cases (nothing in the way of the data changes), the slow line, other probes than 575 and 576 once at the end.
- One question to each consultant about the finished diff, one independent review. Findings of severity 1-3 go to *Inbox* and close the run.
- Recreating a file on FAT with the same number, size and date is a known limit of such disks.

## Log

- 2027-01-02 — created (source review:576)
- 2027-01-02 — edited Notes
- 2027-01-02 — moved to Next position 1
- 2027-01-02 — verified at 4788dbd9b: six rows of the hostile suite with a suspended client end at once after the sleep; point 2 read in operats.cpp
- 2027-01-02 — run started, feature 577

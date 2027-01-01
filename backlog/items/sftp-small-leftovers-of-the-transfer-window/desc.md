---
title: SFTP: small leftovers of the transfer window - a box after Cancel, one more request per moved folder
type: bug
status: new
severity: 3
area: sftp
source: review:574
who: agent
created: 2027-01-01
updated: 2027-01-01
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# SFTP: small leftovers of the transfer window - a box after Cancel, one more request per moved folder

## Problem

Small things the review of feature 574 (the window of an SFTP transfer) has left. None of them loses data.

1. *Cancel* during a move from a server that has just stopped answering can show a box "Cannot delete ...: The connection to the server was lost. (The operation was cancelled.) - the local copy could not be
   confirmed complete". The user has stopped it, so there is nothing to tell.
2. A move of folders from the server asks once more about each folder before its files are moved. 60 folders with one small file each took 9 % longer at 60 ms; a tree of empty folders would take about 20 % longer
   (counted, not measured).
3. *Cancel* after the last byte of a download still lets the new file replace the old local one. The new one is whole.
4. While the folders of a large tree are read, the window says only "Reading folders...", without how many.
5. The percent of the whole may stand too high for a while when the sizes of the plan were wrong, because it never goes back.

## Evidence

`src/plugins/sftp/operats.cpp` at 0f8b73f2c; review in `specs/574-sftp-progress-window/fix-log.md`, *Review*.

1. `RemoveMovedFile`: after `Stat` ended by the stop, `ReportNotRemoved` gets `IDS_WHY_COPYNOTCONFIRMED`, not the text of the session, so `ShowRequestError` does not recognise the stop. Seen in 2 of 24 rounds:
   100 small files moved down with `delay 30` of the relay, the line set to `stall`, then *Cancel*. The code was the same before 574.
2. `DownloadDir`: the `Stat` (lstat) of a folder read before the transfer, only in a move (it protects against a link that took the folder's place). 44,489 ms against 40,933 ms.
3. `DownloadOneFileImpl`: no `CheckCancel` between the end of the data and `SalReplaceWithTempW`. The upload asks there. The same before 574.
4. `DownloadWork` calls `PlanDownloadItems` for everything before the first file.
5. `src/common/salxferprogress.h`, the percent of the whole: with random wrong sizes 1.5 % of the looks were more than 3 points too high, with right sizes none.

## Expected

- After *Cancel* no box tells that a source could not be removed, also at a silent server; a temporary file that had to stay is still named. A row of the probe stops a move of many small files at a silent line.
- A move does not ask about a folder in which nothing was listed: there is nothing in it to remove, and the server refuses to remove a link as a folder.
- A download stopped before its temporary file takes the place of the old file leaves the old file as it is.
- While folders are read the window shows how many have been read.
- Point 5 is either corrected or recorded as decided.

## Log

- 2027-01-01 — created (source review:574)
- 2027-01-01 — moved to Inbox

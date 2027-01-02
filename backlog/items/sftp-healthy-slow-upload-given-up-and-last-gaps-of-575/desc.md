---
title: SFTP: a healthy slow upload is given up, and the last narrow gaps of 575
type: bug
status: in-progress
severity: 6
area: sftp
source: review:575
who: agent
created: 2027-01-02
updated: 2027-01-02
verified: 2027-01-02 42027dc64
effort: M
feature: 576
related: []
depends-on: []
reason: -
---

# SFTP: a healthy slow upload is given up, and the last narrow gaps of 575

## Problem

Found when the two consultants read the finished feature 575. Points 1 and 2 are regressions of 575, the rest are narrow gaps its repairs have left.

1. The rule against a server that sends only crumbs ends a healthy slow upload. After a quick download the same connection puts up to 56 parts (1.8 MB) on their way before it looks at the first answer, and nothing counts as brought until then. With the default time-out of 30 s an upload at about 14 kB/s ends with the time-out, with 10 s one at about 44 kB/s. The maintainer's lines of 40 kB/s and less must keep working.
2. The same rule counts a part of a download or a listing only when the whole answer is here (32,000 bytes, a listing up to 256 kB): with a time-out of 5 s a line of 1.5 kB/s is given up, with 30 s a large answer of a listing at 2 kB/s.
3. *Delete* of a folder asks whether it still is a folder before the listing, not after it. A folder replaced by a link while it is being read: files of another folder of the server are deleted. The move asks again there; *Change Permissions* and *Change Owner* with subfolders are to be looked at too.
4. A move to the server compares size and date of the local file before it removes it, not its identity: another file with the same size and date put there meanwhile is removed.
5. *Resume* compares the last part through one open file of the server and reads the rest through another: a file replaced between the two is joined to the old beginning.
6. A partial download that cannot be removed through its handle is removed by name also when its identity is not known.

## Evidence

Main a09cdfdf2, read in the code, none of them driven yet.

1. `src/plugins/sftp/sshlink.cpp` `Write` (`file->Count < Ahead`, no `Ramp` as in `AskAhead`; `TakeWrites` finds no answer because only `Receive` fetches one), `Crumbs` (371-391), `Ahead` belongs to the connection and only falls by one at a time (930). `upload-slow-close` and `slow-line-4k` do not reach it: the first ramps from 2, the second only reads. In 574 there was no such rule.
2. `sshlink.cpp` `ReadAll`, `Brought` called at 1342, 1512, 1528, 1639 after the whole answer. `slow-line-4k` uses answers of 1,000 bytes.
3. `operats.cpp` `DeleteRecursive` (3254, listing at 3261, children from 3273); the second question of the move stands at 1530.
4. `operats.cpp` `IsStillSent` (volume and file index of `BY_HANDLE_FILE_INFORMATION` are at hand in both).
5. `operats.cpp` `LocalPartIsSame` (799-826, called at 892 and 911) opens and closes its own file; `DownloadOneFileImpl` opens again (1007).
6. `operats.cpp` `CloseAndRemoveMade` (about 940-953).

A seventh finding is left: two local files moved over two links of the server that lead to two hard links of one file. SFTP does not tell that two names are one file.

## Expected

Each point is shown first, repaired and shown again; one that is no defect is recorded with its reason.

1. An upload after a quick download over a line that takes 4 kB/s ends whole at a time-out of 1 s in the test, in the same proportion as `slow-line-4k`; the answers that are here are taken without waiting. A row of the hostile suite: a quick download, then a slow upload over the same connection.
2. What has come of an answer that is asked for counts at once; messages that carry nothing do not count, and an answer cannot count for more than it may have. A row with one answer of 32,000 bytes at 4 kB/s. All rows `crumbs-*` and `endless-*` still end.
3. After the listing and before anything in it is removed or changed the folder is asked about again. Rows as DELETE-SWAPPED and CHMOD-SWAPPED, with the exchange during the listing.
4. The identity is compared as well where the disk tells one.
5. The last comparison goes through the file that is then read.
6. Not known = it stays, and the user is told where it is.

Speed within 10 % in the eight cases of 574 (at least the fast upload and download, big and many); the hostile suite, the probes of 573, 574 and 575, `saltests` and the full build pass.

## Notes

- One item, one run, not to be split; nothing beside these points.
- Ordered by the maintainer on 2027-01-01 as a part of the audit ("find the problems and repair them").
- Consultants: the plan for points 1 and 2 in one question to each, and the finished diff; one independent review.
- At most two copies of the program at once in the probes, without build products.

## Log

- 2027-01-02 — created (source review:575)
- 2027-01-02 — edited Notes
- 2027-01-02 — moved to Next position 1
- 2027-01-02 — verified at 42027dc64: points 1 and 2 driven at 42027dc64 (suite rows: time-out after 4.2 s and 1.1 s on healthy lines), points 3-6 read in the code
- 2027-01-02 — run started, feature 576

# Closing report - 539-folder-streams-on-merge
Backlog item: move-into-an-existing-folder-loses-the-folder-streams - Moving a folder into an existing folder loses its own alternate streams
Outcome: closed

## What changed

- `CFilesWindow::BuildScriptDir` (`src/fileswn6.cpp`) reads the folder's own streams for an existing target folder too: on NTFS they are
  prepared for copying, on a disk without streams the "streams will be lost" question comes.
- The worker (`src/worker.cpp`: `DoCreateDir`, `DoCopyADS`) merges them into the existing folder, also into one that appears while the
  operation runs. What is missing is added; the same data is left alone; other data under the same name asks as for a file
  (`src/common/saldirstreams.h`). All questions come before anything is written.
- *Skip* keeps both streams, and the moved folder stays with its own (`OPFL_KEEP_SOURCE_DIR`). *Cancel* or a skipped error takes back only
  what was added. A read-only target folder takes the streams and stays read-only.
- The manual (`basicwork_copy.htm`, `basicwork_move.htm`) says so.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Moving a folder over a folder of the same name lost the data streams of the folder itself** (feature 539): some programs keep data
  in alternate streams of a folder. When such a folder was moved or copied to a place where a folder of that name existed, the
  streams were left out without a word and a move then deleted them with the source. They now get into the existing folder. If it
  has a stream of the same name with other data, the usual overwrite question comes; *Skip* keeps both, each on its side. On a
  disk that cannot hold streams (FAT32) the "streams will be lost" question comes, and *Skip* or *Cancel* leaves the source as it was.

## Measurements (before / after, commands)

`probe/ads539_sbx.ps1 -Builds before=<tree>,after=<tree> -Out <folder> [-Heap]` in Windows Sandbox, virtual NTFS and FAT32 disks:
- before (6ba1117ac): 16 rows FAIL - no question, the streams missing in the target, the moved source gone; the controls PASS;
- after (2ac08af50): 24 of 24 rows and LIFE PASS, without and with page heap; nine more rows of the second reviewer PASS.
`probe/result_before.txt`, `probe/result_after.txt`, `fix-log.md`.

## Checks

Encoding guard `TOTAL: 0 finding(s)`; path buffer and code-page call guards clean; `build.cmd` and `build.cmd full release` succeeded;
`saltests` 777106 checks, 0 failed. No UI string changed.

## Reviews

- Outside helper `codex` (additional): one true MUST - *Cancel* at a stream question could delete the target folder's own streams. Shown with
  page heap (60 of 61 gone), fixed, guarded by the rows DIFF-CANCELMANY and RV-YESCANCEL (run them with `-Heap`). `agy` was at its quota.
- Review 1: no MUST, no SHOULD, notes of severity 1 - 2. Review 2 (after the fix): no MUST, no SHOULD, four notes of severity 1 - 2.

The maintainer's decision "stop rules count ten" is a rule of the procedure, not of what is built (the spec says so); the limits were not reached.

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: a folder with a stream moved onto a network share. The CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A new folder skipped because of its streams counted them twice in the transferred size.
- After *Skip* at the "streams will be lost" question of a nested folder the outer one lost its read-only attribute and an error came.
- "Skip empty directories" left the stream sizes of the folders it leaves out in the totals.

## New Inbox items

None.

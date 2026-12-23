---
title: Moving a folder into an existing folder loses its own alternate streams
type: bug
status: in-progress
severity: 7
area: data-safety
source: review:526
who: agent
created: 2026-12-22
updated: 2026-12-23
verified: 2026-12-23 6ba1117ac
effort: M
feature: 539
related: []
depends-on: []
reason: -
---

# Moving a folder into an existing folder loses its own alternate streams

## Problem

A folder can have alternate streams of its own (some programs keep data there). When the user moves such a
folder to a place where a folder of the same name exists already, the two are merged and the moved folder is
deleted. Its own streams are neither copied nor asked about, also when the target is a FAT32 disk that cannot
hold them. They are lost without a word. Streams of the files inside are handled.

## Evidence

By reading at 989db5f73, not reproduced. `CFilesWindow::BuildScriptDir` (`src/fileswn6.cpp`): the block after
`if (sourcePathSupADS)` reads the streams only when `targetPathState` is `tpsEncryptedNotExisting` or
`tpsNotEncryptedNotExisting`; for an existing target `ocCreateDir` is added without `OPFL_COPY_ADS`, and for a move
the source folder gets `ocDeleteDir` at the end. Found by an outside reader (codex) in the review of 526 and
checked in the code; present before 526.

## Expected

- Moving a folder with a stream of its own into an existing folder on NTFS keeps the stream in the target, or asks.
- The same to FAT32 asks the "streams will be lost" question; *Cancel* and *Skip* leave the source as it was.
- Copying asks or copies in the same way.
- A probe on a virtual disk shows both, before and after.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)

## Log

- 2026-12-22 — created (source review:526)
- 2026-12-23 — moved to Next position 2
- 2026-12-23 — maintainer decisions of the batch of 2026-12-23
- 2026-12-23 — verified at 6ba1117ac: reproduced on the Release build of 6ba1117ac in Windows Sandbox: the streams are gone without a question
- 2026-12-23 — run started, feature 539

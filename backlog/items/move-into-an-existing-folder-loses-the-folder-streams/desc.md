---
title: Moving a folder into an existing folder loses its own alternate streams
type: bug
status: open
severity: 7
area: data-safety
source: review:526
who: agent
created: 2026-12-22
updated: 2026-12-23
verified: -
effort: M
feature: -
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

## Log

- 2026-12-22 — created (source review:526)
- 2026-12-23 — moved to Next position 2

---
title: Viewer exit after the long-line question still scans a huge line
type: bug
status: new
severity: 3
area: viewer
source: review:515
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Viewer exit after the long-line question still scans a huge line

## Problem

When the program exits while the internal viewer asks "This file contains line with more than 10000 characters ... hexadecimal mode?", feature 515 answers the question No (the most conservative answer, the file stays in text mode) and lets the viewer close once its code is back at the top. On a very large file made of one line, the rest of `OpenFile` after that No can take longer than the exit's short wait for viewers: the exit then kills the viewer thread - the viewer's settings are not saved and a disk-cache copy (a file viewed from an archive) stays in TEMP. Far better than the crash before 515, but the close is not clean in that case.

## Evidence

- Review 4 of feature 515, NOTE 2, and the codex second opinion of review 2 (`specs/515-viewer-close-in-box/fix-log.md`, *Review*).
- At c6c71e9f3: the question is asked from `FindPreviousEOL` (`src/viewer*.cpp`, `IDS_VIEWER_BINFILE` via `SalMessageBoxViewerPaintBlocked`); the exit's wait in `src/mainwnd3.cpp` after `ViewerWindowQueue.BroadcastMessage(WM_CLOSE, 0, VIEWER_WMCLOSE_PROGRAMEXIT)` (line 7727) is about 300 ms after the last viewer closed; then `TerminateAuxThreads`.
- Not measured: how long a forced No takes on a 1 GB one-line file.

## Expected

A close that comes while the viewer is still opening a file stops the opening (for example the viewer checks a pending close after the question and abandons `OpenFile`), so the viewer closes within the exit's wait also for a huge one-line file; no disk-cache copy is left.

## Notes

Measure first: a probe row like `X32000` of `specs/515-viewer-close-in-box/probe/hcf3_probe.ps1` with a file of a few hundred MB in one line, viewed from a ZIP, counting the copies left in TEMP.

## Log

- 2026-12-21 — created (source review:515)

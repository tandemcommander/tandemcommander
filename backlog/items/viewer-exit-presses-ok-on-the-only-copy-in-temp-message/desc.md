---
title: Viewer exit presses OK on the only-copy-in-temp message unread
type: bug
status: new
severity: 3
area: viewer
source: review:515
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: [zip-does-not-say-the-temporary-file-is-the-only-copy]
depends-on: []
reason: -
---

# Viewer exit presses OK on the only-copy-in-temp message unread

## Problem

When the internal viewer's Save As / Copy to File cannot finish writing the target, it shows `IDS_VIEWERCOPYKEPTTEMP` ("... the only copy is in <temp file>", OK only). Since feature 515 a close of the viewer alone leaves that box for the person, but when the program exits while it is open the exit's close presses OK for the person: the box vanishes unread, and the person never learns where the only copy of the data is. The temporary file stays on disk (no data is deleted), and before 515 the box was lost too (destroyed with the window, or the program crashed) - not a regression, but the message is still lost.

## Evidence

- Review 4 of feature 515, NOTE 1 (`specs/515-viewer-close-in-box/fix-log.md`, *Review*).
- At c6c71e9f3: `src/viewer3.cpp:2114` (`text.Printf(LoadStrU8(IDS_VIEWERCOPYKEPTTEMP), ...)`), `ViewerEndOwnDialogsProc` (`src/viewer3.cpp:476`, `SalLoopCancelCommand(..., hasOk, SalNestedClosePendingForExit(...))`), the exit's broadcast `src/mainwnd3.cpp:7727` (`VIEWER_WMCLOSE_PROGRAMEXIT`) and its short wait (`Sleep(100)` / 300 ms loop after it).

## Expected

The person can still find the only copy after an exit that closed such a box: for example the text is kept where it survives the exit (the program's log, or a message shown at the next start), or the exit waits while such a box is open. Nothing is deleted either way.

## Notes

Related: `zip-does-not-say-the-temporary-file-is-the-only-copy` (the same kind of message in the ZIP plug-in). Pressing OK at the exit was chosen in 515 because the exit kills a viewer thread still open after its short wait, which left the viewer's disk-cache copy in TEMP (review 3).

## Log

- 2026-12-21 — created (source review:515)

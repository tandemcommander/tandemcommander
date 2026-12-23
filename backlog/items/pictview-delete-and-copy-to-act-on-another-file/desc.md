---
title: PictView: Delete and Copy To act on another file when a name ends with a dot or a space
type: bug
status: new
severity: 7
area: pictview
source: review:542
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# PictView: Delete and Copy To act on another file when a name ends with a dot or a space

## Problem

A picture whose name - or whose folder's name - ends with a dot or a space is shown by PictView under its own name, but Delete and
"Copy To" in the PictView window act on the file Windows reads the name as: with `dir.\photo.png` open and `dir\photo.png` beside it,
Delete removes `dir\photo.png` (with Shift for good) and the picture that is shown stays.

## Evidence

Found by review 3 of feature 542 at 8872f3938, checked in the code by the run; the shell call was measured on its own, the PictView window
was not driven. Older than 542.

- `src/plugins/pictview/render1.cpp`, `MakeSHFileOpListW` (`SplU8ToWAlloc`, the plain path), used by `CRendererWindow::OnDelete` and
  `OnCopyTo` with `SHFileOperationW`; the picture itself is opened by the exact path (`SplU8ToWExtAlloc`).
- Measured: `SHFileOperationW(FO_DELETE)` on `dir.\photo.png` returned 0, `dir.\photo.png` stayed and `dir\photo.png` was gone.
- The message feature 542 shows for such items (`IDS_SHELLNAME_REFUSED`) offers View for them.

## Expected

Delete and "Copy To" act on exactly the shown picture, or are refused with a message; never on another file. A probe drives both in the
sandbox with the pair above, with an ordinary name as the control.

## Log

- 2026-12-23 — created (source review:542)
- 2026-12-23 — related item drag-and-drop-and-the-shell-context-menu-act-on-twin-when done in feature 542

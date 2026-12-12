---
title: The Find ignore list copies a path longer than 259 bytes into a fixed buffer
type: bug
status: in-progress
severity: 7
area: long-paths
source: review:468
who: agent
created: 2026-12-12
updated: 2026-12-12
verified: 2026-12-12 dfb64651
effort: S
feature: 469
related: []
depends-on: []
reason: -
---

# The Find ignore list copies a path longer than 259 bytes into a fixed buffer

## Problem

The Find dialog's ignore list (Find > Options > Ignore) shows its paths in an edit list box whose display buffer holds `MAX_PATH` (260) bytes. Its owner copies each item's path into that buffer with `strcpy`, without a length check, on every redraw. A path can be longer: the Find log's *Ignore* command adds the folder of a long-path error, and the configuration loader keeps the path as a heap string of any length. A path of more than 259 UTF-8 bytes then writes past the end of `CEditListBox::Buffer` (a heap object) - a crash or a corrupted heap.

## Evidence

Found by reading in the review of feature 468 (not driven):
- `src/finddlg2.cpp` `CFindIgnoreDialog` EDTLBN_GETDISPINFO `edtlbGetData`: `strcpy(dispInfo->Buffer, item->Path);` - `dispInfo->Buffer` is `CEditListBox::Buffer[MAX_PATH]` (`src/edtlbwnd.h`), filled for every redraw (`CEditListBox::OnDrawItem`).
- `src/find.cpp` `CFindIgnore::Add`: `item->Path = DupStr(path);` - no length limit.
- `src/finddlg2.cpp` `CFindLogDialog::OnIgnore` adds the path of a Find log entry; the log holds long-path folder errors (`src/find.cpp`, the search of a deep folder).

## Expected

No path of any length overflows the list's buffer. The list shows a long path whole or cut at a whole letter for display only (never stored cut), and an in-place edit of such an item refuses or keeps the whole path. A probe adds a path of more than 260 bytes to the ignore list and opens it: no crash, the stored path unchanged.

## Log

- 2026-12-12 — created (source review:468)
- 2026-12-12 — moved to Next position 1
- 2026-12-12 — verified at dfb64651: reproduced at dfb64651: probe find469 - Find log Ignore of a 495-byte folder overwrites the list (DeleteObject error at close); a long configured path loads empty with Error Loading Configuration and then ignores every subfolder
- 2026-12-12 — run started, feature 469

---
title: Bottom toolbar shows no Rename in Place (Shift+F6) when Shift is held
type: improvement
status: in-progress
severity: 3
area: panels-ui
source: github#24
who: agent
created: 2026-11-29
updated: 2026-11-29
verified: 2026-11-29 2e6ecaa0
effort: S
feature: 431
related: [check-shift-f6-rename-in-place-with-a-real-keyboard-and-an]
depends-on: []
reason: -
---

# Bottom toolbar shows no Rename in Place (Shift+F6) when Shift is held

## Problem

Since 0.3.0 (feature 346) Shift+F6 renames the focused item in place (Files > *Rename in
Place*, `CM_QUICKRENAMEINPLACE`). The bottom toolbar (the F1-F12 bar) does not offer it: while
the user holds Shift the F6 button is empty, so a user who learns the keys from the bar never
finds the command. The reporter also suggested Shift+F2 as a more natural key (F2 is the Rename
dialog); the maintainer answered that Shift+F6 stays for compatibility with other commanders and
that the bar should show the hint.

## Evidence

GitHub issue #24 (https://github.com/tandemcommander/tandemcommander/issues/24), reported on
0.3.0 with a screenshot of the Shift layer of the bar. At a8f3c7fc, by reading:
`src/toolbar4.cpp:1333` - the `btbdShift` row of the bottom toolbar's button table has
`{TBBE_TERMINATOR}` for F6 (F2, F5, F11, F12 are empty too). The command exists:
`src/mainwnd3.cpp:4314` (`case CM_QUICKRENAMEINPLACE`), menu entry `src/menu4.cpp:66`
(`IDS_MENU_FILES_RENAMEINPLACE`, enabler `EnablerQuickRename`).

## Expected

With Shift held, the bottom toolbar's F6 button shows *Rename in Place* (a short label in all
enabled languages) with an icon of the active icon set; clicking it does what Shift+F6 does, and
it is disabled when `EnablerQuickRename` is off (`..`, archives, a file system without
`FS_SERVICE_QUICKRENAME`). Without Shift the bar is unchanged. A hidden-desktop probe checks the
button's command id and state in the Shift layer.

## Notes

Severity 3: importance of a usual request, nice to have - the command works and is in the Files
menu; the bar only fails to advertise it; one reporter, the maintainer agreed in a comment;
GitHub labels: enhancement, ai backlog.
A new bottom-toolbar button needs a `TBBE_` entry and, if it gets its own icon, a Fluent 2 file
and its dark variant (`tools/brand/fluent-icons/`, `check_iconset.py`, rule 416); reusing the
Rename icon avoids that. A new label string needs the two-stage `.slt` refresh (084).
Shift+F2 as an alias is not part of this item (maintainer comment 2026-11-29 on the issue).
Related: `check-shift-f6-rename-in-place-with-a-real-keyboard-and-an` (the person check of 346).

## Log

- 2026-11-29 — created (source github#24)
- 2026-11-29 — fields set from the issue text and labels
- 2026-11-29 — moved to Next position 1
- 2026-11-29 — verified at 2e6ecaa0: still present at 2e6ecaa0: probe btb431 (hidden desktop, Shift held) - Shift layer F6 draws no label, is grayed, a click opens no edit
- 2026-11-29 — run started, feature 431

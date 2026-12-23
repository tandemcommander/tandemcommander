---
title: Find window: deleting a folder together with items inside it shows a Recycle Bin error
type: bug
status: new
severity: 3
area: file-ops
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

# Find window: deleting a folder together with items inside it shows a Recycle Bin error

## Problem

When the user selects a folder and items inside it in the Find window and deletes them to the Recycle Bin, the shell shows its window
"Access to the Recycle Bin was denied" on the way, also with ordinary names. The items are deleted; the message is only confusing.

## Evidence

Seen in Windows Sandbox by review 2 of feature 542, on the build before that feature and after it, with ordinary names too (Find `*` in a
folder `D` holding `o.txt` and `sub\a.txt`, all selected, Delete).

- The Find window hands both the folder and what is in it to one shell delete (`src/finddlg2.cpp`, `CShellDelete`); the cause was not
  looked for further. The program's own permanent delete already leaves such items to their folder (`src/saldelscript.cpp`).

## Expected

Such a selection goes to the Recycle Bin without the shell's error window; what is deleted stays the same.

## Log

- 2026-12-23 — created (source review:542)
- 2026-12-23 — related item drag-and-drop-and-the-shell-context-menu-act-on-twin-when done in feature 542

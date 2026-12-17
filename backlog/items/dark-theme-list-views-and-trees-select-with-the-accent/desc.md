---
title: Dark theme: list views and trees select with the accent colour and an accent focus frame
type: bug
status: new
severity: 2
area: panels-ui
source: review:512
who: agent
created: 2026-12-17
updated: 2026-12-17
verified: -
effort: L
feature: -
related: []
depends-on: []
reason: -
---

# Dark theme: list views and trees select with the accent colour and an accent focus frame

## Problem

In Dark, list views in dialogs select rows with #2D4960 and a #0078D4 focus frame, and the Configuration page tree with #626262 and a #60CDFF frame. The program's palette selection is #264F78 (unfocused #464646) without an accent frame, so selections look different from the panels and the core's lists.

## Evidence

Feature 512 assessment, finding F-22 (specs/512-dark-program-wide/review/consolidated.md): Plugins Manager, Undelete disk list, Checksum Calculate / Verify, the tree of every `core-config-*` capture (`probe/captures_after7/`). Windows draws it (`DarkMode_Explorer` list-view / tree style). Both are dark and legible today (tree text 5.35:1).

## Expected

One selection look in Dark: the palette's #264F78 / #464646 rows, no accent frame, in every list view and tree of the core and the plug-ins. The documented route is the parent's `NM_CUSTOMDRAW` (clear `CDIS_SELECTED`, paint the palette selection) in every host dialog - several already answer custom draw (Find results, Plugins Manager, Checksum). Doing only the tree would leave two looks.

## Log

- 2026-12-17 — created (source review:512)

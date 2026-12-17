---
title: Dark theme: group box frames are nearly invisible
type: bug
status: new
severity: 2
area: panels-ui
source: review:511
who: agent
created: 2026-12-17
updated: 2026-12-17
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Dark theme: group box frames are nearly invisible

## Problem

In Dark the etched frame of a group box is drawn in very dark lines on the dark dialog face, about 1.3 to 1, so the grouping is hard to see.

## Evidence

At `7661b3d2`: `ThemeGroupBoxSubclassProc` (`src/themes.cpp`, around line 795) draws the frame with
`ThemeDrawEdge(hDC, &frame, EDGE_ETCHED, BF_RECT)` in the Dark 3D colours; a verification agent of
feature 511 measured the frame lines at `#101010` on the `#2D2D2D` face (about 1.3:1) in
`specs/511-dark-pictview-menus/probe/captures_after/dlg_settings*_DARK.png` (PictView settings,
"Thumbnails in file panels"). Pre-existing (049), outside 511's scope.

## Expected

Group box frames in Dark are visible, like the separators of feature 511.

## Log

- 2026-12-17 — created (source review:511)

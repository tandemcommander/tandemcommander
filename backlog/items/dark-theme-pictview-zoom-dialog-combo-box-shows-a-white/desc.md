---
title: Dark theme: PictView Zoom dialog combo box shows a white focus frame
type: bug
status: new
severity: 2
area: pictview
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

# Dark theme: PictView Zoom dialog combo box shows a white focus frame

## Problem

In Dark the zoom combo box of the PictView Zoom dialog draws a white focus frame that stands out on the dark dialog.

## Evidence

`specs/511-dark-pictview-menus/probe/captures_after/dlg_zoom_DARK.png` (feature 511, at
`7661b3d2`): the focused zoom combo box of the PictView Zoom dialog has a white focus frame; the
combo box gets the system's dark combo theme. Reported by a verification agent of 511
(pre-existing, outside its scope); the exact drawing site is not verified.

## Expected

The focus frame uses the Dark colours.

## Log

- 2026-12-17 — created (source review:511)

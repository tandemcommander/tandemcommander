---
title: Dark theme: a PrintWindow copy of the viewer shows a light row under the menu bar
type: bug
status: new
severity: 1
area: viewer
source: review:512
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

# Dark theme: a PrintWindow copy of the viewer shows a light row under the menu bar

## Problem

A full-content PrintWindow copy of the internal viewer or PE Viewer in Dark has a 984-px light (#F0F0F0) row under the menu bar. The window on the screen (window DC) is dark there since feature 512. Screenshot and accessibility tools that use PrintWindow show the light row.

## Evidence

Feature 512: `probe/captures_after7/core-viewer-window__dark.png` and `peviewer-window__dark.png` row 50, against `core-viewer-window-surface__dark.png` / `peviewer-window-surface__dark.png` (clean). The row under the bar is painted after WM_NCPAINT / WM_NCACTIVATE and in WM_PRINT (`src/viewer3.cpp`, `ThemeDarkMenuPaintBarLine` in `src/common/themes_darkmenu.h`); PW_RENDERFULLCONTENT does not go through either. after6 once showed the core viewer clean. Checker iterations 2-3, severity 1.

## Expected

A PrintWindow copy of the viewers in Dark has no light row under the menu bar, or the limit is documented.

## Log

- 2026-12-17 — created (source review:512)

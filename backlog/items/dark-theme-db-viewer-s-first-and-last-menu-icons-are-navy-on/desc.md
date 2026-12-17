---
title: Dark theme: DB Viewer's First and Last menu icons are navy on the dark face
type: bug
status: new
severity: 1
area: other-plugins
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

# Dark theme: DB Viewer's First and Last menu icons are navy on the dark face

## Problem

In DB Viewer's menu in Dark, the First / Last icons are #00309C on the #2D2D2D face (1.25:1) and are hard to see.

## Evidence

Feature 512 assessment, finding F-33 (specs/512-dark-program-wide/review/consolidated.md); capture `probe/captures_after7/dbviewer-menu-1-sub-row3__dark.png`. DB Viewer's legacy menu bitmaps go through the shared glyph rule of feature 029 (`ThemeDarkAdaptGlyphColor`, `src/common/themes_palette.h`), which leaves saturated colours whose largest channel is >= 120 unchanged (#9C = 156).

## Expected

The icons are legible in Dark (>= 3:1 against the face). Either a Dark bitmap for DB Viewer or a refinement of the glyph rule - the latter re-colours every legacy glyph in the program and needs a program-wide check.

## Log

- 2026-12-17 — created (source review:512)

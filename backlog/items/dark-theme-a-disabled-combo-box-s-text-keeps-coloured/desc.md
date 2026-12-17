---
title: Dark theme: a disabled combo box's text keeps coloured ClearType fringes
type: bug
status: new
severity: 1
area: panels-ui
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

# Dark theme: a disabled combo box's text keeps coloured ClearType fringes

## Problem

In Dark the text of a disabled combo box is flat #969696, but its ClearType fringes keep a coloured tint around the glyphs.

## Evidence

Feature 512 checker iterations 2 and 3 (`specs/512-dark-program-wide/review/check_2_a.md`, `check_3_a.md`, severity 1-2): `probe/captures_after7/core-state-combo-disabled__dark.png`. Drawn by `ThemePaintDisabledCombo` (`src/themes.cpp`). The disabled checkbox label had the same defect and was fixed in feature 512 with `ThemeIsLabelTextPixel` (`src/common/themes_controls.h`).

## Expected

The disabled combo text is grey including its fringes (grayscale antialiasing or the label rule of feature 512), Dark only.

## Log

- 2026-12-17 — created (source review:512)

---
title: Dark theme: a disabled hot key field keeps the enabled field colour
type: bug
status: new
severity: 3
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

# Dark theme: a disabled hot key field keeps the enabled field colour

## Problem

In the Dark theme a disabled hot key field (`msctls_hotkey32`, e.g. PictView's Screen Capture
dialog) keeps the enabled field colour `#383838`. Only its grey text shows that it is disabled, while
a disabled edit next to it (the Timer field) turns `#2D2D2D` and in Default the disabled hot key
field turns the button face `#F0F0F0`. Behind the disabled text there is also a slightly lighter box
(`#434343`, about 8 x 13 px): the native disabled rendering paints the text cell light grey, not
white, and the brightness remap of feature 511 turns it into that box. Cosmetic, visible when zoomed.

## Evidence

- `specs/511-dark-pictview-menus/probe/captures_after8/hotkey_disabled_DARK.png` against
  `hotkey_enabled_DARK.png`: field box x 95..211, y 203..223. Disabled text `#A1A1A1` on `#383838`;
  the box `#434343` at about x 97..103, y 206..218.
- Code: `ThemePaintDarkHotKey` and `ThemeRemapGrayscaleField` in `src/themes.cpp`. The remap maps
  white to `COLOR_WINDOW` and black to `COLOR_WINDOWTEXT` whatever the control's state.
- Found by verification round 4 of feature 511 (F1 severity 2, F2 severity 3); see the section
  *Verification round 4* of `specs/511-dark-pictview-menus/fix-log.md`.

## Expected

A disabled hot key field in Dark looks like the other disabled fields: the disabled field colour
(`COLOR_BTNFACE`, `#2D2D2D`) with grey text, and no lighter box behind the text. For example, the
remap targets the button face when the control is disabled, and the text cell's light grey maps to
the field. Default stays unchanged.

## Log

- 2026-12-17 — created (source review:511)

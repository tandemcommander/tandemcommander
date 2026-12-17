---
title: Dark remap of date picker and hot key pixels has no saltests rule
type: tech-debt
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

# Dark remap of date picker and hot key pixels has no saltests rule

## Problem

The Dark pixel remap of the date picker and the hot key field (`ThemeRemapGrayscaleField` in
`src/themes.cpp`) is pure pixel logic but stays `static` in `themes.cpp`. Since feature 511 its
`keepChromatic` switch decides two things. With TRUE the date picker keeps its blue segment
selection. With FALSE the hot key field loses its ClearType fringes. Neither is checked by
`saltests`: the date picker is proven by code reading, the hot key by probe captures. This goes
against the working rule "pure decisions in a header under `src/common/` with `saltests` checks".

## Evidence

- Review round 4 of feature 511, S1 (`specs/511-dark-pictview-menus/fix-log.md`, section *Review round 4*).
- `src/themes.cpp`, `ThemeRemapGrayscaleField(DWORD* px, int count, BOOL keepChromatic)`. Its callers:
  `ThemePaintDarkHotKey` (FALSE) and the `WM_PAINT` of `ThemeGrayscaleRemapSubclassProc` (TRUE, the
  date picker).
- No capture of a date picker in Dark exists in the 511 probe. The core's hot key field (Plugins Manager >
  Keyboard Shortcuts) was measured only by the review agent's own probe copy.

## Expected

- The per-pixel rule is a header-only function in `src/common/`, next to `ThemeDisabledEtchRemap`
  in `themes_menu.h` or in a `themes_*` header, called from `themes.cpp`.
- `saltests` checks that white maps to the field colour and black to the text colour; that a pixel
  with chroma > 64 is kept with TRUE and mapped by brightness with FALSE; and that a weak fringe
  is remapped in both modes.
- Optionally, a probe capture of a date picker in Dark (a dialog that has one).

## Log

- 2026-12-17 — created (source review:511)

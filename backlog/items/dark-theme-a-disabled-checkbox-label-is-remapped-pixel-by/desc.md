---
title: Dark theme: a disabled checkbox label is remapped pixel by pixel on every paint
type: improvement
status: new
severity: 2
area: panels-ui
source: review:512
who: agent
created: 2026-12-17
updated: 2026-12-17
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Dark theme: a disabled checkbox label is remapped pixel by pixel on every paint

## Problem

In Dark a disabled checkbox or radio label is drawn natively and then remapped pixel by pixel to the palette grey on every paint. One control of Plugins Manager (2621) costs 0.46 ms instead of 0.23 ms. Whole dialogs stay within +5 %, but this is per-pixel work in a paint path, which the maintainer's performance rule allows only when it is unavoidable or cached.

## Evidence

Feature 512: `src/themes.cpp` `ThemePaintOptionButton` -> `ThemeRemapDisabledLabel` (`src/common/themes_controls.h`), at commit dacd8c1e around themes.cpp:1119-1126. Measured with `probe/diag512_paint.ps1 -Dialogs "748,815"`, ABAB runs dgh1 dgf1 dgh2 dgf2 (`result_diag_dg*.txt`): Button 2621 0.225 / 0.236 ms on HEAD0, 0.459 / 0.454 ms fixed; Plugins Manager whole dialog 1.043, Change Attributes 1.049. Found by checker iteration 3 (N3A-3) and the refute-first review (SHOULD 2), fix-log section Review.

## Expected

A disabled checkbox label in Dark costs no more than the native paint (within +10 %): drawn directly in the grey (DrawThemeText with the palette colour) or cached per control and state, with the content and colours unchanged (the feature 512 captures as the reference).

## Log

- 2026-12-17 — created (source review:512)

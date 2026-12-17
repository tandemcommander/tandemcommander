---
title: Dark theme: what should the Colors and Internal Viewer pages show as samples
type: decision
status: new
severity: 2
area: panels-ui
source: review:512
who: person
created: 2026-12-17
updated: 2026-12-17
verified: -
effort: -
feature: -
related: []
depends-on: []
reason: -
---

# Dark theme: what should the Colors and Internal Viewer pages show as samples

## Problem

Configuration > Colors and Internal Viewer show their colour samples in the stored (light) scheme while Dark is active (#FFFFFF / #E8E8E8 fills on the #2D2D2D page). Dark itself ignores that scheme and uses fixed panel and viewer palettes, so the page edits colours the user does not see.

## Evidence

Feature 512 assessment, finding F-23 (specs/512-dark-program-wide/review/consolidated.md); captures `probe/captures_after7/core-config-colors__dark.png`, `core-config-internal-viewer__dark.png`. The Dark palettes: `THEME_DARK_PANEL_COLORS`, `THEME_DARK_VIEWER_COLORS` (`src/common/themes_palette.h`).

## Expected

The maintainer decides. Options: A - Dark shows and edits its own colours on these pages (largest change: the Dark palettes become configurable); B - the pages stay as they are but say that Dark uses its own colours (one string, translations); C - the colour controls are disabled while Dark is active, with the same note. Recommendation: B (cheap, honest, no new configuration).

## Question

While the Dark theme is active, what should Configuration > Colors and Configuration > Internal Viewer show and edit? Today they show the stored light scheme, which Dark does not use.

## Options

- A - Dark shows and edits its own colours on these pages: the Dark panel and viewer palettes become configurable (largest change: new configuration, Dark defaults, saving and migration).
- B - the pages stay as they are and say that Dark uses its own colours (one new string, translations refreshed).
- C - the colour controls are disabled while Dark is active, with the same note (one string, plus the enable logic on two pages).

## Recommendation

B: cheap and honest, adds no configuration; A only if users ask to customise Dark colours.

## Log

- 2026-12-17 — created (source review:512)
- 2026-12-17 — edited Question
- 2026-12-17 — edited Options
- 2026-12-17 — edited Recommendation

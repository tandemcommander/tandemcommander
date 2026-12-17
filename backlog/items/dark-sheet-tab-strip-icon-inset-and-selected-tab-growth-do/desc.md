---
title: Dark sheet tab strip: icon inset and selected-tab growth do not scale with DPI
type: tech-debt
status: new
severity: 1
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

# Dark sheet tab strip: icon inset and selected-tab growth do not scale with DPI

## Problem

The Dark tab strip of plug-in settings sheets uses fixed pixel distances for the icon inset and the growth of the selected tab, so at high DPI they look slightly tighter than the system tabs.

## Evidence

`ThemePaintSheetTabs` (`src/themes.cpp`, feature 511, branch `511-dark-pictview-menus`): the icon
inset `tr.left + 6` and the selected tab's growth `r.left -= 2; r.top -= 2; r.right += 2;
r.bottom += 1` are fixed pixels. A verification agent of 511 noted it (severity 1); no plug-in sheet
of the tree has tab icons, and whether the system's own tab drawing scales its 2-px growth is not
verified.

## Expected

The distances follow the DPI of the window.

## Log

- 2026-12-17 — created (source review:511)

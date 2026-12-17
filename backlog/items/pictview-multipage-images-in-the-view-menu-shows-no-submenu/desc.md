---
title: PictView: Multipage Images in the View menu shows no submenu arrow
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

# PictView: Multipage Images in the View menu shows no submenu arrow

## Problem

The Multipage Images item of the View menu opens a submenu but draws no submenu arrow, in both themes.

## Evidence

At `7661b3d2`: the menu template `src/plugins/pictview/pictview.cpp:279` declares the item as a
submenu (`MNTT_PB, IDS_MENU_MULTIPAGE, ..., CML_MULTIPAGE`) with its items up to the `MNTT_PE` at
line 287; the core draws the arrow only when `item->SubMenu != NULL` (`src/menu3.cpp:1199`).
Captures of feature 511: `specs/511-dark-pictview-menus/probe/captures_before/pv3_DEFAULT.png` and
`pv3_DARK.png` (before 511) and `captures_after/pv_view_DARK.png` (the selected row with its
submenu open) show no arrow in the arrow column - pre-existing, both themes. Why `SubMenu` is NULL
(or the arrow is not drawn) is not verified.

## Expected

The item shows the submenu arrow like every other submenu item.

## Notes

A second verification agent of 511 saw the same in the File menu: *Recent Directories* shows no
arrow in all eight `pv1_*` captures (before and after, both themes); the separator and *Exit* below
it are also missing there, so part of that capture may be the probe catching the popup before its
last rows are painted - but *Multipage Images* in `pv_view_DARK.png` is the selected row with its
submenu open and still has no arrow. Check both submenus (and *Recent Files*) on a real desktop
first.

## Log

- 2026-12-17 — created (source review:511)

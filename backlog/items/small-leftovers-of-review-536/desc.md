---
title: Small leftovers of the third review of feature 536 (display scaling)
type: tech-debt
status: new
severity: 3
area: panels-ui
source: review:536
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Small leftovers of the third review of feature 536 (display scaling)

## Problem

1. Two more scaling changes nested inside one rebuild of the main window can scale the column widths from scaling 0: they come out 1.5 times too wide and are saved. Very unlikely. 2. The submenu icon in an open Configuration, page User Menu, may turn blank after two scaling changes until the dialog closes. 3. The text of a progress bar is off-centre until the next repaint after its font changes. 4. A damaged user menu command can show a message box while the icon section is held; Find then waits with its user menu until the box is closed. 5. The horizontal limit of the viewer after a change is counted from the lines of the last paint. 6. The button strip of a list header only grows, by a few pixels.

## Evidence

All from reading in review 3 (`specs/536-per-monitor-dpi/fix-log.md`), none reproduced. 1: `src/mainwnd3.cpp`, `OnDpiChanged`: `widthsDpi` is 0 when nested calls end at the scaling of the outer one; fix: return also when `widthsDpi == 0`. 2: `src/dialogs4.cpp`, copies of `HGroupIcon` in the page; fix: draw `HGroupIcon` itself for `umitSubmenuBegin`. 3: `src/gui.cpp`, `CProgressBar::Paint` measures before `SelectObject` of the font. 4: `src/mainwnd1.cpp`, `ReloadUserMenuIcons` -> `GetIconHandle` -> `ExpandCommand`. 5: `src/viewer3.cpp`, `OriginX` after `WM_DPICHANGED` (as in `WM_SIZE`). 6: `src/gui.cpp`, `PlaceToolBar(TRUE)`.

## Expected

1 to 3 are fixed; 4 to 6 are fixed or left on purpose with a line saying so.

## Log

- 2026-12-23 — created (source review:536)

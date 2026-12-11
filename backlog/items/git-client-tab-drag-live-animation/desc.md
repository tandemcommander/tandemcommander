---
title: Git Client tab drag is static: the tab only jumps on release
type: improvement
status: in-progress
severity: 3
area: other-plugins
source: manual
who: agent
created: 2026-12-11
updated: 2026-12-11
verified: 2026-12-11 a56a09e6
effort: M
feature: 463
related: []
depends-on: []
reason: -
---

# Git Client tab drag is static: the tab only jumps on release

## Problem

In the Git Client window a repository tab can be dragged to another place (feature 462), but the drag gives almost no visual feedback: while the mouse moves, the dragged tab stays where it is and does not follow the pointer, the neighbours do not slide, and the tab only jumps to its new place (once the pointer passes the middle of a neighbour, and again on release). The maintainer reports it as unpleasant to use. The panel tab strip of the main window (feature 404, 413) does it well: the dragged tab follows the pointer, the neighbours slide out of the way with a short ease-out animation, and on release or cancel the tabs glide to their places. The Git Client should behave exactly like that.

## Evidence

`src/plugins/gitclient/gcwidgets.cpp` at 1cf723d6: `CGcTabs::Relayout` lays the items out with the dragged tab at its landing slot `DragSlot` (no pointer offset), `CGcTabs::DragUpdate` changes only `DragSlot` (`SalGitDragSlot`, `src/common/salgitpage.h`), `CGcTabs::Paint` draws the dragged tab in place with the hover fill; there is no timer and no animation. The model to follow: `src/tabwnd.cpp` `CTabWindow::StartDrag` / `UpdateDrag` / `EndDrag` / `SetAnimTarget` / `AnimStep` / `GetDrawnTabRect`, `WM_TIMER` (`TABSTRIP_ANIM_TIMER`, 16 ms, Esc read with `GetAsyncKeyState`), `TABSTRIP_ANIM_MS` 150, `SalTabEaseOut` in `src/common/saltabs.cpp`, the dragged tab painted last on top, no glide with the Windows animation effects off (`SPI_GETCLIENTAREAANIMATION`). Reported by the maintainer on 2026-12-11.

## Expected

While a repository tab of the Git Client is dragged, it follows the pointer horizontally (clamped to the run of repository tabs, never over the New Tab page or "+"), drawn on top of the others; a neighbour it passes slides to its new place with the same 150 ms ease-out as the panel strip; on release the dragged tab glides from where it was drawn into its slot and the order changes once (as in 462: `WM_GC_TABMOVE`, the tab activated); on cancel (Esc, `WM_CANCELMODE`, capture lost) every tab glides back and nothing moves; with the Windows animation effects off the tabs are placed at once. A hidden-desktop probe shows the dragged tab's drawn position following the pointer and the neighbours' positions changing over time; the 462 probe rows stay green.

## Log

- 2026-12-11 — created (source manual)
- 2026-12-11 — moved to Next position 1
- 2026-12-11 — verified at a56a09e6: still present at a56a09e6: probe463 before 11 FAIL - the dragged tab is painted at shift 0 after a 40 px move, neighbours jump (no samples between), no glide on drop or Esc
- 2026-12-11 — run started, feature 463

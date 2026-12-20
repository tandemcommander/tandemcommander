---
title: Viewer close pending on an OK box closes its system menu every tick
type: bug
status: new
severity: 1
area: viewer
source: review:515
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Viewer close pending on an OK box closes its system menu every tick

## Problem

While a close of the internal viewer waits for a box with only OK (feature 515: such a box is left for the person), the viewer's 100 ms timer repeats `EndMenu()` on every tick. If the person opens the box's system menu (Alt+Space) on that thread, it closes at once. Cosmetic: nothing else is affected.

## Evidence

- Review 4 of feature 515, NOTE 3 (`specs/515-viewer-close-in-box/fix-log.md`, *Review*).
- At c6c71e9f3: `CViewerWindow::EndOwnLoopsForClose` (`src/viewer3.cpp:487`, `EndMenu()`), called from the `IDT_VIEWERCLOSEPENDING` timer set at `src/viewer3.cpp:499`.

## Expected

The pending close ends the viewer's own menu once (or only a menu of the viewer window), not a menu the person opens later on a box that is left for them.

## Log

- 2026-12-21 — created (source review:515)

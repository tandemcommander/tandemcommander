---
title: A menu popup (main menu, context menu, Change Drive menu) is sometimes painted only partly
type: bug
status: open
severity: 3
area: panels-ui
source: measure:464
who: agent
created: 2026-12-11
updated: 2026-12-13
verified: -
effort: -
feature: -
related: []
depends-on: []
reason: -
---

# A menu popup (main menu, context menu, Change Drive menu) is sometimes painted only partly

## Problem

When the main menu is walked with the keyboard (Alt, Down, then Right from one top-level menu to the next), a
popup is sometimes left painted only partly: the row of its last item with a submenu shows its text but no
arrow, and every row below it stays blank (Files: "New" without the arrow, "Exit" missing; Options: "Customize"
without the arrow, the configuration items below missing). The popup is not repainted until something else
invalidates it. Measured on the hidden desktop with posted keys, Czech module, code page 1250; it is old - the
build of 0.5.0 (d1350ae3) shows it as often as the build of feature 464. Whether a person sees it on a real
desktop with real keys or the mouse is not known.

## Evidence

- Probe `specs/464-shell-menu-utf8-labels/probe/paint464.ps1` (10 starts per run, 9 popups each; a popup is
  damaged when its last item row has no ink), four interleaved runs: 464 5, d1350ae3 15, 464 15, d1350ae3 0 of
  90 - in total d1350ae3 15 of 180 (10 of 20 starts), 464 20 of 180 (12 of 20 starts); it comes in bursts by
  time; an earlier run 4 of 54 (d1350ae3) and 0 of 54 (464); the first review of 464 saw it in 4
  of 6 starts of the 464 build and 0 of 4 of d1350ae3 (`specs/464-shell-menu-utf8-labels/fix-log.md`, *Review*).
- Only `menu2` (Files) and `menu6` (Options) were damaged, always from their last submenu item down.
- The independent sandbox test of 464 (Windows Sandbox, Release, code pages 65001, 1250 and 932) saw the same
  partial paint also in popups opened by a command, not by the keyboard: the file context menu (Dark) and the
  Change Drive menu (light and Dark), in both builds (the 0.5.0 drive menu under 932 ended after "/" with the
  rows below blank).
- Under cdb no access violation or other exception tells a damaged start from a clean one (C++ EH exceptions of
  another thread in every start alike).
- `CMenuPopup::PaintAllItems` (`src/menu2.cpp`) paints with `GetDC` outside the WM_PAINT DC; `WM_NCPAINT`
  fills the whole interior with the background; `CMenuPopup::DrawItem` (`src/menu3.cpp`) draws the text and then
  the submenu arrow from the shared `HTempMemDC`. The menu has no opening animation (the comment in WM_PAINT is
  stale). Cause not found.

## Expected

Every popup is painted whole every time, also when the menus are walked quickly with the keyboard; the probe
above reports 0 damaged popups in 10 starts of each build it runs. First establish whether a person sees it on a
real desktop (the line of 464 in the release checklist), then find the cause.

## Log

- 2026-12-11 — created (source measure:464)
- 2026-12-11 — related item polozky-v-kontextove-nabidce-jsou-orezane done in feature 464
- 2026-12-13 — moved to Next

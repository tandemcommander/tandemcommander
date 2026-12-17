---
title: Dark theme: a checkbox may show the accent glyph after a focus or Alt change
type: bug
status: new
severity: 3
area: panels-ui
source: review:512
who: both
created: 2026-12-17
updated: 2026-12-17
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Dark theme: a checkbox may show the accent glyph after a focus or Alt change

## Problem

The Dark checkbox overlay (the neutral glyph over DarkMode_Explorer's accent-filled box) and the push-button ring remap repaint after a check, state or enable change, but not after WM_SETFOCUS / WM_KILLFOCUS / WM_UPDATEUISTATE. If the native control draws those changes straight on the screen, a checked checkbox can show the accent-filled glyph until its next repaint. Not seen yet: the probes capture through the overlay, so they cannot show it.

## Evidence

Feature 512 refute-first review, SHOULD 1 (specs/512-dark-program-wide/fix-log.md, section Review): `src/themes.cpp` checkbox subclass around lines 1170-1180 and `ThemePushRingSubclassProc` around 1872-1885 at commit dacd8c1e. Reproduction proposed: in a Dark dialog, Tab onto a checked checkbox and press Alt, then capture from the window DC (or look at the screen).

## Expected

After a focus change or Alt (keyboard cues shown) a checkbox and a push button keep the Dark look. Proposed fix: add WM_SETFOCUS, WM_KILLFOCUS and WM_UPDATEUISTATE to the messages after which the subclasses invalidate the control. Confirm first on a real screen (the person check of feature 512 in the release checklist).

## Log

- 2026-12-17 — created (source review:512)

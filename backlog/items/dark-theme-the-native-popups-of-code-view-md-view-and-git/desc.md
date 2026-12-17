---
title: Dark theme: the native popups of Code View, MD View and Git Client keep a light frame
type: bug
status: new
severity: 2
area: other-plugins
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

# Dark theme: the native popups of Code View, MD View and Git Client keep a light frame

## Problem

In the Dark theme the popup menus of Code View, MD View and Git Client have a 1-px #A0A0A0 frame. The core's own popups use #1A1A1A (feature 511), so the frame stands out on the dark face (5.27:1).

## Evidence

Feature 512 assessment, finding F-06 (specs/512-dark-program-wide/review/consolidated.md, section F-06): every `-surface` / `-wmprint` popup capture of the three windows, e.g. `probe/captures_after7/codeview-menu-view-surface__dark.png`, rows 0 / 199 and columns 0 / 184 are #A0A0A0. Windows draws the frame: it is the non-client frame of the system menu window (`#32768`) in the real `COLOR_BTNSHADOW`; owner-drawn items and `MENUINFO` do not reach it. Checker iterations 1-3 confirmed the status.

## Expected

The popups of the three plug-ins have the core's #1A1A1A frame in Dark, and the native frame in Default. Reaching it needs a thread hook that catches the creation of the system menu window and subclasses its non-client paint - a technique the program uses nowhere yet; weigh it against the small gain.

## Log

- 2026-12-17 — created (source review:512)

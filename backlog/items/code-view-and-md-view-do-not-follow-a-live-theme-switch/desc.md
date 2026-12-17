---
title: Code View and MD View do not follow a live theme switch until reopened
type: bug
status: new
severity: 3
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

# Code View and MD View do not follow a live theme switch until reopened

## Problem

Switching the theme (Default <-> Dark) while a Code View or MD View window is open leaves that window in the old theme until it is closed and opened again. The core's viewer, File Comparator, Git Client and the dialogs follow the switch.

## Evidence

Feature 512 live-switch captures: `probe/captures_after7/codeview-live-1-dark__dark.png`, `mdview-live-1-dark__dark.png` stay light; the same on HEAD0 (`probe/captures_before/codeview-live-1-dark__dark.png`). Recorded by checker iterations 1-3 as severity 3 (`review/check_3_a.md`).

## Expected

An open Code View / MD View window takes the new theme on the switch (its menus, bar, chrome and content colours), as the core's viewer does through the plug-in theme event.

## Log

- 2026-12-17 — created (source review:512)

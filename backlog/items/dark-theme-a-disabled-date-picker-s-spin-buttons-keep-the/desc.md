---
title: Dark theme: a disabled date picker's spin buttons keep the enabled look
type: bug
status: new
severity: 1
area: panels-ui
source: review:512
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

# Dark theme: a disabled date picker's spin buttons keep the enabled look

## Problem

In Dark the spin buttons of a disabled date / time picker (Change Attributes with times off) look the same as enabled ones; the field itself is drawn disabled.

## Evidence

Feature 512 checker iterations 2 and 3 (`specs/512-dark-program-wide/review/check_2_b.md`, `check_3_a.md`, severity 1); captures `probe/captures_after7/core-dlg-changeattr__dark.png`. The picker is drawn by the grayscale remap of feature 511 (`ThemeGrayscaleRemapSubclassProc`, `src/themes.cpp`).

## Expected

A disabled date picker's spin is drawn in the disabled grey like the field, in Dark only.

## Log

- 2026-12-17 — created (source review:512)

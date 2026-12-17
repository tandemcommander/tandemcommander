---
title: Dark theme: a disabled push button's text looks brighter than disabled labels
type: bug
status: new
severity: 2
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

# Dark theme: a disabled push button's text looks brighter than disabled labels

## Problem

In the Dark theme a disabled push button draws its text #CCCCCC, while disabled checkbox and radio labels next to it draw #969696 since feature 512. The disabled button now looks more enabled than its neighbours. In Default it is greyed.

## Evidence

Feature 512 UI checker B, iteration 3, finding N-E (specs/512-dark-program-wide/review/check_3_b.md): `probe/captures_after7/core-config-user-menu__dark.png`, Change Icon... (588,540,683,563) disabled, text #CCCCCC on #333333 (7.87:1); the disabled Submenu / Separator labels in the same row are #969696. The same on HEAD0 (pre-existing); the push-button subclass of feature 512 already paints this control's border.

## Expected

A disabled push button draws its text in the disabled text colour of the Dark palette (#969696, as the disabled labels); Default unchanged.

## Log

- 2026-12-17 — created (source review:512)

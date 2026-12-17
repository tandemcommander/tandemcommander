---
title: Dark theme: Confirm Delete keeps the white default-button ring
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

# Dark theme: Confirm Delete keeps the white default-button ring

## Problem

In the Dark theme the Yes button of the Confirm Delete box keeps Windows' white default-button ring. Feature 512 removed that ring from every other dialog's push buttons (finding F-18: #555555 border, #969696 for the default button), so this one box stands out.

## Evidence

Feature 512 UI checker B, iteration 3, finding N-A = F-18 RETURN (specs/512-dark-program-wide/review/check_3_b.md): `probe/captures_after7/core-dlg-delete__dark.png`, Yes row 120 x 170-230 is #FFFFFF (13.77:1 on #2D2D2D), No is #9B9B9B; the same in after5 and after6 and on HEAD0. Why the F-18 push-button rule does not reach this box is not measured yet.

## Expected

The Confirm Delete box's buttons follow the push-button rule of feature 512 in Dark (palette 1.4, decision R2): no white ring; Default unchanged.

## Log

- 2026-12-17 — created (source review:512)

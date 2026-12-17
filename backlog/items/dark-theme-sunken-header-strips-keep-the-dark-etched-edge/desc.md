---
title: Dark theme: sunken header strips keep the dark etched edge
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

# Dark theme: sunken header strips keep the dark etched edge

## Problem

In the Dark theme the sunken static strips used as headers keep the etched #101010 / #3A3A3A edge (1.38:1), which feature 512 replaced on group boxes and separators with the structure-line colour (finding F-16).

## Evidence

Feature 512 UI checker B, iteration 3, finding N-F (specs/512-dark-program-wide/review/check_3_b.md): the Plugins Manager's Installed Plugins caption (16,38), the edit-list title strips of Configuration > Viewers / Editors / User Menu (row 71, 442 px), the Find dialog's toolbar strip (row 282) and the Autoconfiguration title, in `probe/captures_after7/*__dark.png`. Unchanged from HEAD0.

## Expected

Sunken header strips draw their edge by the structure-line rule of feature 512 (F-16) in Dark; Default unchanged.

## Log

- 2026-12-17 — created (source review:512)

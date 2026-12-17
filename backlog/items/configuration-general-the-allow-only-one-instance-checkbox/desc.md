---
title: Configuration > General: the 'Allow only one instance' checkbox label is cut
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

# Configuration > General: the 'Allow only one instance' checkbox label is cut

## Problem

On Configuration > General the checkbox label "Allow only one instance of Tandem Commander at once" is cut at the control's right edge; the screen shows "... at one".

## Evidence

Feature 512 captures `probe/captures_before3/core-config-general-checkbox-unchecked__default.png` and `__dark.png`, and the same in after5 / after7: the last ink column is 278 of 285 (the control's edge) in all of them - HEAD0 and the fixed build, both themes. The control width comes from the dialog template. Found while checking content (fix-log, *Control runs p5 / st5*).

## Expected

The whole label is visible in English and in the shipped translations (the control is wide enough, or the text shorter).

## Log

- 2026-12-17 — created (source review:512)

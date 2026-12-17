---
title: Dark probes: the BLANK gate misses partly painted popups
type: improvement
status: new
severity: 2
area: tooling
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

# Dark probes: the BLANK gate misses partly painted popups

## Problem

The BLANK gate of the feature 512 probes (`gate512.py`) lists a capture only when its edges fall far below the baseline. Popup captures that lost 8-30 % of their edges (two menu items missing in a PrintWindow copy) pass unlisted, although the gate's list is presented as complete.

## Evidence

Feature 512 UI checker B, iteration 3, finding N-C (specs/512-dark-program-wide/review/check_3_b.md): `mdview-menu-view__default` 5645 -> 4614 edges (Refresh and Automatic Refresh missing in the PrintWindow capture) and `mdview-menu-view-selected-color-scheme__default` 6657 -> 5626 are not in `captures_after7/gate.md`; their -surface / -wmprint siblings prove the content. Also N-D (severity 1): the internal viewer opens active in Default on the fixed build and inactive on HEAD0 (caption row 10), which the probe does not control.

## Expected

The gate compares each popup capture with its -surface / -wmprint siblings and the baseline and lists any capture below about 95 % of the best of them; the probe activates (or deactivates) a window the same way on both builds before capturing it.

## Log

- 2026-12-17 — created (source review:512)

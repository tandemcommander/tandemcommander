---
title: ZIP probe 481: the DEL-TWIN row passes whichever of the two twins is deleted
type: tech-debt
status: new
severity: 1
area: archives
source: review:481
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# ZIP probe 481: the DEL-TWIN row passes whichever of the two twins is deleted

## Problem

Feature 481's probe row DEL-TWIN (`specs/481-zip-dotdot-member-names/probe/zip481_probe.ps1`) deletes the first of two panel items that both show as `a_` (members `a.` and `a_`) and accepts either member gone. It cannot tell "the focused member is deleted (by its position)" from "the first member with that name is deleted", so a regression to name-only matching in the ZIP plug-in's delete would not be caught by the probe.

## Evidence

Review 2 of feature 481 (NOTE N1): a scratch copy of the probe with a second row that focuses the second `a_` item showed focus 1 -> member `a_` deleted, `a.=dot` stays; focus 2 -> member `a.` deleted, `a_=underscore` stays. The committed probe has only the first row (`Delete-Row 'DEL-TWIN'`, check accepts `a.=dot` or `a_=underscore`).

## Expected

The probe has a pair of rows - focus on the first and on the second `a_` - each checking which member remains, so the pair fails if delete matches by name instead of by the panel item; both pass on the 481 build.

## Log

- 2026-12-14 — created (source review:481)

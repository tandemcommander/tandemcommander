---
title: ADML policy texts in the other enabled languages
type: improvement
status: open
severity: 2
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: S
feature: -
related: []
depends-on: [policy-update-check-and-install]
reason: -
---

# ADML policy texts in the other enabled languages

## Problem

GPMC shows policy texts in the administrator's language; only en-US is planned first (Intune accepts only en-US).

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.4.

`translations/languages.cfg` (8 enabled), `tools/translate`, `translations/ui-overrides.json`.

## Expected

ADMLs for every enabled language generated complete in one run with English fallback, formal register pinned, checked by `check_policies.py`.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
- 2026-12-25 — policy-admx-adml-templates was merged into policy-update-check-and-install

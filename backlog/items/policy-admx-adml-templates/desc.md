---
title: Group Policy: ADMX/ADML templates generated from one policy catalog
type: feature
status: rejected
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: M
feature: -
related: []
depends-on: [policy-layer-foundation]
reason: merged into policy-update-check-and-install to save runs - one run does the work of all its parts; maintainer 2026-12-25
---

# Group Policy: ADMX/ADML templates generated from one policy catalog

## Problem

Policies are usable in GPMC and Intune only through ADMX/ADML templates, which must never drift from the code and must keep policy names stable forever.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.4.

Intune import limits and the replace procedure: https://learn.microsoft.com/intune/intune-service/configuration/administrative-templates-import-custom

## Expected

`policies/catalog.json` is the single source; `tools/policy/gen_policies.py` emits the ADMX, en-US ADML, the C++ table header and the policy reference page; `tools/check_policies.py` runs in `build.cmd` and CI (up to date, enforcement site and test per policy, names unchanged against `policies/history.json`, XSD-valid); the templates ship as `tandemcommander-<ver>-policy-templates.zip` and in `{app}/policies/`; `RELEASE.md` and `release.py artifacts` know the asset.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
- 2026-12-25 — moved to Rejected: merged into policy-update-check-and-install to save runs - one run does the work of all its parts; maintainer 2026-12-25

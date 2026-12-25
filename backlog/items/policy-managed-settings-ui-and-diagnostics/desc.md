---
title: Group Policy: show managed settings and a Managed policies diagnostics dialog
type: feature
status: rejected
severity: 5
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

# Group Policy: show managed settings and a Managed policies diagnostics dialog

## Problem

A user cannot tell why a setting does not change, and an administrator cannot see which policies the program applied, ignored or did not recognise.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.3 E.

`CConfigurationDlg` with 30 pages `src/cfgdlg.h:1259-1300`; values via `Transfer` (`src/common/winlib.h:298`).

## Expected

Locked controls are disabled with one "Some settings are managed by your organization" banner in Configuration and in plug-in dialogs that adopt it; *Help > Managed policies* lists every policy with value, source (machine/user, mandatory/recommended) and status (applied / ignored: wrong type / unknown), with Reload and Copy; the bug report includes the list; new strings pass the two-stage `.slt` refresh; both themes; a lock icon from the icon set with its dark variant.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
- 2026-12-25 — moved to Rejected: merged into policy-update-check-and-install to save runs - one run does the work of all its parts; maintainer 2026-12-25

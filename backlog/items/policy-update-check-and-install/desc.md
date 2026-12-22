---
title: Group Policy: control the update check and self-install
type: feature
status: open
severity: 7
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-22
verified: -
effort: M
feature: -
related: []
depends-on: [policy-layer-foundation]
reason: -
---

# Group Policy: control the update check and self-install

## Problem

Administrators cannot switch off the update check or the self-install centrally; the values are per-user HKCU settings a user can turn back on. This is the most requested control and the main conflict with managed deployment.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8, §6.3 policies 6-7.

`src/updcheck.cpp:18-26,168`, `src/updinstall.cpp:25`, `--updatetest`, the start-up completion plan of 420.

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-040 (point 2)

Verified at 1c165131 (2026-12-13): the `--updatetest` switch is accepted in Release builds
(`src/salamdr1.cpp:3999-4007`) and overrides the skip and start-up check settings; the policy must
win over it (the downloaded installer is still verified, `updinstall.cpp:1385`).

## Expected

Policies `UpdateCheck` (off / notify only / user decides) and `UpdateInstall` (disabled forces notify) are honoured by the start-up check, *Help > Check for New Version*, the About link, `--updatetest` and an install plan armed before the policy appeared; the options are greyed as managed; `PRIVACY.md` says so in the same change; probes through the seam.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-040)
- 2026-12-13 — moved to Next
- 2026-12-22 — feature 534: the default and the rules for a policy and an MSI install are in specs/534-managed-update-defaults/contracts/managed-updates.md; decided in UpdiDecideNotifyOnly (src/updinstall.cpp)

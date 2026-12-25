---
title: Group Policy: update control, ADMX/ADML templates and managed settings shown
type: feature
status: open
severity: 7
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: L
feature: -
related: [policy-admx-adml-templates, policy-managed-settings-ui-and-diagnostics]
depends-on: [policy-layer-foundation]
reason: -
---

# Group Policy: update control, ADMX/ADML templates and managed settings shown

## Problem

Administrators cannot switch off the update check or the self-install centrally; the values are per-user HKCU settings a user can turn back on. This is the most requested control and the main conflict with managed deployment.

Merged from `policy-admx-adml-templates` (Group Policy: ADMX/ADML templates generated from one policy catalog):

Policies are usable in GPMC and Intune only through ADMX/ADML templates, which must never drift from the code and must keep policy names stable forever.

Merged from `policy-managed-settings-ui-and-diagnostics` (Group Policy: show managed settings and a Managed policies diagnostics dialog):

A user cannot tell why a setting does not change, and an administrator cannot see which policies the program applied, ignored or did not recognise.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8, §6.3 policies 6-7.

`src/updcheck.cpp:18-26,168`, `src/updinstall.cpp:25`, `--updatetest`, the start-up completion plan of 420.

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-040 (point 2)

Verified at 1c165131 (2026-12-13): the `--updatetest` switch is accepted in Release builds
(`src/salamdr1.cpp:3999-4007`) and overrides the skip and start-up check settings; the policy must
win over it (the downloaded installer is still verified, `updinstall.cpp:1385`).

Merged from `policy-admx-adml-templates` (Group Policy: ADMX/ADML templates generated from one policy catalog):

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.4.

Intune import limits and the replace procedure: https://learn.microsoft.com/intune/intune-service/configuration/administrative-templates-import-custom

Merged from `policy-managed-settings-ui-and-diagnostics` (Group Policy: show managed settings and a Managed policies diagnostics dialog):

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.3 E.

`CConfigurationDlg` with 30 pages `src/cfgdlg.h:1259-1300`; values via `Transfer` (`src/common/winlib.h:298`).

## Expected

Policies `UpdateCheck` (off / notify only / user decides) and `UpdateInstall` (disabled forces notify) are honoured by the start-up check, *Help > Check for New Version*, the About link, `--updatetest` and an install plan armed before the policy appeared; the options are greyed as managed; `PRIVACY.md` says so in the same change; probes through the seam.

Merged from `policy-admx-adml-templates` (Group Policy: ADMX/ADML templates generated from one policy catalog):

`policies/catalog.json` is the single source; `tools/policy/gen_policies.py` emits the ADMX, en-US ADML, the C++ table header and the policy reference page; `tools/check_policies.py` runs in `build.cmd` and CI (up to date, enforcement site and test per policy, names unchanged against `policies/history.json`, XSD-valid); the templates ship as `tandemcommander-<ver>-policy-templates.zip` and in `{app}/policies/`; `RELEASE.md` and `release.py artifacts` know the asset.

Merged from `policy-managed-settings-ui-and-diagnostics` (Group Policy: show managed settings and a Managed policies diagnostics dialog):

Locked controls are disabled with one "Some settings are managed by your organization" banner in Configuration and in plug-in dialogs that adopt it; *Help > Managed policies* lists every policy with value, source (machine/user, mandatory/recommended) and status (applied / ignored: wrong type / unknown), with Reload and Copy; the bug report includes the list; new strings pass the two-stage `.slt` refresh; both themes; a lock icon from the icon set with its dark variant.

## Approach

Order of the parts: the catalog and its generator, the update policies as the first entries that come from it, then the managed state in the user interface and the diagnostics dialog. The later policy items add entries to the catalog and use the same locked controls.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-040)
- 2026-12-13 — moved to Next
- 2026-12-22 — feature 534: the default and the rules for a policy and an MSI install are in specs/534-managed-update-defaults/contracts/managed-updates.md; decided in UpdiDecideNotifyOnly (src/updinstall.cpp)
- 2026-12-25 — Problem extended by the merge of policy-admx-adml-templates, policy-managed-settings-ui-and-diagnostics
- 2026-12-25 — Evidence extended by the merge of policy-admx-adml-templates, policy-managed-settings-ui-and-diagnostics
- 2026-12-25 — Expected extended by the merge of policy-admx-adml-templates, policy-managed-settings-ui-and-diagnostics
- 2026-12-25 — Approach extended by the merge of policy-admx-adml-templates, policy-managed-settings-ui-and-diagnostics
- 2026-12-25 — merged with policy-admx-adml-templates, policy-managed-settings-ui-and-diagnostics to save runs; maintainer 2026-12-25

---
title: Explorer policies: HKLM, refresh, NoViewOnDrive and command parsing
type: improvement
status: open
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: L
feature: -
related: []
depends-on: []
reason: -
---

# Explorer policies: HKLM, refresh, NoViewOnDrive and command parsing

## Problem

The inherited Explorer restrictions are read only from HKCU and only at start; `NoViewOnDrive` (the policy that blocks a drive) is not implemented, so `NoDrives` only hides a drive that a typed path still opens; `DisallowRun` compares the leaf of the whole command, so `regedit /s x` passes; `NoRun` does not cover the User Menu or associations; `DisableCMD` is bypassed by the PowerShell/Terminal presets; the `RestrictRun` allow list fails open when it cannot be loaded; a Group Policy refresh broadcast rebuilds the whole UI.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §6.1.

`src/salamdr5.cpp:1453-1542` (HKCU at :1503, `NoViewOnDrive` commented at :1509, fail-open at :1517-1518); `src/salamand.h:665,719`; `src/editwnd.cpp:486-512`; `src/mainwnd4.cpp:818`; `src/common/salshell.h:21-29`; `WM_SETTINGCHANGE` `src/mainwnd3.cpp:2081-2125`.

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-040 (point 1)

Also reported by the 2026-12-13 analysis (HKCU only, `RestrictRun` failing open, `NoViewOnDrive`
commented out); confirmed at 1c165131 in `src/salamdr5.cpp:1453-1542` `CSystemPolicies`.

## Expected

Explorer policies are read from HKLM and HKCU and re-read on a `Policy` broadcast without a full rebuild; `NoViewOnDrive` blocks navigation and operations on every route (inventory in the 099 style); run restrictions parse the program from the command and cover the User Menu, associations and Find-open; `DisableCMD` covers every shell preset; an unreadable allow list denies; the help appendix is rebranded and lists both hives; the admin guide says these are advisory.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-040)
- 2026-12-13 — moved to Next

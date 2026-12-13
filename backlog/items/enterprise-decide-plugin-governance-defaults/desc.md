---
title: Enterprise: plug-in governance defaults and the plug-in policy interface
type: decision
status: open
severity: 5
area: enterprise
source: manual
who: person
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Enterprise: plug-in governance defaults and the plug-in policy interface

## Problem

Plug-ins load from any path the user's HKCU list names, without a signature check, and language modules run code when loaded. How far the program restricts this without a policy, and whether plug-ins get an interface to read policies, changes behaviour for existing users and the plug-in ABI.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §7.

`CPluginData::InitDLL` `src/plugins1.cpp:2278-2299`; `.slg` loads `src/plugins1.cpp:1849`, main module name from HKCU `src/salamdr1.cpp:4282`.

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-012

Input from the 2026-12-13 analysis for options B and C: plug-in and core `.slg` files are loaded with
`LoadLibrary` (running `DllMain`), not as data (`src/plugins1.cpp:1849`, `:1876`,
`src/salamdr1.cpp:4338-4342`); signature checks would have to cover them.

## Expected

A recorded decision on: the plug-in identity in policies (folder name); install-folder-only by default on per-machine installs or only by policy; a signature check in the program or reliance on App Control; `.slg` loaded as data; interface 112 for plug-in-side policies now or later; whether absolute and UNC plug-in paths stay supported.

## Question

How strict is plug-in loading without a policy, and how do plug-ins read policies?

## Options

- **A - policy only**: defaults unchanged; policies add install-folder-only, allow/deny by folder name, block Add; plug-ins include the header-only reader; no interface change.
- **B - A plus a safer default**: on per-machine installs, plug-ins outside the install folder load only after a confirmation; `.slg` loaded as data.
- **C - B plus a built-in signature mode** (thumbprint list / subject) and interface 112.

## Recommendation

A first; B's `.slg`-as-data part after measuring `GetModuleFileName(hSLG)` users; signature checking left to WDAC with a documented sample policy.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-012)
- 2026-12-13 — moved to Decisions for the maintainer

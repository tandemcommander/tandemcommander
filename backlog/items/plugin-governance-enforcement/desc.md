---
title: Plug-in governance: install-folder-only loading, allow and deny lists
type: feature
status: new
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: [policy-layer-foundation, enterprise-decide-plugin-governance-defaults]
reason: -
---

# Plug-in governance: install-folder-only loading, allow and deny lists

## Problem

A plug-in loads from any absolute, UNC or `..`-escaping path stored in the user's HKCU list, so a standard user can make the signed program load any DLL at every start; administrators cannot restrict plug-ins, and an unvalidated language-module name from HKCU is loaded as an image too.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §7.

`src/plugins1.cpp:2278-2299` (`InitDLL`, no `..` check at :2287-2288); `src/plugins2.cpp:1392,1412`, `:2985-2997`, `:3458-3544`; `src/dialogs5.cpp:721-809`; `src/salamdr1.cpp:4282,4363`.

## Expected

In `InitDLL`, before any load: policies install-folder-only (final path resolved), allow list and deny list by plug-in folder name, block Add/Remove in the Plugins Manager; a blocked plug-in stays in the saved list flagged and fails quietly (no repeated boxes from archive, viewer or drive entries); start-up reconciliation drops missing files and force-adds allowed ones; language-module names are validated (no separators, no `..`); probes for each.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)

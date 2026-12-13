---
title: Registry Editor ignores the DisableRegistryTools policy
type: bug
status: in-progress
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: 2026-12-13 9d3629e9
effort: S
feature: 474
related: []
depends-on: []
reason: -
---

# Registry Editor ignores the DisableRegistryTools policy

## Problem

Where administrators block registry tools with the `DisableRegistryTools` policy, the Registry Editor plug-in (on by default) still browses, edits, exports and imports the registry.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §6.1.

No code reads `DisableRegistryTools`; plug-in `src/plugins/regedt/` (`export.cpp:141`, `editor.cpp:506`).

## Expected

With `DisableRegistryTools` = 1 the plug-in refuses to open the registry with a message; with 2 it refuses edits and imports (regedit's meaning, to be confirmed); probes through a seam.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Next position 4
- 2026-12-13 — verified at 9d3629e9: still present at 9d3629e9: no code under src reads DisableRegistryTools; regedt=on, REG: path, Find and Export open the registry unconditionally
- 2026-12-13 — run started, feature 474

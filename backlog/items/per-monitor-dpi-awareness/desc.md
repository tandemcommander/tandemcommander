---
title: Per-monitor DPI awareness (blurry UI on RDS and mixed-DPI setups)
type: improvement
status: in-progress
severity: 3
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-23
verified: 2026-12-23 483d331ea
effort: L
feature: 536
related: []
depends-on: []
reason: -
---

# Per-monitor DPI awareness (blurry UI on RDS and mixed-DPI setups)

## Problem

The manifest declares only system DPI awareness, so on RDS/AVD sessions reconnected from a client with another DPI, and on mixed-DPI monitors, Windows bitmap-stretches the main window and dialogs.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §10.

`src/manifest.xml` (`dpiAware` true only); only the WebView2 hosts switch per thread (`src/common/webhost/webhost.cpp:43-72`).

## Expected

PerMonitorV2 with correct relayout of panels, toolbars and dialogs on `WM_DPICHANGED`; as a first step the admin guide states the program is system-DPI-aware.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Notes

2026-12-20: confirmed at f48b4167: `src/manifest.xml` declares only `dpiAware` = `true` (system DPI).

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Next
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-23 — verified at 483d331ea: confirmed at 483d331ea: probe - main, Find and viewer windows are system aware and ignore WM_DPICHANGED (11 FAIL)
- 2026-12-23 — run started, feature 536

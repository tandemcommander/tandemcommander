---
title: Off archive plug-ins (unchm, unrar, unmime, unole) skip the 087 name rule
type: tech-debt
status: parked
severity: 1
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: [unchm-plug-in-a-member-path-over-259-bytes-overflows-a-stack, unrar-plug-in-a-member-name-over-259-bytes-overflows-a-stack, unmime-wtf8-name-read-in-code-page]
depends-on: []
reason: plug-ins unrar, unchm, unmime, unole not built or shipped (plugins.cfg off); fix before enabling them; maintainer 2026-12-13
---

# Off archive plug-ins (unchm, unrar, unmime, unole) skip the 087 name rule

## Problem

The four disabled archive plug-ins join stored member names to the target unchanged; switching any
of them on in `plugins.cfg` would ship a path traversal like the one 087 fixed in 7-Zip.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-047

Verified at 1c165131 by reading: `src/plugins/unrar/unrar.cpp:1600`,
`src/plugins/unchm/chmfile.cpp:282`, `src/plugins/unmime/decoder.cpp:684`,
`src/plugins/unole/unole2.cpp:434`; all four are `off` in `plugins.cfg` and not built by
`build.cmd`.

## Expected

Before any of them is enabled, member names go through `SalArcCleanItemPath` at listing and
extraction (and unchm's chmlib 0.3 is replaced).

## Notes

Severity 1: the code is not built or shipped; this is a gate for enabling them.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Parked: plug-ins unrar, unchm, unmime, unole not built or shipped (plugins.cfg off); fix before enabling them; maintainer 2026-12-13

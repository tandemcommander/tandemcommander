---
title: Markdown Viewer remote images have no time limit and can stall the viewer
type: bug
status: open
severity: 3
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Markdown Viewer remote images have no time limit and can stall the viewer

## Problem

After *View > Load Remote Images*, each remote image is fetched synchronously with WinHTTP inside
the resource callback on the viewer's thread, with default timeouts (name resolution unbounded,
connect 60 s, send and receive 30 s per call). A slow server, or one sending a byte now and then,
can keep a viewer window frozen for a long time, image after image.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-049 (timeouts); [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-16 (its remark on a time budget for remote images)

Verified at 1c165131 by reading: `src/plugins/mdview/remotefetch.cpp:24-104` `MdFetchRemote` (no
`WinHttpSetTimeouts`, read loop to 32 MB); `webglue.cpp:109-161` `Serve` calls it on the
controller's thread. Not defects: redirects (the document can name any address anyway;
`PRIVACY.md:487` names redirect targets), TLS (Windows 11 defaults), scheme (only http/https), the
resize before the cap (the overshoot is bounded by one chunk).

## Expected

Each image has a short total budget (timeouts plus an overall deadline), and the window stays
responsive and can be closed.

## Notes

Severity 3: needs the user's per-window consent.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

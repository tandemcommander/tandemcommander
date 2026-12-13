---
title: Markdown Viewer freezes on a large code block (quadratic highlighting)
type: bug
status: open
severity: 4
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

# Markdown Viewer freezes on a large code block (quadratic highlighting)

## Problem

`EmitCodeBlock` finds the colour of each character by scanning the run vector from the start, twice
per character, and characters outside every run scan all runs. A fenced block of a few MB in a
highlighted language (the viewer renders files up to 20 MB) keeps the viewer thread at 100% CPU for
minutes to hours, and the window cannot be closed meanwhile. The output cap is not checked inside a
block, so the span-heavy output can also grow far past it.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-034

Verified at 1c165131 by reading: `src/plugins/mdview/htmlgen.cpp:398-424` `EmitCodeBlock` (nested
loops over the runs); `:192` `Over()`; `:732-737` the code buffer appended without a check;
`viewer.cpp:23` `SIZE_GATE` 20 MB.

## Expected

Highlighting is linear (one pass over sorted runs), a block above a set size is shown without
highlighting, and the output cap holds inside a block. Timing for 1 MB and 10 MB blocks before and
after (saltests or a probe on `MdGenerateHtml`).

## Notes

Severity 4: denial of service from an untrusted file, limited to one viewer window.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

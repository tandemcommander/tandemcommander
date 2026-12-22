---
title: Viewer: three small leftovers of the second review of 530 (changed file, long line question, trace)
type: bug
status: new
severity: 2
area: viewer
source: review:530
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Viewer: three small leftovers of the second review of 530 (changed file, long line question, trace)

## Problem

Three small things remain in the viewer. Find in a file that grew or shrank while it was open can do nothing without a message; F3 must be pressed again. A UTF-8 line of about 10,001 to 10,999 bytes may be drawn without the question about hex mode. A long Find text in UTF-16 content writes a trace line about something that can happen.

## Evidence

Review round 2 of feature 530, N2-N4, at aad1d0d6a: N2 measured, the build before 530 does the same in some of the cases; N3 `PrepareFindPattern` in `src/viewer3.cpp` calls `SalViewerFindBytes`, which returns `SVFB_TOOLONG` for more than about 100 ASCII characters in UTF-16 content, and writes a `TRACE_E` commented as impossible (the search does not use that buffer); N4 `LayoutLineForPaint` in `src/viewer4.cpp` tests 10,000 characters only every 1,000 bytes and not at the end of the line, by reading.

## Expected

Find goes on in the changed file or says what happened; the question comes for every line over 10,000 characters; no false trace.

## Log

- 2026-12-22 — created (source review:530)

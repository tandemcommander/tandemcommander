---
title: Viewer: scrolling up in one giant wrapped line of UTF-8 text is about ten times slower than before 530
type: bug
status: new
severity: 3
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

# Viewer: scrolling up in one giant wrapped line of UTF-8 text is about ten times slower than before 530

## Problem

With Wrap on, a UTF-8 file that is one line of tens of megabytes scrolls up slowly after the question about hex mode is answered No. Scrolling down, End and the unwrapped mode are as fast as before.

## Evidence

Review round 2 of feature 530, N1, measured at aad1d0d6a on a 51 MB one-line file with a mark: Line Up / Page Up in Release 30-44 ms before 530 (30 ms is the wait of the probe), about 400 ms now; Debug 0.2 s before, 2.3-2.9 s now. `FindPreviousEOLW` in `src/viewer4.cpp` lays the whole line out again character by character.

## Expected

Scrolling up in such a line takes about as long as before 530, for example by a fast path for printable ASCII in the layout loop.

## Log

- 2026-12-22 — created (source review:530)

---
title: Viewer: a text dragged out of a UTF-8 or UTF-16 file carries old memory behind its end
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

# Viewer: a text dragged out of a UTF-8 or UTF-16 file carries old memory behind its end

## Problem

When a selection is dragged from the internal viewer to another program, the block given to that program is larger than the text. Behind the terminating zero it holds whatever the memory held before. A program that reads to the zero is right; one that takes the size of the block would paste garbage.

## Evidence

Review round 2 of feature 530, S1, by reading at aad1d0d6a (a real drag was not driven): `GetSelectedTextU8` in `src/viewer4.cpp` allocates by `GlobalAlloc(GMEM_MOVEABLE, ...)` 1.5 times the selection + 100 bytes for UTF-16 (1.125 times + 100 for UTF-8) and neither clears nor shrinks it; `CTextDataObject::GetData` in `src/shellib.cpp` copies `GlobalSize(Data)` bytes for an all-ASCII text. The clipboard path passes the length and is not affected. Before 530 the block had exactly the length + 1.

## Expected

The block has the length of the text + 1 (`GlobalReAlloc` after the text is written), or its rest is zero.

## Log

- 2026-12-22 — created (source review:530)

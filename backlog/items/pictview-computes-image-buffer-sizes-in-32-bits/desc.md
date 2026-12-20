---
title: PictView computes image buffer sizes in 32 bits
type: bug
status: open
severity: 2
area: pictview
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# PictView computes image buffer sizes in 32 bits

## Problem

The sizes of two image buffers are computed as 32-bit numbers. For a huge or crafted image the result
wraps around. Probably the image only fails to open, but the safety depends on checks made elsewhere.

## Evidence

By reading at f48b4167: `src/plugins/pictview/wicengine.cpp`, around line 664 (`w * 4 * h`) and around lines
736-739 (`w * bpp`, `stride * h`, then `malloc(size)`). Not reproduced; it was not checked whether
`AllocDib` or WIC refuses such sizes first.

## Expected

The sizes are computed in 64 bits and refused when they do not fit; a crafted image ends with the usual error.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — moved to Next

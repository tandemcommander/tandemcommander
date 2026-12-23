---
title: PictView computes image buffer sizes in 32 bits
type: bug
status: in-progress
severity: 2
area: pictview
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-23
verified: 2026-12-23 b8b08e795
effort: S
feature: 537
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

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — moved to Next
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-23 — verified at b8b08e795: confirmed at b8b08e795 by a harness over wicengine.cpp: the reduced thumbnail decode hands the codec 262144 bytes for rows of 4295229440; the two DIB sites are refused by CreateDIBSection above 2 GB
- 2026-12-23 — run started, feature 537

---
title: ISO plug-in: an HFS+ catalog or partition map with huge counts is trusted
type: bug
status: open
severity: 3
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-15
verified: -
effort: S
feature: -
related: [iso-plug-in-an-xbox-folder-entry-claiming-a-huge-size]
depends-on: []
reason: -
---

# ISO plug-in: an HFS+ catalog or partition map with huge counts is trusted

## Problem

The HFS+ reader allocates the catalog B-tree at the logical size the volume header claims, bounded
only by total blocks x block size (feature 322), not by the image: a crafted header asks for up to
exabytes and shows the core's out-of-memory box (Abort ends the program). The Apple partition map
walk takes its entry count unbounded, although Apple maps hold at most 63 entries, so a contrived
map with a tiny block size inside a large compressed (DMG / ISZ) virtual image is walked entry by
entry for a long time.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-043 (HFS part)

Verified at 1c165131 by reading: `src/plugins/uniso/hfs.cpp:867-889` `CHFS::BTree::BTree`
(`treeSize` from the fork's logical size, `malloc` at 887); `hfs.cpp:134-161` `CHFS::Open`
(`nPartitions = pmMapBlkCnt`, no cap; `SectorSize = sbBlkSize`, no lower bound). The analysis's
"SectorSize 0 loops 4 billion times on sector 0" is wrong: block 0 (`ER`) fails the `PM` check at
once.

## Expected

The catalog size is refused (the existing damaged-B-tree message) unless it lies inside the image
and a plausibility cap; the map walk stops at 64 entries and needs a block size of at least 512.
Saltests and one probe row each.

## Notes

Severity 3: denial of service only. It could be done together with the Xbox and NRG items as one
"UnISO allocation caps" feature.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-15 — related item iso-plug-in-an-nrg-etnf-chunk-claiming-a-huge-size done in feature 501

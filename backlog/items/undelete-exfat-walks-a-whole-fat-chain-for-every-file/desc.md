---
title: Undelete exFAT walks a whole FAT chain for every file pointing into it
type: bug
status: new
severity: 3
area: other-plugins
source: review:489
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: [undelete-sizes-the-ntfs-mft-and-bitmap-by-the-boot-sector]
depends-on: []
reason: -
---

# Undelete exFAT walks a whole FAT chain for every file pointing into it

## Problem

When Undelete lists an exFAT image or volume, it turns each FAT-chained file's cluster chain into
data runs and walks the whole chain, bounded only by the volume's cluster count, not by the file's
size. A crafted image with many file entries pointing into one long fragmented chain makes the time
and the run data quadratic in the image (many gigabytes of runs from a 10 MB image). The FAT loader
had the same walk and caps it by the file's size since review 4 of feature 489; exFAT does not.

## Evidence

- Review 7 of feature 489, NOTE N3 (`specs/489-undelete-disk-structures/fix-log.md`, *Review*);
  reasoned, not driven.
- `src/plugins/undelete/library/exfat.h`: `CExFATSnapshot::EncodeClusterChain` - the loop over
  `GetFATItem` ends at the chain's end or after `ClusterCount` clusters (feature 489 bounded it so it
  ends), never after the clusters `DSSize` needs.
- `src/plugins/undelete/library/fat.h`: `EncodeExistingChain` caps the same walk at
  `DSSize / BytesPerCluster + 1` (review 4 of 489, NOTE N9).

## Expected

The exFAT chain of a file is encoded up to the clusters its size needs (ceil(`DSSize` / bytes per
cluster)) - a healthy chain is exactly that long and stays whole - so a crafted image cannot make
the listing quadratic.

## Notes

- Severity 3: a crafted image only; the outcome is a long listing or a low-memory refusal, no
  corruption.

## Log

- 2026-12-15 — created (source review:489)

---
title: Undelete hides a deleted folder at its real path behind rename copies
type: bug
status: new
severity: 3
area: other-plugins
source: review:489
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: M
feature: -
related: [undelete-sizes-the-ntfs-mft-and-bitmap-by-the-boot-sector]
depends-on: []
reason: -
---

# Undelete hides a deleted folder at its real path behind rename copies

## Problem

Renaming or moving a folder leaves deleted directory entries that still point to it, so a deleted
folder below renamed ones can be reached along many paths in the Undelete listing. Feature 489
bounded how much directory reading one listing does (crafted images made it hang), and two of those
bounds can now leave the folder empty at the path the user deleted it from, while main lists it
there:

- **FAT**: each directory is read at most 8 times. Deleted folder D renamed twice, holding deleted
  folder E renamed twice: E has 9 paths and the 9th (`$D\$E` or another) is listed empty.
- **exFAT**: no count, but the listing reads at most 8 x the medium's clusters of directory
  clusters. A deep healthy tree with one rename leftover per level doubles the reads per level
  (2^d at depth d); depth-first order reads the deleted copies before the live path, so the live
  path is the one the budget cuts ("Path not found." at the real path of a 16-level tree on a 4 MB
  image).

No data is lost: `{All Deleted Files}` and the other paths still have the file.

## Evidence

- Review 7 of feature 489, SHOULD S1 and S2 (`specs/489-undelete-disk-structures/fix-log.md`,
  *Review*); the reviewer's images and logs were kept outside the repository: `make_fat12_delren`
  (HEAD: `fat12-delren1` CONTENT FAIL, restored 0; pre-489: PASS) and `make_exfat_deepren` (HEAD:
  `exfat-deepren16` OPEN FAIL "Path not found."; pre-489: PASS; `exfat-deepren6` PASS on both).
- `src/plugins/undelete/library/fat.h`: `ScanDirectoryCluster` - `DirVisits.Visit(cluster)` and
  `visits > SALEXFAT_MAX_DIR_VISITS`; `IgnoreEntry` drops only deleted directories whose cluster is
  in use, so the copies of a deleted folder are all counted.
- `src/plugins/undelete/library/exfat.h`: `LoadDirectoryTree` recurses in entry order;
  `LoadClusterChain` charges `DirClustersLeft` (`SalDirClustersTotal` in
  `src/common/salundeletedisk.h`).
- Review 5 of 489 tried loading a directory's deleted subdirectories after its live ones (reverted in
  review 6 together with the exFAT read count); without the count that order makes the budget cut
  copies rather than the live path.

## Expected

A deleted folder of a healthy FAT or exFAT volume is listed with its contents at the path it was
deleted from, however often it or its parents were renamed or moved, as before feature 489; crafted
images still cannot hang the listing (the budget stays; it ends copies, not the real path). FAT finds
cycles by the ancestors (as exFAT does since review 4 of 489) instead of a per-directory count.

## Notes

- Probes: the 489 probe (`specs/489-undelete-disk-structures/probe/`) runs a Debug build, where
  exFAT's trace path (`StrCat_s(tracePath, MAX_PATH, ...)` in `LoadDirectoryTree`, older than 489)
  raises a debug assertion past about 86 short levels or 2 long names - a deep-tree image needs a
  Release build or a fix of that trace buffer (review 7 of 489, NOTE N1).
- Which copy is the "real" path cannot be told without timestamps; reading live entries first is a
  heuristic that covers the common case.

## Log

- 2026-12-15 — created (source review:489)

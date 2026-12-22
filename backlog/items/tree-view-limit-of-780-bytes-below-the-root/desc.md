---
title: Tree view refuses an expanded folder whose path below the root has 780 bytes or more
type: improvement
status: new
severity: 3
area: long-paths
source: review:525
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Tree view refuses an expanded folder whose path below the root has 780 bytes or more

## Problem

In the tree view a folder whose path below the root of the tree would reach 780 bytes (260 letters of Chinese or
Japanese, 780 Latin ones) does not open: the program says the name is too long. Windows opens such folders, and the
plain panel lists them. The user has to set the root of the tree below the folder (Ctrl+PgDn).

## Evidence

`src/fileswnt.cpp` ~989 at 311c6a314 (`relLen + 1 + len >= SAL_LISTING_NAME_MAX_BYTES`), the bound in
`src/common/sallistingname.h:37` (3 * MAX_PATH). A row of the tree keeps its path below the root as its name, so the
name buffers of the panel (`SAL_FIND_NAME_U8`, listed in `tools/path_buffers.tsv`) hold it. Found by review round 1 of
feature 525 (`specs/525-fixed-path-buffers/fix-log.md`, *Review*).

## Expected

A folder of the tree opens at any depth Windows opens; its rows show, sort, focus, copy, rename and delete as in a
shallow one. The limit of a single name (255 UTF-16 units) stays.

## Log

- 2026-12-22 — created (source review:525)
- 2026-12-22 — related item plug-in-interface-for-long-paths done in feature 528

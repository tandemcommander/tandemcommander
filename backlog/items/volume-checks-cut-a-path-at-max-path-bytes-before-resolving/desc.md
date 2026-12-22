---
title: Volume checks cut a path at MAX_PATH bytes before resolving reparse points
type: bug
status: new
severity: 4
area: long-paths
source: review:519
who: agent
created: 2026-12-21
updated: 2026-12-22
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Volume checks cut a path at MAX_PATH bytes before resolving reparse points

## Problem

Before the core asks which volume a folder is on, it copies the folder's path into a `MAX_PATH`-byte
buffer with `lstrcpyn`. A UTF-8 path of more than 259 bytes is cut there - possibly in the middle of
a character - although Windows counts it in UTF-16 units and it may be far below its limit (90 Chinese
letters = 270 bytes, 90 units). The walk over junctions and mount points then works on the cut path:
a mount point that lies beyond the cut is never seen, and the volume of an ancestor is taken instead.
The answer is given as certain. It feeds the move decision (same volume -> rename, else copy +
delete: a wrong "different" is only slower) and Undelete's "restore onto the same volume?" check
(a wrong "different" weakens that guard; feature 324 added a second check by volume serials).

## Evidence

- `src/salamdr2.cpp` `ResolveLocalPathWithReparsePoints`: `lstrcpyn(resPath, path, MAX_PATH)` as its
  first line; its callers keep `char[MAX_PATH]` buffers.
- `src/salamdr1.cpp` `HasTheSameRootPathAndVolume` (`lstrcpyn(resPath, p1, MAX_PATH)`) and
  `PathsAreOnTheSameVolume` (`lstrcpyn(ourPath, path1, MAX_PATH)` / `path2`), which then call the
  walk and `SalGetVolumeNameForVolumeMountPointU8` (feature 519).
- `src/salamdr7.cpp` `GetResolvedPathMountPointAndGUID` refuses such a path since 519 (it overran a
  stack buffer before) - Drive Information shows no mount point for it.
- Found by the read-only second opinion of review 1 of feature 519 (not executed; the cut is in the
  code as quoted). Scenario: a folder on C: named with 90 Chinese letters holding a mount point of D:,
  compared with `D:\` by `PathsAreOnTheSameVolume`.

## Expected

A path that does not fit the walk's buffer is never cut: the volume checks either work on the whole
path (wide, heap - the path type of `fixed-path-buffers-in-the-core-replaced-by-a-path-type`) or answer
"cannot tell" for it (the move copies; Undelete treats it as the same volume and warns). Lengths are
counted in UTF-16 units against the real limit (`SalPathFitsU8`). A probe or test with a mount point
under a folder of more than 259 UTF-8 bytes shows the right volume or "cannot tell", never another
volume as certain.

## Log

- 2026-12-21 — created (source review:519)
- 2026-12-22 — related item fixed-path-buffers-in-the-core-replaced-by-a-path-type done in feature 525

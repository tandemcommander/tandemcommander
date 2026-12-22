---
title: View (F3) of an FTP file with a long name is refused by the disk cache
type: bug
status: new
severity: 3
area: ftp
source: leftover:529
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

# View (F3) of an FTP file with a long name is refused by the disk cache

## Problem

Viewing (F3) a server file whose name is long but valid (170 CJK letters = 510 bytes of UTF-8, 170
UTF-16 units) in the FTP plug-in fails with "The resulting filename is too long": the core's disk
cache refuses the temporary copy's name because the plug-in services still apply the byte rule of
feature 260 (a path of at most 259 bytes), and the FTP plug-in passes the name in a `MAX_PATH`
buffer (`nameInCache`, cut at a whole character before the call). Downloading the same file works
since feature 529.

## Evidence

- Probe `specs/529-ftp-local-long-paths/probe/ftp529_probe.ps1`, row `VIEW`: FAIL before and after
  feature 529 (`result_ftp_before.txt`, `result_ftp_after.txt`): the box "The resulting filename
  is too long".
- `src/zip.cpp` `CSalamanderForViewFileOnFS::AllocFileNameInCache` (at 21a670947, line ~5948):
  `DiskCache.GetName(..., FALSE /* not the long mode */, ...)` -> `DCGNE_TOOLONGNAME` ->
  `IDS_VIEWFILETOOLONGNAME`.
- `src/plugins/ftp/fs5.cpp` (at 21a670947, line ~391): `char nameInCache[MAX_PATH]` and the cut at
  `SplU8WholePrefixLen(file.Name, MAX_PATH - 1)` (feature 215).
- Feature 260 (`specs/FEATURE-HISTORY.md`, entry `260-archive-cache-long-names`): the core's F3 /
  F4 use the cache's long mode (`SalCacheTmpPathFitsU8`, at most 259 UTF-16 units); the plug-in
  services keep the byte rule because a plug-in may copy the returned path into 260 bytes.

## Expected

F3 on a server file of any name Windows accepts (255 units) opens the viewer, as F3 of an archive
member does since feature 260. The plug-in services keep refusing for plug-ins that cannot take a
longer path (an opt-in of the plug-in, or a new service of the interface), never cut a name.

## Notes

- Out of scope of feature 529 (the FTP plug-in's local paths and Batch Rename): this is the core's
  disk-cache service for plug-ins. The same limit likely affects SFTP and other file-system
  plug-ins that view through `AllocFileNameInCache` - not verified.
- A change of the service's contract goes through `specs/NNN-*/contracts/` (plug-in ABI append-only).

## Log

- 2026-12-22 — created (source leftover:529)

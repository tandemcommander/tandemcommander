---
title: Disk Map out-of-memory: tests cannot tell its message from the cancel text
type: tech-debt
status: new
severity: 2
area: other-plugins
source: review:514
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

# Disk Map out-of-memory: tests cannot tell its message from the cancel text

## Problem

Three small leftovers of feature 514 (Disk Map when the memory runs out), found by its second review:

1. No automated check tells the "Not enough memory to show the map..." text from "File search cancelled...":
   the harness's exit 10 means only "no map", the GUI probe's `scan` / `cancel` rows accept any light text.
   A change that forgot to mark the out-of-memory state would pass both.
2. The plug-in's new-handler is the first link for every failed allocation of the process; while the core's
   "Insufficient memory" box is open through it, an unload of Disk Map (Plugins manager, an installer's close)
   would return into unmapped code. Contrived, not reproduced.
3. `CZRoot::GetDiskSize` does not tell a failed `SplU8ToWAlloc` from a path that cannot be converted inside the
   scan's scope: it logs "Problem with GetDiskFreeSpace() API." and goes on with 512-byte clusters instead of
   ending the scan. Only the disk-size figures, and only when the core gave no cluster size.

## Evidence

Review round 2 of feature 514 (`specs/514-diskmap-block-table/fix-log.md`, *Review*), at commit bbad2e48:

- `specs/514-diskmap-block-table/probe/diskmap_nomem_harness.cpp`, `One()` (exit 10 without `IsOutOfMemory()`);
  `probe/diskmap514_probe.py`, rows `scan` / `cancel` (`text_shown(s) > 50`). Reproduction: delete
  `this->_outOfMemory = TRUE;` in `CDiskMap::OnDirPopulated` (`TreeMap.CDiskMap.h`) - harness `all` still 55/55, the
  probe's `scan` row still PASS. The Czech message gives 784 text pixels, the cancel text 662.
- `src/plugins/diskmap/DiskMap/Utils.CNoMemoryScope.h`, `Handler` / `Install` / `Remove`.
- `src/plugins/diskmap/DiskMap/TreeMap.FileData.CZRoot.h`, `GetDiskSize`.

## Expected

1. The harness requires `IsOutOfMemory()` for a refused scan or layout and its absence for a map; the probe's
   `scan` row tells the message from the cancel text (e.g. compares it with the `cancel` picture).
2. Disk Map stays loaded while its handler is running (for example `GetModuleHandleExW` with
   `GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS` around the call to the previous handler, then `FreeLibrary`).
3. `GetDiskSize` ends the scan like `ScanPathToW` when the conversion failed for lack of memory.

## Notes

Severity 2: the product shows the right text (checked in the pictures of both reviews); 2 and 3 need a computer
out of memory and an unusual action at the same time.

## Log

- 2026-12-20 — created (source review:514)

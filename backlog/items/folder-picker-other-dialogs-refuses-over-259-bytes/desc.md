---
title: Plug-ins' folder picker refuses a folder of more than 259 bytes
type: bug
status: new
severity: 4
area: long-paths
source: leftover:524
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

# Plug-ins' folder picker refuses a folder of more than 259 bytes

## Problem

The Windows folder picker returns folders of any length. Feature 524 made the core's own callers hold
the picked folder whole, but a plug-in that asks for a folder through the plug-in interface
(`SalamanderGeneral->GetTargetDirectory`) still gets it in MAX_PATH bytes of UTF-8: a user who browses
to a folder of more than 259 bytes (for example 90 CJK letters) in a plug-in's dialog gets "The path
specified is too long." and has to type the path. Nothing is cut (refused), but the picker is unusable
for such folders there.

## Evidence

- `src/zip.cpp` `CSalamanderGeneral::GetTargetDirectory`: passes the plug-in's buffer on with
  MAX_PATH - the interface method has no size parameter, and the plug-in's buffer is MAX_PATH bytes by
  contract (`spl_gen.h`).
- `src/shellib.h` `GetTargetDirectory(..., int pathSize = MAX_PATH)`: since 524 the core callers pass
  `SAL_MAX_PATH_UTF8` (`specs/524-byte-limits-kept/fix-log.md`, *Review*, codex claim 11).
- Plug-ins already have `SplBrowseForFolderU8` (feature 104), which may or may not return a folder
  longer than MAX_PATH - to be measured.

## Expected

A plug-in can ask for a folder of any length Windows takes: either `SplBrowseForFolderU8` returns it
whole, or a new interface method with a buffer size is added through a contract
(`specs/NNN-*/contracts/`, `spl_vers.h`), and the plug-ins of the tree that pick folders use it. The
existing method stays as it is (append-only ABI).

## Notes

Left open by feature 524 (core callers done there); the plug-in part follows `CLAUDE.md` *Plugins and
shared engines* (contract, `spl_vers.h`).

## Log

- 2026-12-22 — created (source leftover:524)
- 2026-12-22 — narrowed to the plug-in interface: the core callers were done in feature 524 (review round 1)
- 2026-12-22 — feature 527: interface 112 has GetTargetDirectoryU8 with the size of the buffer; callers of SplGetFileNameU8 / SplBrowseForFolderU8 that still pass MAX_PATH bytes: ftp ctrlcon2, dialogs2, dialogs3, dialogs4, pictview dialogs, undelete dialogs and fs2, renamer utils

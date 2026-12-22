---
title: Folder picker in other dialogs refuses a folder of more than 259 bytes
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

# Folder picker in other dialogs refuses a folder of more than 259 bytes

## Problem

The Windows folder picker returns folders of any length, but most places that open it still hold the
picked folder in MAX_PATH bytes of UTF-8. A user who browses to a folder whose path has more than 259
bytes (for example 90 CJK letters, or an ordinary folder deep in a project tree) gets "The path
specified is too long." and has to type the path instead. Nothing is cut (feature 286 refuses), but
the picker is unusable for such folders in these dialogs: the User Menu's Browse for the initial
folder, Change Directory / the drive menu's Browse, Find's Look in, the Copy/Move dialog's Browse, the
directory macro of the command line, and the plug-ins' picker (`SalamanderGeneral->GetTargetDirectory`).

## Evidence

- `src/shellib.h` `GetTargetDirectory(..., int pathSize = MAX_PATH)`: feature 524 added the buffer size;
  only Archive Update > Copy Selected To (`src/salamdr3.cpp`) and Configuration > Drives
  (`src/dialogs5.cpp`) pass a larger one.
- Callers still at MAX_PATH (search `GetTargetDirectory(` in `src`): `src/dialogs2.cpp` (User Menu
  Browse), `src/execute.cpp` (the directory macro), `src/fileswn0.cpp` and `src/fileswn3.cpp` (Change
  Drive menu), `src/toolbar6.cpp`, `src/finddlg1.cpp` (Find, Look in), `src/salamdr3.cpp` (the target
  of Copy/Move, `IDS_BROWSETARGETDIRECTORY`), `src/zip.cpp` `CSalamanderGeneral::GetTargetDirectory`
  (plug-in interface: the plug-in's buffer is MAX_PATH by contract).
- Each caller copies the folder on into its own fixed buffers (edits, history, the panel's path
  change), so each needs its own path traced.
- `specs/524-byte-limits-kept/fix-log.md`, *T023-T024*: the parameter and its probe seam
  `TC_PROBE_PICKFOLDER_FILE` (Debug builds), which a probe can use for these callers too.

## Expected

Every core caller holds the picked folder whole (`SAL_MAX_PATH_UTF8` and `pathSize`) and uses it at
the length Windows takes at that place; a probe row per caller with a folder of 300 CJK units (the
seam) passes, and fails on the build before. The plug-in route stays MAX_PATH bytes (interface,
append-only) unless a new interface method is added through a contract.

## Notes

Left open by feature 524 (the item it implemented named Copy Selected To only); a part of the plug-in
interface follows `CLAUDE.md` *Plugins and shared engines* (contract, `spl_vers.h`).

## Log

- 2026-12-22 — created (source leftover:524)

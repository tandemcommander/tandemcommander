---
title: Registry Editor overflows its top-index cache below a key deeper than 259 chars
type: bug
status: in-progress
severity: 5
area: other-plugins
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-15
verified: 2026-12-15 cc7e41fd
effort: S
feature: 494
related: [manual-checks-owed-before-the-next-release]
depends-on: []
reason: -
---

# Registry Editor overflows its top-index cache below a key deeper than 259 chars

## Problem

`CTopIndexMem` keeps the path of the last remembered top index in `WCHAR Path[MAX_PATH]`, but
`ExecuteOnFS` pushes the panel's current key path, which can be up to 532 characters. Pressing Enter
on a subkey while the panel shows a key whose full path is over 259 characters makes `wcscpy` run
past `Path` into `TopIndexes` and `TopIndexesCount`. Above about 360 characters the count is
overwritten with key-name characters and the next `TopIndexes[TopIndexesCount++] = topIndex` writes
at an offset taken from the key name: heap corruption of the plug-in's file-system object.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-020 (parts 1 and 2), TC-SEC-041 (part 4)

Verified at 1c165131 by reading:
- `src/plugins/regedt/regedt.h:260` (`Path[MAX_PATH]`); `fs.cpp:136-178` `CTopIndexMem::Push`
  (`wcscpy` at `:169` and `:174`); `fs.cpp:457-468` `ExecuteOnFS` (`backupPath[MAX_FULL_KEYNAME]`
  from `GetCurrentPathW`); `fs2.cpp:39-47` `SetNewPath` allows up to 511 characters for the key.
- That the panel can show keys deeper than 259 characters: `specs/FEATURE-HISTORY.md` 380
  "Limits" and the 443 manual-check line.
- On the way: `fs3.cpp:1102-1104` (CMD_SEARCH), `fs5.cpp:2049-2051` (OpenFindDialog) and
  `menu.cpp:63-66` (MID_FIND) pass the whole capacity at `path+len` (cannot overflow with the
  file-system name `reg`: the largest write ends at index 536 of 545); `finddlg2.cpp:946-979`
  (CMD_FINDFOCUS) never closes the key it opens.

## Expected

The cache holds any path the panel can show (MAX_FULL_KEYNAME, bounded copy), or refuses to
remember a longer one; nothing is written past the object. On the way: pass the remaining capacity
to `GetCurrentPathW` in the three find routes and close the key in CMD_FINDFOCUS.

## Notes

Severity 5, not 8: the input is the user's own registry (a program of the same user, or a .reg
import the user accepts), not a file opened in the program. Measure first: a scratch chain under
`HKCU\Software\TCxxx` about 380 characters deep, Enter down the chain in a Debug build (expect a
crash or a wrong top index); back up and restore the key. Until it is fixed, the deep-key line of
the manual release checklist (443) should reach the deep key by a typed path, not by Enter.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-15 — verified at cc7e41fd: reproduced at cc7e41fd: hidden-desktop probe, Enter down HKCU chain to a 370-char key then Enter again -> Debug assertion Buffer is too small (wcscpy into CTopIndexMem Path)
- 2026-12-15 — run started, feature 494

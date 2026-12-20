---
title: Registry Editor shows up to five too-long boxes on each Enter below a 259-byte key
type: bug
status: rejected
severity: 4
area: long-paths
source: measure:494
who: agent
created: 2026-12-15
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [relative-path-under-a-deep-plug-in-file-system-path-is]
depends-on: []
reason: merged into plug-in-interface-for-long-paths to save runs - one run does the work of both; maintainer 2026-12-20
---

# Registry Editor shows up to five too-long boxes on each Enter below a 259-byte key

## Problem

When the Registry Editor's panel shows a key whose `reg:` path is longer than 259 bytes (reached by
Enter down a chain of keys - the plug-in allows a key path of up to 511 characters), every Enter,
also on "..", shows three to five boxes "Unable to finish operation because of too long path name"
that the user has to confirm one by one. The core asks the plug-in for its current path into
`char[MAX_PATH]` buffers (directory line, path history, the backup of the current path before a
change, ...); the plug-in cannot return it there and, since feature 380, refuses with a box instead of
cutting it. Nothing is lost - the panel does reach and list the key - but walking through deep keys
means a stream of error boxes.

## Evidence

- Probe `specs/494-regedt-topindex-deep/probe/topindex494_probe.ps1`, `result_after.txt` (at the
  494 branch): row DEEP `done: down 1 (3 msg), down 2 (5 msg), down 3 (5 msg), up 1 (5 msg),
  up 2 (5 msg), up 3 (2 msg)` - the counts are boxes answered OK; the first run of the probe before
  494 showed their text: `[#32770 'Registry Editor - Error'] Unable to finish operation because of
  too long path name.`
- Plug-in: `src/plugins/regedt/fs2.cpp` `CPluginFSInterface::GetCurrentPath` (`WCHAR buf[MAX_PATH]`,
  `GetCurrentPathW(buf, MAX_PATH)`, `Error(IDS_LONGNAME)` through `GetCurrentPathW`, and
  `WStrToU8(userPart, MAX_PATH, buf)`).
- Core callers with `char[MAX_PATH]` buffers (at cc7e41fd): `src/fileswn2.cpp`
  `ChangePathToPluginFS` (`char currentPath[MAX_PATH]` before the change), `src/fileswn1.cpp`
  `GetGeneralPath`, `src/fileswn2.cpp` `ChangeActualPathData` callers (`char curPath[MAX_PATH]`),
  `src/mainwnd4.cpp` (`DirHistory->RemoveActualPath`).
- Interface: `src/plugins/shared/spl_fs.h` `CPluginFSInterfaceAbstract::GetCurrentPath(char* userPart)`
  - a `MAX_PATH` buffer by contract.

## Expected

Walking down and up a chain of keys deeper than 259 bytes shows no error box when nothing failed for
the user; the directory line and history either hold the whole path or leave the deep path out
without a message - never a cut path.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)

## Notes

Severity 4: a nuisance (several boxes per step), no data at risk. A real fix needs a longer current
path from the plug-in (a plug-in interface change - maintainer-owned) or a core decision to ask
without a message; related to `relative-path-under-a-deep-plug-in-file-system-path-is` (the same
260-byte buffer for typed relative paths). Found while measuring feature 494; not fixed there (the
fix needs the plug-in interface).

A plug-in-only option exists (review of 494): `CPluginFSInterface::GetCurrentPath` (`fs2.cpp`) could
return FALSE without a box; the core callers that only display or record the path then skip
(`fileswn2.cpp` around 1734 / 1846 / 1877, `mainwnd4.cpp` around 91, `fileswn1.cpp` around 201). It
was not taken in 494 because it reverses feature 380's deliberate choice (refuse with a message) and
leaves the directory line and history silently without the deep path - a trade-off for the
maintainer, and every core caller (also `fileswn2.cpp` `ChangePathToPluginFS`'s backup of the
current path) would have to be checked for what a silent FALSE does there.

## Log

- 2026-12-15 — created (source measure:494)
- 2026-12-20 — moved to Next position 27
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — 2026-12-20: the buffer of GetCurrentPath is a contract of the plug-in interface; do it after plug-in-interface-for-long-paths, which adds a variant for long paths
- 2026-12-20 — moved to Rejected: merged into plug-in-interface-for-long-paths to save runs - one run does the work of both; maintainer 2026-12-20

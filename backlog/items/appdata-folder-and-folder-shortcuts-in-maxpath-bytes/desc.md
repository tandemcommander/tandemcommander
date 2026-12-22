---
title: Roaming settings folder and folder shortcuts held in MAX_PATH bytes
type: bug
status: new
severity: 3
area: long-paths
source: review:524
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Roaming settings folder and folder shortcuts held in MAX_PATH bytes

## Problem

The program's roaming settings folder (`%APPDATA%\Tandem Commander`) and the target of a folder
shortcut (a `NetHood` / `.lnk` folder) are still held in MAX_PATH bytes of UTF-8. Windows counts these
paths in UTF-16 units: an APPDATA folder redirected to a long network path with CJK letters, or a folder
shortcut whose target has more than 259 bytes (about 87 CJK letters), is refused or not found although
Windows reaches it. Nothing is cut - the helper returns FALSE - but the settings folder is then not used
(export default folder, the crash/backup files kept there), and the folder picker does not follow such a
shortcut.

## Evidence

- `src/salamdr5.cpp` `GetOurPathInRoamingAPPDATA` / `CreateOurPathInRoamingAPPDATA`: feature 524 added
  a `bufSize` parameter (default MAX_PATH) and the `-c` / `config.reg` route passes `SAL_MAX_PATH_UTF8`;
  the other callers (search the two names in `src`) still pass MAX_PATH-byte buffers, and
  `CreateOurPathInRoamingAPPDATA` keeps a `static char path[MAX_PATH]`.
- `src/shellib.cpp` `ResolveNetHoodPath`: `char target[MAX_PATH]` for the resolved target - older than 524,
  but the picker hands back long folders since 524, so it is reached more often.
- `specs/524-byte-limits-kept/fix-log.md`, *Review*, round 2 (M1 and N4).

## Expected

Both hold the path whole (`SAL_MAX_PATH_UTF8` or a heap buffer) and measure it in UTF-16 units against
the limit Windows has at that place (`SalPathFitsU8`); a folder that still cannot be used is refused with
`IDS_TOOLONGPATH`, never cut.

## Log

- 2026-12-22 — created (source review:524)

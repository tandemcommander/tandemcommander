---
title: RAR delete passes the bare archive name; custom packer overruns a stack buffer
type: bug
status: open
severity: 2
area: archives
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# RAR delete passes the bare archive name; custom packer overruns a stack buffer

## Problem

The RAR delete template passes `"$(ArchiveFileName)"` (the name without the path, run in the
archive's folder), so an archive named `-x.rar` or `@x.rar` is read by Rar.exe as a switch or a list
file. `PackCompress` copies a command line of up to 1,039 bytes into `char buffer[1000]` when a
user-defined custom packer has long names switched off - the twin of the `pack1.cpp` copies that
feature 186 fixed.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-038

Verified at 1c165131 by reading:
- `src/pack2.cpp:36` (delete template); `:415-418` (reachable through `packers.cpp:871` with
  `SupportLongNames` from the configuration); `:782-786` is dead (both `PackModifyTable` rows have
  long names on).
- `src/pack.h:15` `PACK_CMDLINE_MAXLEN` = 1040; `pack1.cpp:285/902` (186's fix).

## Expected

The delete template uses `$(ArchiveFullName)` (or `--` before the name); both `pack2.cpp` routes
hand the command line to `PackErrorHandlerPtr` directly, as `pack1.cpp` does.

## Notes

No concrete harm shown for the switch injection (needs WinRAR, a crafted archive name and a member
delete); the overflow needs the user's own configuration - not attacker input. Severity 2.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

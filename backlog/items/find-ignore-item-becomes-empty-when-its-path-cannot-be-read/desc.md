---
title: A Find ignore item becomes empty when its stored path cannot be read
type: bug
status: open
severity: 1
area: long-paths
source: review:469
who: agent
created: 2026-12-12
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# A Find ignore item becomes empty when its stored path cannot be read

## Problem

When the program starts and the stored path of a Find ignore item cannot be read (out of memory for the path's buffer, or the value changed between reading its size and its text), the item becomes an empty path. An enabled empty item is prepared as a single backslash and makes every search ignore every subfolder, and the empty item is saved at the exit, so the user's path is lost. Before feature 469 every read failure of a path longer than 259 bytes did this; 469 reads the path at its own size, so only these rare failures are left.

## Evidence

Review 3 of feature 469 (reading, not driven): `src/find.cpp` `CFindIgnore::Load` - `GetSize` then `malloc(size + 1)` and `GetValue`; a failed `malloc` or `GetValue` leaves `item->Path` as `""` (or `path[0] = 0`). `CFindIgnore::Prepare` turns `""` into `\` (`fiitRelative`), which `SalFindIgnoreRelativeMatch` (`src/common/salfindignore.h`) matches at every backslash below the search root. Measured in 469 before its fix (probe `find469_probe.ps1` row search: found 0).

## Expected

An ignore path that cannot be read is not turned into an item that ignores everything: the item is skipped for the search (or the load is retried at the right size) and the stored value is not overwritten by an empty one at the exit.

## Log

- 2026-12-12 — created (source review:469)
- 2026-12-13 — moved to Next

---
title: Git Client: closing the program waits up to 10 s for a background fetch
type: tech-debt
status: open
severity: 2
area: git-client
source: review:455
who: agent
created: 2026-12-07
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client: closing the program waits up to 10 s for a background fetch

## Problem

A normal unload or exit of the Git Client plug-in waits up to 10 s on the main thread for a
running background fetch to end, where before feature 455 it cancelled the fetch at once. With
a slow or hanging remote the program's exit (or the plug-in's unload) is held for those seconds.

## Evidence

Review round 1 of feature 455 (`specs/455-git-client-audit/fix-log.md`, *Review*), at `b87ee95b`:
`src/plugins/gitclient/gitclient.cpp:471` - `GcWorkersStop(10000, FALSE)` in the plug-in's
release (feature 455 P6 stopped `WM_GC_CLOSEALL` from cancelling the background fetch, so a fetch
that was nearly done is not thrown away). Not measured by a probe; the reviewer read the code.

## Expected

A normal unload cancels a background fetch (as before 455) or waits for it only as long as a
short, measured limit allows; a forced unload unchanged; a probe with a slow fetch (the slow-git
wrapper of 455) measures the exit time.

## Notes

Severity 2: no data is lost and nothing runs that the user did not allow; a wait at the exit.
The ownership-question part of the original finding (its `safe.directory` read and write on the
window thread) was fixed in feature 455 itself after review round 2.

## Log

- 2026-12-07 — created (source review:455)
- 2026-12-07 — narrowed: the ownership question part was fixed in 455 (review round 2)
- 2026-12-07 — related item git-client-audit-stabilization done in feature 455
- 2026-12-07 — review round 4 (2026-12-07): the unload wait for a background fetch is 3 s instead of 10 s (commit 8d697196); the rest of this item stays
- 2026-12-13 — moved to Next

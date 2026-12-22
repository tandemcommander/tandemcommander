---
title: Long-path hand-over to a running copy waits 5 s when the copies differ in elevation
type: bug
status: new
severity: 2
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

# Long-path hand-over to a running copy waits 5 s when the copies differ in elevation

## Problem

When "only one instance" is on and a second start asks the running copy to open panel paths longer
than the fixed fields of the shared list (519 bytes), the running copy reads them from a mapping of the
starting copy through `DuplicateHandle`. When the starting copy runs elevated and the running one does
not, `OpenProcess(PROCESS_DUP_HANDLE)` fails: the request is not answered, and after about 5.5 s the
starting copy opens a window of its own with the paths whole. Nothing is cut or lost - only a delay and a
second window. Also by reading: after such a time-out the sender closes its mapping, and a receiver that
reads late duplicates whatever handle now has that value; `MapViewOfFile` and the strict parse reject
anything but the block, so the worst case is no hand-over.

## Evidence

- `src/tasklist.cpp` `ReceiveLongCmdLinePaths`, `CTaskList::ActivateRunningInstance` (feature 524,
  `TL_CAPS_LONG_CMDLINE_PATHS`).
- `specs/524-byte-limits-kept/fix-log.md`, *Review*, round 4 NOTE 1 and 2 (by reading, not measured).

## Expected

A starting copy that the running copy cannot read from is told at once (the requester checks it can be
opened by the receiver's integrity level, or the receiver answers "refused" quickly), so the start opens
its own window without waiting; measured with an elevated and a non-elevated copy.

## Log

- 2026-12-22 — created (source review:524)

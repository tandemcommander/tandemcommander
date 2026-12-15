---
title: IPC probe COUNTSTART does not prove the count bound; salbreak opens objects unchecked
type: tech-debt
status: new
severity: 2
area: tooling
source: review:495
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# IPC probe COUNTSTART does not prove the count bound; salbreak opens objects unchecked

## Problem

Two loose ends of feature 495's tooling. (1) The probe row COUNTSTART of
`specs/495-session-ipc-trust/probe/ipcsquat_probe.ps1` writes an item count of 0xFFFFFFFF into a
running copy's process list and passes when a second copy starts without a crash; it would also
pass if the second copy quietly refused the list and ran alone, so it does not prove the count
bound in `OpenProcessList` (only ACTIVATE shows that trust of a good list succeeds). (2) The
developer tool `tools/salbreak` opens the process list's scoped objects without checking their
owner and label (it checks the view size and bounds the counts).

## Evidence

- `specs/495-session-ipc-trust/probe/ipcsquat_probe.ps1`, row COUNTSTART; `src/tasklist.cpp`
  `CTaskList::OpenProcessList` (the count bound when a copy adds itself) at dd12ef55.
- `tools/salbreak/tasklist.cpp` `CTaskList::Init` (lines about 105-140 at dd12ef55).
- Refute-first review 1 of feature 495, NOTE 1 and NOTE 4. Fix-log:
  `specs/495-session-ipc-trust/fix-log.md`, *Review*.

## Expected

COUNTSTART also checks that the second copy used the list (its own entry is in the list after the
start, or the first copy's Tasks dialog shows it); salbreak applies the same owner and label check
as the program before it uses an object.

## Log

- 2026-12-15 — created (source review:495)

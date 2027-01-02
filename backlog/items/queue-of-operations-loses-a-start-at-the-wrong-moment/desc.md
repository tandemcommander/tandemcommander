---
title: Queue of copy operations: a start that comes at the wrong moment is lost or comes twice
type: bug
status: new
severity: 4
area: file-ops
source: measure:579
who: agent
created: 2027-01-02
updated: 2027-01-02
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Queue of copy operations: a start that comes at the wrong moment is lost or comes twice

## Problem

When several copies wait for each other, the program starts the next one by a message to its window. If that window is just being minimized, the message is thrown away: nothing runs any more and the copy stays waiting until the user presses Resume. In the other direction, an operation the user has just sent back to the queue can be started at once by a message that was on its way. Both need an exact moment; no data is lost.

## Evidence

Read at 2b12ced00 (feature 579, found by codex, checked in the code; not reproduced): COperationsQueue::OperationEnded and AutoPauseOperation in src/worker.cpp post CM_RESUMEOPER. In CProgressDialog::DialogProc (src/dialogs.cpp) IDB_MINIMIZE sets CanClose to FALSE and handles all waiting messages; CM_RESUMEOPER does nothing while CanClose is FALSE and is not repeated, and the queue still holds the operation as auto-paused. A waiting operation is minimized right after its start, so the moment is there for every one. A CM_RESUMEOPER posted just before the third item of the Pause menu calls AutoPauseOperation is handled after it and starts the operation although another one may run.

## Expected

- A start from the queue that comes while the window is being minimized is carried out right after it.
- A start sent before the user put the operation back to the queue does not start it while another one runs.
- A probe or a unit check shows both, and fails before.

## Log

- 2027-01-02 — created (source measure:579)
- 2027-01-02 — edited Expected

---
title: A self-break hangs without a report when the process list is unavailable
type: bug
status: new
severity: 2
area: privacy-security
source: review:495
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: [settings-import-misses-a-running-copy-from-another-folder]
depends-on: []
reason: -
---

# A self-break hangs without a report when the process list is unavailable

## Problem

When a shell extension destroys or locks the main window, the program asks the user to send a
break report and then calls `TaskList.FireEvent(TASKLIST_TODO_BREAK, <own PID>)` and freezes the
calling thread (`while (1) Sleep(1000)`), counting on its own control thread to raise the break
exception that writes the report. `FireEvent` goes through the shared process list; when the list
is not available (`CTaskList::OK` FALSE) it returns FALSE at once and the thread hangs for ever with
no report. This could happen before when `Init` failed; since feature 495 another account or a
lower-level program can cause it by creating the list's objects first (the copy then runs alone
and fails closed).

## Evidence

- Self-break sites at dd12ef55: `src/salamdr6.cpp` around line 1542 (window destroyed by a shell
  extension), `src/mainwnd3.cpp` around 7915 (WM_USER_CLOSE_MAINWND / WM_QUERYENDSESSION, locked
  window) and around 8136 (main window destroyed).
- `src/tasklist.cpp` `CTaskList::FireEvent`: `if (OK) {...} return FALSE;`.
- Found by the refute-first review 1 of feature 495 (NOTE 3, low impact). Fix-log:
  `specs/495-session-ipc-trust/fix-log.md`, *Review*.

## Expected

A self-break raises the break report also when the process list is not available.

## Approach

A process-local route: `FireEvent` with `TASKLIST_TODO_BREAK` for its own PID and `!OK` sets a flag
and the control thread's process-local re-arm event (feature 495); the control thread, woken on it,
raises `RaiseBreakException()` as it does for the list's command. A sketch was written and reverted
in the 495 run (a review round with only severity 1-3 findings goes to the Inbox).

## Log

- 2026-12-15 — created (source review:495)

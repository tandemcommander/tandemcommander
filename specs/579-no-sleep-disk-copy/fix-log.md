# Fix log - 579-no-sleep-disk-copy

Backlog item `no-automatic-sleep-during-copying-on-disks`. Decisions and their reasons: `spec.md`, `research.md`.

## Measured before the change (416ea215f)

- No `SetThreadExecutionState`, `PowerCreateRequest` or `PowerSetRequest` in `src` outside the plug-ins and `common/dep`. `StartWorker` is called only by `CProgressDialog`; the dialog is opened by `StartProgressDialog` (copy, move, delete, attributes,
  conversion, a delete from *Find Files*) and by `fileswn6.cpp` (the move after an edit in an archive).
- The probe with the program before: the 14 rows of operations fail. That program has no record for the probe either, so these rows say only that nothing is asked there; the search above says the same.

## What was done

| Part | Where |
|---|---|
| The rule and the request | `src/common/salkeepawake.h`, checks in `src/saltests/awake579_tests.inc` |
| One place that stops and starts the worker, and the request after it | `dialogs.cpp` `SuspendWorker`, `UpdateKeepAwake` |
| Start, end, a worker that is left, a question of the worker, the waking of the computer | `dialogs.cpp`, `CProgressDialog` |

The worker (`worker.cpp`) is unchanged. No text, no stored value, no part of the plug-in interface changes.

## The Spec Kit flow

`specify`, `plan` and `analyze` ran as skills; the questions of `clarify` were answered in the spec by stop-rules section 1, and the tasks were written by hand in the form of their template. `analyze`: all eight requirements and the three
success criteria have a task, nothing CRITICAL or HIGH. The name of the branch was computed in one pass, because the dry run of `create-new-feature.sh` took some ten minutes over 1,700 names; it gave no other number.

## The probe

Two repairs while it was written: it did not know the question about a missing target folder, and it opened the menu of the *Pause* button while the active window was still changing, which closes a menu.

## Not driven

- A real sleep: the computer of the maintainer is never put to sleep. One line of the release checklist.
- Two windows at once (the worker asks while the question of *Cancel* is open): it depends on a moment; the rule is checked by `saltests`.

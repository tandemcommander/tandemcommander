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

## The consultants about the finished diff

One question to each.

| Point | By | Result |
|---|---|---|
| *Minimize* stops the worker beside `SuspendWorker`; a window menu opened at that moment leaves the request on | agy | changed: it goes through `SuspendWorker` too |
| *Cancel* in a question of the worker: the request is there again while the worker cleans up | agy | true, kept: it still works, and not every window of the worker tells whether *Cancel* ends the operation |
| The queue starts an operation while its menu is open: awake | agy | intended, it works (spec, *Clarifications*) |
| A *Minimize* already posted is carried out in the loop of the *Cancel* question and lets the worker go on | agy | older than this feature, a matter of milliseconds, severity 1; the request follows the worker. Not touched |
| *Pause* while Windows compresses one large file: it goes on for that file | codex | true, kept: the user has paused it, and the item allows the sleep then |

## Review

**Review 1** (independent agent, refute-first; the probe on the branch, six mutants in a copy, `saltests`): no MUST, 1 SHOULD, 3 NOTE. Each mutant fails the rows it should: no release in a question (`question`, `error`), none on a stop (`pause`, `menu`,
`cancelno`), not made again (`pause`, `menu`, `cancelno`, `queue`), the waking ignored (`wake`), *Cancel* ignored (`cancel`), always refused (`copy`, `question`; the program goes on and shows nothing).

| Finding | Severity | What was done |
|---|---|---|
| SHOULD: the queue starts an operation while its menu is open, and the menu sends it back to the queue: the request stayed on without end | 3 | the menu stops the worker itself; row `requeue` |
| NOTE: see *Findings fixed on the way* | 2 | fixed |
| NOTE: Windows refuses an empty reason text | 1 | no operation has an empty title; nothing changed |
| NOTE: changelog and history not committed yet, no line in the release checklist | - | done at the end |

## Findings fixed on the way (severity 5 or less)

- *Pause*, *Cancel*, *Yes* and *Minimize* before the worker has ended stopped the worker for good: the window never closed (older than this feature, severity 2). *Minimize* lets a cancelled worker go on now. Found and checked by reading: the
  worker ends within a moment after *Yes*, the probe cannot be quick enough.
- The third item of the menu left an operation that the queue had just started running for a moment; it stops at once now (row `requeue`).

**After the review** codex checked the three lines it had led to. When the operation ends while the menu or the minimizing still runs, `SuspendWorker` gets no event: Windows refuses `SetEvent(NULL)` and nothing happens, as before this feature.
Two old races of the queue (a start that is lost while the window is being minimized; one that comes after the operation was sent back) are an item of the *Inbox*, `queue-of-operations-loses-a-start-at-the-wrong-moment`, severity 4: they belong to
the queue, not to the sleep.

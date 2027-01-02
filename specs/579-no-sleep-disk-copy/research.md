# Research: no automatic sleep while an operation works

## 1. Which request

**Decision**: a power request (`PowerCreateRequest`, `PowerRequestSystemRequired`), one handle for each progress dialog.

**Rationale**: what decides about it - the pause, the queue, the questions - is known to the dialog, and the request belongs to a handle, not to a thread. A closed handle takes its request back, also when the process ends.
`PowerRequestSystemRequired` prevents only the sleep after a time without input; the display, the user's own sleep, the lid and a shutdown are not touched.

**Alternatives**: `SetThreadExecutionState` as SFTP (578) does: it belongs to the thread that calls it, so the worker would have to call it at about a hundred places where it waits. On the thread of the dialog it would work for a
dialog with a thread of its own, but the one of the main thread would share it with everything else there.

## 2. When

**Decision**: worker runs, its event is not reset (`WorkerNotSuspended`), it asks nothing (`WM_USER_DIALOG`), not cancelled. `SalOperationKeepsAwake` in `src/common/salkeepawake.h`, checked by `saltests`.

The event is what really stops the worker: for *Pause*, the queue, the menu of the *Pause* button with *Set Speed Limit*, and the question of *Cancel*. So the dialog changes it at one place (`SuspendWorker`) and the request follows. Only the windows of the worker itself
are told apart by a flag; there is never more than one, the worker waits for its answer. *Minimize* stops the worker for a moment, and the request follows there too.

**Alternative**: counting the windows over the dialog and `ShowPause` (the first plan). An operation in the queue can be started while its menu is open; the worker then works, and the count would still allow the sleep.

After the user has put the computer to sleep, Windows may have ended the request (documentation of `PowerSetRequest`), so the dialog makes a new one when it is told about the waking (`PBT_APMRESUMEAUTOMATIC`).

## 3. The reason text

**Decision**: the title of the operation ("Copy", ...), which is already translated and holds no path. Windows shows it only to an administrator (`powercfg /requests`).

## 4. What can be measured

`powercfg /requests` needs an administrator, and the state of the whole computer is changed by other programs too (measured in 578). So the probe reads what the dialog asks and what Windows answers (`TC_PROBE_KEEP_AWAKE`, debug builds).

## 5. The consultants about the plan

Both read the code. Each point was checked there.

| Point | By | Result |
|---|---|---|
| A queued operation is started while its menu is open: it works without the request | both | true; the rule reads the event now |
| Windows ends the request when the user puts the computer to sleep | codex | true for what the documentation says; made again after the waking |
| The guard of the *Cancel* question must reach over the change of the state; *Auto-pause* in the menu too | both | does not apply any more: the state is read after the event was changed |
| `PowerSetRequest` is counted; a failed clear leaves the request | both | one handle for one request, closed when it ends |
| `PowerCreateRequest` fails with `INVALID_HANDLE_VALUE`; the reason is wide text; `HANDLES` does not know this handle | agy | so it is written |
| After *Cancel* the worker may still cut and delete a partial file | codex | true and short; the user has just clicked, so the time without input starts anew. Kept, see the spec |
| The worker writes `CancelWorker` too, just before its end | both | true, harmless: the end comes with the next message |
| The box of Windows about rights when deleting to the Recycle Bin comes on the worker, without the dialog | agy | true; the dialog cannot know it. Windows closes that box by itself after two minutes |
| `PowerRequestExecutionRequired` for *Modern Standby* | agy | not followed: the system request is honoured there as long as the computer is plugged in, as in 578 |

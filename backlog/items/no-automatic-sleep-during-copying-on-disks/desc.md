---
title: Copying on disks: no automatic sleep of the computer while an operation works
type: improvement
status: in-progress
severity: 5
area: file-ops
source: manual
who: agent
created: 2027-01-02
updated: 2027-01-02
verified: 2027-01-02 416ea215f
effort: S
feature: 579
related: []
depends-on: []
reason: -
---

# Copying on disks: no automatic sleep of the computer while an operation works

## Problem

Since feature 578 a transfer over SFTP keeps the computer from falling asleep by itself. The ordinary copying and moving of files on disks and network drives does not: with the usual power settings a long copy that nobody touches is interrupted by the automatic sleep. It goes on only after somebody wakes the computer, and a copy to a network drive may end with an error because the connection is gone.

## Evidence

Read at 3ae3beadb:

- `SetThreadExecutionState`, `PowerCreateRequest` and `PowerSetRequest` are called nowhere in the core; the only call in `src/` outside `src/common/dep/` is `CSFTPTransfer::KeepAwake` in `src/plugins/sftp/transfer.cpp` (feature 578).
- One worker does all of it: `StartWorker` in `src/worker.cpp`, started only by the progress dialog in `src/dialogs.cpp`. It copies, moves, deletes, converts and changes attributes.
- The worker waits for the user at about a hundred places: `WaitForSingleObject(...WorkerNotSuspended...)` for *Pause*, `SendMessage(hProgressDlg, WM_USER_DIALOG, ...)` for a question. The dialog is the one place that sees all of them: `WM_USER_DIALOG`, and every `ResetEvent` / `SetEvent` of `WorkerNotSuspended`.

## Expected

- While an operation of the progress dialog works (copy, move, and the delete, conversion and change of attributes that use the same worker), the computer does not go to sleep by itself. The screen may turn off and lock as usual.
- The user's own sleep, a closed lid, a restart or a shutdown is not prevented.
- The sleep is allowed again when the operation ends, however it ends (done, error, *Cancel*, the program closed), while it is paused by the user or waits in the queue of operations, and while a question waits for an answer.
- Two operations at once: the end or a pause of one does not take the request of the other away.
- A failed request to Windows is no error of the operation. Copying is not slower.
- Rows of a probe prove it and fail with the program before the change. `CHANGELOG.md` names it.

## Decisions

- The program prevents the automatic sleep of the computer also during the ordinary copying on disks. - A long copy left alone has to finish, as a transfer over SFTP does. (2027-01-02)

## Notes

Proposals, not decisions; the run checks them:

- Hold the request in the progress dialog, not in the worker: a power request (`PowerCreateRequest`, `PowerRequestSystemRequired`) is a handle and belongs to no thread, so one function called where the dialog shows a question, pauses and resumes is enough, and the worker stays as it is. `SetThreadExecutionState` belongs to the thread that called it.
- What 578 found about it is in `specs/578-sftp-yes-to-all-no-sleep/research.md`, section 3, with its probe seam for debug builds. A newer notebook on battery (*Modern Standby*) ends such a request some minutes after the screen went off.
- A real sleep is not driven on the maintainer's computer; a line for it goes to the release checklist.
- Not part of this item: FTP, packing and unpacking, the other plug-ins. SFTP stays as it is.

## Log

- 2027-01-02 — created (source manual)
- 2027-01-02 — edited Notes
- 2027-01-02 — edited Decisions
- 2027-01-02 — moved to Next position 1
- 2027-01-02 — verified at 416ea215f: confirmed at 416ea215f: no power request anywhere in the core, the progress dialog starts the only worker
- 2027-01-02 — run started, feature 579

---
title: Git Client: a held question dropped at a tab close leaves a pull stash unannounced
type: bug
status: open
severity: 3
area: git-client
source: review:455
who: agent
created: 2026-12-07
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Git Client: a held question dropped at a tab close leaves a pull stash unannounced

## Problem

Since feature 455 (review round 2) a Git Client question that comes after a command (a pull
whose branches diverged, a rejected push, a checkout that needs a stash, a forced branch delete,
Reset's list of lost files) waits while another box, menu or question of the Git window is open
(`CGcFrame::WhenNoModal`, the held calls run by timer 10). The queue has four edges:

1. **A pull stash left unannounced (severity 3).** A pull with *Stash* on, diverged branches and
   no pull mode configured: its `After` returns "handled" and holds `GcPullDivergedAsk`, so the
   run is acknowledged and its message (`IDS_E_STASHKEPT`) is not shown. When the held question
   never runs - its tab was closed meanwhile (`ActivateTabById(id, true)` returns nothing) or the
   window was closed (`HeldCalls` dropped at `WM_DESTROY`) - nothing pops the stash and nothing
   says so: the user's changes are only in the stash entry `Tandem Commander: ... #<token>`.
   Nothing is lost, but nothing tells the user where the changes went.
2. **Held calls run during a close (severity 2).** After `WM_GC_CLOSEALL` cancels the open box,
   timer 10 (200 ms, repeating) can fire before timer 9 (100 ms, one-shot) closes the window: a
   held question flashes, `OpenPathDone` adds a tab or asks its trust question, a Reset whose
   question is not needed starts its job. An unattended close should act only on what was
   decided at the question (080 / 088).
3. **Force push and the Merge / Rebase answer are not held (severity 2).** In `GcPushRejectedAsk`
   only the Pull answer is wrapped in `WhenNoModal`; the force-push answer posts `GcForcePush`,
   whose question lists the commits that would be lost, and can open over another tab's
   question when the next held call opens a box. `GcPullDivergedAsk`'s posted `GcRunPull` has
   the same shape. Both carry their `TabId`, so they act on the right repository.
4. **A close during the ownership question's Trust (severity 1).** `WM_GC_CLOSEALL`'s `IDCANCEL`
   is handled inside `GcPumped` of the dialog's `Validate`; `Validate` then still may run
   `config --global --add safe.directory` and the dialog ends with "trusted". The user had
   chosen Trust. `GcPumped` also has no time limit and ignores input while it waits.

## Evidence

Review round 3 of feature 455 (`specs/455-git-client-audit/fix-log.md`, *Review*, round 3), at
`f3e29b76`, by reading the code (no probe):
- point 1: `GcPullAfter` and `GcPullDivergedAsk` in `src/plugins/gitclient/gccommands.cpp`, the
  run's acknowledgement in `FinishRun` (`src/plugins/gitclient/gcprogress.cpp`), `HeldCalls`
  cleared at `WM_DESTROY` (`src/plugins/gitclient/gcframe.cpp`);
- point 2: the `WM_TIMER` handler of timers 9 and 10 in `gcframe.cpp`;
- point 3: `GcPushRejectedAsk`, `GcForcePush` in `gccommands.cpp`;
- point 4: `GcOwnershipDialog` in `src/plugins/gitclient/gcdialogs.cpp`, the form loop in
  `src/plugins/gitclient/gcform.cpp`.

## Expected

- A held question that cannot run takes its Cancel branch: a held diverged-pull question pops
  its stash (or shows `IDS_E_STASHKEPT`) when its tab or window is gone.
- No held call runs once a close was requested (`WM_GC_CLOSEALL`, unattended close).
- The force-push and the Merge / Rebase answers wait like the Pull answer (`WhenNoModal`).
- The ownership dialog's `Validate` stops after a close request.
- A probe row each where it can be driven on the hidden desktop (the slow-git wrapper of
  `specs/455-git-client-audit/probe/probe455_lib.ps1`: a pull ending inside an open menu, then
  the tab closed), failing before and passing after.

## Notes

All four come from one review round with severity 1-3 only; by the maintainer's rule such a
round sends its findings to the Inbox and the run closes.

## Log

- 2026-12-07 — created (source review:455)
- 2026-12-07 — related item git-client-audit-stabilization done in feature 455
- 2026-12-07 — review round 4 (2026-12-07): points 1-3 fixed by commit 8d697196 (ClosingAll stops held calls, a pull stash of a closed or busy tab is announced, force push and Merge/Rebase answers wait in WhenNoModal); point NOTE-3 stays in git-client-review-round-4-leftovers-cut-output-temp-copies; close is the maintainer step
- 2026-12-13 — moved to Next

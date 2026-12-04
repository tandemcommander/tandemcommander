# 451 — Data model

Everything is in memory; nothing new is stored on disk except one option (`ShowProgressWindow`).

## CGcOpRun — one running operation (`gcprogress.h`)

Shared by the UI thread and the job's worker (`std::shared_ptr`). Fields written by the worker
are guarded by `Lock` (an SRW lock); everything else is UI-thread only.

| Field | Written by | Meaning |
|---|---|---|
| `TabId` | UI | the repository tab, 0 = a clone (frame-owned) |
| `OpId` | UI | `IDS_OP_*` (the operation's name) |
| `Repo` | UI | the repository's display name (tab title) or the clone target |
| `Subject` | UI | a pull `origin/main → main`, a push `main → origin/main`, a fetch the remote it contacts (`origin`, `all remotes`), a clone `D:\src\x` (may be empty) |
| `IconId` | UI | `IDR_GCI_*` of the operation |
| `Steps` | UI (titles / classes), worker (states) | `CGcRunStep` list (below) |
| `Current` | worker | index of the running step, -1 before the first |
| `Next` | worker | the step the worker starts next: one after the last ended step (review round 2: `CanCancel` decides by it when no step runs) |
| `Snap` | worker | `CSalGitProgressSnap`: phase kind / name / server flag, percent, done, total, amount, rate, `LastChangeTick`, `LastOutputTick` |
| `Out` | worker | `CSalGitOutputBuffer` (500 lines, redacted, `HasMessage`) |
| `Dirty` | worker | counter, incremented on every change |
| `Cancel` | UI | the shared `CGcCancel` of the run |
| `Watch` | worker | the current step's `CGcRunWatch` (job handle) for D8 |
| `State` | UI | `Running`, `Stopping`, `Succeeded`, `Failed`, `Cancelled` |
| `StartTick`, `EndTick` | UI | `GetTickCount64` |
| `UserHidden` | UI | the user sent the window to the background (or the option is off) |
| `Interacted` | UI | the user focused, scrolled or expanded the output: no auto-close |
| `ShownTick` | UI | when the window became visible (minimum time, auto-close) |
| `Headline`, `StashNote` | UI | the failure headline and the kept-changes note |
| `Acknowledged` | UI | the error view / band was closed: the run can be dropped |
| `Wnd` | UI | `CGcProgressWnd*` or null |

### CGcRunStep

| Field | Meaning |
|---|---|
| `Title` | text in words (`Stash local changes`, `Download changes from origin`, …) |
| `Class` | `gccRead` / `gccNetwork` / `gccWrite`: cancellable unless `gccWrite` |
| `Restores` | runs also after a cancel or a network failure (stash pop) |
| `State` | `Pending`, `Running`, `Done`, `Failed`, `Skipped` (never started), `Stopped` (ran, ended by Cancel) |
| `NoCancelReason` | `IDS_PW_NOCANCEL` or `IDS_PW_NOCANCEL_PULL` (one-step pull) |

### State transitions

```text
Running --cancel request (current step cancellable)--> Stopping
Running|Stopping --job completion--> Succeeded | Failed | Cancelled
Cancelled|Succeeded --after the display time / when the user closes--> (dropped)
Failed --user closes the error view or the strip's error panel--> (dropped)
```

A cancel request on a write step is never accepted: the button is disabled and the strip offers
none, so the state stays `Running`. A cancel that arrives after the worker finished does not change
the outcome: the outcome is the result's (`CGcResult::Cancelled` is set only when the process was
ended by the request).

Step states: `Pending → Running → Done | Failed | Stopped` (`Stopped`: Cancel ended its process).
When the run is cancelled or a network step failed, the remaining non-`Restores` steps become
`Skipped`, and a `Restores` step still runs. A step that is skipped by its own rule is `Skipped`
too: a pop finding no stash of the token.

### CGcJobStep::Prepare (added in implementation)

Optional; runs on the worker just before the step, with the repository context. It may replace the
step's arguments (step B of the two-step pull is decided after its fetch, contracts/git-steps.md §6)
and returns false with Git's or the plug-in's message to fail the step: the rest then runs as after
a cancel (only `Restores` steps). Step A of the pull uses it too: it checks, at the moment the pull starts, that the branch
the plan was made for is still checked out and, for a rebase without autostash, that the tree is
clean (the plan itself used the tab's last refresh). A cancel that arrives while a step is
prepared is honoured before the step starts (`Skipped`).

## Window visibility (pure: `CSalGitProgressTiming`)

Inputs: `now`, `StartTick`, `ShownTick`, `State`, `UserHidden`, `Interacted`, `HasMessage`,
`OptionOn`, `TabActive`, `FrameForeground`.

| Decision | Rule |
|---|---|
| strip visible | `now - StartTick >= 400 ms`, or the run ended with a result to show |
| window should be visible | `OptionOn && !UserHidden && TabActive && State in {Running, Stopping} && now - StartTick >= 1500 ms`; for `Failed`: `TabActive && FrameForeground`; for `Succeeded` / `Cancelled`: only if it was already visible |
| auto-close | `State in {Succeeded, Cancelled} && visible && now - max(ShownTick, EndTick) >= 1500 ms && !Interacted && !(Succeeded && HasMessage)` |
| silence note | `State == Running && now - LastOutputTick >= 15000 ms` (counts on) |
| waiting-in-another-window probe | network or read step, `now - LastOutputTick >= 1000 ms`, once a second |

## CGcRunWatch (`gcprocess.h`)

A duplicated job handle of the running Git process, published by `GcRun` after the process
starts and cleared before `GcRun` returns. It is guarded by a lock, and the UI timer only queries
it.

## Options

`CGcOptions::ShowProgressWindow` (BOOL, default TRUE), stored like the other options.

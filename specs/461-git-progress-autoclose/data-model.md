# Data model: 461

## CGcOpRun (one user-started operation; `gcprogress.h`)

Kept from 451: `State` (`sgrsRunning` → `sgrsStopping` → `sgrsSucceeded | sgrsFailed |
sgrsCancelled`), `StartTick`, `EndTick`, `Held`, `HasMessage`, `Acknowledged`, `Wnd`, outcome
fields.

| Field | Change | Meaning |
|---|---|---|
| `Asked` | new | a question for the person during the run (sign-in, a follow-up question, a window of Git's own) |
| `Kept` | new | decided in `FinishRun` for a success: `SalGitSuccessKept(autoClose, Asked, HasMessage, RanLong)` |
| `AutoClosed` | new | the success was closed by the auto-close (status-bar note for 4 s) |
| `WaitingBg` | new | the run waits for the tab's background fetch to end (deferred start) |
| `Interacted`, `Hover`, `UserHidden`, `VisibleSince` | removed | no longer inputs (FR-005, FR-020) |
| `WasVisible` | removed | nothing used it once the decision stopped depending on the time the window was visible |

State of the end view:

```
running ──(0.3 s)──► window + veil
   │
   ├── success, not kept ──► Acknowledged + AutoClosed (window destroyed, lock released, note 4 s)
   ├── success, kept ──────► end view until Close / Esc / close box ──► Acknowledged
   ├── cancelled ──────────► end view until closed ──► Acknowledged
   └── failed ─────────────► error view until closed (or the operation's own question: Acknowledged)
```

## Repository lock (`CGcTabRepo`, derived)

`locked = BusyOp != 0 || (Run && !Run->Acknowledged)` (`SalGitRunLocks`). The veil shows while
`SalGitVeilWanted(locked, ended, held, now, start)`: locked and (ended, held, or running ≥ 0.3 s).
New field `DeferredStart` (`std::function<void()>`): the job's start, waiting for the background
fetch.

## Options (`CGcOptions`)

| Value | Change | Default |
|---|---|---|
| `AutoCloseProgress` (BOOL, registry DWORD `AutoCloseProgress`) | new | TRUE (missing = TRUE) |
| `ShowProgressWindow` | removed (not read, not written; a stored value stays unused) | — |

## Tab strip item (`CGcTabItem`)

| Field | Change | Meaning |
|---|---|---|
| `Waits` | new | a kept result (success or cancel) of the tab waits to be seen: the Info icon |

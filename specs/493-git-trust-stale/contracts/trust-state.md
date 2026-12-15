# Contract - the shared trust state of a Git Client tab (internal, feature 493)

1. Every repository tab owns exactly one `CGcTrustLive`; `CGcTabRepo::Ctx()` always passes it, and
   `CGcRepoCtx::Make` puts it into every `CGcRun` it builds (`CGcRun::Trust`).
2. `GcRun` calls `GcTrustCheckRun(run)` before anything else when `run.Trust` is set; after it, the
   run's `Untrusted` and `Neutralize` reflect the state's current decision (a run built trusted
   becomes untrusted; an untrusted run is never made trusted by the state).
3. The trust scan's own runs never carry a state.
4. Only `SalGitTrustRescanned` (scan) and `SalGitTrustAccept` (*Trust*) change the state's decision, and `SalGitTrustOwnWrite` (review 1): after the Git Client's own change at the user's
   command (*Enable LFS for this repository*, Git Credential Manager for this repository) a trusted
   tab stays trusted only when every new finding is exactly what the change writes - a hook only
   with git-lfs's own text (`SalGitIsLfsHookText`, review 2); a tab not trusted before never becomes
   trusted by it.
5. A change the window shows increments `Serial` and posts `WM_GC_TRUSTCHANGED(tab id)`; the window
   copies the state into the tab and updates its band.
6. Code reading the decision from a context uses `CGcRepoCtx::IsUntrusted()`, never the field alone.

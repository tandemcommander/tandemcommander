# Tasks: The Git Client's trust decision follows a configuration changed in an open tab

**Input**: `specs/493-git-trust-stale/` (spec.md, plan.md, research.md, data-model.md, contracts/trust-state.md)
**Tests**: required by the project (pure rule in saltests, GUI probe) - FR-011, SC-001..003.

## Phase 1: Setup

- [X] T001 Start `specs/493-git-trust-stale/fix-log.md` with the measurement before (probe493 result_before.txt, 5 FAIL)

## Phase 2: Foundational (blocks every story)

- [X] T002 Add `CSalGitTrustState`, `SalGitTrustRescanned`, `SalGitTrustAccept` to `src/common/salgitrules.h` (research R3)
- [X] T003 [P] Add saltests checks `TestGitTrustState493` in `src/saltests/git493_tests.inc` and register them in `src/saltests/saltests.cpp`; show that a rule written as at main (no drop) fails them
- [X] T004 Extend `CGcTrustLive` in `src/plugins/gitclient/gcgit.h` to the shared state of every tab (state, serial, scan context, watch list, stamp, owner window and tab id, scan lock); `CGcRepoCtx::IsUntrusted()`; `Make()` sets `CGcRun::Trust` and applies the state
- [X] T005 Add `std::shared_ptr<CGcTrustLive> Trust` (forward-declared) to `CGcRun` in `src/plugins/gitclient/gcprocess.h`; call `GcTrustCheckRun(run)` at the top of `GcRun` in `src/plugins/gitclient/gcprocess.cpp`
- [X] T006 In `src/plugins/gitclient/gcgit.cpp`: `GcTrustScan` records a watch list (configuration files, hooks folders, `.git\modules` folders, each stamped before it is read); `GcTrustStamp` computes the stamp text (SHA-256 up to 1 MiB, metadata above); `GcTrustCheckRun` (compare, rescan under the scan lock, apply `SalGitTrustRescanned`, post `WM_GC_TRUSTCHANGED`, apply the decision to the run, cancel rule R4); `GcTrustRecheck` for every tab (full scan when `Rescan`)
- [X] T007 Expose `GcSha256` from `src/plugins/gitclient/gccred.cpp` (declared in `gccred.h`) or add a cached-provider digest helper in `gcgit.cpp`

## Phase 3: User Story 1 - a key added to a trusted tab never runs silently (P1)

**Independent test**: probe rows FSM-TRUSTED, HOOK-TRUSTED, KEEP-TRUSTED.

- [X] T008 [US1] `GcAddRepoTab` in `src/plugins/gitclient/gcdialogs.cpp`: every tab gets its state (trusted value = stored value, findings, switched-off keys, `Rescan`), its watch list and first stamp from the opening's scan (the open worker's scan returns them: `GcOpenWithSafeDir` and the restore path in `gcframe.cpp`)
- [X] T009 [US1] `CGcTabRepo::Ctx()` in `src/plugins/gitclient/gcframe.h` always passes the state; add `WM_GC_TRUSTCHANGED` (gcframe.h) and its handler + a `SyncTrust` of the tab (copy `Untrusted`, `Findings`, `Neutralize`; `UpdateBanner`) in `src/plugins/gitclient/gcframe.cpp`, also at each refresh completion
- [X] T010 [US1] Replace reads of `ctx.Untrusted` in worker code with `ctx.IsUntrusted()` (`gcgit.cpp` status, `gcops.cpp` hooks, `gcsignin.cpp`)
- [X] T011 [US1] Probe property `TcGit.Untrusted` of the active tab in `src/plugins/gitclient/gcframe.cpp` (removed with the others at destroy)

## Phase 4: User Story 2 - a tab opened safely switches off what appears later (P1)

**Independent test**: probe row FLT-SAFE.

- [X] T012 [US2] Verify the untrusted path of `GcTrustCheckRun` switches off new keys for tabs without includes and keeps the 455 full rescan for tabs with includes (probe row FLT-SAFE; 455 probe a)

## Phase 5: User Story 3 - Trust shows the current findings, stores what it showed (P2)

**Independent test**: probe rows FSM-TRUSTBTN, FLT-TRUSTBTN, FLT-TRUST, FLT-RUNS.

- [X] T013 [US3] `CM_B_TRUST` in `src/plugins/gitclient/gccommands.cpp`: sync first, list the state's current findings, on *Trust* call `SalGitTrustAccept` with the shown set's value, store that value, sync, refresh; stays untrusted when the set changed meanwhile
- [X] T014 [US3] The band in `gcframe.cpp` offers *Trust* whenever the tab is untrusted (also with no current finding)

## Phase 6: Polish

- [X] T015 Build (`build.cmd`), `saltests`, encoding guard; probe493 after (all PASS), probe483 and probe455_a regression
- [X] T016 Measure the cost of the check (SC-004): refresh timings of a repository with submodules, before/after, in fix-log.md
- [X] T017 fix-log.md complete (before/after, commands, findings on the way)

## Dependencies

T002 → T003; T004/T005/T007 → T006 → T008..T014 → T015..T017. US1 before US2/US3 (same state).

## Implementation strategy

One feature: foundation, then the three stories in order, then verification.

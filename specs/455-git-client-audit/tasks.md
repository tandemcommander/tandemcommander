# Tasks: Git Client stabilization (455)

**Input**: `specs/455-git-client-audit/` - spec.md, plan.md, research.md, data-model.md,
contracts/, quickstart.md
**Tests**: required (FR-X1, maintainer decision 3): every finding id gets a test that fails at
`e71249a0` and passes after - saltests in `src/saltests/git455_tests.inc` or a row of
`specs/455-git-client-audit/probe/probe455.ps1`. Each story writes its tests first.

Paths: `GC` = `src/plugins/gitclient/`, `CM` = `src/common/`, `ST` =
`src/saltests/git455_tests.inc`, `PR` = `specs/455-git-client-audit/probe/probe455.ps1`.

## Phase 1: Setup

- [X] T001 Create `ST` (header, includes of the salgit headers, `TestGit455()` calling the
  per-story functions) and include it in `src/saltests/saltests.cpp` after `git452_tests.inc`,
  with the call next to `TestGitPage452()`'s call
- [ ] T002 Create `PR` skeleton from `specs/449-git-client-plugin/probe/probe_i4.ps1`: fixtures
  under `C:\tc455_probe`, `GIT_CONFIG_GLOBAL` fixture file, registry backup / restore, saved
  tabs neutralised, a marker-program helper (a `.cmd` writing a marker file), the slow-git
  wrapper (a `git.exe` compiled by the probe with `Add-Type -OutputType ConsoleApplication`:
  runs the real Git with the same arguments and inherited standard handles, sleeps first when
  the arguments match `TC455_SLOW_MATCH`, logs each call with its folder to `TC455_SLOW_LOG`),
  `Row` per finding id, exit code = FAIL rows
- [ ] T003 Build the negative-control plug-in from `e71249a0` in a worktree under the
  scratchpad (gitclient project only) and record its path in `specs/455-git-client-audit/fix-log.md`

## Phase 2: Foundational (shared by several stories)

- [X] T004 Global options in `GC/gcprocess.cpp` `GcGlobalOptions` from a pure list
  `SalGitGlobalConfigArgs()` in `CM/salgitrules.h` adding i18n.commitEncoding /
  i18n.logOutputEncoding = UTF-8 and diff.srcPrefix=a/ / diff.dstPrefix=b/ (O3, O6); saltests
  in `ST`
- [X] T005 `CGcJob::TabId` and `GcRunJob` targeting `f->TabById(job.TabId)` in `GC/gcops.h`,
  `GC/gcops.cpp`; `CGcFrame::ActivateTabById` in `GC/gcframe.h` / `GC/gcframe.cpp` (T1 base)

## Phase 3: User Story 1 - an untrusted repository runs none of its programs (P1)

Independent test: `PR` rows S1-FSMONITOR, S1-FILTER, S2-EXT, S2-CRED, S3-LAZY, S6-UPSTREAM; saltests
`TestGitTrust455`.

- [X] T006 [US1] saltests (failing first) in `ST`: program keys of S2 (each key flagged,
  harmless values not), `SalGitNeutralizeArgs` protocol values, `SalGitReadGuardArgs` (S3),
  hook values in the hash (S4), `SalGitRedact` of a user-only URL (S5), `SalGitParseGitlinks`
  (S1), LFS name refusal (S6)
- [X] T007 [US1] `CM/salgitrules.h`: extend `SalGitIsProgramKey` (S2), protocol neutralization,
  `SalGitReadGuardArgs`, scan-marker findings; `CM/salgitparse.h`: `SalGitParseGitlinks`,
  `SalGitRedact` user-info (S5)
- [X] T008 [US1] `GC/gcgit.cpp` `GcTrustScan`: gitlinks → submodule Git folders (untrusted
  rev-parse), their config and hooks, recursive with caps, fail-closed markers, hooks folder of
  `core.hooksPath`, hook size:time values (S1, S4)
- [X] T009 [US1] `GC/gcprocess.cpp` `GcFullArgs`: read guard list, `protocol.ext.allow=never`
  when untrusted; `--ignore-submodules=dirty` for untrusted status / work-tree diff in
  `GC/gcgit.cpp` / `GC/gcviews.cpp` (S1, S3)
- [X] T010 [US1] Trust question rows for scan markers / submodule keys in `GC/gcdialogs.cpp`
  (texts of `contracts/strings-455.md`)
- [X] T011 [US1] S6: `lfs track/untrack` refusal of a leading `-`, `branch
  --set-upstream-to=<full ref> --end-of-options` in `GC/gccommands.cpp`; `GcRunVersion` folder
  and ceiling, non-inheritable pipes in `GC/gcprocess.cpp`
- [ ] T012 [US1] `PR` rows S1-FSMONITOR, S1-FILTER, S2-EXT, S2-CRED, S3-LAZY, S6-UPSTREAM,
  S6-LFSCWD, S6-PIPES; S4 / S5 / the LFS refusal by the saltests of T006

## Phase 4: User Story 2 - nothing the user made is thrown away silently (P1)

Independent test: `PR` rows D1..D10; saltests `TestGitData455`.

- [X] T013 [US2] saltests in `ST`: `SalGitResetLostUntracked` (D3), `SalGitPartialRefusal`
  context 0 / rename / combined (D4, D8, O4), `SalGitUndoIndexGate` (D9)
- [X] T014 [US2] pure rules in `CM/salgitrules.h` / `CM/salgitpatch.h` for T013
- [X] T015 [US2] Discard / Remove leave out or refuse submodules with messages; every restore
  step `--no-recurse-submodules` in `GC/gccommands.cpp`, `GC/gcops.cpp` (D1, D2)
- [X] T016 [US2] `GcPathsLostByReset` uses the rule with `ls-tree -r --name-only -z` in
  `GC/gcops.cpp` / `GC/gccommands.cpp` (D3)
- [X] T017 [US2] diff window refusals (context 0, rename) in `GC/gcdiffwnd.cpp` (D4, D8)
- [X] T018 [US2] Unstage All `reset -q -- .` in `GC/gccommands.cpp` (D5)
- [X] T019 [US2] Undo of an index op restores only the changed paths from IndexBefore; gate;
  `index.lock` retry of `GcWriteIndexTree`; checkout undo with `switch` in `GC/gcops.cpp`
  (D6, D9, D10)
- [X] T020 [US2] intent-to-add discard as a new file in `GC/gccommands.cpp` (D7)
- [ ] T021 [US2] `PR` rows D1-SUBMODULE, D2-SUBMODULE, D3-RESETHARD, D4-CONTEXT0,
  D5-UNSTAGEALL, D6-SPARSE, D7-ITA, D9-LOCKED, D10-UNDOCHECKOUT

## Phase 5: User Story 3 - every action acts on the chosen repository and files (P1)

Independent test: `PR` rows T1-FORCEPUSH, T1-DIVERGED, T2-MODAL, T3-REFRESH; saltests
`SalGitRestoreSelection`.

- [X] T022 [US3] saltests for `SalGitRestoreSelection` in `ST`; rule in `CM/salgitrules.h`
- [X] T023 [US3] follow-ups capture their tab id, activate it, set `job.TabId`
  (`GcPullAfter`, push follow-ups, forced delete, commit + push, stash pop) in
  `GC/gccommands.cpp` (T1)
- [X] T024 [US3] diff window refuses actions while a modal is open; commands re-check the
  tab after their question in `GC/gcdiffwnd.cpp`, `GC/gccommands.cpp` (T2)
- [X] T025 [US3] selection kept by key in `RebuildStatusLists`, cleared on `ActivateTab` in
  `GC/gcframe.cpp` / `GC/gcviews.cpp` (T3)
- [ ] T026 [US3] `PR` rows T1-FORCEPUSH, T1-DIVERGED, T2-MODAL, T3-REFRESH

## Phase 6: User Story 4 - no operation hangs or crashes the program (P2)

Independent test: `PR` rows P1-VIMDIFF, P2-HOOK, P4-UNATTENDED, P5-DETACHED, P8-BIGDIFF; saltests
`SalGitTerminalMergeTool`, `SalGitCutAtChar`.

- [X] T027 [US4] saltests and rules: `SalGitTerminalMergeTool`, `SalGitCutAtChar` in `ST`,
  `CM/salgitrules.h`
- [X] T028 [US4] merge tool refusal and cancellable step in `GC/gccommands.cpp`,
  `GC/gcops.h`, `GC/gcprogress.cpp` (P1)
- [X] T029 [US4] reader join with timeout + `CancelSynchronousIo`; clear kill-on-close at a
  normal end; job registry and forced release; `CGcRun::Exe`; stderr line cap in
  `GC/gcprocess.cpp`, `GC/gcprocess.h`, `GC/gitclient.cpp` (P2, P3, P5, P9)
- [X] T030 [US4] `SetWindowClosesUnattended` bookkeeping for the frame and diff windows;
  unattended release cancels reads; background fetch waited for at close in `GC/gcframe.cpp`,
  `GC/gcdiffwnd.cpp`, `GC/gitclient.cpp` (P4, P6)
- [X] T031 [US4] move Git runs off the window thread (autostash check, `--contains`,
  `rev-list --count`, `config --list`, ownership discoveries) in `GC/gccommands.cpp`,
  `GC/gcdialogs.cpp` (P7)
- [X] T032 [US4] diff `OutLimit` 32 MiB + too-large notice; `CGcModalScope` around shell
  calls; history load cancel; menu text cut; gitdir file read whole in `GC/gcviews.cpp`,
  `GC/gcdiffwnd.cpp`, `GC/gccommands.cpp`, `GC/gcdarkmenu.cpp`, `GC/gcgit.cpp` (P8, P9)
- [ ] T033 [US4] `PR` rows P1-VIMDIFF, P2-HOOK, P3-FORCED, P4-UNATTENDED, P5-DETACHED,
  P6-BGFETCH, P7-RESETCOUNT, P7-AMEND, P7-PULLCFG, P7-AUTOSTASH, P7-OWNERSHIP, P8-BIGDIFF,
  P9-DETECT, P9-HISTCANCEL, P9-GITDIR, P9-SHELLSCOPE (research.md P3-P9) using the slow-git
  wrapper of T002 and the slow transport of `specs/451-git-operation-progress/probe/slow_transport.py`

## Phase 7: User Story 5 - Git's messages and data are read correctly (P2)

Independent test: saltests `TestGitOutput455`; `PR` rows O3-ENCODING, O6-PREFIX.

- [X] T034 [US5] saltests in `ST`: `SalGitErrorMessage` (O1), graph modes and lane cap (O2),
  combined diff (O4), NUL-separated log / stash with RS bytes (O5)
- [X] T035 [US5] `CM/salgitparse.h` `SalGitErrorMessage`, log / stash splitters; `CM/salgitgraph.h`
  modes and cap; `CM/salgitpatch.h` combined diff
- [X] T036 [US5] `GC/gcprocess.cpp` `CGcResult::Message` uses the rule; `GC/gcviews.cpp` /
  `GC/gcgit.cpp` history and stash with `-z`, graph mode from the view (O1, O2, O5)
- [ ] T037 [US5] `PR` rows O3-ENCODING, O6-PREFIX

## Phase 8: User Story 6 - Git operations do what Git would do (P2)

Independent test: saltests `TestGitOps455`; `PR` rows G1..G8.

- [X] T038 [US6] saltests in `ST`: `SalGitSequencerKind` (G1), pull target (G2, G3), push
  defaults (G4), `SalGitRemoteBranchFromTracking` (G7)
- [X] T039 [US6] rules in `CM/salgitrules.h` / `CM/salgitprogress.h` for T038
- [X] T040 [US6] sequencer state and continue step (G1); dialog pull target (G2, G3); push
  defaults (G4); `--cleanup=strip` (G5); tag `--cleanup=whitespace` (G6); remote delete map
  (G7); checkout of a typed commit, rebase on detached HEAD, stash with nothing, pull with a
  gone upstream (G8) in `GC/gccommands.cpp`, `GC/gcgit.cpp`, `GC/gcdialogs.cpp`, `GC/gcops.cpp`
- [ ] T041 [US6] `PR` rows G1-SEQUENCER, G2-TAGNAME, G3-LOCALUPSTREAM, G4-PUSHDEST,
  G5-MERGEMSG, G6-TAGHASH, G7-REFSPEC, G8-CHECKOUTSHA, G8-STASHNOTHING, G8-REBASEDETACHED,
  G8-PULLGONE

## Phase 9: User Story 7 - the main window and the system see what the Git Client did (P3)

Independent test: saltests `TestGitIntegration455`; `PR` rows H1-SUBST, H2-OWNERSHIP,
H4-SUBSTFOCUS.

- [X] T042 [US7] saltests in `ST`: `SalGitPanelTop` (H1), `SalGitHasValue` (H2),
  `SalGitTempFolderName` (H3), `SalGitDedupeRecent` (H5); rules in `CM/salgitrules.h`
- [X] T043 [US7] `OpenedFrom` and panel refresh for both spellings (H1); ownership flow opens
  the top, no duplicate `safe.directory` (H2); unique temp folders (H3); focused-folder identity
  (H4); recent de-duplication (H5); diff title `SplSetWindowTitleW` (H6) in `GC/gcops.cpp`,
  `GC/gcdialogs.cpp`, `GC/gccommands.cpp`, `GC/gitclient.cpp`, `GC/gcconfig.cpp`,
  `GC/gcdiffwnd.cpp`
- [ ] T044 [US7] `PR` rows H1-SUBST, H2-OWNERSHIP, H4-SUBSTFOCUS, H6-TITLE (+ the source
  check); H3 / H5 by the saltests of T042

## Phase 10: Polish and cross-cutting

- [X] T045 New strings in free slots of `GC/gitclient.rh2` and `GC/lang/lang.rc2`; the
  two-stage `.slt` refresh of stop-rules §2.13 for module gitclient
- [X] T046 `python tools/check_encoding.py --strict` TOTAL 0; `build.cmd full` BUILD SUCCEEDED;
  saltests 0 failed
- [ ] T047 `PR` on the after build (all rows) and on the negative-control plug-in (fixed rows
  FAIL); results in `specs/455-git-client-audit/probe/result_after.txt` / `result_before.txt`
- [ ] T048 Regression: 449 I1-I4, 451, 452 probes and `inventory.py`; results in the probe folder
- [ ] T049 `fix-log.md` *Proof* table: every finding id, its test, before / after

## Dependencies

Phase 1 → Phase 2 → stories. US1-US7 are independent of each other after Phase 2 (they touch
shared files - `gccommands.cpp`, `gcops.cpp` - so they run one after another, not in parallel).
Polish after all stories.

## Parallel opportunities

The saltests tasks (T006, T013, T022, T027, T034, T038, T042) are pure-header work and can be
written together; the probe rows of a story are added after its fix compiles.

## Implementation strategy

US1 (security) and US2 (user data) first - they carry the severity 6-9 findings; then US3 (T1,
severity 8); then US4-US7. Each story ends with a build, saltests and its probe rows.

# Tasks: Git Client - Push with tags pushes every new tag of the branch and says which

**Input**: `specs/507-push-tags-lightweight/` (plan.md, spec.md, research.md, data-model.md, contracts/push-tags.md, quickstart.md)
**Tests**: requested by the item (GUI probe) and the project (saltests for pure rules).

## Phase 1: Setup

- [X] T001 Start `specs/507-push-tags-lightweight/fix-log.md` with the measurement before (research R1-R4, the Git commands and results at `d0e6fec0`)
- [X] T002 Write the GUI probe `specs/507-push-tags-lightweight/probe/probe507.ps1` (rows T1-T6 of quickstart.md; registry backup / restore; fixture under the scratchpad; the saved tabs neutralised) and run it on the build of `main` (before) -> `probe/result_before.txt`

## Phase 2: Foundational (pure rules)

- [X] T003 Add `SalGitPushTagPlan` / `CSalGitPushTagPlan` / `SALGIT_PUSH_TAG_ARGS_BUDGET` and the line filter to `src/common/salgitrules.h` (contracts C1)
- [X] T004 Add `SalGitPushNewTags` to `src/common/salgitrules.h` (contracts C2)
- [X] T005 Add `sgfTagExists` to `CSalGitFailKind` and its rule (used only when no other rejected line) in `SalGitFailureHeadline`, `src/common/salgitrules.h`
- [X] T006 Write `src/saltests/git507_tests.inc` (`TestGit507`: the three forms and the budget edge, filter, `[new tag]` parsing incl. CRLF and remote echoes, headline kinds and precedence, `SalGitPushRejectedBehind` false for a tag clash; negative controls against the old rules) and include / call it in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - a tag made without a message reaches the remote (P1)

- [X] T007 [US1] Add `ReportsTags` to `CGcJobStep` (`src/plugins/gitclient/gcops.h`) and `CGcRunStep` (`src/plugins/gitclient/gcprogress.h`); copy it in `GcRunJob`'s plan builder (`src/plugins/gitclient/gcops.cpp`)
- [X] T008 [US1] Add `GcPushTagsStep` (the `Prepare` listing the tags and appending the plan's arguments, `IDS_E_PUSHTAGSTOOMANY`, Git's message on a failed / cut listing) to `src/plugins/gitclient/gccommands.cpp`; use it in `CM_PUSH` and `GcForcePush` instead of `--follow-tags` when a local branch is chosen
- [X] T009 [US1] `FinishRun` sets `CGcOpRun::TagsPushed` from `SalGitPushNewTags` for a run with a `ReportsTags` step and keeps the window; `GcPwNote` shows `IDS_PW_TAGSPUSHED` (+ `IDS_PW_TAGSMORE`, + the 461 message note) in `src/plugins/gitclient/gcprogress.cpp` / `gcprogress.h`
- [X] T010 [US1] Add `IDS_PW_TAGSPUSHED` 2192, `IDS_PW_TAGSMORE` 2193 to `src/plugins/gitclient/gitclient.rh2` and `src/plugins/gitclient/lang/lang.rc2`

## Phase 4: User Story 2 - a tag that cannot be pushed is reported (P2)

- [X] T011 [US2] `FinishRun`'s headline: `sgfTagExists` -> `IDS_E_PUSHTAGEXISTS`; counts as a result that proves the sign-in (457 rule) in `src/plugins/gitclient/gcprogress.cpp`
- [X] T012 [US2] Add `IDS_E_PUSHTAGEXISTS` 2194, `IDS_E_PUSHTAGSTOOMANY` 2195 to `gitclient.rh2` / `lang/lang.rc2`

## Phase 5: User Story 3 - the option says what it does (P3)

- [X] T013 [US3] Change `IDS_G_PUSH_TAGS` in `src/plugins/gitclient/lang/lang.rc2` to `Also push this branch's t&ags the remote does not have`

## Phase 6: Polish & cross-cutting

- [X] T014 Encoding guard `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [X] T015 Two-stage `.slt` refresh of module `gitclient` (stop-rules §2.13), pins in `translations/ui-overrides.json` where needed, `slt --verify`, `build.cmd full`
- [X] T016 `saltests.exe` -> `0 failed`
- [X] T017 Probe after the fix -> `probe/result_after.txt`, every row PASS or recorded NOT DRIVEN; the regression probe of 461's push rows (R4, 451 PUSH-FAIL) on the new build; FR-009: the quick-sync push, commit-and-push, *New Tag*'s push and *Push Tag* checked unchanged (their code untouched in the diff, recorded in fix-log.md)
- [X] T018 Record everything in `fix-log.md` (before / after, translations, findings on the way)

## Dependencies

T001 -> T002 (before the change). T003-T006 before T008-T009. T007 before T008/T009. T010-T013 before T015.
US1, US2, US3 are independent after Phase 2 (US2 needs T005; US3 only a string). Polish last.

## Parallel examples

- T003, T004, T005 in one header (sequential edits); T010 / T012 / T013 in the string files together.
- T006 can be written while T007-T009 are coded.

## Implementation strategy

MVP = Phase 2 + US1 (the tags reach the remote). US2 and US3 complete the item; all three land in this
feature.

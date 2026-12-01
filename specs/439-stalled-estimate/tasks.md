# Tasks: The backlog app says plainly when a run phase is over its usual time

**Input**: Design documents from `specs/439-stalled-estimate/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/progress-estimate.md, quickstart.md

**Tests**: requested by the spec (FR-008; the item's *Expected* names a unit test of `estimateProgress`).

All paths below are under `tools/backlog-app/`.

## Phase 1: Setup

- [X] T001 Start `specs/439-stalled-estimate/fix-log.md` with the measurement at `10bb40ce` (the script and its output, research R1)

## Phase 2: Foundational

- [X] T002 Add `PhaseOverrun` and the field `overrun: PhaseOverrun | null` to `ProgressEstimate`, null in the done / stopped and triage returns, in `packages/shared/src/runs/run-progress.ts`

## Phase 3: User Story 1 - a long phase no longer shows a frozen remaining time (P1)

**Goal**: past its expected length a time-measured phase reports the excess, the usual time after it, and a basis saying the estimate is exceeded.
**Independent test**: `npm test` - the review-3x case.

- [X] T003 [US1] Tests first in `packages/shared/test/run-figures.test.ts`: review at 3x its share (overrun 2x the share, phase `review`, remaining equals the later phases' usual time and differs from the stalled 11.5 min of today, basis contains "estimate exceeded" and not "own pace", `expectedEndMs = now + remaining`); the same run 10 min later (excess +600 s, remaining unchanged); the last phase (`merge`) overrunning (afterSeconds 0, basis without "after it"); no overrun (`overrun` null) without a known phase start, for implement with tasks, for a phase within its length, for a triage run and for a finished or stopped run
- [X] T004 [US1] Implement the overrun state in `estimateProgress` (`packages/shared/src/runs/run-progress.ts`): `phaseExpected = max(60, expectedBase x weight)`, overrun when the time in phase exceeds it, `afterSeconds` = expectedBase x the weights after the phase, remaining / expected total / expected end / basis per `contracts/progress-estimate.md`; update the file's header comment
- [X] T005 [US1] Show the overrun state in `packages/web/src/features/live/progress-header.tsx`: *Remaining* "<Phase> over by <d>", *Expected end* "usually <d> after <Phase> ends" (no clock time), the bar's `aria-valuetext`, and `RunSummaryLine` "<phase> over by <d>"
- [X] T006 [P] [US1] Component test `packages/web/test/progress-header.test.tsx`: `ProgressHeader` and `RunSummaryLine` rendered with an overrunning estimate show "over by" in the Remaining cell and "usually <d> after Review ends" as the expected end; within the estimate they keep "≈"

## Phase 4: User Story 2 - progress inside a phase moves until its usual length (P2)

**Goal**: the in-phase share reaches its 0.9 cap exactly at the expected length.
**Independent test**: estimates at 50 %, 90 % and 99 % of a phase's length increase strictly.

- [X] T007 [US2] Test in `packages/shared/test/run-figures.test.ts`: plan phase at 50 %, 90 %, 99 % of its expected length - strictly increasing fractions, no overrun; the existing "at most 90 % of its share" case still holds
- [X] T008 [US2] `phaseFraction = 0.9 x min(1, inPhase / phaseExpected)` in `packages/shared/src/runs/run-progress.ts` (done together with T004)

## Phase 5: User Story 3 - the run snapshot says the same (P3)

**Goal**: the item conversation's snapshot states the overrun in words.
**Independent test**: the snapshot of a live run in an overrunning review.

- [X] T009 [US3] Phase line of `buildLiveSnapshot` in `packages/server/src/chat/live-snapshot.ts` in the overrun state per the contract
- [X] T010 [US3] Test in `packages/server/test/insight.test.ts`: a live run in review lasting 3x its share - the phase line says "estimate exceeded", "over its usual time by", "after it", not "own pace"

## Phase 6: Polish

- [X] T011 `npm run check` in `tools/backlog-app` (typecheck, eslint, prettier, all vitest projects) green
- [X] T012 Repeat the measurement script (after) and the negative control (the new review-3x test against the estimator of `main`), record both in `fix-log.md`
- [X] T013 Rebuild the web bundle if the repository tracks `packages/web/dist` (check `git ls-files packages/web/dist`); otherwise note that the app builds it at start

## Dependencies

T001 -> T002 -> T003 -> T004/T008 -> T005, T006, T007, T009 -> T010 -> T011 -> T012 -> T013.
US2 and US3 depend on the estimator of US1 (one function); US3 is independent of the web.

## Parallel opportunities

T006 (web test) with T009/T010 (server) once T004 is done.

## Implementation strategy

MVP = US1 (estimator + dashboard). US2 is part of the same function; US3 is the snapshot text.

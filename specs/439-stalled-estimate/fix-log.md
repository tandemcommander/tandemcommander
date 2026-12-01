# Fix log - 439-stalled-estimate

Backlog item `backlog-app-remaining-time-estimate-stalls-when-a-phase-runs` (severity 2, tooling).
Maintainer decisions: none.

## Measurement before (at `10bb40ce`, on `main`)

Script `specs/439-stalled-estimate/probe/measure.ts` (`node specs/439-stalled-estimate/probe/measure.ts`; imports `estimateProgress` from
`tools/backlog-app/packages/shared/src/runs/run-progress.ts` by a `file:///` URL; median 7200 s of
40 closed runs; review started at 88 % of the median, i.e. on schedule), `node measure.ts`:

```text
review 0.5x weight: elapsed 113 min, 88 %, remaining 15.4 min, basis "median of 40 closed runs; own pace"
review 1x weight: elapsed 120 min, 93 %, remaining 9.3 min, basis "median of 40 closed runs; own pace"
review 2x weight: elapsed 134 min, 93 %, remaining 10.4 min, basis "median of 40 closed runs; own pace"
review 3x weight: elapsed 149 min, 93 %, remaining 11.5 min, basis "median of 40 closed runs; own pace"
review 4x weight: elapsed 163 min, 93 %, remaining 12.7 min, basis "median of 40 closed runs; own pace"
```

The defect is present and reachable: the live dashboard (`progress-header.tsx`, `progressOf` from
`run-dashboard.tsx`) and the item conversation's snapshot (`live-snapshot.ts`) both show this
estimate for every live item run.

Consumers of `remainingSeconds` / `expectedEndMs` / `basis` (grep over `packages/` and `e2e/`):
`progress-header.tsx` (`ProgressHeader`, `RunSummaryLine`), `live-snapshot.ts` (`buildLiveSnapshot`).
No e2e test reads these texts.

## Decisions

- Say plainly that the phase is over its usual time (the item's second option); no review-round
  counting (spec *Clarifications*, research R2).

## Analyze

- Pass 1: C1 MEDIUM (FR-007 triage / finished not tested for `overrun = null`) -> added to T003;
  I1 LOW (SC-003 expected an existing test to change; none does) -> reworded. Pass 2: no findings.

## Implementation

- T002/T004/T008 `run-progress.ts`: `PhaseOverrun` and `ProgressEstimate.overrun`; the in-phase
  share is `0.9 x min(1, inPhase / phaseExpected)` (reaches its cap exactly at the expected length);
  over it, `overrun = { phase, overSeconds, afterSeconds }`, remaining = `afterSeconds` (the later
  phases' usual time, a lower bound), basis `<phase> over its usual time by N min - estimate
  exceeded; at least M min after it (<history>)` (minutes rounded up; no "after it" for the last
  phase; never "own pace").
- T005 `progress-header.tsx`: *Remaining* "over by <d>" (warn colour) with "at least <d> after
  <Phase>", *Expected end* "not before HH:MM", the bar's spoken text and the summary line name the
  excess (`remainingText`).
- T009 `live-snapshot.ts`: the phase line says "no remaining time estimated: <basis>" (the basis
  already names the phase, the excess, the time after it and the history - repeating them risked
  the 300-character cut of the line; the contract was aligned).
- T003/T006/T007/T010 tests: shared 5 new cases, server 1, web 2 (new file
  `packages/web/test/progress-header.test.tsx`).
- A first version of the continuity test compared 90 % and 99 % of the phase: it passed on the old
  estimator by a floating-point hair (0.8999 < 0.9 cap) - a negative control that did not fail; now
  95 % / 99 %, which fails on the old code (0.243 = 0.243).
- T013: `packages/web/dist` is not tracked; `bin/start-backlog-app.sh` rebuilds the client when its
  sources' hash changes. Not rebuilt by hand (a running app may serve it); typecheck covers the web.

## Checks

- `npm run check` in `tools/backlog-app`: typecheck, eslint (one tsdoc `>` fixed), prettier, vitest
  36 files, 689 passed, 2 skipped (skipped before the change too), 0 failed.
- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)` (no product source changed).
- No product build / saltests / probe: the change is inside `tools/backlog-app` only.

## Measurement after (same script)

```text
review 0.5x weight: elapsed 113 min, 87 %, remaining 16.3 min, basis "median of 40 closed runs; own pace"
review 1x weight: elapsed 120 min, 93 %, remaining 9.3 min, basis "median of 40 closed runs; own pace"
review 2x weight: elapsed 134 min, 93 %, remaining 7.2 min, basis "review over its usual time by 15 min - estimate exceeded; at least 8 min after it (median of 40 closed runs)"
review 3x weight: elapsed 149 min, 93 %, remaining 7.2 min, basis "review over its usual time by 29 min - estimate exceeded; at least 8 min after it (median of 40 closed runs)"
review 4x weight: elapsed 163 min, 93 %, remaining 7.2 min, basis "review over its usual time by 44 min - estimate exceeded; at least 8 min after it (median of 40 closed runs)"
```

The excess grows 1:1 with the time in the phase; the remaining figure is the fixed lower bound of
the later phases (7.2 min = 6 % of 2 h), shown as "at least ... after Review" / "not before HH:MM".
At 0.5x the percentage is 87 % (was 88 %): the in-phase share now reaches its cap at the expected
length instead of at 90 % of it.

## Negative control

`main`'s `run-progress.ts`, `live-snapshot.ts` and `progress-header.tsx` copied over the branch's
files, `npx vitest run test/run-figures.test.ts test/insight.test.ts test/progress-header.test.tsx`:
8 failed (all 8 new tests) | 33 passed; the branch's files restored (`git status` showed only the
feature's changes).

## Review

### Review 1 (refute-first agent) - MUST 0, SHOULD 1, NOTE 4

The reviewer re-ran the measurement (identical before / after), replayed the real trace of run
20261130-175007 (feature 433): old estimator 93 % with 5 -> 12 min left from 17:41 to 19:28; new
"over" from 18:00, the excess rising to 88.7 min. Negative control in a copy under `%TEMP%`: all 8
new tests fail on `main`'s code. No maintainer decisions; no data-loss surface.

- SHOULD 1 (severity 2, fixed): the basis rounded the lower bound up ("at least 8 min" for 7 min 12 s)
  and showed "by 29 min" beside "over by 28 min 48 s". Now `minutes()` rounds down (at least 1): "by
  28 min", "at least 7 min after it". Tests updated (shared, server).
- NOTE 1 (severity 2, fixed): the in-time own-pace figure could be lower than the later phases' usual
  time, so the remaining time jumped up at the overrun (verify "≈ 9.8 min" -> "at least 21.6 min").
  Now a time-measured phase within its length never expects less than the rest of its usual length
  plus the later phases' usual time (`leastLeft`); the basis then adds "at least the usual time of the
  steps left". Continuous with the overrun state at the boundary. New test (a fast run in verify at
  99 % of its length: remaining >= the floor, not below the overrun figure at 101 %); without the floor
  the remaining is 1066 s against a floor of 1305 s - the test fails. Spec FR-007 amended (a
  clarification records it).
- NOTE 2 (accepted): phases with a small weight (selection, 144 s with a 2 h median) count as over
  their time after a few minutes - true by the weights; the weights are unchanged by this item.
- NOTE 3 (accepted): a run waiting for a usage limit reads "over by N" for hours - honest; the old
  figure claimed minutes.
- NOTE 4 (fixed): the FR-007 test now compares the values of triage, done and stopped runs too.

After the fixes: `npm run check` - 36 files, 690 passed, 2 skipped, 0 failed; the measurement:

```text
review 2x weight: ... remaining 7.2 min, basis "review over its usual time by 14 min - estimate exceeded; at least 7 min after it (median of 40 closed runs)"
review 3x weight: ... remaining 7.2 min, basis "review over its usual time by 28 min - estimate exceeded; at least 7 min after it (median of 40 closed runs)"
review 4x weight: ... remaining 7.2 min, basis "review over its usual time by 43 min - estimate exceeded; at least 7 min after it (median of 40 closed runs)"
```

### Review 2 (refute-first agent) - MUST 0, SHOULD 1, NOTE 3

The reviewer re-ran the measurement (identical), the negative controls in a copy (the floor
disabled: its test fails `1066.08 >= 1304.64`; minutes rounded up: two tests fail), and replayed the
last 40 closed item runs of `.agent-traces` through `main`'s and the branch's estimator.

- SHOULD 1 (severity 3, fixed): "at least" / "not before" were not bounds - the time after the phase
  is the later phases' share of the *median*, and about half of the runs are faster (on the 40 real
  runs "not before" was later than the real end in 43 % of selection overrun moments, 6 % in review).
  Now the texts say what it is: the basis "usually M min after it", the *Remaining* cell "usually
  <d> after <Phase>", *Expected end* "≈ HH:MM or later"; the floor of FR-009 is named "not below the
  usual time of the steps left". Spec (FR-002, FR-005, clarifications), contract, plan, research and
  tasks reworded; tests assert "usually" and the absence of "at least".
- NOTE 1 (accepted): the floor makes the remaining time jump up at implement (by tasks) -> verify
  (18 -> 36 min in a run uniformly twice as fast as the median); on the 40 real runs the new figure
  was closer to the real time left in all 32 cases with a jump (real verify + review take far more
  than their 0.30 share; the old own-pace figure said 5-10 min against a real 16-157 min). The phase
  weights look off (implement 0.38 too heavy) - outside this item; FR-009 promises continuity only at
  the overrun boundary.
- NOTE 2 (accepted): at the end of an overrun the next phase's own-pace figure can be higher than the
  usual time shown during the overrun (review -> close 7.2 -> 10.0 min) - consistent with "usually".
- NOTE 3 (information): the longest stall within a time-measured phase fell from 27-44 min to at most
  3.5 min in the reviewer's simulations; the mean error over the real runs is unchanged (47.4 -> 46.9
  min).

After the fixes: `npm run check` - first run 1 failed | 689 passed (an unnamed test; the summary only
was captured), then `npx vitest run` with no failure and `npm run check` again: exit 0, 36 files,
690 passed, 2 skipped. Recorded as a flake not reproduced in two later full runs. Measurement:
`review 3x weight: ... remaining 7.2 min, basis "review over its usual time by 28 min - estimate
exceeded; usually 7 min after it (median of 40 closed runs)"`. Encoding guard `TOTAL: 0 finding(s)`.

### Review 3 (refute-first agent) - MUST 0, SHOULD 1, NOTE 4

The reviewer re-ran the measurement (identical) and `npm run check` (exit 0, 690 passed); a negative
control in a worktree copy (7734e7ed's sources under HEAD's tests) failed 4 of 42 - the tests catch a
return to the old wording.

- SHOULD 1 (severity 3, fixed): *Expected end* "≈ HH:MM or later" still claimed a one-sided bound
  (on the last 40 real runs the real end came before it in 44 % of selection overrun minutes, 6 % in
  review; worst 42 min earlier). Now "usually ≈ HH:MM"; after the last phase (nothing follows)
  "when Merge ends". Spec FR-002 / FR-005 / US1 scenario 3, contract, plan, research, tasks aligned;
  the test requires "usually ≈" and rejects "or later" / "not before"; a new test covers the last
  phase.
- NOTE 1 (fixed): comments said "the least time left"; the variable `leastLeft` is now `usualLeft`.
- NOTE 2 (fixed): the garbled comment of `minutes()`.
- NOTE 3 (fixed): the bar's spoken text and the summary line now name the phase by its short title
  ("Review over by 28 min 48 s"), as the *Remaining* cell does; the basis and the snapshot keep the id.
- NOTE 4 (fixed with SHOULD 1): the last phase's end reads "when Merge ends".

After the fixes: `npm run check` exit 0 - 36 files, 691 passed, 2 skipped; measurement unchanged
(`review 3x ... usually 7 min after it`); encoding guard `TOTAL: 0 finding(s)`.

### Review 4 (refute-first agent) - MUST 0, SHOULD 1, NOTE 3

The reviewer re-ran the measurement (identical) and `npm run check` (exit 0, 691 passed); a negative
control (HEAD~1's sources under HEAD's tests) failed the two changed web tests.

- SHOULD 1 (severity 4, fixed): during an overrun *Expected end* "usually ≈ HH:MM" was now + 7 min 12 s
  at every moment - a clock time receding with the clock, the item's stall in another cell (13:15
  "usually ≈ 13:22", 14:00 "usually ≈ 14:07", ...). Now no clock time while a phase is over its
  usual time: *Expected end* reads "usually 7 min 12 s after Review ends" (the last phase "when Merge
  ends"); the *Remaining* cell reads only "over by <d>" (its "usually ... after Review" line moved
  into *Expected end*, no duplicate). Spec (US1 scenario 3, FR-002, FR-005), contract, plan, tasks
  aligned; the web test requires the exact texts.
- NOTE 1 (fixed): "at least 1 min" in `minutes()` said "by 1 min" beside "over by 36 s"; now "less
  than 1 min" under a minute (new shared test: review 1x + 36 s).
- NOTE 2 (process, recorded): the web test runs from the app root (`npx vitest run
  test/progress-header.test.tsx` in `tools/backlog-app`, as `npm run check` does); run inside
  `packages/web` it lacks the jsdom project ("document is not defined").
- NOTE 3 (not this run, recorded): `git worktree list` shows temporary worktrees left by reviewers of
  earlier features (`%TEMP%\rev325` ... `rev341r3\neg`, `rev414r5`, `rev414r6`); this run's reviewers
  removed theirs. Left as they are (another feature's leftovers; `git worktree prune` is the
  maintainer's call) - named in the closing report.

After the fixes: `npm run check` exit 0 - 36 files, 692 passed, 2 skipped; measurement unchanged;
encoding guard `TOTAL: 0 finding(s)`.

### Review 5 (refute-first agent) - MUST 0, SHOULD 0, NOTE 4

The reviewer re-ran the measurement (identical), `npm run check` (exit 0, 692 passed), negative
controls in worktree copies (the code before 7d92a548: 2 of 44 fail, exactly its two changed cases;
`main`'s sources: 10 of 44 fail - every new test), and a throwaway component walk rendering the head
and the summary line every 60 s (and every 1 s around the boundaries) from verify through review,
close and merge, on schedule, twice as fast and slow: during an overrun no combination of percentage,
*Remaining* and *Expected end* stayed the same from one minute to the next; *Expected end* carries no
clock time; the snapshot uses the same estimate.

- NOTE 1 (recorded, SC-002 narrowed): the overall 0.99 cap of the percentage holds the end of *merge*
  within its usual time (49 s identical in 1-s steps with a 2 h median; about 58 s with the real
  1.12 h median; about 2.5 min with the 3 h default) - today's behaviour, kept by FR-007; SC-002 now
  says it covers the phase's share and names this.
- NOTE 2 (fixed): the *Remaining* cell names the phase - "Review over by 28 min 48 s", as the summary
  line and the spoken text.
- NOTE 3 (fixed): the spec's clarification still said "at least 1" - now "less than 1 min" / hours.
- NOTE 4 (fixed): the basis wrote a long excess as "by 300 min"; `minutes()` now writes hours as the
  dashboard does ("by 6 h 57 min"; new assertion at 30x the review's length).

After the fixes: `npm run check` exit 0 - 36 files, 692 passed, 2 skipped; measurement unchanged;
encoding guard `TOTAL: 0 finding(s)`.

### Review 6 (refute-first agent) - MUST 0, SHOULD 0, NOTE 3

The reviewer re-ran the measurement (identical), `npm run check` (exit 0, 692 passed), the hours
formatting at 59 / 60 / 61 / 3599 / 3600 / 3660 / 36000 s (basis and dashboard agree), the snapshot's
worst line length (298 of 300 characters, nothing cut), and a negative control (HEAD~1's sources under
HEAD's tests: exactly the three assertions of 8816f9ec fail).

- NOTE 1 (severity 1, fixed): `formatDuration` rounds to the nearest second, `minutes()` cut the raw
  seconds - at 59.5-60 s the cell read "1 min 00 s" beside "less than 1 min". `minutes()` now rounds to
  whole seconds first (new assertion: 59.6 s -> "by 1 min"; without the rounding it reads "less than
  1 min" and fails).
- NOTE 2 (fixed): `plan.md` still called the usual time after the phase a lower bound, `quickstart.md`
  named the continuity test 90 % / 99 % and a scratch path - corrected. The *Implementation* and
  *Measurement after* sections of this log keep the first wording as history; the review sections
  record the current texts.
- NOTE 3 (accepted): the short title "Select" reads oddly as a phase name ("Select over by 3 min") -
  cosmetic; the short titles are the dashboard's step names.

After the fixes: `npm run check` exit 0 - 36 files, 692 passed, 2 skipped. These last two fixes (one
rounding line with its test, two document lines) were not reviewed again: review 6 had no MUST or
SHOULD, and they change no behaviour beyond the case the new assertion pins.

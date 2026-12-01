# Closing report - 439-stalled-estimate
Backlog item: backlog-app-remaining-time-estimate-stalls-when-a-phase-runs - Backlog app: remaining-time estimate stalls when a phase runs long
Outcome: closed

## What changed

- `tools/backlog-app/packages/shared/src/runs/run-progress.ts`: `estimateProgress` gains the overrun
  state (`ProgressEstimate.overrun = { phase, overSeconds, afterSeconds }`) for a time-measured phase
  past its usual length (`max(60, expected x weight)`); the in-phase share reaches its 0.9 cap exactly
  at that length (no freeze before); remaining = the later phases' usual time; the basis says
  "<phase> over its usual time by N - estimate exceeded; usually M after it (<history>)"; within its
  length a phase never expects less than the rest of its usual length plus the later phases' usual
  time (no jump up at the overrun).
- `packages/web/src/features/live/progress-header.tsx`: during an overrun *Remaining* "Review over by
  <d>", *Expected end* "usually <d> after Review ends" (the last phase "when Merge ends") - no clock
  time; the summary line and the bar's spoken text name the excess.
- `packages/server/src/chat/live-snapshot.ts`: the snapshot's phase line "no remaining time
  estimated: <basis>".
- Tests: `packages/shared/test/run-figures.test.ts` (7 cases), `packages/server/test/insight.test.ts`
  (1), new `packages/web/test/progress-header.test.tsx` (3).
- The item allowed two ways; the feature says plainly that the phase is over its usual time (review
  rounds are not counted - the trace shows a round's start, not how many follow).

## Measurements (before / after, commands)

`node specs/439-stalled-estimate/probe/measure.ts` (median 2 h of 40 runs, review started on
schedule):

- before (`main` 10bb40ce): review 1x / 2x / 3x / 4x its share -> 93 %, remaining 9.3 / 10.4 / 11.5 /
  12.7 min, basis "median of 40 closed runs; own pace".
- after: 1x -> 93 %, 9.3 min (own pace, within the length); 2x / 3x / 4x -> "review over its usual
  time by 14 / 28 / 43 min - estimate exceeded; usually 7 min after it (median of 40 closed runs)".
- Review 1 replayed the item's real run 20261130-175007: old 93 % with 5-12 min left from 17:41 to
  19:28; new "over" from 18:00, the excess growing to 88.7 min.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `npm run check` in `tools/backlog-app`: exit 0 - typecheck, eslint, prettier, vitest 36 files,
  692 passed, 2 skipped (681 passed before; the 2 skips predate the feature). One earlier full run had
  1 failed test (unnamed, summary only captured); not reproduced in the following runs - recorded as a
  flake in `fix-log.md`.
- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- Product build, `saltests`, GUI probes: not applicable (no product source changed; the backlog app
  is a developer tool).
- Negative controls: `main`'s three sources under the feature's tests fail every new test (8 of 8 at
  first, 10 of 44 at review 5); each review's fix has its own failing control (fix-log).

## Reviews (findings and what was done)

Six refute-first reviews: MUST 0 / 0 / 0 / 0 / 0 / 0; SHOULD 1 / 1 / 1 / 1 / 0 / 0 - all fixed:
1. the basis rounded up; the in-time figure jumped up at the overrun -> minutes rounded down, a floor
   within the phase's length;
2. "at least" / "not before" claimed a bound the median cannot give -> "usually";
3. "≈ HH:MM or later" the same claim -> "usually ≈ HH:MM";
4. that clock time was now + 7 min at every moment (receding) -> no clock time during an overrun;
5. NOTEs: the phase named in the *Remaining* cell, hours in the basis, a stale spec line; the 0.99
   cap at the end of merge (old behaviour) named in SC-002;
6. NOTEs: minutes from whole seconds as the dashboard; stale lines in plan / quickstart.
Accepted NOTEs (reasons in `fix-log.md`): small-weight phases overrun quickly; a usage-limit wait
reads "over by"; the floor jumps up at implement -> verify (closer to the real time left in all 32
real cases); the end of an overrun can jump up; "Select" as a phase name.

## Owed to a person (the lines added to the release checklist)

None. The dashboard texts are covered by a jsdom component test and the reviewers' walks; the
backlog app is not part of a release.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The review findings above (severity 1-4), each with a test.
- Not fixed, outside this run: reviewers of earlier features left temporary worktrees registered in
  `git worktree list` (`%TEMP%\rev325` ... `rev341r3\neg`, `rev414r5`, `rev414r6`); this run's
  reviewers removed theirs. Pruning them is the maintainer's call (`git worktree prune` after
  checking each has no `node_modules` junction into the main tree - see 437 / 438).
- No CHANGELOG entry: the changelog describes the product; backlog-app features do not add entries
  (415, 419, 438 none).

## New Inbox items (slug - title)

None.

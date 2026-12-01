# Research - 439-stalled-estimate

## R1 Why the figure stalls (measured at `10bb40ce`)

- Decision: the stall has two causes in `estimateProgress`: (1) the in-phase share is
  `min(0.9, inPhase / phaseExpected)`, so the fraction stops at `before + 0.9 x weight` already at
  90 % of the phase's expected length; (2) the remaining time comes from the run's own pace,
  `elapsed / fraction - elapsed`, with a frozen fraction it is a fixed share of the elapsed time
  (`1 / 0.928 - 1` = 7.8 % in review) and grows only as slowly as the elapsed time does.
- Measurement: median 7200 s of 40 runs, review started on schedule: 0.5x -> 88 %, 15.4 min;
  1x -> 93 %, 9.3 min; 2x -> 10.4 min; 3x -> 11.5 min; 4x -> 12.7 min; basis "median of 40 closed
  runs; own pace" throughout.

## R2 Say plainly, or count review rounds

- Decision: say plainly (the item's second option).
- Rationale: the trace shows a review agent's start per round, but not how many rounds are still
  to come (a review may pass or ask for another round; 433 had four). Any number for the rest of the
  phase is a guess. The later phases' usual time (said as "usually") and the growing excess are
  both true statements.
- Alternatives: (a) count rounds from the trace and add one more round's usual length - rejected:
  needs a new signal through the story / insight to both consumers, and is still wrong for a fifth
  round; (b) keep the own-pace projection but unfreeze the fraction - rejected: the bar would then
  claim progress that has not happened.

## R3 What the remaining figure is in the overrun state

- Decision: `afterSeconds = expectedBase x (sum of the weights of the phases after the current one)`;
  `remainingSeconds = afterSeconds`, `expectedTotalSeconds = elapsed + afterSeconds`,
  `expectedEndMs = now + afterSeconds`. Displays mark it as "usually" / "or later" - not a bound (review 2).
- Rationale: honest about what it is - the later phases at their usual length; a run faster than
  the median ends sooner, so it is never called a bound.
- Alternatives: scale by the run's pace (elapsed / expected) - rejected: the same projection that
  stalls; leave remaining as 0 - rejected: hides the known later phases.

## R4 Threshold and continuity

- Decision: `phaseExpected = max(60, expectedBase x weight)`; `phaseFraction = 0.9 x min(1,
  inPhase / phaseExpected)`; overrun when `inPhase > phaseExpected`. The share then grows linearly to
  its cap exactly at the expected length, and the excess starts to grow from that moment: no flat
  stretch in between (SC-002).
- Applies to every phase measured by time: all phases except *implement* with a task list
  (unchanged), triage (no phases) and finished / stopped runs.

## R5 Consumers

- `packages/web/src/features/live/progress-header.tsx`: `ProgressHeader` (percentage, bar's
  `aria-valuetext`, *Remaining*, *Expected end*, "Estimate: <basis>.") and `RunSummaryLine`
  ("≈ N left"); `progressOf` feeds both (from `run-dashboard.tsx`).
- `packages/server/src/chat/live-snapshot.ts`: `buildLiveSnapshot`, phase line "expected remaining
  N (basis)".
- No other reader of `remainingSeconds`, `expectedEndMs` or `basis` (grep over `packages/` and `e2e/`).

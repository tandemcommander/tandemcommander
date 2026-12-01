# Contract - the progress estimate in the overrun state (439)

Internal to the backlog app (`packages/shared` -> `packages/server`, `packages/web`).

## estimateProgress

- `overrun` is non-null exactly when: the run is an `item` run, not finished or stopped, the phase
  has a positive weight, its start is known, it is not *implement* with a task list, and the time in
  it is greater than `max(60, expectedBase x weight)`.
- Then `basis` is
  `<phase> over its usual time by <N> min - estimate exceeded; at least <M> min after it (<history>)`
  where `<N>` = `overSeconds` and `<M>` = `afterSeconds` in whole minutes (rounded down, at least 1
  for a positive value), `<history>` is `median of <n> closed runs` or the default text. For the last
  phase (`afterSeconds` = 0) the part `; at least <M> min after it` is left out. `basis` never
  contains `own pace` in this state.
- `remainingSeconds = afterSeconds`; `expectedEndMs = nowMs + afterSeconds x 1000`.

## Displays

| Place | Within | Over |
|---|---|---|
| Remaining (progress head) | `≈ <duration>` | `over by <duration of overSeconds>`, below it `at least <duration> after <Phase>` (omitted when 0) |
| Expected end | `≈ HH:MM` | `not before HH:MM` |
| bar `aria-valuetext` | `<p> %, about <d> left` | `<p> %, <phase> over its usual time by <d>` |
| summary line | `≈ <d> left` | `<phase> over by <d>` |
| Estimate line | `Estimate: <basis>.` | the same (the basis says it) |
| snapshot phase line | `expected remaining <words> (<basis>)` | `no remaining time estimated: <basis>` (the basis names the phase, the excess, the time after it and the history) |

## Within the expected length (review 1)

For a time-measured phase within its length, `remainingSeconds >= (phaseExpected - inPhase) +
afterSeconds`; when this floor binds, the basis ends `; at least the usual time of the steps left`.

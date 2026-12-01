# Data model - 439-stalled-estimate

## ProgressEstimate (existing, `packages/shared/src/runs/run-progress.ts`)

Unchanged fields: `fraction`, `phaseFraction`, `elapsedSeconds`, `expectedTotalSeconds`,
`remainingSeconds`, `expectedEndMs`, `finished`, `basis`.

New field: `overrun: PhaseOverrun | null` - null except in the overrun state.

## PhaseOverrun (new)

| Field | Meaning |
|---|---|
| `phase` | the current phase (a time-measured one) |
| `overSeconds` | time in the phase minus its expected length (> 0) |
| `afterSeconds` | usual time of the phases after it (>= 0; 0 for the last phase) |

## State

- within: `inPhase <= phaseExpected` (or no known start, or implement with tasks, or triage) -
  `overrun = null`, today's estimate (with the continuous share of FR-004).
- over: `inPhase > phaseExpected` - `overrun` set; `remainingSeconds = afterSeconds`,
  `expectedTotalSeconds = elapsed + afterSeconds`, `expectedEndMs = now + afterSeconds x 1000`,
  `fraction = before + 0.9 x weight`; basis per the contract.
- finished / stopped: `overrun = null`.

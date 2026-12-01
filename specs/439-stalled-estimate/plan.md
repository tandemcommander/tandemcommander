# Implementation Plan: The backlog app says plainly when a run phase is over its usual time

**Branch**: `439-stalled-estimate` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/439-stalled-estimate/spec.md`

## Summary

`estimateProgress` (`tools/backlog-app/packages/shared/src/runs/run-progress.ts`, feature 415)
caps a time-measured phase at 90 % of its share; once the phase outlasts its expected length the
fraction freezes and the remaining time `elapsed / fraction - elapsed` stays near 8-12 min
(measured at `10bb40ce`: review at 1x-4x its weight -> 93 %, 9.3 -> 12.7 min). The estimator gains
an **overrun** state: when the time in a time-measured phase exceeds its expected length
(`max(60, expected x weight)`), the estimate carries `overrun = { phase, overSeconds, afterSeconds }`,
its remaining time is `afterSeconds` (the usual time of the later phases - what usually follows, not the
run's own pace), its basis says the estimate is exceeded, and the in-phase share reaches its 0.9 cap
exactly at the expected length (no freeze before). The live dashboard's progress head and summary
line, and the item conversation's run snapshot, show "over by N", "usually N after <phase>",
"usually N after <Phase> ends" instead of a plain "≈" figure.

Maintainer decisions followed: none (the item has none). The run's own choices are in the spec's
*Clarifications* (say plainly, no review-round counting; the usual time after the phase, said as
"usually" and never as a clock time; threshold = the phase's expected length; implement-with-tasks
and triage unchanged).

## Technical Context

**Language/Version**: TypeScript on Node 24 (type stripping), React 19 in the web package
**Primary Dependencies**: none new (the app's existing workspace: shared / server / web)
**Storage**: N/A (the estimate is computed, never stored)
**Testing**: vitest (`npm test` in `tools/backlog-app`: projects shared / server / web, web in jsdom),
`npm run check` (typecheck, eslint, prettier, tests)
**Target Platform**: the backlog app (localhost, maintainer's browser)
**Project Type**: web application (tooling, outside the shipped product)
**Performance Goals**: N/A (a pure function per render)
**Constraints**: the pure fold stays pure and in `packages/shared` (415's design); no change to the
product, its translations, installer or `PRIVACY.md`
**Scale/Scope**: one function, three consumers (two web components, one server snapshot)

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Check |
|---|---|
| I. Build reproducibility | No product build change; the app keeps its vendored workspace. PASS |
| II. Backward compatibility | The product is untouched; the estimate gains a field (additive), every existing case keeps its values except the intended FR-004 change. PASS |
| III. Incremental modernization | A focused change of one function and its displays. PASS |
| IV. Windows commitment | N/A (tooling). PASS |
| V. Plugin architecture | Untouched. PASS |
| VI. UI consistency | The dashboard keeps its cells and layout; only their text changes in the overrun state. PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/439-stalled-estimate/
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/progress-estimate.md
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
tools/backlog-app/packages/
├── shared/src/runs/run-progress.ts          # the estimator: overrun state, continuous in-phase share
├── shared/test/run-figures.test.ts          # estimateProgress cases (review 3x, growth, last phase, ...)
├── server/src/chat/live-snapshot.ts         # the snapshot's phase line in the overrun state
├── server/test/insight.test.ts              # snapshot case of an overrunning review
├── web/src/features/live/progress-header.tsx  # Remaining / Expected end / aria / basis / summary line
└── web/test/progress-header.test.tsx        # component test of both displays in the overrun state
```

**Structure Decision**: the existing three packages of the backlog app; no new module.

## Complexity Tracking

None.

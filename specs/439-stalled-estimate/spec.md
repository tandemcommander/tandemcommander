# Feature Specification: The backlog app says plainly when a run phase is over its usual time

**Feature Branch**: `439-stalled-estimate`
**Created**: 2026-12-01
**Status**: Draft
**Input**: From backlog item backlog-app-remaining-time-estimate-stalls-when-a-phase-runs. User description: "Backlog item backlog-app-remaining-time-estimate-stalls-when-a-phase-runs - Backlog app: remaining-time estimate stalls when a phase runs long" (the specify input of the autonomous run, measured at `10bb40ce`).

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-01

- Q: Should the estimate keep a remaining time for an overrunning phase (counting review rounds from the trace) or say plainly that the phase is over its usual time? → A: Say plainly that it is over, with the excess in minutes; the remaining figure is only the usual time of the phases after it, said as "usually" (autonomous run: conservative - the item allows either; no reliable signal tells how many review rounds are still to come, so a number for the rest of the phase would be a guess).
- Q: Should the time after an overrunning phase be scaled by the run's own pace? → A: No - the phases' usual shares of the expected duration, shown as "usually" (autonomous run: conservative - the own-pace projection is what stalls; review 2: it is not a bound, a run faster than the median ends sooner, so the texts never say "at least" or "not before").
- Q: When does a phase count as over its usual time? → A: When the time spent in it is greater than its expected length (its weight times the expected duration, at least one minute); the in-phase share reaches its cap exactly then (autonomous run: item - "once a phase lasts longer than its weight of the median").
- Q: The minutes of the basis - rounded up or down? → A: Down; under a minute "less than 1 min", from an hour "H h MM min" - the basis agrees with the dashboard's "28 min 48 s" (autonomous run: review 1 SHOULD, conservative).
- Q: May an in-time phase show less remaining than the later phases usually take? → A: No - the remaining time is at least the rest of the phase's usual length plus the later phases' usual time (FR-009; autonomous run: review 1 NOTE 1, conservative - continuous with the overrun state).
- Q: Does the implement phase with a task list, or a whole run whose phases each stay within their share, get the overrun state? → A: No - out of scope, today's behaviour kept (autonomous run: conservative - the item names a phase running long, measured by time).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A long phase no longer shows a frozen remaining time (Priority: P1)

The maintainer watches a running implementation in the backlog app's live dashboard. The run enters
a phase (for example the independent review) and that phase lasts much longer than it usually does
(four review rounds instead of one). Today the percentage freezes at 93 % and "about 8 min
remaining" stays for more than half an hour. After the change, as soon as the phase has run longer
than its usual length, the dashboard says plainly that the phase is over its usual time and by how
much (a figure that grows while the phase goes on), and gives as remaining only what can still be
stated honestly: the usual time of the steps that come after this phase, marked as "usually".

**Why this priority**: This is the whole defect: the figure misleads the maintainer about when the
run ends.

**Independent Test**: Feed the estimator a review phase that has lasted three times its expected
share and compare with the value measured at `10bb40ce` (93 %, 11.5 min remaining, basis "median of
40 closed runs; own pace").

**Acceptance Scenarios**:

1. **Given** a run in review that started on schedule and has lasted 3x the review's expected
   length, **When** the estimate is computed, **Then** it reports the phase as over its usual time by
   2x the expected length, its remaining time is not the stalled value of today, and its basis text
   says the estimate is exceeded and no longer says "own pace".
2. **Given** the same run ten minutes later, **When** the estimate is computed again, **Then** the
   "over by" figure has grown by ten minutes (it never stands still while the phase goes on).
3. **Given** the live dashboard of that run, **When** the maintainer looks at the progress head and
   the one-line summary above the views, **Then** the *Remaining* cell reads "Review over by N min" and
   *Expected end* reads "usually N min after Review ends" instead of "≈ HH:MM" (no clock time: now
   plus the usual rest would recede with the clock).

---

### User Story 2 - Progress inside a phase moves until the phase's usual length (Priority: P2)

While a phase measured only by time is still within its usual length, its share advances
continuously and reaches its cap exactly when the usual length is reached, so the percentage does
not freeze before the phase counts as over its time.

**Why this priority**: Today the cap is reached at 90 % of the usual length, so there is already a
frozen stretch before any overrun; without this a short freeze would remain.

**Independent Test**: Estimates at 50 %, 90 % and 99 % of a phase's usual length give strictly
increasing fractions.

**Acceptance Scenarios**:

1. **Given** a phase at 90 % and at 99 % of its usual length, **When** both are estimated, **Then**
   the second fraction is greater than the first, and neither is over its time.

---

### User Story 3 - The run snapshot for the item conversation says the same (Priority: P3)

The item conversation sends Claude a snapshot of the live run, which today states "expected
remaining N (basis)". When the phase is over its usual time the snapshot says so in the same words
instead of a remaining figure presented as an estimate.

**Why this priority**: Claude answers the maintainer's questions from this snapshot; a stalled
figure there misleads in the same way, but it is secondary to the dashboard.

**Independent Test**: Build the snapshot for a live run in an overrunning review and check the
phase line.

**Acceptance Scenarios**:

1. **Given** a live run in review lasting 3x its expected share, **When** the snapshot is built,
   **Then** its phase line says the review is over its usual time by N min and gives the time after
   it as "usually".

---

### Edge Cases

- The current phase is the last one (merge): there is nothing after it; the remaining text says only
  that the phase is over its usual time.
- The phase start time is unknown: no overrun can be measured; the estimate behaves as today.
- *Implement* with a task list: its progress is the share of tasks done, not time; it never counts
  as over its time by this rule (as today).
- A triage run and a finished or stopped run: unchanged.
- No history (fewer than three closed runs): the usual length of a phase comes from the default
  expected duration, as the rest of the estimate does; the basis names the default.
- A phase that lasts less than one minute of expected time (a small weight times a short median):
  the expected length of a phase is never below one minute (as today).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The progress estimate MUST state, for a run whose current phase is measured by time
  and has lasted longer than that phase's expected length, that the phase is over its usual time,
  with the excess (time in the phase minus the phase's expected length).
- **FR-002**: In that state the remaining time MUST be the usual time of the phases after the
  current one (their shares of the expected duration), presented as what usually follows (never as a bound);
  the expected end MUST be presented as that usual time after the phase ends, never as a clock time. The figure MUST NOT be derived from the run's own
  pace (the projection that stalls).
- **FR-003**: In that state the basis text MUST say that the estimate is exceeded, name the phase
  and the excess in minutes, name what the remaining time is (the usual time after the phase), and
  keep naming the history it rests on; it MUST NOT say "own pace".
- **FR-004**: The share of a time-measured phase MUST advance continuously up to its cap and reach
  the cap exactly at the phase's expected length.
- **FR-005**: The live dashboard's progress head (*Remaining*, *Expected end*, the progress bar's
  spoken text, the basis line) and the one-line run summary MUST show the overrun state in words
  ("over by N min", "usually N min after <Phase> ends", "when <Phase> ends" for the last phase) instead of an "≈" figure.
- **FR-006**: The run snapshot sent with the item conversation MUST show the overrun state in the
  same terms.
- **FR-007**: Everything else MUST keep today's behaviour: the implement phase with tasks, triage
  runs, finished and stopped runs, phases still within their expected length (except FR-004 and
  FR-009), and phases without a known start.
- **FR-009**: A time-measured phase within its expected length MUST never show a remaining time
  below the rest of its usual length plus the usual time of the phases after it, so the figure does
  not jump up when the phase becomes over its time (review 1).
- **FR-008**: Unit tests MUST cover a review phase lasting 3x its expected share (remaining is not
  the stalled value of today; the basis says the estimate is exceeded; the excess is 2x the share),
  the excess growing with time, continuous progress inside a phase, and the last phase overrunning.

### Key Entities

- **Progress estimate**: fraction done, elapsed, expected total, remaining, expected end, basis,
  finished - plus, new, the overrun of the current phase when there is one (the phase, the excess,
  the usual time after the phase).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: For a review phase lasting 3x its expected share (median 2 h, 40 closed runs) the
  maintainer reads "over by" about 29 min (2 x 12 % of 2 h = 28 min 48 s) instead of
  "≈ 11 min remaining"; ten minutes later the reading has grown by ten minutes.
- **SC-002**: In no state of a time-measured phase does the shown remaining information stay
  unchanged for more than one minute while the phase goes on: either the phase's share of the
  percentage advances (within the expected length) or the "over by" figure grows (beyond it). The
  overall 0.99 cap of the percentage, which can hold the end of *merge* for under a minute to about
  2.5 min (review 5), is today's behaviour, kept by FR-007.
- **SC-003**: Every case named in FR-007 produces the same estimate as before the change (the
  existing unit tests pass unchanged; the existing "at most 90 % of its share" case still reaches the 0.9 cap under FR-004).

## Assumptions

- Assumption (autonomous run): counting review rounds from the trace is not built (see
  *Clarifications*: the feature says plainly that the phase is over its usual time).
- The percentage of the progress bar stays capped at the phase's cap (90 % of its share) while the
  phase overruns: it shows how far the flow is, not when it ends.
- The phase weights, the default expected duration and the median history are unchanged.
- The backlog app is a developer tool outside the shipped product: no translation, installer,
  privacy or plug-in interface change is involved.

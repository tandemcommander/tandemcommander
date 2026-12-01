# Research - 438 live run narrative (from 436)

## R1 Where the messages come from

- Decision: a pure deterministic fold of the story entries (`RunStory.view()`), in the shared package, run in the browser.
- Rationale: the story already classifies every step (label, outcome, importance, critical / resolved, phase) and gives stable ids; a fold of it is instant, free, testable with the recorded traces, and never invents (FR-012).
- Alternatives: Claude writing each message (cost per message, latency, a process per page, translation for free but non-deterministic and untestable) - rejected; server-side fold (the web already folds the story; a second fold on the server adds an API) - rejected.

## R2 Grouping

- Decision: a beat per phase start; within a phase, consecutive work of the same kind is one beat; routine steps (READ/SEARCH groups, GIT, SHELL, INFO, PLAN to-do, sessions, unreadable lines, ordinary agent messages) join the current beat and only open a "study" beat when they are a phase's first work; a routine entry that is critical and unresolved opens a "problem" beat.
- Rationale: the Story view of the 415 trace has hundreds of lines; read/edit/build alternate during implementation, but reads between edits are noise to a manager.
- Alternatives: one beat per story entry (as long as the Story) - rejected; one beat per phase (too coarse: "the build failed" would vanish) - rejected.

## R3 Language stamps

- Decision: each beat key is stamped once with the language in effect when the app first tells it.
  The page keeps a run's stamps (`RunStamps`, never dropped) and the server keeps them in its state
  folder (`narrative/<run id>.json`, the first stamp stored wins); the view reads them afresh each
  time it is shown and tells only beats it knows until that read settles. (436 got there in three
  steps: page only -> browser storage -> server, after its reviews 1-3.)
- Rationale: decision 2 - a switch applies from the next message on, a shown message keeps its
  language where the view can tell (same tab, reload); a beat's text is re-rendered from its data,
  so an updated count stays in its stamped language. Since the maintainer relaxed decision 2 on
  2026-12-01, re-telling across another tab or in a narrow race is accepted: the server stamps are
  kept (they meet the decision for a reload, the Runs page and a restart), nothing more is added.
- Alternatives: stamping by the beat's event time against a stored history of switches - would tell
  a run finished before the choice in the old language, against decision 3 ("applies to every run,
  live or finished"); stamps in the page only - lost on a reload (review 1 of 436); in the browser's
  storage - one origin only (review 2 of 436).

## R4 Storing the language

- Decision: `narrativeLanguage: z.enum(["en","cs"]).catch("en")` in `SettingsSchema`; `PATCH /api/settings` with `SettingsPatchSchema` (only `narrativeLanguage`, strict) -> `SettingsStore.updateSettings`.
- Rationale: `StateDir.readJson` falls back to all defaults when any field fails (measured by reading) - `.catch` keeps the others; `PUT` replaces the whole object, so a narrative switch from a stale copy could undo another setting (`lastSeenEventId` is written by the server).
- Alternatives: PUT of the whole settings from the query cache - rejected for the reason above.

## R5 Following the live end

- Decision: move Story's following code (stuck state, reader input, scroll listener, `totalListHeightChanged`, "Latest") verbatim into `use-follow-end.ts` and use it in both views.
- Rationale: 419's traps (estimates, function `followOutput`, margins) were paid for once; a copy would drift.

## R6 Languages offered

- Decision: English and Czech; one table per language with plural rules (Czech 1 / 2-4 / 5+).
- Rationale: the maintainer writes in Czech; more languages without a translator would be guessed text.

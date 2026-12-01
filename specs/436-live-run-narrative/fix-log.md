# Fix log - 436-live-run-narrative

Backlog item `live-run-a-narrative-view-that-tells-the-run-as-a-plain` - Live run: a Narrative view
that tells the run as a plain-language story in bubbles.

## Measurement before (main at c0fd7fa9)

By reading (the item is a missing feature; nothing to reproduce):

- `packages/web/src/features/live/run-views.ts` `RUN_VIEWS` = overview, story, critical, decisions,
  gallery, architecture, files, documents, trace, chat - no narrative view.
- `packages/shared/src/schemas/app-state.ts` `SettingsSchema` - no language field.
- `grep -ri narrative tools/backlog-app/packages` (without node_modules) - no match.
- `StateDir.readJson` returns *all* defaults when any field of `settings.json` fails validation -
  a new enum field must tolerate an unknown value (`.catch`).
- `PUT /api/settings` replaces the whole settings object; the server writes `lastSeenEventId`
  itself (`api/runs.ts`) - a narrow patch route is needed so a switch from the view cannot undo
  another setting.

Baseline `npm run check` (tools/backlog-app): typecheck, lint, format OK; vitest 30 files passed,
1 skipped; 590 tests passed, 2 skipped.

## Maintainer decisions

All three are binding and followed (spec *Clarifications / Maintainer decisions*): the language is
chosen in the app (the view's control), a switch applies from the next message on (per-beat
stamps), and it is stored in `settings.json` for every run and across restarts.

## Work

- T002 `SettingsSchema.narrativeLanguage` (`z.enum(["en","cs"]).catch("en")`) and
  `SettingsPatchSchema` (strict, only `narrativeLanguage`).
- T003 the Story view's following code moved verbatim into `use-follow-end.ts`; `StoryView` uses it
  (the same state, handlers and `totalListHeightChanged`; only the constants moved with it).
- T004 `run-narrative.ts`: `narrate` (beats), `tellBeat` (en / cs, Czech plurals), `phaseName`,
  `LanguageStamps`. Read the fixture trace's narrative and refined the rules on the way (recorded
  in the contract): a Spec Kit step outside the document phases only starts its phase (a "documents
  updated" bubble at the start of Implement was wrong); edits in the document phases are "docs"
  (two bubbles saying the same); the run's first phase, which has no phase line in the story, is
  told first (a triage run started without its phase bubble); routine steps other than reading
  never open a bubble of their own (a lone `git status` opened "it studied the code"); planned
  failures reach the story as `warn` with a note, not as `fail` - read as "expected"; a review's
  MUST is a critical *message* with outcome `info` - read as a failure until resolved.
- T010 `PATCH /api/settings` -> `updateSettings` with the named fields only.
- T011 `useNarrativeLanguage` (optimistic update, put back on refusal); T007 / T008 the view and
  its tab; `narrative-model.ts` keeps the stamps per run (4 runs) and tells nothing before the
  settings load.

Fixture trace (`e2e/fixtures/live-run-trace.jsonl`, 59 lines): story 34 entries -> narrative 25
bubbles (dump with a session script in the scratchpad).

`npm run check` after T001-T012: typecheck, lint, format OK; vitest 33 files passed, 1 skipped;
627 passed, 2 skipped (+37: shared 20, server 6, web 11 incl. the views test's new case).

## End-to-end (T013, T014)

- `e2e/us7-live-dashboard.spec.ts` Q3: the Narrative view on the replay (the commit bubble, no
  tool name / path / command in any bubble), axe on Narrative in both themes; new test `436`: a
  slower replay (pace 1.2 s), switch to Czech after "It picks the item…" and before the review -
  every bubble rendered before keeps `lang=en` (phase bubbles word for word), every new one is
  `lang=cs`; the run's last step ("Uložil dosavadní práci.") within 3 s of being written
  (SC-002); scrolled to the start the first bubble is still the English "The run is starting up.";
  the ended run's page tells from its start in Czech; after `app.stop()` + `startApp` on the same
  fixture `GET /api/settings` is `cs` and the page shows Czech.
- `e2e/us8-live-layout.spec.ts`: Narrative in the row of views; its list fills the view; at most
  one scroll area, none nested (40 view/size cases + the new view's).
- Found while running: the ended run's page opened at its *end* the first time - the run's own
  record (`/api/runs/<id>`, `liveRun()`) still said `running` for a moment after the journal row
  had the run closed, so the dashboard mounted as live (`initialTopMostItemIndex` LAST). Measured
  with a diagnostic: first load scrollTop 1177/1177; a load seconds later 0 (the Story view 0 too).
  The test now waits until the run's record is ended, as a reader opening a finished run finds it;
  the view itself is right (a page of an ended run opens at its start).

## Negative controls

| Mutation | Tests that failed |
|---|---|
| `LanguageStamps.languageOf` never keeps a stamp | shared stamps test, web 2 of 3 stamp tests |
| `narrativeLanguage` `.default("en")` instead of `.catch("en")` | shared setting test, server unknown-value test |
| `PATCH` saves the parsed patch as the whole settings | server "changes only the narrative language" |

Sources restored after each (`git status` clean for them).

## Checks

- `npm run check`: typecheck, lint, format OK; vitest 33 files passed, 1 skipped; 627 passed,
  2 skipped (baseline 590).
- `npm run build` OK; Playwright full suite 50 passed (10.0 min).
- The product is not touched: no C++ build, saltests or translation refresh is needed (only
  `tools/backlog-app/`); `python tools/check_encoding.py --strict` below.

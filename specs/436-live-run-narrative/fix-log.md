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

## Review

### Review 1 (refute-first agent, at b7f1ec4a) - MUST 2, SHOULD 1, NOTE 4

Reproduced by the reviewer: `npm run check` 627 / 0, the e2e 436 test passes, and an e2e negative
control (stamps never kept) fails it at the scroll-to-start check; bubble keys stable when the
fixture is folded one event at a time.

- MUST 1 - `stampsFor` kept 4 runs and dropped the oldest: after four other runs' narratives, a run's
  English bubbles were told in Czech (decision 2). Fixed: the page never drops a run's stamps.
- MUST 2 - the spec's clarification "a page opened anew tells the run anew" narrowed decision 2
  ("messages already shown are never re-translated"); a reload or the ended run's page re-translated
  every bubble. That clarification was mine, not a decision the rules let a run make: corrected.
  Fixed: `RunStamps` keeps each run's stamps also in the browser's storage
  (`backlog-app.narrative.<run id>`, index of the 500 runs used last) - the app keeps its port
  (47321), so the storage survives reloads and restarts; before stamping new beats it reads the
  storage again, so a stamp another tab made first wins; without storage the page keeps them.
  Spec Q3, edge cases, FR-008, data model and contract updated.
- SHOULD 3 - a settings page loaded before a switch sent the old `narrativeLanguage` with `PUT` and
  undid the choice. Fixed: `PUT /api/settings` keeps the stored `narrativeLanguage` (only the view's
  `PATCH` changes it); the Narrative view reads the setting again when the window gets the focus.
- NOTE - edits had a count line but no marks (FR-004): an edit bubble now has one mark per edit.
- NOTE - e2e race: a bubble appearing between the capture and the switch was required to be Czech:
  such bubbles are now excluded.
- NOTE - the first "kept English" loop checks little once the list followed the end: kept; the
  scroll-to-start check and the ended run's page carry the claim (now: the ended run's first bubble
  stays English, its last is Czech).
- NOTE - a finished run opened while its record still says "running" starts at its end (the Story
  view too, pre-existing): the run page now reads such a run again every 5 s, so the page stops
  ticking and following once it ended (severity 2, fixed on the way). The test still waits for the
  record to end before opening the page (it checks the start of an ended run).

Tests added: shared `adopt`/`has`/`entries`; web: reload, five runs in between, another tab's stamp,
damaged storage, blocked storage, the 500-run cap; server: a settings page loaded before the switch.
Negative controls: stamps not stored -> 3 web tests fail; `PUT` taking the body's language -> the
server test fails. `npm run check`: 635 passed, 2 skipped. e2e 436 passed (1.4 min), us7 Q3 and
us8 passed.

### Review 2 (refute-first agent, at a7fde0c7) - MUST 1, SHOULD 2, NOTE 3

Review 1's fixes confirmed (stamps never dropped, PUT keeps the language, negative controls fail
as recorded); `npm run check` 635 / 0, us7 Q3 + 436 passed; stamps measured on all 275 real traces:
at most 111 bubbles and 1.9 KB per run; the 5 s re-read of a "running" record costs nothing.

- MUST A - the stamps lived in one browser origin: another browser, `localhost` against
  `127.0.0.1` (both accepted by the gate), and the 500-run cap re-told shown bubbles; the e2e even
  asserted it after the restart (another port). The same narrowing of decision 2 one level up -
  not the review-1 finding unchanged (that was "a page"). Fixed: the server keeps each run's stamps
  in its state folder (`narrative/<run id>.json`; `GET` / `POST /api/runs/<id>/narrative-stamps`;
  the run id pattern guards the name; a stored stamp wins; written only when a key is new; no cap).
  The page loads them before telling anything and posts the stamps of new bubbles (again after a
  failed post); the browser storage is no longer used. The e2e after the restart now expects the
  English first bubble and the Czech last one.
- SHOULD B - failures told as successes: an unresolved non-critical `fail` became "expected" (a
  failed review agent read "The independent review is finished."); a failed commit, translation or
  backlog change read as done. Fixed: such a `fail` is a warning; commit, translate, backlog,
  agent, review, docs and look-up have a sentence for a warning / failure in both languages (a test
  checks that it differs from the success sentence for every kind, mark and language); a new Inbox
  item is a separate mark `attention`, so a refused backlog change is no longer "something new for
  the maintainer".
- SHOULD C - review 1's edit marks kept an edit cut off by a restart running for ever. Fixed: a
  child is running only while its group runs.
- NOTE - over 6000 story entries the story drops old routine entries; a bubble whose first entry
  is dropped gets a new key and the current language: accepted, rare (the longest of the 275
  traces is far below; recorded in the closing report as a limit).
- NOTE - a failure resolved later can merge or split bubbles; a split-off part is a new bubble:
  accepted (its content is told anew, the old bubble keeps its language).
- NOTE - a tab with cached settings stamps in the old language until it gets the focus: accepted,
  consistent with "first stamp wins"; recorded as an edge case in the spec.

Negative controls: newest-stamp-wins on the server -> the server stamps test fails; `fail` ->
`expected` -> the shared "never tells a failure as a success" test fails; edit children always
running -> the "cut off by a restart" test fails. `npm run check`: 641 passed, 2 skipped; us7 Q3,
us7 436 and us8 passed (3.6 min).

### Review 3 (refute-first agent, at 5ac27e82) - MUST 1, SHOULD 1, NOTE 4

Confirmed: `npm run check` 641 / 0, build OK; review 2's server stamps, failure sentences and
cut-off edits fixed; path safety of `narrative/<id>.json` (anchored `RUN_ID_PATTERN`, a decoded
`../../settings` gets 404); concurrent posts (read-merge-write synchronous, atomic write, stored
stamp wins); nothing told before the stamps load.

- MUST M1 - a tab that loaded a run's stamps earlier re-told bubbles another tab or browser showed
  after a language switch: the stamps query ran once per page (`enabled: !stamps.ready`,
  `staleTime: Infinity`), so a later visit of the view stamped every unknown key in the page's
  current language. Reproduced end to end by the reviewer (`probe/review3-repro.spec.ts.txt`, test
  `REVIEW3`): 11 bubbles tab B showed in English appeared in Czech in tab A.
- SHOULD S1 - a failed read of the stamps told the whole run in the current language and never
  recovered.
- NOTE 1 - a failed post was re-sent only with the next new bubble (never on a finished run).
- NOTE 2 - the server could write more stamps than its schema reads back (two 15 000-key posts),
  after which the file read as empty.
- NOTE 3 - a well-formed id of a run that does not exist gets a stamps file; never pruned (about
  2 KB each, behind the session token).
- NOTE 4 - two pages stamping the same bubble at the same moment keep different languages (the
  accepted edge case).

**Third review with a MUST: the run stops** (SKILL.md step 7, stop-rules §3 #3). The three rounds
were three different approaches to the same binding decision 2 ("messages already shown are never
re-translated"): stamps in the page (review 1: dropped after 4 runs, gone on reload), in the
browser's storage (review 2: one origin only), on the server read once per page (review 3: a tab
reading early misses what another tab showed later).

### After review 3 - fixes on the branch, NOT reviewed

So that the next run only has to review them (SKILL.md step 4.6 carries this branch over):

- M1: the view reads the stored stamps afresh every time it is shown (`refetchOnMount: "always"`,
  `staleTime: 0`); until that read settles only bubbles the page already knows are told
  (`tellNarrative(..., settled)`), so a bubble another page showed meanwhile is taken from the
  server, never stamped anew. The reviewer's reproduction on this build: 0 re-told bubbles (11
  before); web test "tells only known bubbles until the stored stamps are read afresh".
- S1: a failed read no longer tells with the page's own stamps: an alert with *Try again*; new
  bubbles wait for the read (`goOnWithout` removed).
- NOTE 1: a failed post is tried again after 5 s while the view is shown (and with the next new
  bubble).
- NOTE 2: the server refuses a post whose merge would exceed what the file schema reads back and
  keeps the stored stamps (server test with two 15 000-key posts).
- NOTE 3 and 4: left as recorded.
- `npm run check`: 642 passed, 2 skipped; e2e (the reviewer's copy of us7 with Q3, 436 and REVIEW3)
  3 passed (4.2 min).

Open for the next run: an independent review of these fixes (and of the whole feature), then the
closing steps (FEATURE-HISTORY, CHANGELOG, closing report, merge).
- Full Playwright suite on this state, nothing else running: 50 passed (10.3 min). (After review 2's
  fixes, us8 failed once while the reviewer ran its own e2e on the same machine; alone it passed
  4 / 4 then and passes here.)

## Stop

Stopped by stop-rules §3 #3: the third independent review rejected the fix with a MUST finding.
The work is committed on `436-live-run-narrative`; the item is blocked on `main`.

# Tasks: Live run - a Narrative view that tells the run as a plain-language story in bubbles

**Input**: `specs/436-live-run-narrative/` (plan.md, spec.md, research.md, data-model.md, contracts/)
**Tests**: requested by the item (FR-013). Paths are relative to `tools/backlog-app/` unless they start with `specs/`.

## Phase 1: Setup

- [X] T001 Start `specs/436-live-run-narrative/fix-log.md` with the measurement of step 3 and the baseline of `npm run check` (counts)

## Phase 2: Foundational

- [X] T002 Add `NARRATIVE_LANGUAGES`, `narrativeLanguage` (`.catch("en")`) and `SettingsPatchSchema` to `packages/shared/src/schemas/app-state.ts` (contracts/settings-api.md)
- [X] T003 Extract the Story view's following rule verbatim into `packages/web/src/features/live/use-follow-end.ts` and use it in `packages/web/src/features/live/story-view.tsx` (behaviour unchanged, FR-011)

## Phase 3: User Story 1 - Follow a run as a plain-language story (P1)

**Independent test**: the replayed run in the Narrative view tells phases, builds, checks and the review in bubbles with no tool name.

- [X] T004 [US1] Write `packages/shared/src/runs/run-narrative.ts`: `narrate()`, `tellBeat()`, `phaseName()` (en + cs), per contracts/narrative-rules.md; export from `packages/shared/src/index.ts`
- [X] T005 [P] [US1] Write `packages/shared/test/run-narrative.test.ts`: grouping, routine joining, marks and tone (open / fixed / expected failure, stop, limit, restart), no tool names or paths in any text over the recorded trace `e2e/fixtures/live-run-trace.jsonl`, a triage run, Czech plurals
- [X] T006 [US1] Add `"narrative"` after `"story"` in `packages/web/src/features/live/run-views.ts`; update `packages/web/test/run-views.test.ts`
- [X] T007 [US1] Write `packages/web/src/features/live/narrative-view.tsx`: bubbles (icon by kind and tone, phase chip with stepper, text, marks graphic with caption, time), `lang` per bubble, follows the live end with `useFollowEnd` (a finished run opens at the start), "Latest", empty state, the count of messages
- [X] T008 [US1] Add the Narrative tab and content in `packages/web/src/features/live/run-dashboard.tsx`

## Phase 4: User Story 2 - Read the narrative in one's own language (P1)

**Independent test**: a switch keeps earlier bubbles in their language, later ones are in the new one; the choice survives a restart.

- [X] T009 [US2] Add `LanguageStamps` to `packages/shared/src/runs/run-narrative.ts` and test it in `packages/shared/test/run-narrative.test.ts` (old keys keep, new keys take the new language)
- [X] T010 [US2] Add `PATCH /settings` in `packages/server/src/api/app.ts`; write `packages/server/test/settings.test.ts` (writes only the field, strict body, persists across a new store on the same state folder, unknown stored value -> en with other settings kept)
- [X] T011 [US2] Add `useNarrativeLanguage()` (query + optimistic PATCH) to `packages/web/src/lib/queries.ts`; the language control and per-run stamps in `narrative-view.tsx` (no bubble before the settings load)
- [X] T012 [P] [US2] Write `packages/web/test/narrative-stamps.test.ts`: the view's stamping over two renders with a switch between them

## Phase 5: Polish & cross-cutting

- [ ] T013 Extend `e2e/us7-live-dashboard.spec.ts`: Narrative on the replay (the last step's beat within 3 s, SC-002), switch to Czech while live (old bubbles English, new Czech), the ended run's page in Czech, setting after an app restart, axe on Narrative in both themes
- [ ] T014 [P] Extend `e2e/us8-live-layout.spec.ts`: Narrative in the row of views, one scroll area, filled
- [ ] T015 [P] Describe the view in `README.md`
- [ ] T016 Run `npm run check`, `npm run build`, the Playwright suite; record in `specs/436-live-run-narrative/fix-log.md`

## Dependencies

T002 before T010 / T011; T004 before T005, T007, T009; T003 before T007; T006 + T007 before T008; T008 + T011 before T013 / T014.

## Implementation strategy

US1 first (the view in English), then US2 (language, stamps, setting), then the e2e specs.

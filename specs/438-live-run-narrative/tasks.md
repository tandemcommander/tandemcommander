# Tasks: Live run - a Narrative view that tells the run as a plain-language story in bubbles

**Input**: `specs/438-live-run-narrative/` (spec.md, plan.md, research.md, data-model.md, contracts/)
**Continues**: feature 436 - its tasks T001-T016 and the fixes of its reviews 1-3 are done on
`436-live-run-narrative` (`436/tasks.md`, `436/fix-log.md`) and carried over here (C001-C002).
Paths below are under `tools/backlog-app/` unless they start with `specs/`.

## Phase 1: Setup (carry-over)

- [X] C001 Carry 436's work over three-way onto `main` (SKILL.md step 4.6); record in `specs/438-live-run-narrative/fix-log.md`
- [X] C002 Renumber the carried comments, e2e test and screenshot names from 436 to 438 (436 never reaches `main`)

## Phase 2: Foundational (the merged tree)

- [X] T001 Run `npm run check` on the merged tree (437's `chatAutoApply` and 436's `narrativeLanguage` in `packages/shared/src/schemas/app-state.ts`): typecheck, lint, format, vitest - record the counts in `specs/438-live-run-narrative/fix-log.md`
- [ ] T002 Check by reading that 437's settings page (`packages/web/src/features/settings/settings-page.tsx`) and `PUT /api/settings` (`packages/server/src/api/app.ts`) keep `narrativeLanguage` and that the narrative's `PATCH` keeps `chatAutoApply`; add a server test case in `packages/server/test/settings.test.ts` if no test proves the second

## Phase 3: User Story 1 - Follow a run as a plain-language story (P1)

Goal and independent test: spec User Story 1 (the view on a replayed run).

- [X] T003 [US1] The view, rules and tests (436 T004-T008, T013-T015) - carried over
- [ ] T004 [US1] Run `npm run build` and the e2e specs `e2e/us7-live-dashboard.spec.ts` and `e2e/us8-live-layout.spec.ts` on the merged tree; record in `specs/438-live-run-narrative/fix-log.md`

## Phase 4: User Story 2 - Read the narrative in one's own language (P1)

Goal and independent test: spec User Story 2 (switch while live, restart).

- [X] T005 [US2] Stamps, the setting, `PATCH`, the server stamps and their tests (436 T009-T012, reviews 1-3) - carried over
- [ ] T006 [US2] Check against decision 2 as relaxed on 2026-12-01 that every test still asserts only what the decision requires or what the code delivers (the e2e `438` test, `packages/web/test/narrative-stamps.test.ts`); keep 436's stricter cross-tab protection (it meets the decision), record in `specs/438-live-run-narrative/fix-log.md`

## Phase 5: Polish & closing

- [ ] T007 Run the full Playwright suite once on the merged tree; record the counts
- [ ] T008 Independent refute-first review (SKILL.md step 7) of the whole feature, including 436's unreviewed fixes after its review 3; fix MUST findings, record in `specs/438-live-run-narrative/fix-log.md` *Review*
- [ ] T009 `python tools/check_encoding.py --strict` (repository root) - `TOTAL: 0 finding(s)`

## Dependencies

C001-C002 -> T001 -> T002, T004, T006 -> T007 -> T008 -> T009. T002, T004 and T006 touch different
files and can run in parallel.

## Implementation strategy

The feature is built (436); this run proves it on the merged tree, has it reviewed and closes it.
No product code, no translations, no C++ build are involved (only `tools/backlog-app/`).

# Implementation Plan: Live run - a Narrative view that tells the run as a plain-language story in bubbles

**Branch**: `438-live-run-narrative` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/438-live-run-narrative/spec.md`

## Summary

The run dashboard of the backlog app (features 415, 419) gets a **Narrative** view after Story. A
pure fold in the shared package (`run-narrative.ts`) turns the story entries the browser already
folds (`RunStory.view()`) into language-neutral *beats* - one per phase start and one per stretch
of the same kind of work within a phase (routine reads and searches join the current beat) - with
their counts, outcomes and tone; a second pure part tells a beat in English or Czech (one table
per language, plural rules per language). Each beat is stamped with the language in effect when
the app first tells it; the server keeps each run's stamps in its state folder
(`narrative/<run id>.json`, `GET` / `POST /api/runs/<id>/narrative-stamps`, the first stamp wins)
and the view reads them afresh each time it is shown, so a switch affects only later beats and an
updated beat, a reload, the Runs page and a restart keep the language. The language
is a new settings field `narrativeLanguage` (`en` | `cs`, unknown -> `en` without losing the other
settings), changed through a narrow `PATCH /api/settings` that writes only that field. Each beat is
a bubble with an icon by kind and tone, its phase chip with a small stepper (position in the flow)
and, for counted work, one mark per step coloured by outcome. The list follows the live end with
the Story view's rule, extracted verbatim into a shared hook so Story's behaviour is unchanged.

Maintainer decisions followed (all binding):
- the messages are written in a language the maintainer chooses in the app and may switch at any
  time (the control in the view; English and Czech);
- a switch applies from the next message on; messages shown keep their language where the view can
  tell (same tab, reload) - per-beat stamps kept by the server; re-telling across tabs or in a
  narrow race is accepted (decision 2 as relaxed on 2026-12-01), so 436's stamps are kept as they
  are and nothing more is built for other tabs;
- the language is remembered in the app's settings for every run, live or finished, and after a
  restart (`settings.json`, `narrativeLanguage`).

**This feature continues 436** (stopped after review 3, its work on `436-live-run-narrative`). The
work is carried over three-way onto the current `main` (done: every file applied cleanly, `npm run
check` 665 passed). What is open: the independent review of the fixes 436 made after its review 3
and of the whole feature against the relaxed decision 2; fixing what it finds; the e2e suites on
the merged tree (437's settings page and `chatAutoApply` now share `settings.json` and the settings
routes); the closing.

## Technical Context

**Language/Version**: TypeScript 6 (React 19, TanStack Query), Node 24 server (Hono)
**Primary Dependencies**: zod 4.6.7 (settings schema), react-virtuoso (the list), lucide-react (icons), Tailwind 4
**Storage**: the app's state folder: `settings.json` - one new field `narrativeLanguage`; `narrative/<run id>.json` - the run's language stamps
**Testing**: vitest (`npm run check`: shared narrative rules, server settings patch + persistence, web views), Playwright (`us7-live-dashboard`, `us8-live-layout`), axe
**Target Platform**: the localhost backlog app in a desktop browser, Windows 11
**Project Type**: web application (`tools/backlog-app/packages/{shared,server,web}`)
**Performance Goals**: the narrative of a 6000-entry story is folded in one pass on each new batch (linear); SC-002 within 3 s like the Story view
**Constraints**: one scroll area per view (419); WCAG 2.2 AA in both themes; no network, no AI (FR-012); Story unchanged (FR-011)
**Scale/Scope**: 1 new shared module + tests, 1 schema field, 1 server route + tests, 1 new view + 1 hook extracted, 2 e2e specs extended

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

- I. Build Reproducibility - the product build is untouched; the app's `npm run check` and
  `npm run build` are the gates. PASS.
- II. Backward Compatibility - an older `settings.json` without the field reads as English; an
  unknown value reads as English and keeps every other setting (`.catch`); the existing
  `PUT /api/settings` is unchanged. PASS.
- III. Incremental Modernization - a local addition to the app. PASS.
- IV. Windows Platform Commitment - not affected. PASS.
- V. Plugin Architecture Preservation - not affected. PASS.
- VI. UI Consistency - the view uses the dashboard's tab row, theme tokens and the Story view's
  following behaviour. PASS.

No public claim, product network, stored product data, installer, plug-in or product translation
change (stop-rules §1): the backlog app is a development tool outside the product; its state
folder is the app's own.

## Project Structure

### Documentation (this feature)

```text
specs/438-live-run-narrative/
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── narrative-rules.md      # beats from story entries, tone, languages, stamps
│   └── settings-api.md         # the narrativeLanguage field and PATCH /api/settings
├── tasks.md
├── fix-log.md
├── 436/                        # the record of the stopped run 436 (fix-log, plan, tasks)
└── probe/review3-repro.spec.ts.txt   # 436 review 3's reproduction
```

### Source Code

```text
tools/backlog-app/
├── packages/shared/src/runs/run-narrative.ts      # new: narrate(), tellBeat(), LanguageStamps
├── packages/shared/src/index.ts                    # export it
├── packages/shared/src/schemas/app-state.ts        # narrativeLanguage, SettingsPatchSchema
├── packages/shared/test/run-narrative.test.ts      # new
├── packages/server/src/api/app.ts                  # PATCH /settings; PUT keeps narrativeLanguage
├── packages/server/src/api/runs.ts                 # GET / POST /runs/<id>/narrative-stamps
├── packages/server/src/settings/store.ts           # updateSettings, the stamps file
├── packages/server/test/narrative-stamps.test.ts   # new: first stamp wins, path safety, size cap
├── packages/server/test/settings.test.ts           # new: patch, persistence, unknown value
├── packages/web/src/features/live/run-views.ts     # "narrative" after "story"
├── packages/web/src/features/live/use-follow-end.ts# new: Story's following rule, extracted verbatim
├── packages/web/src/features/live/story-view.tsx   # uses the hook (behaviour unchanged)
├── packages/web/src/features/live/narrative-view.tsx # new: bubbles, infographics, language control
├── packages/web/src/features/live/run-dashboard.tsx# the tab and its content
├── packages/web/src/features/live/narrative-model.ts # new: the run's stamps (server), telling
├── packages/web/src/features/runs/run-page.tsx     # re-reads a run still marked running
├── packages/web/src/lib/queries.ts                 # useNarrativeLanguage (+ optimistic PATCH)
├── packages/web/test/run-views.test.ts             # the new view in the row
├── packages/web/test/narrative-stamps.test.ts      # new: the switch keeps old bubbles
├── e2e/us7-live-dashboard.spec.ts                  # Narrative on the replay, switch, ended run, restart, axe
├── e2e/us8-live-layout.spec.ts                     # Narrative in the row, one scroll area
└── README.md                                       # the view
```

**Structure Decision**: all three packages of the app; no product code.

## Complexity Tracking

None.

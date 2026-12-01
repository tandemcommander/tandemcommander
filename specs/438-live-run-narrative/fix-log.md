# Fix log - 438-live-run-narrative

Backlog item `live-run-a-narrative-view-that-tells-the-run-as-a-plain` - Live run: a Narrative view
that tells the run as a plain-language story in bubbles.

This feature continues feature 436 (branch `436-live-run-narrative`, left as it is), which stopped
after its third review found a MUST against the first wording of decision 2 ("messages already
shown are never re-translated"). The maintainer relaxed decision 2 on 2026-12-01: re-telling across
tabs or in a narrow race is accepted. 436's full record is in `436/fix-log.md` (measurement,
work, negative controls, reviews 1-3, the fixes after review 3); its plan and tasks in `436/`.

## Measurement before (main at d5d42ef4)

By reading: `packages/web/src/features/live/run-views.ts` `RUN_VIEWS` = overview, story, critical,
decisions, gallery, architecture, files, documents, trace, chat - no narrative view;
`SettingsSchema` has no narrative language; `grep -ril narrative tools/backlog-app/packages` finds
nothing. The gap still exists (`BL verify`).

## Maintainer decisions

All three binding and followed (spec *Clarifications / Maintainer decisions*). Decision 2 now reads
"messages already shown keep their language where the view can tell (same tab, reload); re-telling
across another tab or in a narrow race is accepted". 436's design keeps the stamps on the server
(the first stamp wins) and re-reads them each time the view is shown; that meets the relaxed
decision for the same tab, a reload, the Runs page and a restart, and is kept as it is - no further
cross-tab machinery.

## Carry-over (SKILL.md step 4.6)

- `main` was 17 commits past 436's merge base (c0fd7fa9), including 437 (item chat Auto-apply),
  which also changed `packages/shared/src/schemas/app-state.ts` (`chatAutoApply`) and the settings
  page.
- `git diff --binary $(git merge-base main 436-live-run-narrative) 436-live-run-narrative -- . ':!backlog' ':!specs' ':!.specify/feature.json' ':!translations'`
  (3193 lines) applied with `git apply -3`: every file applied cleanly, exit 0 (22 files; 8 new).
  `app-state.ts` holds both `chatAutoApply` (437) and `narrativeLanguage` (436).
- Comments, the e2e test name and screenshot names said "feature 436"; renumbered to 438 (436 never
  reaches `main`, so its number would point to nothing), the contract path in comments to
  `specs/438-live-run-narrative/`.

## Work

- T001 `npm run check` on the merged tree (before any change of this feature): typecheck, lint,
  format OK; vitest 34 files passed, 1 skipped; 665 passed, 2 skipped (436 had 642 on its base;
  the rest are 437's tests).
- T002 437 and the narrative share `settings.json`: 437's settings page saves with `PUT` (the whole
  form) - `PUT` keeps the stored `narrativeLanguage`; the narrative's `PATCH` merges into the stored
  settings, so it keeps `chatAutoApply`. `packages/server/test/settings.test.ts`: the "changes only
  the narrative language" case now also sets `chatAutoApply` before the `PATCH` and checks it after
  (answer and file); new case "keeps the narrative language when the settings page turns Auto-apply
  on (437)". 8 / 8 passed.
- T006 the tests against decision 2 as relaxed: the e2e `438` test checks the same page after the
  switch, the ended run's page, and the run after a restart (another port = another origin) - all
  cases the relaxed decision names (same tab, reload) or that the server stamps deliver beyond it;
  no test requires anything the decision no longer asks that the code does not deliver. The cross-
  tab reproduction of 436's review 3 (`probe/review3-repro.spec.ts.txt`) is not in the suite (it is
  a `.txt`); kept as the record. Comments that still said "a message shown is never re-translated"
  (seven places: `runs.ts`, `store.ts`, `narrative-stamps.test.ts`, `run-narrative.ts`,
  `app-state.ts`, `narrative-model.ts`, the e2e) now say what the relaxed decision says. Code
  comments that cite "review 1" / "review 2" / "review 3" mean 436's reviews (`436/fix-log.md`).
- T004 / T007 `npm run test:e2e` (web build OK, then the whole Playwright suite on the merged tree,
  nothing else running): 51 passed (10.2 min) - among them us7 Q3 (the Narrative view on the
  replay, axe in both themes) 1.2 min, us7 `438` (the language switch, the ended run, the restart)
  1.4 min, us8 (Narrative in the row, one scroll area) 54.8 s, and 437's `us10-auto-apply`.

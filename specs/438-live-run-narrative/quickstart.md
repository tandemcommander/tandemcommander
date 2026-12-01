# Quickstart - 438 (from 436)

From `tools/backlog-app`:

1. `npm run check` - typecheck, lint, format, vitest: the narrative rules (`run-narrative.test.ts`,
   also over the recorded 415 trace), the settings patch and its persistence
   (`settings.test.ts`), the views row and the stamps (`run-views.test.ts`, `narrative-stamps.test.ts`).
2. `npx playwright test e2e/us7-live-dashboard.spec.ts e2e/us8-live-layout.spec.ts` (after
   `npm run build`): the replayed run in the Narrative view - phases, builds, checks, review told in
   words, no tool names; a switch to Czech keeps earlier bubbles English and tells later ones in
   Czech; the ended run's page tells in Czech; after an app restart the setting is still Czech; axe in
   both themes; one scroll area.
3. By hand: `bin/start-backlog-app.sh`, open a run, view *Narrative*, switch the language.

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

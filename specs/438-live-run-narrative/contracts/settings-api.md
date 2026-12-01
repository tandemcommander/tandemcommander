# Contract - the narrative language setting (feature 438, carried over from 436)

- `SettingsSchema.narrativeLanguage`: `"en" | "cs"`, default `"en"`; a stored value outside the
  list reads as `"en"` and the rest of `settings.json` is kept.
- `GET /api/settings` returns it with the other settings (unchanged route).
- `PATCH /api/settings` body `{ "narrativeLanguage": "en" | "cs" }` (strict: any other key or value
  -> 400 `invalid`); writes only that field (`SettingsStore.updateSettings`) and returns the stored
  settings. Same session-token guard as every API route.
- `GET /api/runs/<id>/narrative-stamps` -> `{ "stamps": { "<beat key>": "en" | "cs" } }` (empty for a
  run never shown); `POST` the same body (strict; keys 1-200 characters, at most 20 000) adds the
  stamps of keys not stored yet - a stored stamp wins - and answers all stamps. The id must match the
  run id pattern (`RUN_ID_PATTERN`), else 404 / 400. Kept in `<state folder>/narrative/<id>.json`.
- `PUT /api/settings` (the settings page) saves everything except `narrativeLanguage`, which keeps
  its stored value: a page loaded before a switch never undoes it (review 1).

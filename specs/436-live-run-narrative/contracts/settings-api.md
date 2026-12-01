# Contract - the narrative language setting (feature 436)

- `SettingsSchema.narrativeLanguage`: `"en" | "cs"`, default `"en"`; a stored value outside the
  list reads as `"en"` and the rest of `settings.json` is kept.
- `GET /api/settings` returns it with the other settings (unchanged route).
- `PATCH /api/settings` body `{ "narrativeLanguage": "en" | "cs" }` (strict: any other key or value
  -> 400 `invalid`); writes only that field (`SettingsStore.updateSettings`) and returns the stored
  settings. Same session-token guard as every API route.
- `PUT /api/settings` (the settings page) saves everything except `narrativeLanguage`, which keeps
  its stored value: a page loaded before a switch never undoes it (review 1).

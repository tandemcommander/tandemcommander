# Contract: HTTP additions of the backlog app (feature 429)

Every changing route: JSON, same-origin, bearer token, the write queue (gate, frozen item, base
revisions, tray). The existing rules of `specs/344-backlog-web-app/contracts/security.md` hold; the
one exception is the body limit of the upload route.

| Route | Body | Answer |
|---|---|---|
| `POST /api/items/{slug}/attachments` | `{name, base64, onCollision?: "refuse"\|"replace"\|"number", base}` | `ChangeResult` + `name` (the stored name) |
| `DELETE`-like `POST /api/items/{slug}/attachments/{name}/remove` | `{base}` | `ChangeResult` |
| `GET /api/items/{slug}/attachments/{name}` | - | the bytes; `Content-Type` from the allow-list (png jpeg gif webp bmp → `image/*`, else `application/octet-stream`); non-images `Content-Disposition: attachment`; `nosniff`, `no-store`; during a run from `main`'s objects |
| `POST /api/items/{slug}/chat/proposals/{id}/apply` | `{base, payload?, force?}` | `ChangeResult` + `proposal` |
| `POST /api/items/{slug}/chat/proposals/{id}/dismiss` | `{}` | `proposal` |
| `POST /api/items/{slug}/chat/messages` | `{text, attachments?: string[]}` (names already stored) | `Turn` (unchanged otherwise) |

Error codes: `refused` (tool text), `stale` (409, with `current`), `frozen-item`, `not-found`,
`too-large` (413: the upload body above 15 MiB, or the file above 10 MB checked before the tool).

Gate rule 4 exception: `MAX_UPLOAD_BODY_BYTES = 15 * 1024 * 1024` for exactly
`POST /api/items/<slug>/attachments`; every other changing route keeps 256 KiB.

The app stream event `chat.changed` is also published when a proposal changes state
(`{slug, turn, state}` with the turn of the proposal).

## GitHub (user story 5)

| Route | Body | Answer |
|---|---|---|
| `GET /api/github/issues[?refresh=1]` | - | the tool's `github-issues --json` (cached 60 s); 502 `tool-failed`/`refused` with the tool's reason when GitHub cannot be read |
| `POST /api/import-github` (344, unchanged) | `{base, number \| label, area?, type?, severity?, dryRun?}` | `ChangeResult` (dry run: `notices`, nothing written, no tray entry) |
| `POST /api/import-github/batch` | `{base, issues: [{number, area, type, severity}] (1..50)}` | `{results: [{number, ok, slug?, refused?}], ...ChangeResult}` |

# Contract: proposals of the planning conversation (feature 429)

Feature 437 adds the *Auto-apply* mode (the server applies a finished reply's proposals itself, by
the *Applying* path below, never forced): `specs/437-chat-auto-apply/contracts/auto-apply.md`.
Since 437 a dismissal is refused (409 `busy`) while an apply of the same proposal runs.

## The block Claude writes

````text
```tc-proposal
{"kind": "section", "section": "Decisions", "append": "- Attachments live in the item folder - the run reads them (2026-11-29)", "reason": "agreed above"}
```
````

One JSON object per block; any number of blocks per reply. Schemas (zod, `packages/shared`):

| kind | fields |
|---|---|
| `section` | `section`: `Problem` \| `Evidence` \| `Expected` \| `Decisions` \| `Approach` \| `Notes`; exactly one of `text` (the whole new section) or `append`; text 1..20,000 chars, no `#` / `##` heading (also indented or setext) and no unclosed fence outside code blocks |
| `fields` | `set`: object with at least one of `title` (1..80), `severity` (0..10), `effort` (`S` `M` `L` `XL`), `area` (legend), `who` (`agent` `person` `both`), `depends-on` (slugs), `related` (slugs) |
| `new-item` | `title`, `type` (`bug` `feature` `improvement` `tech-debt`), `severity`, `area`, `who`, `effort`?, `problem`, `evidence`, `expected` |

all with `reason` (1..300 chars). Unknown keys are refused. A block that is not JSON or does not
match becomes a proposal of kind `invalid` with the parse or validation message.

## Extraction

At the end of a turn (`done`, and also `stopped` / `failed` for the blocks complete so far) the
server parses ```` ```tc-proposal ```` blocks of the reply (closed fences only), creates the
proposals in order, and records `seen` from the item as it was when the message was sent (what
Claude was given; review 429):
`section` → the section's text (null when missing); `fields` → the current value of each field
being set. The turn's stored text keeps the blocks; the page renders each block as its card.

## Applying (HTTP, `contracts/http-api.md`)

- `section` → `body` (`markdown` for `text`, `append` for `append`), `log` = `planning
  conversation: <reason>`.
- `fields` → `set` with the pairs; `log` as above.
- `new-item` → `new` (Inbox) with `--source manual --related <slug>`, the evidence extended by
  "Split off in the planning conversation of `<slug>` (YYYY-MM-DD)."
- Before running: a `section` proposal with `text` is stale when the item's section differs from
  `seen` (normalised line ends, trailing blank lines ignored); a `fields` proposal is stale when a
  field's current value differs from `seen`. Stale → 409 `stale` with the current values; the
  proposal stays `open`. The maintainer may send an edited payload (`payload` in the request);
  an edited payload is validated by the same schema; with `force: true` the stale check is
  skipped (the page offers it after showing the current text: "apply over the current text").
- A tool refusal → the proposal becomes `refused` with the tool's text (it may be applied again).
- Success → `applied`, `applied` = the payload used; for `new-item` the outcome is the new slug.

## Outcomes told to Claude

Every message after a proposal changed state starts with:

```text
# Outcomes of your proposals (data)
- 3.1 applied (edited by the maintainer: {"kind":"section",...})
- 3.2 dismissed
- 4.1 refused: <reason>
```

## Planning hold

Not a proposal: `POST /items/{slug}/block` with reason `being planned` and
`POST /items/{slug}/unblock` with note `planned`, offered by the conversation page.

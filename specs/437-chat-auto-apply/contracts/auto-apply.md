# Contract - 437 Auto-apply of chat proposals

Extends `specs/429-item-planning-chat/contracts/proposals.md`.

## HTTP

`POST /api/items/{slug}/chat/auto-apply`

- 404 `not-found` for an item not on the board (review 437, N4).

- Body: `{ "on": true | false | null }` (`null` = follow the stored default again).
- Answer 200: the conversation (`Conversation`, with `autoApply` set).
- 400 `invalid-request` for another body; the slug is validated by form like the other chat routes.
- Changes only the app's state file `chats/<slug>.json`; no backlog file, no tray entry.

`GET /api/settings` / `PUT /api/settings`: the settings carry `chatAutoApply` (boolean, default
false).

`GET /api/items/{slug}/chat`: the conversation carries `autoApply`, `autoApplyTold`, and each proposal
`auto` (data-model.md).

## Server behaviour

0. `POST /api/items/{slug}/chat/proposals/{id}/dismiss` answers 409 `busy` while an apply of the
   same proposal runs (manual or automatic; review 437) - before, the dismissal was accepted and
   then written over by that apply.

1. `send`: the effective mode is remembered for the turn; before `takeOutcomes` the item's running
   automatic applies are awaited; when the effective mode differs from `autoApplyTold` (or the
   message is the first), a block `# Proposal mode (data)` states it, and `autoApplyTold` is set.
2. `finishTurn` (turn `done`): when the mode was on at send and is on now, every proposal of the
   turn with state `open` and a payload is marked `auto: pending`, then applied one after another
   with `apply(slug, id, { base: {} }, auto=true)` - pinned to the revision of the item it read for
   its checks (a hand edit saved before the write refuses it: `changed-underneath`); success -> `auto: applied`; any error -> `auto: skipped`
   with the reason (state stays `open`, or `refused` when the tool refused). A proposal decided by
   the maintainer meanwhile is left as decided with `auto: null`.
3. `finishTurn` (turn `stopped` / `failed`) with the mode on: open proposals get `auto: skipped`
   ("the reply did not finish - not applied automatically").
4. Mode on at end, off at send: open proposals get `auto: skipped` ("Auto-apply was off when the
   message was sent").
5. Loading a conversation (`get`, after a restart): `auto: pending` -> `skipped` ("the app stopped during the automatic apply - look at the item and the change tray before applying").
6. Outcomes block: `- <id> applied automatically[ as item <slug>]`; `- <id> not applied
   automatically: <reason>; it waits for the maintainer` for an open skipped one.

## Reasons (texts on the card, after "Not applied automatically: ")

| Cause | Reason |
|---|---|
| stale | the item changed since Claude read it - look at the current text before applying |
| refused | the tool's refusal text |
| frozen | the item a run works on is frozen |
| gate / other error | the error text |
| reply not finished | the reply did not finish |
| mode off at send | Auto-apply was off when the message was sent |
| restart | the app stopped during the automatic apply - look at the item and the change tray before applying |
| mode off at the end | Auto-apply was turned off before the reply ended |
| item unknown at send | the item could not be read when the message was sent - look at it before applying |
| Decisions replaced, a line lost | it would remove or reword N of your decisions - a replacement of the Decisions waits for your review |

## Page

- Switch: a checkbox labelled *Auto-apply* next to the composer; checked = effective mode; toggling
  posts `on: !current`.
- Card: `applied` + `auto.applied` -> a line `Auto-applied: <Change a section - <section> | Change
  fields - <names> | New Inbox item - <created slug>>`, button with `aria-expanded`, expanding to the
  decided card; `auto.pending` -> line "Applying automatically…"; `auto.skipped` -> the full card
  with an alert "Not applied automatically: <reason>".
- Texts: empty state and composer note per mode.
- Settings page: checkbox "Apply Claude's proposals automatically (the default of a conversation's
  Auto-apply switch)".

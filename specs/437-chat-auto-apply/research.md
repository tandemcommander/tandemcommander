# Research - 437 chat auto-apply

## R1 Where the automatic apply runs

- Decision: on the server, started from `ChatService.finishTurn` after `recordProposals`, for a turn
  that ended `done`.
- Rationale: the turn ends on the server whether a page is open or not; one place applies once for
  several tabs; it reuses `apply()` with its per-proposal guard and per-item chain (review 429).
- Alternatives: the page applies after `done` (rejected: closed page = nothing applied, two tabs =
  two applies refused by the guard, a reason only in one tab).

## R2 The path of an automatic apply

- Decision: `ChatService.apply(slug, id, { base: {} }, auto=true)` - the card's *Apply* path (no
  `force`, no edited payload); with `auto` the write is pinned to the revision of the item read for
  its checks (review 437, round 2), and a replacement of *Decisions* that drops a line is refused
  (round 1).
- Rationale: FR-003 "the same path"; the duplicate-append check, the staleness check, the frozen
  item, the gate and the tray come with it. Errors are caught: `stale`, `frozen-item`, `refused`,
  gate / queue errors become the proposal's `auto.reason`; a `refused` already sets state `refused`.

## R3 Mode at send and at end

- Decision: `LiveChat.autoApply` = the effective mode when the message was sent; at turn end the
  effective mode is read again; both must be on. When only the end is on, the proposals are marked
  `auto: { state: "skipped", reason: "Auto-apply was off when the message was sent" }`.
- Rationale: Claude writes proposals for the mode it was told (prompt); applying a reply written
  for review would apply what Claude expected to be reviewed.

## R4 Waiting proposals and a restart

- Decision: proposals to be applied are marked `auto.state = "pending"` synchronously in
  `finishTurn` (so the page shows "Applying automatically…" instead of a card flashing), then
  applied in order. `get()` (loading a conversation after a restart) turns a `pending` into
  `skipped` with "the app stopped during the automatic apply - look at the item and the change tray before applying" - never applied later.

## R5 The next message

- Decision: `send` awaits the item's running auto-apply chain (`autoApplies` map) before
  `takeOutcomes`; the outcomes block says `applied automatically` and, for open proposals the
  automatic apply skipped, `not applied automatically: <reason>; it waits for the maintainer`
  (their `rev` advanced when skipped, so they are told once).

## R6 Telling Claude the mode

- Decision: a short data block `# Proposal mode (data)` in the first message and in a later
  message whenever the effective mode differs from `Conversation.autoApplyTold`; the prompt
  `chat.md` describes both modes.

## R7 The per-conversation choice

- Decision: `Conversation.autoApply: boolean | null` (null follows the stored default), set by
  `POST /api/items/:slug/chat/auto-apply { on: boolean | null }`; reset creates a conversation with
  null. The route needs no item lookup beyond the slug form (the conversation file is the app's
  state, not the backlog).

## R8 Showing an auto-applied proposal

- Decision: `ProposalCard` renders `state === "applied" && auto?.state === "applied"` as one line
  (`Auto-applied: <kind> - <target>`, button `aria-expanded`) that expands to the card body with
  the diff against `seen` (the existing decided rendering); `auto.state === "pending"` as a line
  "Applying automatically…"; `auto.state === "skipped"` adds an `Alert` "Not applied automatically:
  <reason>" to the normal card.

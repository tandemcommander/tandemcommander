---
title: Item chat: an Auto-apply mode that applies Claude's proposals without review cards
type: improvement
status: in-progress
severity: 4
area: tooling
source: manual
who: agent
created: 2026-11-30
updated: 2026-12-01
verified: 2026-12-01 d0a9bd5a
effort: M
feature: 437
related: []
depends-on: []
reason: -
---

# Item chat: an Auto-apply mode that applies Claude's proposals without review cards

## Problem

The maintainer plans an item in the backlog app's item chat (features 371, 429). Claude's replies carry proposals (a section change, field changes, a new Inbox item), and each one is shown as a full card with a diff. Nothing changes until the maintainer presses *Apply*, *Edit then apply* or *Dismiss* on each card. The maintainer does not read the proposed texts; they only want to talk, and the agreed changes should be saved as they go. Today every reply means extra clicks, and the large diff cards push the conversation apart. There is no setting that applies the proposals by default.

## Evidence

By reading at d8a101f6; not measured in a browser.

- Proposals are recorded as `open` when a turn ends: `recordProposals` in `tools/backlog-app/packages/server/src/chat/proposals.ts:86-112` (`state: invalid ? "invalid" : "open"`, line 101). Nothing applies them on the server's own initiative.
- Applying is a separate request the maintainer starts: `POST /items/:slug/chat/proposals/:id/apply` and `/dismiss` in `tools/backlog-app/packages/server/src/api/chat.ts:50-61`, which call `apply()` (`tools/backlog-app/packages/server/src/chat/service.ts:999`, with a per-proposal busy guard at line 1010) and `dismiss()` (`service.ts:1114`).
- The card: `ProposalCard` in `tools/backlog-app/packages/web/src/features/chat/proposal-card.tsx:429-658`. It always renders the full diff (`SectionChange` / `FieldsChange` / `NewItemChange`, lines 547-563) and the *Apply* / *Edit then apply* / *Dismiss* buttons for an `open` or `refused` proposal (lines 611-639). An applied card stays expanded with only `opacity-80` (line 519). A success toast says "Undo in the change tray takes it back" (line 471). A stale section produces a "The item changed since the proposal was made" alert with *Apply over the current text* (lines 574-608).
- The conversation promises the opposite: the empty-state text in `tools/backlog-app/packages/web/src/features/chat/chat-panel.tsx:378` ("nothing changes until you apply one"), the note at line 534, and Claude's prompt `tools/backlog-app/packages/server/src/ai/prompts/chat.md:13-14` and 46-47 ("the maintainer applies or dismisses each proposal", "nothing changes until the maintainer applies it").
- Decisions are bound by a standing rule: `CLAUDE.md` *Never lose the user's data* (429) says an item's `## Decisions` are the maintainer's and an agent never adds or changes one on its own. `chat.md:27-32` lets Claude propose a decision only when the maintainer has settled the point.

## Expected

- The item chat has an *Auto-apply* switch. Its default is a stored app setting that the maintainer can set once (for example ON), and it can also be toggled for the open conversation.
- With *Auto-apply* on, each valid proposal of a finished reply is applied automatically through the same path as *Apply* (backlog tool, change tray with Undo, write gate, frozen-item check). It is then shown as a collapsed line, for example "Auto-applied: Change a section - Decisions", which the maintainer can expand to see the diff. Several proposals of one reply are applied in order.
- A proposal that cannot be applied automatically stays an expanded card with its buttons and a visible reason, so the maintainer is told. This covers a tool refusal, a stale section (the item changed since Claude read it), an invalid block, and an item that is frozen or gated. Nothing is applied silently over a changed section.
- With *Auto-apply* off, the behaviour is the same as today.
- The texts that say "nothing changes until you apply" (`chat-panel.tsx`, `chat.md`) match the mode in use, and Claude is told which mode is active.
- Server and e2e tests cover these cases: an auto-applied section, fields and new-item proposal; a stale or refused proposal falling back to a card; Undo of an auto-applied change from the tray; and the default stored and read back.

## Log

- 2026-11-30 — created (source manual)
- 2026-11-30 — moved to Next position 1
- 2026-12-01 — verified at d0a9bd5a: present at d0a9bd5a: no auto-apply in server or web; recordProposals leaves every block open, only POST apply decides
- 2026-12-01 — run started, feature 437

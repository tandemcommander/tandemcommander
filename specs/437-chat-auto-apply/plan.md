# Implementation Plan: Item chat - an Auto-apply mode

**Branch**: `437-chat-auto-apply` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/437-chat-auto-apply/spec.md`

## Summary

The backlog app's item chat (371, 429) records every valid `tc-proposal` block of a reply as an
`open` proposal and changes nothing until the maintainer presses *Apply* on its card. This feature
adds an *Auto-apply* mode: a stored default in the settings (`chatAutoApply`, built-in off) and a
per-conversation choice (`Conversation.autoApply`, null = follow the default) toggled by a switch
next to the composer. When a reply ends normally with the mode on both at send and at end, the
server applies the reply's valid proposals one after another through the existing
`ChatService.apply` (backlog tool, write queue, tray with Undo, gate, frozen item, duplicate and
staleness checks, never `force`) and records the result on each proposal (`Proposal.auto`). The
card shows an auto-applied proposal as one collapsed line ("Auto-applied: Change a section -
Decisions") that expands to the applied diff; a proposal that could not be applied stays a full
card with *Not applied automatically: <reason>*. Texts of the page and Claude's prompt describe both
modes; Claude is told the active mode at the first message and whenever it changes, and the outcomes
block names the automatic results.

Maintainer decisions followed: none (the item has none). The run's own choices are the spec's
*Clarifications* (default off, server-side apply, *Decisions* included, mode at send and at end,
collapsed line kept).

## Technical Context

**Language/Version**: TypeScript on Node 24 (server, `--experimental-strip-types` style `.ts`
imports), React 19 + Vite (web), zod schemas in `packages/shared`.
**Primary Dependencies**: Hono (routes), TanStack Query (web), zod, Playwright (e2e), vitest.
**Storage**: the app's state folder `.git/tandem-backlog-app/` - `settings.json` (settings),
`chats/<slug>.json` (conversations with proposals). No repository file format changes.
**Testing**: `npm run check` (typecheck, eslint, prettier, vitest) and `npm run test:e2e`
(Playwright on Edge with the fake claude) in `tools/backlog-app/`.
**Target Platform**: localhost web app on Windows 11.
**Project Type**: web app (server + web client + shared package), a development tool outside the
product.
**Performance Goals**: automatic applies of one reply finish within the time of the same number of
manual applies (each is one backlog-tool command through the write queue).
**Constraints**: every change goes through the write queue and `bin/backlog.sh` (CLAUDE.md, 371);
the frozen item is never changed; nothing is forced over a stale section.
**Scale/Scope**: one conversation per item, a few proposals per reply.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

- I. Build Reproducibility - the product build is untouched; the app's `npm run check` and
  `npm run build` stay the gates. PASS.
- II. Backward Compatibility - stored files gain optional fields with defaults (`settings.json`
  `chatAutoApply` false, a conversation's `autoApply` / `autoApplyTold` null, a proposal's `auto`
  null): files written before read unchanged and behave as today. PASS.
- III. Incremental Modernization - local changes in the app's chat service, schemas and two
  components. PASS.
- IV. Windows Platform Commitment - not affected. PASS.
- V. Plugin Architecture Preservation - not affected. PASS.
- VI. UI Consistency - the switch and the collapsed line use the app's primitives (checkbox label,
  `Badge`, `Alert`, the card's diff). PASS.

No public claim, network, product stored-data, installer, plug-in or translation change
(stop-rules §1 maintainer-owned list): the app is a development tool outside the product. CLAUDE.md
standing rule 429 (*Decisions* are the maintainer's, an agent never adds one on its own): the switch
is the maintainer's own act, every decision Claude proposes still needs a point the maintainer
settled (prompt), and each auto-applied change is in the tray with Undo - Clarifications Q3.

Post-design re-check: PASS (no change).

## Project Structure

### Documentation (this feature)

```text
specs/437-chat-auto-apply/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/auto-apply.md
├── fix-log.md
└── tasks.md
```

### Source Code

```text
tools/backlog-app/
├── packages/shared/src/schemas/app-state.ts      # SettingsSchema.chatAutoApply
├── packages/shared/src/schemas/chat.ts           # Conversation.autoApply / autoApplyTold, request schema
├── packages/shared/src/proposals/schemas.ts      # Proposal.auto
├── packages/server/src/chat/proposals.ts         # takeOutcomes: automatic results; autoMode text
├── packages/server/src/chat/service.ts           # mode at send / end, autoApplyTurn, setAutoApply, restart
├── packages/server/src/api/chat.ts               # POST /items/:slug/chat/auto-apply
├── packages/server/src/ai/prompts/chat.md        # both modes
├── packages/server/test/planning.test.ts         # server tests (feature 437 block)
├── packages/server/test/fixtures/fake-claude-chat.mjs  # unchanged proposal words reused
├── packages/web/src/features/chat/chat-panel.tsx # switch, mode texts
├── packages/web/src/features/chat/proposal-card.tsx # collapsed line, waiting line, reason
├── packages/web/src/features/settings/settings-page.tsx # stored default
└── e2e/us10-auto-apply.spec.ts                   # e2e
```

**Structure Decision**: the existing three packages; no new module.

## Complexity Tracking

None.

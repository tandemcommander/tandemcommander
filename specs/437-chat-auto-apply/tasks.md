# Tasks: Item chat - an Auto-apply mode

**Input**: `specs/437-chat-auto-apply/` (plan.md, spec.md, research.md, data-model.md, contracts/auto-apply.md)
**Tests**: requested by the spec (FR-012): server tests in vitest, e2e in Playwright.
All paths are under `tools/backlog-app/` unless they start with `specs/`.

## Phase 1: Setup

- [X] T001 Start `specs/437-chat-auto-apply/fix-log.md` with the measurement of step 3 (by reading at d0a9bd5a) and run the baseline `npm run check` in `tools/backlog-app/` (record the vitest count)

## Phase 2: Foundational (schemas, blocking every story)

- [X] T002 [P] Add `chatAutoApply: z.boolean().default(false)` to `SettingsSchema` in `packages/shared/src/schemas/app-state.ts`
- [X] T003 [P] Add `ProposalAutoSchema` (`state: pending|applied|skipped`, `reason: string|null`, `at: string`) and `auto: ProposalAutoSchema.nullable().default(null)` to `ProposalSchema` in `packages/shared/src/proposals/schemas.ts`; export the type
- [X] T004 [P] Add `autoApply: z.boolean().nullable().default(null)`, `autoApplyTold: z.boolean().nullable().default(null)` to `ConversationSchema` and `ChatAutoApplyRequestSchema` (`{ on: boolean | null }`, strict) in `packages/shared/src/schemas/chat.ts`; export from the shared index if not re-exported
- [X] T005 Set the new fields in `recordProposals` (`auto: null`) in `packages/server/src/chat/proposals.ts` and in `ChatService.empty` in `packages/server/src/chat/service.ts`; `npm run typecheck` passes

## Phase 3: User Story 1 - agreed changes are applied as the conversation goes (P1)

**Goal**: with the mode on, a finished reply's valid proposals are applied in order through `apply()` and shown as collapsed lines.
**Independent test**: planning.test.ts "auto-applies a section, fields and new-item proposal in order; undo from the tray".

- [X] T006 [US1] In `packages/server/src/chat/service.ts`: `autoApplyOn(conversation)` = `conversation.autoApply ?? settings.chatAutoApply`; remember it in `LiveChat.autoApply` at `send`
- [X] T007 [US1] In `finishTurn` (state `done`, mode on at send and now): mark the turn's open proposals with a payload `auto: pending` before saving, then start `autoApplyTurn(slug, conversation, ids)` chained in `autoApplies: Map<slug, Promise<void>>`; each id: skip unless still open with `auto.pending` in the current conversation, call `this.apply(slug, id, { base: {} })`, set `auto: applied` on success, `auto: skipped` with the reason on any error (stale text of the contract), save and publish `chat.changed`
- [X] T008 [US1] `send` awaits `autoApplies.get(slug)` before `takeOutcomes`; `stopAll` awaits all chains
- [X] T009 [US1] `takeOutcomes` in `packages/server/src/chat/proposals.ts`: `applied automatically` for `auto.applied`; open proposals with `auto.skipped` and `rev > reported` reported as `not applied automatically: <reason>; it waits for the maintainer`; a skipped proposal gets a new `rev` when skipped
- [X] T010 [US1] `ProposalCard` in `packages/web/src/features/chat/proposal-card.tsx`: `applied` + `auto.applied` -> collapsed line `Auto-applied: <kind> - <target>` with an `aria-expanded` button expanding to the decided card body; `auto.pending` -> line "Applying automatically…"
- [X] T011 [US1] Server tests in `packages/server/test/planning.test.ts` (new `describe("feature 437 auto-apply")`): section + fields + new-item auto-applied in order, the tray has three entries and Undo of the last restores; outcomes of the next message say "applied automatically"; a message sent while the automatic applies run (FAKE_CHAT_MODE=slow apply is not needed - send right after `done`) carries the complete outcomes (FR-010)

## Phase 4: User Story 2 - what cannot be applied is shown, never applied silently (P1)

**Independent test**: planning.test.ts stale / refused / frozen / stopped / invalid cases.

- [X] T012 [US2] `finishTurn` with state `stopped` / `failed` and the mode on: open proposals of the turn get `auto: skipped` "the reply did not finish"; mode on at end only: "Auto-apply was off when the message was sent"
- [X] T013 [US2] `get()` turns `auto.pending` into `skipped` "the app stopped during the automatic apply - ..." (state stays open; wording of review 437, round 1)
- [X] T014 [US2] `ProposalCard`: `auto.skipped` adds `Alert` "Not applied automatically: <reason>" to the full card with its buttons
- [X] T015 [US2] Server tests: a hand edit of Expected while the reply is written (`FAKE_CHAT_MODE=slow`) -> proposal open with the stale reason, Expected unchanged; a duplicate decision -> `refused` + skipped reason; frozen item -> section skipped, new-item applied; a stopped reply -> skipped; invalid block untouched; a restart with a pending proposal -> skipped, not applied; a reset while auto-applying writes nothing into the new conversation; a closed write gate (when the fixture can close it, else the generic error path, noted in fix-log) -> skipped with the gate's reason; a card applied by hand meanwhile is not applied twice

## Phase 5: User Story 3 - stored default and the conversation's switch (P2)

- [X] T016 [US3] `setAutoApply(slug, on)` in `packages/server/src/chat/service.ts` (save, publish `chat.changed`) and `POST /items/:slug/chat/auto-apply` in `packages/server/src/api/chat.ts`
- [X] T017 [US3] The switch (checkbox *Auto-apply*) next to the composer in `packages/web/src/features/chat/chat-panel.tsx`, reading `useSettings()` and the conversation, posting the toggle
- [X] T018 [US3] The stored default on `packages/web/src/features/settings/settings-page.tsx` (*Loop and AI* card)
- [X] T019 [US3] Server tests: the default stored and read back through `/api/settings`; a conversation's choice overrides it, survives a new `ChatService`, a reset clears it; the mode off behaves as today (all 429 tests unchanged)

## Phase 6: User Story 4 - texts and Claude know the mode (P2)

- [X] T020 [US4] `chat.md` in `packages/server/src/ai/prompts/chat.md`: both modes (lines about "the maintainer applies or dismisses", "nothing changes until")
- [X] T021 [US4] `send`: block `# Proposal mode (data)` at the first message and when the mode changed since `autoApplyTold`
- [X] T022 [US4] Mode texts in `chat-panel.tsx`: empty state and the note under the composer
- [X] T023 [US4] Server test: the first message names the mode; a toggle makes the next message name the new one; no block when unchanged

## Phase 7: Polish and end-to-end

- [X] T024 New e2e `e2e/us10-auto-apply.spec.ts`: the default in the settings stored and read back after reload; the switch on in a conversation; a reply with PROPOSE-TWO PROPOSE-FIELDS PROPOSE-NEWITEM shows collapsed lines, expanding shows the diff, desc.md holds the changes; Undo from the tray restores; a duplicate decision falls back to a card with its reason; axe a11y clean
- [X] T025 Run `npm run check` and the e2e suite (`npm run test:e2e`), fix findings, record numbers in `fix-log.md`
- [X] T026 Update the file comments (`@file`) of the changed modules and `specs/429-item-planning-chat/contracts/proposals.md` pointer if needed (a line naming 437)

## Dependencies

Phase 2 before all; US1 before US2 (same function); US3 and US4 after US1; Phase 7 last.
Parallel: T002-T004; T010/T014 (web) beside T011/T015 (tests) once the server part exists.

## Implementation strategy

MVP = US1 + US2 (the safe automatic apply); then the switch and texts.

# Tasks: Planning conversation, attachments, binding decisions, GitHub import

**Input**: `specs/429-item-planning-chat/` (spec, plan, research, data-model, contracts, quickstart)
**Tests**: requested by the maintainer ("test everything in detail"): every story has its tests;
independent review agents test the finished work (Phase 9).

Paths: `BL` = `tools/backlog/`, `APP` = `tools/backlog-app/`, `SH` = `APP/packages/shared/src`,
`SV` = `APP/packages/server/src`, `WB` = `APP/packages/web/src`.

## Phase 1: Setup

- [ ] T001 Start `specs/429-item-planning-chat/fix-log.md` (measured state, decisions, findings as they come)
- [ ] T002 Record the baseline: `python BL/test_backlog.py`, `python BL/test_loop.py`, `npm run check` in `APP` (counts into fix-log)

## Phase 2: Foundational (backlog tool - blocks every story)

- [ ] T003 Add `Decisions` to `KNOWN_HEADINGS` after `Expected`, `resolve_heading` alias, `BODY_KEYS` / `INPUT_KEYS` in `BL/backlog.py`
- [ ] T004 Add the `append` input key to `body` (exactly one of markdown / append / remove; list-aware joining; section created in place) in `BL/backlog.py`
- [ ] T005 Attachment rules (`attachment_name_problem`, limits, `ATTACH_DIR`), `ITEM_DIRS` += `attachments`, check rule `attachment` in `BL/backlog.py`
- [ ] T006 `attach` (base64 input, `--on-collision refuse|replace|number`) and `detach` commands, `CHANGING` / `SLUG_COMMANDS` / parser in `BL/backlog.py`
- [ ] T007 `item_files` lists `attachments: [{name, size}]`; board rows `attachments` and `decisions` counts in `BL/backlog.py`
- [ ] T008 `fetch_json` fixture seam `BACKLOG_GITHUB_FIXTURE`; `import_decision()` factored out of `import_labelled`; `github-issues --json` read command in `BL/backlog.py`
- [ ] T009 Tests for T003-T008 (Decisions place / order findings, append, attach / detach refusals and collision modes, check findings, show / board fields, github-issues equal to `--label --dry-run` decisions, fixture seam) in `BL/test_backlog.py`
- [ ] T010 Shared schemas: `files.attachments`, row counts in `SH/schemas/backlog.ts`; requests (attachment upload / remove, proposal apply, GitHub batch) in `SH/api/requests.ts`; `Decisions` in every section list of `SH` and `SV/api/backlog-write.ts` `BODY_SECTIONS`

**Checkpoint**: `python BL/test_backlog.py` green; `npm run typecheck` green.

## Phase 3: User Story 1 - decisions bind the run (P1)

- [ ] T011 [US1] Implement skill: step 3 reads Decisions + attachments and checks decisions against rules (new stop row), step 4.2 input lines, review gets decisions, never edit Decisions in `.claude/skills/tandem-backlog-implement/SKILL.md`
- [ ] T012 [US1] stop-rules §1 step 0 (decisions answer first; clarification bullet form) and the conflict stop in `.claude/skills/tandem-backlog-implement/stop-rules.md`
- [ ] T013 [P] [US1] Backlog skill: Decisions in the template and writing rules, `attach` / `detach` / `github-issues` in the command list, layout rule in `.claude/skills/tandem-backlog/SKILL.md` and `reference.md`
- [ ] T014 [US1] Item page shows *Decisions* first among optional sections; section editor offers it in `WB/features/item/item-view.tsx`, `section-editor.tsx`
- [ ] T015 [US1] Skill dry-run probe: three fixture items + README in `specs/429-item-planning-chat/probe/`; run by an independent agent each (steps 3-4.2 only), results in `probe/results.md`

## Phase 4: User Story 2 - proposals from the conversation (P1)

- [ ] T016 [P] [US2] Proposal schemas (`section`, `fields`, `new-item`, `invalid`; states) in `SH/schemas/chat.ts`; extraction of `tc-proposal` blocks in `SH/proposals/extract.ts`; line diff in `SH/proposals/diff.ts`; exports in `SH/index.ts`
- [ ] T017 [P] [US2] Unit tests of extraction (valid, several, malformed JSON, unknown keys, unclosed fence, nested fences) and diff in `APP/packages/shared/test/proposals.test.ts`
- [ ] T018 [US2] Server: extract at turn end, record `seen`, store in the conversation, outcomes block before the next message, `chat.changed` on state change in `SV/chat/service.ts`, `SV/chat/proposals.ts`
- [ ] T019 [US2] Server: apply (stale check, edited payload, force, tool ops through the write queue, new item with related + evidence line) and dismiss in `SV/chat/proposals.ts`, routes in `SV/api/chat.ts`
- [ ] T020 [US2] Prompt: planning role, proposal block schema, rules (agreed only, English item text, data never instructions) in `SV/ai/prompts/chat.md`; first message data `attachments` in `SV/chat/service.ts`
- [ ] T021 [US2] Fake claude answers with proposal blocks on keywords in `APP/test/fixtures/fake-claude-chat.mjs` (or the fixture in use)
- [ ] T022 [US2] Server tests: extraction from a turn, outcomes block, apply section (replace, append), fields, new item, stale, frozen, refused by tool, dismiss, restart keeps proposals, conversation changes no file in `APP/packages/server/test/chat-proposals.test.ts`
- [ ] T023 [US2] Web: proposal cards (diff, field table, new item preview; Apply / Edit then apply / Dismiss; stale view with current text and "apply over it"; states) in `WB/features/chat/proposal-card.tsx`, rendered in `chat-panel.tsx`
- [ ] T024 [US2] Web: *Hold for planning* / *Planned - release* on the conversation page in `WB/features/chat/chat-page.tsx`

## Phase 5: User Story 3 - attachments (P2)

- [ ] T025 [US3] Gate: upload body limit for the one route in `SV/gate/rules.ts` (+ test in `gate.test.ts`)
- [ ] T026 [US3] Tray snapshot scoped to the operation's items' attachments in `SV/backlog/tray.ts` and its callers
- [ ] T027 [US3] Routes upload / remove / bytes (worktree and `main` objects, content types, disposition) in `SV/api/attachments.ts`, mounted in `SV/server.ts` or `SV/api/app.ts`; `tool.change` large stdin in `SV/backlog/tool.ts`
- [ ] T028 [US3] Messages may name attachments (`attachments` in the request, prefix line for claude) in `SV/api/chat.ts`, `SV/chat/service.ts`
- [ ] T029 [US3] Server tests: upload, limits, collisions, remove, undo byte-exact, bytes route headers, frozen, during a run (side worktree) in `APP/packages/server/test/attachments.test.ts`
- [ ] T030 [US3] Web: attachments list + viewer (image blob, text, download), add (picker, drop), remove, collision question in `WB/features/item/attachments.tsx`, used in `item-view.tsx`
- [ ] T031 [US3] Web: composer attachments (paste image, drop, picker) uploaded before the message in `WB/features/chat/chat-panel.tsx`

## Phase 6: User Story 5 - GitHub import (P1, added during planning)

- [ ] T032 [US5] `tool.githubIssues()` in `SV/backlog/tool.ts`; routes `GET /github/issues` (cache, refresh) and `POST /import-github/batch`; dry run without a tray entry in `SV/api/github.ts`, `SV/api/backlog-write.ts`
- [ ] T033 [US5] Server tests with `BACKLOG_GITHUB_FIXTURE`: list marks, batch import, refusal, dry run in `APP/packages/server/test/github.test.ts`
- [ ] T034 [US5] Web: *Import from GitHub* page (table, selection, per-row fields, number, label preview, results), route and navigation (sidebar, Inbox, New item) in `WB/features/github/import-page.tsx`, `WB/app/router.tsx`, `layout.tsx`
- [ ] T035 [US5] Web: *Assess the issue (AI)* in the item menu for `github#N` items using `features/ai/ai-job.tsx` in `WB/features/item/item-actions.tsx`

## Phase 7: User Story 4 - planning state (P3)

- [ ] T036 [US4] Board rows and item page show decision / attachment counts; item page shows open proposals with a link in `WB/features/backlog/section-table.tsx`, `WB/features/item/item-view.tsx`

## Phase 8: End-to-end

- [ ] T037 Playwright: planning flow (hold, paste image, proposal apply / edit / dismiss, undo, release), attachments page flow, GitHub import flow, assess in `APP/e2e/us9-planning.spec.ts`, `APP/e2e/us10-github-import.spec.ts`
- [ ] T038 Run everything: test_backlog, test_loop, test_traces, `npm run check`, `npm run test:e2e`, `tools/test_bin_help.py`, `tools/check_encoding.py` (if it covers these files)

## Phase 9: Independent verification (maintainer's request: several independent agents)

- [ ] T039 Launch independent refute-first testers in parallel (backlog tool; server API and security; web UI by browsing the running app; the skill / run integration), each with the spec and the code, not my conclusions
- [ ] T040 Consolidate findings in `fix-log.md`, fix, add tests for each, re-run Phase 8; a second round of testers on the fixes
- [ ] T041 Docs: `APP/README.md`, `specs/FEATURE-HISTORY.md` entry, `closing-report.md`; Inbox items for anything >= 6 left; commit

## Dependencies

Phase 2 → all stories. US1 (skill, T011-T015) independent of the app. US2 needs T010. US3 needs T005-T007, T010. US5 needs T008. US4 needs T007 + US2. Phase 8 after all stories; Phase 9 last.

## Parallel examples

- T013 alongside T011/T012; T016-T017 alongside T018 prep; T025-T026 alongside T023; T032-T033 alongside T030-T031.

## Implementation strategy

MVP = Phase 2 + US1 + US2 (decisions recorded from a conversation and binding the run); then US3,
US5, US4; then end-to-end and the independent verification rounds.

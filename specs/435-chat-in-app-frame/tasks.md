# Tasks: The item conversation opens in the app's frame and keeps to a reading width

**Input**: `specs/435-chat-in-app-frame/` (plan.md, spec.md, research.md, data-model.md, contracts/chat-page-ui.md, quickstart.md)
**Tests**: requested by the spec (FR-009) - the new e2e check and the updated specs.
All paths are under `tools/backlog-app/` unless they start with `specs/`.

## Phase 1: Setup

- [ ] T001 Start `specs/435-chat-in-app-frame/fix-log.md` with the measurement at 65ef94bc (the `chat-frame` spec failing, 295 characters per line, no `navigation "Main"`)

## Phase 2: Foundational

- [ ] T002 Add the `WIDE-REPLY` keyword (a long paragraph, a 300-character code line, a 14-column table) to `packages/server/test/fixtures/fake-claude-chat.mjs` and its header comment
- [ ] T003 Define `--reading-column` (32rem) and `.reading-column` (width 100 %, max-width, margin-inline auto) once in `packages/web/src/index.css`

## Phase 3: User Story 1 - the conversation is a page of the app (P1)

**Goal**: same window, frame, Back, Ctrl+click. **Independent test**: `e2e/chat-frame.spec.ts` test 1.

- [ ] T004 [US1] Write the frame test in `e2e/chat-frame.spec.ts` (link `href` without `target`, same window, `navigation "Main"`, one `main`, palette, Back / Forward, sidebar to the backlog, Ctrl+click opens a tab)
- [ ] T005 [US1] Remove the frameless branch (`bare`) and its comment from `Layout()` in `packages/web/src/app/layout.tsx` (drop the unused router-state import if any)
- [ ] T006 [US1] Make *Chat about this item* and *Open the conversation* TanStack `Link`s to `/items/$slug/chat` (no `target`) in `packages/web/src/features/item/item-view.tsx`
- [ ] T007 [US1] In `packages/web/src/features/chat/chat-page.tsx`: the page root fills the frame's main (`flex min-h-0 flex-1 flex-col`), its own `<main>` becomes a `div`, the essentials become `<section aria-label="The item">`; the file comment says the page is in the frame (FR-014 of 371 superseded)
- [ ] T008 [P] [US1] Update the route comment in `packages/web/src/app/router.tsx`

## Phase 4: User Story 2 - readable on a wide screen (P1)

**Goal**: 60-80 characters per line at 1920 px, centred, wide blocks scroll inside. **Independent test**: `e2e/chat-frame.spec.ts` test 2.

- [ ] T009 [US2] Write the reading-width test in `e2e/chat-frame.spec.ts` (characters per rendered line, centring, essentials and composer inside the column, `pre` / `table` overflow inside, no sideways scroll; the message carries a 90-character unbroken word that must wrap inside the maintainer's bubble)
- [ ] T010 [US2] Wrap the essentials' content in `.reading-column` (border full width) in `packages/web/src/features/chat/chat-page.tsx`, and the loading / error states
- [ ] T011 [US2] Wrap the transcript list (and the intro / skeleton) and the composer's content in `.reading-column` in `packages/web/src/features/chat/chat-panel.tsx`; the composer's vertical padding on the inner column (us8 measures `form.parentElement`); the maintainer's bubble `max-w-full` + `[overflow-wrap:anywhere]`
- [ ] T012 [US2] Build, run `e2e/chat-frame.spec.ts`, tune `--reading-column` if a line leaves 60-80 characters; record the numbers in `fix-log.md`

## Phase 5: User Story 3 - the dashboard's Chat view (P2)

**Goal**: the dashboard's *Chat* view keeps to the column. **Independent test**: `e2e/us8-live-layout.spec.ts`.

- [ ] T013 [US3] Add to `e2e/us8-live-layout.spec.ts` (after the chat answer at 1920 px) a check that the composer and the reply keep to the reading column (width at most 520 px, centred in the region) while the region still spans the page

## Phase 6: User Story 4 - nothing of the conversation is lost (P1)

**Goal**: streaming, stop, proposals, attachments, hold, reload. **Independent test**: `us4-chat`, `us9-planning`, `us7-live-dashboard`.

- [ ] T014 [US4] Update `e2e/us4-chat.spec.ts`: the link opens the conversation in the same page (no `waitForEvent("page")`), the frame is present (`navigation "Main"`), the essentials are `region "The item"`; its file comment
- [ ] T015 [US4] Run `e2e/us4-chat.spec.ts`, `e2e/us9-planning.spec.ts`, `e2e/us7-live-dashboard.spec.ts`, `e2e/us8-live-layout.spec.ts`, `e2e/a11y.spec.ts`; fix what fails

## Phase 7: Polish

- [ ] T016 [P] Update `README.md` (line 13: the conversation is a page of the app)
- [ ] T017 Run `npm run check` (typecheck, lint, format, vitest) and the whole Playwright suite (`npx playwright test`); record the numbers in `fix-log.md`
- [ ] T018 Negative control: revert the reading column (or the layout change) in a scratch copy and show `chat-frame.spec.ts` fails; record in `fix-log.md`

## Dependencies

- T001-T003 first; US1 (T004-T008) before US2 (T009-T012: the column is tested inside the frame); US3 and US4 after US2; Polish last.
- Parallel: T008 and T016 touch files nobody else touches.

## Implementation strategy

MVP = US1 + US2 (the item's two faults); US3 and US4 keep the rest of the app consistent and green.

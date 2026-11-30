# Fix log - 435-chat-in-app-frame

Backlog item `the-item-chat-opens-in-a-frameless-window-with-no-way-back` - The item chat opens in a
frameless window with no way back and full-width text. No maintainer decisions on the item.

## Measurement before (main at 65ef94bc)

- New e2e spec `tools/backlog-app/e2e/chat-frame.spec.ts` (fake claude keyword `WIDE-REPLY`: a long
  paragraph, a 300-character code line, a 14-column table), run on the built client
  (`npm run build`, `npx playwright test e2e/chat-frame.spec.ts`): **2 failed** -
  test 1: the *Chat about this item* link has `target="_blank"`; test 2: no `region "The item"` (the
  essentials are a `banner` of a page without the frame).
- A measuring variant of test 2 at 1920x1080: the reply is 1888 px wide (the log 1920 px), the long
  paragraph wraps at **295 / 294 characters per line**; `navigation "Main"` count **0**; the page
  itself scrolls sideways by 0 px.
- Reachability: item page -> *Chat about this item* (`item-view.tsx`, `<a target="_blank">`) ->
  `/items/<slug>/chat` -> `Layout()` returns `<Outlet />` without the frame (`bare`).

## Analyze

- C1 (MEDIUM, fixed): the long unbroken word of FR-006 had no test - the test message now carries a
  90-character word and the bubble must stay in the column.
- C2 (LOW, accepted): no automated check below the column's width - the column is `width: 100%`
  with a maximum; us8 still runs the dashboard at 820-1280 px.
- C3 (LOW, accepted): the frame's banners above the chat are the frame's own, tested elsewhere.

## Implementation

- `packages/web/src/app/layout.tsx`: the frameless branch (`bare` for `/items/<slug>/chat`) is gone -
  every page is in the frame.
- `packages/web/src/features/item/item-view.tsx`: *Chat about this item* and *Open the conversation*
  are the router's `Link` to `/items/$slug/chat` (no `target`): same window, Back works, a middle
  click / Ctrl+click is the browser's.
- `packages/web/src/features/chat/chat-page.tsx`: the page fills the frame's `main`
  (`flex min-h-0 flex-1 flex-col`), its own `<main>` is gone (one main landmark), the essentials are
  `<section aria-label="The item">` (a `<header>` inside `main` is no landmark), their content and the
  loading / error states in the reading column.
- `packages/web/src/features/chat/chat-panel.tsx`: the transcript list and the composer in the
  reading column (the scroll area and the composer's border span the panel; the composer's vertical
  padding is the column's, us8 measures `form.parentElement`); the maintainer's bubble
  `max-w-full` + `[overflow-wrap:anywhere]`. The dashboard's *Chat* view inherits it.
- `packages/web/src/index.css`: `--reading-column: 32rem` and `.reading-column`, defined once.
- Tests: `e2e/chat-frame.spec.ts` (new, 2 tests), `e2e/us4-chat.spec.ts` (same window, frame,
  region, Back), `e2e/us8-live-layout.spec.ts` (+ the dashboard's reply and composer keep to the
  column, centred), fake claude `WIDE-REPLY`.
- Comments: router, README line 13 ("on a page of its own ... in the app frame since 435").

## Measurement after

- `npx playwright test e2e/chat-frame.spec.ts` -> **2 passed**.
- Measuring variant at 1920x1080: the log 1704 px (beside the sidebar), the reply **512 px** at
  x = 812 (centred: 596 px left, 596 px right of the log), the long paragraph wraps at
  **75, 77, 74, 66, 74, 72, 77, 74, 66, 74, 12** characters per line (before: 295, 294, 160); the code
  block overflows by 1768 px and the table by 579 px inside their own boxes; sideways scroll of
  document / body / main **0 / 0 / 0**.

## Findings fixed on the way

- **The table of a reply broke every word letter by letter** in the reading column (severity 3,
  measured: screenshot of the first run of `chat-frame` test 2 - 14 columns of 1-3 letters per
  line, table overflow 0): `.prose-backlog { overflow-wrap: anywhere }` reached the cells.
  `.prose-backlog th, td { overflow-wrap: normal }` - a cell breaks between words, a wide table
  scrolls inside its box (overflow 579 px). This also applies to tables in item descriptions and
  the other Markdown views (they scroll instead of breaking words).
- **The test's long-word row did not see an overflowing word** (negative control): without
  `[overflow-wrap:anywhere]` on the bubble the test still passed - `max-w-full` caps the box while
  the word sticks out. The test now also asserts `scrollWidth - clientWidth <= 0` on the bubble:
  without the wrap it fails (411 px), with it it passes.

## Negative controls

- At 65ef94bc (before): both `chat-frame` tests fail (see the measurement before) - the frame test is
  the negative control of US1.
- `--reading-column: 100%` (the column off), rebuilt: `chat-frame` test 2 **fails** (3 lines of the
  paragraph instead of more than 4) and `us8-live-layout` **fails** (the reply and the composer 1638 px
  wide, > 520); restored to 32rem.
- The bubble without `[overflow-wrap:anywhere]`: `chat-frame` test 2 fails (411 px overflow) after the
  test was tightened (above); restored.

## Checks

- `npm run check` (typecheck, eslint, prettier, vitest): **590 passed, 2 skipped, 0 failed** (30 files).
- Playwright, the specs of the area: `us4-chat`, `us9-planning` (3), `a11y` (3), `us7-live-dashboard`,
  `us8-live-layout`: **9 passed**.
- Playwright, the whole suite (`npx playwright test`, Edge): **45 passed** (8.0 min).
- Encoding guard `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- `.\build.cmd` (Debug x64, the product is not changed by this feature): `BUILD SUCCEEDED`, exit 0.
  `saltests` not run: neither the core nor `src/common/` changed.
- Translations: no UI string of the product changed (the backlog app is English-only) - no `.slt`
  refresh.

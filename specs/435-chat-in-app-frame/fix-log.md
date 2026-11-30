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

## Review

### Review 1 (independent agent, refute-first): MUST 1, SHOULD 1, NOTE 3

Re-ran `chat-frame`, `us4-chat`, `us8-live-layout`, `us9-planning`: 7 / 7 pass; negative control at
65ef94bc: both `chat-frame` tests fail (test 2 only on the missing region); `--reading-column: 100%`:
`chat-frame` 2 and `us8` fail. No decisions on the item. No user data touched.

- **MUST 1 - the essentials grow in the reading column and squeeze the transcript; the page scrolls
  again (feature 419).** The reviewer's probe, an item with a Decisions section (about 540 / 1080
  characters), header / transcript / page scroll in px: 1920x1080, 3 decisions, description open:
  665 / 270 / 0 before -> 932 / 24 / 85 on the branch; 1366x768, 6 decisions, closed: 473 / 150 / 0 ->
  672 / 24 / 137. **Fixed**: the essentials (`section "The item"`) take at most 40vh and scroll within
  themselves beyond it (`max-h-[40vh] shrink-0 overflow-y-auto`), replacing the description box's
  own 40vh scroll area (still at most two scroll areas on the page, as before 435); the field grid
  is denser (`minmax(7.25rem, 1fr)`: 4 columns in the column instead of 3). New `chat-frame` test 3:
  six decisions of about 180 characters, description open, at 1366x768 and 1920x1080 - the
  essentials at most 40 % of the window, the transcript at least 25 %, `main` and the document
  scroll 0. Negative control (the chat page and panel of 1a7ad71f): fails - essentials 987 px at
  1366x768 (limit 308).
- **SHOULD 2 - the title "Chat: <item>" stayed after leaving the conversation.** **Fixed**: an
  effect declared before the title effect keeps the title and gives it back on unmount. Test 3:
  after the sidebar's *Backlog* the title is "Tandem backlog", Back shows "Chat: ...". Negative
  control (no restore): fails ("Chat: FTP per-server encoding flag").
- **NOTE 3 - a message being written was lost on Back** (severity 3, fixed on the way): the composer
  uses the app's local drafts (`useDraft`, `lib/drafts.ts`, FR-031 of 344) keyed `<slug>.chat`;
  sending clears it. The dashboard's Chat view shares the item's draft. Test 3: a typed message
  survives the sidebar and Back. Negative control (`useState("")`): fails (empty).
- NOTE 4 - table cells break only between words in every Markdown view: intended, recorded above.
- NOTE 5 - FEATURE-HISTORY entry: written at closing (step 8).

After the fixes: `npm run check` 590 passed / 2 skipped / 0 failed; `chat-frame` 3 passed.
- Playwright, the whole suite after the fixes of review 1: **46 passed** (8.3 min).

### Review 2 (independent agent, refute-first, with review 1's findings): MUST 0, SHOULD 1, NOTE 2

Re-ran `chat-frame` 3/3, `us4-chat`, `us8-live-layout`, `a11y` 3/3, `us7-live-dashboard`,
`us9-planning` 3/3 (12 passed), `npm run check` 590 / 0; its own negative control (no 40vh cap):
`chat-frame` test 3 fails (essentials 1400 px). The cap holds at 1280x600, 1024x500, 800x700 (page
scroll 0); keyboard scrolls the essentials; axe finds nothing new (its `target-size` finding on four
sidebar links shows the same on `/backlog/all` and the item page - not 435's). Title restore and draft
after a normal send: correct.

- **SHOULD 1 - a message sent while leaving the page came back as a draft** (introduced by review 1's
  draft): the stored draft was removed only by `useDraft`'s effect after `setText("")`, which does
  nothing once the panel unmounted; a second Enter would send a duplicate, paid turn. **Fixed**:
  `onSuccess` also calls `useDraft`'s `drop()` (writes storage directly). New `chat-frame` test 4: the
  message POST delayed 2.5 s, Enter, the sidebar at once, Back after the answer - the composer is
  empty and no `*.chat` draft is stored. Negative control (no `drop()`): fails ("sent while leaving").
- **NOTE 2 - a ready question on the dashboard wiped the composer's draft** (shared with the chat
  page now; severity 2, fixed on the way): the mutation carries whether the composer's own text was
  sent (`submit()` vs `submit(q)`); only then the draft is cleared. `us7-live-dashboard`: a typed
  draft survives the ready question. Negative control (always clear): fails ("" instead of the draft).
- **NOTE 3 - the GitHub import page left its title behind** (before 435, severity 2, fixed on the
  way): `import-page.tsx` restores the title on unmount. `chat-frame` test 3: Import from GitHub ->
  Backlog gives "Tandem backlog". Negative control: fails ("Import from GitHub").
- **Incident during the review (process, recorded as a trap):** the reviewer's scratch worktree had
  `tools/backlog-app/node_modules` as a junction to the main tree's; `git worktree remove --force`
  followed it and deleted the main tree's `tools/backlog-app/packages/*` (tracked sources, `dist`,
  `packages/web/node_modules`) and `node_modules`. The reviewer restored them (`git checkout --
  tools/backlog-app/packages`, `npm ci`, `npm run build`); checked by this run: `git status` clean at
  5327c2cf, the only ignored items under `tools/backlog-app` are `node_modules`, `packages/web/dist`,
  `packages/web/node_modules`, `test-results` (the app's state lives under `.git/`), `npm run check`
  590 / 0 and the specs pass on the restored tree. Lesson: a junction in a scratch worktree is
  unlinked with `rmdir` before the worktree is removed, never removed with `--force` through it.

After the fixes: `npm run check` 590 passed / 2 skipped / 0 failed; `chat-frame` 4 passed,
`us7-live-dashboard` passed.
- Playwright, the whole suite after the fixes of review 2: **47 passed** (8.6 min).

### Review 3 (independent agent, refute-first, with reviews 1-2): MUST 0, SHOULD 1, NOTE 2

Re-ran `chat-frame` (4), `us4-chat`, `us7-live-dashboard`, `us8-live-layout`: 7 / 7. Checked and
correct: a failed send kept the text; ready questions keep the draft; an attachments-only send is
impossible (Send needs text); the dashboard remounts per run (`live-page.tsx`), so a pending send
never clears another item's draft; the draft key `<slug>.chat` collides with no other; titles. No
junctions used, tree left clean.

- **SHOULD 1 - a message on its way came back as a draft when the conversation was shown again
  before the answer** (review 2's fix removed the draft only in `onSuccess`): probe P1, POST delayed
  3 s, Enter, sidebar, Back after 300 ms - the composer held the sent text, Send enabled (a second
  Enter = a duplicate, paid turn). **Fixed**: a composer send empties the composer and drops its
  stored draft at once (`onMutate`); `onSuccess` no longer touches the text; `onError` gives the text
  back - into the composer when it is empty, and into storage unless a newer draft is stored
  (`restoreDraft` in `lib/drafts.ts`, works after unmount).
- **NOTE 2 - text typed while a message was on its way was wiped by the answer** (as on `main`,
  severity 2): fixed by the same change.
- **NOTE 3 - loose locator** `getByLabel("You")` also matched "Your message": `{ exact: true }` in
  `chat-frame`, `us4-chat`, `us7-live-dashboard` (`us8`'s `nth(1)` left as it is - not this feature's
  line).
- Tests: `chat-frame` test 4 rewritten - leave and come back after the answer, leave and come back
  after 300 ms (composer empty then and after the answer, no stored draft), a follow-up typed during
  the send survives the answer (one stored draft); new test 5 - a refused send (409 after 1.5 s)
  gives the text back on the page, and after leaving the page it waits as the draft. Negative
  controls: the panel of 9ac0e008 (review 2) - test 4 fails ("sent and back at once" in the
  composer), test 5 fails; without `restoreDraft` - test 5 fails ("" after leaving).

After the fixes: `npm run check` 590 passed / 2 skipped / 0 failed; `chat-frame` 5 passed, `us4-chat`
passed.
- Playwright, the whole suite after the fixes of review 3: **48 passed** (8.6 min).

### Review 4 (independent agent, refute-first, with reviews 1-3): MUST 0, SHOULD 2, NOTE 3

Re-ran `chat-frame` (5), `us4-chat`, `us7-live-dashboard`, `us8-live-layout`: 8 / 8; the earlier
fixes hold (40vh cap, title, draft over Back, no second offer of a sent message, ready questions,
follow-up during a send); no stale closure (TanStack Query hands each render's options to a pending
mutation); StrictMode harmless; two panels of one item in a tab are not reachable. Probe under
`%TEMP%\rev4-435`, POST answered 409 after a delay.

- **SHOULD 1 - text typed during a send that then failed threw the failed message away** (review 3's
  fix put it back only into an empty composer / an absent draft; on `main` a failure lost nothing):
  probe PA. **Fixed**: the failed message is merged back, never dropped - into a shown composer
  before what was typed meanwhile (`message\n\nnewer`), into the stored draft likewise
  (`restoreDraft` prepends).
- **SHOULD 2 - coming back before a send failed hid the failure and the next keystroke lost the
  message**: the new panel never saw the draft restored into storage, the alert was set on the
  unmounted panel (probe PB). **Fixed**: `restoreDraft` sends a window event and a mounted
  `useDraft` of that key takes the stored draft at once; a panel that is gone when its send fails
  reports it with a toast (the layout's toaster outlives the page).
- NOTE 1 - two tabs on one item: a failed send in one is merged with the other tab's stored draft
  (drafts are last-write-wins across tabs anyway) - recorded, not changed.
- NOTE 2 - `ChatPanel` without `key={slug}` on the chat page: not reachable now (no in-app route from
  one chat to another), fixed anyway - `key={slug}`.
- NOTE 3 - a message that comes back is trimmed (`submit` trims) - cosmetic, recorded.
- Tests: `chat-frame` test 5 rewritten - a refused send (409 after 2.5 s) comes back on the page;
  with a follow-up typed meanwhile it comes back as `this one fails\n\na follow-up`; after leaving it
  waits as the draft; after leaving and coming back before the refusal the shown composer takes it
  at once, a toast says so, and typing goes on from it. Negative controls: the panel and drafts of
  9d4ca7ba (review 3) - test 5 fails (PA: the follow-up only); without the draft event listener -
  test 5 fails (PB: "" instead of the message).

After the fixes: `npm run check` 590 passed / 2 skipped / 0 failed (eslint, prettier clean);
`chat-frame` 5 passed.
- Playwright, the whole suite after the fixes of review 4: **48 passed** (8.7 min).

### Review 5 (independent agent, refute-first, with reviews 1-4): MUST 0, SHOULD 1

With normal storage the composer logic is right path by path (probe P3: leave, come back before the
refusal, type on the new panel -> `message\n\nnewer` + toast). Keys: the chat page keys the panel by
item, the dashboard is keyed by run on both pages that show it. The other users of `useDraft`
(`dialogs.tsx`, `section-editor.tsx`, `new-item-page.tsx`) are unchanged: the listener reacts to its
own key only and `restoreDraft` is called only with `<slug>.chat`, which no other key can match.
Re-ran `chat-frame` (5) + `us7-live-dashboard`: 6 passed.

- **SHOULD - without draft storage a failed send wiped the shown composer and lost the message, and
  the toast said it was back** (`drafts.ts` listener re-read the storage, which refused: probe P1
  `setItem` throws `QuotaExceededError`, P2 the storage getter throws `SecurityError`). **Fixed**: the
  restore event carries the text (`{ key, value }`, cancelable); a shown `useDraft` merges it into
  its state (`message\n\ncurrent`) and cancels the event; `restoreDraft` returns whether a shown
  editor or the storage kept it; the toast says "back in the composer" only then, otherwise "this
  browser keeps no drafts" with the message itself as its description, shown until closed. New
  `chat-frame` test 6 (`setItem` refuses draft keys): back before the refusal and typing -> the
  composer holds `the message that fails\n\nnewer text` and the toast says so; away until the
  refusal -> the toast carries the message. Negative control (panel and drafts of 298abe1d): fails
  ("" in the composer).

After the fix: `npm run check` 590 passed / 2 skipped / 0 failed; `chat-frame` 6 passed.
- Playwright, the whole suite after the fix of review 5: **49 passed** (8.8 min).

### Review 6 (independent agent, refute-first, with reviews 1-5): MUST 0, SHOULD 0, NOTE 1

The review-5 change is right on every path (own composer; another shown panel merges and cancels;
stored; neither -> the toast carries it). No doubling with storage and a shown composer (probe P2:
composer, storage and the value after a reload all `M1 line1\nline2\n\nnewer`). The other users of
`useDraft` are unaffected (their keys cannot match `<slug>.chat`). `ChatPanel` callers keyed safely.
The toast is not swiped away by selecting its text. `chat-frame` 6 / 6.

- **NOTE - the "keeps no drafts" toast flattened the message's line breaks** (severity 2): the
  description is now `<span class="block max-h-[50vh] overflow-y-auto whitespace-pre-wrap">` - the
  lines survive and a very long message scrolls inside the toast instead of growing past the window.
  `chat-frame` test 6 sends a message with a paragraph and a list and asserts the toast's
  `innerText` equals it. Negative control (the panel of 4d611069): fails (lines merged). A one-line
  presentational change with its own test and negative control; no further review round.

Reviews: 6 rounds, MUST 1 / 0 / 0 / 0 / 0 / 0 - the only MUST (review 1) fixed; every SHOULD and NOTE
fixed or recorded above.
- Playwright, the whole suite after the fix of review 6 (final): **49 passed** (8.7 min).

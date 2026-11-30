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

# Closing report - 435-chat-in-app-frame
Backlog item: the-item-chat-opens-in-a-frameless-window-with-no-way-back - The item chat opens in a frameless window with no way back and full-width text
Outcome: closed

## What changed

All in the backlog app (`tools/backlog-app/`); the product is untouched.

- *Chat about this item* and *Open the conversation* (`item-view.tsx`) are the router's `Link`s: the
  conversation opens in the same window, Back returns to the item, a middle click / Ctrl+click opens a
  tab by the browser.
- `Layout()` no longer renders the conversation without the frame: header, sidebar, command palette,
  shortcuts and banners are there. The page fills the frame's `main` (its own `<main>` gone; the
  essentials are `region "The item"`). Supersedes FR-014 of feature 371.
- One reading column (`--reading-column: 32rem`, `.reading-column` in `index.css`) for the
  essentials, the transcript and the composer, centred - also the live dashboard's *Chat* view.
  Wide code blocks and tables scroll inside it; table cells break between words.
- Found by the reviews and fixed: the essentials take at most 40vh (scroll within themselves); the
  chat and the GitHub import page give the window title back; the composer's text is a local draft
  that survives navigation, is never offered again once sent, is kept when typed during a send,
  is left alone by a ready question, and a refused message always comes back (also with the panel
  gone, also without draft storage - then a toast carries it).
- `README.md` line 13; fake claude keyword `WIDE-REPLY`.

## Measurements (before / after, commands)

From `tools/backlog-app`, `npm run build`, `npx playwright test e2e/chat-frame.spec.ts`:

- Before (65ef94bc): 2 failed - `target="_blank"`, no frame (`navigation "Main"` 0); a reply 1888 px
  wide, **295 / 294 / 160** characters per line at 1920x1080.
- After: 6 passed - same window, frame, Back / Forward, Ctrl+click tab; the reply 512 px, centred
  (596 / 596 px), **75, 77, 74, 66, 74, 72, 77, 74, 66, 74, 12** characters per line; code block and
  table overflow 1768 / 579 px inside their boxes; sideways scroll 0 / 0 / 0.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `npm run check` (typecheck, eslint, prettier, vitest): 590 passed, 2 skipped, 0 failed.
- Playwright, the whole suite on Edge: 49 passed (45 at the first full run; +1 `chat-frame` test per
  review round).
- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- `.\build.cmd`: `BUILD SUCCEEDED` (the product is not changed; `saltests` not needed).
- Negative controls (each fails without its fix): the column off (`chat-frame` 2, `us8`); the bubble
  wrap; the 40vh cap; the title restore (chat, import); the draft (Back, during a send, refused send,
  shown composer, no storage, toast lines); the ready-question gate (`us7`).
- No GUI probe of the product; no translations (no product UI string changed).

## Reviews (findings and what was done)

Six independent refute-first reviews - MUST 1 / 0 / 0 / 0 / 0 / 0, SHOULD 1 / 1 / 1 / 2 / 1 / 0,
NOTE 3 / 2 / 2 / 3 / 0 / 1. The MUST (review 1: the essentials squeezed the transcript to 24 px in
the narrow column, the page scrolled) and every SHOULD were fixed with a test and a negative
control; NOTEs fixed or recorded (two tabs on one item merge drafts; a returned message is
trimmed). Details: `fix-log.md`, *Review*. During review 2 the reviewer's worktree cleanup deleted
the main tree's `tools/backlog-app/packages` through a `node_modules` junction; it restored them and
this run verified the tree (clean, checks green).

## Owed to a person (the lines added to the release checklist)

None: the backlog app is covered by its own e2e tests in a real browser; nothing needs a person's
hands. CHANGELOG: no entry - the backlog app is the maintainer's development tool, not the product,
and `CHANGELOG.md` has never recorded its features (344, 371, 429); it also has no `[Unreleased]`
section.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Table cells broke every word letter by letter in the reading column (`overflow-wrap: anywhere`
  inherited) - cells break between words, wide tables scroll (all Markdown views).
- The long-word test row could not see an overflowing word (negative control) - it checks the
  bubble's content overflow now.
- The GitHub import page left its title behind (before 435).
- Text typed while a message was on its way was wiped by the answer (as on `main`).

## New Inbox items (slug - title)

None.

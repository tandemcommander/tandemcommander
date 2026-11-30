---
title: The item chat opens in a frameless window with no way back and full-width text
type: improvement
status: in-progress
severity: 5
area: tooling
source: manual
who: agent
created: 2026-11-30
updated: 2026-11-30
verified: 2026-11-30 65ef94bc
effort: M
feature: 435
related: []
depends-on: []
reason: -
---

# The item chat opens in a frameless window with no way back and full-width text

## Problem

The maintainer plans an item with *Chat about this item* (features 371, 429) in the backlog app, and the conversation is hard to use:

1. **No navigation.** The button opens the conversation in a new browser window that has no sidebar, no top bar, no search and no menu, so the maintainer cannot go back to the item or the backlog from it. The only way out is to close the window or tab.
2. **Text across the whole screen.** The conversation (the item's essentials, the transcript and the composer) fills the window's full width. On a wide monitor a line of Claude's reply runs across the whole screen and is very hard to read.

The maintainer calls both fundamental UX faults and asks that the redesign be done with care.

## Evidence

Read at 9c8620c9 (branch `433-portables-file-ops`). Not measured in a browser.

- The button: `tools/backlog-app/packages/web/src/features/item/item-view.tsx:405-418` is a plain `<a href="/items/${slug}/chat" target="_blank" rel="noopener">` with the comment "the conversation page opens in its own window (feature 371)". The *Open the conversation* link of `OpenProposals` (`item-view.tsx:98`) also uses `target="_blank"`.
- The missing frame: in `tools/backlog-app/packages/web/src/app/layout.tsx:269`, `Layout()` sets `bare = /^\/items\/[a-z0-9-]+\/chat\/?$/.test(pathname)`, and line 301 returns `if (bare) return <Outlet />;` (comment at lines 299-300: "no sidebar, no top bar"). The header, sidebar, command palette and the `g …` shortcuts (lines 271-289, 303-365) are all skipped.
- The route: `tools/backlog-app/packages/web/src/app/router.tsx:67-68` (`/items/$slug/chat` → `ChatPage`).
- The full width: `ChatPage` in `tools/backlog-app/packages/web/src/features/chat/chat-page.tsx:228` (`flex h-full flex-col`), `Essentials` header at `chat-page.tsx:109` and the transcript at `tools/backlog-app/packages/web/src/features/chat/chat-panel.tsx:362-392` (`flex-1 overflow-y-auto px-4 py-3`, `<ol className="flex flex-col gap-4">`) set no maximum width. A grep for `max-w` / `mx-auto` in `chat-panel.tsx` finds nothing.
- This was the specified behaviour: `specs/371-backlog-app-live-editing/spec.md:326-327` (FR-014: "opens the conversation page in a new browser window without the app's frame, using the whole page").
- The tests depend on it: `tools/backlog-app/e2e/us4-chat.spec.ts:41` waits for a new page (`context.waitForEvent("page")`).
- `ChatPanel` is also shown inside the app frame as the *Chat* view of the live run dashboard (`tools/backlog-app/packages/web/src/features/live/run-dashboard.tsx:263-279`), where it also has no reading-width limit.

## Expected

- *Chat about this item* and *Open the conversation* open the conversation in the same window, with the app's header, sidebar, command palette and shortcuts. Browser Back and the sidebar lead back to the item and the backlog. Opening the conversation in a new tab stays possible by the browser's own means (middle click or Ctrl+click on a real link).
- The transcript, the composer and the item's essentials are limited to a comfortable reading width (about 70-80 characters per line of prose) and centred on a wide window. Code blocks and tables can scroll horizontally inside that column, and the page itself never scrolls sideways.
- The run dashboard's *Chat* view follows the same reading-width rule.
- The conversation keeps working: streaming replies, stopping a reply, proposal cards, attachments, *Hold for planning*, and the transcript after a reload.
- The e2e tests (`us4-chat.spec.ts`, `us7-live-dashboard.spec.ts`, `us8-live-layout.spec.ts`) are updated and pass. A new check asserts that the chat page shows the app frame and that a transcript line is no wider than the set limit at a 1920 px viewport.

## Log

- 2026-11-30 — created (source manual)
- 2026-11-30 — moved to Next position 2
- 2026-11-30 — verified at 65ef94bc: confirmed at 65ef94bc by e2e chat-frame.spec.ts: Chat link target=_blank, chat page without nav Main, 295 chars per line of a reply at 1920 px
- 2026-11-30 — run started, feature 435

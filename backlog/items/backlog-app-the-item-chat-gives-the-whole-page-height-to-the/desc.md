---
title: Backlog app: the item chat gives the whole page height to the conversation and a wider column
type: improvement
status: open
severity: 3
area: tooling
source: manual
who: agent
created: 2026-12-01
updated: 2026-12-01
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Backlog app: the item chat gives the whole page height to the conversation and a wider column

## Problem

The maintainer opens *Chat about this item* in the backlog app to talk with Claude about an item, but up to half of the page height goes to a block of the item's details above the conversation: badges, the title and slug, a grid of seven fields (who / effort, source, created / updated, feature, runs, related / depends on, the branch Claude reads), the item's reason, the *Decisions* box and the *Show the description and attachments* toggle, which unfolds the whole description in the same block. The maintainer finds the block hard to read and does not need it there: the page is meant only for chatting. The conversation column is also narrow (32rem). The chat in the live run dashboard, on the item being implemented, uses the same narrow column.

## Evidence

By reading, at 63b13e7c (branch `446-viewer-find-codepage`):

- `tools/backlog-app/packages/web/src/features/chat/chat-page.tsx:103-223` (`Essentials`): the item block above the transcript; line 115 caps it at `max-h-[40vh]` with its own scroll area; lines 137-180 the field grid; lines 182-189 the *Show the description and attachments* toggle; lines 190-200 the *Decisions* box; lines 201-219 the unfolded description and `AttachmentsSection`. `ChatPage` (lines 230-267) puts `Essentials` above `ChatPanel`.
- `tools/backlog-app/packages/web/src/index.css:181-198`: `--reading-column: 32rem` and `.reading-column { max-width: var(--reading-column) }`; the comment says the same column is used "also in the live dashboard's Chat view" and was sized for 70-80 characters per line (feature 435).
- `tools/backlog-app/packages/web/src/features/chat/chat-panel.tsx:432` and `:473`: the transcript and the composer use `.reading-column`.
- `tools/backlog-app/packages/web/src/features/live/run-dashboard.tsx:271-288`: the live dashboard's *Chat* tab renders the same `ChatPanel` (so the same 32rem column); the dashboard itself sits in `max-w-4xl` (`live/live-page.tsx:44`).
- `tools/backlog-app/e2e/chat-frame.spec.ts:22-26`, `:136`: the test asserts 60-80 characters per prose line at 1920 px; `:215` clicks *Show the description and attachments*; `:189` sizes the essentials with six long decisions (review 1 of 435).

The maintainer may attach screenshots later.

Screenshots attached by the maintainer (2026-12-01):

- `explorer_jyy2CI8MN0.png` (window about 1180 px wide, description unfolded): the item block takes about the upper 43 % of the height with its own scroll bar; below it the empty transcript and the composer. The whole column (block, transcript, composer) sits at the left edge of the main area with about 640 px empty on the right, although `.reading-column` has `margin-inline: auto` - the block's scroll bar spans the full width, so the main area is wide and the centring does not take effect (cause not measured).
- `chrome_Ai8x7AKCBO.png` (window about 560 px wide, description folded): even folded, the block takes about 30 % of the height; the field grid breaks values mid-word ("2026-11-02 / 2026- / 11-02", "branch 446- / viewer-find- / codepage"); the composer's text field is about 370 px wide.

## Expected

- On the item chat page (`/items/$slug/chat`) the conversation (transcript and composer) takes the whole height of the app's main area below the frame; the item's field grid, the description toggle and the unfolded description are no longer shown there (the item page, linked from the chat, keeps them).
- The conversation column is at least 1.5 times as wide as now (32rem → at least 48rem, still centred and still bounded by the window).
- The live run dashboard's *Chat* tab uses the same wider column.
- `e2e/chat-frame.spec.ts` is updated to the new width and the new layout (no essentials block, no description toggle) and passes; `e2e/us4-chat.spec.ts` passes.

## Log

- 2026-12-01 — created (source manual)
- 2026-12-01 — attached explorer_jyy2CI8MN0.png (150.7 KB)
- 2026-12-01 — attached chrome_Ai8x7AKCBO.png (92.9 KB)
- 2026-12-01 — planning conversation: Records what the maintainer's screenshots show, including the column not being centred.
- 2026-12-01 — moved to Next position 1

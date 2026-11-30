# Implementation Plan: The item conversation opens in the app's frame and keeps to a reading width

**Branch**: `435-chat-in-app-frame` | **Date**: 2026-11-30 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/435-chat-in-app-frame/spec.md`

## Summary

The backlog app's item conversation (features 371, 429) becomes an ordinary page of the app: the
layout no longer renders the conversation route without its frame, and the two links that lead to
it (*Chat about this item*, *Open the conversation*) become the app's own links (same window, real
address, so a middle click or Ctrl+click still opens a tab). The conversation component and the
item's essentials keep to one centred reading column (one width, defined once in the stylesheet),
which the run dashboard's *Chat* view inherits because it shows the same component. Wide code
blocks and tables already scroll inside a reply (`.prose-backlog pre / table`); the user's own
bubble gets a width cap and anywhere-wrapping so a long word cannot widen the column.

Maintainer decisions followed: none - the item has no `## Decisions` section.

## Technical Context

**Language/Version**: TypeScript 6 (React 19, TanStack Router / Query), Node 24 server (unchanged)
**Primary Dependencies**: Tailwind CSS 4 (`@layer components` in `packages/web/src/index.css`), TanStack Router `Link`
**Storage**: N/A (no data changes)
**Testing**: Playwright on Microsoft Edge (`e2e/`), vitest (`npm run check`), axe (`@axe-core/playwright`)
**Target Platform**: the localhost backlog app in a desktop browser (Edge / Chrome), Windows 11
**Project Type**: web application (`tools/backlog-app/packages/web`)
**Performance Goals**: N/A (layout only)
**Constraints**: one main landmark; one scroll area in the transcript (feature 419); no sideways page scroll at 1920 px; WCAG 2.2 AA (axe)
**Scale/Scope**: 5 source files of the web client, 1 stylesheet, 1 test fixture, 4 e2e specs (1 new)

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

- I. Build Reproducibility - the product build is untouched; the app's own `npm run check` and
  `npm run build` stay the gates. PASS.
- II. Backward Compatibility - no stored data, settings or API change; the conversation's address
  `/items/<slug>/chat` stays, so bookmarks keep working. PASS.
- III. Incremental Modernization - a local change in the app's web client. PASS.
- IV. Windows Platform Commitment - not affected. PASS.
- V. Plugin Architecture Preservation - not affected. PASS.
- VI. UI Consistency - the conversation joins the app's frame like every other page (the
  inconsistency the item names). PASS.

No public claim, network, stored-data, installer, plug-in or translation change (stop-rules §1
maintainer-owned list): the app is a development tool outside the product.

## Project Structure

### Documentation (this feature)

```text
specs/435-chat-in-app-frame/
├── plan.md              # This file
├── research.md          # Phase 0 output
├── data-model.md        # Phase 1 output (no data: the reading column as a UI entity)
├── quickstart.md        # Phase 1 output
├── contracts/
│   └── chat-page-ui.md  # the UI contract of the conversation page
└── tasks.md             # Phase 2 output (/speckit-tasks)
```

### Source Code (repository root)

```text
tools/backlog-app/
├── packages/web/src/
│   ├── app/layout.tsx                    # drop the frameless branch for /items/<slug>/chat
│   ├── app/router.tsx                    # comment of the route
│   ├── index.css                         # .reading-column (one width) + its custom property
│   ├── features/chat/chat-page.tsx       # no own <main>; essentials a region; column; fill main
│   ├── features/chat/chat-panel.tsx      # transcript + composer in the column; user bubble cap
│   └── features/item/item-view.tsx       # both links: the app's Link, same window
├── packages/server/test/fixtures/fake-claude-chat.mjs   # WIDE-REPLY keyword (long prose, wide code, table)
├── e2e/chat-frame.spec.ts                # new: frame, Back, Ctrl+click, chars per line, no sideways scroll
├── e2e/us4-chat.spec.ts                  # same window instead of a new page; frame present
├── e2e/us8-live-layout.spec.ts           # + the dashboard Chat view keeps to the column
└── README.md                             # the conversation is a page of the app
```

**Structure Decision**: web client only; the server and the shared package are not changed.

## Complexity Tracking

None.

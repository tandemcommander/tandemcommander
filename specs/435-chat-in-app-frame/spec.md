# Feature Specification: The item conversation opens in the app's frame and keeps to a reading width

**Feature Branch**: `435-chat-in-app-frame`
**Created**: 2026-11-30
**Status**: Draft
**Input**: User description: "Backlog item the-item-chat-opens-in-a-frameless-window-with-no-way-back - implement exactly what it describes (The item chat opens in a frameless window with no way back and full-width text)." From backlog item the-item-chat-opens-in-a-frameless-window-with-no-way-back.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The conversation is a page of the app, with a way back (Priority: P1)

The maintainer plans an item in the backlog app: on the item's page they press *Chat about this
item* (or *Open the conversation* in the note about proposals that wait). Today a new browser window
opens without the app's header, sidebar, search or shortcuts, and the only way out is to close it.
After the change the conversation opens in the same window as a page of the app: the header, the
sidebar, the command palette and the keyboard shortcuts are there, browser Back returns to the item,
and the sidebar leads to the backlog. A middle click or Ctrl+click on the button still opens the
conversation in a new tab, by the browser's own means.

**Why this priority**: without a way back the conversation is a dead end; this is the first half of
the item and the one the maintainer meets on every planning session.

**Independent Test**: open an item, press *Chat about this item*: the same window shows the
conversation with the sidebar; Back shows the item again; Ctrl+click opens a new tab with the
conversation and leaves the item page as it was.

**Acceptance Scenarios**:

1. **Given** an item's page, **When** the maintainer presses *Chat about this item*, **Then** the
   conversation opens in the same window, inside the app's frame (header, sidebar), and no new window
   or tab opens.
2. **Given** the conversation page, **When** the maintainer presses browser Back, **Then** the item's
   page is shown; Forward shows the conversation again.
3. **Given** the conversation page, **When** the maintainer uses the sidebar, the command palette
   (Ctrl+K) or a `g …` shortcut, **Then** it works as on every other page.
4. **Given** an item's page, **When** the maintainer middle-clicks or Ctrl+clicks *Chat about this
   item* or *Open the conversation*, **Then** the browser opens the conversation in a new tab and the
   item page stays.
5. **Given** the conversation page opened directly by its address (a bookmark, a reload), **Then** it
   shows inside the frame as well.

---

### User Story 2 - The conversation is readable on a wide screen (Priority: P1)

On a wide monitor a line of Claude's reply today runs across the whole window (measured: 295
characters per line at 1920 px). After the change the item's essentials, the transcript and the
composer keep to one centred column of a comfortable reading width - at most 80 characters per line
of prose - and a wide code block or table scrolls sideways inside that column; the page itself never
scrolls sideways.

**Why this priority**: the second half of the item; long lines make the planning conversation, the
reason the page exists, hard to read.

**Independent Test**: at a 1920 px viewport, a reply with a long paragraph, a code block with a
300-character line and a 14-column table: every line of the paragraph holds at most 80 characters,
the column is centred, the code block and the table scroll inside the reply, nothing scrolls the page
sideways.

**Acceptance Scenarios**:

1. **Given** a 1920 px wide window, **When** a reply with a long paragraph is shown, **Then** no line
   of the paragraph holds more than 80 characters and the column is centred in the window.
2. **Given** the same window, **Then** the item's essentials (title, fields, decisions) and the
   composer keep to the same column as the transcript.
3. **Given** a reply with a code block or a table wider than the column, **Then** that block scrolls
   horizontally inside the column and neither the page nor the transcript scrolls sideways.
4. **Given** a narrow window (below the column's width), **Then** the column takes the window's width
   as today, without sideways scrolling.

---

### User Story 3 - The run dashboard's Chat view follows the same rule (Priority: P2)

While the loop works on an item, the live run page offers a *Chat* view with the same conversation.
It keeps to the same reading column.

**Why this priority**: the same component in a second place; the item names it explicitly.

**Independent Test**: the live dashboard's *Chat* view at 1920 px: the composer and the transcript
are no wider than the column and centred.

**Acceptance Scenarios**:

1. **Given** a live item run at 1920 px, **When** the maintainer opens the *Chat* view, **Then** the
   transcript and the composer keep to the reading column, centred, and the view still fills the
   space below the tabs with one scroll area (feature 419).

---

### User Story 4 - Nothing of the conversation is lost (Priority: P1)

Streaming replies, stopping a reply, proposal cards, attachments, *Hold for planning* and the
transcript after a reload work as before, now inside the frame.

**Independent Test**: the existing conversation and planning tests (`us4-chat`, `us9-planning`,
`us7-live-dashboard`, `us8-live-layout`) pass, updated for the same-window page.

**Acceptance Scenarios**:

1. **Given** the conversation in the frame, **When** a message is sent, **Then** the reply streams in,
   can be stopped, proposal cards can be applied, attachments can be added, *Hold for planning*
   works, and a reload shows the transcript again.

### Edge Cases

- A conversation page opened while the app's connection is lost or the write gate is closed: the
  frame's banners (connection lost, gate) show above the conversation as on every page.
- A very long unbroken word (a path) in the maintainer's own message: it wraps inside the column, it
  does not widen the page.
- The page with the app restarted (an old session): the frame's "restarted" message as on every page.
- A window narrower than the column: the column takes the full width minus the usual padding.
- The transcript still has exactly one scroll area, which follows new replies and never scrolls the
  page (feature 419).
- An item with long decisions and the description opened: the essentials take at most 40 % of the
  window and scroll within themselves beyond it; the transcript keeps its room and the page does not
  scroll (review 1).
- Leaving the conversation (Back, the sidebar) keeps a message being written as a local draft of the
  item and gives the window its title back (review 1).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: *Chat about this item* and *Open the conversation* MUST be ordinary links of the app
  that open the conversation in the same window (no new window), keeping the link's address so that
  a middle click or Ctrl+click opens a new tab by the browser.
- **FR-002**: The conversation page MUST be shown inside the app's frame - header, sidebar, command
  palette, keyboard shortcuts, the connection and gate banners - whether reached by the link, by
  Back / Forward or by its address.
- **FR-003**: Browser Back from the conversation MUST return to the page it was opened from (the
  item); the sidebar MUST lead to the backlog.
- **FR-004**: The page MUST have exactly one main landmark (the frame's); the item's essentials MUST
  stay a named landmark region ("The item") and the page MUST pass the accessibility checks it passed
  before (WCAG 2.2 AA tags).
- **FR-005**: The item's essentials, the transcript and the composer MUST keep to one centred column
  whose prose holds at most 80 characters per line (about 70-80) on a wide window; on a narrower window
  the column takes the available width.
- **FR-006**: A code block or a table wider than the column MUST scroll horizontally inside the
  column; the page, the frame's main area and the transcript MUST NOT scroll sideways; a long
  unbroken word in either party's message MUST wrap.
- **FR-007**: The run dashboard's *Chat* view MUST keep to the same reading column, still filling its
  view with one scroll area (feature 419).
- **FR-008**: Streaming, stopping, proposal cards, attachments (paste, drop, choose), *Hold for
  planning*, *New conversation* and the transcript after a reload MUST keep working.
- **FR-009**: The end-to-end tests that relied on a new window (`us4-chat`) MUST be updated, the
  others (`us7-live-dashboard`, `us8-live-layout`, `us9-planning`) MUST pass, and a new check MUST
  assert the frame on the conversation page and the line limit at a 1920 px viewport.
- **FR-010**: Feature 371's FR-014 ("opens the conversation page in a new browser window without the
  app's frame") is superseded by FR-001 / FR-002 of this feature; the record says so.

### Key Entities

- **Reading column**: the centred column of the conversation; one width shared by the essentials,
  the transcript, the composer and the dashboard's *Chat* view.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: From the conversation, the item page is reached in one action (Back or the sidebar),
  without closing a window - before: impossible.
- **SC-002**: At 1920 px, every line of a long reply paragraph holds at most 80 characters (before:
  295) and at least 60 (the column is not needlessly narrow).
- **SC-003**: At 1920 px, the page and the transcript scroll sideways by 0 px with a 300-character
  code line and a 14-column table in a reply; both blocks scroll inside the column.
- **SC-004**: All updated and existing end-to-end tests of the conversation and the live dashboard
  pass, with no accessibility violation on the conversation page.

## Assumptions

- Assumption (autonomous run): the reading column is defined once and applied to the essentials,
  the transcript, the composer and therefore the dashboard's *Chat* view, which shows the same
  conversation component.
- Assumption (autonomous run): the limit is checked as characters per rendered line of a prose
  paragraph at the app's base font (14 px Segoe UI) - 80 at most, 60 at least on a 1920 px window.
- Assumption (autonomous run): the conversation's document title ("Chat: <item>") stays.
- Out of scope: the content, the server side and the behaviour of the conversation itself.

## Clarifications

### Session 2026-11-30

- Q: Does pressing the link move inside the running app (the frame and its state stay) or load the whole page anew? → A: inside the running app - an ordinary link of the app's own navigation with the real address, which the browser opens in a new tab on a middle click or Ctrl+click (autonomous run: item - "with the app's header, sidebar ... Opening the conversation in a new tab stays possible by the browser's own means (middle click or Ctrl+click on a real link)").
- Q: Is feature 371's record (its spec's FR-014) rewritten? → A: no - a closed feature's record stays as written; this spec (FR-010), the feature history entry and the source comments say that FR-014 is superseded (autonomous run: conservative).
- Q: How wide is the reading column? → A: one width for the whole conversation, chosen so that a prose line holds 60-80 characters at the app's 14 px base font; checked by counting the characters of each rendered line at 1920 px (autonomous run: item - "about 70-80 characters per line of prose").

### Maintainer decisions

- none (the item has no `## Decisions` section)

# Feature Specification: Git Client — the window always has a tab; closing a lone *New Tab* page closes it

**Feature Branch**: `459-git-window-always-tab`
**Created**: 2026-12-09
**Status**: Draft — autonomous run of `/tandem-backlog-implement`; the maintainer's decisions are binding
**Input**: Backlog item `git-client-window-always-has-a-tab` (decided by the maintainer in conversation on 2026-12-09). From backlog item git-client-window-always-has-a-tab.

## How to read this specification

- **What it is.** A change of the Git Client window (features 449, 452). Feature 452 left two
  almost identical states without a repository: the *New Tab* page (a tab in the strip showing
  the start panel) and the "empty window" (no tab at all, the same start panel with another
  heading). Closing the page when it was the only tab left the empty window, so the close looked
  like doing nothing; "+" on the active page did visibly nothing; "+" on a page shown for a folder
  kept that folder's line.
- **What changes.**
  1. The window never shows a state without a tab: with no repository tab it shows the *New Tab*
     page.
  2. Closing the *New Tab* page when it is the only tab closes the Git Client window.
  3. Closing the last repository tab keeps the window and shows the *New Tab* page.
  4. "+" (and *File > New Tab*, Ctrl+T) is off while the page is active, its tooltip says why;
     elsewhere it activates the one page as before.
  5. "+" shows the page without a folder line.
- **What does not change.** At most one *New Tab* page (452 FR-003); what a choice on the page
  does (452 FR-005, FR-006); a menu or key route while the page sits next to repository tabs adds
  a tab and leaves the page (452 FR-008); the page is never saved (452 FR-011); the start panel's
  items, recent list, context menu and keyboard (452 FR-013, FR-030–FR-033).

## Clarifications

### Maintainer decisions

- No "empty window without a tab": with no repository open the window always shows the New Tab page (start without restored tabs, after the last repository tab closes, Ctrl+Shift+G outside a repository) - two near-identical states made closing the page look like doing nothing (2026-12-09) - binding
- Closing the New Tab page when it is the only tab (Esc, ×, Ctrl+W) closes the Git Client window - the convention of tabbed windows (Explorer, Windows Terminal, browsers) (2026-12-09) - binding
- Closing the last repository tab does not close the window; it shows the New Tab page - a user closing a repository often wants another one (2026-12-09) - binding
- At most one New Tab page stays; while it is active "+" (and File > New Tab / Ctrl+T) is grayed with the tooltip "A New Tab is already open"; when it exists elsewhere in the strip "+" activates it as today - "+" must never do visibly nothing (2026-12-09) - binding
- "+" always shows the page without the folder line; the folder line stays only for Ctrl+Shift+G / a non-repository folder chosen by a route (FR-022) (2026-12-09) - binding

### Session 2026-12-09 (autonomous run)

- Q: Which heading and hint does the page show when it is the window's only tab — the old empty window's ("No repository is open." and its hint) or the page's ("Choose a repository for this tab")? → A: the page's, always; the empty window's two strings are removed because nothing shows them any more (autonomous run: item — the maintainer's point is that the two near-identical looks become one; one panel design, 452 FR-004)
- Q: A repository opened by a route other than the page itself (the menu bar, a key, the main window, a restored tab of the last session) while the page is the window's only tab — a new tab next to the page (452 FR-008), or the page's place? → A: the page's place, as it took the empty window's place before; FR-008 keeps applying while repository tabs are open (autonomous run: item — the page that is the only tab *is* the window's empty state; a "New Tab" left beside the first repository would be the stray state the item removes)
- Q: A tab of the last session restored at the start while the page shown for a folder (Ctrl+Shift+G outside a repository) is the only tab? → A: behind the page, the page stays active (452's edge case "the New tab page stays the active tab while they load"); a restore takes the place only of a page without a folder line (autonomous run: rule — 452 spec, *Edge Cases*)
- Q: The close of the lone page meets a running operation (a clone) → A: the window's ordinary close: its question about running operations; if the user keeps the window, the page stays (autonomous run: conservative)
- Q: Ctrl+T or "+" while the page is active (off) → A: nothing happens, like any other disabled command of the window without a repository; no beep (autonomous run: conservative — the existing handling of a disabled command without a repository)
- Q: The window is closed (now one Esc on the lone page) while tabs of the last session are still being restored — what is saved for the next start? → A: the saved list keeps every tab that was still being restored, in its place; a tab whose restore finished as "not a repository" or missing is dropped as before (autonomous run: conservative — loses nothing the user had; before, a close in that second saved only the tabs restored so far)

## User Scenarios & Testing *(mandatory)*

### User Story 1 — closing the *New Tab* page that is the only tab closes the window (Priority: P1)

The user presses Ctrl+Shift+G in a panel that shows a folder outside a repository. The Git window
opens with the *New Tab* page for that folder. The user did not want a repository there and
presses Esc (or Ctrl+W, or the × of the page's tab): the Git window closes and the user is back in
the main window.

**Why this priority**: the item's main point; today the close leaves an "empty window" that looks
like the page.

**Independent Test**: Ctrl+Shift+G in a folder outside a repository, no Git window open, nothing
saved to restore; Esc on the page → the Git window no longer exists.

**Acceptance Scenarios**:

1. **Given** the *New Tab* page is the window's only tab, **When** the user presses Esc, **Then**
   the Git window closes.
2. **Given** the same, **When** the user presses Ctrl+W, chooses *Close Tab* in the page's tab
   menu, clicks the × of its tab or middle-clicks the tab, **Then** the Git window closes.
3. **Given** the page is the only tab and an operation without a tab runs (a clone), **When** the
   user closes the page, **Then** the window asks as on any close of the window; if the user keeps
   the window, the page stays.
4. **Given** the page sits next to repository tabs, **When** the user closes it, **Then** the tab
   active before it comes back (452 FR-007, unchanged).

---

### User Story 2 — the window never shows a state without a tab (Priority: P1)

Whenever no repository tab is open, the Git window shows the *New Tab* page as its one tab: after
the last repository tab closes, at a start with nothing to restore, after a start whose repository
could not be opened.

**Why this priority**: the maintainer's first decision; it removes the second, almost identical
state.

**Independent Test**: open one repository, press Ctrl+W → the *New Tab* page is the active and
only tab; the window title is "New Tab – Git Client".

**Acceptance Scenarios**:

1. **Given** one repository tab and no page, **When** the user closes that tab, **Then** the
   window stays and shows the *New Tab* page as its only tab, focus on the panel's first item.
2. **Given** the page exists behind the last repository tab, **When** that tab closes, **Then**
   that page becomes active, with its folder line if it had one.
3. **Given** the Git window opens with nothing to show yet (Ctrl+Shift+G while the repository is
   being found, *Plugins > Git Client > Clone* / *Open Repository...* with the dialog open or
   cancelled), **Then** the window shows the *New Tab* page, never a window without a tab.
4. **Given** the page is the window's only tab, **When** a repository is opened by any route
   (the page, the menu bar, a key, the main window, a tab of the last session restored at the
   start), **Then** it takes the page's place and becomes the active tab; no "New Tab" is left
   beside it. A restored tab does so only for a page without a folder line.
5. **Given** the page is the only tab, **When** a route finds a folder that is not a repository,
   **Then** that page shows the folder's line (452 FR-024, unchanged).
6. **Given** the page is the only tab, **Then** its heading is "Choose a repository for this tab"
   with the page's hint — the same as wherever the page is shown.

---

### User Story 3 — "+" never does visibly nothing (Priority: P2)

While the *New Tab* page is the active tab, the "+" button is shown off (grayed, no hover) with
the tooltip "A New Tab is already open"; *File > New Tab* is grayed; Ctrl+T does nothing. When the
page exists behind another tab, "+" is on and brings it forward; when no page exists, "+" creates
it.

**Why this priority**: the maintainer's fourth decision; feedback, not new function.

**Independent Test**: with the page active, read the File menu after it opens (*New Tab* grayed);
press Ctrl+T → nothing changes.

**Acceptance Scenarios**:

1. **Given** the page is the active tab, **Then** "+" is off with the tooltip "A New Tab is
   already open", *File > New Tab* is grayed, and "+" / Ctrl+T change nothing.
2. **Given** a repository tab is active, **Then** "+" is on with the tooltip "New Tab (Ctrl+T)";
   **When** pressed, **Then** the page is shown (the existing one activated, or a new one).

---

### User Story 4 — "+" shows the page without a folder line (Priority: P2)

The page was shown for a folder outside a repository and the user went to another tab. Later the
user presses "+": the page comes back without the folder line, as a page opened by "+" always is.

**Independent Test**: Ctrl+Shift+G in a folder outside a repository while a repository tab is open
(page with the folder line), select the repository tab, press "+" → the page has no folder line.

**Acceptance Scenarios**:

1. **Given** the page exists with a folder line and is not active, **When** the user presses "+"
   or Ctrl+T, **Then** the page becomes active without the folder line; its dialogs start where a
   page opened by "+" starts them.
2. **Given** the page exists with a folder line and the last repository tab closes, **Then** the
   page shows with its folder line (not a "+" route).

---

### Edge Cases

- **The window opened for a repository with saved tabs**: the repository of the panel becomes the
  active tab; the restored tabs come behind it; no page remains (as today).
- **The window opened for a folder outside a repository with saved tabs**: the page with the
  folder line stays active, the restored tabs come behind it (452).
- **Every saved tab fails to restore** (moved, no longer a repository): the page stays.
- **The lone page closed (Esc) while saved tabs are still being restored**: the window closes; the
  tabs still on their way stay saved for the next start (FR-008).
- **A clone started on the lone page, the page closed** — see User Story 1, scenario 3.
- **An error strip shown on the lone page**: Esc closes the error strip first (452: Esc closes the
  window's own error panel as before); the next Esc closes the window.
- **The last repository tab closed by a middle click while the page is active** (452): the page
  stays active as the only tab.
- **The page closed by its tab menu**: a result of an operation may have replaced the page while
  the menu was open (452: the page's serial) — then nothing is closed.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: With no repository tab, the window MUST show the *New Tab* page as its only tab —
  at the start until a repository arrives, after the last repository tab closes, and after a start
  route that opened no repository. A state without a tab MUST NOT exist while the window is shown.
- **FR-002**: Closing the *New Tab* page while it is the window's only tab (Esc, Ctrl+W, the tab
  menu's *Close Tab*, the tab's ×, a middle click) MUST close the Git Client window through its
  ordinary close (the question about running operations included); a close that is refused MUST
  leave the page as it was.
- **FR-003**: Closing the last repository tab MUST keep the window and show the *New Tab* page —
  the existing page (with its folder line) when there is one, else a new page without a folder
  line, with the focus on the panel's first item.
- **FR-004**: While the *New Tab* page is the window's only tab, a repository opened by any route
  MUST take the page's place and become active (a restored tab of the last session only when the
  page has no folder line; otherwise it comes behind the page); a folder outside a repository MUST
  give that page the folder line. While repository tabs are open, 452 FR-005 and FR-008 apply
  unchanged.
- **FR-005**: While the *New Tab* page is the active tab, "+" MUST be shown off (no hover, no
  press), its tooltip MUST read "A New Tab is already open", *File > New Tab* MUST be grayed, and
  "+" / Ctrl+T MUST change nothing. Otherwise "+" MUST be on with its tooltip "New Tab (Ctrl+T)"
  and show the page (the existing one activated, never a second).
- **FR-006**: "+", *File > New Tab* and Ctrl+T MUST show the page without a folder line (an
  existing page's folder is forgotten); every other route keeps 452's folder rules (FR-021–FR-024).
- **FR-007**: The page MUST show the same heading and hint wherever it is shown ("Choose a
  repository for this tab"); the empty window's heading and hint strings, no longer shown, MUST be
  removed with their translations.
- **FR-008**: The page MUST never be saved among the open tabs; a window closed while tabs of the
  last session are still being restored MUST keep those tabs in the saved list (a tab whose restore
  already ended without a repository is dropped as before).

### Key Entities

- **New Tab page**: the one tab without a repository; the window's empty state when it is the only
  tab; at most one; never saved; optionally carries the folder it was shown for.
- **"+" button**: the tab strip's button for the page; on or off.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: From the lone page, closing the Git window takes 1 key (Esc or Ctrl+W); today it
  takes 2 (close the page, then close the window).
- **SC-002**: In no reachable state does the window show the start panel without a tab (probe:
  every row that ends with no repository tab reads page = active).
- **SC-003**: Pressing "+" either changes what the window shows or "+" is visibly off — 0 presses
  without an effect on an "on" button.
- **SC-004**: A repository opened from the lone page's state by any route leaves exactly 1 tab
  (no stray "New Tab").

## Assumptions

- Assumption (autonomous run): the window's ordinary close (`WM_CLOSE`, its question about running
  operations) is the close of FR-002; Alt+F4 and *File > Close Window* are unchanged.
- Assumption (autonomous run): a window opened by the main window's *Plugins > Git Client* items
  without a folder (Clone, Open Repository...) is not driven by the hidden-desktop probe; its rule
  is a pure decision with `saltests` checks, the GUI check is owed to a person.
- The GUI probe shares the product's registry key and refuses to run while the installed program
  runs; then its rows are owed to a person (stop-rules rule 9).

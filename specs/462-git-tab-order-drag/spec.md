# Feature Specification: Git Client — tabs come back in their order, *New Tab* always last, tabs reordered by drag and drop

**Feature Branch**: `462-git-tab-order-drag`
**Created**: 2026-12-11
**Status**: Draft
**Input**: User description (the maintainer, in Czech): "Analyse, design and implement the following fixes in the Git Client UI. Verify and make sure that the tabs with open repositories stay when it opens - that should already be so, but verify it. When I close the client and open it again, every tab with every repository must be kept so that I do not have to open them again. A defect: when I open the Git Client on an empty folder, the historical tabs open and the tab *New Tab* is placed leftmost - it must always be the rightmost and cannot be moved anywhere else. Another function to implement: moving tabs among themselves by drag and drop."

## How to read this specification

- **What it is.** A change of the Git Client window's tab strip (features 449, 452, 459). The
  strip holds the repository tabs and at most one *New Tab* page (452); the repository tabs of
  the last session come back when the window opens (449 FR-013, option *Restore tabs*).
- **What was found (reading the code, to be measured on the build before the fix).**
  1. *New Tab* leftmost: the window opens with the *New Tab* page as its first and only tab
     (459); opened for a folder outside a repository, the page keeps that folder and stays
     active, and every restored tab is added **after** it - the page ends up leftmost.
  2. Restored tabs in a random order: the tabs of the last session are looked up all at once and
     each is added when its lookup ends - the order after a restart can differ from the order
     the user left.
  3. Which restored tab is active after a restart (when the window was not opened for a panel's
     repository) is whichever lookup ends first.
- **What changes.**
  1. The *New Tab* page is always the last item of the strip (right of every repository tab, left
     of "+"), in every route that shows it, and cannot be moved.
  2. Repository tabs are reordered by dragging them with the mouse; the order is kept for the
     next start.
  3. The tabs of the last session come back in the order the user left them.
- **What does not change.** At most one *New Tab* page (452 FR-003); the page is never saved
  (452 FR-011); what the page does (452, 459); when the window opens for a folder outside a
  repository the page for that folder stays active while the restored tabs come behind it - now
  *to its left* (452 edge case, 459 clarification); the panel's repository is the active tab when
  the window opens for a panel's folder (449 FR-013); the option *Restore tabs* (off = nothing is
  restored); a saved tab whose folder no longer exists or is no longer a repository is dropped
  silently (449).

## Clarifications

### Session 2026-12-11

- Q: Which tab is active after the window opens with the tabs of the last session, when neither a panel's repository nor the page for a folder takes that role? → A: the tab that was active when the window closed (saved with the tabs, as a browser does); if it cannot be restored, the leftmost restored tab (the maintainer, 2026-12-11)
- Q: Is there a way to move a tab without the mouse? → A: yes - Ctrl+Shift+PgUp / Ctrl+Shift+PgDn move the active repository tab one place left / right, and the tab's context menu gets *Move Tab Left* / *Move Tab Right* (with the shortcuts shown); new UI strings, translations refreshed in this feature (the maintainer, 2026-12-11)
- Added by the maintainer during the implementation (2026-12-11): (a) in *File Status* the text of the two lists under *Staged files (N)* / *Unstaged files (N)* is cut off and not visible - fix it in this feature; (b) the Czech "háček" for a Git *hook* sounds wrong as a technical term - review the whole Git Client translation in every language so that Git terms read as developers use them (English Git terms may be used or combined with native words) - FR-018, FR-019

## User Scenarios & Testing *(mandatory)*

### User Story 1 — *New Tab* is always the rightmost tab (Priority: P1)

The user has three repositories open in the Git Client and closes the window. Later, in a panel
showing an empty folder (not inside a repository), the user presses Ctrl+Shift+G. The Git window
opens with the *New Tab* page for that folder, and the three repositories of the last session
come back as tabs - **to the left of** the *New Tab* page, which stays active and is the last tab
of the strip, just before "+".

**Why this priority**: the defect the maintainer reported; a page between or before repository
tabs breaks the convention of every tabbed program ("new tab" is at the end).

**Independent Test**: save three tabs, close the window, open it for a folder outside a
repository; read the strip's order.

**Acceptance Scenarios**:

1. **Given** three tabs saved from the last session, **When** the window opens for a folder outside a repository, **Then** the strip shows the three repository tabs first and the *New Tab* page last, and the page stays active.
2. **Given** repository tabs open and no page, **When** the user presses "+" (or Ctrl+T, *File > New Tab*), **Then** the page appears as the last tab.
3. **Given** the page is open and not active, **When** a repository is opened by a menu or key route (a new tab), **Then** the new repository tab is inserted before the page, which stays last.
4. **Given** the page is open, **When** a repository tab is closed, **Then** the page is still last.
5. **Given** the page is active and the user chooses a repository on it, **When** the repository opens, **Then** its tab takes the page's place - the last place (452 FR-005 unchanged).

---

### User Story 2 — the tabs of the last session come back, in their order (Priority: P1)

The user works with five repositories in five tabs, arranged in a deliberate order. The user
closes the Git window (or quits Tandem Commander) and opens it again: the same five repositories
are open, in the same order, without being opened again by hand.

**Why this priority**: the maintainer asked to verify it explicitly; drag and drop (Story 3) is
worth nothing if its order is lost at the next start.

**Independent Test**: open five repositories in a known order, close the window, open it again
(also: quit the program and start it again); compare the strips. Repeat with a slow lookup of
one repository (the first one) so the lookups end in another order than they were started.

**Acceptance Scenarios**:

1. **Given** five repository tabs A, B, C, D, E and *Restore tabs* on, **When** the window is closed and opened again from the plug-in menu, **Then** the strip shows A, B, C, D, E in this order.
2. **Given** the same, **When** the program is closed and started again (with its configuration saved on exit), **Then** the same five tabs come back in the same order.
3. **Given** the lookup of A takes longer than the others, **When** the window opens, **Then** A still ends up first.
4. **Given** the window opens for a panel's folder inside C, **When** the tabs are restored, **Then** C is active and the strip still shows A, B, C, D, E.
5. **Given** the window is closed while tabs are still being restored, **When** it opens again, **Then** none of the saved tabs is lost and the order is kept (459 F1).
6. **Given** a saved repository's folder was deleted meanwhile, **When** the window opens, **Then** the other tabs come back in their order and the missing one is dropped without a message.
7. **Given** D was the active tab when the window closed, **When** the window opens from the plug-in menu, **Then** D is active once restored, and no other restored tab was shown active before it.
8. **Given** D was active and its folder was deleted meanwhile, **When** the window opens from the plug-in menu, **Then** the leftmost restored tab (A) is active.

---

### User Story 3 — reorder repository tabs by drag and drop (Priority: P2)

The user presses the mouse button on a repository tab, drags it left or right along the strip and
releases it: the tab lands at the place where it was released; the other tabs move aside while
it is dragged, so the user sees where it will land. The new order is kept for the next start.

**Why this priority**: a new convenience asked by the maintainer; tabs are usable without it.

**Independent Test**: with four repository tabs and the page, drag the first tab past the third
one and release; read the strip's order; close and open the window again.

**Acceptance Scenarios**:

1. **Given** tabs A, B, C, D and the page, **When** the user drags A over the middle of C and releases, **Then** the order is B, C, A, D, page.
2. **Given** the same, **When** the user drags B past the page (or past "+") and releases, **Then** B lands as the last repository tab, before the page.
3. **Given** a drag in progress, **When** the user presses Esc (or the drag is cancelled by the system, e.g. another window takes the mouse), **Then** the tabs return to their order before the drag.
4. **Given** the user presses the mouse on a tab and moves it less than the system's drag distance, **When** the button is released, **Then** it is an ordinary click (the tab becomes active), no move.
5. **Given** the *New Tab* page, **When** the user tries to drag it, **Then** nothing moves (the page cannot be dragged).
6. **Given** a tab was moved, **When** the window is closed and opened again, **Then** the moved order comes back.
7. **Given** the user drags a tab that is not active, **When** it is dropped, **Then** the dragged tab becomes the active tab (as in browsers and Windows Terminal); its content and any running operation stay with it.
8. **Given** tabs A, B, C and the page with B active, **When** the user presses Ctrl+Shift+PgDn, **Then** the order is A, C, B, page; a second Ctrl+Shift+PgDn changes nothing (B is the last repository tab).
9. **Given** the same, **When** the user opens B's context menu, **Then** *Move Tab Left* and *Move Tab Right* are offered with their shortcuts, each disabled when the move is impossible; the *New Tab* page's context menu has neither.

---

### Edge Cases

- A drag is in progress when a restored tab arrives, a tab's operation ends or a tab is closed by
  another route: the drag is cancelled (the strip returns to the current order of tabs) rather
  than dropping a tab at a place computed for another set of tabs.
- A drag with only one repository tab: nothing can move; the tab simply stays (no visible change).
- A tab with a running operation, a kept result or a failure mark can be dragged like any other;
  its marks, progress window and lock go with it.
- Dropping a tab exactly where it started changes nothing and saves nothing new.
- The strip is wider than the window (many tabs): a drag works over the tabs that are visible;
  dropping right of the last tab means "last repository tab".
- A repository opened while the page is the window's only tab takes the page's place (459) - the
  page disappears; it is not left behind as a last tab.
- The window opens for a panel's repository that is not among the saved tabs: the restored tabs
  come back in their saved order, and the panel's repository's tab comes after them (a repository
  opened in this session joins at the end, like a new tab).
- Two Git windows (if ever open at once): each saves its own tabs; the window closed last decides
  what the next start restores (as before).
- *Restore tabs* off: nothing is restored, the drag and drop works and the page is last as
  everywhere else.
- Dark, Light and High Contrast: the drag's feedback is visible in each theme.

## Requirements *(mandatory)*

### Functional Requirements

**The *New Tab* page's place**

- **FR-001**: The *New Tab* page, whenever it exists, MUST be the last item of the tab strip - after every repository tab and immediately before "+".
- **FR-002**: Every route that adds a repository tab while the page exists and stays (a restore, a menu or key route, the main window) MUST insert the tab before the page.
- **FR-003**: A repository that replaces the page (a choice on the page, a route while the page is the only tab - 452 FR-005, 459) MUST take the last place.
- **FR-004**: The page MUST NOT be movable: it cannot be dragged, and no repository tab can be dropped after it.

**Restoring the last session**

- **FR-005**: With *Restore tabs* on, every repository tab open when the window closed (or when the program ended) MUST come back when the window opens again, except a tab whose folder no longer exists or is no longer a repository.
- **FR-006**: The restored tabs MUST come back in the order in which they were saved, regardless of the order in which their lookups end.
- **FR-007**: A repository opened at the start by the window's own route (the panel's folder, a path from the main window) that is one of the saved tabs MUST take its saved place among the restored tabs; one that is not among them MUST come after the restored tabs.
- **FR-008**: The saved list MUST record the tabs in the strip's order whenever that order changes (a tab opened, closed or moved) and when the window closes; a tab still being restored when the window closes MUST stay in the saved list at its saved place.
- **FR-009**: When the window opens with restored tabs and no other route takes the active role, the tab that was active when the tabs were last saved MUST become active once it is restored; if it cannot be restored, the leftmost restored tab MUST become active. While it is not yet known, the window MUST NOT switch between restored tabs (no flicker of several activations). The panel's repository (449 FR-013) and the page shown for a folder outside a repository (452, 459) keep their precedence; a tab the user activates during the restore is never taken away from them.

**Drag and drop**

- **FR-010**: The user MUST be able to move a repository tab to another place among the repository tabs by pressing the mouse button on it, dragging it along the strip and releasing it.
- **FR-011**: A drag MUST start only after the pointer moved at least the system's drag distance with the button held; a shorter movement is a click.
- **FR-012**: While dragging, the strip MUST show where the tab will land (the other tabs move aside as the pointer passes their middle) and must not flicker between two places when the pointer rests near a border.
- **FR-013**: Releasing the button MUST place the tab at the shown place and make it the active tab; releasing at the starting place changes nothing.
- **FR-014**: Esc during a drag, a loss of the mouse capture, or a change of the set of tabs during the drag MUST cancel it and show the order of the tabs as it is.
- **FR-015**: A moved tab MUST keep everything it holds (its repository, view, filters, selection, commit draft, running operation, its progress window, result marks and lock).
- **FR-016**: The new order MUST be saved for the next start (FR-008) and used by every order-dependent command (Ctrl+Tab / Ctrl+Shift+Tab cycle in the strip's order, the tab closed by Ctrl+W leaves its neighbour active as before).
- **FR-017**: Ctrl+Shift+PgUp / Ctrl+Shift+PgDn MUST move the active repository tab one place left / right (no wrap-around; never past the page); the repository tab's context menu MUST offer *Move Tab Left* / *Move Tab Right* showing these shortcuts, each disabled where the move is impossible (first / last repository tab, one tab only). Neither exists for the *New Tab* page.

**Additions of 2026-12-11**

- **FR-018**: In *File Status* the headers *Staged files (N)* / *Unstaged files (N)* and the text of the lists under them MUST be shown whole whenever the window leaves room for it (in every enabled language); text is shortened only when the room truly runs out, and then visibly (an ellipsis), never cut off silently.
- **FR-019**: Every enabled translation of the Git Client MUST use Git's technical terms (hook, commit, push, pull, fetch, merge, rebase, stash, branch, tag, remote, staging, checkout, ...) the way developers of that language use them - one rendering per term across the module, English Git terms where that is the developers' usage - and never a literal everyday word (e.g. Czech "háček" for *hook*). The choices are hand pins with the reason, so a machine refresh never brings the literal words back.

### Key Entities

- **Repository tab**: one open repository in the strip; its place in the strip is now chosen by the user and kept.
- **New Tab page**: the start panel shown as a tab (452); not a repository, never saved; always last.
- **Saved tabs**: the ordered list of repositories open when the window last saved its tabs (an existing setting of the plug-in); its order is the strip's order; it also records which of them was active.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In 10 of 10 openings of the window for a folder outside a repository with 1-5 saved tabs, the *New Tab* page is the last tab of the strip.
- **SC-002**: In 10 of 10 close-and-open cycles of the window with 5 saved tabs - including runs where the first tab's lookup is made the slowest - the tabs come back complete and in the saved order.
- **SC-003**: A tab moved by drag and drop is in its new place in the strip at once and again after the window (and the program) is closed and opened.
- **SC-004**: No route (restore, "+", Ctrl+T, a menu or key route, a drag, a close) leaves the *New Tab* page anywhere but last - checked after each route in an automated probe.
- **SC-005**: A click on a tab (movement below the drag distance) never moves it.

## Assumptions

- Persistence across a program restart follows the program's own rule: the plug-in's settings
  (with the saved tabs) are written when the program saves its configuration (on exit, with
  *Save configuration on exit*, or by the user's save). Without a save the next start restores
  what was last saved - as for every other setting; this feature does not change it.
- "Close the client and open it again" covers both closing the Git window within one program run
  and quitting and restarting the program.
- The drag stays inside the strip of one window: dragging a tab out to make a new window, into
  another window or onto the main window is out of scope.
- A tab of the last session that cannot be restored (folder missing, not a repository, the
  ownership question that a restore never asks) is dropped as before.
- Persistent changes: the order of the saved list and which saved tab was active (with the saved tabs, cleared with them by *Clear History*); no new option or stored file.
- The look of the drag (which tab moves, the hover colours) follows the strip's existing style in
  all three themes; real-pointer checks on a person's desktop are owed to the maintainer where
  the hidden-desktop probe cannot drive them.

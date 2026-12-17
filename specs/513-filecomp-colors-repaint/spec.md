# Feature Specification: File Comparator's Colors settings page works in Dark

**Feature Branch**: `513-filecomp-colors-repaint`
**Created**: 2026-12-17
**Status**: Draft
**Input**: User description: "Backlog item file-comparator-settings-the-colors-page-blocks-a-repaint-in - implement exactly what it describes." From backlog item file-comparator-settings-the-colors-page-blocks-a-repaint-in.

## Background (measured at b3ce291a)

The item reported that, in the Dark theme, a probe's synchronous repaint of File Comparator's
settings sheet on its *Colors* page (and on the page after it) did not return, while in Default
every page repainted at once. The item asked first whether a user sees anything at all.

A new hidden-desktop probe (`probe/fccolors_probe.ps1`) opened the sheet the same way (Plugins
Manager, File Comparator, Configure, each page in turn) and, per page, measured the program's idle
CPU, the pending update regions of the sheet's children and a timed repaint; when the repaint
blocked, it read the main thread's stack with a debugger (non-invasive, local symbols only):

- Dark: page 0 repaints in 8 ms; on page 1 (*Colors*) the repaint does not return in 15 s, the
  program uses no CPU, then no longer answers its main window (WM_NULL times out) and opens no
  Change Directory dialog. Default: all three pages repaint in 9-12 ms and the program stays alive.
- The stack (`probe/stack_before_DARK1.txt`) shows this is **not a paint problem but a crash**:
  while the *Colors* page is being created, the shared page code applies the Dark theme to the
  page's controls **before** the page's own initialisation; a control then notifies the page; the
  page's notification handling falls through into its "system colours changed" handling, which
  refreshes the colours for the selected item of a list that is still empty (no selection = -1) and
  reads outside its table - an access violation. The main thread then waits in the crash handler,
  which is why the program "stopped serving" the probe.
- In Default the theme step is a strict no-op, so no early notification arrives and nothing
  happens.

So a user who works in Dark and opens File Comparator's configuration and clicks *Colors* gets the
program's crash: the defect is real and worse than the item assumed.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Open the Colors page in Dark (Priority: P1)

A user working in the Dark theme opens File Comparator's configuration (from the Plugins Manager or
the plug-in's own menu) and switches to the *Colors* page to adjust the comparison colours.

**Why this priority**: today this crashes the whole program; it is the item's main point.

**Independent Test**: the probe opens the sheet in Dark, switches to every page and repaints each
synchronously; every repaint returns within 2 s and the program stays alive and responsive.

**Acceptance Scenarios**:

1. **Given** the Dark theme, **When** the user opens File Comparator's configuration and selects the
   *Colors* page, **Then** the page shows (the item list, the colour buttons, both previews) and the
   program keeps working.
2. **Given** the *Colors* page shown in Dark, **When** the sheet is repainted synchronously, **Then**
   the repaint returns at once (within 2 s), as in Default.
3. **Given** the *Colors* page and the page after it visited in Dark, **When** the user closes the
   sheet and runs another command (Change Directory), **Then** that command opens normally.

---

### User Story 2 - The Colors page behaves as before in Default (Priority: P2)

A user in the Default theme opens the same page: it looks and works as it did.

**Why this priority**: the fix must not change the Default theme.

**Independent Test**: the probe's Default rows stay PASS; a capture of each page in Default equals
the one taken before the fix.

**Acceptance Scenarios**:

1. **Given** the Default theme, **When** the user opens every page of the sheet, **Then** each page
   repaints at once and its content is unchanged.

---

### User Story 3 - Colours still update when they should (Priority: P3)

Changing an item in the list, picking a colour, pressing *Default* or a system colour change still
updates the colour buttons and both previews.

**Why this priority**: the defect's path is the page's colour refresh; the refresh itself must keep
working where it is meant to.

**Independent Test**: the probe selects each item of the list and checks that the colour buttons
shown change with it, and presses *Default*; the previews still paint.

**Acceptance Scenarios**:

1. **Given** the *Colors* page, **When** another item is selected in the list, **Then** the shown
   colour buttons and their descriptions follow the item.
2. **Given** the *Colors* page, **When** the system colours change, **Then** the page refreshes its
   colours (as before).

### Edge Cases

- A notification or a colour-change message that reaches the page before its own initialisation
  (Dark theming, a theme switch at that moment) is ignored safely - never a crash.
- The item list has no selection (-1): the colour refresh does nothing for the item part instead
  of reading outside its table.
- Notifications other than "page activated" (page deactivated, apply, custom draw of a button)
  no longer trigger a colour refresh; they go to the shared page handling as for every other page.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Opening File Comparator's *Colors* settings page in the Dark theme MUST NOT crash the
  program; the page MUST show all its content.
- **FR-002**: A synchronous repaint of the sheet on every page MUST return within 2 s in Dark, as in
  Default.
- **FR-003**: The page MUST handle a notification other than "page activated" without running its
  colour refresh (the fall-through from the notification handling into the system-colour handling
  is removed).
- **FR-004**: The page's colour refresh and its item handling MUST be safe before the page's own
  initialisation and with no item selected: no table read with an invalid index, no use of a
  preview that does not exist yet.
- **FR-005**: In Default, every page MUST look and behave as before (captures equal to the ones
  before the fix).
- **FR-006**: The colour refresh MUST still run on a system colour change, on *Default*, after a
  colour is picked, and the shown buttons MUST still follow the selected item.

### Key Entities

- **Colors page**: the item list (common / left / right colours), up to four rows of colour buttons
  with descriptions, two previews.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In Dark, all three pages of File Comparator's settings repaint in under 2 s each and
  the program answers and opens Change Directory afterwards (probe rows PASS; before: the *Colors*
  page crashed the program).
- **SC-002**: In Default, all three pages repaint in under 2 s and their captures equal the captures
  taken before the fix.
- **SC-003**: The *Colors* page shows its full content in both themes (the list, the visible colour
  buttons, both previews painted) - checked by the probe's content inventory.
- **SC-004**: Selecting each item of the list changes the visible colour buttons as before.
- **SC-005**: The median repaint time of each page that worked before the fix is no slower after
  it (within noise: at most the larger of +20 % and +5 ms); the Colors page in Dark repaints in the
  same range as in Default.

## Clarifications

### Session 2026-12-17

- Q: The item asks to fix "a repaint that never returns"; the measurement shows a crash during
  page creation. Is the crash the item's defect? → A: yes - it is the cause of the observed
  blocked repaint and the program no longer serving the probe; fixing it is what makes the repaint
  return (autonomous run: item).
- Q: Fix it in File Comparator's page, or change the shared page code so that the Dark theming runs
  after every page's own initialisation? → A: in File Comparator's page (the fall-through and the
  guards); the order of the shared code is established since feature 036 and serves every plug-in's
  pages - changing it is outside the item and risks other pages (autonomous run: conservative).
- Q: How fast must the pages repaint after the fix, beyond "within 2 s"? → A: no slower than
  before the fix - the median of repeated synchronous repaints of each page that worked before
  (all pages in Default, page 0 in Dark) within measurement noise; the Colors page in Dark in the
  same range as in Default (autonomous run: rule - the maintainer's "function first, then speed").

### Maintainer decisions

- none (the item has no `## Decisions` section).

## Assumptions

- Assumption (autonomous run): the crash dialog of a real desktop is what a user sees; the hidden
  desktop shows the same code path (the stack is deterministic), so no person check is owed for
  the defect itself.
- Assumption (autonomous run): other plug-ins' settings pages are not part of this item; the
  measured FTP and PictView sheets repaint in Dark (feature 511 probe).
- File Comparator is enabled in the default build (`plugins.cfg`).

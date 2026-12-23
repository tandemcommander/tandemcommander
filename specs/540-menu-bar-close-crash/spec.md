# Feature Specification: Closing a window while its menu is open never crashes the program

**Feature Branch**: `540-menu-bar-close-crash`
**Created**: 2026-12-23
**Status**: Draft
**Input**: User description: "Backlog item db-viewer-a-click-on-its-menu-bar-while-the-program-closes (backlog/items/db-viewer-a-click-on-its-menu-bar-while-the-program-closes/desc.md) - implement exactly what it describes." From backlog item db-viewer-a-click-on-its-menu-bar-while-the-program-closes.

## Background (measured at af9251cb8)

The item saw Database Viewer crash the program when it was closed right after a click on its menu bar, and
suspected a race. It is not a race: whenever the viewer is closed while its menu is open, the window and the menu
are destroyed while the menu is still being served, and the program continues in freed memory. Measured on a hidden
desktop, every time: the viewer asked to close by another program, closed from the taskbar, or closed because the
whole program ends. When only the menu bar is active (its popup was closed with Esc) nothing crashes, but the
viewer's thread never ends. The same happens in PictView, in Batch Rename and in the program's own Find window, and
with the viewers' context menus, because all of them use one shared menu.

A person can reach it: open a menu in the viewer and close the window from the taskbar, or start an update that
closes the program.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for the batch of 2026-12-23 set the same limits, so the run keeps them

### Session 2026-12-23

- Q: Is the click ignored, or is the window closed? → A: the menu ends without a command and the window closes, as the user or the program asked (autonomous run: item, "the viewer is closed first")
- Q: Only Database Viewer, or every window with the shared menu? → A: every one, also windows of plug-ins that are not part of this project: the defect is in the shared menu (autonomous run: item, "find which object the menu bar reads after it is freed")
- Q: Does a plug-in have to change or be rebuilt? → A: no, the plug-in interface stays as it is (autonomous run: rule, the interface is append-only and maintainer-owned)
- Q: Does the rule also hold for the program's main window and its own menu? → A: yes, the menu ends and the window then closes as it does without a menu, with all its usual questions (autonomous run: recommended, one shared menu)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A viewer closed with its menu open (Priority: P1)

A user has a menu of Database Viewer open and the window is closed from the taskbar, by another program, or because
the whole program is closing.

**Why this priority**: today the whole program crashes; work in the panels and in other windows is lost.

**Independent Test**: open the viewer's menu, close the window in each of these ways, check the program lives on.

**Acceptance Scenarios**:

1. **Given** an open menu of the viewer, **When** the window is asked to close, **Then** the menu disappears, no command is carried out, the window closes and the program goes on.
2. **Given** an open submenu, **When** the window is asked to close, **Then** the same.
3. **Given** only the menu bar active without a popup, **When** the window is asked to close, **Then** the window closes and nothing of it stays running.
4. **Given** an open menu, **When** the program is closed and the question about open viewers is answered *Yes*, **Then** the program ends normally.
5. **Given** the open context menu of the viewer, **When** the window is asked to close, **Then** the same as 1.

### User Story 2 - The other windows with the same menu (Priority: P1)

**Why this priority**: the same crash, measured in PictView, Batch Rename and Find.

**Independent Test**: the scenarios of story 1 in each window.

**Acceptance Scenarios**:

1. **Given** an open menu in PictView, Batch Rename or Find, **When** the window is closed in any of these ways, **Then** the program goes on (or ends normally when it is the program that closes).

### User Story 3 - Menus work as before (Priority: P2)

**Independent Test**: open menus with the mouse, move between them, close them with Esc, carry out a command.

**Acceptance Scenarios**:

1. **Given** any of these windows, **When** its menus are used normally, **Then** nothing differs from before.

### Edge Cases

- The window is destroyed directly inside the menu, without a request that could wait (Find is closed this way when the program ends).
- Another window of the same thread is closed while the menu is open.
- The thread is told to end while the menu is open: the menu must not swallow it.
- The main window is closed while its own menu is open.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The menu MUST never read or draw a window, menu or item that was destroyed.
- **FR-002**: A request to close a window that arrives while a menu of its thread is open MUST end the menu without a command and then be carried out.
- **FR-003**: When a window is destroyed directly while its menu is open, the menu MUST end at once and the window's thread MUST end as it does without a menu.
- **FR-004**: A request to end the thread MUST NOT be lost in the menu.
- **FR-005**: This MUST hold for every window that uses the shared menu, without a change of the plug-in interface.
- **FR-006**: Normal use of menus MUST NOT change.

## Success Criteria *(mandatory)*

- **SC-001**: 0 crashes and 0 threads left running in all the measured combinations of window, menu state and way of closing (before: all but one failed).
- **SC-002**: After each of them the same window opens again, and the program ends normally.
- **SC-003**: The rows of normal menu use give the same result before and after.

## Assumptions

- Assumption (autonomous run): a dialog or message box of the viewer that is open while the window is closed is another matter than the menu and is not covered.
- Assumption (autonomous run): the hidden desktop has no real mouse; the clicks are posted, as in the item's own evidence.

# Feature Specification: The user is told where the Tree view is not supported

**Feature Branch**: `565-tree-not-supported-note`
**Created**: 2026-12-28
**Status**: Draft
**Input**: From backlog item alt-1-says-nothing-where-the-tree-view-is-not-supported. "Backlog item alt-1-says-nothing-where-the-tree-view-is-not-supported (backlog/items/alt-1-says-nothing-where-the-tree-view-is-not-supported/desc.md) - implement exactly what it describes"

## Background (measured at 9d00d893e)

The Tree view (feature 454) shows folders of a disk. On a phone, on FTP / SFTP, in the Registry and in other plug-in panels, and in an archive the panel shows *Detailed* instead,
and nothing says why. Measured in a ZIP archive and in the Registry: no message for Alt+1 (panel and command line) and for the menu commands, and no note when a panel that
shows a tree goes there.

## Clarifications

### Maintainer decisions

- "The Tree view is not extended to plug-in file systems - it is all right that they do not support it, only the user has to be told (2026-12-28)" - binding
- "The message is shown everywhere the tree is not supported: not only on a phone, also in the other plug-ins without it (2026-12-28)" - binding
- "It stays a simple message (2026-12-28)" - binding
- "When a panel with a tree is switched to FTP or a phone, something is shown to the user as well (2026-12-28)" - binding

### Session 2026-12-28

- Q: Does a refresh of the same place or another sort order remove the note? → A: no, neither moves the focus nor selects anything (autonomous run: item)
- Q: Does quick search remove it? → A: yes, it looks for another item (autonomous run: conservative)
- Q: The user chooses another view there (Alt+2) while the note is shown? → A: the note goes: "Detailed is shown" would not be true any more (autonomous run: conservative)
- Q: The place is empty (no phone connected)? → A: the note replaces "No files found" in the information line; the panel itself still says it is empty (autonomous run: item)
- Q: An archive opened from a tree into a new tab? → A: a change of tabs, nothing is shown (autonomous run: item)
- Q: The panel goes from an archive to a phone while Tree is still chosen? → A: no note, the panel did not show a tree (autonomous run: item)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The user chooses Tree where it is not supported (Priority: P1)

**Why this priority**: the reported case; the function looks broken.

**Independent Test**: Alt+1 and the menu commands in an archive and in the Registry.

**Acceptance Scenarios**:

1. **Given** a panel in an archive or in a plug-in's file system, **When** the user presses Alt+1 in the panel or in the command line, **Then** one message box says that the Tree view is not supported there and is available for folders on a disk.
2. **Given** the same, **When** the user picks Tree in the *Left* / *Right* menu or under the *Views* button, **Then** the same box, judged by the panel the menu belongs to, not by the active one.
3. **Given** the box was closed, **Then** the panel shows what it showed, the focus is where it was, and the tree appears once the panel is on a disk again.
4. **Given** a panel on a disk, **When** Tree is chosen, **Then** the tree and no box.

### User Story 2 - A panel with a tree goes to such a place (Priority: P1)

**Why this priority**: the maintainer's decision; the view changes by itself.

**Independent Test**: from a tree into an archive by Enter and by a typed path, and to the Registry.

**Acceptance Scenarios**:

1. **Given** a panel shows a tree, **When** it goes to an archive or to a plug-in's file system, **Then** the information line says that the Tree view is not supported there and *Detailed* is shown; no box.
2. **Given** the note, **When** the listing is refreshed or sorted, **Then** the note stays; **When** the user moves the focus or selects, **Then** the usual content comes and stays.
3. **Given** the note, **When** the panel goes deeper in the same place, **Then** no note.

### User Story 3 - Silence elsewhere (Priority: P1)

**Acceptance Scenarios**:

1. **Given** the program starts, tabs are changed, the configuration is changed, or Alt + mouse wheel passes through the views, **Then** neither a box nor a note.
2. **Given** an archive that cannot be opened, **When** it is entered from a tree, **Then** its own message as before, the tree stays and there is no note.

### Edge Cases

- The information line is switched off: nothing is shown instead of the note (accepted by the item).
- Alt+1 held down: one box; what is held goes to the box.

## Requirements *(mandatory)*

- **FR-001**: Each choice of Tree by the user (Alt+1 in the panel and in the command line, *Left* / *Right* menu, *Views* button) for a panel that does not show a disk folder MUST show exactly one message box with the information icon.
- **FR-002**: No other way a view is set (start, tabs, configuration, plug-ins, Alt + wheel) MUST show it.
- **FR-003**: A panel whose shown tree gives way to *Detailed* in an archive or a plug-in's file system MUST say so in its information line, except at the start and on a change of tabs.
- **FR-004**: The note MUST stay over a refresh and a new sort order of the same place and MUST end with the first move of the focus, selection, quick search, choice of another view or change of place.
- **FR-005**: What happens to the view MUST stay as it is (FR-003 of feature 454 without "Alt+1 there shows no error").
- **FR-006**: Both texts MUST exist in all 11 languages.

## Success Criteria *(mandatory)*

- **SC-001**: In 100 % of the driven ways of choosing Tree in an archive and in the Registry one message appears; before 0 %.
- **SC-002**: In 100 % of the driven ways from a tree into them the information line says so; before 0 %.
- **SC-003**: 0 messages and notes on a disk, at the start, on a change of tabs and with Alt + wheel.

## Assumptions

- Assumption (autonomous run): a real phone, FTP and SFTP go the same way as the Registry (one place for all plug-in file systems); a phone is a line of the release checklist.
- No new configuration, no new control, no change of the plug-in interface.

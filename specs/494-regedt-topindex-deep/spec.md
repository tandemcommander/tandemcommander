# Feature Specification: Registry Editor keeps its top-index memory inside its bounds below deep keys

**Feature Branch**: `494-regedt-topindex-deep`
**Created**: 2026-12-15
**Status**: Draft
**Input**: User description: "Backlog item registry-editor-overflows-its-top-index-cache-below-deep-key - implement exactly what it describes." From backlog item registry-editor-overflows-its-top-index-cache-below-deep-key.

## Clarifications

### Session 2026-12-15

- Q: Should the memory grow to hold every path the panel can show, or refuse paths over 259 characters? → A: Grow to the plug-in's full key-name size (545 characters with the terminator) and also check the length before copying; a path that still does not fit clears the memory (autonomous run: item - "holds any path the panel can show (MAX_FULL_KEYNAME, bounded copy), or refuses"; both parts, so deep keys keep their remembered scroll positions).
- Q: Where do the memory's rules live so that they can be tested without the GUI? → A: In a header-only rule under `src/common/` (the plug-in cannot compile a `.cpp` from there), used by the Registry Editor and checked by `saltests` (autonomous run: rule - `CLAUDE.md` *Working method* "Put pure decisions in a header under `src/common/` with `saltests` checks" and *Plugins and shared engines* "header-only").
- Q: Does the comparison of the remembered path change (it is a locale-aware, case-insensitive comparison)? → A: No - kept as it is; only the bounds change (autonomous run: conservative - existing behaviour for every case the item does not name).
- Q: Are the three "too long path name" boxes on entering a key over 259 characters fixed here? → A: No - they come from the core's 260-byte path buffers of the plug-in interface; an Inbox item records them (autonomous run: rule - stop-rules rule 11, a fix that needs the plug-in interface is an item).
- Q: Do the other plug-ins' copies of the memory (FTP, Undelete, DemoPlug) change? → A: No - each keeps paths no longer than its own path buffer (measured by reading: Undelete copies from its `MAX_PATH` path, FTP sizes it `FTP_MAX_PATH`; DemoPlug is off) (autonomous run: conservative).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Enter down a deep chain of keys does not corrupt the program (Priority: P1)

A user browses the registry in a panel and presses Enter on subkey after subkey until the panel
shows a key whose full path is longer than 259 characters (the plug-in allows up to 511), and then
presses Enter on a subkey of that key, and later goes back up with Enter on "..".

**Why this priority**: The defect of the item: today the second Enter copies the current path into
a 260-character memory, writes past it and corrupts the plug-in's object (measured: a Debug build
stops with "Buffer is too small"; a Release build writes at an offset taken from the key name).

**Independent Test**: Hidden-desktop probe row DEEP: a scratch chain under `HKCU` whose remembered
paths are 239, 370 and 501 characters; walk down three levels with Enter and back up three levels;
the program stays alive without a fatal window, ends at the starting key and exits cleanly.

**Acceptance Scenarios**:

1. **Given** the panel at a key whose path is 370 characters, **When** the user presses Enter on its
   subkey, **Then** the panel opens the subkey and nothing is written outside the plug-in's memory.
2. **Given** the panel three levels below the starting key (remembered paths up to 501 characters),
   **When** the user goes back up with Enter on ".." three times, **Then** the panel is at the
   starting key and each level gets back its remembered scroll position where one was remembered.
3. **Given** a short chain (control), **When** the user walks down and up, **Then** the behaviour is
   as before (remembered scroll positions restored).

---

### User Story 2 - Find and Export routes never pass more room than their buffer has (Priority: P3)

The user opens Find (menu, context command, Alt+F7) or Export (menu) on a registry panel.

**Why this priority**: Found on the way; not reachable as an overflow with the file-system name
`reg`, but the buffer size handed on must be the room that is left.

**Independent Test**: Reading and the existing behaviour: Find opens at the current key, Export
proposes the current key.

**Acceptance Scenarios**:

1. **Given** a panel at any key, **When** the user opens Find or Export, **Then** the dialog starts at
   that key, as before.

---

### User Story 3 - Find's *Focus* leaves no open registry handle (Priority: P3)

In the Find window the user chooses *Focus* on a found key or value.

**Acceptance Scenarios**:

1. **Given** a found item that exists, **When** the user chooses *Focus*, **Then** the panel focuses
   it and the registry key opened for the existence check is closed again.

### Edge Cases

- A path longer than the memory can hold (cannot happen from the panel: the plug-in refuses keys of
  512 characters and more): the memory refuses to remember it (it is cleared), nothing is written
  past it; going back up then simply has no remembered position (the panel shows the top).
- A remembered sequence longer than the 50 levels kept: the oldest level is dropped, as before.
- Going up from a key whose path no longer matches the remembered one: nothing restored, as before.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The Registry Editor's top-index memory MUST hold any key path the panel can show (up to
  the plug-in's full key-name limit) in full.
- **FR-002**: The memory MUST copy a path only after checking it fits; a path that does not fit MUST
  be refused (the memory cleared), never cut and never written past the memory.
- **FR-003**: The remembering and finding decisions (does a path continue the remembered one, does it
  match it, drop the oldest level when full) MUST behave as before for every path that fits.
- **FR-004**: The memory's rules MUST be testable without the GUI (`saltests` checks), including a
  path of the largest length, a path one character too long, and a guard that nothing past the
  memory changes.
- **FR-005**: The three Find routes (context command Search, Alt+F7 / OpenFindDialog, menu Find) and
  the menu Export route MUST pass the room left after the file-system name to the path query, not the
  whole buffer.
- **FR-006**: Find's *Focus* MUST close the registry key it opened to check that the item exists.

### Key Entities

- **Top-index memory**: the last remembered key path and up to 50 remembered scroll positions, one
  per level entered from it.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Probe row DEEP: before the fix FAIL (fatal "Buffer is too small" at the second Enter);
  after the fix PASS for walking down and up and for a clean exit.
- **SC-002**: Probe row SHORT passes before and after (no regression).
- **SC-003**: `saltests` checks of the memory pass, and a negative control (the memory without its
  length check) fails them; the Registry Editor's build fails when its memory is smaller than the
  longest key path the panel can show.

## Assumptions

- Assumption (autonomous run): the memory's capacity is the plug-in's full key-name buffer size
  (`MAX_FULL_KEYNAME`, 545 characters including the terminator), which holds every path the panel can
  reach (the plug-in refuses 512 characters and more); the item names this option first.
- Assumption (autonomous run): the three "too long path name" boxes shown when the panel enters a key
  over 259 characters come from the core asking every plug-in for its path into a 260-byte buffer
  (the plug-in interface's `GetCurrentPath` contract, a known limit of feature 380). They are out of
  scope: a fix needs the plug-in interface (maintainer-owned) - recorded as an Inbox item.
- The other plug-ins' copies of the top-index memory (FTP, Undelete, DemoPlug) keep paths no longer
  than their own path buffers and are not affected.

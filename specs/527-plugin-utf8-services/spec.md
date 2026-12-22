# Feature Specification: Plug-in services get UTF-8 or wide variants beside the code-page ones

**Feature Branch**: `527-plugin-utf8-services`
**Created**: 2026-12-22
**Status**: Draft
**Input**: User description: "Backlog item plugin-ansi-services-interface-decision (backlog/items/plugin-ansi-services-interface-decision/desc.md) - implement exactly what it describes." From backlog item plugin-ansi-services-interface-decision.

## Background (measured at 8e30da73b)

The program offers its plug-ins services that show and return texts: a folder the user picks, a size such as
"1 234 bytes", a remaining time, a count of files, the name of a conversion table, the list of installed modules.
Several of them use the system code page, or mix it with Unicode in one text. Letters the code page does not have
are lost: a picked folder can come back as another one, and a size can show wrong characters. Plug-ins built
earlier rely on these services, so they cannot change (plug-in interface 111 has no other variant of them).

The plug-ins of the program repair the results themselves, each in its own way, or show them damaged.
Three more services give code-page text and are not in the item's table: the names of the program's commands
(two services, used for menus) and the text of a path error.

## Clarifications

### Maintainer decisions

- Option B: append new UTF-8 or wide variants beside the old code-page services and move our plug-ins over step by step; the old services stay unchanged and older plug-ins keep working - the complete solution is wanted although it is the most work (2026-12-20) - binding
- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the run keeps the same limits anyway, because the maintainer's instructions for the batch of 2026-12-20 set them for every item of the batch

### Session 2026-12-22

- Q: Are the three services outside the item's table (two for command names, one for path errors) included? → A: yes; they have the same defect, the interface version is opened once and the decision asks for the complete solution (autonomous run: item, *Decisions* and the title)
- Q: What does a new service do with a text that does not fit the caller's space? → A: it refuses and gives an empty text, never a cut one (autonomous run: item, *Approach* 2, and rule)
- Q: Is a conversion-table name stored by an earlier version accepted? → A: yes, in every spelling an earlier version could have stored, also on a computer with another system code page (autonomous run: item, *Expected*)
- Q: Do the services with a Unicode twin already (copy a text, load a text) get another one? → A: no; the reason is recorded and the plug-ins use the twin (autonomous run: item, *Expected*)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Texts of the plug-ins are right in every language (Priority: P1)

A user whose language or names use letters outside the system code page reads sizes, times, counts, menu words
and conversion names in the FTP client, DB Viewer, File Comparator, Registry Editor, Undelete, Batch Renamer and
Code Viewer.

**Why this priority**: it is the damage users see.

**Independent Test**: run the plug-ins with program texts that contain letters outside the code page and compare every shown text.

**Acceptance Scenarios**:

1. **Given** a program language with letters outside the system code page, **When** a plug-in shows a size, a time or a count, **Then** every letter is right.
2. **Given** a system whose digit separator is a special space, **When** DB Viewer shows the size of a file, **Then** the number is right.
3. **Given** a conversion table with an accented name, **When** it is chosen, stored and the program is started again, **Then** the same table is used and marked in the menu.

### User Story 2 - A picked folder or file is the one the user picked (Priority: P1)

**Why this priority**: another folder means files copied to a wrong place.

**Independent Test**: pick a folder with letters outside the code page in the FTP client's settings.

**Acceptance Scenarios**:

1. **Given** a folder in any script, **When** it is picked, **Then** the plug-in works with exactly that folder.
2. **Given** a folder longer than the plug-in can hold, **When** it is picked, **Then** it is refused with a message.

### User Story 3 - Older plug-ins work as before (Priority: P1)

**Why this priority**: third parties cannot rebuild on our schedule.

**Independent Test**: a plug-in built before the change is loaded by the new program and every old service gives the same bytes.

**Acceptance Scenarios**:

1. **Given** a plug-in built for the interface before the change, **When** the new program loads it, **Then** it loads and each old service answers byte for byte as before.

### User Story 4 - A plug-in author knows the encoding of every text (Priority: P2)

**Independent Test**: read the SDK: every service with a text names its encoding; the sample plug-ins use the new services.

**Acceptance Scenarios**:

1. **Given** the SDK, **When** an author looks up a service with a text, **Then** its encoding is stated, and an old service names its replacement.
2. **Given** a change that calls an old service in the program's own plug-ins, **When** the program is built, **Then** the build fails and names the place.

### Edge Cases

- A text or path that exactly fits, and one that is one unit too long.
- A conversion name stored by an earlier version on a system with another code page.
- Program texts missing (no language module loaded).
- A system code page already set to UTF-8.
- A service called from a thread other than the main one.
- A copied selection with zero bytes in it.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every service in the item's table MUST have a Unicode variant added at the end of the interface, or a recorded reason why none is needed.
- **FR-002**: The services for command names and path errors MUST have one too.
- **FR-003**: A new service MUST take the size of the caller's space and refuse a text that does not fit; it never cuts one.
- **FR-004**: The old services MUST keep their place, form and results.
- **FR-005**: A plug-in built for the interface before the change MUST load and get the same results.
- **FR-006**: Shipped plug-ins MUST use the Unicode services and show their texts right for letters outside the code page.
- **FR-007**: Plug-ins that are off and the sample plug-ins MUST be moved too.
- **FR-008**: Names of conversion tables stored by earlier versions MUST still be recognised.
- **FR-009**: The build MUST fail when a plug-in of the program calls an old service that has a replacement.
- **FR-010**: The contract, the interface version, the SDK and the architecture document MUST state the encoding of every old and new service with a text.
- **FR-011**: Lengths of paths MUST be limited as Windows limits them, counted in its units.

### Key Entities

- **Service**: a function the program offers to plug-ins; its encoding, limits, thread and replacement.
- **Conversion-table name**: shown in menus, stored by plug-ins, given back to the program.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 100 % of the services with a text have their encoding stated.
- **SC-002**: 0 calls of a replaced service in the program's plug-ins, shipped or not.
- **SC-003**: A plug-in built before the change gets 100 % identical results from the old services.
- **SC-004**: Every shipped plug-in that was moved has a check with letters outside the code page, and all pass.

## Assumptions

- Assumption (autonomous run): the services that read a file dialog's result through the shared helper of the plug-ins already work in Unicode and stay on it.
- Assumption (autonomous run): plug-ins that are off are changed by reading; those that build are compiled once, none is switched on.
- Assumption (autonomous run): longer paths of plug-in file systems and archives are the item `plug-in-interface-for-long-paths`.

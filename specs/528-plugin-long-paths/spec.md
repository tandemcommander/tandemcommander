# Feature Specification: Plug-in file systems and archives work with paths longer than 259 bytes

**Feature Branch**: `528-plugin-long-paths`
**Created**: 2026-12-22
**Status**: Draft
**Input**: User description: "Backlog item plug-in-interface-for-long-paths (backlog/items/plug-in-interface-for-long-paths/desc.md) - implement exactly what it describes." From backlog item plug-in-interface-for-long-paths.

## Background (measured at ea4a42b4f)

The program shows three kinds of places in a panel: disk folders, archives, and the file systems of plug-ins (FTP and
SFTP servers, the Windows registry, phones, deleted files). Disk folders may be as deep as Windows allows. The other
two end at 259 bytes, about 86 Chinese characters, because the plug-in interface gives and takes their paths in a
space of that size:

- a deep folder of a server cannot be opened, copied to or typed;
- a path typed relative to a deep registry key is refused although the whole path opens (probe 380, rows LONG and CJK);
- walking through registry keys deeper than that shows 3 to 5 error boxes for every step although nothing failed (probe 494, row DEEP: 3, 5, 5, 5, 5, 2 boxes);
- a file of an archive in a folder deeper than 255 bytes is left out of the list;
- the name to select after a change of the path is copied into a space of fixed size and would be cut.

## Clarifications

### Maintainer decisions

- Extend the plug-in interface for long paths by adding functions; existing ones do not change and older plug-ins keep loading (2026-12-20) - binding
- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20) - binding
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the run keeps the same limits anyway, because the maintainer's instructions for the batch of 2026-12-20 set them for every item of the batch

### Session 2026-12-22

- Q: How long may a path of a plug-in be? → A: as long as the longest path of Windows: 32,767 UTF-16 units with the name of the file system; longer is refused, never cut (autonomous run: item, *Decisions*)
- Q: How does the program know that a plug-in takes long paths? → A: the plug-in says so itself through a new function; a plug-in that does not is treated exactly as before, also when it is only rebuilt (autonomous run: item, *Expected*, and conservative)
- Q: May the present functions get a bigger space? → A: no; new functions that name the size of the space stand beside them (autonomous run: item, *Decisions*)
- Q: Do archives opened by an external archiver program get longer inner paths? → A: no; they do not use the plug-in interface, their limit stays (autonomous run: conservative, the item names the plug-in interface)
- Q: Does a deep registry key path get longer than the 511 characters the Registry Editor takes? → A: the panel, the path line and the typed path do as far as the plug-in's own limit; the plug-in's own limit is raised to what Windows allows if this stays inside its panel code, otherwise it is recorded (autonomous run: item, *Decisions* 2, and conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Files of a deep folder in an archive can be used (Priority: P1)

A user opens a ZIP, 7z, TAR, CAB or disc-image file whose files lie in folders deeper than 259 bytes, sees all of
them, enters the folders, views a file and unpacks them.

**Why this priority**: today files are missing from the list, which can go unnoticed when the archive is unpacked and deleted.

**Independent Test**: open an archive with a member 300 and one 1,000 characters deep in each format; every member is listed, viewed and unpacked with the right content.

**Acceptance Scenarios**:

1. **Given** an archive with a file in folders 300 characters deep, **When** it is opened, **Then** the file is in the list and no message about a left-out item appears.
2. **Given** the panel in that folder, **When** the file is viewed or copied to a disk folder, **Then** its content is the right one.
3. **Given** a ZIP or 7z archive, **When** a file is added to or deleted from a folder inside it deeper than 259 bytes, **Then** exactly that file changes.

### User Story 2 - Deep folders of a server open (Priority: P1)

A user of SFTP or FTP enters folders of a server deeper than 259 bytes, types such a path, copies from and to it and
returns to it from the history.

**Why this priority**: the folder is unreachable today.

**Independent Test**: a local test server with a folder path of 600 characters: enter step by step, type the path, download and upload a file, create, rename and delete, go back by history.

**Acceptance Scenarios**:

1. **Given** a server folder 600 characters deep, **When** the user enters it step by step or types it, **Then** its list is shown and the path line has the whole path.
2. **Given** that folder, **When** a file is downloaded, uploaded, renamed, deleted or a folder created, **Then** it happens to exactly that item.

### User Story 3 - Deep registry keys without error boxes (Priority: P1)

**Why this priority**: every step shows several boxes.

**Independent Test**: walk down and up a chain of keys deeper than 259 bytes and count boxes; type a relative path there.

**Acceptance Scenarios**:

1. **Given** keys deeper than 259 bytes, **When** the user walks down and back up, **Then** no box is shown, and the path line and the history hold the whole path.
2. **Given** such a key, **When** a path relative to it is typed, **Then** the key opens.
3. **Given** two values whose names share the first 259 bytes, **When** Find's *Focus* is used on one, **Then** exactly that one is selected.

### User Story 4 - Older plug-ins work as before (Priority: P1)

**Independent Test**: a plug-in built before the change works in the new program with the same limits and refusals.

**Acceptance Scenarios**:

1. **Given** a plug-in built for the interface before the change, **When** the new program loads it, **Then** it loads, and it never gets a path or a name longer than before.
2. **Given** that plug-in, **When** a longer path is asked for, **Then** it is refused with the same message as before.

### Edge Cases

- A path over the new limit is refused with a message; the panel stays where it was.
- A plug-in that takes long paths and one that does not, side by side: a copy between them refuses what one of them cannot take.
- A deep path is stored with the panels, tabs and history when the program ends and is there after the next start; an older version of the program that reads it does not fail.
- A plug-in returns more than it was given space for or an empty path: the program does not use it.
- An archive whose member names a path longer than the limit: that member alone is left out, as today.
- A path of 259, 260 and 261 bytes; a path whose byte 259 is inside a character.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A plug-in MUST be able to declare that its file systems, and separately its archives, take long paths.
- **FR-002**: For a declared plug-in the program MUST give and take paths up to the new limit everywhere a path of the plug-in is shown, kept, typed, copied to, dropped on, or stored.
- **FR-003**: A plug-in that does not declare it MUST get the same calls with the same limits as before, and MUST load unchanged.
- **FR-004**: No path or name MUST ever be cut; one over the limit is refused, and the user is told once.
- **FR-005**: The archive plug-ins of the program (ZIP, 7-Zip, TAR, CAB, disc images) MUST list, view, unpack and, where they can, add and delete members in folders up to the new limit.
- **FR-006**: The SFTP and FTP plug-ins MUST open, list and work in server folders up to the new limit.
- **FR-007**: The Registry Editor MUST show and walk deep keys without an error box, and a typed relative path below them MUST work.
- **FR-008**: The name to select after a change of the path MUST be used whole or not at all.
- **FR-009**: The other shipped file system plug-ins MUST be checked and either take long paths or keep refusing them as before.
- **FR-010**: The interface MUST have a new version, a written contract, and the SDK MUST state the size of every space.
- **FR-011**: A path stored by the new version that an older version cannot read MUST NOT make the older version lose other settings.

### Key Entities

- **Path of a plug-in**: the name of the file system and the part the plug-in understands.
- **Path inside an archive**: folder part and name of a member.
- **Declaration**: the plug-in's statement of the space its paths need.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 100 % of the members of the test archives (300, 1,000 and 5,000 characters deep) are listed and unpacked with the right content.
- **SC-002**: A server folder 600 characters deep opens by steps and by typing; upload, download, rename, delete and create folder work in it.
- **SC-003**: Walking six steps along deep registry keys shows 0 boxes (today 25).
- **SC-004**: A plug-in built before the change answers the same probe with the same results before and after.
- **SC-005**: Every check of the program and every earlier probe of the area gives the results it gave before.

## Assumptions

- Assumption (autonomous run): local disk paths used by the FTP plug-in stay with the item `ftp-local-long-paths`, the target folder of an extraction with `archiver-plug-ins-extract-target-in-maxpath-bytes`.
- Assumption (autonomous run): the CAB format keeps the whole name of a member in at most 255 bytes, so a deeper member cannot exist; SC-001 and story 1 mean ZIP, 7z, TAR and disc images, CAB is checked in its code and by a shallow member.
- Assumption (autonomous run): a server or a device may have a smaller limit of its own; its refusal is shown.
- Assumption (autonomous run): switched-off and sample plug-ins are rebuilt unchanged and keep the old limit; the sample shows how to declare the new one.
- Assumption (autonomous run): a real server and a phone are checks owed to a person; the probes use a local server.

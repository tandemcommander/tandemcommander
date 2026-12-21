# Feature Specification: Drop and paste of files - long names safe, no code-page fallbacks

**Feature Branch**: `516-drop-long-names`
**Created**: 2026-12-21
**Status**: Draft
**Input**: User description: "Backlog item drop-onto-user-menu-bar-command-line-or-viewer-long-names - implement exactly what it describes." From backlog item drop-onto-user-menu-bar-command-line-or-viewer-long-names.

## Background (measured at eb5178e6a)

A scratch program with the branches copied verbatim from HEAD (`%TEMP%\tc516m\measure.cpp`,
recorded in `fix-log.md`) showed:

1. **User menu bar**, a file list with narrow (code-page) names of 400 bytes: the name is copied
   into a 260-byte buffer without a check - the bytes after the buffer were overwritten.
2. **User menu bar**, a wide list with `C:\T\` + 87 Chinese letters (92 UTF-16 units, 266 UTF-8
   bytes): the UTF-8 form does not fit 260 bytes, so the name is converted through the ANSI code
   page - `C:\T\????...`, another name.
3. **Command line**, a wide list with a 300-unit path: ignored (only names under 260 units are
   taken); shorter names whose UTF-8 does not fit fall back to the code page as in 2.
4. **Internal viewer**, a real `DragQueryFileW` on a 300-unit drop into a 260-unit buffer: 259 units
   returned - the cut name is opened as if it were the dropped one; the code-page `DragQueryFile` is
   the fallback.
5. **Paste / drop into a disk folder** (our copy / move routine): a source or map name whose UTF-8
   conversion fails is converted through the code page (wide) or kept as raw code-page bytes
   (narrow) instead of refusing (by reading; reached on low memory or a malformed code-page text).

Found while measuring (same defect class, fixed here - stop-rules rule 11):

6. The user menu bar also copies the dropped file's name into a 260-byte buffer and doubles each
   `$` of the path into a 260-byte buffer, both without a bound.
7. The directory line (the panel's path bar) reads a dropped folder with the same code-page
   fallback, and treats narrow code-page bytes as UTF-8.

## Clarifications

### Maintainer decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): a decision about how a run works is not followed by SKILL.md step 3.0; the same counts apply to this run anyway through the batch instructions of 2026-12-20 (CLAUDE.local.md)

### Session 2026-12-21

- Q: What length does a drop target accept? → A: any path Windows takes - fewer than 32,767 UTF-16 units (the extended-length limit the program supports); the command line additionally keeps the room its own limit leaves (the command-line limit of the system shell, already applied to the field) - a path that does not fit is refused with a message, never cut. (the maintainer's decision, item Decisions)
- Q: Is converting a narrow (code-page) file list to Unicode "a conversion through the code page"? → A: No. A narrow list *is* code-page text by its format; it is decoded from the ANSI code page into UTF-16 (as Windows' own `DragQueryFileW` does). What the item forbids is turning Unicode text *into* the code page (lossy, best-fit) and treating code-page bytes as UTF-8. (autonomous run: item)
- Q: Which refusals show a message? → A: a path that is too long (`The path specified is too long.`, an existing text) when the user drops it on the user menu bar, the command line, the viewer or the directory line; a malformed list (no terminator inside the data, offset outside the data) is not a path the user chose - it is simply not accepted (the drop is refused while dragging, as before). Low memory is refused without a new text, as the copy routine already does. (autonomous run: conservative)
- Q: The copy record: how is a failed map-name conversion told apart from "no map name"? → A: the record keeps a flag that a non-empty input could not be stored; the caller refuses the whole operation when it is set (as for a record that could not be created). (autonomous run: item Notes)
- Q: Are sites 6 and 7 part of this feature? → A: yes - same defect class, severity 5 or less, fixed with tests (stop-rules rule 11). (autonomous run: rule)
- Q: Dropping files onto an *existing* user menu button whose program path is longer than 259 bytes (the button then is the drop target): part of this feature? → A: yes when it is only the fixed 260-byte buffers of the bar (the expanded program name and the remembered drop-target name): they hold the whole name; the expansion already refuses rather than cuts, so no name is ever cut. If the shell's drop-target lookup itself cannot take the long name, the button stays "not a drop target" as today and that limit is recorded. (autonomous run: rule 11, conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Drop a file with a long or non-Latin name onto the user menu bar (Priority: P1)

The user drags a program or document from Explorer (or another program) onto the user menu bar to
create a button. The name may be long (more than 259 characters of path) or in Chinese, Greek, etc.

**Why this priority**: today a narrow list of a long name overwrites memory (crash or worse), and a
non-Latin name becomes another name.

**Independent Test**: the shared reader is tested on built data blocks (narrow / wide / long /
malformed) in `saltests`; the button creation is checked by a person (drag & drop is not driven on
the hidden desktop).

**Acceptance Scenarios**:

1. **Given** a file `C:\T\` + 87 Chinese letters (a 261-byte name), **When** it is dropped on the
   bar, **Then** "The path specified is too long." is shown after the drop and no button is created
   (the user menu stores, loads and runs names and commands of at most 259 bytes - review 1); a file
   whose name and command fit becomes a button with exactly that path.
2. **Given** a path of 300 characters, **When** it is dropped, **Then** it is refused with the same
   message; nothing is cut, no button the user menu could not keep is created.
3. **Given** a narrow list with a 400-byte name, **When** it is dropped, **Then** nothing is written
   past a buffer; the name is decoded from the code page and taken whole (or refused if the file
   does not exist).
4. **Given** a path with many `$` characters, **When** it is dropped, **Then** each `$` is doubled
   in the command without any length limit.

---

### User Story 2 - Drop a file onto the command line (Priority: P1)

The user drags a file onto the command line to insert its path.

**Independent Test**: `saltests` for the reader and the fit check; a person drags the files.

**Acceptance Scenarios**:

1. **Given** a 300-unit path, **When** it is dropped on the command line, **Then** the whole path is
   inserted.
2. **Given** a path with Chinese letters whose UTF-8 is over 259 bytes, **When** dropped, **Then**
   the exact path is inserted (no `?`).
3. **Given** a path that does not fit the room left in the command line, **When** dropped, **Then**
   a message says the path is too long and the line is unchanged (never a cut path).

---

### User Story 3 - Drop a file onto the internal viewer (Priority: P1)

**Acceptance Scenarios**:

1. **Given** a 300-unit path, **When** dropped onto the viewer, **Then** the viewer opens exactly
   that file (not a cut name).
2. **Given** a non-Latin name, **When** dropped, **Then** that file opens; the code-page fallback is
   gone.

---

### User Story 4 - Paste / drop into a disk folder never acts on a code-page name (Priority: P2)

**Acceptance Scenarios**:

1. **Given** a source or map name that cannot be converted (low memory, invalid code-page text),
   **When** files are pasted or dropped into a folder, **Then** the operation is refused as a whole
   and no copy / move starts with a guessed name.
2. **Given** a list without map names, **When** pasted, **Then** it works as before (no map name is
   not an error).

---

### User Story 5 - Drop a folder onto the directory line (Priority: P3)

**Acceptance Scenarios**:

1. **Given** a folder whose UTF-8 does not fit, **When** dropped onto the directory line, **Then**
   the existing "too long" message is shown - never a code-page form of the name.
2. **Given** a narrow list, **When** dropped, **Then** the name is decoded from the code page, not
   taken as UTF-8 bytes.

### Edge Cases

- A data block whose offset to the list lies outside the block, or whose first name has no
  terminator inside the block: not accepted, nothing read past the block.
- More than one file dropped where exactly one is expected (user menu bar, command line, directory
  line): not accepted, as before. The viewer opens the first, as before.
- An empty first name: not accepted.
- A lone surrogate in a wide name: kept (WTF-8, feature 066), never replaced.
- A path of exactly 32,766 units: accepted; 32,767 or more: refused as too long.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: One shared reader MUST read the first path of a file list (wide or narrow) bounded by
  the size of the data block, returning the path whole as UTF-8 on the heap, the number of paths,
  or a reason for refusal (malformed, too long, low memory).
- **FR-002**: The reader MUST decode a narrow list from the ANSI code page into Unicode and MUST NOT
  convert a wide list into the code page.
- **FR-003**: Length limits MUST be counted in UTF-16 units and MUST be the Windows limit (fewer than
  32,767 units), never UTF-8 bytes (maintainer decision).
- **FR-004**: The user menu bar MUST create a button with the whole dropped path, with the name part
  and the `$` doubling held without a fixed buffer, or refuse with a message a path of Windows' limit
  or one whose name or `$`-doubled command does not fit the user menu's own limit (259 bytes: its
  configuration stores, loads and runs that much - lifting it is item `259-byte-limits-kept`).
- **FR-004a**: Dropping onto an existing user menu button MUST NOT depend on 260-byte buffers for the
  button's expanded program name; a name that cannot be used is refused, never cut.
- **FR-005**: The command line MUST insert the whole dropped path when it fits the room the line's
  limit leaves, or refuse with a message; it MUST NOT cut it.
- **FR-006**: The internal viewer MUST open the whole dropped path (first file) or refuse a too-long
  one with a message; no code-page fallback.
- **FR-007**: The copy record of paste / drop into a folder MUST store no name rather than a
  code-page or raw-byte name; a non-empty input that could not be stored MUST make the caller refuse
  the whole operation; a missing map name stays "no map name".
- **FR-008**: The directory line MUST use the same reader: no code-page fallback, narrow decoded.
- **FR-009**: The pure parts (bounded parsing, length rule, narrow decoding, conversion) MUST have
  `saltests` checks, including negative controls (malformed blocks, the limit boundary).

### Key Entities

- **File list block**: a header with the offset of the list and whether names are wide, followed by
  NUL-separated names ending with an empty name; its size is the size of the memory block.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The four measurements of the background, repeated with the new reader, give: no write
  past a buffer, the exact Chinese name, the whole 300-unit path, the whole 300-unit path.
- **SC-002**: No code path of the five drop / paste targets converts Unicode into the code page or
  stores code-page bytes as UTF-8 (checked by reading and by `check_encoding.py`).
- **SC-003**: `saltests` passes with new checks for the reader, including the 32,766 / 32,767 unit
  boundary and malformed blocks.
- **SC-004**: The build and the encoding guard pass.

## Assumptions

- Assumption (autonomous run): drag & drop and the clipboard cannot be driven on the hidden desktop
  (no mouse; the clipboard is shared with the maintainer - feature 102's probe records the same);
  the GUI behaviour is owed to a person as lines of the release checklist.
- Assumption (autonomous run): a path inside a plug-in file system dragged onto the command line
  keeps the plug-in interface's limit (`MAX_PATH` after the file-system name - the limit at that
  place); a path inside an archive dragged there is taken whole up to Windows' limit, counted in
  UTF-16 units (analyze F1).
- Assumption (autonomous run): the user menu itself keeps names and commands of at most 259 UTF-8
  bytes (registry load, the configuration page's check of feature 251, execution); a drop onto the
  bar is refused aloud beyond that instead of creating a button the user menu cannot show, run or
  keep (review 1 of 516; deviation from "lengths follow Windows" for this one target, recorded on the
  umbrella item `259-byte-limits-kept`, which lifts that limit).
- Assumption (autonomous run): no new UI text is needed - the existing "The path specified is too
  long." is used.

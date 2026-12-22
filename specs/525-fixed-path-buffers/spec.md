# Feature Specification: Fixed path buffers in the core replaced by a path type on the heap

**Feature Branch**: `525-fixed-path-buffers`
**Created**: 2026-12-22
**Status**: Draft
**Input**: User description: "Backlog item fixed-path-buffers-in-the-core-replaced-by-a-path-type (backlog/items/fixed-path-buffers-in-the-core-replaced-by-a-path-type/desc.md) - implement exactly what it describes." From backlog item fixed-path-buffers-in-the-core-replaced-by-a-path-type.

## Background (measured at c206c9616)

- 829 source lines of the core declare a character array sized by the classic 260-character limit, 119 of
  them by the 98,302-byte long-path size (about 100 of these on the stack).
- A user's path that flows through a small one is limited to 259 bytes, or may be cut; a large one on the
  stack of a function that calls itself or is called deeply can end the program ("stack overflow").
- Nothing stops the next change from adding another one.
- The path conversion used by every file operation refuses a relative path that expands to 520 or more units.

## Clarifications

### Maintainer decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20) - binding
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the run keeps the same limits anyway, because the maintainer's instructions for the batch of 2026-12-20 set them for every item of the batch

### Session 2026-12-22

- Q: What is "the core"? → A: `src/*.cpp|*.h` and `src/common/*.cpp|*.h`, without the vendored `dep/` and the shared WebView2 host; plug-ins are outside the item (autonomous run: item, title and Evidence)
- Q: Which buffers stay fixed? → A: those no user's path flows through (a single name of at most 255 units, a drive root, a volume label, a registry key, a message), and those whose size is a contract the core cannot change alone (plug-in interface, a Windows structure, shared memory with an older copy or the shell extension); the list gives the reason for each (autonomous run: conservative)
- Q: What does a function do when memory for a path is low? → A: it ends as it ends for its other errors (its failure value, or the low-memory message where it reports to the user); it never works on with an empty or cut path (autonomous run: item, Expected)
- Q: Is a stack buffer of the long-path size allowed in a function that does not recurse? → A: no: message loops and plug-in calls make "does not recurse" unprovable, so none stays on the stack of the core (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Long and foreign-language paths work on every main route (Priority: P1)

A user works in a folder deeper than 259 bytes (long, Cyrillic or Chinese names): changes the path, copies,
moves, deletes, views, edits. No step cuts the path, refuses it by bytes or acts on another item.

**Why this priority**: a cut path names another file; a refusal by bytes is a limit Windows does not have.

**Independent Test**: the operations on a fixture of 259 / 260 / 300 / 1,000 units in ASCII and CJK.

**Acceptance Scenarios**:

1. **Given** a folder of 300 CJK letters, **When** the user walks into it and up again, copies, moves, renames,
   deletes, views and edits a file there, **Then** each operation acts on exactly that file.
2. **Given** a relative path that expands to 520 or more units, **When** the program resolves it, **Then** the
   result is the whole path.
3. **Given** the same operations on short paths, **When** they run, **Then** nothing changed.

### User Story 2 - The program does not run out of stack on nested operations (Priority: P1)

**Why this priority**: a stack overflow ends the program without saving anything.

**Independent Test**: the stack frame of every function of the built core is measured.

**Acceptance Scenarios**:

1. **Given** the built program, **When** the frames are measured, **Then** no function of the core holds a
   98 KB path buffer on the stack.

### User Story 3 - The number of fixed path buffers can only fall (Priority: P1)

A developer adds a fixed path buffer; the build stops, names the line and says what to use.

**Why this priority**: without it the count grows again.

**Independent Test**: add one buffer - the check fails; remove one from the source - the check asks for the
list to be shortened.

**Acceptance Scenarios**:

1. **Given** an unlisted fixed buffer in the core, **When** the build runs, **Then** it fails naming file and line.
2. **Given** a listed buffer that no longer exists, **When** the build runs, **Then** it fails until the entry is removed.

### Edge Cases

- Low memory when a path buffer is allocated: the operation fails as for its other errors.
- `sizeof` of a converted buffer (would be a pointer's size) and an uninitialised member after conversion.
- Structures copied byte by byte, zeroed, or shared between processes: they stay fixed or are converted whole.
- Buffers kept static because the crash report uses them: they stay static (no allocation while crashing).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A list in the repository MUST name every fixed path-sized buffer of the core and say whether a
  user's path flows through it and, for each kept one, why it stays.
- **FR-002**: Every local buffer through which a user's path flows MUST be held by a path type on the heap, or be
  listed with the contract or measured limit that keeps it.
- **FR-003**: A failed allocation of such a buffer MUST be handled as an error of the operation.
- **FR-004**: No function of the core MUST hold a buffer of the long-path size on the stack.
- **FR-005**: Every build MUST fail when a fixed path buffer is added, or when the list names one that is gone.
- **FR-006**: No path MUST be cut on a converted route; a length limit that remains MUST be Windows' own, counted
  in UTF-16 units.
- **FR-007**: A relative path MUST be resolved whole, up to the longest path Windows opens.
- **FR-008**: The folder picker of the core MUST return a picked folder of any length its Windows dialog returns,
  where the caller can hold it.

### Key Entities

- **Buffer list entry**: file, buffer name, size, count, class (carries a user's path or not), reason.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 100 % of the fixed path-sized buffers of the core are in the list, each with a class and a reason.
- **SC-002**: 0 stack buffers of the long-path size in the core (about 100 before).
- **SC-003**: The count of fixed path buffers is lower than before and the build fails at +1.
- **SC-004**: Browse, copy, move, delete, rename, view and edit pass on paths of 259 to 1,000 units, ASCII and CJK.

## Assumptions

- Assumption (autonomous run): the plug-in interface and the data shared with the shell extension or an older running
  copy keep their sizes; relaxing them belongs to `plug-in-interface-for-long-paths` and related items.
- Assumption (autonomous run): limits already moved to Windows' rule by feature 524 are not opened again.

# Feature Specification: Path limits counted as Windows counts them - the limits kept by 097 and 101 opened

**Feature Branch**: `524-byte-limits-kept`
**Created**: 2026-12-22
**Status**: Draft
**Input**: User description: "Backlog item 259-byte-limits-kept (backlog/items/259-byte-limits-kept/desc.md) - implement exactly what it describes." From backlog item 259-byte-limits-kept.

## Background (measured at 66a4223ab, by reading)

Every place the item names still limits a path in UTF-8 **bytes** (259 or 519), not in the UTF-16 units
Windows counts, or at a limit Windows does not have for a long-path-aware program:

1. **External archivers** (7-Zip `7z.exe`, RAR `Rar.exe` - the only two left since feature 084): an
   archive name of 260 or more bytes is refused before the archiver runs (`SalArchiveNameFitsHandler`
   with `SAL_ARCHIVE_HANDLER_EXTERNAL`); the working folder, the temporary folder and the list-file
   names are held in buffers of 260 bytes.
2. **`-L`, `-R`, `-A`** (start-up panel paths): fields of 520 bytes, also in the memory shared between
   running copies of the program; a value of 520 or more bytes is refused.
3. **Hot paths**: assigning one refuses 520 or more bytes; using one expands it into 520 bytes; the
   configuration page, the registry load, the jump list and the settings import hold 1,040 bytes.
4. **Compare Directories** (with subfolders or by content): the folder reader, the recursion and the
   by-content comparison hold paths in 260 or 520 bytes; one path that does not fit ends the whole
   comparison with "name too long" (about 87 CJK letters suffice).
5. **Archive Update, *Copy Selected To...***: refuses an edited member whose source or target has more
   than 259 UTF-16 units (the shell copy it uses cannot take more).
6. **User Menu**: a group command (`$(ListOfSelectedNames)`, `$(ListOfSelectedFullNames)`) is refused
   when the first selected item's folder or name has 260 or more bytes; the initial folder, the item's
   folder and its variables are held in 260 bytes.
7. **Rescue path** ("If the path is inaccessible, go to Documents"): a Documents folder of 260 or more
   bytes is refused and the panel goes to the Windows drive root; the configured path and the settings
   field hold 260 bytes.
8. **Archivers auto-configuration folder list**: F2 on a folder hands the in-place edit at most 258
   bytes of it, cut by bytes; Enter then stores the cut path.

The GUI reproductions are the feature's before-probe (run on a build of `main`).

## Clarifications

### Maintainer decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20) - binding
- The limits kept by features 097 and 101 are open again (2026-12-20) - binding
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the run keeps the same ten-attempt / ten-review limits anyway, because the maintainer's instructions for the batch of 2026-12-20 set them for every item of the batch

### Session 2026-12-22

- Q: Which limit applies to a path the program itself works with (panels, Compare Directories, hot paths, `-L/-R/-A`, a copy)? → A: the long-path limit of Windows, 32,767 UTF-16 units with the terminator, counted by the one length rule of feature 518 (`SalPathFitsU8`); no second length function (autonomous run: item, Approach 1)
- Q: Which limit applies to a place where Windows itself or an external program has the short limit? → A: 259 UTF-16 units, measured on this machine before it is applied; a program that is measured to take long paths gets no limit beyond Windows' own (autonomous run: item, Approach 3)
- Q: What does an older running copy get when a newer one hands it a path it cannot hold? → A: nothing - the newer copy refuses the hand-over with a message ("too long path") and the older copy's panels stay as they are; a path the older copy can hold is handed over as before (autonomous run: item, Expected)
- Q: An external archiver that cannot be measured on this machine (RAR is not installed) - which limit? → A: the conservative one: 259 UTF-16 units (Windows' classic limit), counted in units instead of bytes; recorded as a deviation with an Inbox item for a person to measure it (autonomous run: conservative)
- Q: *Copy Selected To...* onto an existing file outside the shell copy - overwrite silently? → A: never; the user is asked before an existing file is replaced, as the shell copy asks today (autonomous run: rule, CLAUDE.md "Never lose the user's data")
- Q: What does a plug-in get for `SALCFG_IFPATHISINACCESSIBLEGOTO` when the Documents path does not fit its buffer? → A: what it gets today (the plug-in interface stays as it is, append-only): the value fits the plug-in's buffer or the plug-in is refused as before; the core itself uses the whole path (autonomous run: item, Expected)
- Q: Compare Directories meets one item it cannot read - stop the comparison? → A: the user is asked whether to skip that item; Skip compares the rest, Cancel ends the comparison as now (autonomous run: item, Expected)
- Q: Are the User Menu item's arguments, initial folder and icon file (left byte-limited by feature 516, item Log of 2026-12-21) part of this feature? → A: yes: arguments are limited by the command line Windows takes (32,767 UTF-16 units), not 32,772 bytes; the initial folder by the limit Windows has for a program's current folder (measured); the icon file by the limit of the call that reads the icon (measured) (autonomous run: item, Log)
- Q: Which length does the shared in-place list edit (archivers auto-configuration folders, and the other lists using the same control) hold? → A: up to the edit's own limit of 259 UTF-16 units of any characters (a folder of 259 CJK letters, 777 bytes, fits); an owner that stores less keeps refusing what it cannot store, never cutting (autonomous run: conservative - one control shared by several dialogs, the edit's limit unchanged)
- Q: The `-c` option (configuration file) cuts its path at 259 bytes today - fix it here? → A: yes, as a finding on the way (severity 3): a path that does not fit is refused, never cut; its length counted in UTF-16 units (autonomous run: rule, CLAUDE.md "A path or name is never cut")

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Compare Directories over deep and foreign-language folders (Priority: P1)

A user compares two folder trees with subfolders or by content; some files lie deeper than 259 bytes of
UTF-8 (Chinese, Cyrillic or long English names). The comparison runs to the end and marks the
differing files; nothing is refused as "name too long" while the panels can open the paths.

**Why this priority**: the comparison stops whole today at one deep item; the panels and copying work
there, so the user has no way around it.

**Independent Test**: two fixture trees with a file 300+ units deep (CJK, Cyrillic, ASCII, emoji
names), one differing file in the depth; Compare Directories with subfolders and by content marks
exactly the differing file.

**Acceptance Scenarios**:

1. **Given** two trees whose deepest files have paths of 259 and 300 UTF-16 units of CJK letters,
   **When** the user compares with subfolders and by content, **Then** the comparison completes and
   marks only the files that differ.
2. **Given** the same trees with 600-unit paths, **When** the user compares, **Then** it completes.
3. **Given** one item that cannot be read (access denied), **When** the comparison reaches it,
   **Then** the user can skip it and the rest is compared.

---

### User Story 2 - Start-up paths and the hand-over to a running copy (Priority: P1)

A user starts the program with `-L`, `-R` or `-A` and a path longer than 519 bytes (a deep folder,
Chinese names), also when another copy already runs and takes the paths over (one instance mode).

**Why this priority**: scripts and shortcuts open deep folders; the refusal is at the program's door.

**Independent Test**: start with `-L <600-unit CJK folder>`; then, with a copy running and "only one
instance" on, start a second time with another long path: the running copy's panel shows it.

**Acceptance Scenarios**:

1. **Given** no running copy, **When** started with `-L` / `-R` / `-A` and a path of up to the Windows
   limit, **Then** the panel opens that folder.
2. **Given** a running copy of this version and one-instance mode, **When** a second start passes a
   long path, **Then** the running copy's panel opens it whole.
3. **Given** a running copy of an older version, **When** a newer start passes a path the older copy
   cannot hold, **Then** the newer start refuses with a message and the older copy is not changed;
   a short path is still handed over.
4. **Given** a running copy of this version created after an older copy created the shared memory,
   **When** a long path is handed over, **Then** it arrives whole or is refused with a message - never cut.

---

### User Story 3 - Hot paths of any length (Priority: P2)

A user assigns a deep folder as a hot path (Ctrl+Shift+digit, the configuration page) and later jumps
to it (Ctrl+digit, the hot path bar, the jump list, the drive menu).

**Independent Test**: assign a 600-unit CJK folder to hot path 1, restart, jump to it.

**Acceptance Scenarios**:

1. **Given** a panel in a folder of 259 CJK letters or 2,000 units, **When** the user assigns it as a
   hot path and jumps to it after a restart, **Then** the panel opens the folder.
2. **Given** a hot path whose expansion exceeds the Windows limit, **When** used, **Then** it is
   refused with a message, never cut.

---

### User Story 4 - External archivers get what they can take (Priority: P2)

A user lists, unpacks or packs an archive with an external archiver (7-Zip's console program) where
the archive or the target lies in a folder longer than 259 bytes.

**Independent Test**: an archive in a folder of 200 CJK letters handled through `7z.exe`.

**Acceptance Scenarios**:

1. **Given** an archiver measured to take long paths, **When** the archive's path has more than 259
   bytes or units, **Then** the operation runs; the only limit is the one the archiver or Windows has
   (command line length, working folder).
2. **Given** an archiver limited to 259 units, **When** the path has 259 CJK letters, **Then** it runs;
   with 260 units it is refused with a message.

---

### User Story 5 - User Menu group commands and folders (Priority: P2)

A user runs a User Menu item using `$(ListOfSelectedFullNames)` over a selection whose first item has
a long name or lies in a deep folder.

**Acceptance Scenarios**:

1. **Given** a selection whose first item's folder + name has 300 units, **When** a group command
   runs, **Then** it runs with the lists whole.
2. **Given** a command that runs in a folder longer than the limit Windows has for a program's current
   folder, **When** it runs, **Then** "too long name" as today (measured limit), never cut.
3. **Given** an item variable (`$(FullName)`) of a long item, **When** the command line can hold it,
   **Then** it is expanded whole.

---

### User Story 6 - Copy Selected To keeps a deep edited member (Priority: P3)

Leaving an archive with an edited deep member, the user chooses *Copy Selected To...*; the target
(folder + the member's inner folders + its name) is longer than 259 units.

**Acceptance Scenarios**:

1. **Given** a target of 400 units, **When** the user copies, **Then** the file is copied there, inner
   folders created.
2. **Given** an existing file at the target, **When** the user copies, **Then** the user is asked
   before it is replaced; No keeps the existing file.
3. **Given** a target the file system cannot take, **When** the user copies, **Then** a message, the
   edit stays in its temporary copy.

---

### User Story 7 - Rescue path to a long Documents folder (Priority: P3)

A user whose Documents folder needs more than 259 bytes of UTF-8 (fewer than 260 units) has the rescue
path "go to Documents".

**Acceptance Scenarios**:

1. **Given** such a Documents folder, **When** the panel's path becomes inaccessible, **Then** the
   panel opens Documents, not the drive root.
2. **Given** the settings page, **When** it opens, **Then** the field shows the whole Documents path;
   a typed path of any length Windows takes is stored whole.

---

### User Story 8 - Archiver auto-configuration folders are never stored cut (Priority: P3)

**Acceptance Scenarios**:

1. **Given** a folder of 259 bytes (CJK letters) in the list, **When** the user presses F2 and Enter,
   **Then** the stored path is unchanged.
2. **Given** a folder of 259 CJK letters (777 bytes), **When** the user adds it, F2, Enter, **Then** it
   is stored and shown whole.

### Edge Cases

- An emoji counts two units; a decomposed accent one more unit: limits at 259/260 units hold with
  English, accented, CJK names and an emoji.
- A path exactly at a limit is accepted, one unit more is refused with a message.
- A plug-in built for an interface older than 107 keeps its 259-byte limit (its own buffers).
- An older copy of the program that created the shared memory: the newer copy still runs and hands
  over paths it can.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every limit this feature changes MUST be counted in UTF-16 units with the length rule of
  feature 518 (`SalPathFitsU8`); no second length function.
- **FR-002**: Buffers MUST be enlarged (or made heap strings) before a check is relaxed; no check may
  admit text that a buffer behind it cannot hold.
- **FR-003**: A path over the limit of its place MUST be refused with a message; it is never cut.
- **FR-004**: Compare Directories (subfolders, by content) MUST handle any path the program can open
  (Windows' long-path limit); an unreadable item MUST offer Skip / Cancel instead of ending the
  comparison unasked.
- **FR-005**: `-L`, `-R`, `-A` MUST accept paths up to the Windows long-path limit, at start-up and in
  the hand-over to a running copy of this version; an older running copy MUST get only paths it can
  hold, a longer one is refused with a message by the starting copy; the shared memory layout only
  grows at its end and works with a block created by an older copy.
- **FR-006**: Hot paths MUST be assigned, stored, loaded, shown, imported, put on the jump list and
  used up to the Windows long-path limit of their expansion.
- **FR-007**: External archivers MUST be limited only by what each is measured to take: no byte limit;
  an archiver measured to take long paths has no own limit; one limited (or not measurable) keeps 259
  UTF-16 units. The working folder follows the limit Windows has for a program's current folder.
- **FR-008**: User Menu group commands MUST run when the lists hold the names whole and the folder
  the command runs in fits the measured limit; item variables, the initial folder and the item's
  folder MUST be held whole up to their limits.
- **FR-009**: *Copy Selected To...* MUST copy to a target of any length the file system takes, asking
  before replacing an existing file, refusing with a message only what the file system cannot take.
- **FR-010**: The rescue path MUST use the whole Documents path and a configured path of any length
  Windows takes; the settings page shows it whole; `SALCFG_IFPATHISINACCESSIBLEGOTO` for plug-ins stays
  as the interface defines it.
- **FR-011**: The archiver auto-configuration folder list MUST hand the in-place edit the whole path
  and never store a cut one; a folder of 259 CJK letters is stored whole.
- **FR-011a**: The shared in-place list edit MUST hold 259 UTF-16 units of any characters for every owner;
  an owner never stores a cut text.
- **FR-011b**: User Menu arguments MUST be limited by the Windows command line (32,767 UTF-16 units),
  the initial folder and the icon file by the limits Windows has at those places (measured).
- **FR-011c**: A `-c` configuration path that does not fit MUST be refused, never cut.
- **FR-012**: The only byte limit left is the buffer of a plug-in built for an interface older than 107 - and, as plug-in interface work outside this feature (review 3), the extraction target folder handed to an archiver plug-in: the interface widened only the archive name (097), never `targetDir` (Inbox `archiver-plug-ins-extract-target-in-maxpath-bytes`). A plug-in packer built for 107 or later takes a long archive name in Pack.
- **FR-013**: Pure length decisions MUST live in headers under `src/common/` with `saltests` checks.

### Key Entities

- **Command-line paths of a start**: left, right, active panel path; handed to a running copy.
- **Hot path**: an escaped path with variables, stored in the configuration.
- **Rescue path**: a configured folder or "Documents".

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Each of the eight places works with a path of 259 CJK letters wherever it works with 259
  English letters (probe rows at 259 and 260 units with English, accented, CJK and emoji names).
- **SC-002**: Compare Directories completes over trees with 300- and 600-unit paths (before: refused).
- **SC-003**: `-L` with a 600-unit path opens the folder, alone and handed to a running copy.
- **SC-004**: No path is cut anywhere the feature touches (negative controls in the probe).
- **SC-005**: `saltests` passes with new checks for every new length rule.

## Assumptions

- Assumption (autonomous run): RAR's console program is not installed on the machine; its limit stays
  the conservative 259 UTF-16 units (counted in units now) until a person measures it - an Inbox item.
- Assumption (autonomous run): the limit for a process's current folder and for the archivers is
  measured on this machine (Windows 11 26300, LongPathsEnabled as set) and recorded in the fix-log.
- Assumption (autonomous run): plug-in file-system paths and folder paths inside archives are out of
  scope (`plug-in-interface-for-long-paths`); the hundreds of other fixed buffers of the core are out of
  scope (`fixed-path-buffers-in-the-core-replaced-by-a-path-type`) unless a path of this item flows
  through them.
- Assumption (autonomous run): the configuration's registry values keep their names and types; only the
  length of the text they may hold grows (not a layout change).

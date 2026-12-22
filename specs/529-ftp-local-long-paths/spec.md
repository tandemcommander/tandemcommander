# Feature Specification: FTP and Renamer work with long local paths and names

**Feature Branch**: `529-ftp-local-long-paths`
**Created**: 2026-12-22
**Status**: Draft
**Input**: User description: "Backlog item ftp-local-long-paths (backlog/items/ftp-local-long-paths/desc.md) - implement exactly what it describes." From backlog item ftp-local-long-paths.

## Background (measured at 9234eae93)

Disk folders may be as deep as Windows allows (32,767 UTF-16 units with the long-path form), and a file name may have
255 UTF-16 units (a Chinese letter is one unit but three bytes). Two plug-ins still stop at 259 bytes:

- **FTP client** - its local side (the folder a download goes into, the folder an upload comes from, files it moves
  away after an upload, the target file it writes) keeps local paths in a space of 259 bytes. A download into a local
  folder of 300 characters, an upload from it and a move from it fail for every file; a file name of 170 Chinese
  letters (514 bytes) cannot be downloaded or uploaded at all. Measured with the new probe `ftp529_probe.ps1` (a local
  test server, passive mode): rows A300, C900, A3000 - 0 of 3 files downloaded, 0 of 3 uploaded, nothing moved
  (5 PASS / 16 FAIL; the passes are "no listening socket" and the refusal of a path over the Windows limit).
- **Batch Rename (Renamer)** - a new name is built into 259 bytes: renaming a file of 90 Chinese letters to another
  name of that length is refused ("Expanded string is too large"); an item found through *Include subdirectories* is
  refused at 260 bytes while a selected one is accepted; the *New name* and *Search for* fields hold 519 bytes and
  *Replace with* 259 bytes of a typed pattern; Batch Rename refuses to start in a panel folder longer than 259 bytes.
  An earlier run (feature 282, branch `282-renamer-long-new-name`, not merged) built long names but its review found
  two defects that block it: a regular expression over a long name overflows the stack and the program dies, and
  manual mode reads a long line wrapped on the screen as two lines and renames to a cut name.

## Clarifications

### Maintainer decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the run keeps the same limits anyway, because the maintainer's instructions for the batch of 2026-12-20 set them for every item of the batch

### Session 2026-12-22

- Q: How long may a local path of the FTP client be? → A: as long as Windows takes it in the long-path form: the whole path, with the prefix Windows adds, at most 32,766 UTF-16 units, each name at most 255 units; longer is refused, never cut (the maintainer's decision, item Decisions)
- Q: How long may a new name built by the Renamer be? → A: the same rule: the whole new path at most what Windows takes in the long-path form, each name at most 255 units (the maintainer's decision, item Decisions)
- Q: How long may a pattern typed into *New name*, *Search for* and *Replace with* be? → A: as long as the longest path Windows takes (32,767 UTF-16 units) - a pattern in relative-path mode can name a whole path; longer is refused as today (autonomous run: item *Expected* "as long as the longest name it can produce needs", Decisions)
- Q: How is a pattern or history entry stored that an older version cannot read? → A: a value longer than the old limit is written under a registry name of its own and only there; a value that fits the old limit keeps the old name (autonomous run: rule, CLAUDE.md standing rule of 525)
- Q: Is Batch Rename in a panel folder longer than 259 bytes part of this feature? → A: yes - the panel folder is the base of every new name, and the maintainer's decision says the limit Windows has applies (autonomous run: item Decisions)
- Q: Is F3 (View) of a server file whose copy in the disk cache would be longer than 259 bytes part of this feature? → A: no - the program's disk cache refuses it for every plug-in on purpose (feature 260: plug-ins may copy that path into 260 bytes); changing that changes what the plug-in interface promises, which is the maintainer's; recorded as an Inbox item (autonomous run: conservative, stop-rules §1 *Plug-in interface*)
- Q: What does the automatic rename of the FTP client do when a name does not fit the local path? → A: it keeps its deliberate shortening, now counted in UTF-16 units against the Windows limit, at a whole letter (autonomous run: item *Approach*)
- Q: How deep may *Include subdirectories* walk below the selected folders? → A: as deep as Windows paths go; the walk is a loop, not a recursion, so depth never ends the program (282 had a guard of 1,024 levels) (autonomous run: rule, CLAUDE.md standing rule of 528, and item Decisions)
- Q: What does the user see when a regular expression cannot finish over a long name? → A: the item's existing error box (Skip / Skip all / Cancel) with the expression's own error text for a stack overflow; nothing is renamed for that item (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Download into a deep local folder (Priority: P1)

A user copies files and folders from an FTP server into a local folder whose path is longer than 259 bytes, including
files whose names are long (up to 255 units).

**Why this priority**: today every file of such a download fails.

**Independent Test**: probe rows `<row> DOWN` - a server folder with a file, a subfolder with a file and a file of a
170-letter Chinese name, copied into local folders of 300 ASCII, 900 Chinese and 3,000 ASCII characters.

**Acceptance Scenarios**:

1. **Given** a local folder of 300 characters, **When** the user copies a server folder's files into it, **Then** every file is there with its content and the subfolder is created.
2. **Given** a file whose name has 170 Chinese letters, **When** it is downloaded, **Then** it is stored under its whole name.
3. **Given** a target folder so deep that the file's full path would exceed what Windows takes, **When** it is downloaded, **Then** it is refused with a message and no file is created anywhere, under no other name.
4. **Given** a file that already exists in the deep folder, **When** the download uses automatic rename, **Then** the new name is the old one with a number, whole letters only.

---

### User Story 2 - Upload and move from a deep local folder (Priority: P1)

A user copies or moves files and folders from a local folder longer than 259 bytes to an FTP server.

**Why this priority**: today every file of such an upload fails; a move leaves everything in place.

**Independent Test**: probe rows `<row> UP` and `<row> MOVEUP`.

**Acceptance Scenarios**:

1. **Given** a local folder of 900 Chinese letters holding files and a subfolder, **When** they are uploaded, **Then** the server has all of them with their content.
2. **Given** the same, **When** they are moved, **Then** the server has them and the local files and folders are deleted only after their upload succeeded.

---

### User Story 3 - Batch Rename builds long names (Priority: P1)

A user renames files whose names or new names are longer than 259 bytes, selected or found through
*Include subdirectories*, in file-name, relative-path and manual mode, and undoes it.

**Why this priority**: a long item cannot be renamed to another long name today; only Undo restores it.

**Independent Test**: the Renamer probe `ren529_probe.ps1` (rows of 282 and new rows).

**Acceptance Scenarios**:

1. **Given** a file of 90 Chinese letters, **When** it is renamed to a name of 91 letters and then Undo is used, **Then** both steps succeed.
2. **Given** *Include subdirectories* and a file of 90 Chinese letters in a subfolder, **When** the list is loaded, **Then** it is listed and renamed like a selected one.
3. **Given** a new name longer than Windows takes, **When** the rename runs, **Then** it is refused before anything is created on disk.
4. **Given** a regular expression whose matching recurses deeply over a long name, **When** the preview or the rename runs, **Then** the program does not end; the item is refused with an error.
5. **Given** manual mode and a line longer than the edit control shows on one line, **When** the rename runs, **Then** the line is read whole as one name, never as two cut ones.

---

### User Story 4 - Long patterns and a deep panel folder (Priority: P2)

A user types a literal new name of 200 Chinese letters, a *Replace with* text of 150 Chinese letters, or starts Batch
Rename in a folder of 100 Chinese letters.

**Why this priority**: refused today by the fields themselves and by the start of Batch Rename.

**Independent Test**: probe rows `pat-long`, `pat-replace`, `root-deep`.

**Acceptance Scenarios**:

1. **Given** a New name of 200 Chinese letters, **When** OK is pressed, **Then** the file gets that name and the pattern is kept in the history.
2. **Given** a pattern longer than the old limit was stored, **When** the program starts again, **Then** the pattern is there; an older version that reads the settings keeps working with its own value.
3. **Given** a panel folder of 100 Chinese letters, **When** Batch Rename is started there, **Then** it opens and renames.

### Edge Cases

- A path exactly at the Windows limit is accepted; one unit more is refused; letters outside the basic plane count two units.
- A name of 256 units is refused by the file system's rule, never cut.
- Low memory while a long path is built: the item fails with "low memory", nothing is created or deleted.
- A folder link (junction) in an upload-move: its contents are not uploaded and deleted (099) - unchanged.
- A cancelled download in a deep folder: the empty file it created is deleted (the file to close holds its whole name).
- Older settings that hold a pattern of the old length: read as before.
- A folder tree thousands of levels deep under *Include subdirectories*: listed or refused, the program does not end.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The FTP client MUST download into, upload from and move from local folders whose full paths are as long as Windows takes (FR-002), with file and folder names of up to 255 UTF-16 units.
- **FR-002**: Every local path of the FTP client MUST be measured in UTF-16 units against the Windows limit of the long-path form; a longer one MUST be refused with a message before anything is created, and never cut.
- **FR-003**: The FTP client's automatic rename MUST keep shortening a name that does not fit, counted in UTF-16 units, at whole letters, and never to nothing.
- **FR-004**: Every local file the FTP client opens, creates, deletes, lists or changes MUST be the one named by the whole path (no file under another name).
- **FR-005**: The FTP client's error dialogs MUST show the whole local path and name of the item.
- **FR-006**: Batch Rename MUST build new names of any length Windows takes, in every mode and for items selected or found in subfolders alike, and refuse a longer one before anything changes on disk.
- **FR-007**: A regular expression that cannot finish over a long name MUST fail that item with an error; the program MUST NOT end.
- **FR-008**: Manual mode MUST read the names line by line as the user typed them (a line break is a line), never by the lines shown on the screen.
- **FR-009**: *New name*, *Search for* and *Replace with* MUST take patterns of up to 32,767 UTF-16 units, store them and keep them in their histories; a longer one is refused as today.
- **FR-010**: A stored pattern or history entry longer than the old limit MUST be written under a registry name of its own, so that an older version never reads a cut or failed value in place of its own.
- **FR-011**: Batch Rename MUST start in a panel folder as long as Windows takes.
- **FR-012**: *Include subdirectories* MUST list folders as deep as Windows paths go without ending the program; an item deeper than the Windows limit is refused with the existing message.

### Key Entities

- **Local path of an FTP item**: the folder on the disk and the name of the file or folder a download writes or an upload reads.
- **New name**: the name (or relative path) Batch Rename builds for an item from the pattern.
- **Pattern**: the text of *New name*, *Search for* and *Replace with*, with its history.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In local folders of 300, 900 (Chinese) and 3,000 characters, 3 of 3 files are downloaded, 3 of 3 uploaded and 2 of 2 moved with the right content (today 0).
- **SC-002**: A target path of 32,701 units is downloaded; one of 32,851 units is refused and no file appears anywhere.
- **SC-003**: Every row of the Renamer probe passes; no row ends the program.
- **SC-004**: Every earlier probe of the area (215, 282's rows, the Renamer probes 199-254) gives its earlier results.

## Assumptions

- Assumption (autonomous run): the FTP client is driven in passive mode against a local test server; a real server is a check owed to a person.
- Assumption (autonomous run): View (F3) of a server file whose cache copy would be longer than 259 bytes stays refused by the disk cache (see Clarifications); an Inbox item records it.
- Assumption (autonomous run): the external editor settings of the Renamer (command, arguments, initial folder) are not paths of renamed items and keep their limit.

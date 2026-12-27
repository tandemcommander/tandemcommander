# Feature Specification: Unpacked files get the mark while the window answers

**Feature Branch**: `557-mark-without-freeze`
**Created**: 2026-12-27
**Status**: Draft
**Input**: From backlog item `window-freezes-while-unpacked-files-get-the-mark`. "The window freezes while files from an external unpacker get the mark." Continues the stopped run of feature 556 (branch `556-mark-without-freeze`), whose specification this is.

## Clarifications

### Maintainer decisions

- Everything has to be repaired and working (the maintainer's words: "vsechno musi byt opravene a funkci") (2026-12-26) - binding
- It does not matter when the work ends; everything has to be repaired, stability and security come first (the maintainer's words: "neni dulezite kdy skoncime, je dulezite aby vse bylo opraveno, stabilita a bezpecnost je na prvnim miste") (2026-12-26) - binding

### Session 2026-12-26

- Q: Can the files the unpacker wrote be told from those of other programs? → A: Not without leaving a trace on the user's files. The one exact way found (marking the unpacker's process, `research.md` R1) would leave a foreign security group on the files when the program is ended in the middle and could not be taken back where the user has no full rights. Security and stability go first, so such a file gets the mark and the wait window says so while it can happen (autonomous run: the maintainer's decision and *Expected*).
- Q: What does Cancel do while files get the mark? → A: Where the files are still in the program's temporary folder, the unpack is cancelled and nothing reaches the target. Where they are in the target already, marking ends and a message says how many have the mark and that the others open without a warning (autonomous run: *Expected* "never silently").
- Q: Which folders outside the target count for an added command? → A: The archive's folder, every folder the command names, and what links in the target lead to (autonomous run: *Expected* "as far as its command says where"). A script that the command runs was read by a first design and is no longer, see *Assumptions*.
- Q: What happens to a file that cannot be marked? → A: It stays, and one message per unpack gives the number, the first name and the reason. A disk that cannot hold marks gives no message (autonomous run: *Expected*).
- Q: What when the server does not answer at all? → A: Cancel ends the wait within seconds; what was stuck ends by itself in the background and touches nothing more (autonomous run: conservative). The other waits for such a server are the item `unpack-to-a-server-that-stops-answering-hangs-the-window`.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The window answers while files get the mark (Priority: P1)

A user unpacks a downloaded archive with thousands of files by an external program, locally or to a network folder. The wait window stays, says what goes on and can be cancelled.

**Why this priority**: today the program looks dead for up to a minute.

**Independent Test**: unpack 8,000 files by each route, locally and to a network folder, and measure the longest time without an answer.

**Acceptance Scenarios**:

1. **Given** a marked archive with 8,000 files, **When** it is unpacked by any route, **Then** the window never stops answering for more than 0.5 s and every file is marked.
2. **Given** files are getting the mark, **When** the user cancels, **Then** the wait ends within seconds and, when unmarked files stay, the user is told.
3. **Given** a file or server that does not answer, **When** the user cancels, **Then** the program goes on.
4. **Given** files are getting the mark, **When** the program is asked to close, **Then** nothing is left half done.
5. **Given** an archive without a mark, **Then** nothing is different and nothing takes longer.

### User Story 2 - The right files get the mark (Priority: P1)

**Why this priority**: a file without the mark opens without the protection of Windows.

**Independent Test**: commands that write to the archive's folder, to a folder of their own and through a junction; a rename of letter case on ReFS.

**Acceptance Scenarios**:

1. **Given** a command that writes to the archive's folder while another target is chosen, **Then** those files are marked.
2. **Given** a command that names a folder of its own, local or on the network, **Then** the files written there are marked.
3. **Given** a junction in the target, **Then** the files unpacked through it are marked and the files that were there are not.
4. **Given** a ReFS disk, **When** a new folder is renamed by letter case only, **Then** its files are marked.
5. **Given** another program saves files in the target meanwhile, **Then** the wait window has said that they may be marked too.

### User Story 3 - The user learns of files without the mark (Priority: P2)

**Independent Test**: a target whose permissions refuse the mark, by each route.

**Acceptance Scenarios**:

1. **Given** files that cannot be marked, **When** the unpack ends, **Then** one message gives their number and the reason, in the user's language.
2. **Given** a FAT or exFAT disk, **Then** there is no message.

### User Story 4 - Unpacking to a network folder is not slower than needed (Priority: P3)

**Independent Test**: the time of the marking for 8,000 files before and after, for every route.

**Acceptance Scenarios**:

1. **Given** 8,000 files on a network folder, **Then** the marking takes less time than before, and no file is marked twice.

### Edge Cases

- The unpacker cannot be started, ends with an error, or is cancelled; the program is cancelled twice.
- The target is the root of a disk or a folder with thousands of subfolders.
- A link that leads to a folder above the target, or in a circle.
- The disk is full, the target disappears, the changes are lost by the system.
- A second unpack right after a cancelled one.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: While files get the mark the main window MUST answer, on every route; what goes on MUST be shown when it takes longer than a moment and MUST be cancellable.
- **FR-002**: Cancel MUST never leave files without the mark silently.
- **FR-003**: A file or server that does not answer MUST NOT hang the window; after Cancel the program MUST go on within seconds.
- **FR-004**: Closing the program, a second unpack and the refresh of the panel meanwhile MUST be safe; the program MUST NOT open anything in the target as if it were already marked.
- **FR-005**: A rename of letter case only MUST keep the mark on every disk; in doubt the folder is searched.
- **FR-006**: Files an added command writes to the archive's folder, to a folder that the command names, or through a link of the target MUST get the mark.
- **FR-007**: Where files of other programs cannot be told from the unpacked ones they MUST get the mark, and the user MUST see that said while it can happen.
- **FR-008**: When marks could not be written the user MUST be told once per unpack, with the number, in all languages; not for a disk that cannot hold marks.
- **FR-009**: Folder and file times, contents, security, exit codes, existing files, Cancel and the unpacker's messages MUST stay as before feature 554, also when the unpacker could not be started.
- **FR-010**: An archive without a mark MUST cost nothing.
- **FR-011**: No file MUST be marked twice in one unpack; the time of the marking MUST be measured before and after, for plug-ins on a network folder too.

## Success Criteria *(mandatory)*

- **SC-001**: With 8,000 files the longest time without an answer is at most 0.5 s on each of the four routes, local and network (today up to 64 s).
- **SC-002**: 100 % of the unpacked files are marked in the rows for the archive's folder, a named folder, a junction and ReFS (today 0 to 1 of 3).
- **SC-003**: With denied permissions there is exactly one message with the right number on each route (today none).
- **SC-004**: After Cancel the program goes on within 5 s even when a file never opens.
- **SC-005**: Marking 8,000 files on a network folder takes at most half of the time it took.
- **SC-006**: All rows of the older checks of the area pass.

## Assumptions

- Assumption (autonomous run): a program that computes a folder of its own (not named in its command), or a script the command runs, writes there unseen: the item asks for this "as far as its command says where; what stays open is stated". A first design read the scripts; three reviews showed that too much of it was guessed (fix-log). It is named in the changelog.
- Assumption (autonomous run): the public texts about the mark (`PRIVACY.md`, `CHANGELOG.md`) are corrected in the same change, as the standing rule asks.

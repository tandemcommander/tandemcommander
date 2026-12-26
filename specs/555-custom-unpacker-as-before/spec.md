# Feature Specification: Custom unpackers work as before feature 554

**Feature Branch**: `555-custom-unpacker-as-before`
**Created**: 2026-12-26
**Status**: Draft
**Input**: From backlog item `custom-unpacker-with-a-bare-archive-name-unpacks-nothing`. "A custom unpacker that names the archive by $(ArchiveFileName) unpacks nothing."

## Clarifications

### Maintainer decisions

- Everything has to be repaired and working (the maintainer's words on this regression: "vsechno musi byt opravene a funkci") - feature 554 must not cost anything that worked before it (2026-12-26) - binding

### Session 2026-12-26

- Q: Where does a command run that does not name its target? → A: In the target, exactly as before 554 (autonomous run: the maintainer's decision "must not cost anything that worked before it"; any other place breaks relative names, programs that look at the existing files, detached programs and long paths - research R1).
- Q: *Expected* also says that existing files are asked about for these commands. → A: Not for them: before 554 the program the user had added decided, by its own switches (skip, rename, only newer, ask), and moving it away from the existing files is what broke it. The maintainer's decision goes before *Expected* (rule 3.0); everything else of *Expected* holds. Commands that name the target, the predefined archivers and plug-ins ask as 554 made them.
- Q: The user cancels a running unpacker. → A: What it had unpacked stays, as before 554, marked.
- Q: The archive is named by its bare name and another target is chosen. → A: An error, as before 554: such a command never found the archive there.
- Q: Which files get the mark? → A: Those that are new or were written to in the target folder while the program ran, at any depth; never the archive. A file another program writes there at the same time is marked too: nothing tells who wrote it (autonomous run: a mark too many costs a question of Windows, one too few costs the protection). A mark a file has already is replaced only by a stricter one, and a file the program only renames or moves (a backup of the old one) gets none.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - An unpacker given the archive's bare name unpacks (Priority: P1)

A user has added an unpacker in the settings and gave the archive by its name, a variable the page offers. Unpacking next to the archive works as it did for years.

**Why this priority**: it is the regression itself; nothing is unpacked today.

**Independent Test**: unpack next to the archive with commands that use each variable the page offers.

**Acceptance Scenarios**:

1. **Given** a command with the bare archive name (long or short form), **When** the target is left empty, **Then** every file is unpacked next to the archive.
2. **Given** the same command, **When** the archive's own folder is typed in as the target, **Then** the same happens.
3. **Given** a marked archive, **Then** every unpacked file has the archive's mark; from an unmarked archive none has.
4. **Given** a file of the same name in the target, **Then** the program does with it what it did before 554, and a replaced file has the mark.
5. **Given** a command started through a shell or a script language, or one that reads other files of the target folder, **Then** it works as before 554.
6. **Given** files that were in the target and the program did not write to, **Then** they get no mark.

### User Story 2 - What an unpacker with an error unpacked is kept (Priority: P1)

Many programs end with a non-zero code for a mere warning. The user sees the message and has the files.

**Independent Test**: an unpacker that unpacks three files and ends with code 1.

**Acceptance Scenarios**:

1. **Given** an unpacker that unpacks and ends with an error code, **When** it has ended, **Then** the message is shown and what it unpacked is in the target, marked.
2. **Given** a running unpacker, **When** the user cancels it, **Then** what it had unpacked is in the target.

### User Story 3 - Long targets work (Priority: P2)

**Independent Test**: a 7-Zip command that does not say where to unpack, with targets of 247 to 258 characters.

**Acceptance Scenarios**:

1. **Given** such a command and such a target, **When** the archive is unpacked, **Then** every file is there and marked.
2. **Given** another program that is not told where to unpack, **Then** no target that it took before is refused.

### Edge Cases

- The bare name used inside a longer path (`$(ArchivePath)$(ArchiveFileName)`) or as a part of another name (`$(ArchiveFileName)_dir`).
- An archive in several volumes; a disk without hard links or short names; a network folder.
- The archive must stay untouched and no temporary folder may stay behind.
- An archive reached under another name of its folder.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A custom unpacker that does not name its target MUST run as before feature 554: the same command, the target as its working folder, the same handling of its exit code and of Cancel.
- **FR-002**: The files it writes into the target folder, at any depth, also over files that were there, MUST get the mark the archive had at the start. Files it did not write to and the archive MUST NOT get it because of the program, and a mark that is as strict or stricter MUST stay.
- **FR-003**: When it ends with a non-zero code or is cancelled, what it unpacked MUST be kept and marked; the message about the code stays.
- **FR-004**: A 7-Zip command that does not name its target MUST take every target it took before feature 554.
- **FR-005**: The cost MUST depend on what is unpacked, not on the size of the target folder (except when the system loses the changes and the folder is searched); an archive without a mark MUST cost nothing.
- **FR-006**: Commands that name the target, the predefined archivers and plug-ins MUST behave as they do now.
- **FR-007**: The changelog MUST NOT name limits that are no longer true.

## Success Criteria *(mandatory)*

- **SC-001**: In a table of every variable the page offers against an empty, the same and another target, no case unpacks fewer files than before feature 554.
- **SC-002**: In all those cases 100 % of the files unpacked from a marked archive have its mark.
- **SC-003**: An unpacker that ends with an error keeps 3 of 3 files (today 0).
- **SC-004**: 7-Zip without a named target unpacks into targets of 250 and 258 characters (today refused).
- **SC-005**: All rows of the older checks of the area pass.

## Assumptions

- Files a program writes outside the target folder are out of the program's reach, as before 554.

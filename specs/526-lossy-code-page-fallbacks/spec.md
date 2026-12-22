# Feature Specification: Remaining code-page conversions: fix the lossy ones, sort the rest

**Feature Branch**: `526-lossy-code-page-fallbacks`
**Created**: 2026-12-22
**Status**: Draft
**Input**: User description: "Backlog item lossy-code-page-fallbacks-for-icons-shares-and-streams (backlog/items/lossy-code-page-fallbacks-for-icons-shares-and-streams/desc.md) - implement exactly what it describes." From backlog item lossy-code-page-fallbacks-for-icons-shares-and-streams.

## Background (measured at 55acc26d1)

Some places turn a correct name into the system code page. Letters the code page does not have become question
marks or look-alikes, that is, another name. Measured on the Release build in Windows Sandbox:

- The question before alternate streams are lost shows `??` for Chinese and emoji stream names, and lists 109 of
  200 streams without saying that the rest is missing.
- With a `COMSPEC` in a folder with Chinese letters a command typed under the panels does not start ("Error
  Executing Command Line"). One in a folder whose letters the code page has works.
- A shared folder with a short foreign name is recognised already; the fallback applies to longer ones (by reading).

By reading: an archiver's file list falls back to the code page for a name the archiver's code page lacks; a server
link's name is converted through the code page and cut (reachable only with the Network plug-in, off by default);
several helpers read a correct name as code-page text when memory is low or the text does not fit.
The overlay icons were fixed by feature 520, the icon path of a program by 520 and 525.

About 100 lines of the core and about 180 elsewhere still name the system code page. Nobody can tell which are
right, so nobody can tell what the Windows setting "Beta: Use Unicode UTF-8" or the manifest option would break.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the run keeps the same limits anyway, because the maintainer's instructions for the batch of 2026-12-20 set them for every item of the batch

### Session 2026-12-22

- Q: What happens when the names of the alternate streams cannot be read (low memory, a read error)? → A: the user is asked as if streams were there; never a silent loss (autonomous run: rule, "a safe-to-delete check fails closed")
- Q: What does an unset `COMSPEC` do? → A: the command is refused aloud with the existing message that COMSPEC was not found; measured: today it is an error box "The parameter is incorrect" (87), never a run of the command (autonomous run: item, "or refuse aloud")
- Q: What does a very long `COMSPEC` do? → A: it is read whole; a command line over the system's limit is refused aloud (autonomous run: item, "or is refused aloud")
- Q: What does the archiver's list do with a name its code page cannot write? → A: the operation is refused with a message naming the file; another name is never written (autonomous run: item and rule, "refuse instead")
- Q: What does a helper do with bytes that are not valid UTF-8? → A: it reads them as code-page text as today (old plug-ins hand such text over); only a valid UTF-8 name is never read so (autonomous run: conservative)
- Q: Is a build check added against new code-page lines? → A: no, the item asks for a sorting and a recommendation; the table's own check script stays with the feature (autonomous run: conservative)
- Q: Are plug-ins that are not shipped changed? → A: no, only sorted (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Names in questions and lists are the real names (Priority: P1)

A user copies a file with alternate streams to a disk that cannot hold them. The question lists every stream by its name.

**Why this priority**: the user decides about losing data from this list.

**Independent Test**: copy files with Chinese, emoji and 200 streams to a FAT32 disk and read the question.

**Acceptance Scenarios**:

1. **Given** a file with streams named in any script, **When** it is copied to a disk without streams, **Then** the question shows each name exactly.
2. **Given** 200 streams, **When** the question is shown, **Then** all 200 are listed.
3. **Given** a file with only the "downloaded from the Internet" mark, **When** it is copied, **Then** nothing is asked, as before.
4. **Given** stream names that cannot be read, **When** the file is copied, **Then** the user is asked before anything is lost.

### User Story 2 - The command line works with a command shell in any folder (Priority: P1)

**Why this priority**: every typed command fails otherwise.

**Independent Test**: start the program with `COMSPEC` naming a copy of the shell in a folder with Chinese letters and type a command.

**Acceptance Scenarios**:

1. **Given** such a `COMSPEC`, **When** a command is typed, **Then** that shell runs it.
2. **Given** no `COMSPEC`, **When** a command is typed, **Then** a message says that COMSPEC was not found.
3. **Given** a policy that forbids the command shell, **When** a command is typed, **Then** it is refused.

### User Story 3 - A name is never replaced by a similar one (Priority: P2)

Shared folders, server links, icons, archivers' lists, drag and drop: the name is kept whole or the operation is refused.

**Independent Test**: unit checks of the conversions with names in and outside the code page, over 260 characters, and of invalid bytes.

**Acceptance Scenarios**:

1. **Given** a shared folder with a long foreign path, **When** shares are read, **Then** the folder is recognised as shared.
2. **Given** a file name the external archiver's code page lacks, **When** the file is packed, **Then** the operation is refused naming the file.
3. **Given** a server link with a long foreign name, **When** it is followed, **Then** the name is whole.

### User Story 4 - The maintainer knows what the UTF-8 system setting would break (Priority: P2)

**Independent Test**: a script compares the table with the source: every line is covered.

**Acceptance Scenarios**:

1. **Given** the table, **When** it is compared with the source, **Then** no line is missing or left unsorted.
2. **Given** the recommendation, **When** the maintainer reads it, **Then** it names each kind of data misread under UTF-8 and what a change would take.

### Edge Cases

- A stream name with control characters or unpaired surrogates.
- Low memory during a conversion: the operation fails as for its other errors.
- Text given by an old plug-in in the code page.
- The system code page already set to UTF-8.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The list of alternate streams MUST show every stream with its exact name (control characters shown visibly).
- **FR-002**: When the streams of a file cannot be listed, the program MUST ask before it goes on without them.
- **FR-003**: Shared folders MUST be recognised, listed and stopped by their exact name and path, whatever the length.
- **FR-004**: `COMSPEC` MUST be read exactly in both places; the length limit MUST be counted in Windows' own units; an unset one and an over-long command line are refused aloud.
- **FR-005**: The policy that forbids programs MUST be applied to the shell's real name.
- **FR-006**: A server link's name MUST be kept exactly and whole.
- **FR-007**: A file list for an external archiver MUST NOT contain another name than the file's; a name that cannot be written is refused with a message.
- **FR-008**: A valid Unicode name MUST never be read as code-page text, also when memory is low or it does not fit.
- **FR-009**: Every line of the source that names the system code page MUST be sorted as a name (with what removes it), real code-page data, or a fallback.
- **FR-010**: The result MUST include the data that code page 65001 would misread, what each would take, and a recommendation on `activeCodePage=UTF-8`. Nothing is switched on.

### Key Entities

- **Sorting table row**: file, function, kind (name / data / fallback / text / not built), reason, effect of code page 65001.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 200 of 200 stream names are shown exactly (0 before).
- **SC-002**: A typed command runs with the shell in a folder in any script.
- **SC-003**: 0 places of the core where a valid name can become another name through the code page, except where an interface outside the program takes nothing else (each named).
- **SC-004**: 100 % of the lines are sorted.

## Assumptions

- Assumption (autonomous run): the server link is proven by unit checks; the Network plug-in stays off.
- Assumption (autonomous run): places that have their own backlog item are sorted here and fixed there.
- Assumption (autonomous run): `src/common/dep` (vendored) is outside the count.

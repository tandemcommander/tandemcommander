# Feature Specification: A folder's own streams survive a move into an existing folder

**Feature Branch**: `539-folder-streams-on-merge`
**Created**: 2026-12-23
**Status**: Draft
**Input**: User description: "Backlog item move-into-an-existing-folder-loses-the-folder-streams (backlog/items/move-into-an-existing-folder-loses-the-folder-streams/desc.md) - implement exactly what it describes." From backlog item move-into-an-existing-folder-loses-the-folder-streams.

## Background (measured at 6ba1117ac)

A folder can carry alternate data streams of its own. When a folder is moved to a place where a folder of the same
name exists, the two are merged and the moved folder is deleted. Measured with the Release build on virtual NTFS and
FAT32 disks: the streams of the moved folder are not in the target, no question is asked, and the folder that held
them is gone. The same happens when the target folder appears only while the operation runs. A copy leaves them out
without a word. When the target folder does not exist, streams are copied (or asked about on FAT32) as they should be.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for the batch of 2026-12-23 set the same limits, so the run keeps them

### Session 2026-12-23

- Q: The target folder has a stream of the same name with other data - what happens? → A: it is treated as a file that exists: the program's file-overwrite question, with its settings and its "All" / "Skip All" answers (autonomous run: item, "keeps the stream in the target, or asks")
- Q: What does *Skip* of that question do? → A: the target keeps its stream, the source folder keeps its own and is not deleted; the rest of the folder is moved (autonomous run: conservative, no data lost, as for a skipped file)
- Q: The stream has the same data on both sides? → A: no question; the target already has it (autonomous run: conservative)
- Q: What does *Cancel* leave? → A: the source as it was, and in the target no stream this folder's merge has added (autonomous run: conservative)
- Q: *Yes* in the overwrite question of an existing stream - is the old stream kept until the new one is whole? → A: no, the same as for files the user agreed to overwrite; the source still has its stream (autonomous run: rule of the existing file overwrite)
- Q: The option "overwrite older, skip newer" is on - what about a stream, which has no time of its own? → A: the question is asked, as for a file whose time cannot be read (autonomous run: rule of the existing file overwrite)
- Q: Does the user's "Ignore alternate data streams" option of Copy / Move stay valid? → A: yes, the streams are then left out without a question, as chosen (autonomous run: existing behaviour)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Merging folders on NTFS keeps the streams (Priority: P1)

A user moves or copies a folder to a place that has a folder of that name.

**Why this priority**: today the data is destroyed without a word.

**Independent Test**: move and copy a folder with two streams (one of 3 MB, one with a Chinese name) into an existing folder, on the same and on another NTFS disk.

**Acceptance Scenarios**:

1. **Given** an existing target folder without those streams, **When** the folder is moved, **Then** the target has the streams with the same data, no question is asked and the source folder is gone.
2. **Given** the same, **When** it is copied, **Then** both sides have the streams.
3. **Given** a stream on a nested folder that exists in the target too, **When** the outer folder is moved, **Then** the nested target folder has the stream.
4. **Given** a target folder that appears while the operation runs, **When** the folder is moved, **Then** the streams are in the target.
5. **Given** a read-only target folder, **When** the folder is moved, **Then** the target has the streams and is still read-only.

### User Story 2 - A target that cannot hold streams (Priority: P1)

**Independent Test**: the same moves and copies to a FAT32 disk, with each answer.

**Acceptance Scenarios**:

1. **Given** a folder with a stream and an existing folder on FAT32, **When** it is moved or copied, **Then** the "streams will be lost" question is asked.
2. **Given** that question, **When** the answer is *Skip* or *Cancel*, **Then** the source folder, its streams and its files are as they were.
3. **Given** a nested folder answered with *Skip*, **When** the move ends, **Then** the folder around it stays too, without an error message.
4. **Given** only the mark of a downloaded file as the stream, **When** it is moved, **Then** no question is asked (as today for a new folder).

### User Story 3 - Both folders have a stream of the same name (Priority: P2)

**Independent Test**: the two streams hold different data; each answer.

**Acceptance Scenarios**:

1. **Given** *Yes*, **Then** the target has the source's data and the source is gone.
2. **Given** *Skip*, **Then** both streams are kept, each on its side, and the files inside are moved.
3. **Given** *Cancel*, **Then** neither folder changed.

### Edge Cases

- There is no room for the stream: the existing write-error question; its *Skip* leaves the source whole, the target folder is never removed (also when empty) and holds no part of a stream.
- A folder without streams: merged as today, the target's own streams are not touched.
- The target folder does not exist: as today.
- The source folder cannot tell its streams: the existing "error reading streams" question, now for a merge too.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A merge of a folder into an existing one MUST put the source folder's streams into the target folder, or ask.
- **FR-002**: A moved folder MUST NOT be deleted while it holds a stream that the target did not get, unless the user agreed.
- **FR-003**: On a target without streams the "streams will be lost" question MUST come for an existing target folder too; *Skip* and *Cancel* MUST leave the source as it was.
- **FR-004**: A target stream of the same name with other data MUST NOT be replaced without the file-overwrite question (or the setting / answer that turns it off).
- **FR-005**: *Cancel* or a skipped error MUST remove the streams this merge has added and MUST NOT remove the existing target folder.
- **FR-006**: A read-only target folder MUST take the streams and MUST keep its attribute.
- **FR-007**: The decision MUST hold also when the target folder appears after the operation was prepared.
- **FR-008**: Moves and copies into a new folder, and folders without streams, MUST work as before.

## Success Criteria *(mandatory)*

- **SC-001**: In all merge rows of the probe no stream disappears without an answer of the user; before: every row lost it.
- **SC-002**: Every *Skip* / *Cancel* row ends with the source's data intact.
- **SC-003**: The control rows (no stream, new target folder) are unchanged.

## Assumptions

- Assumption (autonomous run): packing with "move" and moving to FTP / SFTP do not carry streams of files or folders at all; that is outside the item.
- Assumption (autonomous run): no new text is needed; the overwrite question shows the stream as `folder:stream` with its size.
- Assumption (autonomous run): a link folder (junction) in the source is handled as for a new target folder.

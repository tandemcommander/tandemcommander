# Feature Specification: No lost file after Cancel or Retry, no hang on a server

**Feature Branch**: `559-cancel-retry-server`
**Created**: 2026-12-27
**Status**: Draft
**Input**: From backlog item unpack-repeated-after-cancel-leaves-or-deletes-an-empty. Title: "Unpack and Undelete: no lost file after Cancel or Retry, no hang on a server" (severity 7, area archives, source `review:558`). The item's text at the start of the run: `git show a1736cb45:backlog/items/unpack-repeated-after-cancel-leaves-or-deletes-an-empty/desc.md`.

Three faults, one feature:

1. After *Cancel* of an unpack by an external program the clean-up in the background deletes a document the user has saved into the
   temporary folder in the meantime, and in rare cases an empty folder of the user.
2. Undelete can leave a file whose beginning is zeros when writing failed and the user pressed *Retry*.
3. When the server with the target folder stops answering during an unpack, the main window stops answering too.

## Clarifications

### Maintainer decisions

- Everything has to be repaired and working (the maintainer's words: "vsechno musi byt opravene a funkci") (2026-12-26) - binding
- It does not matter when the work ends; everything has to be repaired, stability and security come first (the maintainer's words: "neni dulezite kdy skoncime, je dulezite aby vse bylo opraveno, stabilita a bezpecnost je na prvnim miste") (2026-12-26) - binding
- The remaining repairs of the batch are one item and one run and are not split (the maintainer's words: "cilem puvodniho spojeni polozek bylo aby se polozky nerozdelovaly") (2026-12-27) - binding
- No long testing that leads nowhere: repair what is broken and do what was planned (the maintainer's words: "tvuj ukol neni cele odpoledne provadet testy, ktere nikam nevedou", "Proste oprav to co mas, to co jsi rozbil oprav, to co bylo naplanovane udelej") (2026-12-27) - binding for the scope (what is broken and planned is repaired); for the procedure the item's *Approach* says what it means: tests of what changes while working, the whole set once at the end

### Session 2026-12-27

- Q: *Expected* asks for "exactly the empty folders the two unpacks made", *Approach* accepts an empty folder too many. Which holds? -> A: *Approach*: it says of itself that it takes the place of the two sentences of *Expected* (autonomous run: item).
- Q: Which folders of a new target does the program remove? -> A: Only those it made itself, known by their number, and only when empty. An empty folder the unpacker made in the target stays and keeps the new folder with it (autonomous run: item, *Approach*).
- Q: When is a file of the temporary folder still "the same one and unchanged"? -> A: The same number on the disk, size and times as when the unpacker had ended, and nobody has it open for writing. In doubt it stays (autonomous run: item; conservative).
- Q: And when the unpack did not end by *Cancel* but by an error, or the move of the files was stopped? -> A: The same rule: what was changed after the unpacker ended stays (autonomous run: conservative, one rule for all).
- Q: After *Retry* the restored file no longer holds what was written before. What then? -> A: The error is shown again and *Retry* tries once more; the restore can only end with the error, never with a file taken for good (autonomous run: item, *Expected*).
- Q: Does a hard link in the target to a file elsewhere still get the mark? -> A: Decided by measurement in the plan: the item asks for the repair only when a simple check of the link count is enough.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A saved document survives Cancel (Priority: P1)

A user opens a file from the temporary folder of a running unpack, presses *Cancel*, saves the document and closes it. The document stays, and so does any file put beside it.

**Why this priority**: work of the user is deleted without a word.

**Independent Test**: hold a file of the temporary folder in another program, cancel, save it after 3 s, add a file beside it, look after 12 s.

**Acceptance Scenarios**:

1. **Given** a cancelled unpack and a document of it open in another program, **When** the user saves it and closes it, **Then** the document with its new content stays, and so does the folder it is in.
2. **Given** the same, **When** the user puts a new file or folder beside it, **Then** it stays.
3. **Given** the same, **When** the document is closed without a change, **Then** the temporary folder goes.
4. **Given** a target the unpack had made, **When** the user cancels, **Then** the new empty target folder goes, and no empty folder of the user, of another copy of the program or of another program does.
5. **Given** the new target folder was renamed and another folder put in its place, **When** the clean-up runs, **Then** nothing in the other folder is touched.
6. **Given** a second unpack to the same place while the clean-up of the first one waits, **When** it starts, **Then** the clean-up of the first folder is given up and the second unpack finds its target.

### User Story 2 - A restored file is whole or the restore says it is not (Priority: P1)

A user restores a deleted file to a disk that gets full, frees space and presses *Retry*.

**Why this priority**: the file looks good and its beginning is lost; the original is deleted already.

**Independent Test**: let a write fail, press *Retry*, compare the content.

**Acceptance Scenarios**:

1. **Given** a write error in the middle of a file, **When** the cause is gone and the user presses *Retry*, **Then** the file is the same as without the error.
2. **Given** the file no longer holds the bytes written before, **When** the user presses *Retry*, **Then** the error is shown and the file is not taken for good.
3. **Given** a plug-in that skips write errors silently, **When** a write fails, **Then** it gets the answer *Skip* and nothing else.

### User Story 3 - A server that does not answer does not take the window with it (Priority: P1)

A user unpacks by an external program to a network folder and the server stops answering.

**Why this priority**: the program cannot be used or closed for minutes.

**Independent Test**: a network folder behind a relay that stops passing data in every phase of the unpack.

**Acceptance Scenarios**:

1. **Given** the server stops in any phase of the unpack, **When** the program needs it, **Then** the window answers, says what it waits for, and offers *Cancel*.
2. **Given** the user gives up, **When** the server is still silent, **Then** the program can be used, can unpack elsewhere and can be closed.
3. **Given** the server answers again in time, **Then** the unpack ends as without the pause.
4. **Given** a slow but working server or a local disk, **Then** nothing is slower and no new window flashes.

### Edge Cases

- A file of the temporary folder is a second name of another file in it: both go.
- A read-only file, a link of any kind, an empty folder in the temporary folder: they go as before.
- The disk or server does not tell numbers or times of files: what cannot be proved unchanged after the first try stays.
- The target folder with the temporary folder in it is renamed while files are held: the clean-up finds it by its number.
- The program is closed while the clean-up waits.
- *Retry* while the file is held by another program, or is gone.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: After an unpack by an external program has ended, the program MUST delete from the temporary folder only files that were there when the unpacker had ended and are the same and unchanged since. The list is made once.
- **FR-002**: A folder of the temporary folder MUST be deleted only when it is on that list, is the same folder and is empty.
- **FR-003**: Of a new target folder the program MUST delete only folders it has made for this unpack, the same ones, and only when empty.
- **FR-004**: A new unpack MUST stop the pending removal of new target folders of earlier unpacks; nothing is taken over from them.
- **FR-005**: The rule of FR-001 to FR-003 MUST be in `src/common/` with checks in `saltests`.
- **FR-006**: *Retry* after a failed write MUST go on in the file that holds what was written so far, without emptying it; when it does not hold it any more, the error MUST be shown again.
- **FR-007**: When errors are to be skipped silently, reading and writing MUST return *Skip* and no other answer.
- **FR-008**: From the start of an unpack by an external program to its end the main thread MUST NOT wait for the target folder without answering messages. A wait longer than a moment MUST show a window that says what is waited for and has *Cancel*.
- **FR-009**: After *Cancel* of such a wait the operation MUST end; what the unanswered call still makes on the server when it answers later MUST be removed again when it is the program's own.
- **FR-010**: The stacks of the main thread during the silence MUST be measured first, for a custom command with and without `$(TargetPath)` and a predefined unpacker; the same wait in other operations is repaired when it has the same single cause, else recorded.
- **FR-011**: The behaviour of a command of the user MUST stay as in 0.7.0 (working folder, command line, environment, messages, results).

### Key Entities

- **List of the temporary folder**: what the unpacker left: every file with its number, size and times, every folder with its number.
- **New target folders**: the folders the program made for one unpack, with their numbers.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The rows DOC-L, DOC-N (with the new file beside the document), OTHERPROG and SWAPNEW of the taken-over probes pass; a temporary folder nobody changed is gone within 10 s after it is let go.
- **SC-002**: A file written with an error and *Retry* in the middle is byte for byte the same as without it, for a full disk that got space again.
- **SC-003**: With the server silent for 60 s in every phase of the unpack the main window never stops answering for more than 1 s because of the unpack, and *Cancel* gives the program back within 5 s.
- **SC-004**: The probe of feature 558 passes with its rows adapted to FR-003 / FR-004; the longest gap stays below 0.5 s.
- **SC-005**: The code of the clean-up is smaller than before.

## Assumptions

- Assumption (autonomous run): the plug-ins that unpack by themselves make their files on their own; for them only the removal of the new target folder (FR-003) changes.
- Assumption (autonomous run): a server that gives another number to the same file after a new connection makes files stay; a left-over temporary folder is the smaller fault (item, *Expected*).

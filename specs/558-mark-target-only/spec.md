# Feature Specification: Mark only files unpacked into the target folder

**Feature Branch**: `558-mark-target-only`
**Created**: 2026-12-27
**Status**: Draft
**Input**: From backlog item mark-only-files-in-the-target-folder. Title: "Mark only files unpacked into the target folder; Cancel on a server hangs the window" (severity 6, area archives, source `review:557`). The item's text at the start of the run: `git show 1f19a3b04:backlog/items/mark-only-files-in-the-target-folder/desc.md`.

An archive that came from the internet carries a mark ("Mark of the Web"). When an external program (7-Zip, a program
added in the settings, a script) unpacks it, Tandem Commander gives the unpacked files the same mark, so that Windows
warns before they are run. Since feature 557 the program also looked for files that the command writes to other places.
That made it large and slow, and *Cancel* on a server can still stop the window for minutes. The maintainer decided that
only files in the target folder are to be marked.

## Clarifications

### Maintainer decisions

- Only files in the target folder get the mark; the program stops watching the other places (the maintainer's words: "Zjednoduseni akceptuji, implementuj jej!", to the proposal: "značkovat jen soubory v cílové složce a přestat sledovat ostatní místa. Bylo by to jednodušší a spolehlivější, ale soubory, které skript uloží jinam, by značku nedostaly") (2026-12-27) - binding
- Accepted with it: files a command writes to a folder it names, or to the folder of the archive, do not get the mark any more; files a script writes to a folder of its own did not get it before either (2026-12-27) - binding
- Everything has to be repaired and working (the maintainer's words: "vsechno musi byt opravene a funkci") (2026-12-26) - binding
- It does not matter when the work ends; everything has to be repaired, stability and security come first (the maintainer's words: "neni dulezite kdy skoncime, je dulezite aby vse bylo opraveno, stabilita a bezpecnost je na prvnim miste") (2026-12-26) - binding

### Session 2026-12-27

- Q: Are files marked that are written through a link (junction, symbolic link, mounted volume) lying inside the target? -> A: No, a link inside the target leads to another place and is not followed; a target that is itself reached through a link is the target (chosen by the run: the item's *Approach*, the plain reading of the decision).
- Q: A file in the target that is a second name (hard link) of a file elsewhere? -> A: It is a file in the target and gets the mark; the mark belongs to the file, so it is seen under the other name too. Stated in the privacy text (chosen by the run: the safe side).
- Q: The script renames the target folder, or replaces it by another one. Which folder counts? -> A: Both: the folder the user chose, wherever it is now, and what lies at its path at the end. If the original folder can no longer be found, the user gets the message, except when the program saw it deleted (chosen by the run: *Expected* asks for the mark or the message).
- Q: A file the user moved out of the target and back while the unpacker ran? -> A: It is not marked when the file system can tell that nobody wrote to it; otherwise it is marked (chosen by the run: as in 555 / 557, the safe side).
- Q: Files that another program saves into the target while the unpacker runs? -> A: They may get the mark, as before; the wait window says so (chosen by the run: they cannot be told apart).
- Q: Does the program still look at the archive's own folder? -> A: It only reads the mark of the archive itself (chosen by the run: needed to know what to pass on).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Cancel and the window on a server (Priority: P1)

A user unpacks a downloaded archive to a shared folder by an external program, sees that it takes long, and cancels. The
window answers at once, whatever the server does.

**Why this priority**: the window stopped for 4 to 12 s with 8,000 files and for up to 4 minutes with a held file.

**Independent Test**: unpack 8,000 files to a network folder, cancel in each phase, measure the longest time the main window does not answer.

**Acceptance Scenarios**:

1. **Given** an unpack to a server in which part or nearly all files are unpacked, **When** the user cancels, **Then** the main window never stops answering for more than 0.5 s and the temporary folder is gone soon after.
2. **Given** files in the target that another program on the server holds, **When** the program marks them and the user cancels, **Then** the window answers and the user is told that files did not get the mark.
3. **Given** any phase of an unpack on a local disk, **When** the user cancels or nothing is cancelled, **Then** the window answers all the time.

---

### User Story 2 - Only the target folder is marked (Priority: P1)

A user unpacks a downloaded archive by an external program or a script. Everything that arrives in the chosen folder
carries the mark. Nothing outside it is looked at or changed.

**Why this priority**: the maintainer's decision; the mark protects the user when the file is run.

**Independent Test**: run commands that write to the target, beside the archive and to a folder of their own; read the marks.

**Acceptance Scenarios**:

1. **Given** an archive with the mark, **When** a command unpacks it into the target with sub-folders, **Then** every new file there has the mark and files that were there before and were not written keep their state.
2. **Given** a command that writes also to a folder it names, beside the archive or through a link inside the target, **When** it ends, **Then** those files have no mark and the program did not look there.
3. **Given** a script that renames the target or puts another folder in its place, **When** it ends, **Then** the unpacked files have the mark or the user gets the message; the script itself succeeds as without the program.
4. **Given** several unpacks into one folder on a server at once, **When** they end, **Then** each file has the mark.

---

### User Story 3 - Cancel and closing stay safe (Priority: P2)

**Why this priority**: 557 repaired it; the new way must not lose it.

**Independent Test**: cancel and close the program in every phase; look for unmarked files without a message, temporary folders, threads and processes.

**Acceptance Scenarios**:

1. **Given** an unpack in any phase, **When** the user cancels, **Then** files that stay in the target without the mark are announced, the temporary folder goes, and nothing outside it is removed.
2. **Given** work after *Cancel* still running, **When** the program is closed, **Then** it finishes or gives up in bounded time and leaves no process.

---

### User Story 4 - The texts say what is true (Priority: P3)

**Why this priority**: `PRIVACY.md` is a public claim.

**Independent Test**: read every sentence about the mark and find the code or the probe row that shows it.

**Acceptance Scenarios**:

1. **Given** the privacy statement, the change log and the wait window in all 11 languages, **When** they are read, **Then** they speak only of the target folder.

### Edge Cases

- The target is the root of a drive or of a share, a mounted volume, a substituted drive, a path through a junction, a long path, a name ending with a dot or a space.
- The target is on FAT / exFAT (no marks possible), on ReFS (long file numbers), or a policy forbids marks.
- Windows loses reports of changes, or a server sends none: the target is searched for files changed since the start.
- A file is written, renamed to a short name, moved out and back, replaced, or deleted while the unpacker runs.
- The unpacker ends with an error after files arrived in the target.
- The archive has no mark: nothing is watched or marked, and *Cancel* still keeps the window answering.
- The clock of the server differs from the clock of the computer.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Files an external unpacker or a script it runs puts into the target folder or below it MUST get the mark of the archive, when the archive has one.
- **FR-002**: Files written to any other place MUST NOT get the mark, and the program MUST NOT look for them: not in the archive's folder, not in folders the command names, not where files are moved, not behind links inside the target.
- **FR-003**: What served only the other places MUST be removed with its tests and probe rows: reading of command lines, list of named places, search for files moved out of the target.
- **FR-004**: The main window MUST answer within 0.5 s in every phase, on a local disk and on a server: preparation, unpacking, marking, after *Cancel* in each of them, removal of the temporary folder, a held file, a slow server.
- **FR-005**: No operation that can wait for a server MUST be made on the main thread for the mark, for *Cancel*, or for the removal of the temporary folder after *Cancel*; the call that cancels a waiting operation included.
- **FR-006**: No file of the unpack MUST stay in the target without the mark silently: whatever could not be marked is announced.
- **FR-007**: After *Cancel* or an error the temporary folder MUST go; nothing outside it MUST be removed, links inside it MUST NOT be followed.
- **FR-008**: Closing the program MUST wait only while the work goes on, give up in bounded time, and leave no thread or process.
- **FR-009**: The mark MUST be given also on a server, with several unpacks at once into one folder, and when the script renames or replaces the target; where it cannot be reached, the user MUST get the message.
- **FR-010**: The user's command MUST run exactly as in 0.7.0: same command, same folder, same environment, same result; no file, folder or disk is held open so that a script could not rename, move or delete it.
- **FR-011**: `PRIVACY.md`, `CHANGELOG.md` and the program's texts in all 11 languages MUST say what is true after the change.
- **FR-012**: Tests and probe rows MUST cover all of this, among them files held on a server with *Cancel* in every phase; the probes of 554, 555 and 557 MUST pass with the rows of other places changed to "no mark".
- **FR-013**: Files that were in the target before and were not written by anybody during the unpack SHOULD keep their state.

### Key Entities

- **Mark**: the text about the origin of the archive, copied to each unpacked file.
- **Target**: the folder the user chose, by its real place; links inside it are not part of it.
- **Temporary folder**: the program's own folder in the target into which most unpackers write first.
- **Run**: one unpack with its marking, its *Cancel* and the removal of its temporary folder.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With 8,000 files on a network folder the longest time the main window does not answer is under 0.5 s in every row, where it was 3.8 to 11.9 s; with held files also under 0.5 s, where it was up to 4 minutes.
- **SC-002**: 100 % of files unpacked into the target have the mark, or a message was shown, in every row of the probes.
- **SC-003**: 0 files outside the target get a mark in every row of the probes.
- **SC-004**: After every *Cancel* and every close no temporary folder, no process and no thread of the unpack is left once the server answers.
- **SC-005**: The part of the program that serves the mark is smaller than before (3,354 lines in seven files at the start).

## Assumptions

- The built-in plug-ins (ZIP and others) mark each file as they create it; that way stays as it is.
- A server that accepts a connection and never answers while the program itself makes the temporary folder before the unpack is the item `unpack-to-a-server-that-stops-answering-hangs-the-window`, not this one.
- The search of the whole target for links goes away with this change; the item `added-unpacker-waits-while-the-target-is-searched-for-links` is left for the maintainer to close.

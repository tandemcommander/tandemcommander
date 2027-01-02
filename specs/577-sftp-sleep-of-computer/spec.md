# Feature Specification: SFTP - a sleep of the computer does not end a transfer whose connection works

**Feature Branch**: `577-sftp-sleep-of-computer`
**Created**: 2027-01-02
**Status**: Draft
**Input**: From backlog item `sftp-sleep-of-the-computer-ends-a-transfer`. "SFTP: a sleep of the computer ends a transfer whose connection still works". The numbers in brackets are the points of that item (1-2).

## Clarifications

### Maintainer decisions

None in the item. Its notes bind the run: one small item, one run, nothing beside these points; the speed cases and the slow line are not needed; the probes of 575 and 576 once at the end; one question to each consultant about the finished diff, one independent review.

### Session 2027-01-02

- Q: How is a sleep told from a server that is silent? → A: while the program waits it looks at the line ten times a second; a second or more between two looks is time in which nobody looked - a sleep, also one in which the system only stops its programs (autonomous run: item, "a seam or the suspended test client"; the rule of 575 does the same already)
- Q: How much time is left after the sleep: what was left, or a whole new time-out? → A: what was left (autonomous run: item, "at least as much of the time-out left as before"; conservative: a dead connection ends as soon as it can)
- Q: A computer that falls asleep again and again: may a dead connection wait for ever? → A: no; the time in which the computer is awake adds up over all sleeps, and the second rule of the wait counts a little for each (autonomous run: item, "a dead connection still ends")
- Q: What does the user see when the temporary file is another one? → A: the download failed, "the local file has changed in the meantime"; the old file and the other one stay (autonomous run: item 2, "told as in the neighbouring cases"; existing text)
- Q: And when the local copy of a move is another file? → A: the same text as for another size: the local copy could not be confirmed, the file stays on the server (autonomous run: item 2, existing text)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The transfer goes on after the sleep (Priority: P1)

Somebody closes the notebook during a transfer and opens it again. The connection to the server still lives, and the transfer goes on.

**Why this priority**: it is the defect of the item; the user has to start again although nothing was broken.

**Independent Test**: a test client that is stopped in the middle of a wait for three times its time-out.

**Acceptance Scenarios**:

1. **Given** a wait that has used 0.4 s of its time-out of 1 s, **When** the client stands still for 3 s and the answer comes 0.4 s after that, **Then** the operation ends well - a request, a download, an upload. [1]
2. **Given** the same and no answer, **When** the client runs again, **Then** the wait ends after what was left of the time-out. [1]
3. **Given** a client that stands still again and again, **When** no answer comes, **Then** the wait ends. [1]
4. **Given** a sleep in a wait, **When** the user cancels after it, **Then** the operation ends as fast as without the sleep. [1]

---

### User Story 2 - A file of somebody else is not taken for the downloaded one (Priority: P2)

**Why this priority**: very narrow, but what it costs are data.

**Independent Test**: a test server that exchanges the local file at the exact moment.

**Acceptance Scenarios**:

1. **Given** a download over an existing file, **When** another file takes the name of the temporary one, **Then** the old file stays as it was, the other one stays too, and the user is told. [2]
2. **Given** a download that is a move, **When** another file of the same size and date takes the place of the local copy before the source is removed, **Then** the source stays on the server and the user is told. [2]
3. **Given** the same without an exchange, **When** a file is downloaded or moved, with or without an old file, **Then** everything is as before. [2]

### Edge Cases

- The connection did not survive the sleep: Windows or the server tells it, or the rest of the time-out ends it.
- The disk tells no identity (some network drives): as today.
- The temporary file is gone: as today, the old file stays.
- A file on FAT with the same number, size and date: a known limit of such disks.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001** [1]: Time in which the program did not run MUST NOT count as silence of the server: after it at least as much of the time-out MUST be left as before.
- **FR-002** [1]: A connection that brings nothing MUST still end, also when the computer sleeps repeatedly.
- **FR-003** [1]: *Cancel* MUST work as before.
- **FR-004** [2]: Before a temporary file takes the place of the old one, and before a move removes the file on the server, the identity of the local file MUST be compared with that of the downloaded one, where the disk tells one. Not known = as today.
- **FR-005** [2]: A difference MUST leave the old file, the file of somebody else and the source as they are, and the user MUST be told.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The rows with a sleep and a live connection end well; before the change they end at once after the sleep.
- **SC-002**: The rows with a dead connection and with a cancel end within the time that was left.
- **SC-003**: Each exchange of point 2 that costs a file before the change costs none after it.
- **SC-004**: The hostile suite, the probes of 575 and 576 and the full build pass.

## Assumptions

- Assumption (autonomous run): no new text for the user is needed.
- Assumption (autonomous run): a real sleep is not tried, the computer of the maintainer is never put to sleep; a stopped client shows the same to the code: a clock that has gone on.
- Out of scope: the speed shown in the window after a sleep, the time of a connection that is just being made.

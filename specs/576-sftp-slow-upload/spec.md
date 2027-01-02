# Feature Specification: SFTP - a healthy slow upload is not given up, and the last narrow gaps of 575

**Feature Branch**: `576-sftp-slow-upload`
**Created**: 2027-01-02
**Status**: Draft
**Input**: From backlog item `sftp-healthy-slow-upload-given-up-and-last-gaps-of-575`. "SFTP: a healthy slow upload is given up, and the last narrow gaps of 575". The numbers in brackets are the points of that item (1-6).

## Clarifications

### Maintainer decisions

None in the item. Its notes bind the run: one item, one run, not split; nothing beside these points; the two consultants for the plan of points 1 and 2 and for the finished diff; one independent review; at most two copies of the program at once in the probes.

### Session 2027-01-02

- Q: When does data that is being sent count as brought? → A: when the other side has taken it, as the system reports it, or when the server confirms it - each byte once (autonomous run: item 1, "a line of 4 kB/s ends whole at a time-out of 1 s"; confirmations alone come every 8 s there)
- Q: How much of what the server has taken counts while it confirms nothing? → A: at most four writes since its last confirmation (first answer: one; changed after both consultants showed healthy slow lines that it gives up), so a server that only takes is still given up (autonomous run: item 1 before item 2, "all rows crumbs-* still end")
- Q: How long may one message that is still incomplete hold the wait, when nobody can tell yet whether it carries anything? → A: as long as it arrives faster than the limit of 575 (100 bytes a second), up to the size of one message and never for more than the open requests may bring; once it is whole only its data count (autonomous run: item 2, conservative)
- Q: Which bytes of an answer count? → A: the data it declares, at most what was asked for; what follows behind them does not (autonomous run: item 2, "cannot count for more than it may have")
- Q: The folder is no folder any more after its listing: what does the user see? → A: the same texts as when it is found before the listing (autonomous run: item 3, existing behaviour)
- Q: The disk does not tell an identity: is the local file removed after the move? → A: size and date decide as today (autonomous run: item 4, "where the disk tells one")
- Q: The last comparison of *Resume* finds a difference: what follows? → A: nothing is joined, the local part stays as it is, the user is told that the file could not be confirmed (autonomous run: item 5, conservative)
- Q: Where is the user told about a partial download that stays? → A: in the message about that file, with its full path (autonomous run: item 6, existing text)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A slow line is slow, not broken (Priority: P1)

Somebody with a slow line copies a file from the server and then one to it, or opens a large folder. The transfer takes long, and it ends whole.

**Why this priority**: it worked before 575 and is broken for the ordinary use on slow lines.

**Independent Test**: a test server that takes and gives a limited number of bytes a second, with a time-out short enough for the same proportion.

**Acceptance Scenarios**:

1. **Given** a quick download over a connection, **When** an upload follows over the same connection and the line takes 4 kB/s at a time-out of 1 s, **Then** the file arrives whole. [1]
2. **Given** the same at 200 kB/s with a file of 1 MB, **When** it is sent, **Then** it arrives whole. [1]
3. **Given** one answer of 32,000 bytes at 4 kB/s and a time-out of 1 s, **When** a file or a folder is read, **Then** it is read whole. [2]
4. **Given** a server that sends only messages without content, also in parts, **When** anything waits for it, **Then** the wait ends with the ordinary time-out error. [2]
5. **Given** a fast line, **When** big and many files are copied both ways, **Then** it takes at most 10 % longer than before.

---

### User Story 2 - Nothing but the chosen files is changed or removed (Priority: P1)

**Why this priority**: each gap is narrow, but what it costs are data.

**Independent Test**: a test server and a local folder in which the exchange is made at the exact moment; afterwards both sides are compared.

**Acceptance Scenarios**:

1. **Given** a folder that is replaced by a link while it is being listed, **When** it is deleted, or its permissions or owner are changed with its subfolders, **Then** nothing behind the link is touched and the user is told. [3]
2. **Given** a local file replaced by another one with the same size and date during its move to the server, **When** the move ends, **Then** the other file stays and the user is told. [4]
3. **Given** a file of the server replaced between the comparison and the reading of its rest, **When** a download is resumed, **Then** no file joined from two comes into being. [5]
4. **Given** a partial download whose identity is not known and which cannot be removed through its open handle, **When** the download fails, **Then** the file stays and the user is told where it is. [6]

### Edge Cases

- A proxy takes the data at once and passes them on slowly: then only confirmations tell about progress, as before.
- The system cannot tell what was taken: the rule is the one of 575, with confirmations.
- A cable is pulled during an upload: the wait ends; data sent again do not count.
- An empty folder is replaced by a link: nothing of it would be changed through the link.
- A file system without identities of files (some network drives): size and date decide.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001** [1]: While data are sent, every byte the other side has taken MUST count for both rules that end a wait, as soon as the system or the confirmation tells it. As brought, only the data of writes count, and of data without a confirmation at most four writes since the last one.
- **FR-002** [1]: Answers that are here already MUST be taken before more data are sent.
- **FR-003** [2]: The data of an answer that was asked for MUST count as they come, at most what the answer declares and what was asked for. Messages without content MUST NOT count once they are whole.
- **FR-004** [1, 2]: A server that brings nothing MUST be given up; an incomplete message MUST NOT extend the wait without a limit.
- **FR-005** [3]: After its listing and before anything in it is changed or removed a folder MUST be known to be a folder still - *Delete*, *Change Permissions*, *Change Owner*.
- **FR-006** [4]: Before a move removes the local file, its identity MUST be compared with that of the file that was sent, where the disk tells one.
- **FR-007** [5]: The last comparison of a resumed download MUST read from the open file of the server that then gives the rest.
- **FR-008** [6]: A file whose identity is not known MUST NOT be removed by its name; the user MUST be told where it is.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: All new rows with a slow line end whole; before the change they end with a time-out after 1.1 to 4.2 s.
- **SC-002**: All rows with a server that brings nothing still end. (A server that confirms nothing can have four writes counted first: at just over 100 bytes a second that is about 20 minutes, and *Cancel* ends it at once.)
- **SC-003**: Each exchange of points 3-6 that loses or damages a file before the change leaves it untouched after it.
- **SC-004**: The speed cases of 574 stay within 10 %.
- **SC-005**: The checks of 573, 574 and 575 pass.

## Assumptions

- Assumption (autonomous run): the limits of 575 stay (four time-outs, 100 bytes a second).
- Assumption (autonomous run): no new text for the user is needed; the existing ones say what happened.
- Out of scope: two local files moved over two links that lead to two hard links of one file (the item's seventh finding; SFTP does not tell it).

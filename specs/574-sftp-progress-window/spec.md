# Feature Specification: SFTP - a window with the progress of a transfer

**Feature Branch**: `574-sftp-progress-window`
**Created**: 2027-01-01
**Status**: Draft
**Input**: From backlog item `sftp-window-with-the-progress-of-a-transfer`. "SFTP: a window with the progress of a transfer"

## Clarifications

### Maintainer decisions

- The window shows the percent of the file and of the whole, the speed, the time left and the number of files - it is a smaller piece of work with a large benefit (2027-01-01) - binding
- Only the window is done here; transfers in the background, a queue and several files at once are not part of it (2027-01-01) - binding
- It is done right after the change to libssh, before the other items of Next (2027-01-01) - binding (fulfilled: feature 573 is closed at cc23dfc2d)

### Session 2027-01-01

- Q: Does *Cancel* ask "are you sure", as the program's own Copy does? → A: no, it stops at once, as since feature 573 (autonomous run: item)
- Q: What does a skipped or failed file do to the percent of the whole? → A: the part of it that did not come leaves the total; the percent then may jump forward, never back (autonomous run: item - "skipped and failed files leave the rest right", "nothing goes back")
- Q: What is shown for the whole while the size of a part of it is not known? → A: the amount that has come, without a percent and without a time left (autonomous run: item)
- Q: When does an upload count a byte? → A: when the server has confirmed it, not when it was sent (autonomous run: item)
- Q: Are the folders on the server read before the first file is copied? → A: yes, once, with a text that says so; the transfer uses what was read (autonomous run: item, Approach 3; the cost is measured)
- Q: May the main window be used during a transfer? → A: no, as today and as during the program's own Copy; it is drawn, though, and does not look dead (autonomous run: conservative)
- Q: Does viewing a file (F3) get the new window? → A: no, it keeps its small one (autonomous run: conservative; the item leaves it open)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The user sees how far the transfer is (Priority: P1)

Somebody copies a large file, or several files and folders, between a server and the computer. One window shows the name of the file that is just copied, how much of it
is done, how much of the whole is done, how fast it goes, how long it will take and which file of how many it is. The window stays from the first file to the last.

**Why this priority**: this is what the item asks for; without it a slow transfer cannot be told from a dead one.

**Independent Test**: copy one file of known size over a line of known speed, and a selection of several files and folders, in both directions; compare the numbers with the facts.

**Acceptance Scenarios**:

1. **Given** a file of 20 MB and a line of 3 MB/s, **When** it is downloaded, **Then** both percents grow steadily to 100, the speed shown is near 3 MB/s and the time left falls to zero.
2. **Given** a selection of files and folders, **When** it is copied or moved, **Then** it is always the same window, the number of the file grows from 1 to the count of all files, in folders too.
3. **Given** an upload over a slow line, **When** the data wait on their way, **Then** they are not counted before the server confirmed them.
4. **Given** folders on a slow server, **When** the copy starts, **Then** the window says that folders are being read until the count is known.

---

### User Story 2 - The numbers are true in the awkward cases (Priority: P1)

Files are skipped, fail, grow, are resumed, or have no known size. The numbers of the remaining ones stay right.

**Why this priority**: a wrong percent is worse than none.

**Independent Test**: rules of the counting checked one by one without a server; the same cases driven in the program.

**Acceptance Scenarios**:

1. **Given** a part of a file that is here already, **When** the user resumes it, **Then** the percent of the file starts where the part ends, and the part does not count as speed.
2. **Given** the user skips the largest of three files, **When** the other two are copied, **Then** the whole ends at 100 %.
3. **Given** a file that grew on the server since it was listed, **When** it is copied, **Then** the percent does not pass 100 and the next files are counted right.
4. **Given** a folder that cannot be listed, **When** the copy runs, **Then** no percent of the whole is shown until it is known what it holds or that it fails.
5. **Given** a question the user answers after a minute, **When** the transfer goes on, **Then** the speed is that of the transfer, not that of the minute.

---

### User Story 3 - Cancel works and nothing is frozen (Priority: P1)

The user presses *Cancel*, Esc or the close button, also at a server that stopped answering. The program is free within 1.5 seconds, no half file is under its name. Meanwhile
the window can be moved and its content is drawn.

**Why this priority**: feature 573 has just brought this; the new window must not lose it.

**Independent Test**: the rows of feature 573 for cancel and time-out, pressed in the new window in each of the three ways.

**Acceptance Scenarios**:

1. **Given** a transfer over a slow line, a silent line or a fast one, **When** the user cancels, **Then** the program is free within 1.5 s, and only a line that does not answer loses its connection.
2. **Given** a server that stopped answering, **When** nobody cancels, **Then** the window goes on answering and the one message comes after the time-out.
3. **Given** the window is dragged or held by its title, **When** that takes longer than the time-out, **Then** the transfer goes on.

---

### User Story 4 - Questions and short transfers (Priority: P2)

A question about an existing file and an error appear above the window and can be answered. A transfer shorter than half a second shows no window.

**Independent Test**: an existing target in both directions with a window already shown, and before it is shown; a small file on a fast line.

**Acceptance Scenarios**:

1. **Given** the window is shown, **When** a target exists, **Then** the question lies above the window, is active, and the answer is followed.
2. **Given** a small file and a fast line, **When** it is copied, **Then** no window appears; keys pressed meanwhile are not lost.

---

### User Story 5 - The window fits everybody (Priority: P2)

The window is right in Light and Dark, at every scaling and text size of Windows, and in all eleven languages.

**Independent Test**: the measurement of texts for all languages, text sizes and scalings; a picture in Light and in Dark.

**Acceptance Scenarios**:

1. **Given** any of the languages, **When** the longest text is shown, **Then** it fits its place.
2. **Given** the Dark theme, **When** the window opens, **Then** its title bar, bars and texts are dark.

### Edge Cases

- The connection is lost in the middle; the message appears above the window, once.
- The name of the file is longer than the window, or is not valid text: it is shortened for the eye only.
- Files of zero bytes only: no percent is calculated from zero; the whole ends as done.
- A link to a file: its own size says nothing about the file; the size of the file is taken.
- An upload that has to be sent a second time, in place: the percents do not go back.
- A message of the system, the end of the Windows session or an installer that wants to close the program while the window is there: as during any operation of a plug-in, the program does not close in the middle.
- The keep-alive of the same connection comes due during the transfer: it must not touch the connection that is in use.
- No thread can be made (low memory): the transfer does not start and the user is told. No window can be made: the transfer is stopped as by *Cancel* and the user is told.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Copy and Move from a server and to a server MUST show one window for the whole operation with the name of the current file, percent and bar of the file, percent and bar of the whole, the amount done of the whole amount, the speed, the time left, and the number of the file and the count of files.
- **FR-002**: The window MUST stay the same from its first appearance to the end of the operation.
- **FR-003**: A downloaded byte counts when it has arrived, an uploaded byte when the server has confirmed it.
- **FR-004**: A resumed file MUST start at its offset; the part that was there does not count as speed.
- **FR-005**: What a skipped or failed file still had to bring MUST leave the whole; what a file brings beyond its size MUST be added to it.
- **FR-006**: No percent may pass 100 or go back during one file or during the operation.
- **FR-007**: Where a size is not known, the window MUST show no percent and no time left for what depends on it.
- **FR-008**: The speed MUST be that of the last seconds of work; waiting for an answer of the user does not count.
- **FR-009**: The time left MUST be shown only when the speed is known, and MUST NOT jump at every step.
- **FR-010**: *Cancel*, Esc and closing the window MUST stop the transfer, without another question, as since feature 573: free within 1.5 s, no half file under its name.
- **FR-011**: The window MUST answer the user all the time, also when the server does not; moving or holding it MUST NOT stop the transfer.
- **FR-012**: Questions and messages of the transfer MUST appear above the window and be usable.
- **FR-013**: No window may appear for a transfer that ends within 0.5 s.
- **FR-014**: The transfer MUST NOT be slower than before, with one large file and with many small ones, on a fast line and at 60 ms.
- **FR-015**: Folders on the server MUST be asked for only once; while they are read before the transfer, the window MUST say so and *Cancel* MUST work.
- **FR-016**: During the transfer nothing else of the program may use its connection.
- **FR-017**: What the transfer does with the files (resume, replace, move, temporary files, messages) MUST stay as it is, except that the size of the file behind a link is used where the size of the link was.
- **FR-018**: The window MUST be right in Light and Dark, at every scaling and text size, in all 11 languages.
- **FR-019**: Deleting, changing attributes and owner, and viewing a file keep their small window.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In a transfer over a line of known speed the shown speed is within 25 % of it after 5 seconds, and the percent shown differs from the true share by at most 3 points.
- **SC-002**: In all rows of the probe no percent goes back or over 100, and a finished operation ends with the count of files reached.
- **SC-003**: After a cancel the program is free within 1.5 s in every row of feature 573 and in the new ones.
- **SC-004**: While the server is silent, the window answers within 200 ms.
- **SC-005**: Each of: 200 MB in one file, 500 small files, on a fast line and at 60 ms, in both directions, takes at most 10 % longer than before.
- **SC-006**: A copy that ends within 0.4 s shows no window; one that lasts a second does.
- **SC-007**: Every text fits in all 11 languages at all measured text sizes and scalings.
- **SC-008**: Every row of the probe of feature 573 passes.

## Assumptions

- Assumption (autonomous run): a tree with many folders on a slow line takes as long to read as before; only the order changes (all folders first). The cost is measured.
- Assumption (autonomous run): transferred files may change between the reading of the folders and their turn; the checks that protect the user's data (size asked again before a source is removed, a folder removed only when empty) do not use the older list.
- The public statements about privacy do not change: no new communication, nothing new is stored.

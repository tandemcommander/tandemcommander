# Feature Specification: Copying on disks - no automatic sleep of the computer while an operation works

**Feature Branch**: `579-no-sleep-disk-copy`
**Created**: 2027-01-02
**Status**: Draft
**Input**: From backlog item `no-automatic-sleep-during-copying-on-disks`. "Copying on disks: no automatic sleep of the computer while an operation works".

## Clarifications

### Maintainer decisions

- The program prevents the automatic sleep of the computer also during the ordinary copying on disks. - A long copy left alone has to finish, as a transfer over SFTP does. (2027-01-02) - binding

### Session 2027-01-02

- Q: From when to when is the sleep prevented? → A: from the start of the work until it has ended; not while it is paused, waits in the queue, or any window over the progress window waits for the user (autonomous run: item)
- Q: Is the menu of the *Pause* button, with its *Set Speed Limit* window, such a window? → A: yes. The operation stands still as long as it is open, so a forgotten one must not keep a notebook awake (autonomous run: item, "while it is paused by the user")
- Q: *Cancel* was confirmed, but the last step has not ended, for example on a server that does not answer? → A: the sleep is allowed from the confirmed *Cancel* on. What is left is short, or hangs (autonomous run: item, "however it ends", and as feature 578)
- Q: *Cancel* is pressed and its question is open, and the operation reports an error at the same moment? → A: two windows wait; the sleep stays allowed until both are answered (autonomous run: item)
- Q: An operation waits in the queue, its menu is open, and its turn comes? → A: it works, so the sleep is prevented although the menu is open (autonomous run: item, "while an operation works")
- Q: Operations of a moment, a rename or the delete of one file? → A: they are treated the same; no limit of time (autonomous run: conservative, one rule for all)
- Q: Is the reason visible to the user? → A: no new text; Windows shows an administrator who asks for it the title of the operation in the language of the program, never a path (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A long copy finishes (Priority: P1)

Somebody starts a long copy to another disk or a network drive, leaves, and finds it done.

**Why this priority**: the item's main point.

**Independent Test**: what the program asks of Windows during a copy, a move and a delete is recorded.

**Acceptance Scenarios**:

1. **Given** a copy, move, delete, or a change of attributes or case that works, **When** nobody touches the computer, **Then** it does not go to sleep by itself; the screen may turn off.
2. **Given** the same, **When** the user puts the computer to sleep, closes the lid, or shuts down, **Then** nothing prevents it.
3. **Given** the operation has ended - done, with an error, by *Cancel*, by the end of the program - **Then** the automatic sleep is allowed again.

### User Story 2 - What only waits keeps nothing awake (Priority: P2)

**Why this priority**: a forgotten question or a paused operation must not empty a battery.

**Independent Test**: the same record around a question, a pause, the queue and the question of *Cancel*.

**Acceptance Scenarios**:

1. **Given** a question or an error message, **When** it waits for an answer, **Then** the sleep is allowed; after the answer it is prevented again while the operation works.
2. **Given** *Pause*, **Then** the sleep is allowed until *Resume*.
3. **Given** an operation waiting in the queue, **Then** it prevents nothing until its turn comes.
4. **Given** two operations, **When** one ends or is paused, **Then** the other one still prevents the sleep.

### Edge Cases

- Windows refuses the request: the operation goes on as if nothing happened, without a message.
- The user puts the computer to sleep and wakes it: the operation goes on, and the sleep is prevented again.
- A program that crashes or is killed leaves nothing behind.
- A notebook on battery with *Modern Standby* ends such a request by itself some minutes after the screen went off; this cannot be changed.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: While an operation of the progress window works, the computer MUST NOT go to sleep by itself. The screen may turn off and lock.
- **FR-002**: The user's own sleep, a closed lid, a restart and a shutdown MUST NOT be prevented.
- **FR-003**: The sleep MUST be allowed again when the operation ends, however it ends.
- **FR-004**: The sleep MUST be allowed while the operation is paused, waits in the queue, or any window over the progress window waits for the user.
- **FR-005**: Each operation MUST have a request of its own.
- **FR-006**: A failed request MUST NOT change the operation, and no message is shown.
- **FR-007**: Copying MUST NOT be slower: a fixed number of calls for an operation and for a question, none for a file or a block of data.
- **FR-008**: `CHANGELOG.md` MUST name the change and the limit of *Modern Standby*.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Rows of a probe cover FR-001 and FR-003 to FR-005, pass with the change, and fail with the program before it.
- **SC-002**: The number of requests of a copy does not depend on the number of its files.
- **SC-003**: All existing checks still pass.

## Assumptions

- FTP, packing and unpacking and the other plug-ins are not part of this item; SFTP stays as it is.
- Assumption (autonomous run): a real sleep is not driven on the maintainer's computer; it is a line of the release checklist.
- Assumption (autonomous run): that the screen may turn off and the user's own sleep works follows from the kind of the request (the system only, never the display); it is part of the same line.

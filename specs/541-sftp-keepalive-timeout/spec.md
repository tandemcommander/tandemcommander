# Feature Specification: SFTP keeps the operation time-out with keepalive on

**Feature Branch**: `541-sftp-keepalive-timeout`
**Created**: 2026-12-23
**Status**: Draft
**Input**: User description: "Backlog item sftp-keepalive-interval-shortens-the-operation-time-out (backlog/items/sftp-keepalive-interval-shortens-the-operation-time-out/desc.md) - implement exactly what it describes." From backlog item sftp-keepalive-interval-shortens-the-operation-time-out.

## Background (measured at b43c9849b)

The SFTP plug-in has two times the user sets: the operation time-out (default 30 s) and the keepalive interval
(default 60 s). The wait for a server's answer mixes them. Measured with a test server, keepalive 2 s, time-out 4 s:

- **too early**: an answer that takes 3 s ends with "timed out" after 2.0 s, and the connection counts as lost;
- **never**: a server that sends other messages but not the answer is not timed out in 9 s;
- **never**: an upload to a server that stopped reading is not timed out in 9.4 s and takes 9.4 s of processor time.

Without keepalive the same upload ends on time, but takes a whole processor core until then.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for this batch set the same limits, so the run keeps them

### Session 2026-12-23

- Q: From when is the time-out counted for an operation that moves data? → A: an operation that moves data is ended only where it is ended today; in addition every operation is ended when no file data has moved for the length of the time-out. Counting only from the start on every pass would cut slow transfers that work today (autonomous run: item, "not ended by it more often than today")
- Q: What counts as moved data? → A: bytes of the SFTP channel's data, sent or received, also of a message that is still incomplete. Keepalive messages and their answers, ignored messages, warnings and key exchanges do not count (autonomous run: item, "it always does")
- Q: Does a pass without the answer still use a whole processor core until the time-out? → A: no; the item describes it as part of the fault (autonomous run: item)
- Q: The library has a limit of its own of 60 s for some answers. Does it stay when the user sets a longer time-out? → A: no, only the operation time-out ends a wait; without an operation time-out the limit stays (autonomous run: item)
- Q: Is *Cancel* asked during a single wait as well? → A: no, it is asked between two buffers as today; the time-out now bounds the wait for a dead server (autonomous run: conservative)
- Q: Do the two settings, their defaults or the messages change? → A: no (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A slow server is not reported as lost (Priority: P1)

A user works on a server that needs longer than the keepalive interval for one answer, but less than the time-out.

**Why this priority**: a working connection is thrown away and the operation fails.

**Independent Test**: a server answers one request after a time between the two settings.

**Acceptance Scenarios**:

1. **Given** keepalive shorter than the time-out, **When** an answer comes after the keepalive interval and before the time-out, **Then** the operation succeeds and the connection stays.
2. **Given** the same, **When** the wait lasts for several intervals, **Then** a keepalive message goes out in each of them.
3. **Given** keepalive shorter than the time-out and a slow transfer that moves data all the time, **When** one step of it lasts longer than the time-out, **Then** it goes on, as today.

### User Story 2 - A dead operation ends (Priority: P1)

A user uploads to a server that stops reading, or waits for an answer that never comes.

**Independent Test**: a server stops reading, or sends only other messages, for longer than the time-out.

**Acceptance Scenarios**:

1. **Given** keepalive on, **When** the server stops reading and has sent something not yet read, **Then** the upload ends with the time-out.
2. **Given** keepalive on, **When** the server sends any other messages but never the answer, **Then** the operation ends with the time-out.
3. **Given** either case, **When** the program waits, **Then** it takes practically no processor time.

### Edge Cases

- Keepalive interval equal to, longer than and shorter than the time-out; keepalive off.
- A single message that arrives in small pieces for longer than the time-out.
- A time-out longer than the library's own limit for an answer.
- A very large keepalive interval.
- Disconnecting (a time-out of 2 s) while data still arrives ends as soon as today.
- A key exchange that ends while a keepalive message is sent.

## Requirements *(mandatory)*

- **FR-001**: A wait MUST end with the time-out only when the operation time-out has passed, never because a keepalive message is due.
- **FR-002**: When a keepalive message is due during a wait, it MUST be sent and the wait MUST go on.
- **FR-003**: Every operation in which no file data moves for the length of the time-out MUST end with the time-out, whatever else the server sends or the client has not read.
- **FR-004**: An operation that moves data MUST NOT be ended by the time-out where it is not ended today.
- **FR-005**: A wait for a server that has stopped reading MUST NOT occupy the processor.
- **FR-006**: The library's own limit for one answer MUST NOT end a wait before a longer operation time-out.
- **FR-007**: The regression against the test server MUST have rows for both faults, with the time and the processor time checked, and rows for slow operations that must succeed.
- **FR-008**: The local change of the bundled library MUST be recorded for its next update.

## Success Criteria *(mandatory)*

- **SC-001**: With keepalive 2 s and time-out 4 s an answer after 3 s succeeds in every run.
- **SC-002**: With the same settings every dead operation ends 3 to 7 s after its last data.
- **SC-003**: The processor time of a dead operation is below 10 % of its duration.
- **SC-004**: All 199 existing rows of the regression still pass.

## Assumptions

- Assumption (autonomous run): times are counted in whole seconds, as today; a time-out may come up to a second early.
- Assumption (autonomous run): a server that keeps sending data, however little, is not ended by the time-out where it is not today.
- Scope: the bundled SSH library and its tests; no setting, text or stored value changes.

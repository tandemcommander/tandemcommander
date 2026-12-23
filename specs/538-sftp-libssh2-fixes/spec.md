# Feature Specification: The SFTP plug-in is safe against a hostile server

**Feature Branch**: `538-sftp-libssh2-fixes`
**Created**: 2026-12-23
**Status**: Draft
**Input**: User description: "Backlog item sftp-libssh2-security-fixes-made-after-1-11-1 (backlog/items/sftp-libssh2-security-fixes-made-after-1-11-1/desc.md) - implement exactly what it describes." From backlog item sftp-libssh2-security-fixes-made-after-1-11-1.

## Background (measured at 4d013390c)

The SFTP plug-in uses the bundled library libssh2 1.11.1, still its newest release (October 2024). The library's
development branch holds later fixes of memory faults that no release contains.

Measured with a purpose-written hostile server and a client that detects every access outside a block of memory
(132 rows, 41 not as required - some of those because the row expected the refusal one step later than it came).
The unpatched library, among others:

- crashes during the connection, before the user is asked about the server's key: a packet length of 4 GB minus 16;
  a packet length of 1, 2 or 3; a host key signature with an overlong number; a key exchange list that offers the
  client's own marker name;
- crashes at the login with a key when the server repeats the name of a signature algorithm;
- crashes, or shows foreign memory as the target of a link, when a link reply claims more text than it holds;
- hangs on a server that announces 4 billion extensions;
- accepts a file handle whose length does not fit the reply, and a 1024-bit Diffie-Hellman group;
- leaks memory, or tries to take 4 GB, on several other replies.

Two functional faults show in the same code: a connection fails when the two directions use different ciphers, and
crashes or hangs when a repeated key exchange changes the cipher.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for this batch set the same limits, so the run keeps them

### Session 2026-12-23

- Q: Is the development version of the library vendored? → A: no; no newer release exists, so single fixes are taken over as recorded local patches (autonomous run: item)
- Q: Which later fixes are taken over? → A: those in code the plug-in can reach, with or without an advisory; the others are listed with the reason (autonomous run: item)
- Q: Does the order of the offered ciphers change? → A: no; the item calls it a further layer and no substitute, the faults are fixed themselves, and a changed order would change what existing servers choose (autonomous run: conservative)
- Q: Is a server refused that offers a Diffie-Hellman group below 2048 bits? → A: yes, as the later library does; the request already names 2048 as the smallest size (autonomous run: item, upstream 22bba2ef / 1ac1ff44)
- Q: What does the user see when a reply is refused? → A: the existing messages for a failed connection or operation; no new text (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Connecting to a hostile server is safe (Priority: P1)

A user connects to a server that is hostile, or to one an attacker on the way pretends to be.

**Why this priority**: the faults come before the user can refuse the server's key and before any login.

**Independent Test**: the hostile server sends each malformed message of the connection and the login.

**Acceptance Scenarios**:

1. **Given** a packet that claims a length near 4 GB or of 1 to 3 bytes, **When** the client connects, **Then** the connection is refused at once and the program goes on.
2. **Given** a malformed key exchange, host key, signature or login message, **When** the client connects, **Then** the same.
3. **Given** a correct server, **When** the user connects with a password, by prompts or with a key, **Then** it works as before.

### User Story 2 - Working on a hostile server is safe (Priority: P1)

**Independent Test**: after a correct login the hostile server malforms one reply at a time.

**Acceptance Scenarios**:

1. **Given** a link reply that claims more text than it holds, **When** the link is resolved, **Then** it is refused as a protocol error and nothing behind the reply is read.
2. **Given** any other malformed reply of the tested ones, **When** a folder is listed or a file read or changed, **Then** the operation fails without a crash, an endless loop or lost memory.
3. **Given** a correct reply, **When** the same operation runs, **Then** it works as before.

### User Story 3 - Every later fix is accounted for (Priority: P2)

**Independent Test**: compare the record with the library's history.

**Acceptance Scenarios**:

1. **Given** the library's record of local changes, **When** a developer looks up a later security fix, **Then** it is listed as taken over, with its origin, or as not reachable, with the reason.

### Edge Cases

- The connection ends inside a packet or inside a reply.
- The two directions use different ciphers; the server repeats the key exchange with another cipher.
- A reply that is exactly as long as it claims is accepted.

## Requirements *(mandatory)*

- **FR-001**: Every security fix made in the library after 1.11.1 in code compiled into the plug-in MUST be taken over with its origin recorded, or recorded as not needed with the reason.
- **FR-002**: A packet whose length is above the library's limit or too short for its cipher MUST be refused before its content is used.
- **FR-003**: A link or real-path reply whose length does not fit the received packet MUST be refused as a protocol error; nothing behind the packet may be read.
- **FR-004**: Every other length and count a server sends in a message the plug-in can receive MUST be checked against the received data.
- **FR-005**: A refused message MUST NOT lead to a crash, an endless loop, a second release of memory or a leak.
- **FR-006**: Correct servers MUST work as before, with every key exchange, cipher and login method offered today.
- **FR-007**: A regression next to the existing hostile-server test MUST cover the large and the short length and every case a test server can produce, and MUST fail against the unpatched library.

## Success Criteria *(mandatory)*

- **SC-001**: Every row of the new regression passes; against the unpatched library the rows named in *Background* fail.
- **SC-002**: The existing tests - hostile open, key login, transfer, plug-in rules - pass as before.
- **SC-003**: The record covers 100 % of the later commits that touch compiled files.

## Assumptions

- Assumption (autonomous run): a fix that concerns only functions the plug-in never calls is not taken over; it is recorded with that reason.
- Assumption (autonomous run): plain improvements of the library (new algorithms, renamed functions) are out of scope.
- Assumption (autonomous run): two functional faults in the same lines (different ciphers per direction, cipher change at a repeated key exchange) belong to the feature, because a server triggers them and the second one crashes.

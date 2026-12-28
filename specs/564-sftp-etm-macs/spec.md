# Feature Specification: SFTP connects to a server that offers only ETM MACs

**Feature Branch**: `564-sftp-etm-macs`
**Created**: 2026-12-28
**Status**: Draft
**Input**: User description: "Backlog item sftp-cannot-connect-to-a-server-that-offers-only-etm-macs (backlog/items/sftp-cannot-connect-to-a-server-that-offers-only-etm-macs/desc.md) - implement exactly what it describes." From backlog item sftp-cannot-connect-to-a-server-that-offers-only-etm-macs. GitHub issue #46.

## Background (measured at bf01a7fff)

An SSH connection protects every packet with a message authentication code (MAC). Hardened servers allow only the newer kind, "encrypt-then-MAC" (ETM). The SFTP
plug-in does not offer it, although the bundled library can do it.

- A server with exactly the three MACs of the issue is refused with "Unable to exchange encryption keys", with AES-CTR and with chacha20-poly1305 - both the test
  server and a real OpenSSH 9.6. The same OpenSSH with `hmac-sha2-256` added is accepted in all three cipher settings measured.
- With chacha20-poly1305 the OpenSSH server itself agrees (that cipher needs no MAC); it is our side that insists on a common MAC and gives up.
- The same text is shown whether the two sides differ in the key exchange, the host key, the cipher or the MAC.
- The regression suite of the SFTP connection passes with 222 of 222 rows; no row of it uses an ETM MAC.

## Clarifications

### Maintainer decisions

None: the item has no `## Decisions` section. (The answer in the issue - the two ETM MACs come in the next version, AES-GCM is not solved yet - is followed.)

### Session 2026-12-28

- Q: In which order are the four MACs offered? → A: the two ordinary ones first, the ETM ones last: what is agreed with every server that works today stays the same (autonomous run: item)
- Q: What does the message say about the server's offer? → A: only the kind of algorithm, in a fixed text; nothing the server sent is shown (autonomous run: item)
- Q: Two kinds have nothing in common at once - which one is named? → A: the first in the order in which they are agreed: key exchange, host key, cipher, MAC, compression (autonomous run: conservative)
- Q: Is a text needed for compression, the fifth kind, which the item does not name? → A: yes, the same kind of text; otherwise that one case would keep a message that says nothing (autonomous run: conservative)
- Q: And for a list of the server that is damaged? → A: the text stays as it was, "Unable to exchange encryption keys" (autonomous run: conservative)
- Q: Does a cipher with its own protection still need a common MAC? → A: yes, as today; not asked for, it would help only servers with chacha20-poly1305 and nothing but UMAC, and it changes the negotiation (autonomous run: conservative)
- Q: The renewal of keys during a session fails at once and the library says nothing, so the user waits for the time-out (found by the analysis, severity 2) - left alone? → A: corrected here with a test, as the rule for findings of severity 5 or less asks; if it cannot be done without harm to the other rows, it is left out and recorded (autonomous run: rule)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Work with a hardened server (Priority: P1)

A user opens a connection to a server that allows only ETM MACs, lists a folder, uploads and downloads files.

**Why this priority**: today nothing in the program helps; only a change of the server does.

**Independent Test**: an OpenSSH server set exactly as in the issue; listing, upload and download with a compared content.

**Acceptance Scenarios**:

1. **Given** a server with the three MACs of the issue and an AES-CTR cipher, **When** the user connects, **Then** the folder is shown and files go both ways unchanged.
2. **Given** the same server with chacha20-poly1305, **When** the user connects, **Then** the same.
3. **Given** a server that renews the keys again and again during a transfer, **When** a file of 50 MB is sent and fetched, **Then** its content is right.
4. **Given** only one of the two ETM MACs is allowed, **When** the user connects, **Then** the same, by password and by key.

### User Story 2 - Nothing changes for other servers (Priority: P1)

**Why this priority**: every connection of today's users goes through the changed list.

**Independent Test**: a server that offers all four MACs; the algorithms agreed on are compared with those of 0.7.0.

**Acceptance Scenarios**:

1. **Given** a server that offers the ordinary MACs, with or without the ETM ones, in any order, **When** the user connects, **Then** key exchange, host key, cipher and MAC are the same as in 0.7.0.

### User Story 3 - A message that says what is missing (Priority: P2)

**Why this priority**: some hardened servers will still be refused (only AES-GCM, only Ed25519 ...); the user or the administrator then has to know what to change.

**Independent Test**: four servers, each with one kind of algorithm the program does not know.

**Acceptance Scenarios**:

1. **Given** a server with nothing in common in one kind, **When** the user connects, **Then** the message names the kind: key exchange method, host key type, cipher, or MAC.
2. **Given** a hostile server that puts any text into its lists, **When** the user connects, **Then** nothing of it is in the message.

### User Story 4 - ETM is as safe as the rest (Priority: P1)

**Why this priority**: the ETM code of the library had memory faults (corrected in feature 538) that no server could reach until now.

**Independent Test**: a hostile server sends damaged, cut and falsely signed ETM packets to a client that notices every wrong access to memory.

**Acceptance Scenarios**:

1. **Given** an ETM packet with a wrong length, padding or MAC, or one that is cut off, **When** it arrives, **Then** the connection ends without a crash, a leak or a wrong access.
2. **Given** the MAC of a received packet cannot be computed (no memory), **When** the packet carries a MAC of zeros, **Then** it is refused - with the ordinary MACs too.

### Edge Cases

- The keys are renewed with a change between ETM, an ordinary MAC and chacha20-poly1305, also different in each direction.
- Every byte of a packet arrives on its own, or a renewal arrives together with half of the next packet.
- The server uses the strict key exchange, also with renewals.
- A renewal offers nothing in common: the operation ends at once with the reason, not with a time-out.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The plug-in MUST offer `hmac-sha2-256-etm@openssh.com` and `hmac-sha2-512-etm@openssh.com` in both directions, after the two MACs it offers today.
- **FR-002**: Listing, upload and download MUST work with each of the two, with AES-CTR of 128, 192 and 256 bits, and with chacha20-poly1305 on a server that offers only ETM MACs, also across renewals of the keys.
- **FR-003**: With a server that offers `hmac-sha2-256` or `hmac-sha2-512` the agreed algorithms MUST be those of 0.7.0.
- **FR-004**: When the negotiation fails, the message MUST name the first kind with nothing in common: key exchange, host key, cipher, MAC, compression.
- **FR-005**: The message MUST be a fixed text; nothing the server sent may appear in it.
- **FR-006**: A received packet MUST be refused when its MAC could not be computed.
- **FR-007**: A renewal of the keys that fails MUST end the running operation at once with its reason.
- **FR-008**: The regression suite MUST cover ETM (transfers, renewals and changes, strict key exchange, damaged packets, the messages) and MUST have a mode that runs all of its rows with a server that offers one chosen MAC only.
- **FR-009**: The plug-in and the test client MUST take the lists of algorithms from one place.
- **FR-010**: The change log MUST name issue #46; the changes of the bundled library MUST be described in its `readme.txt`.

## Success Criteria *(mandatory)*

- **SC-001**: A real OpenSSH server with exactly the MACs of the issue is connected to in 100 % of the attempts, with AES-CTR and with chacha20-poly1305 (before: 0 %).
- **SC-002**: Files of 50 MB arrive unchanged in both directions while the keys are renewed at least 25 times, with every ETM MAC and cipher, by password and by key.
- **SC-003**: All rows of the regression suite pass with the ordinary MAC and with each ETM MAC alone; no row ends with a crash, a leak or a wrong access to memory.
- **SC-004**: Each of the four kinds of failed negotiation gives a message of its own.
- **SC-005**: The program itself, with the plug-in, shows a folder of the server of the issue; the version before shows the error.

## Assumptions

- Assumption (autonomous run): texts of the library stay English in every language, as today; no text of the program changes.
- Assumption (autonomous run): UMAC, AES-GCM, Ed25519 and Curve25519 are out of scope (item); a server that allows nothing else is still refused, with a message that says why.
- Assumption (autonomous run): the algorithms used are not network communication of a new kind; `PRIVACY.md` lists no MACs (checked in the plan) and does not change.

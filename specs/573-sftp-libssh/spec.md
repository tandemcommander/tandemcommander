# Feature Specification: SFTP - another SSH library, and the post-quantum key exchange

**Feature Branch**: `573-sftp-libssh`
**Created**: 2027-01-01
**Status**: Draft
**Input**: From backlog item `sftp-replace-libssh2-with-libssh-and-post-quantum-exchange`. "SFTP: replace libssh2 with libssh, with the post-quantum key exchange"

The names of the two libraries stand here because the maintainer decided on them; they are the subject of the feature, not a choice of its design.

## Clarifications

### Maintainer decisions

- The SFTP plug-in changes from libssh2 to libssh - libssh2 makes hardly any releases and we do not want to keep rewriting it (2027-01-01) - binding
- The post-quantum key exchange is part of this change and replaces the separate item (2027-01-01) - binding
- It is done right after the SFTP plug-in with OpenSSL is finished (2027-01-01) - binding (fulfilled: feature 572 is closed at 026cb28dd)

### Session 2027-01-01

- Q: What ends the connection when the user cancels: every cancel, or only one that meets a server that does not answer? → A: only the latter; the server gets about 0.7 s to finish the request that is on its way, then the connection is given up (autonomous run: conservative - today a cancel between two parts of a transfer keeps the connection)
- Q: What counts as an answer, so that the time-out starts again? → A: data of the channel that arrive, parts of a packet that is not complete yet, and bytes the server takes from us; messages that mean nothing for the request (ignore, keepalive answers, warnings) do not count (autonomous run: item - the rows of the hostile suite of 541 say so)
- Q: May an error text that comes from the SSH library change? → A: yes, the plug-in's own texts stay (autonomous run: conservative)
- Q: Which release of libssh? → A: 0.12.2 of 2026-07-28, the newest on the day of the work (autonomous run: item)
- Q: What happens to the texts that tell why no common algorithm was found (feature 564)? → A: they stay, in the same words: the plug-in makes them from the kind of algorithm the library names (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Everything that works today goes on working (Priority: P1)

Somebody who has connected to their servers with version 0.8.0 or with today's development version opens the same bookmarks after the update. The server is known, the login
succeeds in the same way, the files are listed, copied, renamed and deleted as before, and nothing takes longer.

**Why this priority**: the change is invisible by intention; a server or a key that stops working is the only thing most users could ever notice.

**Independent Test**: the matrix of servers, algorithms and key files of feature 572, the suite with the hostile server, the program itself with an entry stored by 0.8.0.

**Acceptance Scenarios**:

1. **Given** a server whose key version 0.8.0 stored, **When** the user connects, **Then** no question about the key appears.
2. **Given** any server, algorithm or key file of the matrix of 572, **When** the user connects, **Then** the result is the same as with 572, also for an RSA key at a server that does not say which signatures it knows.
3. **Given** a login with a password, questions of the server, a key, or several steps, **When** the user logs in, **Then** it ends as with 572.
4. **Given** a transfer of a big file, **When** it is compared with 572, **Then** it is not slower.

---

### User Story 2 - A recorded connection stays secret (Priority: P1)

Somebody connects to a server that offers the post-quantum key exchange. The connection uses it without any setting, so a recording of it made today cannot be read later with a large quantum computer.

**Why this priority**: it is the new thing the user gets, and the maintainer decided that it belongs to this change.

**Independent Test**: a server that has the exchange, one that has only it, one that does not have it, and servers that answer it wrongly.

**Acceptance Scenarios**:

1. **Given** a server that offers the post-quantum exchange, **When** the user connects, **Then** the connection is made with it, also when the keys are renewed later.
2. **Given** a server without it, **When** the user connects, **Then** the exchange is the same as before.
3. **Given** a server that answers the exchange with a damaged, short, long or empty value, **When** the user connects or the keys are renewed during a transfer, **Then** the connection ends with a message.
4. **Given** a real OpenSSH server, **When** 1,500 connections are made one after another, **Then** none of them fails.

---

### User Story 3 - No file is lost by a rename (Priority: P1)

Somebody renames a file on the server to a name that exists already. The existing file stays unless they have agreed to replace it.

**Why this priority**: the new library replaces the file without a word; that would be a loss of data.

**Independent Test**: renames onto an existing file with a server that can replace files by a rename and with one that cannot, with and without the user's agreement.

**Acceptance Scenarios**:

1. **Given** a server of either kind and an existing target, **When** the user has not agreed, **Then** the rename is refused and both files are as they were.
2. **Given** the user agreed and the server can replace, **When** the file is renamed, **Then** the target holds the new content.

---

### User Story 4 - Cancel works at once, and a dead server does not hold the program (Priority: P1)

Somebody presses Cancel while a server does not answer. The program is free again within about a second. When nobody cancels, the wait ends after the time-out the user has set, not after several of them.

**Why this priority**: today the wait may take the whole time-out, 30 seconds by default, in which the program does not react.

**Independent Test**: a server that goes silent while connecting, in the login, in a listing, in a download and in an upload; the time from Cancel to the end is measured in the program.

**Acceptance Scenarios**:

1. **Given** a server that went silent in any of these places, **When** the user cancels, **Then** the operation ends within about a second.
2. **Given** the same server and no cancel, **When** the time-out of the user has passed, **Then** the operation ends with a message, in an upload too.
3. **Given** a slow server that keeps sending or taking data, **When** an operation takes longer than the time-out, **Then** it is not ended.
4. **Given** a server that answers, **When** the user cancels a transfer, **Then** the transfer stops and the connection stays usable.

---

### User Story 5 - A hostile server or key file does no harm (Priority: P1)

Somebody connects to a server that sends malformed data, or opens a key file made to keep the program busy for hours. The program refuses it, stays alive and keeps no memory.

**Why this priority**: the library reads data of strangers; features 538, 564 and 572 brought the plug-in to this state and it must not be lost.

**Independent Test**: the server side of the hostile suite against the new client in all its modes; key files with absurd costs.

**Acceptance Scenarios**:

1. **Given** any row of the hostile suite, **When** it runs against the new client, **Then** there is no crash, no endless wait, no lost memory and no wrong acceptance.
2. **Given** an encrypted key file whose passphrase would cost minutes or hours, **When** the user logs in with it, **Then** it is refused at once.

---

### User Story 6 - Security fixes arrive by an update, not by our own rewriting (Priority: P2)

The maintainer takes a new release of the library by replacing its files; the few changes of our own are in named places and each has a test.

**Why this priority**: this is the reason for the change, but no user sees it directly.

**Independent Test**: the tree is compared with the release; every difference is one of the named changes.

**Acceptance Scenarios**:

1. **Given** the archive of the release, **When** the tree is compared with it, **Then** every difference belongs to a named change described in the library's `readme.txt`.
2. **Given** a fresh clone, **When** the program is built, **Then** it needs no tool and no download beyond those needed today.

### Edge Cases

- The server closes the connection, or sends a goodbye message, in the middle of an operation; the panel is closed while an upload waits; the memory used by the session is released in every case.
- Several panels are connected at once, one of them stalls: the others go on.
- The plug-in is unloaded and loaded again while the program runs.
- The keys are renewed while requests are on their way in both directions.
- The user needs longer for an answer in the login than the time-out.
- An operation is cancelled while the server is just being asked to replace a file: nothing that is not confirmed is taken for done.
- A server sends a listing with names that are empty, longer than allowed or not in UTF-8.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The plug-in MUST use the newest release of libssh, linked statically; libssh2 MUST be gone from the sources, the licence notices, the list of components and the version checks.
- **FR-002**: Every row of the key and algorithm matrix of feature 572 MUST give the same result.
- **FR-003**: Logins with a password, with questions of the server, with a key and in several steps MUST end as with 572, including the messages.
- **FR-004**: A server whose key version 0.8.0 stored MUST be recognized without a question.
- **FR-005**: `mlkem768x25519-sha256` MUST be agreed with every server that offers it; with others the exchange MUST be the same as before. The plug-in MUST NOT offer another new algorithm.
- **FR-006**: A malformed, short, long or wrong answer of the exchange MUST end the connection with a message, also when the keys are renewed.
- **FR-007**: A rename MUST NOT replace an existing file unless the user agreed, whatever the server supports.
- **FR-008**: Cancel MUST end a wait for a server within about a second in connecting, the login, listing and both directions of a transfer. A server that answers within 0.7 s after the cancel MUST keep its connection.
- **FR-009**: An operation whose server has stopped answering MUST end after the time-out set by the user, once; one that goes on slowly MUST NOT be ended by it. Going on means: data of the channel or a part of a packet arrives, or the server takes
  bytes from us; other messages do not count.
- **FR-010**: The server side of the hostile suite MUST run against the new client, in all its MAC and GCM modes, without a crash, an endless wait, a leak or a wrong acceptance.
- **FR-011**: A key file whose cost is over the limits of feature 572 MUST be refused before the work begins, in all its forms.
- **FR-012**: No signature with SHA-1 MUST ever be made or asked for; the weak algorithms not offered today MUST stay out.
- **FR-013**: The library MUST NOT read a list of known hosts, a configuration file or the environment, MUST NOT write a file and MUST NOT start a program.
- **FR-014**: Several sessions at once, a slow line and the unload of the plug-in MUST be tested; the Debug build MUST report no leak.
- **FR-015**: A transfer MUST NOT be slower than with 572, measured in the program as SC-006 says.
- **FR-016**: Passwords, answers and keys MUST be wiped from memory when they are released, as today.
- **FR-017**: `PRIVACY.md` MUST name the new identification of the program to servers; `CHANGELOG.md` and `README.md` MUST name the post-quantum exchange and say that it protects recorded connections, not the login.
- **FR-018**: The own changes of the library MUST be few, each in a named place, listed in its `readme.txt` with the test that proves it.

### Key Entities

- **Stored host key**: what version 0.8.0 and later keep of a server; unchanged.
- **Session**: one connection with its time-out, its cancel and its reason of a failure.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: All rows of the matrix of 572 (50) pass, and the new rows for the post-quantum exchange.
- **SC-002**: 1,500 connections in a row to a real server with the post-quantum exchange: 0 failures.
- **SC-003**: From Cancel to the end of the operation: at most 1.5 s in each place, measured in the program.
- **SC-004**: With a time-out of N seconds a stopped server ends an operation within N + 2 s, an upload included.
- **SC-005**: All rows of the hostile suite pass in all its runs; a row whose expectation had to change is listed with the reason.
- **SC-006**: A 200 MB transfer in both directions takes at most 10 % longer than with 572, on a fast line and on one with a delay.
- **SC-007**: No block of memory is reported as lost at the end of the Debug build after connecting, working, disconnecting and unloading.

## Assumptions

- Assumption (autonomous run): the texts of the errors that come from the library itself (in brackets after "connection lost", or after "handshake failed") may change; those of the plug-in do not.
- Assumption (autonomous run): a message of the hostile suite that only libssh2 asks for (an unsigned question before the signature) is no defect when it is missing.
- Assumption (autonomous run): the change of `PRIVACY.md` and `README.md` is the one the item itself asks for; no other public claim changes.
- The maintainer publishes; the run does not push.
- Real servers are a local OpenSSH in a container; servers of other makers are a check for a person.

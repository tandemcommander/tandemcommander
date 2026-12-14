# Feature Specification: SFTP - the approved host key is the only key a later round accepts

**Feature Branch**: `487-sftp-hostkey-approval`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item sftp-an-accepted-host-key-is-not-the-key-the-retry-checks - implement exactly what it describes." From backlog item sftp-an-accepted-host-key-is-not-the-key-the-retry-checks.

## Clarifications

### Maintainer decisions

The item has no `## Decisions` section: none.

### Session 2026-12-14 (autonomous run)

- Q: When a later round of the same connect presents a key other than the one the user approved, does the plug-in ask again or fail? → A: It asks again, with the warning ("host key has changed") variant of the existing dialog, the approved key's fingerprint shown as the previous one; the user's answer replaces the approval (Trust / Accept stores the new key, Once approves it for this connect, Abort ends the connect with the existing "not accepted" message). No new UI text. (autonomous run: item - *Expected* allows "brings the question back or fails"; conservative - the strongest existing warning, nothing is sent to the new key without a new decision, no new strings.)
- Q: What identifies the approved key? → A: The exact host key blob (its base64 form, compared byte for byte), the host name exactly as the connect used it, and the port. A fingerprint is never the identity. (autonomous run: item)
- Q: How long does an approval last? → A: Until the end of the one connect (all its rounds: the host-key round, passphrase retries, the password fallback). A new connect or a reconnect starts with no approval: *Once* asks again, *Trust* is satisfied by the store as before. (autonomous run: item - *Once* compares with the remembered key; conservative - existing behaviour for every new connect)
- Q: Does the session log say that a later round presented a key other than the approved one? → A: Yes, one English line in the SFTP session log (the log is not translated), naming the new fingerprint and the approved one, before the question. (autonomous run: conservative - the existing log already records every host-key decision)
- Q: Where does the rule live? → A: A header-only pure rule under `src/common/` (`salsshhostkey.h`) with `saltests` checks, used by the SFTP plug-in. (autonomous run: rule - CLAUDE.md *Working method*, pure decisions in a header with saltests checks; header-only for plug-ins)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A swapped key never receives the credentials (Priority: P1)

A user connects to an SFTP server whose key is unknown (or changed), checks the fingerprint the
dialog shows and answers *Connect Once* or *Trust and Store*. The plug-in then opens a new
connection for the next round (the login). If that new connection presents a different key - an
active man-in-the-middle relayed the first round to the real server and answers the second itself -
the plug-in must not send the password or the key authentication to it: the user is asked again,
warned that the key changed, and seeing the new fingerprint.

**Why this priority**: it is the defect: today the credentials go to the second key without any question.

**Independent Test**: a test server presents key A on its first connection and key B on every later
one; the user answers Once (or Trust) on A. Passes when the server never receives the password on a
connection with key B and a second dialog showing B (the warning variant) appears.

**Acceptance Scenarios**:

1. **Given** an unknown key A approved with *Once*, **When** the next round presents key B, **Then** no credentials are sent on that connection and the host-key warning shows B's fingerprint with A's as the previous one.
2. **Given** an unknown key A approved with *Trust and Store*, **When** the next round presents key B, **Then** no credentials are sent and the warning (B differs from the stored A) is shown.
3. **Given** the second question, **When** the user aborts, **Then** the connect ends with the existing "host key was not accepted" message and nothing was sent to B.

---

### User Story 2 - An unchanged server connects as before (Priority: P1)

The ordinary case must not change: a server that presents the same key on every round connects
after one question (Once or Trust), the passphrase and password retry rounds included, with no
extra dialog.

**Why this priority**: every first connection to a new server goes this way.

**Independent Test**: the test server presents key A always; one dialog, Once or Trust, the
connection is established, the password reaches key A.

**Acceptance Scenarios**:

1. **Given** a server with one key, **When** the user answers Once, **Then** exactly one host-key dialog appears and the connection is established.
2. **Given** a server with one key, **When** the user answers Trust, **Then** exactly one dialog appears, the key is stored, and the next connect asks nothing.

---

### User Story 3 - A user who approves the new key too can go on (Priority: P2)

When the second question appears and the user approves the new key as well (deliberately), the
connect goes on with that key; asking again ends there.

**Independent Test**: key A then B; Once on A, Once on B: two dialogs, the connection is established, the password reaches B only after B was approved.

**Acceptance Scenarios**:

1. **Given** the second question for key B, **When** the user answers Once, **Then** the connect continues and later rounds that present B are accepted without another question.

### Edge Cases

- A server that alternates keys on every connection: each different key brings the question back; the connect ends at its existing round limit or at the user's abort - never with credentials sent to an unapproved key.
- The trust store cannot record the key (out of memory): the approval still covers the exact key for this connect, nothing else.
- A reconnect after a dropped connection starts a new connect: an approval made with *Once* is not carried over (unchanged behaviour).
- No fingerprint can be computed: refused as today, before any question.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: An approval (*Once* or *Trust*) MUST be bound to the exact host key blob, host and port the user was shown.
- **FR-002**: A later round of the same connect MUST accept without a question only a key that the trust store matches exactly or that equals the approved key for the same host and port.
- **FR-003**: Any other key MUST bring the question back in its warning variant, showing the new key's fingerprint and the approved (or stored) one as the previous one, before any credentials are sent on that connection.
- **FR-004**: The user's answer to that question MUST replace the approval (Trust / Accept stores the new key and approves it; Once approves it; Abort ends the connect with the existing message).
- **FR-005**: A new connect or reconnect MUST start without any approval.
- **FR-006**: The decision whether an approval covers a presented key MUST be a pure rule with unit checks (NULL / empty approval, other host, other port, other key, a prefix of the key, the same key).
- **FR-007**: No new UI text; the existing dialog and messages are reused.
- **FR-008**: The session log MUST record a later round whose key differs from the approved one (both fingerprints) before the question.

### Key Entities

- **Approval**: the host-key blob, host and port the user approved during the current connect; empty at its start.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the probe with a server that swaps its key after the first connection, the number of passwords received on the swapped key is 0 for both *Once* and *Trust* (before: 1 each).
- **SC-002**: In the same probe the second key brings exactly one more question (warning variant) before anything is sent.
- **SC-003**: A server with one key still connects with exactly one question (Once and Trust rows).
- **SC-004**: All unit checks of the approval rule pass; with the rule weakened to "any key" they fail.

## Assumptions

- Assumption (autonomous run): the probe's paramiko test server on 127.0.0.1 stands for the man-in-the-middle; a real attacker on another machine is not needed to show the rule.
- Assumption (autonomous run): the host-key blob size limit of the dialog data (4096 base64 characters) is not reachable with the key types the plug-in accepts (ECDSA, RSA up to 16384 bits); the approval nevertheless keeps the whole blob, not the dialog's copy.
- The FTP plug-in's certificate handling is out of scope.

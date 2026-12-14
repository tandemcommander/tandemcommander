# Feature Specification: SFTP no longer frees a server's reply twice when an open fails after an OK status (CVE-2026-66032)

**Feature Branch**: `476-sftp-open-double-free`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item sftp-libssh2-frees-a-server-reply-twice-cve-2026-66032 - implement exactly what it describes." From backlog item sftp-libssh2-frees-a-server-reply-twice-cve-2026-66032.

## Clarifications

### Session 2026-12-14

- Q: Apply the upstream one-line fix as a local patch, or vendor a newer libssh2 release? → A: The one-line fix as a recorded local patch ("Tandem Commander local patch (feature 476)" in `sftp.c`, a line in `readme.txt` *Local patches* naming CVE-2026-66032 and upstream commit 5e477614); the update of the whole library stays the related item `update-vendored-zlib-sqlite-libssh2` (autonomous run: item - *Notes*: "the urgent part of the libssh2 update and should land on its own, first"; conservative - one line instead of a new library with every local patch re-applied).
- Q: Which hostile-server reply proves the defect, given that "STATUS FX_OK then disconnect" did not reach the second free on loopback at the unpatched tree? → A: Both are rows of the regression: `okbad` (STATUS FX_OK and, in the same send, an invalid SFTP header - the wait for the HANDLE fails with an error other than EAGAIN / BUFFER_TOO_SMALL, the CVE's exact condition) reproduces the second free deterministically and is the before / after proof; `okdrop` (STATUS FX_OK, then the connection ends - the item's wording) must give a clean failure with a sound heap before and after (autonomous run: item - *Expected* names a "test server ... clean error and no heap corruption"; measured at 44e46444, fix-log).
- Q: How is "no heap corruption" detected? → A: A tracking allocator passed to the library: every block the library frees must be a live block it allocated; anything else is reported and never handed to the C runtime; plus the Debug CRT heap check and a leak count at the end of every row (autonomous run: item - "Debug CRT heap check or AppVerifier"; a tracker turns a double free into a deterministic FAIL line instead of a heap assertion or silent corruption).

- Q: Does the fix cover only `sftp_open()`, or every place of the vendored SFTP code that frees a reply and then waits for another packet into the same pointer? → A: Every such place is checked; a search of `sftp.c` for a free of the reply followed within a few lines by a wait into the same pointer finds only the `sftp_open()` site (measured at 44e46444), so the change stays the one line; the check is recorded in `fix-log.md` (autonomous run: recommended - the same defect class elsewhere would be the same CVE in another request).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A hostile SFTP server cannot corrupt the program's heap through an open (Priority: P1)

A user connects to an SFTP server (any server: a malicious one accepts any login) and lists a folder, or views, copies or moves a file. The server answers the open request with an "OK" status instead of a handle and then fails the wait for the handle (the connection ends, or the next packet is invalid).

**Why this priority**: The defect of the item: a double free of a server reply inside the main process - heap corruption chosen by an untrusted server, in the shipped default configuration (severity 8).

**Independent Test**: The regression harness `src/plugins/sftp/test/run_hostile_open.cmd`: the vendored library compiled with a client that opens a folder and a file against a hostile server; every row PASS, no double free.

**Acceptance Scenarios**:

1. **Given** a server that answers OPENDIR with STATUS FX_OK followed by an invalid packet, **When** the folder is listed, **Then** the open fails with a protocol error and the library frees the reply exactly once.
2. **Given** the same answer to OPEN (a file read), **When** the file is opened, **Then** the same.
3. **Given** a server that answers OPEN / OPENDIR with STATUS FX_OK and then ends the connection, **When** the same, **Then** a clean error and a sound heap (on loopback the failure comes before the FX_OK branch - measured, fix-log; scenarios 1 and 2 are the reproduction).

---

### User Story 2 - Real servers keep working (Priority: P1)

A server that answers OPEN with STATUS FX_OK and then the real HANDLE (a quirk the library tolerates), and a server that refuses an open with an error status, behave as before.

**Why this priority**: The fix must not break the tolerated quirk or the ordinary refusal.

**Independent Test**: The control rows `okhandle` (the open succeeds, the handle closes) and `nofile` (a clean failure with the server's status code) of the same harness; the sftp plug-in builds.

**Acceptance Scenarios**:

1. **Given** STATUS FX_OK followed by HANDLE, **When** a folder or file is opened, **Then** a handle is returned.
2. **Given** STATUS FX_NO_SUCH_FILE, **When** the same, **Then** the open fails and the status code is reported.

---

### Edge Cases

- The wait for the HANDLE returns EAGAIN (the blocking session re-enters the open): unchanged, the reply is freed once.
- The wait returns BUFFER_TOO_SMALL: the new (too small) packet is freed once, unchanged.
- The wait fails without delivering a packet (any other error): the reply is not freed again; the open fails with "Failed opening remote file".

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: After the library frees the STATUS FX_OK reply of an open, it MUST NOT free that reply again on any later path of the same open.
- **FR-002**: An open whose wait for the HANDLE fails after an FX_OK status MUST fail with a protocol error and leave the heap sound (no block freed twice, none leaked).
- **FR-003**: An open answered with STATUS FX_OK and then a HANDLE MUST still succeed; an open answered with an error status MUST still fail with that status.
- **FR-004**: The change MUST be recorded as a local patch of the vendored library (marked in the source, listed in the vendored tree's readme with the CVE and the upstream commit), so a future update re-applies or drops it knowingly.
- **FR-005**: A regression test MUST reproduce the double free on the unpatched tree (a negative control) and pass on the patched one; it MUST be runnable again by a developer from the repository.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The hostile-server regression passes every row (8 / 8) on the patched tree; on the unpatched tree its two reproducing rows fail with a double free (6 / 8).
- **SC-002**: Zero blocks freed twice and zero blocks leaked across all rows.
- **SC-003**: The program and every plug-in build; the encoding guard reports no finding.

## Assumptions

- Assumption (autonomous run): the plug-in's own code needs no change - every caller already treats a failed open (NULL handle) as an error, and the session-level dead-transport handling of feature 140 applies unchanged.
- Assumption (autonomous run): a GUI probe of the plug-in is not needed - the defect and the fix are entirely inside the vendored library's `sftp_open()`, which the regression compiles from the same sources with the plug-in's own compile settings; the plug-in uses default allocators, which the tracker wraps without changing behaviour.
- Other libssh2 advisories and the library update are the related items `update-vendored-zlib-sqlite-libssh2` and `sbom-and-vendored-cve-check-per-release`.

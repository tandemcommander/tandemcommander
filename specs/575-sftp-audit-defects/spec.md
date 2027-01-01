# Feature Specification: SFTP - the defects found by the audit

**Feature Branch**: `575-sftp-audit-defects`
**Created**: 2027-01-01
**Status**: Draft
**Input**: From backlog item `sftp-defects-found-by-the-audit-of-libssh-openssl-and-window`. "SFTP: defects found by the audit of libssh, OpenSSL and the transfer window". The numbers in brackets are the points of that item (1-28).

## Clarifications

### Maintainer decisions

None in the item. Its notes bind the run: one item, not split; order data, security, the rest; changes of the library as files of their own in `patches/`; the lists of algorithms stay.

### Session 2027-01-01

- Q: When are the two parts compared, before the question of resuming or after it? → A: before; only two parts that fit together are offered to be joined, others get the ordinary question of overwriting (autonomous run: item 1)
- Q: Which answer is the default of the question of resuming? → A: *Cancel* = leave the file; continuing changes the local file and overwriting replaces it (autonomous run: item 1, conservative)
- Q: Does "overwrite all" answer the question of resuming? → A: no, the question stays; only "skip all" covers it (autonomous run: item 20 names the skipping only, conservative)
- Q: A target was already written by this operation, or a second folder would be merged into the first: a question or a refusal? → A: the second is left out, its source stays, the user is told; copying and moving alike (autonomous run: item 6, 7)
- Q: What happens to the alternate streams of a local file in a move to the server? → A: the user is asked before the local file is removed, with the names of the streams; without a *Yes* the local file stays. Streams that only say where a file came from do not count, as in the program's own move (autonomous run: item 9)
- Q: Where are the limits of a listing and of a file? → A: 5,000,000 entries or 2 GB of names; a file may bring twice its size or its size and 1 GB, whichever is more; 256 GB when the server tells no size (autonomous run: item 15, "no real server reaches")
- Q: When do crumbs stop counting as an answer? → A: when the exchange has brought less than 100 bytes a second on average since the wait began, after the time-out has gone by once (autonomous run: item 15; a line of 4 kB/s is 40 times above it)
- Q: "Keep-alive stop after (min)": is it done or removed? → A: removed from the window; the connections stay alive as they do today, the stored number is left where it is (autonomous run: item 20, conservative - doing it would begin to end connections that live now)
- Q: "Resume overlap (bytes)"? → A: it does what it says: so many bytes are compared, at least 4096 (autonomous run: item 1)
- Q: What does the user see of an attack on the eye - control characters, marks that turn the direction? → A: the name is shown with a replacement character in their place, the name sent to the server stays as it is; names with other rules are not touched (autonomous run: item 22)
- Q: Is the date of a file kept when the copy is resumed, overwritten, or sent in a second way? → A: yes, each time the whole file is there (autonomous run: item 8)
- Q: Does a folder keep its date? → A: no, as today; the item names files (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A copy is never another file and never a part (Priority: P1)

Somebody copies or moves files between a server and the computer. Whatever the server answers, whatever appears meanwhile and however low the memory is: what is at the target is the file that was chosen, a source disappears only when its copy is whole, and nothing that the operation did not make is removed.

**Why this priority**: these defects lose or damage data.

**Independent Test**: each case is made against a test server or a relay and the files of both sides are compared byte by byte afterwards.

**Acceptance Scenarios**:

1. **Given** a smaller, older, different file on the disk, **When** the larger one is copied from the server, **Then** the ordinary question of overwriting comes and no joined file is made. [1]
2. **Given** a true first part of the file on the disk, **When** it is copied, **Then** continuing is offered, its text says what each button does, Enter changes nothing, and continuing gives a file equal to the one on the server. [1]
3. **Given** the file on the server is shorter than the local part by the time it is read, **When** it is copied, **Then** it does not count as copied. [1]
4. **Given** a server that lists `../other.txt`, **When** the folder is read, **Then** the name is not in the listing and the log says so. [2]
5. **Given** a link took the place of a folder whose first reading failed, **When** that folder is moved, **Then** nothing behind the link is removed. [3]
6. **Given** a file appears at the target while the program waits for the server, **When** the download goes on, **Then** the ordinary question comes, and after a failure or a *No* that file is untouched. [4]
7. **Given** a server with the atomic rename refuses it, **When** a file is replaced, **Then** the old file is still there. [5]
8. **Given** two local files and a server where one name is a link to the other, **When** both are moved, **Then** the second one stays on the disk and the user is told. [6]
9. **Given** the folders `Data` and `data` on the server, **When** both are moved to Windows, **Then** the second one stays on the server whole and the user is told. [7]
10. **Given** a file with a date, **When** it is copied in either direction, **Then** the copy has that date to the second; a refusal is only a line in the log. [8]
11. **Given** a local file with an alternate stream, **When** it is moved to the server, **Then** the user is asked before the file is removed. [9]
12. **Given** low memory at any place of reading the listing or the selection, **When** an operation starts, **Then** it reaches only the chosen files, or says that memory is missing. [10]

---

### User Story 2 - A hostile or broken server cannot hurt the program (Priority: P1)

**Why this priority**: the server can choose these paths; a crash loses the work of every other window.

**Independent Test**: the hostile server of the test suite, with every allocation refused once, and key files made for the test.

**Acceptance Scenarios**:

1. **Given** a server that offers only the classic exchange of keys, **When** any allocation fails, **Then** the connection ends with an error, nothing crashes and nothing leaks. [11, 27]
2. **Given** an encrypted key file of any kind, **When** any allocation fails while it is read, **Then** the key is refused or read right; a key whose cost cannot be read is refused. [12]
3. **Given** the freed memory after a login, **When** it is looked at, **Then** the named secrets are not in it. [13, 27]
4. **Given** a key file whose halves do not belong together, **When** it is used, **Then** it is refused with a text that says so, before anything is sent. [14]
5. **Given** a listing or a file without an end, or a server that sends crumbs, **When** it is read, **Then** the operation ends with an ordinary error; a folder with 1,000,000 files still opens and a line of 4 kB/s still works. [15]
6. **Given** any of the smaller defects of the library, **When** its case is made, **Then** it does no harm. [22]
7. **Given** a name with a mark that turns the direction of writing, or a name of a device, **When** it is listed or copied, **Then** the user sees that something is odd, and a file - not a device - is written. [22]

---

### User Story 3 - The user is told the truth and can stop (Priority: P2)

**Independent Test**: rows of a probe on the built program and of the hostile suite, each with the text that has to appear.

**Acceptance Scenarios**:

1. **Given** an expired password, **When** the user logs in, **Then** the text says that it has expired; when the server offers questions, they are tried. [16]
2. **Given** a file was viewed and has changed since, or something was done with it through the program, or the panel was refreshed, **When** F3 is pressed again, **Then** the present content is shown; a file that ends early is an error. [17]
3. **Given** every file of many fails, **When** the first box appears, **Then** its *Cancel* ends the transfer. [18]
4. **Given** the typed target of a copy is a missing folder, a relative name or a path of another file system, **When** it is confirmed, **Then** the program behaves as for other file systems: offers to make the folder, says what is wrong, or refuses once. [19]
5. **Given** "skip all", **When** a partly copied file comes, **Then** no question comes. [20]
6. **Given** the key of a server cannot be stored, **When** the user trusted it, **Then** the user is told and the log does not say that it was stored. [20]
7. **Given** *Cancel* during a move, **When** the server is silent, **Then** no box about a source that could not be removed follows; the old local file stays when its replacement was not yet put in place; the window tells how many folders have been read; a move asks nothing about a folder in which nothing was listed. [21]

---

### User Story 4 - Long paths, links, the end of Windows, the window (Priority: P2)

**Independent Test**: the form of each path given to Windows is checked; a link as the target; the release of the file system during a transfer; clicks sent before the window opens; a bar without its bitmap.

**Acceptance Scenarios**:

1. **Given** a local path of 248 characters and more and a Windows without the long-path setting, **When** a file is copied there, **Then** it is replaced through a temporary file like any other. [23]
2. **Given** the local target is a link to a file, **When** a file is copied over it, **Then** the file behind the link is replaced safely and the link stays; after a failure both are as before. [24]
3. **Given** a critical end of Windows during a transfer, **When** the program closes, **Then** no code runs in what was released. [25]
4. **Given** clicks in the main window before the window of the transfer opened, **When** it opens, **Then** they do nothing. [26]
5. **Given** a progress bar without a bitmap, **When** its size changes, **Then** it does not crash. [28]

### Edge Cases

- The compared part does not fit because the server answers with an error: no joining, the error is told.
- The local file changes between the comparison and the writing: it is open and its size is taken again; another size means no joining.
- A date before 1970 or after 2106 cannot be sent: it is left out, never cut to another date.
- A link to a folder among the targets on the server, a server without REALPATH: the plain name is then the identity.
- A server that knows no atomic rename keeps the way decided in 138 and 139.
- A stream that says only where a file came from does not cause a question.
- A file whose size the server does not tell; a file that grows while it is copied.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001** [1]: Before a resume the last bytes before the offset (the setting, at least 4096, at most the local part) MUST be equal on both sides; otherwise the ordinary question of overwriting follows, through a temporary file. The question MUST say what each button does; its default MUST change nothing. A file shorter than the local part MUST NOT count as copied. The offset MUST be that of the open file.
- **FR-002** [2]: A listed name with a slash MUST NOT enter a listing; the log MUST say it.
- **FR-003** [3]: In a move a folder MUST be known to be a folder, not a link, before each of its listings that leads to a removal.
- **FR-004** [4]: A target found absent MUST be created only when it is still absent. Nothing the operation did not create may be emptied or deleted without a question.
- **FR-005** [5]: The old file on a server with the atomic rename MUST NOT be deleted to make room.
- **FR-006** [6, 7]: A target this operation has written MUST NOT be overwritten by another item, also through a link; a folder of this operation MUST NOT be merged into another one of it. The source stays, the user is told.
- **FR-007** [8]: A copied file MUST get the date of its source in both directions, without a noticeable loss of speed; a refusal is a line in the log.
- **FR-008** [9]: A local source with alternate streams MUST NOT be removed before the user agreed.
- **FR-009** [10]: Low memory MUST NOT lead to another file, nor to "done" with a part of the selection or of a listing.
- **FR-010** [11, 12, 27]: No refused allocation in any exchange of keys, in the identity of the connection or in reading a key MAY crash, leak or go on with undefined data.
- **FR-011** [13, 27]: The private numbers of RSA and ECDSA keys, the shared secret of Curve25519 and the one-time key of chacha20 MUST be wiped after use.
- **FR-012** [14]: An Ed25519 key whose halves do not belong together MUST be refused with a clear text.
- **FR-013** [15]: A listing and a file without an end and a wait with crumbs MUST end with an ordinary error.
- **FR-014** [22]: An empty or shortened word of a list MUST NOT match; the words of the first exchange MUST NOT be repeated in a later one; a failed encryption MUST end the connection; no key may stay after an error; an answer is sent to a keep-alive only when it is wanted; a socket is not cut; an error of the random numbers is an error.
- **FR-015** [22]: The local name of a server file MUST never be a device. Names, owners and targets of links MUST be shown without control characters and marks of direction; what is sent to the server stays.
- **FR-016** [16]: An expired password MUST be named as such; the login by questions MUST be tried when it is offered.
- **FR-017** [17]: F3 MUST show the present content after a change of size or date, an upload, rename, delete or refresh; an early end is an error.
- **FR-018** [18]: Every box about a failed file of a transfer MUST have *Cancel*, which ends it.
- **FR-019** [19]: The typed target of a copy from the server MUST go through the checks of the program for other file systems.
- **FR-020** [20]: "Skip all" MUST cover the question of resuming; the dead setting leaves the window; a key that was not stored MUST be told.
- **FR-021** [21]: The *Expected* of `sftp-small-leftovers-of-the-transfer-window`, point 5 recorded as decided.
- **FR-022** [23]: A local path of any length MUST be given to Windows in the form it accepts without the setting.
- **FR-023** [24]: A target that is a link to a file MUST have that file replaced safely; the link stays.
- **FR-024** [25]: No code of the plug-in MAY run in a released object or module.
- **FR-025** [26]: Input made before the window opened MUST do nothing in the main window during the transfer.
- **FR-026** [28]: The progress bar MUST live without its bitmap.
- **FR-027**: New texts in all 11 languages; the speed within 10 % in the eight cases of 574; the probes of 573 and 574 and the hostile suite pass.

## Success Criteria *(mandatory)*

- **SC-001**: Every point 1-28 has a row (test, probe or a reading followed to its end) that fails before and passes after, or a recorded reason why it is none.
- **SC-002**: In all data rows the files of both sides are byte for byte what the user chose; no file the operation did not make is changed or missing.
- **SC-003**: No refused allocation out of all tried ones ends in a crash, a leak or a wait for the time-out.
- **SC-004**: A folder with 1,000,000 files opens; a line of 4 kB/s is not cut off.
- **SC-005**: The eight speed cases of 574 stay within 10 %.
- **SC-006**: After one *Cancel* in the first of many error boxes no second box follows.

## Assumptions

- Assumption (autonomous run): hard links on a server cannot be told by the protocol; only links by name are covered by FR-006.
- Assumption (autonomous run): a symbolic link on the disk cannot be made without a right of Windows or its developer mode; where it is missing, the row is run on what is there and the rest is read.
- Assumption (autonomous run): the critical end of Windows is not caused on the maintainer's computer; its message is sent to the program in the probe.
- Not part of it: chacha20 without the strict exchange, a "Yes to all" button, a value of the bars for screen readers, breaking a local read or write that hangs on a network share.

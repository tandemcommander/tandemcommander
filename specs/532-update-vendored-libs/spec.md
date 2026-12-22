# Feature Specification: Current releases of the bundled zlib, SQLite and libssh2

**Feature Branch**: `532-update-vendored-libs`
**Created**: 2026-12-22
**Status**: Draft
**Input**: From backlog item update-vendored-zlib-sqlite-libssh2. "Vulnerability scanners match vendored versions: zlib 1.2.11 (CVE-2018-25032 in deflate), SQLite 3.28.0 from 2019 (dozens of CVEs by version, although only used to read the Google Drive database) and libssh2 "1.11.1_DEV" (a development snapshot no tool can match to a release) will each be flagged in a corporate review." Expected: "zlib 1.3.1 (or current), a current SQLite and a tagged libssh2 release are vendored; `doc/third_party.txt` and `architecture/04-dependencies.md` name the versions; ZIP, SFTP and the Google Drive overlay probes pass."

## Clarifications

### Maintainer decisions

- "This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)" - binding
- "Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)" - not followed (procedure) as an item decision; the same limits apply through the maintainer's `CLAUDE.local.md`

### Session 2026-12-22 (autonomous run)

- Q: Update SQLite, or drop it and keep only the default-folder guess? → A: update it (autonomous run: item *Expected* - "a current SQLite")
- Q: Which versions? → A: the newest releases on 2026-12-22: zlib 1.4 (2026-11-04), SQLite 3.55.0, libssh2 1.11.1, which is still the newest libssh2 release (autonomous run: item *Expected* - "or current", "a tagged release")
- Q: Upstream libssh2 holds security fixes made after 1.11.1. Take its development branch? → A: no, that is again a snapshot no tool can match. The local patches stay; the later fixes become an Inbox item of their own (autonomous run: item *Expected* - "a tagged libssh2 release"; stop-rules rule 11, severity 6 or more)
- Q: The SFTP plug-in tells the server the library version, and `PRIVACY.md` quotes that text. → A: the quoted text follows the release name; what is sent, and what it reveals, does not change in kind (autonomous run: `CLAUDE.md` standing rule on `PRIVACY.md`, "in the same change")
- Q: Change build options of the libraries (for example `/GS` of `sqlite.dll`)? → A: no; the item `binary-hardening-flags-cetcompat-qspectre` holds that (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A security review finds current, recognisable versions (Priority: P1)

A reviewer scans the installed program and reads the third-party notice. Every one of the three libraries reports a released, current version, and the notice names the same version.

**Why this priority**: it is the reason for the item.

**Independent Test**: read the versions out of the built files and compare them with the notices.

**Acceptance Scenarios**:

1. **Given** the built program, **When** its files are searched for library version marks, **Then** zlib 1.4, SQLite 3.55.0 and libssh2 1.11.1 are found and 1.2.11, 3.28.0 and 1.11.1_DEV are not.
2. **Given** `doc/third_party.txt` and `architecture/04-dependencies.md`, **When** they are read, **Then** they name those three versions.

### User Story 2 - Everything that uses the libraries works as before (Priority: P1)

Users connect over SFTP, open disk images, transfer over FTP with compression, see icons, and find their Google Drive folder in the drive menu, exactly as before.

**Why this priority**: an update must not cost a function.

**Independent Test**: the existing tests and probes of these areas, before and after.

**Acceptance Scenarios**:

1. **Given** a Google Drive database naming a folder, **When** the drive menu opens, **Then** it offers Google Drive and choosing it opens that folder.
2. **Given** an SFTP server, **When** the user logs in, lists and transfers, **Then** all of it works, and a hostile server's double answer still does no harm.
3. **Given** a compressed disk image, **When** it is opened and unpacked, **Then** its content is identical.

### Edge Cases

- The database is damaged, empty or has no such record: no Google Drive entry from it, no crash.
- Local fixes made to libssh2 must all survive.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The program MUST contain zlib 1.4, SQLite 3.55.0 and libssh2 1.11.1 as released, each traceable to its origin and checksum in the source tree.
- **FR-002**: libssh2 MUST report the released version text, and every recorded local fix MUST remain.
- **FR-003**: The version shown by `sqlite.dll` MUST be the version it contains.
- **FR-004**: `doc/third_party.txt`, `architecture/04-dependencies.md`, `architecture/12-project-reference.md` and `PRIVACY.md` MUST name the versions as they are.
- **FR-005**: The plug-in interface MUST NOT change.
- **FR-006**: The Google Drive, SFTP, ZIP and disk image functions MUST behave as before.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: No old version mark is left in the shipped files; all three new ones are present.
- **SC-002**: The Google Drive, SFTP, ZIP and disk image checks pass, with no row worse than before.
- **SC-003**: The documents and the built files name the same versions.

## Assumptions

- Assumption (autonomous run): zlib is not used by the ZIP plug-in (it has its own decoder); its probe is run because the item names it.
- Security fixes made in libssh2 after 1.11.1 are outside this feature (see Clarifications).

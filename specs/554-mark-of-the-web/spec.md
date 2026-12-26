# Feature Specification: Files unpacked from an archive keep the Mark of the Web

**Feature Branch**: `554-mark-of-the-web`
**Created**: 2026-12-26
**Status**: Draft
**Input**: From backlog item `mark-of-the-web-lost-on-extraction`. "Files extracted from archives lose the Mark of the Web."

## Clarifications

### Maintainer decisions

- The mark is propagated always, also without any policy - it is a security fix in itself; a policy to tune it may come later with the policy items (2026-12-25) - binding

### Session 2026-12-26

- Q: Is the archive's mark copied as it is, or written anew from its parts? → A: Copied byte for byte (the zone and the addresses it holds); a mark longer than 64 KB is replaced by a short one with the same zone (autonomous run: item, "the same zone (ZoneId plus ReferrerUrl/HostUrl)").
- Q: The archive has a mark that cannot be read (held by another program, a read error). → A: The unpacked files are marked as coming from the Internet zone; security fails closed (autonomous run: conservative).
- Q: The target cannot hold marks (FAT, exFAT, a WSL share). → A: Files are unpacked as before, without a mark and without a question; nothing else is written in the target (autonomous run: conservative; measured, a WSL share would otherwise get an extra file per unpacked file).
- Q: A mark cannot be written on a target that can hold marks. → A: The unpack is not stopped and nothing is asked; the failure goes to the trace (autonomous run: conservative, as 7-Zip does; a new question would change every unpack).
- Q: Which value of the Windows setting "Do not preserve zone information in file attachments" turns the mark off? → A: Only "enabled" (value 1). The setting for the computer wins over the setting for the user; anything else keeps the mark (autonomous run: item + conservative).
- Q: An archive of several volumes. → A: The mark of the file that was opened decides (autonomous run: conservative, as 7-Zip does).
- Q: Does `PRIVACY.md` change? → A: Yes, a factual paragraph in the same change: the addresses stored in the archive's mark are stored with each unpacked file (autonomous run: rule - `CLAUDE.md` *Public claims*, "Update it in the same change as ... a change to what is stored").

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Unpacked files stay marked (Priority: P1)

A user downloads an archive with a browser and unpacks it with Tandem Commander. Windows and Office treat the unpacked files as they would treat the files downloaded one by one: Protected View, blocked macros, the reputation check.

**Why this priority**: this is the security gap itself.

**Independent Test**: unpack a marked and an unmarked archive of every supported kind and read the marks of the unpacked files.

**Acceptance Scenarios**:

1. **Given** a marked ZIP, 7z, RAR, TAR (also compressed), CAB or disc image, **When** it is unpacked by *Unpack* or by copying out of the archive panel, **Then** every unpacked file has the same mark as the archive.
2. **Given** an archive without a mark, **When** it is unpacked, **Then** no unpacked file has a mark.
3. **Given** a marked archive that an external archiver unpacks, **When** it is unpacked, **Then** every unpacked file has the mark.
4. **Given** a file in the target that the user agrees to replace, **When** the marked archive's file replaces it, **Then** the new file has the mark.
5. **Given** a marked archive, **When** it is unpacked, **Then** content, attributes and times of the files are the same as without the mark.

### User Story 2 - A file opened from inside an archive is marked (Priority: P1)

A user opens a document directly from a downloaded archive. The temporary copy the program makes has the archive's mark, so the opening program protects the user.

**Independent Test**: view a file inside a marked archive and read the mark of the temporary copy.

**Acceptance Scenarios**:

1. **Given** a marked archive shown in a panel, **When** a file in it is viewed, opened or edited, **Then** the temporary copy has the archive's mark.
2. **Given** a marked archive that holds another archive, **When** the inner one is opened from it, **Then** files unpacked from the inner one have the mark too.

### User Story 3 - The administrator's Windows setting is honoured (Priority: P2)

**Independent Test**: turn the Windows setting on and unpack a marked archive.

**Acceptance Scenarios**:

1. **Given** "Do not preserve zone information in file attachments" is enabled, **When** a marked archive is unpacked, **Then** no unpacked file gets a mark.
2. **Given** it is disabled or not configured, **Then** the files get the mark.

### Edge Cases

- Read-only, hidden and system files; paths longer than 260 characters; names ending with a dot or a space.
- A target that cannot hold marks; an archive on such a disk.
- The mark is held open by another program, empty, or very long.
- An archive opened through a symbolic link.
- Many small files: the unpack does not become noticeably slower.
- Folders get no mark, as in Explorer and 7-Zip.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every file the program unpacks from a marked archive MUST carry the archive's mark: the same zone and the same addresses.
- **FR-002**: FR-001 MUST hold for *Unpack*, for copying or dragging out of an archive panel, and for a file viewed, opened or edited inside an archive.
- **FR-003**: FR-001 MUST hold for every archive plug-in of the product and for external archivers, and for plug-ins of others that create their files with the program's service, without a change of the plug-in interface.
- **FR-004**: An archive without a mark MUST give files without a mark.
- **FR-005**: The Windows setting "Do not preserve zone information in file attachments" MUST turn the mark off; no other setting does.
- **FR-006**: Content, attributes and times of unpacked files MUST NOT change by it.
- **FR-007**: On a target that cannot hold marks nothing besides the unpacked files MUST appear, and nothing is asked.
- **FR-008**: When the archive's mark exists but cannot be read, the files MUST be marked as coming from the Internet zone.
- **FR-009**: The mark MUST be there before the file's content is, so an interrupted unpack leaves no unmarked file. For external archivers it MUST be there before the files reach the target folder.
- **FR-010**: The privacy statement and the changelog MUST describe it.

### Key Entities

- **Mark**: what Windows keeps with a downloaded file: its zone (0 to 4) and, often, the page and the address it came from.

## Success Criteria *(mandatory)*

- **SC-001**: A probe unpacks marked ZIP, 7z, TAR, compressed TAR, GZ, CAB, ISO, RAR and an externally unpacked archive: 100 % of the files have the archive's mark (before: 0 %).
- **SC-002**: The same archives without a mark: 0 % of the files have one.
- **SC-003**: Attributes, times and content are the same with and without the mark.
- **SC-004**: The mark costs at most 1 ms per file (2,000 small files: at most 2 s longer). *Amended 2026-12-26 after it had failed as "at most 1 s for 2,000 files", the run's own guess: writing one more stream costs about 0.6 to 0.9 ms per file in Windows whatever way it is written, and 7-Zip needs the same (`fix-log.md`, Time).*

## Assumptions

- Out of scope (the item): FTP / SFTP downloads and Git checkouts.
- Assumption (autonomous run): a temporary copy already in the disk cache keeps the mark it was made with until the cache makes it anew.
- Assumption (autonomous run): the Windows setting is read at each unpack, so a change holds without a restart.

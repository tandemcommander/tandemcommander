# Feature Specification: A .gz stored name and tar / cpio member names never leave the target folder

**Feature Branch**: `478-gz-stored-name-escape`
**Created**: 2026-12-14
**Status**: Draft
**Input**: Backlog item `tar-a-gz-stored-name-with-dotdot-is-extracted-outside-target` - "TAR: a .gz stored name with .. is extracted outside the target folder". From backlog item tar-a-gz-stored-name-with-dotdot-is-extracted-outside-target.

## Clarifications

### Session 2026-12-14

- Q: Which of the two ways the item allows for the gzip stored name - reduce it to its last component and make it safe, or ignore it and use the archive's own name? → A: reduce it to its last component (after the last `/` or `\`) and make that component safe by the shared one-name rule; the archive's own name is used only when no name is left (the last component is empty, `.` or `..`) (autonomous run: item - its first option keeps every safe stored name as today; the general switch to the archive's name is the open maintainer decision `a-gz-file-whose-stored-name-is-too-long-for-windows-refuse`, not taken here)
- Q: Does a stored name too long for Windows (over 255 UTF-16 units) change? → A: no - it stays refused as since feature 260 (autonomous run: conservative - the choice is the open maintainer decision named above)
- Q: Two tar members whose names become the same after cleaning (`a:b` and `a_b`)? → A: the existing Overwrite question, as with `./a.txt` + `a.txt` (feature 396) (autonomous run: conservative - no new rule, no new text)
- Q: A hard link whose link name holds such a character (`b.txt` -> `c:x.txt`)? → A: the link name is cleaned by the same rule as member names, so it still names the member it named (autonomous run: item - "every tar / cpio path component"; links resolve by the member names, feature 309)
- Q: New UI texts? → A: none - names are cleaned silently, as the 7zip and ISO plug-ins do (features 087, 327) (autonomous run: conservative)

### Maintainer decisions

- (none - the item has no `## Decisions` section)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A hostile .gz stays inside the chosen folder (Priority: P1)

A user downloads `data.bin.gz` and unpacks it (Alt+F9, mask `*.*`) or opens it and copies the listed
file (F5) into a folder. The gzip header of the file stores an "original name" chosen by its author,
such as `..\..\Startup\run.bat`. The data is written into the chosen folder under one safe name
(`run.bat`); nothing is created or overwritten outside that folder.

**Why this priority**: today the author of the file chooses where its data lands on the user's
disk (measured: two levels above the target, no question asked) - an arbitrary file write from one
Unpack of a downloaded file (severity 8).

**Independent Test**: probe `name478_probe.ps1` rows GZ-BS-UNP, GZ-MIX-UNP and GZ-BS-COPY: the target
holds exactly `esc478.txt`, nothing appears under the row folder outside the target.

**Acceptance Scenarios**:

1. **Given** a .gz storing `..\..\esc478.txt`, **When** the user unpacks it with mask `*.*` into
   `tgt`, **Then** `tgt\esc478.txt` holds the data and no file appears outside `tgt`.
2. **Given** the same .gz opened in a panel, **When** the user copies the listed file into `tgt`,
   **Then** the same result.
3. **Given** a .gz storing `up/..\..\esc478.txt` (both separators), **When** unpacked, **Then** the
   same result.
4. **Given** a .gz storing a safe name `plain478.txt`, or no name, **When** unpacked, **Then** the
   result is as before (`plain478.txt`; the archive's own name without `.gz`).

---

### User Story 2 - A stored name that is no usable name falls back to the archive's name (Priority: P2)

A .gz storing `..`, `.` or a name ending in a separator (`dir/`) today fails with "This name has
already been used for a directory". It is now listed and extracted under the archive's own name
(`data478.bin` for `data478.bin.gz`), as a .gz without a stored name is.

**Why this priority**: the same reading path; such a file today cannot be unpacked at all.

**Independent Test**: probe rows GZ-DOTDOT-UNP, GZ-EMPTY-UNP.

**Acceptance Scenarios**:

1. **Given** a .gz storing `..`, **When** unpacked, **Then** `tgt\data478.bin` holds the data, no box.
2. **Given** a .gz storing `dir/`, **When** unpacked, **Then** the same.

---

### User Story 3 - Tar and cpio member names cannot write into streams or create unusable names (Priority: P3)

A tar or cpio archive holds members named `a.txt:hid`, `t.txt.`, `CON`, `nul.txt`, `q?.txt`,
`d./x.txt`. Today the first writes an NTFS alternate data stream of `a.txt`, others create files
Windows programs cannot open or delete (`t.txt.`, `CON`), others fail with "(123) invalid name".
Every component of every member name (and link name) is now made safe at listing and at
extraction: `a.txt_hid`, `t.txt_`, `_CON`, `_nul.txt`, `q_.txt`, `d_\x.txt`. The same for a .gz
stored name (`Con.txt.` -> `_Con.txt_`).

**Why this priority**: the data stays inside the target folder today, but hidden streams and
undeletable names are a lower-severity defect (3) the item asks to fix with the same rule.

**Independent Test**: probe rows TAR-NAMES-UNP, TAR-NAMES-COPY, TAR-LINK-UNP, CPIO-NAMES-UNP,
GZ-DEV-UNP.

**Acceptance Scenarios**:

1. **Given** the tar above, **When** unpacked or copied, **Then** the target holds exactly the seven
   cleaned names with their data, no file has an extra stream, no box is shown.
2. **Given** a tar with member `c:x.txt` and a hard link `b.txt` -> `c:x.txt`, **When** unpacked,
   **Then** `c_x.txt` and `b.txt` both hold the member's data.
3. **Given** a newc cpio with `a.txt`, `a.txt:hid`, `t.txt.`, **When** unpacked, **Then** `a.txt`,
   `a.txt_hid`, `t.txt_`.
4. **Given** a tar whose names are all safe, **When** listed or unpacked, **Then** nothing changes.

### Edge Cases

- A stored gzip name over 255 UTF-16 units stays refused (feature 260); the check applies to the
  cleaned last component.
- A name in a code page whose double-byte letters may contain the byte `\` (Shift-JIS): the last
  component is taken after the name is decoded to UTF-8, where `\` is never part of a letter.
- Cleaning may make a name one byte longer per component (the `_` before a device name); the
  existing bounds on names and folder depth (features 306, 321, 393) apply to the cleaned name.
- Two names that become equal after cleaning: the existing Overwrite question.
- A link name with `..` stays reported, never matched (feature 309) - unchanged.
- An F3 (view) of a member keeps working: the listed (cleaned) name is the one looked up.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The original name stored in a gzip header MUST be reduced to its last component
  (after the last `/` or `\`), and that component MUST be made safe by the shared one-name rule:
  control characters and `\ / : < > " | ? *` become `_`, trailing dots and spaces become `_`, a
  reserved device name gets a `_` prefix.
- **FR-002**: When the last component is empty, `.` or `..`, the stored name MUST be ignored and the
  archive's own name (without its last extension) used, as for a .gz without a stored name.
- **FR-003**: Every component of a tar / cpio member name (all formats the plug-in reads: ustar,
  GNU, PAX, cpio newc / crc / odc / binary, the archives inside rpm and deb) MUST be made safe by the
  same one-name rule after `.` / `..` normalization, before the name is listed, matched or joined to
  a target folder. The folder mark (a trailing separator) is kept.
- **FR-004**: A hard link's link name that is normalized today MUST be made safe by the same rule,
  so it still names the member it named.
- **FR-005**: Names that are already safe MUST stay byte for byte as today (listing and extraction).
- **FR-006**: The rule that cleans a normalized path per component MUST be a pure function in a
  header under `src/common/` with `saltests` checks (header-only: the tar plug-in compiles no
  `.cpp` of `src/common`).
- **FR-007**: No UI text, dialog or translation changes; no change to the plug-in interface.

### Key Entities

- **Stored gzip name**: the FNAME field of a gzip header, any bytes up to a NUL, chosen by the
  file's author.
- **Member name**: the path of a tar / cpio member as stored, normalized (`.`, `..`, separators)
  and now cleaned per component.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe's 10 failing rows (measured at 89cbd960) all pass; 0 files are written
  outside the target folder in any row; 0 files in the target carry an extra NTFS stream.
- **SC-002**: The control rows (a safe stored name, no stored name) stay PASS.
- **SC-003**: The earlier tar / cpio probes of features 306, 308, 309, 396 still pass.
- **SC-004**: `saltests` passes with new checks for the path rule and the stored-name rule; with
  the rule removed (negative control) they fail.

## Assumptions

- Assumption (autonomous run): the plug-in's other compressed single-file formats (bzip2, .Z,
  LZH stream) store no name; only the gzip FNAME field is a stored name (`SetOldName` has one
  caller, `gunzip.cpp`).
- Assumption (autonomous run): F3 of a member was already safe (the core makes the cache name
  valid, `fileswn5.cpp`); it is not changed.
- Assumption (autonomous run): the decision item `a-gz-file-whose-stored-name-is-too-long-for-windows-refuse`
  stays open and unaffected; if the maintainer picks "use the archive's name", FR-002's fallback is
  the same name.

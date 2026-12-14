# Feature Specification: TAR plug-in refuses RPM headers and cpio names that point outside the file

**Feature Branch**: `488-rpm-cpio-bounds`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item tar-a-crafted-rpm-or-an-empty-cpio-name-reads-out-of-bounds - implement exactly what it describes." From backlog item tar-a-crafted-rpm-or-an-empty-cpio-name-reads-out-of-bounds.

## Clarifications

### Session 2026-12-14

### Maintainer decisions

- The item has no `## Decisions` section: there are no maintainer decisions for this feature.

- Q: What does the RPM viewer show for an index entry whose data lies outside the header's data section? → A: the entry's tag, type, offset and count are printed as before and its Data line reads `damaged entry - its data lies outside the header section` instead of any bytes; every other entry is printed as before. The dump's texts are English and untranslated (as all of its labels), so no UI string changes (autonomous run: conservative - nothing outside the section is read, nothing the file holds correctly is hidden).
- Q: How is a header reported whose index or data section cannot be what it declares (more entries or bytes than the file holds, or beyond rpm's own limits)? → A: the existing box "Corrupted file header record." (the plug-in's string `IDS_CPIOERR_HEADER`) with the "RPM Error" title, and the package is refused as any other unreadable RPM - before anything is allocated (autonomous run: conservative - an existing string, no translation refresh; the item: "reports a damaged header").
- Q: What caps the index count and the section size? → A: rpm's own limits (`lib/header.c`: at most 0xFFFF entries and 0x0FFFFFFF bytes - no package rpm writes or reads exceeds them) and the bytes left in the file after the header's preamble (autonomous run: item - "caps ... by the file size"; rpm's limits added so a multi-gigabyte file cannot make the viewer allocate gigabytes).
- Q: A cpio member whose stored name size is 0? → A: refused with the existing box "Corrupted file header record." as a name size above 10000 already is; the name is copied with its known length (autonomous run: item).
- Q: `PrefixTab` and `MaxBitsNumber` (TC-SEC-056)? → A: the whole table is cleared at start; a CLEAR code clears the entries made since the last clear (the same all-zero table at a cost proportional to the input - review 2); a `.Z` stream declaring fewer than 9 bits is refused with the existing "bad flags" error, as one declaring more than 16 (autonomous run: item; `compress` itself never writes fewer than 9 bits).
- Q: Findings met while measuring (the I18N summary shown as one hex byte; a second "Error reading archive file" box after a header failure in the signature)? → A: fixed here (severity 2, stop-rules rule 11): an I18N string entry is printed and bounded as the string array rpm stores it as; the duplicate box is dropped because the header reader already reported the error (autonomous run: rule 11).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - F3 on a crafted RPM package never shows memory or crashes (Priority: P1)

A user presses F3 on an `.rpm` file received from someone else (the TAR plug-in's RPM viewer is
registered for `*.rpm` by default). The package's header index points at data outside the header's data
section (a huge offset, a huge count, a string without its terminating NUL, a string array longer than
the section). Today the program crashes (access violation) or the dump shows bytes of other program
memory. Now every entry is checked: a damaged entry is marked as damaged in the dump and nothing outside
the section is read.

**Why this priority**: an out-of-bounds read or crash from an untrusted file in a plug-in that is on by default.

**Independent Test**: F3 on each crafted package of the probe; the program keeps running, the crafted
entry's Data line says it is damaged, the good entries print their values.

**Acceptance Scenarios**:

1. **Given** a package whose STRING entry has offset 0x7FFFFFF0, **When** F3, **Then** the viewer opens, the entry is marked damaged, the program keeps running.
2. **Given** a package whose BIN entry starts 4 bytes before the section's end with count 64, **When** F3, **Then** the entry is marked damaged and no byte after the section appears in the dump.
3. **Given** a package whose STRING entry has no NUL inside the section, **When** F3, **Then** the entry is marked damaged.
4. **Given** the same defects in the signature header, **When** F3, **Then** the same result.
5. **Given** a well-formed package (every type, entries ending exactly at the section's last byte), **When** F3, **Then** every value is printed as before (the I18N summary as text).

---

### User Story 2 - A header declaring impossible sizes is reported, not allocated (Priority: P1)

A package's header declares 0xFFFFFFFF index entries, a data section of 0xFFFFFFF0 bytes, or a section
larger than the file. Today the program hangs (gigantic allocations) or shows two or three read-error
boxes. Now the header is refused before anything is allocated with "Corrupted file header record.".

**Why this priority**: a hang / huge allocation from an untrusted file.

**Independent Test**: F3 on the size rows of the probe: one box with that text, no viewer, the program responds.

**Acceptance Scenarios**:

1. **Given** an index count of 0xFFFFFFFF (main or signature header), **When** F3, **Then** a box "Corrupted file header record.", the program responds.
2. **Given** a section size of 0xFFFFFFF0 or larger than the file, **When** F3, **Then** the same box.
3. **Given** such a package opened in the panel (Enter), **When** it is read, **Then** it is refused with the same box, the program keeps running.

---

### User Story 3 - A cpio member with a name size of 0 is refused (Priority: P1)

A user opens a `.cpio` (newc, odc or binary) or an `.rpm` whose payload holds a member that stores a
name size of 0. Today the program ends with an access violation. Now the archive is refused with
"Corrupted file header record.".

**Why this priority**: a crash from an untrusted file in a default plug-in.

**Independent Test**: open the NAME0 fixtures of the probe in the panel; a box, the program keeps running; the well-formed controls open as before.

**Acceptance Scenarios**:

1. **Given** a newc / odc / binary cpio with a member of name size 0, **When** it is opened in the panel, **Then** a box "Corrupted file header record.", the program keeps running.
2. **Given** an rpm whose payload is such a cpio, **When** it is opened, **Then** the same.
3. **Given** well-formed cpio archives of the three formats and an rpm, **When** opened, **Then** they list their members as before.

---

### User Story 4 - `.Z` decoder hygiene (Priority: P3)

The `.Z` (compress) decoder clears its whole prefix table and refuses a stream that declares fewer than 9
bits per code. No memory-safety change (all indices were already inside the tables).

**Independent Test**: `saltests` / code review; well-formed `.Z` files still decode (regression probe of an existing feature where available).

### Edge Cases

- An entry with count 0 at an offset equal to the section size fits (nothing read); at an offset past it is damaged.
- An offset + count x element size that wraps 32 bits is damaged (computed without wrapping).
- A STRING_ARRAY whose count exceeds the bytes left is damaged without scanning past the section.
- A section size of 0 with no entries is accepted.
- An index count or section size exactly at rpm's limits is accepted when the file holds them.
- A cpio name size of 1 (an empty name, features 394 / 395) is accepted exactly as before.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The RPM viewer MUST print an index entry's data only when every byte it reads lies inside the header's data section: fixed-size types by offset + count x element size (2 / 4 / 8 bytes for INT16 / INT32 / INT64, 1 for every other non-string type), a STRING by a NUL inside the section, a STRING_ARRAY or I18N string by count strings each ending inside the section.
- **FR-002**: An entry that fails FR-001 MUST be printed with its tag, type, offset and count and the Data text `damaged entry - its data lies outside the header section`; the other entries are printed unchanged. The entries of one header together read at most 2 x the section + 64 KB (to be checked and printed); an entry past that budget is printed with the Data text `not shown - the entries of this header cover more data than the header section holds` (reviews 1 and 2: overlapping entries, repeated scans).
- **FR-003**: The RPM header reader (viewer and panel) MUST refuse, before allocating, a header whose index count exceeds 0xFFFF, whose section size exceeds 0x0FFFFFFF, or whose index (16 bytes per entry) plus section exceed the bytes left in the file, with the box "Corrupted file header record." (title "RPM Error").
- **FR-004**: The cpio name reader MUST refuse a stored name size of 0 (as it refuses one above 10000) with "Corrupted file header record." and copy the name with its known length.
- **FR-005**: The `.Z` decoder MUST clear its whole prefix table at start, leave it all zero after a CLEAR code (clearing the entries made since the last clear) and refuse a stream declaring fewer than 9 bits per code with its existing bad-flags error.
- **FR-006**: The decision rules of FR-001, FR-003 and FR-004 MUST be pure functions in a header under `src/common/` with `saltests` checks (boundary, wrap, huge values).
- **FR-007**: Well-formed packages and archives MUST show and open exactly as before, except that an I18N string entry is printed as text (finding fixed on the way).
- **FR-008**: After a header failure in the signature, only the header reader's own box is shown (no second "Error reading archive file" box from the signature reader).
- **FR-009**: Fixtures for both defects: the probe `rpm488_probe.ps1` with `mkrpm488.py` covers every row above.

### Key Entities

- **RPM header**: a 16-byte preamble (magic, version, index count, section size), the index (16 bytes per entry: tag, type, offset, count) and the data section.
- **cpio member header**: stores the member's name size (including the terminating NUL) followed by the name.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Every crafted row of the probe (14 view rows, 4 cpio open rows, 2 rpm header open rows) ends with the program running and no bug report (before: 8 crashes - 4 view, 4 open - and 3 hangs).
- **SC-002**: No dump of a crafted package contains a byte from outside the package's header section (before: 5 rows showed heap bytes).
- **SC-003**: The well-formed controls (3 rpm view rows, 4 open rows, one `.Z` row) pass as before; the I18N summary is shown as text.
- **SC-004**: `saltests` passes with the new checks; the encoding guard and the build pass.

## Assumptions

- Assumption (autonomous run): the dump's labels are English and untranslated, so the damaged-entry text needs no translation; every box uses an existing string - no `.slt` refresh is needed.
- Assumption (autonomous run): a second "not recognised as an RPM archive" box after the "Corrupted file header record." box is the viewer's existing behaviour for every refused package (`tardll.cpp` reports a failed `CRPM`), kept unchanged.
- Assumption (autonomous run): no real-world package exceeds rpm's own header limits, so no package that opens today with a sane header is refused.

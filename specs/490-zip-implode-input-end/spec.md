# Feature Specification: ZIP decoders stop at the end of a member's compressed data

**Feature Branch**: `490-zip-implode-input-end`
**Created**: 2026-12-15
**Status**: Draft
**Input**: User description: "Backlog item zip-a-crafted-implode-member-makes-the-decoder-read-past-its - ZIP: a crafted Implode member makes the decoder read past its input buffer." From backlog item zip-a-crafted-implode-member-makes-the-decoder-read-past-its.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-15

- Q: What does the program show for an Implode member whose data ends before its declared size? → A: the existing *Error in compressed data* box (Skip / Skip all / Cancel) that damaged data already shows; the partial file is deleted as for other data errors - no new message (autonomous run: item)
- Q: How many bytes past the end may the Implode decoder still look at? → A: a valid stream needs at most two bytes of look-ahead past its last byte (the longest single bit request of the decoder is 9 bits); the decoder is handed a few zero bytes after the end and reports a data error once it asks for more than that allowance - never more than a fixed handful of bytes (autonomous run: conservative)
- Q: Do the decoders that already stop at the first input error (Inflate / Deflate64, Unreduce, Unshrink) get the same look-ahead allowance? → A: no - they keep stopping at the first end-of-data or input error exactly as today; they only read the zero block instead of the memory behind the buffer (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A crafted or truncated Implode member cannot crash the program or leak memory into a file (Priority: P1)

A user unpacks, copies out of the panel or views a ZIP archive whose Implode (method 6, PKZIP 1.x) member
has less compressed data than its header promises - a crafted archive or a truncated download. Today the
plug-in keeps reading the program's memory behind its 16 KiB input buffer: the program ends with an access
violation, or until then other memory of the program is written into the extracted file.

**Why this priority**: a crash and a disclosure of process memory, reachable from an archive the user only
opens (the ZIP plug-in is on by default).

**Independent Test**: unpack such a member: the program stays running, shows the data-error box, and no
file (or no file with foreign content) is left in the target folder; the decoder harness compiled with
AddressSanitizer reports no read outside the input buffer.

**Acceptance Scenarios**:

1. **Given** an archive with an Implode member whose data ends early and whose declared size is large,
   **When** the user unpacks it (Alt+F9) or copies it out of the archive panel, **Then** the program shows
   *Error in compressed data.* with Skip / Skip all / Cancel, keeps running, and the target folder holds no
   file of that member after Skip.
2. **Given** the same member followed by an intact member, **When** the user unpacks the archive and
   answers Skip, **Then** the intact member is extracted byte-identically.
3. **Given** the feature 480 mutation corpus, **When** it runs through the decoders as the plug-in feeds
   them, **Then** no read or write outside the input buffer or the window is reported.

---

### User Story 2 - Valid imploded members still extract byte for byte (Priority: P1)

**Why this priority**: the fix touches the only decoder of these members; a regression loses users' data.

**Independent Test**: valid Implode members (4 KiB and 8 KiB window, with and without a literal tree,
ending exactly on a 16 KiB boundary of the compressed data, ending so that the last code needs look-ahead
past the last byte) - checked as valid by an independent decoder (7-Zip) - extract byte-identically.

**Acceptance Scenarios**:

1. **Given** an archive of valid imploded members, **When** the user unpacks or copies them, **Then** every
   file is byte-identical to its original and no box appears.

---

### User Story 3 - The other decoders also never read past their input at the end of the data (Priority: P2)

Deflate / Deflate64 read one byte behind the input buffer when the data of a damaged member ends exactly on
a 16 KiB boundary; the password check of a classic-encrypted member and the in-memory inflate of the
plug-in have the same end-of-input path.

**Independent Test**: a Deflate stream cut at exactly 16,384 bytes through the harness: no report; damaged
Deflate members show the same box as before.

**Acceptance Scenarios**:

1. **Given** a Deflate member cut at a 16 KiB boundary, **When** it is unpacked, **Then** the existing data
   error is shown and nothing is read behind the buffer.

### Edge Cases

- The data ends inside the tree descriptions at the start of an Implode member: data error, no over-read.
- A read error of the archive or a failed AES authentication code at the last chunk: the decoder sees the
  error, reads nothing behind its buffer, and the existing message for that error is shown.
- The declared size is up to 4 GiB: the work after the end is bounded by the allowance, not by the size.
- A valid member whose last code is shorter than the decoder's look-up width: it reads the look-ahead from
  the zero bytes after the end and still produces exactly the declared size.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: At the end of a member's compressed data, and after an input error, no decoder of the ZIP
  plug-in (Explode, Inflate / Deflate64, Unreduce, Unshrink; the classic-password check; the in-memory
  inflate) reads a byte outside its input buffer.
- **FR-002**: An Implode member whose data ends before its declared size is reported with the existing
  data-error message (*Error in compressed data.*, Skip / Skip all / Cancel); the partial file is handled
  as for other data errors.
- **FR-003**: After the end of its data the Implode decoder does a bounded amount of further work: it stops
  after at most a fixed allowance of look-ahead bytes, independent of the declared size.
- **FR-004**: Valid imploded members (both window sizes, with and without the literal tree, including those
  whose last code needs look-ahead past the last byte and those whose data ends on a 16 KiB boundary)
  extract byte-identically to before.
- **FR-005**: Messages and outcomes for valid and damaged Deflate, Deflate64, Reduce and Shrink members do
  not change: those decoders still stop at the first end-of-data or input error.
- **FR-006**: No change to the plug-in interface, the stored configuration, the UI texts or the
  self-extractor.

### Key Entities

- **Member data end**: the point where the compressed bytes of one member (as given by its compressed size)
  are used up; after it the decoder may only see a small zero-filled block and an end-of-data state.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The feature 480 mutation corpus, run as the plug-in feeds the decoders (300 cases per family),
  gives 0 AddressSanitizer findings (51 in Explode before).
- **SC-002**: A Deflate stream cut at exactly 16,384 bytes gives 0 findings (1 before).
- **SC-003**: 100 % of the valid Implode test members (independently confirmed by 7-Zip) extract
  byte-identically, before and after.
- **SC-004**: Unpacking a crafted Implode member with a declared size of hundreds of megabytes ends with the
  data-error box within seconds and the program alive (before: crash or garbage).

## Assumptions

- Assumption (autonomous run): the self-extractor stub and `zip2sfx` are out of scope: measured at HEAD,
  the stub's decoder checks the end of its input before every read and contains no Implode decoder.
- Assumption (autonomous run): no valid Implode encoder is available (7-Zip only decodes Implode); the run
  writes a small test encoder whose streams are confirmed valid by 7-Zip (`7z t`) - as feature 480 did for
  Shrink.
- The data-error message, Skip handling and deletion of the partial file already exist and are reused.

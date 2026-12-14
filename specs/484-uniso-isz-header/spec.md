# Feature Specification: The ISO plug-in's ISZ reader refuses a crafted header before using it

**Feature Branch**: `484-uniso-isz-header`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item iso-plug-in-a-crafted-isz-header-crashes-the-program-on-open - implement exactly what it describes." From backlog item iso-plug-in-a-crafted-isz-header-crashes-the-program-on-open.

## Clarifications

### Session 2026-12-14

- Q: Which sector sizes are accepted? The item names "512 or 2048 (or greater than 0 and dividing the block size)". → A: Any sector size greater than 0 that divides the chunk size (512 and 2048 included) - the wider of the item's two readings (autonomous run: item; conservative - keeps every image whose geometry is consistent, refuses only what the reader cannot compute with).
- Q: What is the plausibility cap of the chunk size? → A: 64 MiB, the cap feature 475 gave a DMG block decompressed (`SAL_DMG_MAX_BLOCK_OUT`); ISZ writers use chunks of tens of KiB to a few MiB (autonomous run: conservative - far above every real image, below what makes one chunk a multi-gigabyte allocation).
- Q: Is the chunk count capped beyond "greater than 0" and "the pointer table inside the file"? → A: Yes, at 2^26 (67,108,864 chunks - 128 GiB of image even with one-sector chunks of 2 KiB): the reader keeps the count in a signed 32-bit integer and reads the table with one 32-bit read; the cap keeps both exact (autonomous run: conservative - a count no real image reaches, the pointer-table-in-file rule alone would allow 2^32).
- Q: What does "count x block size is consistent with the total sectors" mean exactly? → A: The image size (total sectors x sector size, in 64 bits) is greater than 0 and lies within the last chunk: (count - 1) x chunk size < image size <= count x chunk size. That is the reader's own assumption ("there are no extra (empty) blocks": it shortens only the last chunk); the last chunk's output is the image size minus the full chunks before it (autonomous run: item; measured: a header with one chunk too many or too few opened and then failed with block errors).
- Q: Are the chunk pointers themselves checked? → A: A compressed (zlib, bzip2) chunk whose stored size is above 128 MiB (the limit feature 475 gave a DMG block's input) refuses the image with the same message; this removes the uncapped per-chunk allocation the item's Evidence names (`BlockedFile.cpp` 46/52/119/125). A pointer width of 1-4 bounds every stored size below 1 GiB (autonomous run: item - Evidence; severity of the allocation part 3, fixed on the way by stop-rules rule 11).
- Q: Which message refuses a header or pointer table? → A: The existing "This file does not appear to be a compressed ISZ image or is incomplete. It does not contain a valid ISZ header." (`IDS_ERR_ISZ_NO_HEADER`) for every rule of this feature - no new UI text (autonomous run: item - "the existing no-header message").
- Q: Is a chunk whose stored data lies past the end of the file refused when the image is opened? → A: No - the item does not name it and the reader already refuses such a chunk when it is read (the block read error, feature 475's damaged-block mark keeps the image on a whole unpack); only the pointer table must lie inside the file (autonomous run: conservative - keeps today's behaviour for every case the item does not name).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A crafted ISZ header cannot crash the program (Priority: P1)

A user opens (Enter, F3, Alt+F9) an untrusted file that the ISO plug-in recognises as ISZ by its `IsZ!` magic at offset 0 - named `.isz` (on by default) or anything the plug-in is asked to open. Its header says the sector size is 0, or its chunk count times its pointer width overflows 32 bits, or the pointer width is 0.

**Why this priority**: The defect of the item: measured on main, a sector size of 0 and the overflowing count (255 x 16,843,010) end the program with a bug report; width 0 reads before the pointer table.

**Independent Test**: Probe rows unpacking crafted images whole with "Delete archive after unpacking"; saltests on the pure geometry check.

**Acceptance Scenarios**:

1. **Given** an ISZ image with sector size 0, **When** the user unpacks it, **Then** the "no valid ISZ header" message is shown, the program keeps running and the image is kept.
2. **Given** a chunk count x pointer width that overflows 32 bits, or a pointer width of 0 or above 4, **When** the same, **Then** the same message, and nothing is read outside the pointer table.

---

### User Story 2 - An implausible ISZ geometry is refused at open (Priority: P2)

The header claims no chunks, a pointer table past the end of the file, a chunk size above the cap or not a multiple of the sector size, a chunk count that does not fit the total sectors, or a compressed chunk stored with an implausible size.

**Why this priority**: Measured on main: such images opened and failed later with series of block-error boxes, or opened as an empty image; one asked for a 1 GiB allocation per chunk.

**Independent Test**: Probe rows; saltests.

**Acceptance Scenarios**:

1. **Given** any of those images, **When** the user opens or unpacks it, **Then** exactly the "no valid ISZ header" message is shown, no memory box, the image is not opened and is kept.

---

### User Story 3 - Valid ISZ images still open (Priority: P1)

**Why this priority**: Compatibility (constitution principle II).

**Independent Test**: Probe rows V-ZLIB, V-BZIP2, V-COPY, V-WIDTH4, V-SECT512 unpack whole on main and after the change.

**Acceptance Scenarios**:

1. **Given** a valid ISZ image (zlib, bzip2, stored or zero chunks; pointer width 3 or 4; sector size 2048 or 512; a shorter last chunk), **When** the user unpacks it, **Then** every file is extracted with its content and no message is shown.

### Edge Cases

- The pointer-table allocation fails (the user answers Ignore in the core's memory box): the image is refused, the block table is freed once and never used (no use after free, no double free).
- A header whose image size is exactly a multiple of the chunk size: the last chunk keeps the full chunk size.
- A header with an unknown sector size such as 2352 that divides the chunk size: accepted (the geometry is consistent).
- A pointer table that ends exactly at the end of the file: accepted.
- A chunk whose stored data lies past the end of the file: not refused at open; reading it shows the existing read error (unchanged).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The ISZ reader MUST refuse the header, with the existing no-header message, unless: the sector size is greater than 0; the chunk size is greater than 0, at most 64 MiB and a multiple of the sector size; the pointer width is 1 to 4; the chunk count is 1 to 2^26; the pointer table (count x width, computed in 64 bits) starting at its offset lies wholly inside the file; and the image size (total sectors x sector size, 64 bits) satisfies (count - 1) x chunk size < image size <= count x chunk size.
- **FR-002**: The checks of FR-001 MUST be made before the block table or the pointer table is allocated.
- **FR-003**: A compressed (zlib or bzip2) chunk whose stored size is above 128 MiB MUST refuse the image with the same message.
- **FR-004**: Every failure path of the reader's open MUST leave no block table behind (the reader reports "not OK", the table is freed exactly once).
- **FR-005**: The decision of FR-001 and the decoding of one chunk pointer MUST be a pure, header-only rule under `src/common/` with `saltests` checks (the project's rule for pure decisions).
- **FR-006**: The size of the last chunk and of the whole image MUST come from that rule (64-bit arithmetic), replacing the 32-bit computation.
- **FR-007**: Valid ISZ images MUST open and unpack exactly as before.

### Key Entities

- **ISZ header**: sector size, total sectors, chunk count, chunk size, pointer width, pointer-table offset, data offset.
- **Chunk pointer**: width bytes; a stored size and a type (zero, stored, zlib, bzip2).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 0 of the probe's crafted ISZ images end the program, show a memory box or are deleted by a whole unpack; each shows the no-header message (on main: 2 ended the program, 8 more were not refused at open; C-TABLEPAST was already refused).
- **SC-002**: All 5 valid ISZ images of the probe unpack whole with no message, as on main.
- **SC-003**: The geometry rule's saltests cover every refusal of FR-001 / FR-003 and its boundaries, and each mutant of the rule (a check removed) is caught.

## Assumptions

- Assumption (autonomous run): no real ISZ image from an ISZ writer is available in the run; valid images come from the probe's own generator (written to the format the reader reads). A check with a real UltraISO image is owed to a person (release checklist).
- Assumption (autonomous run): segmented and encrypted ISZ images stay refused with their existing messages (unchanged).
- The DMG reader and `CBlockedFile` are unchanged except as needed for FR-004.

# Feature Specification: The ISO plug-in's DMG reader refuses crafted ADC blocks, property lists and block tables

**Feature Branch**: `475-uniso-dmg-adc-bounds`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item iso-plug-in-a-crafted-dmg-writes-past-the-adc-decoder-buffer - implement exactly what it describes." From backlog item iso-plug-in-a-crafted-dmg-writes-past-the-adc-decoder-buffer.

## Clarifications

### Session 2026-12-14

- Q: Which message refuses a damaged ADC block? The item says "the existing block-error message", but the plug-in has block-error messages only for ZLIB and BZIP2 blocks. → A: A new string in the same bundle and wording, "Unpacking an ADC-compressed block failed. The disk image seems corrupted." (id 1081, a free slot of the bundle that holds the ZLIB / BZIP2 messages); it is translated by the run (autonomous run: item - "refuses the block with the block-error message" read as the message of the block-error family; conservative - a ZLIB text for an ADC block would name the wrong method).
- Q: Which message refuses a damaged property list or block table (an offset or size outside the file, a block outside its limits, no block at all)? → A: The existing "This file does not appear to be a valid DMG package or is incomplete. It does not contain a valid Property List." - the block table is a part of the property list; the image is not opened (autonomous run: item - "refused before allocating"; conservative - no new text).
- Q: ADC input left over once the block's output is complete? → A: Refused like any token that does not fit - the block must use its input exactly; also a token that would not fit the output left, an offset before the start, input that ends inside a token, and input that ends before the output is complete refuse the block (autonomous run: conservative - refuses rather than guesses; the item's own crafted input, ten literal runs of 128 into 512 bytes, fills the block exactly with its first four runs, so a decoder that ignored the rest would accept the attack image; measured: main wrote past the block for every such stream, so no image that worked depended on it. First chosen otherwise - ignore the rest, as dmg2img - and changed when saltests showed the item's input accepted, fix-log).
- Q: What are the plausibility limits of the block table? → A: A compressed block (ADC, zlib, bzip2) is at most 64 MiB decompressed (a real UDIF chunk is 1 MiB or less) and its input at most 128 MiB, non-empty, inside the file; a COPY block's input inside the file; a sector number or count of any block below 2^40 (512 TiB) so that no byte position overflows; a block of unknown type with output is refused as today; ZERO, COMMENT and END entries need no input (autonomous run: conservative - limits far above every real image, refusing only what cannot be a real image or would overflow).
- Q: What is the plausibility limit of the property list? → A: At most 128 MiB, at least the length of its `<?xml version=` start, wholly inside the file before the footer; the size field keeps its current meaning (0 = up to the footer, else the end offset), and an end before the start refuses the image (autonomous run: conservative - keeps the reading of every image that opens today).
- Q: A `mish` record shorter than its fixed header? → A: Not a partition record - skipped as any other `<data>`; an image left with no block at all is refused with the property-list message instead of failing silently (autonomous run: item - "the block table is validated before use"; measured: main showed the memory box, and with no `<data>` at all failed with no message).
- Q: Does the ISZ reader (also a blocked file) change? → A: No - its header is the separate backlog item `iso-plug-in-a-crafted-isz-header-crashes-the-program-on-open`; the block validation is a pure function in `src/common` that it can reuse (autonomous run: item - "consider sharing"; conservative - one item, one reader).

- Q: How often is the ADC block-error message shown when the same damaged block is read again (a listing, then an unpack)? → A: Once per failed read of the block, exactly as a damaged ZLIB or BZIP2 block today; the probe expects at least one such box and no other kind of failure (autonomous run: conservative - the same behaviour as the other block types; a once-per-image rule would change them too).

- Q: A damaged block that the plug-in reads only while it recognises the image (sector 0, the system area outside every file) shows its error box, but a whole unpack still succeeds and "Delete archive after unpacking" deletes the image - keep it? → A: Yes - a compressed block of a DMG or ISZ image that failed while the image was opened or listed marks the listing incomplete (the mark of feature 328), so a whole unpack fails and keeps the image; the files that can be read are still extracted (autonomous run: rule - "a safe-to-delete check fails closed", CLAUDE.md, 098; a finding on the way, severity 5, fixed here; measured: main deleted such an image silently, the first version of this feature after four error boxes).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A crafted DMG cannot write or read outside the ADC decoder's buffers (Priority: P1)

A user opens (Enter, F3, Alt+F9) an untrusted file that the ISO plug-in recognises as a DMG by its `koly` footer - named `.dmg`, `.iso`, `.img` or anything else. One of its blocks is ADC-compressed with a token stream that claims more output than the block holds, refers to bytes before the block's start, or ends inside a token.

**Why this priority**: The defect of the item: a heap write of attacker-chosen bytes in the main process (measured: Debug CRT "HEAP CORRUPTION DETECTED", allocated at `dmg.cpp(317)`), a read of up to 64 KiB of process memory into the extracted file.

**Independent Test**: Probe rows with crafted images unpacked whole with "Delete archive after unpacking"; saltests on the pure decoder.

**Acceptance Scenarios**:

1. **Given** an ADC block whose literal runs exceed the block (the item's input), **When** the user unpacks the image, **Then** a message says that unpacking an ADC-compressed block failed, nothing is written outside the block, the program keeps running and the image is kept.
2. **Given** back references that run past the block, an offset before the block's start, a literal run or a token cut by the end of the input, or a stream that ends before the block is full, **When** the same, **Then** the same message, and no memory from outside the block reaches any file.
3. **Given** a refused block, **When** the plug-in reads the same position again, **Then** it decodes again (no half-filled block is kept in the cache).

---

### User Story 2 - A crafted property list or block table is refused before anything is allocated (Priority: P1)

The property list's offset or size points outside the file or underflows, the `mish` record is too short, a block claims a terabyte or input past the end of the file, or there is no block at all.

**Why this priority**: Measured on main: the core's "Insufficient memory" Abort / Retry / Ignore box (up to 49 boxes for one unpack), a silent failure, and a `strstr` that is not bounded by the buffer.

**Independent Test**: Probe rows with crafted images; saltests on the pure range checks.

**Acceptance Scenarios**:

1. **Given** any of those images, **When** the user opens or unpacks it, **Then** exactly the property-list message is shown (no memory box), the image is not opened and it is kept.
2. **Given** a property list whose size field underflows to the largest size, **When** the same, **Then** it is refused before any allocation.

---

### User Story 3 - Valid DMG images still open (Priority: P1)

**Why this priority**: The fix must not refuse real images.

**Independent Test**: Probe rows with valid images (ADC, zlib, bzip2, raw COPY / ZERO / COMMENT) unpacked whole.

**Acceptance Scenarios**:

1. **Given** a valid image of each kind (ADC, zlib, bzip2, raw), **When** the user unpacks it whole with "Delete archive after unpacking", **Then** every file is extracted with its content, no window appears and the image is deleted.

### Edge Cases

- An ADC token whose output exactly fills the block - accepted; one byte more - refused.
- A back reference whose offset equals the bytes produced (the block's first byte) - accepted; one more - refused.
- An overlapping back reference (offset smaller than the length) copies forward byte by byte, as before.
- A size field of 0 with the plist offset past the footer - refused (main: memory box).
- A block with sector count 0 - skipped as before.
- An image whose only `<data>` entries are not `mish` records - refused with the property-list message.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The ADC decoder MUST check, before each token, that the token's bytes are within the input, that a back reference's offset is not greater than the bytes produced and that the token's length fits the output left; any violation refuses the block.
- **FR-002**: A block MUST produce exactly its output size from exactly its input; input left after a complete output refuses the block.
- **FR-003**: A refused ADC block MUST show the ADC block-error message once per failed read and MUST NOT be kept in the block cache.
- **FR-004**: The property list's offset and size MUST be validated before allocating: no underflow, wholly inside the file before the footer, not larger than 128 MiB, not smaller than its XML start; the buffer MUST be NUL-terminated so every search ends inside it.
- **FR-005**: Every block of the table MUST be validated when the table is read: known type, sector number and count below 2^40, a compressed block's output at most 64 MiB and its input non-empty, at most 128 MiB and inside the file, a COPY block's input and its output size read from there inside the file; a violation refuses the image with the property-list message.
- **FR-006**: A `mish` record shorter than its fixed header MUST be skipped; an image with no block MUST be refused with the property-list message; growing the block list MUST NOT lose the list or pass a negative count.
- **FR-007**: The ADC decoder and the range / block checks MUST be pure functions in a header-only file under `src/common/`, covered by `saltests`.
- **FR-008**: Valid ADC, zlib, bzip2 and raw DMG images MUST open and unpack as before.
- **FR-009**: A block of a DMG or ISZ image that fails while the image is opened or listed (a compressed block that does not decode, a gap in the block table, a short read - review 1) MUST mark the listing incomplete, so that a whole unpack with "Delete archive after unpacking" keeps the image.

### Key Entities

- **ADC block**: an input byte range in the file, decoded into an output buffer of the block's size.
- **Block table**: the `mish` record's entries (type, output sector range, input range).
- **Property list**: the XML text between its offset and the footer, holding the block tables as base64.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Every crafted image of the probe (8 ADC - one damaging a file's data -, 6 property-list / block-table cases) ends with one expected message, no fatal window, no memory box and the image kept (main: 2 heap corruptions, 3 memory-box rows, 1 failure without a message, 4 silent unpacks that deleted the image; P-UNDER already refused, its 4 GiB read failing in the kernel; V-ADCPAD a third heap corruption - see `fix-log.md`).
- **SC-002**: Every valid image of the probe (4 cases) unpacks whole with correct content and no window.
- **SC-003**: `saltests` covers each decoder bound and each range check with a case on each side of the bound; a mutant without one bound fails.

## Assumptions

- Assumption (autonomous run): the measurements use images written from scratch by the probe's generator (no macOS `hdiutil` on the machine); real Apple images were not available to the run - the valid rows use the same token forms and chunk layout as Apple's UDIF.
- Assumption (autonomous run): the footer field layout the plug-in reads (offset at +32, "size" at +40) is kept; only its arithmetic is checked.
- The ISZ reader, the HFS+ reader and the fuzzing pass of the related item are out of scope.

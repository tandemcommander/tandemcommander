# Feature Specification: NRG ETNF chunk bounds

**Feature Branch**: `501-nrg-etnf-bounds`
**Created**: 2026-12-15
**Status**: Draft
**Input**: Backlog item `iso-plug-in-an-nrg-etnf-chunk-claiming-a-huge-size` - "ISO plug-in: an NRG ETNF chunk claiming a huge size allocates it whole". From backlog item iso-plug-in-an-nrg-etnf-chunk-claiming-a-huge-size.

## Clarifications

### Session 2026-12-15

### Maintainer decisions

- (none - the item has no `## Decisions` section)

- Q: How many tracks may one ETNF chunk give? → A: at most a disc's 99 tracks (the bound feature 365 gave every ETN2 chunk); a larger chunk is skipped like an unknown chunk, no track from it (autonomous run: item - "no more tracks than a disc can have")
- Q: What bounds the tracks of many ETNF / ETN2 chunks together (each within the per-chunk bound)? → A: the image-wide track bound the CUEX reader uses since feature 350 (4,950 + 99 tracks); a chunk that would take the image's track table past it is skipped (autonomous run: item - "as the CUEX reader does since feature 350"; conservative - the same bound, so no real image that opens today is refused)
- Q: Does the ETN2 reader get the image-wide bound too? → A: yes - measured at 3d0d02b9 (E-ETN2MANY: window not answering for 180 s, 508 MB), severity 4: a finding on the way, fixed here (autonomous run: rule - stop-rules rule 11)
- Q: What happens to tracks already made when an entry read comes up short? → A: they stay, the reader stops (as `readETN2` / `readCUEX`); `ReadNRGRoot` continues at the chunk's declared end (autonomous run: conservative - as the siblings)
- Q: Should a skipped ETNF / ETN2 chunk show a message or mark the listing incomplete? → A: no message; but a chunk the bounds skip (and a short read inside a chunk) marks the listing incomplete - in ETNF, ETN2 and CUEX - so a whole unpack fails and keeps the image (as `readSINF` since 369). First answered "silent, as the siblings"; changed after review 1's NOTE 1: the tracks the skipped chunk describes are not listed, and CLAUDE.md's "a safe-to-delete check fails closed" rule (098) decides (autonomous run: rule)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A damaged Nero image does not exhaust memory (Priority: P1)

A user opens (or merely moves the cursor into) a Nero disc image (`.nrg`) whose track-at-once table (ETNF
chunk) is damaged or crafted to claim a huge size. Today the program allocates and zeroes that many bytes
(1 GiB claimed: 1.1 GB; near 4 GiB claimed: 4.2 GB), or - when the chunk lies within the image - builds one
track for every 20 bytes of it and stops answering for minutes. After the change the chunk is skipped like an
unknown chunk and the program stays responsive with its normal memory use.

**Why this priority**: it is the item's defect: a file from anywhere can make the program allocate gigabytes
or freeze.

**Independent Test**: open the probe's images `past`, `huge`, `inside`, `many` in a panel; the window answers
within 5 s and the peak working set stays within the control image's + 150 MB.

**Acceptance Scenarios**:

1. **Given** an image whose ETNF chunk claims 0x40000000 bytes in a 47 KB file, **When** it is opened, **Then**
   no large allocation happens, the program answers within 5 s, and (as the chunk list then ends at the end of
   the file) the image is reported as not a valid image, as before.
2. **Given** an image whose ETNF chunk claims 0xFFFFFFF0 bytes, **When** it is opened, **Then** the same.
3. **Given** an ETNF chunk of 96 MiB of zeros within the image before a valid ETNF table, **When** it is
   opened, **Then** the large chunk is skipped and the image opens with the valid table's 2 tracks.
4. **Given** 96 MiB of back-to-back ETNF (or ETN2) chunks of 99 entries each, **When** it is opened, **Then**
   the program answers within 5 s within the memory bound (whether it opens is not required).

---

### User Story 2 - Well-formed track-at-once images list as before (Priority: P1)

A user opens a valid Nero track-at-once image (ETNF table with 2 tracks, a chunk a few bytes longer than its
entries, or the most a disc holds: 99 tracks).

**Why this priority**: the fix must not refuse real images.

**Independent Test**: probe rows E-OK, E-ODD, E-T99 - opened, "Copy 2 files" / "Copy 99 files".

**Acceptance Scenarios**:

1. **Given** the control image, **When** opened, **Then** its 2 audio tracks are listed (as at 3d0d02b9).
2. **Given** a 99-track ETNF image, **When** opened, **Then** its 99 tracks are listed.

### Edge Cases

- An ETNF chunk of 0 bytes or under 20 bytes: no track, the next chunk header follows the chunk.
- A chunk whose size is not a whole number of entries: only the whole entries are read; the rest is skipped.
- An image whose size cannot be read: the chunk is skipped (as `readCUEX`).
- A short read inside the chunk (file changed while reading): no track from the partial entry, the reader stops.
- A chunk skipped by the bounds (ETNF, ETN2, CUEX) or cut by a short read shows no message and marks the listing
  incomplete: a whole unpack with "Delete archive after unpacking" keeps the image (review 1).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The ETNF reader MUST use a chunk only when the chunk lies within the image file; otherwise it is
  skipped like an unknown chunk, with no allocation sized by the claimed length.
- **FR-002**: The ETNF reader MUST NOT allocate memory sized by the chunk's claimed length; it reads entry by
  entry and checks the length of every read - no track comes from a short read.
- **FR-003**: An ETNF chunk holding more entries than a disc has tracks (99) MUST be skipped, no track from it.
- **FR-004**: An ETNF or ETN2 chunk that would take the image's track table past the image-wide bound the CUEX
  reader uses (4,950 + 99 tracks) MUST be skipped, no track from it.
- **FR-005**: Well-formed ETNF images MUST give the same tracks as before (start, end, mode, sector size,
  extent per entry unchanged).
- **FR-007**: A chunk skipped by the per-chunk or image-wide bound, or a short read inside a chunk, in the ETNF,
  ETN2 and CUEX readers MUST mark the listing incomplete (no message), so a whole unpack keeps the image.
- **FR-006**: The bound decisions MUST be pure rules in `src/common/salnrgcdtext.h` with `saltests` checks.

### Key Entities

- **ETNF chunk**: a Nero v1 track-at-once table, 20 bytes a track (start, length, mode, first sector).
- **ETN2 chunk**: its 64-bit form, 32 bytes a track.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Opening any of the probe's damaged images (past, huge, inside, many, etn2many) keeps the program's
  peak working set within the control image's + 150 MB (before: 1097 / 4169 / 867+ / 766+ / 508+ MB) and the
  window answering within 5 s (before: over 180 s for inside / many / etn2many).
- **SC-002**: The probe's controls (2 tracks, odd chunk, 99 tracks) list as before: 3 of 3.
- **SC-003**: `saltests` passes with the new checks; the probe ends PASS for all rows.

## Assumptions

- Assumption (autonomous run): the image-wide bound is shared with the CUEX reader's (one track table per
  image); a real disc has at most 99 tracks, so the bound never refuses a real image.
- Assumption (autonomous run): the wrong modes / ends of ETNF tracks (item
  `iso-plug-in-nrg-etnf-etn2-and-multi-session-ccd-track-tables`) are out of scope; entries are decoded as before.
- No UI string, dialog, setting, plug-in interface or public claim changes.

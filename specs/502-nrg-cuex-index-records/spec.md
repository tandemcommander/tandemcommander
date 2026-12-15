# Feature Specification: NRG CUEX index records make one track per track number

**Feature Branch**: `502-nrg-cuex-index-records`  
**Created**: 2026-12-15  
**Status**: Draft  
**Input**: User description: "Backlog item iso-plug-in-nrg-cuex-index-records-are-paired-into-wrong - implement exactly what it describes." (the full input: title, problem, evidence, expected, notes, the measurement at 1f862e42) From backlog item iso-plug-in-nrg-cuex-index-records-are-paired-into-wrong.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A multi-session Nero image with index points opens whole (Priority: P1)

A user opens or unpacks a Nero disc image (`.nrg`, disc-at-once) of a disc whose first session has
index points inside a track (classical recordings, sound-effect libraries, test discs, or a data track
with index marks) and a second session with files. Today the second session is not read: the plug-in
shows "Error reading directory structure ... Incomplete content of ISO image.", its files are not
extracted and with index 1..99 even the first session's files are lost. After the change both sessions
are listed and extracted, exactly as for the same image without index points.

**Why this priority**: it is the defect the item names and it loses the user's files from the listing
and from an unpack (measured at 1f862e42: 3 of 3 such images fail, the 2 controls pass).

**Independent Test**: the probe of this feature builds two-session disc-at-once NRG images in Nero's
record layout (index 1..3, index 1..99, audio tracks with index 1..3) and unpacks each whole with
"Delete archive after unpacking"; every file of every data session is extracted with its content, no
error window shows.

**Acceptance Scenarios**:

1. **Given** a two-session NRG image whose data track 1 has index points 1..3, **When** the user unpacks
   it whole, **Then** `Session 01/a.txt` and `Session 02/b.txt` are extracted with their contents, no
   window shows, and the image is deleted as asked.
2. **Given** the same image with index points 1..99, **When** the user unpacks it, **Then** the same.
3. **Given** a two-session image whose first session has two audio tracks with index points 1..3 and
   whose second session is a data track, **When** the user unpacks it, **Then** `Session 02/b.txt` is
   extracted, no window shows, and the image is kept (audio tracks are not extracted - as for the same
   image without index points).

---

### User Story 2 - Images without index points behave as before (Priority: P1)

A user opens a Nero image whose tracks have only index 0 and 1 - the usual case - or one of the
crafted images earlier features' probes use (CUEX chunks of zero bytes, odd sizes, damaged sizes).
Nothing changes for them: the same tracks are listed, the same files extracted, the same images kept
or refused.

**Why this priority**: a reader change must not lose what works today (constitution principle II).

**Independent Test**: the probes of features 350, 351, 365, 369 and 501 give the results recorded for
them; the controls of this feature's probe pass. (329's and 499's images hold the same zero-byte CUEX
chunks as 350's and 351's and take the same unchanged old reading; not run - fix-log *Review*.)

**Acceptance Scenarios**:

1. **Given** a single- or two-session NRG image whose tracks have index 0 and 1 only, **When** it is
   listed or unpacked, **Then** the result is as at 1f862e42.
2. **Given** an NRG image whose CUEX chunk holds no record of a track's index 1 (e.g. all bytes zero, as
   the earlier probes build them), **When** it is listed, **Then** the plug-in reads it as before (one
   track per 16 bytes after the first 16), so those images list as before.

---

### User Story 3 - A single-session audio disc with index points has exactly its tracks (Priority: P2)

A single-session audio disc image with index points (feature 350's `idx2` / `idx20` kinds) lists its
2 / 20 tracks - today too, because the extra tracks are hidden - and now the plug-in also holds exactly
those tracks (no extra unfilled ones), each track's first sector from its index 1 record.

**Why this priority**: invisible in the listing today, but the extra tracks are what shifts every later
session; the rule is tested directly.

**Independent Test**: unit checks of the record decoding give 2 tracks for 2 tracks of index 1..99,
20 for 20 tracks of index 1..10, each starting at its index 1's sector; feature 350's probe rows
N-IDX2 / N-IDX20 still pass.

**Acceptance Scenarios**:

1. **Given** a CUEX chunk of 2 tracks with index 1..99 (202 records), **When** it is decoded, **Then**
   it gives 2 tracks starting at their index 1 sectors.
2. **Given** a CUEX chunk of one track of index 0, 1, 2 (5 records, 40 bytes - an odd record count),
   **When** it is decoded, **Then** it gives 1 track starting at its index 1 sector.

---

### Edge Cases

- The lead-in record (track 0) and the lead-out record (track 0xAA) are never tracks, whatever their
  index field holds.
- A track number's index 1 record that repeats right after the same track's index 1 (damaged) does not
  make a second track.
- A track that has an index 0 record but no index 1 record gives no track.
- A chunk whose records would make more than 99 tracks (no disc has more) is damaged: it is skipped, no
  track from it, the listing is marked incomplete (a whole unpack keeps the image) - as the size bounds
  of feature 350 do.
- A chunk whose size is not a whole number of 8-byte records: the bytes after the last whole record are
  not a record; the next chunk follows the chunk as its header declares it (feature 350 / 369).
- A chunk that does not lie within the image, or is larger than any disc's CUEX
  (`2 + 99 x 100` records), or would take the image past what all CUEX chunks of a disc give: skipped as
  today (feature 350's bounds, feature 501's incomplete mark).
- A short read inside the chunk: no track from it, the listing marked incomplete (as today).
- Index and track numbers are compared as stored (Nero writes them BCD); the rule never needs their
  decimal value.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The NRG reader MUST read a CUEX chunk as Nero's 8-byte index records (mode, track number,
  index number, a zero byte, the sector as a big-endian signed 32-bit number).
- **FR-002**: For a chunk in that layout the reader MUST make one track per track number, in the order
  of the records, from the track's index 1 record: the track's first sector (extent offset) is that
  record's sector. The lead-in (track 0) and lead-out (track 0xAA) records MUST NOT make tracks; an
  index 1 record of the same track number as the track made last MUST NOT make another track.
- **FR-003**: A chunk that holds no index 1 record of a track (track number other than 0 and 0xAA) is
  not in Nero's record layout; the reader MUST read it as before this feature (the first 16 bytes
  skipped, one track per following whole 16 bytes, the sector from bytes 4..7), so images that list
  today list the same.
- **FR-004**: A chunk whose records make more than 99 tracks MUST be skipped like a damaged chunk: no
  track from it, the listing marked incomplete.
- **FR-005**: The bounds of features 350 and 501 MUST stay: a chunk is read only when it lies within the
  image and is no larger than a disc's CUEX; the tracks it adds MUST keep the image within the existing,
  unchanged image-wide track bound (4,950 + 99, counted with the tracks it really adds); a chunk the bounds skip or a short
  read MUST mark the listing incomplete; the next chunk header MUST be read where the chunk ends by its
  header.
- **FR-006**: The rule that turns a chunk's bytes into tracks MUST be a pure function in a header under
  `src/common/` covered by `saltests` checks (constitution / CLAUDE.md working method).
- **FR-007**: The change MUST NOT change any other NRG chunk reader (DAOX, SINF, ETNF, ETN2, CDTX), the
  plug-in interface, a UI string, a stored setting or a public claim.

### Key Entities

- **CUEX index record**: 8 bytes - mode/control, track number (BCD, 0 = lead-in, 0xAA = lead-out), index
  number (BCD), a zero byte, the sector (LBA, big-endian, signed). One chunk a session.
- **Track (as the reader makes it)**: one per track number of the chunk; its extent offset = the
  sector of its index 1 record; the DAOX chunk then fills its type, sector size and byte bounds by track
  number.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: This feature's probe: the 3 index-point rows that fail at 1f862e42 pass; the 2 controls
  still pass (5 / 0).
- **SC-002**: The probes of features 350, 365, 369 and 501 give their recorded results (350 20 / 0,
  365 22 / 0, 369 10 / 0, 501 24 / 0).
- **SC-003**: `saltests` passes with new checks of the record decoding: index points 1..99 on 2 tracks
  give 2 tracks; the lead-in and lead-out are never tracks; an all-zero chunk is reported as not in the
  record layout; more than 99 tracks is refused; a negative control (the pairing rule) fails them.
- **SC-004**: No new window, string or setting; the encoding guard reports 0 findings.

## Clarifications

### Session 2026-12-15

- Q: The earlier probes (329, 350, 351, 499, 501) build CUEX chunks of zero bytes - not Nero's record
  layout, so a strict record reader would give them no tracks and they would stop listing, against the
  item's *Expected* ("images without index points list as before (feature 329's, 331's and 350's probe
  images)"). How are they read? → A: a chunk with no index 1 record of a track is read as before (16-byte
  pairing); only a chunk in Nero's layout is read by records (autonomous run: item).
- Q: What does a chunk of records making more than 99 tracks do? → A: skipped as damaged, the listing
  marked incomplete - as feature 350's / 501's skipped chunks (autonomous run: conservative).
- Q: Are track and index numbers decoded from BCD? → A: no decoding is needed: index 1 is 0x01 in both
  readings, track numbers are compared only for equality and for the lead-in 0x00 / lead-out 0xAA
  (autonomous run: conservative).
- Q: Does the image-wide track bound (4,950 + 99 tracks, `SalNrgCuexTotalPlausible`, shared with the
  ETNF / ETN2 readers since 501) change now that a record-layout chunk gives at most 99 tracks? → A: no;
  it is kept unchanged and checked with the number of tracks the chunk really adds (autonomous run:
  conservative).

### Maintainer decisions

The item has no `## Decisions` section - none.

## Assumptions

- Assumption (autonomous run): Nero writes one CUEX chunk a session with the records in disc order
  (libmirage's reading, feature 350's research); tracks are appended to the image's table in that order,
  so the DAOX chunk's track numbers keep naming the image's tracks 1..n across sessions.
- Assumption (autonomous run): a track's extent offset keeps the old meaning - the sector of its index 1
  (the old pairing took exactly that record when every track had index 0 and 1); a negative sector is
  stored as before.
- Assumption (autonomous run): the probe images are crafted (genisoimage seeds of feature 365, the NRG
  chunks written by a script in Nero's layout per libmirage); a real Nero image with index points is not
  available to the run - checking one is a line of the release checklist.

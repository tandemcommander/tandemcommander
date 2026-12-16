# Feature Specification: ISO plug-in - a file is read by the file system of the track it was listed from

**Feature Branch**: `505-uniso-hfs-listed-track`  
**Created**: 2026-12-16  
**Status**: Draft  
**Input**: Backlog item `iso-plug-in-hfs-files-are-read-from-the-track-their-catalog` - "ISO plug-in: HFS+ files are read from the track their catalog record index names". From backlog item iso-plug-in-hfs-files-are-read-from-the-track-their-catalog.

## Background

A disc image can hold more than one track: a mixed-mode or enhanced CD (a data track, then audio tracks),
a multi-session disc (one track a session; NRG, CloneCD). The ISO plug-in lists each data track with the
file systems it finds (ISO 9660, UDF, HFS+, Xbox) and, when a file is extracted, decides which track's
file system reads it from the number each listed file carries (`CFilePos::Extent`), treating it as a disc
sector (`CISOImage::UnpackFile` -> `GetTrackFromExtent`). Only an ISO 9660 record holds a disc address. An
HFS+ file carries its catalog record index; a UDF file its ICB's partition-relative location plus its
track's offset; an Xbox file its sector relative to its volume.

Measured at `0ff74b6a` (new probe `iso505_probe.ps1`; seeds by `mkimg505.sh` in WSL - xorriso ISO 9660 +
HFS+ hybrids with 700 empty HFS+ files so that `m/zz.txt` is catalog record 709, above the data track's
352 sectors; NRG images by `img505.py`, which also relocates a hybrid's ISO 9660 part to a later session
because xorriso refuses one with HFS+), Debug build of HEAD: **7 RUN rows FAIL, the 2 controls PASS**:

- **R-MIX** (one session: hybrid + audio track from sector 352): 358 HFS+ files (`m/zz.txt`,
  `m/e0344` ...) silently not extracted (handed to the audio track's reader); image kept.
- **R-MS** (plain ISO 9660 session + hybrid session 2): HFS+ `a/one.txt` written as 4 zero bytes (session
  1's sector 6) and counted as extracted; image **deleted**.
- **R-MS2**, **R-FLAT** ("Show Session As Directory" off) (two hybrid sessions): session 2's HFS+
  `a/one.txt` and `top.txt` written with session 1's `ONEA` / `TOPA`; image **deleted** - the data-loss
  case.
- **R-F5** (F5 copy of `HFS (TC505B)\top.txt`): `TOPA` instead of `TOPB`. **R-F5MIX** (F5 of `m\zz.txt` of
  the mixed image): "Audio tracks cannot be extracted.", nothing copied.
- Found on the way: in "Session NN" mode the HFS+ part of every session is listed at the **image root**
  (`HFS (TC505B)` instead of `Session 02\HFS (TC505B)`; R-MS, R-MS2): `CUDFISO::ListDirectory` builds its
  folder with `sprintf(path, ...)`, overwriting the session prefix, where the ISO 9660 and UDF parts and
  the label-less HFS+ branch append. Two sessions whose HFS+ volumes share a name merge into one folder
  (**R-SAME**: 704 of 1408 files, 88 overwrite questions, image kept).
- Controls: R-SEED (a single hybrid) and R-UDF (UDF + ISO 9660 later session) extract everything.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - An HFS+ file of a multi-track image extracts with its own data (Priority: P1)

A user opens a mixed-mode CD image or a multi-session image whose (later) data track holds an HFS+ part
and unpacks, copies or views its files. Each file is written with its own content, read from the track
it was listed from; none is written with another session's data and none silently left out.

**Why this priority**: today such a file gets another session's data and counts as extracted - with
"Delete archive after unpacking" the image (the only copy of the real data) is deleted.

**Independent Test**: iso505_probe rows R-MS, R-MS2, R-FLAT, R-MIX, R-F5, R-F5MIX.

**Acceptance Scenarios**:

1. **Given** two sessions, each an ISO 9660 + HFS+ hybrid, **When** the user unpacks the whole image
   (with or without "Session NN" folders), **Then** session 2's HFS+ files hold session 2's data and the
   image is deleted only because everything was extracted.
2. **Given** a plain ISO 9660 session 1 and a hybrid session 2, **When** the image is unpacked, **Then**
   no HFS+ file holds session 1's sectors.
3. **Given** one session of a hybrid data track followed by an audio track, **When** the image is
   unpacked or one HFS+ file is copied, **Then** every HFS+ file is extracted, also those whose catalog
   record index is above the data track's length.

---

### User Story 2 - A file whose track cannot be told is refused (Priority: P1)

A listed file that does not carry a disc address and whose listing track is unknown or not in the image
is not extracted (counts as not extracted: a whole unpack fails, the image is kept), never handed to some
track's reader.

**Independent Test**: `saltests` checks of the track rule (the probe cannot make a file without a
listing track).

**Acceptance Scenarios**:

1. **Given** a non-ISO 9660 file whose listing track is unknown or out of the track table, **When** it is
   extracted, **Then** the extraction fails with the plug-in's existing error and nothing is written.

---

### User Story 3 - Each session's HFS+ part is listed in its session folder (Priority: P2)

In "Session NN" mode a session's HFS+ part is listed under `Session NN\HFS (<name>)` like its ISO 9660
and UDF parts, so two sessions of one Mac disc (same volume name) are two folders, not one merged folder.

**Independent Test**: iso505_probe rows R-MS, R-MS2, R-SAME.

**Acceptance Scenarios**:

1. **Given** two hybrid sessions with HFS+ volume names TC505A and TC505A, **When** the image is
   unpacked, **Then** `Session 01\HFS (TC505A)` holds session 1's files and `Session 02\HFS (TC505A)`
   session 2's, without overwrite questions.

### Edge Cases

- ISO 9660 files keep the disc-address rule: a later session's directory names files written by earlier
  sessions (multi-session ISO 9660), which are read from the track their sectors lie in.
- A hybrid UDF + ISO 9660 + HFS+ track whose reader of the file's kind did not open (its part missing):
  the file is refused with the existing error, not a crash.
- A UDF file: in well-formed images its number maps to its own track already (R-UDF control); routing it
  by the listing track gives the same reader. Its data extents keep their own per-extent track rule
  (UDF reader, unchanged).
- An image of one track and a "flat" (no session folders) listing of the last session: unchanged
  results for files that already extracted correctly (R-SEED, regression probes).
- The audio track of a one-session mixed-mode image stays left out of the listing (feature 334) - the
  image is kept after a whole unpack as before.
- A track number above 255 (a malformed track table; a CD has at most 99) is refused as feature 336
  already treats it.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every listed file MUST record the track it was listed from.
- **FR-002**: Extracting a file (whole Unpack, Copy / F5, View - every way a listed file leaves the
  image) MUST open the track that reads it by this rule: an ISO 9660 record's file by the track its
  first sector lies in (unchanged); every other file (HFS+, UDF, Xbox) by the track it was listed from.
- **FR-003**: A file whose reading track cannot be told (no listing track recorded, a track outside the
  track table, a track number above 255) MUST be refused: not written, counted as not extracted, with the
  message shown today when the reading track does not open; no new UI string.
- **FR-004**: A hybrid track's dispatch to its ISO 9660, UDF or HFS+ reader MUST refuse a file whose reader
  is not open on that track (instead of dereferencing a missing reader).
- **FR-005**: In "Session NN" mode a session's HFS+ part MUST be listed under that session's folder
  (`Session NN\HFS (<name>)`), as its ISO 9660 and UDF parts are.
- **FR-006**: The track rule MUST be a pure, tested rule in `src/common/` (`saltests` checks).
- **FR-007**: Every other behaviour of the area is kept: the regression probes of the features that
  touch the changed code pass as before.
- **FR-008** (review 1, S1): An ISO 9660 record's file whose first sector lies in a track whose reader
  does not read disc addresses (an HFS+-only, UDF-only or Xbox track: it would take the sector number as
  its own catalog record index / ICB location / volume sector) MUST be refused as FR-003 says, never
  handed to that reader.

### Key Entities

- **Listed file position** (`CFilePos`): the number the file's reader uses (disc sector, catalog record
  index, ICB location, volume sector), its file-system kind, and now the track it was listed from.
- **Track**: one track of the image's track table with its file systems and sector layout.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: iso505_probe: all 9 RUN rows (and their 9 END rows) PASS after the change (before: 7 RUN
  rows FAIL, the 2 controls PASS; R-SAME's END row failed too, 274 questions left open); with the plug-in
  built before the change the defect rows fail again (negative control). Review 1 added R-XISO (FR-008):
  10 RUN rows, 20 / 0 after; before the S1 fix R-XISO fails (another file's content, the image deleted).
- **SC-002**: No HFS+ file of a multi-track image is written with another track's data (R-MS, R-MS2,
  R-FLAT, R-F5: 0 wrong files, before 703 / 2 / 2 / 1).
- **SC-003**: The regression probes of the area (ISO plug-in features whose probes unpack HFS+, UDF,
  multi-track and multi-session images) show no row that passed before and fails after.
- **SC-004**: `saltests` covers the track rule (every branch), 0 failed.

## Clarifications

### Session 2026-12-16

- Q: Does UDF share the trait and get the listing-track rule? → A: Yes. Its number is the ICB's
  partition-relative location plus the listing track's offset, which the UDF reader subtracts again with
  its own track's offset - only the listing track's reader computes the right block; in well-formed images
  the old rule already lands there (R-UDF), so nothing changes for them. (autonomous run: item - "if it
  shares the trait, UDF")
- Q: Xbox (XDVDFS) files carry a volume-relative sector - route them by the listing track too? → A: Yes,
  the same trait (FR-002: every non-ISO 9660 file); Xbox images are single-track in practice, no probe
  image (no tool in the tree makes one). (autonomous run: conservative - the reader that listed the file
  is the only one whose numbers match)
- Q: Fix the HFS+ folder of a later session listed at the image root here? → A: Yes, a severity-4 finding
  met while measuring (stop-rules rule 11: severity 5 or less is fixed in the feature); the one-line
  change makes the HFS+ branch append like the ISO 9660, UDF and label-less HFS+ branches. (autonomous
  run: rule)
- Q: Change `GetTrackFromExtent`'s byte result for ISO 9660 files? → A: No - the new rule refuses a track
  above 255 for every kind (as feature 336's coverage rule does), so no file is read from a wrapped
  track; the ISO 9660 rule is otherwise unchanged. (autonomous run: conservative)
- Q: Which message does a refused file (its track cannot be told) show? → A: The message `UnpackFile`
  already shows when the reading track does not open (`IDS_UNKNOWN_TRACK_TYPE`), and the result is the
  existing unpack error - no new UI string, no translation change. (autonomous run: conservative)

### Maintainer decisions

- Stability and security come first; no regression is acceptable: test the fix explicitly and in detail - every case of Expected measured before and after the fix, the regression probes of the whole area (every earlier feature's probe that touches the changed code), negative controls, and an independent review that re-runs the measurements and looks for regressions; each result recorded in the fix-log - the maintainer's request (2026-12-15) - binding

## Assumptions

- Assumption (autonomous run): no Mac-made multi-session disc image is available; the crafted images
  follow the formats (xorriso hybrids, a later session's ISO 9660 part relocated by `img505.py`, NRG
  track tables as feature 334's `img334.py`). A check with a real mixed-mode / multi-session Mac disc
  image is owed to a person (release checklist).
- Assumption (autonomous run): the panel listing and the extraction open the same image file with the same
  track table, so the track index recorded at listing names the same track at extraction (the plug-in
  re-detects the tracks deterministically).

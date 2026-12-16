# Feature Specification: ISO plug-in keeps a multi-session image whose earlier session holds an HFS+ / UDF part when session folders are off

**Feature Branch**: `509-uniso-flat-earlier-hfs`
**Created**: 2026-12-16
**Status**: Draft
**Input**: Backlog item iso-plug-in-earlier-session-hfs-lost-without-session-folders - "ISO plug-in: an earlier session HFS+ part is lost when session folders are off". From backlog item iso-plug-in-earlier-session-hfs-lost-without-session-folders.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Unpacking a multi-session image with session folders off never deletes an earlier session's HFS+ / UDF files (Priority: P1)

A user has switched the ISO plug-in's option "Show Session As Directory" off (the default is on). They
unpack a whole disc image of more than one session (an NRG or CloneCD image) with "Delete archive after
unpacking". The panel shows only the last session's data track. An earlier session holds an HFS+ part (or
a UDF, APFS or Xbox part) that no later session refers to. Today the last session's files are extracted
and the image is deleted, so the earlier session's HFS+ files - present only in the image - are lost.
After the change the image is kept: the listing is marked incomplete, so the whole unpack reports that
not everything was extracted, as for the other tracks feature 334 leaves out.

**Why this priority**: it is the whole item - the user's data is lost.

**Independent Test**: the probe row R-FLAT of feature 505 (`ms2.nrg`: session 1 = ISO 9660 + HFS+ hybrid
TC505A, session 2 = hybrid TC505B) with "Show Session As Directory" = 0: the last session's 704 files are
extracted and the image is KEPT (before: DELETED).

**Acceptance Scenarios**:

1. **Given** session folders off and `ms2.nrg` (an earlier session with an HFS+ part), **When** the user
   unpacks the whole image with "Delete archive after unpacking", **Then** the last session's files are
   extracted with their contents and the image is kept.
2. **Given** session folders off and a multi-session image whose earlier session is UDF + ISO 9660,
   **When** the whole image is unpacked with "Delete archive after unpacking", **Then** the image is kept.
3. **Given** session folders off and a multi-session image whose earlier sessions are ISO 9660 only
   (`ms.nrg`: session 1 = plain ISO 9660), **When** the whole image is unpacked with "Delete archive after
   unpacking", **Then** the behaviour is today's: the last session's files are extracted and the image is
   deleted.
4. **Given** session folders on (the default), **When** any of these images is unpacked, **Then**
   nothing changes (every session listed under its own folder, as feature 505 left it).

---

### User Story 2 - Nothing else changes (Priority: P2)

The flat listing, the boxes, the messages and every single-session image behave exactly as before; only
the "incomplete" mark of the listing changes, and only for a multi-session image listed flat whose
earlier track has a part other than ISO 9660.

**Why this priority**: the ISO plug-in's area has a long chain of probed fixes (322-505); none of them
may move.

**Independent Test**: the regression probes of the area (`specs/505-uniso-hfs-listed-track/probe/regress505.ps1`)
give the same rows as with the build of `main`.

**Acceptance Scenarios**:

1. **Given** the build of this feature and the build of `main`, **When** the regression probes of the
   ISO area run with each, **Then** every row is identical.
2. **Given** the panel listing of a multi-session image with session folders off, **When** it is
   opened, **Then** it shows the same folders and files as before (nothing is added or hidden).

### Edge Cases

- An earlier track whose type the plug-in does not know, or a value outside the known types: it marks
  the listing (fails closed).
- An earlier raw data track (no file system found) in a multi-session image: unchanged - it marks the
  listing only when its content is lost (feature 334 / 335), a Video CD Form 2 stream is not marked.
- An earlier audio or unknown track: unchanged - it always marks the listing (feature 334).
- An image of one session: unchanged - every data track other than the listed one with a file system is
  left out (334 review 2).
- The last data track did not open (the fall-back branch that lists every other track): unchanged.
- An earlier track in the last session itself (a session with two data tracks): treated like every
  other track that is not the listed one.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: With session folders off and an image of more than one session, every track other than the
  listed last data track whose file system has any part other than ISO 9660 (HFS+, UDF, APFS, Xbox, alone
  or in a hybrid) MUST mark the listing incomplete, so a whole unpack fails and "Delete archive after
  unpacking" keeps the image.
- **FR-002**: An earlier track whose file system is ISO 9660 only MUST keep today's behaviour (not
  marked: the last session's ISO 9660 directory is taken to carry its files, feature 334's design).
- **FR-003**: A track type the rule does not know MUST mark the listing (fails closed).
- **FR-007** (review 1): an ISO 9660-only track MUST mark the listing when the listed last track has no
  ISO 9660 part, or when it lies after the listed track in the track table.
- **FR-004**: The decision MUST be a pure rule in a header under `src/common/` (the existing
  `salisotrack.h`) with `saltests` checks, covering every track type and both one and many sessions.
- **FR-005**: Session-folder mode, single-session images, raw / audio / unknown tracks, the fall-back
  branch, the listing shown, the boxes and the messages MUST stay unchanged; no UI string is added or
  changed.
- **FR-006**: A probe on the hidden desktop MUST show the image of FR-001 kept (row as 505's R-FLAT,
  expected KEPT) and the ISO 9660-only control of FR-002 deleted; the regression probes of the ISO area
  MUST be identical to `main`'s.

### Key Entities

- **Track**: one entry of the image's track table; its kind (data / audio / unknown), its detected file
  system type (ISO 9660, UDF, HFS+, APFS, Xbox, hybrids of them, raw data) and what the listing did with
  it (not tried, not opened, listing failed, listed, left out).
- **Listing incomplete mark**: feature 328's mark; a marked listing makes a whole unpack fail, so the image
  is kept.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the probe, the multi-session image with an earlier HFS+ part, unpacked with session
  folders off and "Delete archive after unpacking", is kept in 1 of 1 runs (before: deleted).
- **SC-002**: The ISO 9660-only control (`ms.nrg`, session folders off) is deleted as before, with the same
  files extracted.
- **SC-003**: Every row of the regression probes of the ISO area is identical with this feature's build and
  with `main`'s build (0 differences).
- **SC-004**: `saltests` reports 0 failed checks, with the new rule's checks included.

## Assumptions

- Assumption (autonomous run): the fix marks the listing instead of listing the earlier sessions' parts
  in the flat view - the item's *Notes* say listing them changes what the flat view shows; keeping the
  image changes nothing the user sees except that the image is kept and the unpack reports not all
  extracted.
- Assumption (autonomous run): an earlier ISO 9660-only session is taken as carried by the last session's
  ISO 9660 directory (feature 334's design, the item's *Expected*) when the listed track has an ISO 9660
  part. A crafted image whose later ISO 9660 session does not import the earlier one still loses that
  earlier session's files in the flat view; that is outside this item and is recorded for the
  maintainer (an Inbox item), not changed here.
- Assumption (autonomous run): a UDF + ISO 9660 bridge disc written in several sessions now keeps its image
  after a flat whole unpack even when the later session's ISO 9660 directory imported the earlier files -
  the item's *Expected* names UDF; failing closed keeps the user's data.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-16

- Q: Should the flat listing mark the listing incomplete for an earlier non-ISO 9660 part, or list that part under its own folder? → A: mark it (the image is kept); the flat view's folders and files stay as they are (autonomous run: item - its *Approach* names marking first, its *Notes* warn that listing changes the flat view; conservative)
- Q: Which earlier tracks count as holding a part the last session cannot carry? → A: every track type with a UDF, HFS+, APFS or Xbox part, alone or in a hybrid with ISO 9660, and any type the rule does not know; ISO 9660-only tracks, raw data, audio and unknown tracks keep their present rules (autonomous run: item - *Expected* "anything but ISO 9660")
- Q: Is an earlier ISO 9660-only session that the last session's ISO 9660 directory does not import also marked? → A: no - out of this item (*Expected* keeps today's behaviour for ISO 9660-only earlier sessions); recorded for the maintainer as an Inbox item (autonomous run: item)
- Q: Is an ISO 9660-only track marked when the listed last track has no ISO 9660 part, or when it lies after the listed track? → A: yes - no listed ISO 9660 directory can carry it (review 1, S1 / N1; autonomous run: item - *Expected* "a file system part the last session's directory cannot carry")

# Feature Specification: An ISO 9660 folder met again marks the listing incomplete

**Feature Branch**: `492-uniso-met-again-mark`  
**Created**: 2026-12-15  
**Status**: Draft  
**Input**: Backlog item `iso-plug-in-an-iso-9660-folder-met-again-is-listed-empty-and` - "ISO plug-in: an ISO 9660 folder met again is listed empty and the image deleted". From backlog item iso-plug-in-an-iso-9660-folder-met-again-is-listed-empty-and.

## Background (traced and measured at 7da5092f)

The ISO plug-in (`uniso`, on in the default build) walks the folders of an ISO 9660 volume once each
(feature 328: a crafted image whose folders point back to an ancestor never ended its walk; feature
401: a folder is "the same" when its start block and its data length are). When two folder records
of a crafted or damaged image name one directory with the same block and the same length (a
"hard-linked" folder) or a folder names its own ancestor (a loop), the second path is listed **empty**
and the listing is **not** marked incomplete. A whole Unpack with "Delete archive after unpacking" then
counts as complete and deletes the image, although the second path was never extracted.

The UDF and Xbox walks of the same plug-in mark such a listing incomplete since feature 400 (review 2:
fail closed - the image is kept). The ISO 9660 walk kept 328's rule.

Measured on the Debug build at 7da5092f with feature 401's probe (hidden desktop, images by
`img401.py`), rows IS-HLINK and IS-LOOP:

| Row | Image | Before |
|-----|-------|--------|
| IS-HLINK | root: A and B (block 21, 2048 bytes), TOP.TXT; block 21 holds X.TXT | A/X.TXT, TOP.TXT extracted (b/x.txt never), no window, the image **deleted** |
| IS-LOOP | A (21, 2048) holds A1.TXT and L (21, 4096 bytes); A/L/L is met again; TOP.TXT, ZLAST/Z.TXT | five files extracted, A/L/L listed empty, no window, the image **deleted** |

The same walk serves three purposes in the reader: the listing walk, the quiet fit walk (does every
name fit the panel listing, feature 326 / 328) and the quiet count walks of the Rock Ridge name
decision (feature 328). Only the listing walk describes what the panel shows and what an unpack
extracts.

## Clarifications

### Session 2026-12-15

- Q: Does a folder of an ISO 9660 volume met again (same block, same length) mark the listing
  incomplete (fail closed, as UDF / Xbox since 400) or keep 328's "listed empty, not marked"? → A:
  marked incomplete - the item's *Expected* says so (autonomous run: item)
- Q: Do the quiet fit walk and the count walks mark the listing when they meet a folder again? → A:
  no - only the listing walk marks; the quiet walks walk parts of the tree that the listing walk then
  walks itself, and a count walk meets folders the listing walk met already by design (autonomous run:
  item - *Notes*: "a count walk must stay quiet (no mark)")
- Q: Is a box shown for a folder met again? → A: no - as in the UDF and Xbox walks, the folder is
  listed empty and only the listing is marked (no new string, no window) (autonomous run: conservative,
  as 400)
- Q: Does 401's probe change? → A: 401's probe stays as the record of 401; this feature's probe
  repeats its five rows with IS-HLINK and IS-LOOP now expecting the image kept (autonomous run:
  conservative - a finished feature's record is not rewritten)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - An image with a folder met again is never deleted by a whole unpack (Priority: P1)

A user unpacks a whole disc image with "Delete archive after unpacking". When two folders of the image
name one directory (same place, same length) or a folder names one of its ancestors, the second path is
shown empty; the unpack extracts what the listing holds but does not count as complete, so the image
is kept.

**Why this priority**: this is the item - the image is deleted although a path of it was never
extracted.

**Independent Test**: probe row IS-HLINK - Unpack of the crafted image with "Delete archive after
unpacking" extracts a/x.txt and top.txt, shows no window, and the image is kept.

**Acceptance Scenarios**:

1. **Given** an ISO 9660 image whose root holds folders A and B at one block with one length and
   TOP.TXT, **When** the user unpacks the whole image with "Delete archive after unpacking", **Then**
   a/x.txt and top.txt are extracted with their contents, no window is shown, and the image is kept.
2. **Given** an image in which folder A/L names its own directory again inside itself (IS-LOOP),
   **When** unpacked the same way, **Then** the program answers, a/a1.txt, a/l/a1.txt, a/l/a2.txt,
   top.txt and zlast/z.txt are extracted, no window is shown, and the image is kept.

---

### User Story 2 - Well-formed images and folders of their own are unchanged (Priority: P1)

Images in which every folder record names its own directory (everything genisoimage / xorriso write),
and crafted images whose folders share a block with different lengths (401), list and unpack as
before: everything extracted, the image deleted when asked.

**Why this priority**: the change must not make a whole unpack of a good image fail.

**Independent Test**: probe rows IS-SHARE, IS-SHARE2, IS-MANY (image deleted, all files) and the
regression runs of features 328 and 400.

**Acceptance Scenarios**:

1. **Given** the IS-SHARE / IS-SHARE2 / IS-MANY images of feature 401, **When** unpacked with "Delete
   archive after unpacking", **Then** the files are extracted as in 401 and the image is deleted.
2. **Given** the images of feature 328's probe (genisoimage / xorriso trees, Rock Ridge names decided
   by count walks) and feature 400's probe, **When** run again, **Then** every row passes as before.

---

### User Story 3 - Loops stay bounded and quiet walks stay quiet (Priority: P2)

A crafted folder loop still opens in bounded time; the fit walk and the Rock Ridge count walks never
mark the listing.

**Why this priority**: 328's protection against loops must not be weakened, and a quiet walk that
marked the listing would fail unpacks of good images.

**Independent Test**: probe row IS-LOOP (the program answers) and 328's LOOP-RR / LOOP-J rows; the
saltests model of the rule.

**Acceptance Scenarios**:

1. **Given** feature 328's loop images, **When** opened, **Then** the main window answers as before.
2. **Given** the walk rule, **When** a quiet walk meets a folder again, **Then** nothing is marked; when
   the listing walk does, the listing is marked incomplete.

### Edge Cases

- A folder met again by a count walk during the listing walk (the listing walk met it before, the
  count walk shares its visited set): quiet, no mark; the listing walk itself never re-walks it.
- A folder met again with a different length: not met again (401) - walked for its own length,
  nothing marked.
- Out of memory while recording a visit: unchanged (400: the walk stops, the listing is incomplete).
- Joliet and non-Joliet volumes of one image: each listing walk has its own visited set (unchanged).
- Browsing or copying single files out of such an image: unchanged - only a whole unpack consults the
  mark.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: When the listing walk of an ISO 9660 volume meets a folder it met before (same start
  block and same data length), the folder MUST be listed empty (as before) and the listing MUST be
  marked incomplete, so a whole unpack fails and "Delete archive after unpacking" keeps the image.
- **FR-002**: The quiet walks of the reader (the fit walk and the Rock Ridge count walks) MUST NOT mark
  the listing when they meet a folder again.
- **FR-003**: No window, box or new UI text is shown for a folder met again.
- **FR-004**: Loops MUST stay bounded: each (block, length) pair is walked at most once per walk.
- **FR-005**: Images in which no folder is met again MUST list and unpack exactly as before (the image
  deleted after a complete unpack when asked).
- **FR-006**: The decision "does a folder met again mark the listing" MUST be a pure rule in the shared
  walk header with unit checks, used by the ISO 9660 reader.

### Key Entities

- **Visited set**: the (start block, data length) pairs a walk met; shared by the listing walk and the
  count walks it runs.
- **Listing mark**: "the listing is incomplete" - a whole unpack of such a listing fails.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Probe row IS-HLINK: the image is kept after a whole unpack with "Delete archive after
  unpacking" (before: deleted), a/x.txt and top.txt extracted, no window.
- **SC-001a** (review 2): Probe row JO-HLINK - the same layout on a Joliet volume (no quiet walks): the
  image is kept (before: deleted); a build where only the quiet walks mark fails it.
- **SC-002**: Probe row IS-LOOP: the image is kept (before: deleted), the five files extracted, the
  program answers.
- **SC-003**: Probe rows IS-SHARE, IS-SHARE2, IS-MANY unchanged (image deleted, all files); feature
  328's and 400's probes pass as before (0 FAIL).
- **SC-004**: The unit checks of the rule pass, and a mutant that marks in quiet walks or never marks
  fails them.

## Assumptions

- Assumption (autonomous run): crafted or damaged images only; genisoimage / xorriso write one record
  per directory, so no well-formed image meets a folder again.
- Assumption (autonomous run): Rock Ridge relocated folders (CL / RE) are not followed by the plug-in,
  so their records cannot make a folder met again.
- Assumption (autonomous run): `PRIVACY.md`, installer and translations are not affected (no network,
  no stored data, no UI text).

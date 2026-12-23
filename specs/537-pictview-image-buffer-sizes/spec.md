# Feature Specification: PictView refuses image sizes it cannot hold

**Feature Branch**: `537-pictview-image-buffer-sizes`
**Created**: 2026-12-23
**Status**: Draft
**Input**: User description: "Backlog item pictview-computes-image-buffer-sizes-in-32-bits (backlog/items/pictview-computes-image-buffer-sizes-in-32-bits/desc.md) - implement exactly what it describes." From backlog item pictview-computes-image-buffer-sizes-in-32-bits.

## Background (measured at b8b08e795)

The memory for a picture is computed as a 32-bit number, which starts again from zero above 4 GB. Measured with a
harness over PictView's own engine source:

- Opening a picture: Windows itself refuses the picture's memory above 2 GB, so the wrapped number is never used.
  Files claiming 65536 x 16385 or 40000 x 30000 end with "Not enough memory to process the image."
- The reduced picture for a thumbnail has no such guard: for 65536 x 16385 points PictView takes 262,144 bytes and
  tells the decoder so; the picture needs 4,295,229,440. Only the decoder's own check prevents a write behind the
  memory. This was measured with a stand-in decoder, not with a real file.
- By reading, the limit "no thumbnails of pictures over N megapixels" wraps the same way: 65536 x 65536 points
  count as 0 and pass.
- By reading, Image Information can be opened for a picture that was recognised but could not be loaded, and shows
  the wrapped size: 505,032,704 bytes for 40000 x 30000 points (true 4,800,000,000), a negative number from 2 to 4 GB.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for the batch of 2026-12-20 set the same limits, so the run keeps them

### Session 2026-12-23

- Q: Which error does a refused size give? → A: the one such pictures give today, "Not enough memory to process the image." (autonomous run: item, "the usual error")
- Q: What is the largest accepted size? → A: what a 32-bit size can state exactly, because the decoders take the size as such a number; Windows' own limit of 2 GB for the shown picture stays (autonomous run: conservative)
- Q: What happens when the reduced picture is refused? → A: as for any failure there: the ordinary decode is tried and refuses it too; the file gets no thumbnail (autonomous run: conservative)
- Q: Is the wrong size in Image Information part of this feature? → A: yes, the same mistake and of low severity; the text of the dialog stays, only its number becomes exact (autonomous run: rule, stop-rules 11)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A crafted picture cannot harm the program (Priority: P1)

A user opens, or only shows as a thumbnail, a file whose header claims a huge picture.

**Why this priority**: thumbnails are made without any action on the file itself.

**Independent Test**: drive the engine with sources claiming sizes around and above the limit, and with small files with huge claimed sizes.

**Acceptance Scenarios**:

1. **Given** a reduced picture whose size does not fit, **When** a thumbnail is made, **Then** no memory is taken and the decoder is not asked.
2. **Given** a file claiming 65536 x 16385 points, **When** it is opened, **Then** the usual message is shown.
3. **Given** an ordinary picture, **When** it is opened or shown as a thumbnail, **Then** nothing changed.

### User Story 2 - The thumbnail size limit holds for every size (Priority: P2)

**Independent Test**: unit checks of the comparison with 65536 x 65536 points and with a limit of 4096 megapixels.

**Acceptance Scenarios**:

1. **Given** a picture of 65536 x 65536 points and the default limit, **When** thumbnails are made, **Then** it is skipped as too large.
2. **Given** a limit of 4096 megapixels or more, **When** thumbnails are made, **Then** ordinary pictures still get one.

### User Story 3 - Image Information shows the true size (Priority: P3)

**Independent Test**: open a small file claiming 40000 x 30000 points, confirm the message, open Image Information.

**Acceptance Scenarios**:

1. **Given** that file, **When** Image Information is opened, **Then** the size reads 4800000000 bytes.

### Edge Cases

- A row alone does not fit; a size of exactly 4 GB (wraps to zero); a width or height of zero; a decoder reporting no bits per point.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every size of picture memory in the engine MUST be computed exactly, whatever the claimed width, height and depth.
- **FR-002**: A size that does not fit MUST be refused before memory is taken and before a decoder is asked.
- **FR-003**: A refused picture MUST end with the existing "not enough memory" result.
- **FR-004**: The thumbnail size limit MUST compare exact numbers.
- **FR-006**: Image Information MUST show the exact size, never a wrapped or negative one.
- **FR-007**: The viewer MUST stay usable and MUST NOT end for a picture of any claimed size or resolution (found while implementing: a hang and a division by zero).
- **FR-005**: Pictures that open today MUST look the same.

## Success Criteria *(mandatory)*

- **SC-001**: In all measured cases above the limit (at least three for the reduced picture) no decoder receives a wrong size; before: three of three did.
- **SC-002**: All crafted files end with a message or are not recognised; none crashes.
- **SC-003**: The pixel comparison of feature 120 gives no mismatch.

## Assumptions

- Assumption (autonomous run): the size of the file in Image Information is kept as a 32-bit number by the engine; a file over 4 GB still shows a wrong file size there (outside the item).
- Assumption (autonomous run): no new text; the change is invisible to users of ordinary pictures.

# Feature Specification: Undelete never writes a crafted NTFS stream outside the cache or the restore target

**Feature Branch**: `491-undelete-stream-names`
**Created**: 2026-12-15
**Status**: Draft
**Input**: User description: "Backlog item undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache - Undelete: a crafted NTFS stream name writes outside the cache or the restore target." From backlog item undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-15

- Q: What happens to a stream whose name cannot be used? → A: the stream is skipped and the user is told with the box Undelete already uses for a target it cannot write (*Skip / Skip all / Cancel*, the file and stream named, a new text saying the stream's name is not valid): *Skip* copies the rest of the file (its own data and its other streams), *Skip all* skips every further such stream of the operation without asking, *Cancel* ends the operation (on F3 no viewer opens) (autonomous run: item - "the stream is skipped with a message")
- Q: Which stream names are refused? → A: empty, or holding any `\`, `/` or `:` - the item's list; a name only of dots and spaces is accepted: every write opens the stream in the extended-length form, which keeps it a stream of the file, and NTFS stores such names (review 1 changed the first answer, which also refused dots and spaces after feature 477's one-name rule, on a measured wrong premise) (autonomous run: item)
- Q: Is the check made once for all routes that write a stream? → A: yes - F3 (the disk-cache copy), Copy / Move out of Undelete (the restore, also inside restored folders) and an encrypted file's raw EFS data take the same decision; the debug-only "Test Undelete on All Existing Files" command skips such a stream without a box (autonomous run: conservative)
- Q: On F3, what happens when every data stream of the record was skipped, so no copy was written? → A: the view fails as a failed copy does today - no viewer opens on a file that was never written, the disk-cache entry is released as for a failed copy; on a restore such a record writes nothing (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A crafted stream name cannot place a file outside the chosen folder (Priority: P1)

A user opens a disk image (or a volume) in Undelete and restores a deleted file (Copy, F5) into a
folder, or views it (F3). The file's NTFS record carries a named stream whose name, read from the
image, is `\..\..\Startup\x.bat`. Today the program writes that stream's data to a file two folders
above the restore target (or above the disk-cache folder on F3), without any question: whoever
crafted the image chooses where data lands on the user's disk.

**Why this priority**: a write outside the place the user chose, reachable from an image the user
only opens; Undelete is on by default and an image needs no elevation.

**Independent Test**: restore and view such a file from a test image: no file appears outside the
target folder or the cache folder, a box names the skipped stream.

**Acceptance Scenarios**:

1. **Given** a deleted file with a stream named `\..\..\esc.txt`, **When** the user restores it into
   `<folder>`, **Then** no file appears outside `<folder>`, a box names the stream, and after *Skip*
   `<folder>\<file>` holds the file's own data and its well-named streams.
2. **Given** the same file, **When** the user views it (F3), **Then** no file appears outside the
   disk-cache folder, a box names the stream, and after *Skip* the viewer shows the file.
3. **Given** the stream name uses `/` instead of `\`, **Then** the same.

---

### User Story 2 - A stream named as the file's own data cannot replace or disturb it (Priority: P2)

A stream named `:$DATA` makes `<file>::$DATA` - the file's own data. Today the restore asks a false
"file exists, overwrite?" question about the file it has just written, and the file's other streams
are lost.

**Independent Test**: restore such a file: no overwrite question, a box names the stream, the file's
own data and its well-named stream are restored.

**Acceptance Scenarios**:

1. **Given** a deleted file with streams `:$DATA` and `Zone.Identifier`, **When** the user restores
   it, **Then** the box names the `:$DATA` stream, the file holds its own data and its
   `Zone.Identifier` stream.

---

### User Story 3 - Files with well-named streams restore as before (Priority: P1)

**Independent Test**: a deleted file with a stream `Zone.Identifier` restores and views without any
box, the stream restored with its data.

**Acceptance Scenarios**:

1. **Given** a deleted file with well-named streams only, **When** restored or viewed, **Then** no box
   appears and every stream is restored byte for byte.

### Edge Cases

- A stream name of only dots and spaces (`.. `): a real stream of the file (written in the
  extended-length form, nothing trims it) - restored without a box, as before.
- A record whose only data stream is a refused named stream (no unnamed stream): nothing is written
  for it after *Skip*; no file is created inside an existing file of the same name; on F3 no viewer
  opens.
- *Skip all*: later refused streams of the same operation are skipped without a box.
- *Cancel* on a restore: the operation ends before anything of that file is written (the streams
  are decided before the file is created); files restored before stay.
- An encrypted file: the refused stream is left out of the raw EFS data as well.
- A legal stream name of the maximum length (255 UTF-16 units) is still accepted.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A deleted file's named stream whose name is empty or holds `\`, `/` or `:` MUST never be
  appended to a target path - not on F3 (the disk-cache copy),
  not on Copy / Move out of Undelete (also inside restored folders), not into an encrypted file's raw
  EFS data.
- **FR-002**: Such a stream MUST be reported with a *Skip / Skip all / Cancel* box naming the file and
  the stream; *Skip* continues with the file's other data, *Skip all* skips further such streams of the
  same operation without a box, *Cancel* ends the operation.
- **FR-003**: A skipped stream MUST NOT stop the file's own data and its well-named streams from being
  copied, and the file's times MUST still be set as before.
- **FR-004**: Streams with valid names MUST be restored and viewed exactly as before.
- **FR-005**: The decision MUST be a pure rule in a header under `src/common/` with `saltests` checks
  (feature 477's one-name check without its dots-and-spaces part).
- **FR-006**: The new box text MUST be translated for every enabled language (two-stage `.slt`
  refresh of the module `undelete`).

### Key Entities

- **Named stream of a deleted file**: name (read from the image or volume, untrusted), data.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the probe's crafted images, 0 files are written outside the restore target or the
  disk-cache folder (before: 2 of 2 escaping images wrote outside both).
- **SC-002**: Every crafted image shows a box naming the stream on F3 and on restore; the control image
  shows none.
- **SC-003**: In every image the restored file holds its own data and its well-named stream.
- **SC-004**: `saltests` passes with checks of the rule; the rule switched off fails them.

## Assumptions

- Assumption (autonomous run): raw volumes (`\\.\X:`) need admin rights and are not driven; they use
  the same copy routine as an image.
- Assumption (autonomous run): the encrypted-file route cannot be driven (an EFS certificate and an
  encrypted record are needed); it is covered by the shared rule and code review.
- Assumption (autonomous run): FAT and exFAT have no named streams; only NTFS records are affected.

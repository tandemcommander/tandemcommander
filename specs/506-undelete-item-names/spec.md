# Feature Specification: Undelete never restores a crafted file or folder name outside the target

**Feature Branch**: `506-undelete-item-names`
**Created**: 2026-12-16
**Status**: Draft
**Input**: User description: "Backlog item undelete-a-crafted-deleted-file-or-folder-name-restores - implement exactly what it describes." From backlog item undelete-a-crafted-deleted-file-or-folder-name-restores.

## Clarifications

### Maintainer decisions

- Stability and security come first; no regression is acceptable: test the fix explicitly and in detail - every case of Expected measured before and after the fix, the regression probes of the whole area (every earlier feature's probe that touches the changed code), negative controls, and an independent review that re-runs the measurements and looks for regressions; each result recorded in the fix-log - the maintainer's request (2026-12-15) - binding

### Session 2026-12-16

- Q: Refuse with a Skip / Skip all / Cancel box, or offer the damaged-name dialog to rename the item? → A: the Skip / Skip all / Cancel box (the same kind feature 491 gives a stream name); renaming is left out - the damaged-name dialog is the FAT first-byte repair and would let a typed name become a path again (autonomous run: conservative)
- Q: Which names are "not one name"? → A: exactly the item's rule: empty, any `\`, `/` or `:`, or only dots and spaces (the core's one-name rule of feature 477). Other characters Windows forbids are left to the file system (it refuses them with its own error, no escape) (autonomous run: item)
- Q: Is the name checked as read from the volume or as it would be written? → A: both - the name as read decides first (a refused name is never numbered as a duplicate and never offered for the damaged-name repair), and the name finally chosen (after the FAT first-character repair, where the user types it) is checked again (autonomous run: conservative)
- Q: What does Cancel in the new box end? → A: the whole restore, also when the item lies inside a restored folder; measured before: a Cancel answered inside a folder ended only that folder's list and the restore went on with the next items of the parent (autonomous run: conservative - the box's Cancel must mean what it says)
- Q: A deleted folder named exactly ".." in the panel listing? → A: it is not listed: the panel reserves ".." for its own up-dir item; listed beside it, the program leaked memory (measured) and Enter on it would leave the folder instead of opening it. The folder is still reached by restoring its parent, and then refused by the box (autonomous run: conservative)
- Q: The partial-recovery question ("recover only part of the file?") answered No returned the same "stop" as Cancel, so the rest of the folder was silently not restored - with Cancel now reaching the top, No would end the whole restore. What does No do? → A: No skips only that file (its partial copy is removed as before); Cancel ends the restore (autonomous run: conservative - the question's own meaning, found on the way)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A crafted deleted file never lands outside the chosen folder (Priority: P1)

A user opens a disk image (or volume) in Undelete and restores deleted files with Copy (F5) or Move (F6)
into a folder. One deleted file's name, read from the image, is a path such as `..\..\x.txt` or
`a/../../../x.txt`. The file is not written anywhere; a box names it and says its name is not a valid
file or folder name on Windows, with Skip / Skip all / Cancel. The other files are restored normally.

**Why this priority**: the defect writes a file the image chooses into a folder the user did not choose
(for example a startup folder) - a security defect.

**Independent Test**: probe images with such names (NTFS, FAT long names, exFAT); restore; nothing appears
outside the target folder, one box per crafted name, the well-named files restored with their data.

**Acceptance Scenarios**:

1. **Given** a deleted file named `..\..\f.txt` in a restored folder, **When** the user restores it, **Then** a box names it, Skip leaves it out, nothing is written outside the target, the folder's other files are restored.
2. **Given** a deleted file named `name:stream`, **When** restored, **Then** the box appears and no file `name` (with a stream) is created in the target.
3. **Given** a deleted file named `..`, **When** restored, **Then** the box appears (no "already used for a directory" error from the file system).
4. **Given** two crafted names, **When** the user answers Skip all on the first, **Then** the second is left out without a box.
5. **Given** a crafted name, **When** the user answers Cancel, **Then** the restore ends: nothing after it is written, also items of the parent folders that come later.

---

### User Story 2 - A crafted deleted folder never lands outside the chosen folder (Priority: P1)

The same for a deleted folder: a folder named `..\..\d` or `..` (nested `..` folders climb one level each)
is not created and nothing of its contents is written; the box names it.

**Why this priority**: the same escape through the folder route, deeper with every nested `..`.

**Independent Test**: probe images with such folders on the three file systems.

**Acceptance Scenarios**:

1. **Given** a deleted folder `..\..\d` holding a file, **When** its parent is restored, **Then** one box, Skip leaves the folder and its contents out, nothing outside the target.
2. **Given** a folder `..` holding a folder `..` holding a file, **When** restored, **Then** one box for the outer folder, nothing written outside the target.
3. **Given** a folder named `.. ` (dots and a space), **When** restored, **Then** the box (no file-system error 123).

---

### User Story 3 - Well-named items are restored exactly as before (Priority: P1)

Every name that is one name - also names starting with a dot, numbered duplicates, names outside ASCII,
FAT names repaired in the damaged-name dialog - is restored as before, with no new box.

**Independent Test**: the control images of this probe and the probes of the area's earlier features
(114, 115, 148, 324, 489, 491) give the same results as before.

**Acceptance Scenarios**:

1. **Given** a folder `okdir` with a file and a file `ok.txt`, **When** restored, **Then** no box, everything restored with its data.

---

### User Story 4 - The listing of a crafted ".." folder does not disturb the panel (Priority: P3)

A folder named exactly `..` on the image is not shown as a second up-dir item; the program lists the rest
of the folder and closes without a leak.

**Acceptance Scenarios**:

1. **Given** a deleted folder named `..` inside a folder, **When** the user opens that folder in the panel and later closes the program, **Then** the panel shows one up-dir item and the program ends normally (no leak report in the Debug build).

### Edge Cases

- A refused name that occurs twice is not numbered (numbering `..\..\x` would still be a path).
- A FAT short name whose first byte was lost and whose name is refused: the box, not the damaged-name dialog.
- A name typed in the damaged-name dialog that is not one name: refused by the same box.
- Skip of a folder: its whole contents are left out; the overall progress still reaches its end.
- F3 (View) of a crafted file: unchanged - the core refuses it (feature 477).
- Raw volumes and encrypted (EFS) files take the same restore route (not driven: admin rights, an EFS certificate).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A deleted file or folder whose name read from the volume is not one name (empty; containing `\`, `/` or `:`; only dots and spaces) MUST never be joined to the restore target: nothing of it is created or written.
- **FR-002**: Such an item MUST get a box naming it (its source path) with Skip / Skip all / Cancel and a text saying the name is not a valid file or folder name on Windows, so the item cannot be recovered; the text is translated for every enabled language.
- **FR-003**: Skip MUST leave the item (a folder: with everything in it) out and go on; Skip all MUST leave out every later such item of the same operation without a box; Cancel MUST end the whole restore operation, also from inside a folder being restored.
- **FR-004**: The name finally chosen for an item (after the FAT first-character repair) MUST pass the same check.
- **FR-005**: A refused name MUST NOT be changed by the duplicate numbering.
- **FR-006**: The decision MUST be a pure rule in a header under `src/common/` with `saltests` checks.
- **FR-007**: The panel listing MUST NOT list a folder named exactly `..` from the volume beside its up-dir.
- **FR-008**: Every well-named item MUST be restored exactly as before (names, numbering, content, boxes); Copy and drag and drop behave alike (Undelete offers no Move).
- **FR-009**: Answering No to the partial-recovery question MUST leave only that file out; the following items are restored.

### Key Entities

- **Deleted item**: a file or folder record of the volume with its name as read; restored by name into the target folder.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: On the probe images (NTFS, FAT long names, exFAT; files and folders; `\`, `/`, `:`, `..`, `.. `): 0 files or folders created outside the target folder after the fix (51 FAIL rows before).
- **SC-002**: Exactly one box per crafted item (one per Skip all), 0 boxes on the control images.
- **SC-003**: Cancel inside a folder leaves 0 later items written.
- **SC-004**: The probes of the area's earlier features give the same rows as with the build before the fix; `saltests` 0 failed.

## Assumptions

- Assumption (autonomous run): the box uses the program's standard Skip / Skip all / Cancel error box and a new string of the Undelete module (8 languages by the translation refresh).
- Assumption (autonomous run): Move out of Undelete is the same operation as Copy (nothing is deleted from an image); both are checked by the probe. Measured: Undelete does not offer Move (F6) at all (no `FS_SERVICE_MOVEFROMFS`; `probe/result_move_not_offered.txt`) - the restore routes are Copy (F5) and drag and drop (the same `CopyFileList`; drag and drop needs a real mouse: NOT DRIVEN).
- Out of scope: F3 (the core already refuses), names with other characters Windows forbids (the file system refuses them itself).

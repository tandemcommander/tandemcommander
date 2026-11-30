# Feature Specification: Portable Devices - copy, move, delete, create folder and rename on a phone or other portable device

**Feature Branch**: `433-portables-file-ops`
**Created**: 2026-11-30
**Status**: Draft
**Input**: User description: "Backlog item portable-devices-file-operations (backlog/items/portable-devices-file-operations/desc.md) - implement exactly what it describes." From backlog item portable-devices-file-operations.

## Background

GitHub issue #36 (the maintainer, 2026-11-30, in Czech): with an Android phone (Samsung S25)
connected and file transfer allowed, **no operation works** in the *Portable Devices* plug-in -
neither copy nor delete, in neither direction; copying from a Windows 11 folder shows an error box.

Measured at `2e06e1a5` by reading. The *Portable Devices* plug-in (file system `pd:`, shipped and on
in the default build) came from upstream as a browser only: it advertises no file-operation service
(its list of supported services is empty apart from its icon), and every file-operation method of its
framework is a stub that refuses. The program therefore offers nothing: copying from a disk panel
into the device panel finds no "copy from disk" service and leaves the target empty (the box of the
issue), and Copy / Move / Delete / Create Directory / Rename inside the device panel are unavailable.
No portable device is connected to the build machine, so the defect is shown by reading; it is
reachable for every device.

The item's *Expected* was not written when it was imported; this spec writes it from the *Problem*:
the ordinary file operations of a two-panel file manager on a portable device.

## Clarifications

### Maintainer decisions

- (none - the item has no `## Decisions`)

### Session 2026-11-30

- Q: Which operations does the feature give the device panel? → A: Copy and Move from the device to a disk folder, Copy and Move from a disk folder to the device, Delete, Create Directory and Rename (quick rename) on the device. The issue names copy and delete in both directions; move is copy + delete of the source, and create-folder / rename are the primitives the copy of a folder and the safe overwrite need anyway (autonomous run: item - *Problem* "no operation works ... in either direction")
- Q: Copy between two places on the device (both panels on a device), view (F3) of a device file, properties, attributes? → A: Not part of this feature; a target on the device for a copy *from* the device is refused with the program's standard "only a disk path" message (autonomous run: conservative - keeps the existing behaviour for every case the item does not name)
- Q: A file of the same name exists at the target - what happens? → A: The program's standard overwrite question (Yes / All / Skip / Skip all / Cancel). On the disk the new content is written to a temporary file beside the target and takes the target's place only when it is complete (rule 105). On the device the existing file is first renamed aside, the new file is written under the name, and only then is the renamed old file deleted; when the write fails the old file gets its name back - the user's file is never deleted before its replacement is complete (autonomous run: rule - *Never lose the user's data*, 105)
- Q: A device name that Windows cannot hold (a `:`, `?`, `*`, a trailing dot, a reserved name such as `CON`)? → A: The item is refused with a message naming it and skipped; the name is never changed or cut into another name (autonomous run: rule - "a path or name is never cut", 097)
- Q: When is the source of a Move removed? → A: Only after its copy is known to be complete: from the device, when the local file is complete, flushed and closed and as long as the device says the source is; to the device, when the device has accepted the whole new file and reports it with the same size. A folder is removed only when everything in it is gone. Anything else keeps the source and reports it (autonomous run: rule - *Never lose the user's data*, 138 / 139)
- Q: How does Delete treat a folder on the device? → A: Its content is deleted item by item, and the folder only when everything in it is known to be gone; a folder that cannot be listed whole is not deleted (autonomous run: rule - "a safe-to-delete check fails closed", 098 / 133)
- Q: Confirmation for deleting a non-empty folder? → A: The program's setting *Confirm on delete of non-empty directory* is honoured (Yes / All / Skip / Skip all / Cancel), as for a disk (autonomous run: conservative - the existing behaviour of the program)
- Q: How is the feature verified without a phone on the build machine? → A: A simulated device built only into the Debug build (switched on by an environment variable, a folder standing for the device's storage) lets a hidden-desktop probe drive every operation through the real program and the real plug-in code; the check on a real Android phone is owed to a person before the release (autonomous run: rule - stop-rules §2.7 / rule 9)
- Q: Device-level and storage-level items (the device itself, its storage) - can they be deleted, copied, renamed? → A: No; operations work on files and folders inside a storage, and an attempt on a device or storage is refused with a message (autonomous run: conservative)
- Q: A move from a USB stick (Windows shows it as a portable device too) onto a disk file of the same name? → A: Refused with a message: the disk file may be the very device file seen through its drive letter; both stay (autonomous run: rule - same-file decisions by identity, 103; the identity cannot be read through WPD, so the conservative refusal; review 2)
- Q: Rename to a name that already exists on the device? → A: Refused with a message; nothing is overwritten by a rename (autonomous run: conservative)
- Q: How deep may a copied or deleted folder tree be? → A: At most 128 levels counting the selected item itself (the selected folder and 127 below it; the SFTP plug-in's limit, feature 139); the level beyond it is refused with a message and kept, with every folder on the way to it (autonomous run: conservative; wording corrected after the review)
- Q: Does a transfer stopped part-way leave anything at the target? → A: No partial file: a partly written disk file is removed (or, when replacing, the temporary file is removed and the original stays); a device file whose data were not all sent is never committed (autonomous run: rule - *Never lose the user's data*)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Copy files from the phone to the computer (Priority: P1)

A user opens the phone in one panel (Portable Devices → the phone → its storage → a folder), a disk
folder in the other, selects photos or a folder and presses F5. The files arrive in the disk folder
with their names, sizes and content.

**Why this priority**: the commonest use of a phone in a file manager; today it is impossible.

**Independent Test**: on the simulated device: select a file and a folder with a subfolder, F5 to a
disk folder; every file arrives byte-identical.

**Acceptance Scenarios**:

1. **Given** the device panel shows a folder with `a.jpg` and the folder `Sub` (holding `b.txt`), **When** the user copies both to `D:\Target`, **Then** `D:\Target\a.jpg` and `D:\Target\Sub\b.txt` exist with the device's content and the device is unchanged.
2. **Given** `D:\Target\a.jpg` already exists, **When** the user copies `a.jpg` again and answers Skip, **Then** the disk file is unchanged; answering Yes replaces it with the device's content.
3. **Given** a device file whose read fails part-way, **When** it is copied over an existing disk file, **Then** the existing disk file keeps its old content and an error names the file.
4. **Given** a device file named `a:b.txt`, **When** it is copied to the disk, **Then** it is refused with a message naming it, the other selected files are still copied.

---

### User Story 2 - Copy files from the computer to the phone (Priority: P1)

A user selects files or folders in a disk panel and presses F5 with the device folder in the other
panel (or types a `pd:` path). The files appear on the device.

**Why this priority**: the other direction of the issue.

**Independent Test**: on the simulated device: copy a file and a nested folder from the disk; the
device storage holds them byte-identical.

**Acceptance Scenarios**:

1. **Given** the other panel shows a device folder, **When** the user copies `x.txt` and the folder `F` (holding `y.txt`) there, **Then** the device folder holds `x.txt` and `F\y.txt` with the same content.
2. **Given** the device folder already holds `x.txt`, **When** the user copies `x.txt` and answers Yes, **Then** the device's `x.txt` has the new content and no other file is left behind; answering Skip leaves it unchanged.
3. **Given** a write to the device fails part-way while replacing `x.txt`, **Then** the device's old `x.txt` is still there under its name with its old content, and an error names the file.
4. **Given** a copied folder already exists on the device, **Then** its content is merged (files inside are asked about one by one), not refused.
5. **Given** the target path names a device or a storage root above the storages, or a folder that does not exist, **Then** the user is told and can correct the path; nothing is written.

---

### User Story 3 - Delete on the phone (Priority: P1)

A user selects files and folders on the device and presses F8 (Delete), confirms, and they are gone.

**Why this priority**: named by the issue.

**Independent Test**: on the simulated device: delete a file and a nested folder; both are gone, the
neighbours stay.

**Acceptance Scenarios**:

1. **Given** a device folder with `a.txt`, `b.txt` and `F\c.txt`, **When** the user deletes `a.txt` and `F` and confirms, **Then** only `b.txt` is left.
2. **Given** a file inside a folder cannot be deleted, **Then** the folder is not deleted, the error names the file, and the rest of the selection is still processed (or the user cancels).
3. **Given** the user answers No to the delete question, **Then** nothing is deleted.

---

### User Story 4 - Move, create folder, rename on the phone (Priority: P2)

F6 moves files between the device and a disk folder (both directions); F7 creates a folder on the
device; quick rename renames a device file or folder.

**Why this priority**: the remaining everyday operations; they reuse the copy and delete of P1.

**Independent Test**: on the simulated device: move a file each way, create a folder, rename a file.

**Acceptance Scenarios**:

1. **Given** a device file, **When** it is moved to a disk folder, **Then** it is in the disk folder and gone from the device; a move whose copy failed keeps the device file.
2. **Given** a disk file, **When** it is moved to the device, **Then** it is on the device and gone from the disk; a move whose copy failed keeps the disk file.
3. **Given** a device folder, **When** the user creates the folder `New` (F7), **Then** it appears, focused; a name that exists is refused.
4. **Given** a device file `a.txt`, **When** it is renamed to `b.txt`, **Then** the device holds `b.txt` with the same content; renaming to an existing name is refused.

---

### Edge Cases

- The device is unplugged during an operation: the operation stops with an error; a partly written disk file is removed (or, when replacing, the original kept); a partly written device file is not committed.
- The user presses Cancel in the wait window: the operation stops after the current file; a file being replaced keeps its old content.
- A device file has the same name as another with only a different letter case: names are compared the way the device folder does it - case-insensitively - when deciding "exists".
- A selection on the device level (the devices themselves) or the storage level: the operation is refused with a message; nothing happens.
- A path too long for a buffer: refused with a message, never cut.
- A folder tree deeper than 128 levels (the selected folder and 127 below it): the level beyond the limit is refused with a message; a copy or
  move leaves it out, a delete keeps it and every folder on the way to it (the user asked for the rest to
  be deleted, so what was reached above the limit is deleted).
- Two device items that map to one disk name (`A.txt` and `a.txt` in one device folder copied to the disk): the second asks to overwrite the first like any existing file.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The device panel MUST offer Copy and Move to a disk folder for files and folders inside a device storage; folders are copied with everything in them.
- **FR-002**: The program MUST accept a copy or move from a disk folder into a device folder (the other panel, a typed `pd:` path, or a drop), files and folders.
- **FR-003**: The device panel MUST offer Delete for files and folders inside a device storage, after the program's standard delete question.
- **FR-004**: The device panel MUST offer Create Directory and quick Rename inside a device storage.
- **FR-005**: A file that exists at the target MUST be overwritten only after the program's standard overwrite question; the existing file keeps its content until the new one is complete, on the disk and on the device.
- **FR-006**: The source of a move MUST be removed only when its copy is known to be complete; a folder only when everything in it is gone.
- **FR-007**: A device folder MUST be deleted only when everything in it is known to be deleted; a folder that cannot be listed whole is not deleted.
- **FR-008**: A device name that cannot be a Windows file name MUST be refused with a message naming it, never changed; a path that does not fit a buffer is refused, never cut.
- **FR-009**: Every failure MUST be reported with the item's name and the reason (Skip / Skip all / Cancel where more items follow); Cancel in the wait window stops the operation.
- **FR-010**: After an operation the device panel MUST show the new state (refreshed), and a disk panel that received files is refreshed by the program.
- **FR-011**: Operations on the device level or the storage level (the devices, their storages) MUST be refused with a message.
- **FR-012**: The new texts MUST be translated in every enabled language.
- **FR-013**: The Debug build MUST contain a simulated device (off unless an environment variable names its folder) so that the operations can be checked without a phone; the Release build contains none of it.

### Key Entities

- **Device object**: a file or folder on the device, known by the device's object identity (not by its name), with a name, a size and a kind (file / folder / storage).
- **Device path**: `pd:\<device>\<storage>\<folder>...` - the names the panel shows, resolved to a device object by walking the folders.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: On the simulated device every row of the probe - copy each way (file, nested folder), overwrite Yes / Skip each way, a failed replacement each way, move each way, delete (file, nested folder), create folder, rename - passes, and the files compare byte-identical.
- **SC-002**: In no probe row does a user's file lose its content: every failed replacement leaves the old file under its name.
- **SC-003**: The disabled operations of the issue (F5 into the device panel, F5 / F8 in it) are available in the device panel after the change.
- **SC-004**: The build, the encoding check, the unit tests and the translation check pass; the Release build carries no simulated device.

## Assumptions

- Assumption (autonomous run): the device's own rules decide what is allowed (a read-only storage, a protected folder); the program reports the device's refusal.
- Assumption (autonomous run): a real MTP device keeps an object's identity across a rename (WPD object identifiers are not names); the safe overwrite on the device relies on it, and the simulated device keeps it too.
- Assumption (autonomous run): a new file is sent to the device with its name and exact size only (no media type); the device decides how to catalogue it.
- Assumption (autonomous run): checking on a real Android phone is owed to a person (the release checklist); the build machine has no portable device.
- Assumption (autonomous run): progress is shown in the program's wait window with the current item's name and a Cancel button (as the SFTP plug-in does), not a byte progress bar.

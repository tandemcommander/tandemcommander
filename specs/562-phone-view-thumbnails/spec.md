# Feature Specification: Look at the photos on a phone - large folders, viewing, opening, thumbnails

**Feature Branch**: `562-phone-view-thumbnails`
**Created**: 2026-12-28
**Status**: Draft
**Input**: From backlog item portables-open-view-and-thumbnails-of-phone-files. "Phone panel: a large folder freezes, files do not open, no thumbnails" (GitHub issue #42). Expected: "A folder with thousands of photos opens without freezing the program: a wait window with *Cancel* appears after a moment, the windows answer, and a cancelled listing leaves the panel in a usable folder - never a part shown as the whole. F3 shows a phone's file in the viewer the user has set for its type; a long transfer can be cancelled. Enter and a double-click open the file in the program Windows has for it. The *Thumbnails* view shows previews of the phone's pictures; reading them never blocks the panel and ends when the folder is left. A phone that is locked or unplugged during any of these gives a message, not a freeze. The simulated device proves the listing with thousands of slow objects, the cancel, F3, opening and thumbnails; a real phone is checked by a person."

## Clarifications

### Maintainer decisions

- An opened file is only for reading: Enter and a double-click open a temporary copy, and changes made to it are never written back to the phone - writing back would put the user's data at risk (2026-12-28) - binding
- Previews appear in the *Thumbnails* view only, the way the program works for a disk now; *Tiles* keep their icon - the phone's panel behaves like a disk panel (2026-12-28) - binding
- A picture for which the phone has no ready thumbnail shows only the icon of its type; the whole picture is never read to make one - the phone must not be loaded (2026-12-28) - binding
- A cancelled listing returns to the previous folder; a part of the folder is never shown - it would look like the whole (2026-12-28) - binding

### Session 2026-12-28 (autonomous run)

- Q: What is the previous folder when the panel was not on the device (typed path, start of the program, the other panel's path)? → A: where the panel was before, a disk folder too; at the start of the program the usual rescue folder of the program (autonomous run: maintainer decision 4)
- Q: What does a cancelled *Refresh* of the shown folder do? → A: the panel keeps the last complete listing it has; nothing is marked as complete that is not (autonomous run: maintainer decision 4)
- Q: What if the phone never answers, also to the cancel? → A: the program stops waiting a moment after *Cancel*, leaves that one request behind and works on; a later attempt gets a new connection. The number of such left requests is limited, after which the plug-in says that the device does not answer (autonomous run: item *Notes* - "the fix must hold for both possible causes")
- Q: How is the copy marked as "only for reading"? → A: by the read-only attribute, so the other program says it itself; no extra question of ours (autonomous run: item *Approach* 3)
- Q: A program file on the phone (`.exe`)? → A: opened as one from an archive: from its temporary copy, without another question (autonomous run: item *Approach* 3)
- Q: Which files are asked for a preview? → A: pictures and videos by the kind or extension; others show their icon and are not asked (autonomous run: conservative - "the phone must not be loaded")
- Q: Which operations besides the panel's listing wait for the device in the main window? → A: the search for a file or folder on the device, the list of devices, creating a folder, renaming and the target check of a copy use the same way of waiting; the copy itself has its progress window already (autonomous run: item *Expected* - "a phone that is locked or unplugged during any of these gives a message, not a freeze")

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A large folder opens and can be left (Priority: P1)

A user enters `Camera` with thousands of photos. The program shows a wait window after a moment, its windows answer, and the folder appears complete - or the user cancels and is where they were.

**Why this priority**: the program freezes today and has to be ended.

**Independent Test**: a simulated device with thousands of files and a delay for every request, and one whose request never returns.

**Acceptance Scenarios**:

1. **Given** a folder with 3,000 files on a device that answers slowly, **When** it is entered, **Then** a wait window with a way to cancel appears within 2 seconds, the main window answers the system throughout and the whole folder is shown at the end.
2. **Given** the same, **When** the user cancels, **Then** the panel shows the folder it had before, complete and usable.
3. **Given** a request that never returns, **When** the user cancels, **Then** the program is usable within a few seconds, and another folder of the device or a disk can be opened.
4. **Given** the shown folder, **When** a refresh is cancelled, **Then** the last complete listing stays.
5. **Given** a device that cannot read properties in bulk, **When** the folder is entered, **Then** it is listed one by one with the same content.
6. **Given** a folder one of whose objects the device cannot describe, **When** it is entered, **Then** one error is shown and the panel is at the parent folder (behaviour of feature 434).

### User Story 2 - F3 shows a file of the phone (Priority: P1)

**Independent Test**: F3 on a text and on a picture of the simulated device; a slow and a broken transfer.

**Acceptance Scenarios**:

1. **Given** a file on the device, **When** F3 is pressed, **Then** the viewer set for its type shows its content.
2. **Given** a long transfer, **When** the user cancels, **Then** no viewer opens and no part of the file is left.
3. **Given** a device that stops in the middle or sends less than the file has, **When** F3 is pressed, **Then** a message says so and no viewer opens with a part.
4. **Given** a file changed on the device since it was viewed, **When** F3 is pressed again, **Then** the new content is shown.

### User Story 3 - Enter and a double-click open a file (Priority: P1)

**Independent Test**: Enter on a file whose type has a test program registered in the test's own environment.

**Acceptance Scenarios**:

1. **Given** a file on the device, **When** Enter is pressed or it is double-clicked, **Then** the program Windows has for its type gets a temporary read-only copy with the same content and name.
2. **Given** such an opened copy, **When** it is changed by force, **Then** the file on the device stays as it was.
3. **Given** the opened program still runs, **When** other files are opened or viewed, **Then** its copy stays until the plug-in or the program ends.

### User Story 4 - The *Thumbnails* view shows previews (Priority: P2)

**Independent Test**: a folder with pictures with and without a ready preview on the simulated device; the log of its requests.

**Acceptance Scenarios**:

1. **Given** pictures with a ready preview, **When** the *Thumbnails* view is shown, **Then** each shows it; those without one show the icon of their type.
2. **Given** any of them, **When** the previews are read, **Then** the content of no picture is requested.
3. **Given** slow previews or one that never comes, **When** the user works in the panel or leaves the folder, **Then** the panel answers at once and the reading ends.
4. **Given** the *Tiles* view, **When** it is shown, **Then** it shows icons only and no preview is requested.
5. **Given** a plug-in of an older version, **When** its panel is shown in *Thumbnails*, **Then** it behaves as before.

### Edge Cases

- the phone is unplugged or locked before, during and after a listing, a transfer and the previews;
- names Windows cannot have on a disk (`a:b.txt`, `CON`, a trailing dot or space, a very long name), two objects of one name;
- an empty file; a file without a known size or time; a file larger than the space on the disk;
- the program is closed, the panel changes its path or the plug-in is unloaded while a request does not return;
- both panels on the same device; a copy running while a folder is entered;
- a broken, huge or absurd preview.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: No request to the device MUST be made in the thread of the main window; its windows MUST answer while a request is waited for.
- **FR-002**: Waiting MUST show a window with a way to cancel after a moment (also by Esc), and a cancel MUST end the waiting within 5 seconds, also when the device never answers. A request that changes the device (rename, delete, create, and the writing while a replaced file is set aside) is given 15 seconds after Cancel, so that its result is known and the old file gets its name back; when it is left even then, the user MUST be told that the result is not known.
- **FR-003**: A cancelled or failed listing MUST leave the panel in a usable folder with a complete listing; a part MUST never be shown.
- **FR-004**: A folder MUST be read in batches, with one by one as the way for devices without batches, and with the same result.
- **FR-005**: The failed-listing behaviour of feature 434 MUST stay.
- **FR-006**: F3 MUST show the file in the viewer set for its type, from a temporary copy that is whole, or show an error.
- **FR-007**: Enter and a double-click MUST open a read-only temporary copy in the associated program; nothing MUST ever be written to the device by it.
- **FR-008**: Temporary copies MUST have a name Windows can hold, MUST not be shared by different files or versions, and MUST be removed the way the program removes its other temporary copies.
- **FR-009**: The *Thumbnails* view MUST show the previews the device has ready; the content of a file MUST never be read for one; without one the icon of the type stays.
- **FR-010**: Reading previews MUST NOT block the panel and MUST end when the folder is left.
- **FR-011**: *Tiles* and the other views MUST stay as they are.
- **FR-012**: The addition to the plug-in interface MUST be append-only; plug-ins built for an older version MUST behave as before.
- **FR-013**: A device that is unplugged or locked during any of these MUST lead to a message (for previews: to the icon), not to a freeze or a crash.
- **FR-014**: The simulated device MUST be able to show slow requests, requests that never return, a lost device and previews, and MUST keep real devices out while it is used.
- **FR-015**: `CHANGELOG.md` MUST describe the change; `PRIVACY.md` MUST stay true.

### Key Entities

- **Listing**: the complete content of one folder of the device at one time.
- **Temporary copy**: a whole copy of one version of one file, for viewing or opening.
- **Preview**: a small picture the device has ready for a file.

## Success Criteria *(mandatory)*

- **SC-001**: 3,000 files at 20 ms per request: the main window answers the system the whole time (before: not at all for minutes), and the folder is shown in a tenth of the former time or less where the device reads in batches.
- **SC-002**: After a cancel the panel is usable within 5 seconds, both for slow answers and for one that never comes; it shows the folder it had before with all its items.
- **SC-003**: F3 and Enter deliver a byte-identical copy; 0 bytes change on the device.
- **SC-004**: All ready previews of a folder are shown; the number of requests for the content of pictures is 0.
- **SC-005**: The file operations of feature 433 and the failed-listing rows of 434 pass as before.

## Assumptions

- Only the simulated device is used by the run; the check with a real phone is a line of the release checklist.
- Thumbnails depend on what the phone offers; a phone without ready previews shows icons.
- The property page of a file, searching in files and editing (F4) on the device stay unavailable as they are.

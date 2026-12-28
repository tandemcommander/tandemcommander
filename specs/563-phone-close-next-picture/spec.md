# Feature Specification: Phone panel - Close stops a reading, the viewer goes to the next picture

**Feature Branch**: `563-phone-close-next-picture`
**Created**: 2026-12-28
**Status**: Draft
**Input**: From backlog item phone-panel-close-of-the-wait-window-and-next-picture. "Phone panel: Close does not stop a reading, the viewer has no next picture". Expected: "(1) One click on the close button of the wait window ends the reading of a phone folder: the window goes away and does not come back, the panel stays as it was within the times of 562. A press is never lost, in every place that uses this wait window, not only for phones. Esc works as before. (2) In a viewer opened by F3 on a file of a phone, next / previous / first / last go through the files of that folder in the order of the panel, as on a disk. The next file is copied from the phone when it is asked for, with a wait window that can be cancelled; after a cancel or an error the viewer keeps the picture it shows. The program and the viewer answer all the time. When the panel has left the folder, the viewer behaves as it does for a disk panel that has left its folder. (3) A probe presses the close button once, with the main window really being activated by the click, and fails on the build before the repair."

## Clarifications

### Maintainer decisions

None in the item.

### Session 2026-12-28 (autonomous run)

- Q: May the plug-in interface get a new service so that a viewer can ask for a neighbour without having it copied? → A: no; the interface is the maintainer's. The viewers of the program that ask only to enable their buttons find out in another way (autonomous run: stop-rules §1, conservative)
- Q: Which viewers get next / previous for a file of a phone? → A: the built-in viewer, PictView, Code Viewer and Database Viewer - the shipped viewers that have the commands; a viewer of somebody else stays without them as today, because it could ask only to enable its buttons and every such question would copy a file (autonomous run: conservative)
- Q: Do FTP, SFTP and the other file systems get it too? → A: no, only the phone panel; the others stay as they are (autonomous run: item *Expected* names the phone)
- Q: Are the buttons *Next* / *Previous* grey at the end of the folder? → A: not for a phone: they are enabled while the panel shows the folder; at the end the viewer says that there are no more pictures (autonomous run: the phone must not be loaded)
- Q: What if the program is busy (a dialog is open in the main window) when the next picture is asked for? → A: as on a disk: nothing happens and the user tries again; the viewer waits at most about 2 seconds (autonomous run: existing behaviour)
- Q: Does the wait window of other operations also disappear at the press? → A: no change there: it stays until the operation ends or asks its question; only the press is never lost. For the phone it goes away at once (autonomous run: item *Expected* 1, conservative elsewhere)
- Q: Operations that ask "really cancel?" by a message rely on the press being erased when the main window is activated after the message. What keeps them right? → A: a press is erased by the same events as before, but only once the operation has read it; an unread press stays (autonomous run: callers enumerated in research.md, FR-003)
- Q: Code Viewer and PictView step over a file whose content they cannot show; is such a file read from the phone? → A: yes, only its content tells it, as F3 does; each one is named in the wait window and can be cancelled. FR-006 forbids reading for the state of buttons and menus (autonomous run: review 1, S1)
- Q: Who owns the error message of a failed copy? → A: the viewer that asked, so it is in front of it (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - One click on Close stops the reading (Priority: P1)

A user enters a large camera folder, sees that it takes long, and clicks the close button of the wait window once. The window goes away, the panel is where it was.

**Why this priority**: today the only way is to wait for the whole folder.

**Independent Test**: a simulated slow folder; one press of the close button, with the change of the active window a real click causes.

**Acceptance Scenarios**:

1. **Given** a folder being read, **When** the close button is clicked once, **Then** the reading ends within the times of 562, the panel shows its former folder whole and the wait window does not appear again.
2. **Given** the same on a device that never answers, **When** it is clicked once, **Then** the program is free within 5 seconds.
3. **Given** another operation that shows this wait window, **When** its close button is clicked, **Then** the operation learns of the press as well.
4. **Given** an operation that asks "really cancel?" and is told to go on, **When** it goes on, **Then** the former press does not count again.
5. **Given** Esc is pressed, **Then** it works as before.

### User Story 2 - Space and Backspace go through the pictures (Priority: P1)

**Independent Test**: F3 on a picture of a simulated folder, then the keys; the log of what was read from the device.

**Acceptance Scenarios**:

1. **Given** a picture of the phone in the viewer, **When** Space / Backspace is pressed, **Then** the next / previous picture of the panel's order is shown; first / last and the selected ones work too.
2. **Given** the viewer, **When** nothing is pressed, **Then** no other file is copied from the phone.
3. **Given** a slow transfer of the next picture, **When** the user cancels it by the close button or Esc, **Then** the viewer keeps its picture and stays open.
4. **Given** a file the phone cannot give, **When** it is the next one, **Then** an error is shown over the viewer and the picture stays.
5. **Given** the panel has left the folder (or another folder of the phone is shown), **When** Space is pressed, **Then** the viewer behaves as with a disk panel that has left its folder: no other file is shown.
6. **Given** the end of the folder, **When** Space is pressed, **Then** the viewer says that there are no more pictures.
7. **Given** a picture seen a moment ago, **When** it is asked for again, **Then** it is not read from the phone again while its copy is kept.
8. **Given** the viewer is closed, **Then** its copies are treated as those of 562 (removed with the program's other temporary copies).

### Edge Cases

- two files of one name in a folder of the phone; names Windows cannot have (the copy has another name than the file);
- files that no viewer of this kind shows (a text among the pictures);
- the selection changed from the viewer; the panel refreshed or sorted while the viewer is open;
- quick search in the panel; two viewers at once; F3 pressed in the panel while a viewer waits;
- the program closed, or the panel's plug-in unloaded, while a viewer waits or is open;
- the user switches to another program and back while a file is copied;
- a file larger than the limit of the disk cache;
- pictures on a disk, in a found-files list and in an archive: as before.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: One press of the close button of the wait window MUST reach the operation that shows it, whatever happens to the activation of the program's windows at that moment.
- **FR-002**: A click on the wait window MUST NOT hide it, and a window whose press was taken MUST NOT appear again by itself.
- **FR-003**: An operation that asks and goes on MUST be able to start with no press pending, as before (existing plug-ins unchanged).
- **FR-004**: The wait window of the phone panel MUST go away at the press.
- **FR-005**: The viewers named above, opened by F3, Alt+F3 or *View With* from the phone panel, MUST go to the next, previous, first, last and next / previous selected file of the panel's folder.
- **FR-006**: A file MUST be read from the phone only when the user goes to it (or over it, when only its content tells that the viewer cannot show it); asking whether there is one MUST read nothing.
- **FR-007**: The copy MUST be made as F3 makes it (whole, read-only, cancelled with nothing left), and MUST exist as long as the viewer shows it.
- **FR-008**: The windows of the program and of the viewer MUST answer while the copy is made; the wait window MUST be visible with the viewer in front.
- **FR-013**: While the file system works for a viewer (also while its message waits for an answer), the main window MUST NOT be usable.
- **FR-009**: After a cancel or an error the viewer MUST keep its file, and keys pressed while waiting MUST NOT close it or start something.
- **FR-010**: When the panel shows another folder, the viewer MUST NOT get a file of it.
- **FR-011**: The plug-in interface MUST NOT change; viewers and file systems of others MUST behave as before.
- **FR-012**: `CHANGELOG.md` MUST describe the change; `PRIVACY.md` MUST stay true.

## Success Criteria *(mandatory)*

- **SC-001**: Every single click ends the reading, also when the main window is told that it is active again at the very moment of the click (before: such clicks were lost, 5 of 5).
- **SC-002**: After a click the program is free within 5 seconds, also when the device never answers.
- **SC-003**: Going through 5 pictures reads exactly the files shown (and a file stepped over because of its content), each once (before: 0 shown).
- **SC-004**: While the next picture is copied slowly, neither the program nor the viewer is without an answer for more than 1 second.
- **SC-005**: All rows of the probe of 562 pass as before.

## Assumptions

- Only the simulated device is used; the check with a real phone is a line of the release checklist.
- A viewer opened before the panel left the folder and came back stays without the connection, as for a disk.

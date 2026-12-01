# Feature Specification: View Bitmap from Clipboard (Ctrl+Shift+B) shows the clipboard's picture in PictView again

**Feature Branch**: `440-clipboard-bitmap-pictview`
**Created**: 2026-12-01
**Status**: Draft
**Input**: User description: "Backlog item ctrl-shift-b-to-pictview - implement exactly what it describes: Ctrl+Shift+B used to paste the clipboard content (a screenshot) into PictView in Open Salamander; in Tandem Commander it does not work (GitHub issue #37)." From backlog item ctrl-shift-b-to-pictview.

## Clarifications

### Maintainer decisions

The item has no `## Decisions` section: there are no maintainer decisions to carry over.

### Session 2026-12-01

- Q: Which clipboard contents count as "a picture" for the command? → A: Exactly the ones the command has always offered itself for - a bitmap the clipboard holds or that Windows provides from a device-independent bitmap (what a Win+Shift+S screenshot, the Snipping Tool, Print Screen and browsers' "Copy image" put there). A clipboard holding only another format (a PNG stream alone, a file list) keeps the command disabled as before (autonomous run: conservative - keeps the existing enable rule of the menu item).
- Q: What does the user see when the clipboard cannot be read at the moment of the command (another program holds it open, the picture vanished, memory)? → A: The viewer's usual "could not open" error message naming `<Clipboard>` and the reason, and the image shown before (if any) stays (autonomous run: rule - "refuse rather than guess", the same behaviour as a file that cannot be opened).
- Q: Is transparency of a pasted picture kept? → A: No - a pasted picture is shown opaque, as captures and scans are (autonomous run: conservative - the existing attached-bitmap path of the viewer; Open Salamander also pasted an opaque bitmap).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Open a screenshot from the clipboard with Ctrl+Shift+B (Priority: P1)

A user takes a screenshot (Win+Shift+S, Print Screen, or "Copy image" in a browser), switches to Tandem Commander and presses Ctrl+Shift+B (or chooses Plugins > PictView > View Bitmap from Clipboard). A PictView window opens and shows the picture, titled `<Clipboard>`, ready to zoom, copy, print or save with Save As.

**Why this priority**: This is the whole item - today the command opens an empty PictView window and nothing else happens, so users believe it is a Windows 11 limitation.

**Independent Test**: Put a picture of a known size on the clipboard, press Ctrl+Shift+B in a panel; the PictView window shows that picture with its size in the status bar.

**Acceptance Scenarios**:

1. **Given** the clipboard holds a screenshot, **When** the user presses Ctrl+Shift+B in a panel, **Then** a PictView window opens showing that picture at its size, titled `<Clipboard>`.
2. **Given** the picture is shown, **When** the user chooses Save As, **Then** the save dialog offers the clipboard picture's usual default name (as for captures) and saves it.
3. **Given** the clipboard holds no picture, **When** the user presses Ctrl+Shift+B, **Then** nothing opens (the command is disabled, as before).

---

### User Story 2 - Paste a picture into an open PictView window (Priority: P2)

In an open PictView window the user chooses Edit > Paste, the toolbar's Paste button or the context menu's Paste, or presses Ctrl+V / Shift+Insert. The window replaces the shown image with the clipboard's picture. (Feature 006 removed the three Paste entries with the engine; they come back with the command - review 1.)

**Why this priority**: The same broken engine function also left the in-viewer Paste doing nothing; fixing one without the other would leave a dead command.

**Independent Test**: With an image open in PictView and a picture on the clipboard, choose Paste; the window shows the clipboard's picture, titled `<Clipboard>`.

**Acceptance Scenarios**:

1. **Given** a PictView window shows a file and the clipboard holds a picture, **When** the user chooses Paste, **Then** the window shows the clipboard picture titled `<Clipboard>`, and the file is no longer the one shown (renaming, deleting the file is no longer guarded as "the image shown").
2. **Given** the clipboard cannot be read when Paste runs, **When** the user chooses Paste, **Then** an error message names `<Clipboard>` and the reason, and the image shown before stays.

### Edge Cases

- The clipboard is held open by another program at the moment of the command: a few short retries, then the error message; nothing is lost and the previous image stays.
- The clipboard changes between the menu's enable check and the command (the picture was replaced by text): the error message, no empty change of the shown image.
- A very large picture that cannot be allocated: the error message ("not enough memory"), nothing else changes.
- The clipboard's own picture is never changed or released by the viewer: after the paste the clipboard still holds it and other programs can still paste it.
- The viewer is in full screen when Paste runs: it stays in full screen (the same rule as opening another file in an open window).
- Ctrl+V / Shift+Insert while a large image is still being decoded: the decode is canceled and the paste follows (as Reload does); never a crash.
- Ctrl+V with only text on the clipboard (the shortcut is not gated by the grayed menu item): the "Could not open file <Clipboard>" message; the shown image stays.
- Ctrl+V while a photo with an Exif orientation is decoded (Auto-rotate on): the pasted picture is shown at its own size and orientation - the photo's turn is never applied to it; when that paste fails, the photo is shown turned once (review 5).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: View Bitmap from Clipboard (Ctrl+Shift+B, Plugins > PictView) MUST open a PictView window that shows the picture on the clipboard.
- **FR-002**: Paste inside an open PictView window MUST replace the shown image with the clipboard's picture.
- **FR-003**: The shown clipboard picture MUST be titled `<Clipboard>` and behave as captures and scans do: zoom, copy, print and Save As work; it is not added to the file history.
- **FR-004**: When the clipboard cannot be read or holds no picture at the moment of the command, the viewer MUST show its "could not open" error naming `<Clipboard>` and the reason, and MUST keep the image it showed before.
- **FR-005**: The command MUST NOT change, empty or take ownership of the clipboard's content.
- **FR-006**: When the clipboard holds no picture, the menu command MUST stay disabled, as before (no change to when it is offered).
- **FR-007**: No user-visible text or dialog changes (the existing command names and messages are reused); the viewer's Paste entries that feature 006 removed (Edit menu, context menu, toolbar button) are shown again with their existing texts and icon, with their existing enable rule (an image is shown and the clipboard offers a bitmap - unchanged since Open Salamander; in an empty window Ctrl+V still works, review 2).
- **FR-008**: Paste requested while the viewer is still decoding an image MUST NOT replace the image being decoded under the decoder: the load is canceled and the paste runs after it (review 1).
- **FR-009**: A paste postponed during a decode MUST NOT receive the decoded image's Exif turn or mirror; a failed postponed paste MUST leave the image shown with its turn applied exactly once (review 5).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With a screenshot on the clipboard, Ctrl+Shift+B shows it in PictView in 1 key press, at the screenshot's exact size (today: an empty window, 0 of 1 attempts).
- **SC-002**: Paste in an open viewer shows the clipboard picture in 1 command (today: nothing happens).
- **SC-003**: After the command the clipboard still offers the same picture to other programs (0 clipboard changes).
- **SC-004**: A failed read shows 1 error message and leaves the previously shown image in place (today: silent).

## Assumptions

- Assumption (autonomous run): "a picture on the clipboard" means a bitmap Windows offers as such, including the one it converts from a device-independent bitmap; formats that only a specific program understands are out of scope, as they were in Open Salamander.
- Assumption (autonomous run): the GUI rows that need a picture on the clipboard cannot be driven by a probe - the clipboard is the maintainer's (the hidden desktop shares it; a private window station was measured to refuse clipboard access) - they are owed to a person as lines of the release checklist (stop-rules rule 9); the change is verified by build, by reading against the existing capture / scan path, and by the independent review.
- The command, its shortcut, its menu text and the error text already exist and are translated; no translation refresh is needed.
- PictView is enabled in the default build (`plugins.cfg`), so the fix ships.

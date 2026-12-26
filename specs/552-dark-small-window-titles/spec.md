# Feature Specification: Dark title bar on every window of the program

**Feature Branch**: `552-dark-small-window-titles`

**Created**: 2026-12-26

**Status**: Draft

**Input**: From backlog item `dark-theme-small-wait-and-progress-windows-keep-a-light`. In the Dark theme the small "please wait" window shown before a copy has dark content under a light title bar; the maintainer noticed it on several popups. Expected: every titled window that the core or a shipped plug-in creates has a dark title bar from the first frame it is shown, nothing changes in the default theme, all window creations are audited with a verdict per site, and a check keeps the defect from coming back.

## Clarifications

### Session 2026-12-26

- Q: Do windows and boxes that Windows itself draws (Open / Save, colour, font, print, system message box) belong here? → A: No; their content stays light, and a dark title over light content would be the same defect reversed. They are listed in the audit as a limit. (autonomous run: conservative; the item names "every titled window that the core or a shipped plug-in creates")
- Q: What about a window that is open while the user switches the theme? → A: Its title bar follows the switch at once, together with the main window. (autonomous run: item - "every titled window ... in the Dark theme")
- Q: Which plug-ins? → A: Those that are shipped (`on` in `plugins.cfg`); Automation, which is off, is only noted. (autonomous run: rule 11 of the stop rules)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The wait window is dark as a whole (Priority: P1)

A user of the Dark theme copies, deletes or packs a large folder, opens an archive, reconnects a drive or saves the configuration. The small window that asks for patience is dark including its title bar.

**Why this priority**: it is the window the maintainer reported and the one users meet most often.

**Independent Test**: in the Dark theme calculate the occupied space of a folder tree that takes over a second to read, and save the configuration; look at the title bar of the window that appears.

**Acceptance Scenarios**:

1. **Given** the Dark theme, **When** the program shows its wait window (delayed, or at once as when saving the configuration), **Then** its title bar is dark from the first moment it is visible.
2. **Given** the default theme, **When** the same windows appear, **Then** they look exactly as before.

---

### User Story 2 - No other window of the program is left light (Priority: P2)

Every other titled window of the program and of the shipped plug-ins is dark in the Dark theme, including the progress window of a scan in PictView (today light as a whole) and the main window after a configuration with the Dark theme was imported at the start.

**Why this priority**: the maintainer saw the fault on several windows; a rarer window with the same fault would come back as another report.

**Independent Test**: the audit lists every creation of a titled window with a verdict; the windows that failed are opened and measured.

**Acceptance Scenarios**:

1. **Given** the Dark theme, **When** PictView transfers a picture from a scanner, **Then** its progress window is dark: title bar, background, text and progress bar.
2. **Given** a stored default theme and an imported configuration with the Dark theme, **When** the program starts and applies the import, **Then** the main window appears with a dark title bar.

---

### User Story 3 - Open windows follow a theme switch (Priority: P3)

The user switches the theme while a viewer or another window of a plug-in is open; its title bar changes with the rest.

**Why this priority**: the same visible fault, but only after a switch and until the window is reopened.

**Independent Test**: open the windows, switch the theme both ways, look at the title bars.

**Acceptance Scenarios**:

1. **Given** open Code Viewer, Markdown Viewer, DB Viewer and Disk Map windows, **When** the user switches between the themes, **Then** each title bar has the colour of the new theme without reopening the window.

### Edge Cases

- Windows High Contrast is on: the Dark theme is suppressed and no title bar is touched.
- The wait window is created hidden and never shown (the operation ends in time): nothing appears.
- A window that never went through the program's theming (a plug-in built for an older version) keeps its look, also after a switch.
- A message box shown before the program knows its configuration stays light (it does not know the theme yet).
- A new window is added to the sources without a dark title bar: the build refuses it.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: In the Dark theme the program's wait window MUST have a dark title bar from the first moment it is visible, whichever operation, thread or plug-in opened it.
- **FR-002**: In the Dark theme every other titled window that the core or a shipped plug-in creates MUST have a dark title bar from the first moment it is visible.
- **FR-003**: PictView's scan progress window MUST follow the Dark theme as a whole: title bar, background, texts and controls.
- **FR-004**: When a configuration imported at the start holds another theme than the stored one, the main window MUST appear with the title bar of the imported theme.
- **FR-005**: On a theme switch the title bars of the open windows that take part in the program's theming MUST change with it, in both directions; windows that do not take part MUST stay untouched.
- **FR-006**: In the default theme (and with High Contrast) no window MAY look or behave differently than before.
- **FR-007**: The feature's folder MUST hold the audit: every creation of a titled window in the core and in the shipped plug-ins with its verdict, and the boxes of Windows as a named limit.
- **FR-008**: The build MUST fail when a source of the core or of a shipped plug-in creates a titled window, or a dialog outside the common dialog classes, without the dark title bar; a place that has to stay MUST carry a written reason.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the Dark theme 100 % of the measured windows of the program have a dark title bar at the first moment they are seen visible (before: the wait window and the "saving configuration" window had not).
- **SC-002**: In the default theme the pictures of the measured windows are the same before and after.
- **SC-003**: The audit leaves no titled window without a verdict, and no verdict "light" outside the limits named in it.
- **SC-004**: A window added to the sources without the dark title bar is refused by the build (shown by a negative control).

## Assumptions

- Assumption (autonomous run): message boxes shown before the configuration is read (a wrong command line, compatibility mode, a too long path of the program) stay in the default look; the program cannot know the theme at that moment.
- Assumption (autonomous run): a real scanner is not available; the scan progress window is measured by opening the dialog itself, the transfer is a check for a person.
- The title bar colour itself is Windows' own dark title bar, the same as on the program's dialogs.

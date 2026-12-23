# Feature Specification: Per-monitor DPI awareness

**Feature Branch**: `536-per-monitor-dpi`  
**Created**: 2026-12-23  
**Status**: Draft  
**Input**: From backlog item `per-monitor-dpi-awareness`. "The manifest declares only system DPI awareness, so on RDS/AVD sessions reconnected from a client with another DPI, and on mixed-DPI monitors, Windows bitmap-stretches the main window and dialogs. Expected: PerMonitorV2 with correct relayout of panels, toolbars and dialogs on WM_DPICHANGED; as a first step the admin guide states the program is system-DPI-aware."

## Clarifications

### Maintainer decisions

- "This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)" - binding
- "Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)" - not followed (procedure): a decision of an item does not bind how a run works. The same limits apply to this run anyway, from the maintainer's project instructions of the batch of 2026-12-20.

### Session 2026-12-23

- Q: Does the whole process change its mode, or each window of the program? → A: Each window of the program itself; the default for code that knows nothing about the change stays as it is. Older and third-party plug-ins keep loading and their own windows keep being scaled by Windows - with a changed process default they would be shown at a wrong size (autonomous run: conservative; constitution II, "older plugins keep loading")
- Q: What about the plug-ins' own windows that run on their own threads (File Comparator, PictView, Database Viewer, FTP operation window, ...)? → A: Unchanged by this feature: right size, possibly blurry on another monitor, exactly as today. The item names the main window, panels, toolbars and dialogs (autonomous run: item)
- Q: Stored sizes (window places, column widths, fonts) are pixels; is a scaling stored with them? → A: No; the registry layout is not changed. A stored pixel value is used as it was stored; only a change of the scaling while the program runs scales it (autonomous run: conservative; registry layout is maintainer-owned)
- Q: What does the "first step", a sentence in the administrator guide, become? → A: The guide does not exist yet (its own backlog item) and the sentence would be outdated by this feature; `architecture/13-enterprise-readiness.md` states the new behaviour (autonomous run: item)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The main window is sharp after the scaling changes (Priority: P1)

An administrator reconnects a remote session from a laptop with 150 % scaling, or a user drags the program from a 100 % monitor to a 150 % one. The main window - menu, toolbars, drive bars, both panels, tabs, directory and status lines, command line, function-key bar - is drawn sharp, in the size of that monitor, without a restart.

**Why this priority**: It is the item's main point.

**Independent Test**: Tell the running program that its scaling changed; compare size and content of every bar before, after, and after the change back.

**Acceptance Scenarios**:

1. **Given** the program at 100 %, **When** its scaling becomes 150 %, **Then** the window takes the size Windows suggests, every bar grows, icons and text are drawn anew and nothing overlaps or is cut.
2. **Given** the program at 150 %, **When** the scaling returns to 100 %, **Then** every part has its first size and place.
3. **Given** a monitor with another scaling than the main one, **When** the program starts there, **Then** it starts in the scaling of that monitor and in the stored window size.

### User Story 2 - Dialogs, Find and the internal viewer (Priority: P2)

Dialogs opened from the main window, Find windows and internal viewer windows have the size of the monitor they are on, also when it is not the monitor of the main window.

**Independent Test**: The same change sent to a Find window and a viewer window only; the main window does not change.

**Acceptance Scenarios**:

1. **Given** a Find window, **When** its scaling changes, **Then** its menu, toolbar, list and controls are laid out for the new scaling and the main window is untouched.
2. **Given** two viewer windows on monitors with different scaling, **When** both draw, **Then** each uses its own character size.

### User Story 3 - Plug-ins behave as before (Priority: P2)

Plug-ins, also those built for older versions, load, open and place their windows as before.

**Independent Test**: The viewers' regression probe; a plug-in window on its own thread keeps its mode.

**Acceptance Scenarios**:

1. **Given** a plug-in window on its own thread, **When** it is opened, **Then** it has the mode it had before and appears over the main window.

### Edge Cases

- The scaling changes while a dialog, a menu or an operation's progress window is open.
- The scaling changes while icons are being read in the background.
- The window is minimized or maximized when the scaling changes.
- The stored window place is on a monitor with another scaling: restoring must not grow the window at every start.
- A user-chosen panel or viewer font.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The main window, the dialogs and popup windows of the program, Find windows, internal viewer windows and the progress windows MUST be per-monitor aware (version 2 of the mode); Windows MUST NOT stretch them.
- **FR-002**: When the scaling of the main window changes, it MUST take the suggested rectangle and rebuild fonts, icons, toolbars, menus, panels, tabs, lines and the command line for the new scaling.
- **FR-003**: A change there and back MUST leave every child window of the main window at its first size and place.
- **FR-004**: A Find window and a viewer window MUST follow their own scaling, independent of the main window and of each other.
- **FR-005**: The program's dialogs that place their own controls MUST lay them out for the new scaling.
- **FR-006**: The program MUST start in the scaling of the monitor its window is on, and a stored place MUST be restored in the stored size.
- **FR-007**: The default mode of the process, and so of plug-in threads, MUST stay as it is; rectangles the program hands to plug-ins MUST stay in the coordinates plug-ins use.
- **FR-008**: Fixed column widths MUST scale with a change of the scaling and return to their first value after a change up and back (within one pixel after a change down and back).
- **FR-009**: No stored setting, plug-in interface, network access or file changes its form.
- **FR-010**: At an unchanged 100 % scaling the program MUST look exactly as before.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe rows that fail before (awareness, 150 %, 200 % for the main, Find and viewer windows) pass, in both themes.
- **SC-002**: Zero differences in the place of every child window after a change there and back.
- **SC-003**: At 100 % every child window of the three windows is where it was before the feature.
- **SC-004**: The viewer plug-ins' regression probe passes as before.

## Assumptions

- Assumption (autonomous run): the machine has one monitor at 100 %; the change is driven by the message Windows sends. What only Windows itself does on a real change (caption, standard dialog controls) is checked by a person before the next release.
- Assumption (autonomous run): the icon sizes keep the program's existing steps (100, 125, 150, 200, ... %).
- The administrator guide is the backlog item `administrator-guide-deployment-policies-security`.

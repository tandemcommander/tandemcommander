# Feature Specification: Dark theme - calmer panel, smooth button corners, dark FTP wait windows

**Feature Branch**: `550-dark-calmer-panel`
**Created**: 2026-12-24
**Status**: Draft
**Input**: User description: "Backlog item dark-push-buttons-have-too-bright-corners (backlog/items/dark-push-buttons-have-too-bright-corners/desc.md) - implement
exactly what it describes." From backlog item dark-push-buttons-have-too-bright-corners.

## Background (measured at 9a6349fea)

- Windows draws a dark push button with an outline of 1 pixel in the second pixel from the edge, at every scaling from 100 to 300 %. The rounded corner continues
  in the third pixel. The program recolours only the first two (three at 125 %, four at 200 %), so three pixels of each corner keep the brighter colour of
  Windows. At 125 % and more the wider band also recolours a line inside a button under the mouse.
- A label never reaches the first three pixels from an edge of a button, also in a button smaller than its text (measured on 45 sizes and 4 texts).
- Both FTP wait windows are erased with the light system colour and draw their text in the light theme's text colour (read in the code).
- In the panel all columns are 240 on 32 and the icons keep the full colours of the shell (read in the code, confirmed by the maintainer's picture).

## Clarifications

### Maintainer decisions

- The corners look as in the maintainer's edited picture (the column *Wanted* of the table in Evidence) (2026-12-24) - binding
- The light FTP wait window is corrected in this item too (2026-12-24) - binding
- The panel of the Dark theme gets the calmer look of the maintainer's brief, variant E, in this item (2026-12-24) - binding
- The three parts (buttons, FTP wait windows, panel) are one feature and are not split; each part is a commit of its own, so that the look of the panel can be taken back alone (2026-12-24) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - the same as every item planned with this batch (2026-12-24) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for this batch set the same limits, so the run keeps them

### Session 2026-12-24

- Q: Are the size and date lines of the Tiles and Thumbnails views other columns? → A: no, the table is for the views with columns (Detailed, Tree); there the text keeps the name's colour (autonomous run: item)
- Q: Is the picture of a dragged item dimmed? → A: its icon is, because the panel draws it; its text colours stay as now (autonomous run: item)
- Q: Which tab icons are dimmed? → A: only the folder icon; drives, archives and plug-in file systems stay (autonomous run: item)
- Q: At 125 % and more the wider band also recolours a line inside a button under the mouse. Does that stay? → A: no, the outline is one pixel at every scaling, so the band is the same at every scaling and the inside is left alone (autonomous run: conservative)
- Q: A pressed button without the focus has an inside brighter than its outline. What is the corner then? → A: the outline's colour, also in the two pixels next to the arc that are brighter than the inside (autonomous run: item, "no pixel of the corners is brighter")

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Smooth corners of push buttons (Priority: P1)

A person who opens a dialog in the Dark theme sees every push button with one smooth rounded outline, without brighter dots in the corners.

**Why this priority**: it is in every dialog of the program, and the maintainer reported it first.

**Independent Test**: open *Quick Rename* in Dark and read the pixels of its buttons.

**Acceptance Scenarios**:

1. **Given** the Dark theme at 100 %, **When** a dialog with a default, a focused and an ordinary button is shown, **Then** the pixels (2,2), (3,2), (2,3) from each
   corner are `#969696` (default or focused) and `#555555` (others), and every other pixel is as before.
2. **Given** 125, 150 or 200 %, or a hot, pressed, disabled or focused button, **When** it is painted, **Then** no pixel of a corner is brighter than its outline.
3. **Given** a button smaller than its text, **When** it is painted, **Then** its text is the same as Windows draws it.

---

### User Story 2 - Dark FTP wait windows (Priority: P1)

A person who works with an FTP server in the Dark theme sees both wait windows dark: background, texts, title bar, progress bar.

**Why this priority**: a light window flashes over a dark program at every connection and listing.

**Independent Test**: connect to a local test server that answers slowly, look at both windows.

**Acceptance Scenarios**:

1. **Given** Dark, **When** the program connects, logs in, waits for a command or closes, **Then** the small window is dark with light text.
2. **Given** Dark, **When** a listing is downloaded, **Then** the window with path, times, status and progress is dark; every text stays shown; a text that changes
   leaves no remains and does not flash light.
3. **Given** the Default theme or High Contrast, **When** the windows are shown, **Then** they look as before.

---

### User Story 3 - A calmer panel (Priority: P1)

A person who reads the file list in Dark sees the names first: names are calmer but readable, the other columns step back, icons do not glow.

**Why this priority**: the panel is what the person looks at all the time.

**Independent Test**: show a folder in Dark in every view and compare text and icon colours with the tables of the item.

**Acceptance Scenarios**:

1. **Given** Dark and the Detailed view, **When** an ordinary row is shown, **Then** the name is 200, the other columns 142 and the icon has the dimmed values.
2. **Given** each of the eight states (ordinary, cursor, selected, selected under the cursor, hidden, cursor and selected with full row select, quick search), **When**
   the row is shown, **Then** its colours are those of the item's tables.
3. **Given** the views Brief, Detailed, Icons, Tiles, Thumbnails and Tree, an archive and a plug-in file system, **When** the icons are loaded in the background,
   **Then** they are dimmed before and after; pictures shown as thumbnails and overlay marks are not dimmed.
4. **Given** a running program, **When** the theme changes Dark - Default - Dark, **Then** text, icons and the tab's folder icon are right each time.
5. **Given** the Default theme, **When** the panel is shown with cursor, selection and tabs, **Then** it is the same pixel by pixel as before; in High Contrast nothing is dimmed.

### Edge Cases

- A file highlighted by a mask with its own colour keeps it in all columns (an encrypted file stays green); a mask with the default colour follows the table.
- The separate column *Ext* has the colour of the name.
- Icons with half-transparent edges at 125 and 150 % have no light or dark fringe.
- An icon drawn by inversion (old black-and-white cursors) and a display of 256 colours stay as they are.
- A pressed button without the focus: its inside is brighter than its outline; the corner is still not brighter than the outline.
- The theme changes while a wait window is open: its next painting follows the new theme.

## Requirements *(mandatory)*

### Functional Requirements

**Buttons**

- **FR-001**: In Dark a corner pixel brighter than the outline of the button's state MUST get the outline's colour; a darker one stays.
- **FR-002**: The text of a button MUST never be touched, in any size; only the outline's band and the corners are visited.
- **FR-003**: The outline and the corners MUST be right at 100, 125, 150 and 200 % and in the states normal, default, focused, hot, pressed, disabled.
- **FR-004**: The rule MUST hold for the program and the plug-ins; push buttons drawn another way MUST be looked at and corrected when they show the same fault.

**FTP wait windows**

- **FR-005**: Both wait windows MUST use the background and text colour of the program's dark dialogs in Dark, all their texts stay shown.
- **FR-006**: A changed text MUST be repainted without a light flash and without remains of the old one.
- **FR-007**: The other places of shipped plug-ins that ask Windows for a light colour MUST be judged; a window light in Dark by the same fault MUST be corrected.

**Panel (only while the Dark theme is active)**

- **FR-008**: The eleven palette entries MUST have the values of the item's table; order and number (34) and all other entries stay.
- **FR-009**: The other columns MUST follow the table *Colour of the other columns* of the item, chosen for each column; *Ext* belongs to the name; masks go first.
- **FR-010**: All icons drawn by the panel MUST be dimmed by the item's calculation (saturation 205 / 256, opacity 210 / 256), first dimmed, then tinted; overlay marks,
  thumbnails of pictures and icons elsewhere stay.
- **FR-011**: The folder icon of a tab MUST be dimmed the same way; the shared icons stay unchanged.
- **FR-012**: Column header and information line MUST be 176, the sort arrow 149 / 116; the path line, hot and flashing colours stay; the colour shared by the whole
  program stays.
- **FR-013**: All values of the look MUST stand at one place, one per line with a comment.

**All**

- **FR-014**: The Default theme and High Contrast MUST NOT change by one pixel. Exception: `.ico` files opened by a Store app show their own icons in every theme (an older fault met on the way, corrected in a commit of its own).
- **FR-015**: Painting MUST NOT be measurably slower.
- **FR-016**: No new text, option, stored value or interface change.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In a real dialog 12 corner pixels per button have the wanted colours and 0 other pixels differ from before (100 %).
- **SC-002**: 0 corner pixels brighter than the outline in all states at 100, 125, 150 and 200 %.
- **SC-003**: 0 light background pixels in both FTP wait windows in Dark, also while their texts change; all texts present.
- **SC-004**: In an ordinary row no text pixel of the other columns has a channel above 142 and none of the name above 200; contrast of every text at least 4.5 : 1, except the name of a selected item during quick search: the maintainer's colour 232,108,108 on the tint 34,48,63 has 4.35 : 1 (4.93 before).
- **SC-005**: The icon calculation gives the item's check values in all rows and states.
- **SC-006**: 0 pixels differ in the Default theme before and after, apart from the icons of `.ico` files (FR-014).
- **SC-007**: Painting a full panel takes at most 5 % longer than before, within the spread of the measurement.

## Assumptions

- Assumption (autonomous run): the values, rules and check values of the item's *Approach* are binding; where the item and the maintainer's brief differ, the brief counts.
- Assumption (autonomous run): the brief's pictures show real folders and are never committed.
- Assumption (autonomous run): the self-extractor of ZIP archives is a program of its own without themes and is not changed.
- Assumption (autonomous run): the machine has one 100 % monitor; other scalings are tested by the message of a scaling change and by drawing into memory; a look at a
  real scaled monitor is a line of the release checklist.

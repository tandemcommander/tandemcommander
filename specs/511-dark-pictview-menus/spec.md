# Feature Specification: Dark PictView chrome and readable disabled menu items

**Feature Branch**: `511-dark-pictview-menus`
**Created**: 2026-12-17
**Status**: Draft
**Input**: User description: "Backlog item dark-pictview-chrome-and-unreadable-disabled-menu-items - implement exactly what it describes." From backlog item dark-pictview-chrome-and-unreadable-disabled-menu-items.

## Background

In the Dark theme the PictView image viewer shows a light line under its menu bar, light edges
around its image window and a light grey (`#ABABAB`) area around the picture; and disabled menu
items are nearly invisible - in PictView's *View > Pages* and, as measured, in every menu of the
program that the core draws. Reported by the maintainer on 2026-12-16 with two screenshots
(`attachments/pictview_dark_1.png`, `pictview_dark_2.png`).

Measured at `c144d697` (Debug x64, probe `probe/pvdark511_probe.ps1` on the hidden desktop, Dark and
Default):

- Every popup of the main window's menu bar and of PictView's menu bar and context menu is drawn by
  the core's shared popup menu (the same code serves all plug-ins that use the core's menus). A
  disabled item is drawn *etched* - its text in the 3D highlight colour shifted by one pixel and the
  3D shadow colour on top: `#464646` / `#1A1A1A` on the `#2D2D2D` menu in Dark, a highest pixel
  contrast of **1.46:1** (enabled items 12.08:1), in 6 of the 8 main menus, PictView's File, Edit
  and context menus and all of *View > Pages*. A disabled item that is the selected row is drawn in
  the menu's background colour on the selection colour (1.63:1). Disabled icons are drawn the same
  etched way. In Default the same items are `#A0A0A0` etched on `#F0F0F0` (2.29:1) - the classic
  look, which stays.
- The plug-ins that draw their own dark menus (Markdown Viewer, Code Viewer, Git Client) already
  draw disabled text flat in the Dark grey text colour (150,150,150; 4.66:1 on the menu) - read in
  their code; Code Viewer's File / Edit / View menus are also captured by the probe (review round 1
  of 511: before, the claim rested on code reading only) - readable, not changed.
- PictView's chrome above the image holds 2655 light neutral pixels (`#A0A0A0` x1768, `#FFFFFF`
  x886): the rebar's band border drawn in the classic light colours (the rebar is unthemed) and the
  image window's sunken client edge drawn by the system in its light 3D colours (also the white line
  above the status bar and the light left edge).
- The area around the picture is `#ABABAB` = the system's application-workspace colour, the
  *default* of PictView's user-settable background colour (Configuration > Colors); full screen
  already uses black.

## Clarifications

### Session 2026-12-17

- Q: Where does the disabled colour come from - one place or several? → A: one place draws the
  unreadable items: the core's shared popup menu (text, icons, submenu arrow of a disabled item).
  The three plug-ins with their own dark menus already draw disabled text readably and keep it
  (autonomous run: measured).
- Q: Which look does a disabled item get in Dark? → A: flat (no etched offset copy), in the Dark
  palette's grey text colour - the same as the plug-ins' own dark menus, so disabled items look the
  same everywhere in the program; its icon flat in the same grey (autonomous run: item - readable,
  clearly lighter, consistent with the rest of the dark UI; the colours as the UI review settles
  them, below).
- Q: Does a colour the user chose for PictView's background change in Dark? → A: no - Dark changes
  only the *default* background colour; a colour the user set is kept (autonomous run: item
  *Approach*, conservative).
- Q: Does the Default theme change? → A: no - every change applies only while the Dark theme is
  active; Default (and High Contrast, which turns Dark off) draws exactly as before (autonomous run:
  item *Expected*).
- Q: What did the independent UI review (maintainer decision 1) settle? → A: three UI-specialist
  agents analysed the before captures on their own (record in `fix-log.md`, *UI review*); the
  consolidation: disabled text flat `#969696` (the Dark grey text colour, 4.66:1 on the menu; 3 of
  3); a selected disabled row `#AAAAAA` (the Dark inactive-caption text colour, 3.66:1 on the
  selection; 2 of 3, the third `#B4B4B4`); a disabled icon, check mark and submenu arrow a flat
  silhouette in the same colour as the text; the line between menu bar and toolbar etched in the
  Dark 3D pair `#1A1A1A` over `#464646` (3 of 3); the image window's sunken edge in the Dark 3D
  colours (outer `#1A1A1A` / `#464646`, inner `#101010` / `#3A3A3A`); the default background
  `#202020` (the file panels' background - the maintainer's "towards black"; the agents proposed
  `#262626`, `#262626`, `#202020`). Also found and in scope (decision 1, severity 5 or less, rule
  11): the Histogram window's light title bar and light frame lines of its colour strips; the light
  top line of the etched separators in PictView's dialogs (Screen Capture, settings pages, Image
  Properties); and the light frame, tab strip and button row of PictView's settings sheet in Dark -
  measured also in the reporter's real screenshot of GitHub #25 (frame 240,240,240); its cause is
  the sheet's centring helper (PictView, File Comparator and FTP share the pattern) which restores
  an old window procedure and so drops the Dark frame subclass installed in between (autonomous
  run: UI review consolidated; the root cause measured in code).

### Maintainer decisions

- Several independent UI-specialist agents each analyse PictView's Dark UI on their own, from screenshots of PictView in its various functions (main window, menus and submenus, toolbar, status bar, full screen, dialogs and settings, other views); the run consolidates their findings and recommendations and then implements the fixes - the maintainer wants several independent expert views before the change (2026-12-16) - binding (it adds to the run's own steps, it replaces none of them)
- The unreadable disabled menu items are not PictView's alone: they most likely affect every menu and submenu of the whole program in Dark (the core's menus, the panels' context menus, every plug-in's menus). The run finds out where the disabled colour comes from - one global place or several - measures it with screenshots across the program and fixes it everywhere it occurs, not only in PictView - the defect is program-wide (2026-12-16) - binding
- In Dark the background around the picture is markedly darker, towards black, and the line under PictView's menu bar is dark and blends with the dark chrome - the maintainer's look for the dark concept (2026-12-16) - binding
- Everything is tested in detail: before / after screenshots of the application, independent verification agents, several verification iterations until clean - the maintainer wants the result verified visually, not only by code (2026-12-16) - binding (it adds to the run's own steps, it replaces none of them)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Disabled menu items can be read everywhere (Priority: P1)

A Dark-theme user opens any menu of the program - the main window's menus, a panel's context menu,
PictView's menus and submenus, any plug-in menu drawn by the program - and reads every disabled item
(for example *View > Pages > Next Page* in PictView with a one-page image, or *Files > Copy* with
nothing to copy). Disabled items are clearly dimmer than enabled ones, so the user still sees at once
which commands are unavailable.

**Why this priority**: the defect is program-wide and makes parts of every menu unreadable.

**Independent Test**: open the menus in Dark on a build with the change and measure the contrast of
each text row; compare with the before captures.

**Acceptance Scenarios**:

1. **Given** the Dark theme and a menu with disabled items, **When** the menu opens, **Then** every
   disabled item's text has a contrast of at least 3:1 to the menu background, and at most 0.75 times
   the contrast of the enabled items.
2. **Given** the Dark theme, **When** a disabled item is the selected row (keyboard), **Then** its
   text is readable on the selection colour.
3. **Given** a disabled item with an icon or a submenu arrow, **When** the menu opens in Dark,
   **Then** the icon and the arrow are visible in the disabled colour.
4. **Given** the Default theme, **When** the same menus open, **Then** they are pixel-identical to
   the build before the change.

---

### User Story 2 - PictView's chrome is dark (Priority: P1)

A Dark-theme user opens an image in PictView and sees no light line between the menu bar and the
toolbar, no light edge around the image window, no white line above the status bar.

**Why this priority**: the reported look defect; the maintainer's decision fixes the look.

**Independent Test**: capture the viewer window in Dark and count light pixels in its chrome.

**Acceptance Scenarios**:

1. **Given** the Dark theme, **When** PictView shows an image, **Then** its chrome (menu bar, toolbar,
   the lines between them, the image window's edges) holds no light neutral pixel.
2. **Given** a PictView window open while the user switches the theme, **When** the switch is done,
   **Then** the chrome follows the new theme (Dark: dark lines; Default: the classic lines again).

---

### User Story 3 - The area around the picture is near black (Priority: P2)

A Dark-theme user who never chose a PictView background colour sees the picture on a near-black
background; a user who chose a colour keeps it.

**Why this priority**: the maintainer's dark concept for the viewer.

**Independent Test**: open a small image 1:1 in Dark and sample the background.

**Acceptance Scenarios**:

1. **Given** the Dark theme and PictView's default background, **When** an image smaller than the
   window is shown, **Then** the area around it is a neutral near-black colour (every channel at most
   32).
2. **Given** a background colour the user set in PictView's configuration, **When** the theme is
   Dark, **Then** that colour is used unchanged.
3. **Given** the Default theme, **When** an image is shown, **Then** the background is the system's
   application-workspace colour as before.
4. **Given** a theme switch while PictView is open, **When** the switch is done, **Then** the default
   background follows the new theme.

### Edge Cases

- A selected disabled item (keyboard navigation) - readable on the selection colour (story 1).
- High Contrast on: the program's Dark theme is off (feature 404), so everything draws as Default.
- A menu with owner-drawn items of other programs (shell extensions in a context menu) - their own
  drawing is not changed; only items the program draws itself.
- A user-set PictView background colour - never replaced (story 3).
- A theme switch with PictView open - chrome and default background follow (stories 2, 3).
- Full screen - its background is already black and its own colour setting; unchanged.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: In Dark, the program's shared popup menus MUST draw the text of a disabled item flat
  (no etched shadow copy) in the Dark grey text colour (`#969696`), whose contrast to the menu
  background is at least 3:1 and at most 0.75 times that of enabled text.
- **FR-002**: In Dark, a disabled item that is the selected row MUST draw its text in `#AAAAAA`
  (the Dark inactive-caption text colour), readable on the selection colour (at least 3:1).
- **FR-003**: In Dark, the icon, check mark and submenu arrow of a disabled item MUST be drawn flat in
  the same colour as its text, without the etched shadow; a 32-bit item bitmap with alpha keeps its
  half-opacity drawing (`contracts/dark-look.md`).
- **FR-004**: In Default, the shared popup menus MUST draw exactly as before (pixel-identical).
- **FR-005**: In Dark, PictView's rebar MUST draw its background, band borders and lines in the Dark
  palette (no light line between the menu bar and the toolbar); on a switch to Default it returns to
  the classic colours.
- **FR-006**: In Dark, PictView's image window MUST draw its sunken edge in the Dark palette's 3D
  colours (outer `#1A1A1A` top-left / `#464646` bottom-right, inner `#101010` / `#3A3A3A`; no light
  edge around it, no white line above the status bar); in Default the system's edge as before.
- **FR-007**: In Dark, PictView's default background colour (normal view) MUST be `#202020` (neutral,
  every channel at most 32); a colour the user set MUST be kept; in Default the default stays the
  system's application-workspace colour.
- **FR-008**: A theme switch with PictView open MUST bring its chrome and its default background to
  the new theme without reopening the viewer.
- **FR-009**: The decision of which colours a disabled menu item uses in which theme MUST be one pure
  rule with unit checks (contrast thresholds of FR-001 / FR-002, Default unchanged).
- **FR-010**: Before / after captures of the application (main window menus, PictView window, every
  PictView menu and *View > Pages*, context menu, full screen, dialogs and settings) MUST be taken on
  the hidden desktop and reviewed by independent verification agents until clean.
- **FR-011**: In Dark, PictView's Histogram window MUST have a dark title bar and draw the frame
  lines of its colour strips in Dark colours; in Default as before.
- **FR-012**: In Dark, the etched separator lines in PictView's dialogs (Screen Capture, the
  settings pages, Image Properties) MUST hold no light line; in Default as before.
- **FR-013**: In Dark, the frame of a plug-in's settings sheet (the background around the pages, the
  tab strip, the button row) MUST be dark - PictView's, and File Comparator's and FTP's, which use
  the same centring helper; the centring itself keeps working; in Default as before.

### Key Entities

- **Disabled-item look**: for a theme and a selected state - flat or etched, the text colour, the
  shadow colour (etched only).
- **PictView default background**: the colour used when the user has not set one - per theme.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In Dark, every text row of every measured menu (8 main menus, 5 PictView menus,
  *View > Pages*, PictView's context menu, the panels' file and empty-area context menus, Code
  Viewer's menus) reaches at least 3.0:1 (before: 1.46:1 in 13 of them).
- **SC-002**: In Dark, the disabled rows of *View > Pages* are at most 0.75 times as contrasting as
  the enabled rows of *View* (still visibly disabled).
- **SC-003**: In Dark, PictView's chrome above the image holds 0 light neutral pixels (before 2655).
- **SC-004**: In Dark, the default background around the picture is neutral with every channel at
  most 32 (before `#ABABAB`).
- **SC-005**: In Default, every menu capture and the PictView window capture are pixel-identical to
  the before run.
- **SC-006**: The independent verification agents report no remaining Dark defect of this item in the
  after captures.
- **SC-007**: In Dark, PictView's settings sheet frame (left and right margin, button row) holds no
  light neutral pixel (before: 240,240,240), the Histogram window's title bar is dark, and the
  dialog separators hold no light line.

## Assumptions

- Assumption (autonomous run): the program-wide scope is the core's shared popup menu - the menus of
  plug-ins that draw their own menus already draw disabled items readably (read in the code: Markdown Viewer,
  Code Viewer, Git Client use the Dark grey text colour; Code Viewer's menus captured, but they hold
  no disabled row, so the disabled ink of these three is covered by code reading only); plug-ins with native (system-drawn) menus
  show light system menus in which disabled items are the system's readable grey.
- Assumption (autonomous run): no change to the plug-in interface - PictView uses the interface's
  existing theme services; the core's menu code serves every plug-in through the existing menu
  interface.
- Assumption (autonomous run): measurements at 96 DPI on the hidden desktop; other scalings use the
  same colours.

# Feature Specification: Panel tabs are in place from the first frame at start-up - the window does not jump

**Feature Branch**: `448-tabs-startup-no-jump`
**Created**: 2026-12-03
**Status**: Implemented (2026-12-03)
**Input**: User description: "Drobnost, kterou bych rad opravil. Kdyz spoustim program Tandem Commander a ma zapnute zobrazeni tabu, tak pri spusteni programu zobrazeni tabu jakoby problikne, tj. jakoby se program, resp. GUI rovrzeni spoustelo bez tabu a ty se pak dokreslovaly az pozdeji cimz zpusobi ono probliknuti, ktere je spise poskoceni cele UI rozhrani prave o tom, ze se dokresluji, resp. zobrazuji taby."

## Clarifications

### Session 2026-12-03

- Q: Does this feature remove only the jump caused by the late tab strips, or every start-up jump of the window that the measurement finds (another bar or toolbar appearing late)? → A: only the jump caused by the tab strips; any other start-up jump found is handled by the findings rule - severity ≤ 5 fixed in this feature (with a check), severity ≥ 6 added to the backlog's *Inbox*. (maintainer)

## Read before writing (the tree at `4f5d1d24`, code reading only - not yet measured on a build)

The maintainer observes: with panel tabs on (*Show tabs in panels*, feature 078), the main window
appears first without the tab strips and the strips appear a moment later; everything below them
(the panels' contents, and what is laid out from the panels) moves down by the strip's height - a
visible jump of the whole interface, not just a flicker of the strip.

The start-up order in the code agrees with that observation and makes it likely to be reachable:

- In the usual start (a configuration exists), the configuration load places and shows the main
  window, paints it, sets the panels' start-up paths (including the command-line paths) and paints
  both panels; **only after that** does it turn the tab strips on. Turning a strip on creates its
  window, lays the panel out again (the file list moves down by the strip's height) and lays out the
  main window again (the middle toolbar and other positions depend on the panels' chrome height).
  The comment there says why it was placed last: the active tab is captured from the panel's
  start-up path.
- In a start without a configuration (first start / fresh configuration) the strips are turned on
  **before** the window is first shown - that path does not jump, and must stay so.

The implementation must **measure first** (working method): reproduce the jump on the Debug build
(the panel's file list area changes its position after the main window became visible), confirm the
cause, and only then fix it. If the measurement finds the jump has another or an additional cause, the
spec is adjusted, not the measurement.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Start with tabs on: the window appears complete and still (Priority: P1)

A user who has panel tabs turned on starts Tandem Commander. The main window appears with the tab
strips already in place above both panels. Nothing in the window moves after it became visible: the
file lists, the directory lines, the middle toolbar and the bottom bars stay where they first appeared.
The tabs the user had at the last exit are shown, the active one highlighted.

**Why this priority**: this is the defect the maintainer reported; it happens at every start of every
user who has tabs on (tabs are on by default since 078).

**Independent Test**: start the program with tabs on and a saved configuration holding several tabs in
each panel; record the positions of the panels' content areas and of the strips from the moment the
window is first visible until the start-up is finished; they must not change.

**Acceptance Scenarios**:

1. **Given** tabs are on and the configuration holds 3 tabs in the left panel and 2 in the right,
   **When** the program starts, **Then** the window shows both strips with all 5 tabs from its first
   visible state and no panel content moves afterwards.
2. **Given** tabs are on and each panel holds only one tab, **When** the program starts, **Then** the
   strips (with one tab each) are present from the first visible state and nothing moves.
3. **Given** tabs are on, **When** the program starts with start-up paths given on the command line
   (left, right or active panel) or a saved path that no longer exists (the panel falls back to a rescue
   path), **Then** the strips are present from the first visible state, nothing moves, and the active
   tab's title ends up showing the path the panel really shows (a change of the title text in place is
   allowed; a change of layout is not).
4. **Given** tabs are on, **When** the start-up finishes, **Then** the tabs behave exactly as today:
   the active tab remembers the panel's real start-up location, switching to another tab, closing,
   reopening and dragging tabs work, and the configuration saved at exit holds the same tabs as before.

---

### User Story 2 - Start with tabs off: nothing changes (Priority: P2)

A user who turned panel tabs off starts the program. No strip appears at any moment, and the window
appears and behaves exactly as before this change.

**Why this priority**: the fix must not bring a strip, a gap or a jump to users who do not use tabs.

**Independent Test**: start with tabs off; check that no strip window exists at any moment and the
panels' content areas start directly under their directory lines from the first visible state.

**Acceptance Scenarios**:

1. **Given** tabs are off, **When** the program starts, **Then** no tab strip is shown at any moment and
   nothing moves after the window became visible.
2. **Given** tabs are off and the program has started, **When** the user turns tabs on and off again
   (Options, the Show menu, the toolbar context menu), **Then** the strips appear and disappear as today.

---

### User Story 3 - The same still start in every start-up shape (Priority: P3)

The window appears still in every way the program starts: restored, maximized or minimized (from the
shortcut or the saved placement), with the Light or the Dark theme, either tab style (rounded or
square), any icon set, on a scaled display, the installed or the portable edition, with a first start
on a fresh configuration, and with a configuration imported at start-up.

**Why this priority**: these are the variants of the same start; each one changes the chrome or the
placement and could bring the jump back in a corner.

**Independent Test**: repeat the check of User Story 1 for each start-up shape listed.

**Acceptance Scenarios**:

1. **Given** tabs are on and the window was saved maximized, **When** the program starts, **Then** it
   appears maximized with the strips in place and nothing moves.
2. **Given** tabs are on and the program is started minimized, **When** the user restores the window,
   **Then** the strips are in place and nothing moves after the restore.
3. **Given** tabs are on and the Dark theme is active, **When** the program starts, **Then** the strips
   appear in their dark colours from the first visible state (no light strip and no jump).
4. **Given** a first start with no configuration, **When** the program starts, **Then** it still starts
   without a jump (as today).

---

### Edge Cases

- A start-up path that takes long to read (a slow network share, a plug-in file system): the strips
  are already in place while the panel waits; the window does not jump when the listing arrives.
- More saved tabs than fit the strip (the overflow behaviour of 078): the strip appears with its final
  layout; tabs do not rearrange visibly after the first visible state.
- A saved tab whose location no longer exists: shown as today; the strip does not change its height.
- Display scaling other than 100 % and a font change: the strip's height used for the first layout is
  the same as its final height.
- The splash screen, the start-up order of plug-ins and the "Close for update" / unattended paths
  are unchanged.
- The start-up does not become noticeably slower.
- A second instance started while one is running (the single-instance hand-over) is unaffected.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: When panel tabs are on, both tab strips MUST be present, with their final height and
  their saved tabs, in the main window's first visible state at start-up.
- **FR-002**: After the main window first becomes visible at start-up, the positions and sizes of the
  panels' content areas, directory lines, tab strips and the main window's bars MUST NOT change because
  of the tab strips (only changes the user causes, or a window placement change such as a maximize the
  user started, may move them).
- **FR-003**: The active tab of each panel MUST end up describing the location the panel really shows
  after start-up (including command-line paths and rescue paths), as today; its title MAY be updated in
  place after the first visible state.
- **FR-004**: When panel tabs are off, the start-up MUST NOT show a tab strip at any moment and MUST
  look and behave as before the change.
- **FR-005**: The start without a configuration (first start) MUST keep starting without a jump.
- **FR-006**: The saved tabs, the active tab and the closed-tab history MUST be read, shown and saved
  exactly as before the change (no change to what the configuration stores or where).
- **FR-007**: Turning tabs on or off while the program runs MUST keep working as today.
- **FR-008**: The behaviour MUST be the same in the Light and Dark themes, in both tab styles, with
  every icon set, at any display scaling, minimized/maximized/restored, and in the installed and the
  portable edition.
- **FR-009**: The feature's scope is the jump caused by the tab strips. Any other start-up jump found
  while measuring (a bar or toolbar appearing late) is handled by the findings rule: severity ≤ 5 is
  fixed in this feature with a check and recorded in `fix-log.md`; severity ≥ 6 is added to the
  backlog's *Inbox* (source `measure:448`) and not fixed here. The feature is done when the tab-strip
  jump is gone (SC-001 to SC-004), whatever the other findings.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In 10 of 10 starts with tabs on (several tabs per panel), the panels' content areas and the
  tab strips keep the position and size they had in the first visible state until the start-up is
  finished - 0 layout changes caused by the strips (today: at least one per start, as reported).
- **SC-002**: In 10 of 10 starts with tabs off, no tab strip exists at any moment and the layout does
  not change after the first visible state.
- **SC-003**: The same holds in each start-up shape of User Story 3 (each checked at least once).
- **SC-004**: The tabs the user sees after start-up and saves at exit are identical (count, order,
  locations, active tab) to those of the same start before the change.
- **SC-005**: The time from launch to a usable window is not measurably longer (within the run-to-run
  spread of the same machine).
- **SC-006**: The maintainer, starting the Release build as usual, no longer sees the window jump.

## Assumptions

- "Jump" means the layout change of the whole window when the strips appear late; a single repaint of
  the strip or of a tab's title in place (no movement) is acceptable.
- The scope is the start-up of the main window. Turning tabs on and off at run time already locks the
  window's painting during the change (078, 312) and is not changed.
- No new option, no new UI string, no change to the configuration format, the registry, the plug-in
  interface, the installer or network communication: `PRIVACY.md` and translations are not affected.
- The checks run on the hidden desktop (`tools/run_on_hidden_desktop.ps1`) by recording the panels'
  and strips' window positions from the main window's first visible state; the maintainer's visual
  check on the Release build (SC-006) is a person step owed before the next release.
- Areas to read before the change: the 078, 312, 404, 418 and 423 entries of `specs/FEATURE-HISTORY.md`
  (panel tabs, their layout, the Dark rebar and the tab styles).

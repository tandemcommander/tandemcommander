# Feature Specification: The update level is not offered in a copy that can only notify

**Feature Branch**: `442-update-level-unpacked`
**Created**: 2026-12-01
**Status**: Draft
**Input**: User description: "Backlog item update-level-offered-in-unpacked-copy - implement exactly what it describes." From backlog item update-level-offered-in-unpacked-copy.

## Background

Configuration > General has the check box *Check for a new version of Tandem Commander at
start-up* and under it the list *When a new version is found* with three choices: *Notify me
only*, *Download it and offer installation*, *Install it automatically* (feature 420). The two
higher choices work only in a copy that the installer installed (the program finds an uninstall
entry that names its own folder). A copy of the normal edition that was not installed that way -
the build tree, a folder unpacked or copied by hand - can only notify. The update notification
window already shows the same list disabled for such a copy and says why in its hint (feature
421); the portable edition hides the list on both (feature 428).

Measured at 3ec788c7: the General page enables the list and its label on the check box alone and
never asks whether the copy can install. A hidden-desktop probe on the Debug build of HEAD (the
build tree, which no uninstall entry names) shows the list and label enabled with the check on
(row U1 FAIL) and following the check box (row U2 FAIL); with the Debug seam that makes the
build "installed", the list follows the check box and a choice is stored (rows I1-I3 PASS).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A copy that cannot install does not offer installing (Priority: P1)

A user runs Tandem Commander from a folder they unpacked or copied (not from the installer),
opens Configuration > General and sees the update choices. The list *When a new version is
found* is shown but cannot be changed, as in the update notification window, so it no longer
suggests that this copy could download or install a new version.

**Why this priority**: it is the whole item - a choice that does nothing misleads the user.

**Independent Test**: open Configuration > General in the build tree (no uninstall entry names
it) with the check box on: the list and its label are disabled; clearing and setting the check
box leaves them disabled; OK leaves the stored level as it was.

**Acceptance Scenarios**:

1. **Given** a copy not installed by the installer and the start-up check on, **When** the user
   opens Configuration > General, **Then** the list and its label are disabled and the list
   shows the stored level.
2. **Given** the same page, **When** the user clears and sets the check box, **Then** the list
   and its label stay disabled.
3. **Given** the same page, **When** the user presses OK, **Then** the stored level and the
   start-up check stay as they were.

---

### User Story 2 - An installed copy keeps its choice (Priority: P1)

A user of an installed copy opens Configuration > General: the list is enabled while the
check box is on, disabled while it is off, and a chosen level is stored - as before.

**Why this priority**: the fix must not take the choice away from the copies that can use it.

**Independent Test**: the same page with the Debug seam that makes the build "installed": the
list follows the check box and a choice is stored on OK.

**Acceptance Scenarios**:

1. **Given** an installed copy and the check on, **When** the page opens, **Then** the list and
   label are enabled and show the stored level.
2. **Given** the same page, **When** the user clears the check box, **Then** list and label are
   disabled; set again, enabled.
3. **Given** the same page, **When** the user picks *Install it automatically* and presses OK,
   **Then** that level is stored.

### Edge Cases

- The check box off in a copy that cannot install: the list stays disabled (as before).
- The stored level of a copy that cannot install is *Download...* or *Install automatically*
  (e.g. stored by an installed copy that shares the configuration): the disabled list shows it
  and it is never rewritten by this page.
- The portable edition: the list and label stay hidden (feature 428), unchanged.
- The update notification window: unchanged; it applies the same rule as the page.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: In a copy that cannot install updates, Configuration > General MUST show the list
  *When a new version is found* and its label disabled, whatever the state of the start-up
  check box.
- **FR-002**: In such a copy the page MUST still show the stored level in the list and MUST NOT
  write a level when OK or Apply is pressed.
- **FR-003**: In a copy that can install updates the page MUST behave as before: the list and
  label are enabled exactly while the start-up check box is checked, and a changed level is
  stored.
- **FR-004**: The page and the update notification window MUST decide "the level list is
  enabled" by one shared rule (enabled = the copy can install and the start-up check is on).
- **FR-005**: The portable edition's handling (list and label hidden) MUST stay unchanged.
- **FR-006**: No user-visible text, dialog layout or stored data changes.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In a copy not installed by the installer, the level list cannot be changed on
  Configuration > General in any state of the check box (probe rows U1, U2: FAIL before, PASS
  after).
- **SC-002**: The stored level and the start-up check survive OK on that page unchanged (row U3).
- **SC-003**: An installed copy keeps the behaviour of feature 420 (rows I1-I3 PASS before and
  after).
- **SC-004**: The shared rule is covered by unit checks for all four combinations of "can
  install" and "check on".

## Clarifications

### Session 2026-12-01

- Q: Disable the list, or say why (a new text on the page)? → A: Disable the list and its label,
  as the notification window does; no new text. The item allows either; disabling needs no new
  string, no layout change of a page that is already full and no translation, and the
  notification window - where the copy's limit matters at the moment of an update - already
  says why (autonomous run: conservative).
- Q: Should the disabled list show the stored level or *Notify me only*? → A: The stored level,
  as the notification window does; the page never rewrites it (autonomous run: conservative -
  keeps the stored data and the behaviour of 421).

## Assumptions

- Assumption (autonomous run): "a copy that cannot install updates" is exactly the copy for
  which the existing installation check (features 420/421) answers no; this feature does not
  change how that is decided.
- Assumption (autonomous run): the existing Debug-only seam that makes a build tree "installed"
  is used by the probe; nothing new is added to the shipped program.

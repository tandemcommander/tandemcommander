# Feature Specification: A device folder that cannot be listed no longer hangs the program

**Feature Branch**: `434-portables-unlistable-hang`
**Created**: 2026-11-30
**Status**: Draft
**Input**: User description: "Backlog item portables-a-device-object-whose-properties-cannot-be-read - implement exactly what it describes (Portables: a device object whose properties cannot be read hangs the program)." From backlog item portables-a-device-object-whose-properties-cannot-be-read.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Opening a device folder the device cannot describe whole (Priority: P1)

A user browses a phone (or another portable device) in a panel through the Portable Devices plug-in.
They open a folder in which the device cannot describe one of the objects (a transient device error,
a phone that locks its storage while the folder is open). Today the whole program stops responding and
has to be killed. After the fix the program stays responsive: the user is told once that the folder
could not be listed (with the device's error), and the panel shows the nearest folder above it that
can be listed.

**Why this priority**: a hang loses whatever the user had open in the program (other panel's work,
unsaved viewer state) and the only way out is to kill the process. This is the whole item.

**Independent Test**: with the simulated device of the Debug build, open a device folder that holds an
object the simulated device refuses to describe (`~failprops*`); the program answers window messages,
one error box names the folder, and the panel ends in the parent folder.

**Acceptance Scenarios**:

1. **Given** a device folder holding an object whose properties cannot be read, **When** the user opens
   that folder (at start-up, Enter, a typed path, the drive menu), **Then** the program stays
   responsive, one error message names the folder and the device's error, and the panel shows the
   folder's parent.
2. **Given** the panel shows a device folder and an object in it becomes unreadable, **When** the panel
   is refreshed (after a copy, move, delete or rename of feature 433, or Ctrl+R), **Then** the program
   stays responsive, the error is shown once, and the panel shows the parent folder.
3. **Given** a device folder that lists normally, **When** the user opens or refreshes it, **Then**
   nothing changes compared with today (no message, the folder is shown).

### Edge Cases

- The listing that fails is a device's own root: it is shortened to the list of devices. The listing
  that fails is the list of devices itself (the topmost level): there is nothing shorter to go to; the
  plug-in reports that no path is accessible and the core's existing handling of an inaccessible file
  system takes over (no loop). (Wording corrected after review 1, NOTE 3.)
- The parent of the failing folder cannot be listed either: the path is shortened again, one level per
  pass, until a level lists or none is left - the number of passes is bounded by the path's depth.
- A path that fails while it is being walked to (an ancestor's listing fails before the folder is
  found): already handled by the existing shortening of `ChangePath` in modes 1 and 2 and by the
  existing error in mode 3; unchanged.
- A folder that failed once and later lists again (the device recovered): the remembered failure is
  used by exactly the next path change and then forgotten, so a later visit lists it normally.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: When the plug-in cannot list a device folder whole, it MUST NOT report the folder as
  listed (no partial listing is shown as if it were complete).
- **FR-002**: The plug-in MUST remember the path whose listing failed and the device's error; the next
  request to change to that same path MUST shorten it to its parent (as the plug-in contract asks:
  "shortens the path ... when the path cannot be listed"), in every change mode. "The same path" =
  equal in canonical form by the plug-in's own path comparison.
- **FR-003**: The device's error MUST be shown to the user once per failed listing, naming the folder
  that could not be listed.
- **FR-004**: When the failing path has no shorter form, the path change MUST report failure (no path
  accessible) instead of accepting the same path again.
- **FR-005**: The remembered failure MUST be consumed by the next path change (whatever path it asks
  for), so it never affects a later, unrelated path change.
- **FR-006**: Folders that list normally MUST behave exactly as before (no message, no shortening).
- **FR-007**: The probe row `LIST-FAIL` of feature 433's probe MUST run by default and pass: the program
  stays responsive, one error box of the plug-in is shown, the panel ends in the parent folder.

### Key Entities

- **Failed listing record**: the path whose listing failed and the device's error code; held by one
  panel's file-system object; set by a failed listing, cleared by the next path change and by a
  successful listing.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Opening or refreshing a device folder that holds an unreadable object never makes the
  program stop responding (probe row `LIST-FAIL`: the main window answers within the probe's timeout;
  before the fix it never answered).
- **SC-002**: The user sees exactly one error message for such a folder per attempt to open it.
- **SC-003**: Every other row of feature 433's probe still passes (89 PASS / 0 FAIL at `main`).

## Clarifications

### Session 2026-11-30

- Q: Where does the shortened path go - the parent folder, or the nearest folder that lists? → A: one
  level per pass (the parent); the core repeats the change-and-list loop, so a failing parent is
  shortened again; the number of passes is bounded by the path depth (autonomous run: conservative).
- Q: Is the error shown also during a silent refresh (mode 1)? → A: yes - mode 1 only silences a path
  that no longer exists; an unreadable folder is an error the contract says mode 1 reports ("reports
  ... path inaccessibility, and other errors") (autonomous run: rule - the plug-in contract text).
- Q: Should the readable part of the folder be shown instead? → A: no - the item's *Expected*: "A device
  folder that cannot be listed whole is not shown as if it were" (autonomous run: item).
- Q: How does the plug-in decide that a requested path is "the same path" whose listing failed? → A: the
  requested path in its canonical form equals the remembered one by the plug-in's own path comparison
  (the one it already uses to find the root); any other path is changed to as before and the remembered
  failure is dropped (autonomous run: conservative).

### Maintainer decisions

The item has no `## Decisions` section: none.

## Assumptions

- Assumption (autonomous run): the fix stays in the plug-in's framework (`CFxPluginFSInterface`), the
  only implementation of the shortening contract that broke; the core's loop is correct by the
  contract and is not changed (the core is shared by every file-system plug-in).
- Assumption (autonomous run): the device's error text is the existing one of the plug-in's change-path
  error box (`IDS_FX_CHANGEPATHERRORFMT` with the HRESULT's description); no new UI string.
- Assumption (autonomous run): a real phone whose storage locks is not available to the run; the
  simulated device's `~failprops` seam stands for it, and a check on a real device joins the release
  checklist only if the review asks for it.

# Feature Specification: Disk Map works with a folder of any number of files

**Feature Branch**: `514-diskmap-block-table`
**Created**: 2026-12-20
**Status**: Draft
**Input**: From backlog item `disk-map-writes-past-its-block-table-on-a-huge-folder`: "Disk Map writes past its block table when it scans a very large folder"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The map of a very large folder (Priority: P1)

A user opens Disk Map on a volume with many millions of files. The scan ends and the map is shown;
the program stays stable while the user resizes the window, zooms and scans again.

**Why this priority**: today the program's memory is corrupted from about 5.5 million files on - the
program crashes or stops responding, and everything open in it is lost.

**Independent Test**: lay out a map of 6 million files with the plug-in's own code and check that the
program's memory is intact; the same test fails on the version before.

**Acceptance Scenarios**:

1. **Given** a folder of 6 million non-empty files, **When** its map is laid out, **Then** every file
   has its area and the memory is intact.
2. **Given** a shown map, **When** the window is resized or the user zooms, **Then** the memory of the
   previous map is used again, not added to.

---

### User Story 2 - Not enough memory (Priority: P2)

The computer runs out of memory while Disk Map scans a folder or lays out its map. The scan ends, the
window says that there is not enough memory, and the rest of the program goes on working. The user can
close the window or try again.

**Why this priority**: without the fixed limit the memory is the only limit left, so reaching it must
be safe.

**Independent Test**: fail every single memory request of a scan and of a layout in turn; each time the
result is the message, never a crash, and the next scan works.

**Acceptance Scenarios**:

1. **Given** a running scan, **When** a memory request fails, **Then** the scan ends and the window shows
   "not enough memory" instead of a map.
2. **Given** a finished scan, **When** the layout of the map (the first, after a resize or a zoom) runs
   out of memory, **Then** the window shows the same message, and a later resize or Ctrl+R shows the map
   when there is memory again.
3. **Given** the message, **When** the user moves the mouse, clicks, presses the arrow keys or opens the
   menu over it, **Then** nothing breaks.

### Edge Cases

- The memory runs out in a nested folder: the whole scan ends, never a map that silently lacks a folder.
- The user cancels the scan (Esc): the text "File search cancelled..." stays as it is.
- The memory runs out while the scan writes a line into its log: the scan ends the same way.
- The program is closed while the message is shown.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The number of memory blocks a map uses MUST be limited only by the memory of the computer.
- **FR-002**: Blocks kept from the previous map MUST be used again by the next one.
- **FR-003**: A failed memory request during a scan MUST end the scan, release what it collected and show
  a message in the Disk Map window.
- **FR-004**: A failed memory request while a map is laid out MUST show the same message, keep no part of
  the unfinished map and release the blocks.
- **FR-005**: No failed memory request of FR-003 / FR-004 may corrupt memory, leak or end the program.
- **FR-006**: After the message a new scan (Ctrl+R) MUST work when there is memory again.
- **FR-007**: The map of a folder that worked before MUST look exactly the same.
- **FR-008**: The message MUST be translated like the other texts of the window.

### Key Entities

- **Scanned tree**: the folders and files of the scan with their sizes.
- **Map layout**: one entry for every non-empty file and folder, stored in the blocks.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A map of 6 million files is laid out with the memory intact (before: the program ends).
- **SC-002**: 100 % of the memory requests of a scan and of a layout, failed one at a time, end in the
  message or in a complete map; 0 crashes, 0 leaks (before: 50 of 58 end the program).
- **SC-003**: The map of an ordinary folder is pixel-identical before and after.
- **SC-004**: The automated rule test of the block store fails on the code before the fix.

## Clarifications

### Session 2026-12-20

- Q: What happens to a scan that runs out of memory - a partial map or no map? → A: no map, the message (autonomous run: item - "ends the scan with a message")
- Q: Where is the message shown? → A: in the window, in the place and look of the existing "File search cancelled..." text, not in a box (autonomous run: conservative - a box would open a loop of the window's thread, feature 143)

## Assumptions

- Assumption (autonomous run): the scan's own memory requests belong to the item ("a failed allocation
  ends the scan with a message and corrupts nothing"), not only the block store.
- Assumption (autonomous run): the texts, icons and tooltips the window itself builds are outside the
  scope; a failure there behaves as before (the program's own box "Insufficient memory...").
- The fix takes over the change of Open Salamander's commit `a201fa3` (GPLv2) for the block store; the
  file keeps its copyright line.

# Feature Specification: The internal viewer closes safely while one of its own boxes, dialogs or menus is open

**Feature Branch**: `515-viewer-close-in-box`
**Created**: 2026-12-20
**Status**: Draft
**Input**: Backlog item `heap-corruption-after-f3-on-a-32-000-character-path` ("Crash (heap
corruption) after F3 on a file with a 32,000-character path"). From backlog item
heap-corruption-after-f3-on-a-32-000-character-path.

## Background (measured at d19cf856)

- On the maintainer's machine `.txt` opens in the Code Viewer plug-in; 18 hidden-desktop rows (Debug
  and the 0.6.1 Release build, 1,000 and 32,000 characters) passed there.
- In Windows Sandbox (fresh configuration, code page 1250, 0.6.1, no network, no clipboard sharing)
  F3 on the item's file opens the **internal** viewer. The file's text has a line of about 32,000
  characters (`relpath=...`), so while it loads the viewer asks "This file contains line with more
  than 10000 characters ... Do you want to see this file in hexadecimal mode?".
- Closing the viewer window, or the whole program, while that question is open crashed 0.6.1 with
  exactly the item's event (0xc0000374, `ntdll.dll` + 0x112f75); the crash happened while the
  program was saving its configuration, and every later start reported the configuration in the
  registry as corrupted and offered to remove it.
- With full page heap every such run stopped at the first bad write: the viewer's thread wrote
  into its own, already freed, window object (`FindPreviousEOL` <- `FindSeekBefore` <-
  `HeightChanged` <- `FileChanged` <- `OpenFile`), while the main thread was closing all viewers.
  The same with `LongPathsEnabled` = 0.
- The path length is incidental: rows with 1,000 and 10,000 characters (no line over 10,000
  characters) passed. The defect is the class of feature 143: a window destroyed inside a loop of
  its own thread.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it is a rule of how a run works, not of what is built (SKILL.md step 3.0); the same limits are applied to this batch by the maintainer's local instructions of 2026-12-20, so the run counts ten anyway

### Session 2026-12-20

- Q: What is the cause the item asks for? -> A: Not the path: the internal viewer is destroyed
  inside a modal loop of its own thread (its long-line question), and the code that opened the
  loop runs on in freed memory (measured with page heap; autonomous run: measured).
- Q: Which close requests must wait? -> A: Every one that can reach the viewer window while its
  thread is inside one of the viewer's own loops: the close all viewers get when the program
  exits, a close sent to the viewer window by another program or a test driver, the viewer's own
  Exit command; whatever loop is open: a message box, a dialog (Find, Go to offset, Open, Save
  As / Copy to File), the window's menu bar or context menu, a drag of the selection
  (autonomous run: rule - CLAUDE.md standing rule of 143).
- Q: What happens to an open box when the close waits? -> A: As in 143: the viewer's own boxes
  and dialogs are ended with their most conservative answer (Cancel where there is one, else No,
  else Abort; a box with only OK is left for the person - review 2: it may say where the only copy
  of the user's data is - except when the program exits: then OK too, review 3, else the exit
  kills the viewer's thread and leaves its temporary copy), a menu is ended without a command; a drag is not interrupted (it ends with the mouse
  button). Then the window closes the way it closes today (autonomous run: rule 143 /
  conservative).
- Q: Does anything change when no loop is open? -> A: No: the window closes at once, exactly as
  before (autonomous run: conservative).
- Q: Is the Code Viewer plug-in affected? -> A: Not by this item's defect (it did not reproduce
  there in 18 rows); plug-in viewers stay unchanged (autonomous run: conservative - scope of the
  item).
- Q: What does the program's exit do when a viewer's loop cannot be ended (a drag in progress)?
  -> A: The exit goes on exactly as today (it waits its usual short time for viewer windows, then
  continues); the viewer is never destroyed inside the drag (autonomous run: conservative).
- Q: A file dropped onto the internal viewer has a path over 259 characters - the drop query
  reads it into a MAX_PATH buffer and cuts it (seen while measuring). Fixed here? -> A: No - the
  open backlog item `drop-onto-user-menu-bar-command-line-or-viewer-long-names` (severity 7)
  names exactly this site and asks for one shared reader with a message on refusal; it stays
  there (review 1 of 515; an earlier answer "fixed here" was withdrawn) (autonomous run: rule -
  one defect, one item).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Quitting the program while the viewer asks a question (Priority: P1)

A person opens a file with a very long line in the internal viewer; the viewer asks whether to
show it in hexadecimal mode. Before answering, the person quits the program (or an installer
closes it for an update). The program ends cleanly and its configuration stays usable.

**Why this priority**: the measured crash; it also left the stored configuration corrupted.

**Independent Test**: F3 on a file with a line over 10,000 characters, wait for the question,
close the main window; the process ends with exit code 0, no crash report, the next start loads
the configuration.

**Acceptance Scenarios**:

1. **Given** the viewer's long-line question is open, **When** the program is closed, **Then** the
   question disappears, the viewer closes, the program exits with code 0 and writes no crash
   report.
2. **Given** the same, **When** the program is started again, **Then** it starts without the
   "configuration is corrupted" message.

---

### User Story 2 - The viewer window is closed while its question is open (Priority: P1)

The viewer window receives a close request (another program, a test driver, the taskbar) while
its question is open. The viewer closes, the program keeps running and can view files again.

**Why this priority**: the action of the item's test driver ~2 s after F3.

**Independent Test**: F3 on the long-line file, wait for the question, send the viewer window a
close request; the viewer and its question disappear, the main window answers, F3 works again,
the program later exits with code 0.

**Acceptance Scenarios**:

1. **Given** the long-line question is open, **When** the viewer window is asked to close, **Then**
   no crash happens, the viewer window and the question are gone within a few seconds, the main
   window responds.

---

### User Story 3 - Long paths keep working (Priority: P2)

Copy Full Name and F3 on files whose full path has 1,000, 10,000 and 32,000 characters work, with
`LongPathsEnabled` set to 1 and to 0.

**Independent Test**: the probe rows of 1,000 / 10,000 / 32,000 characters, in Windows Sandbox
with both values.

**Acceptance Scenarios**:

1. **Given** such a file, **When** Copy Full Name then F3 run, **Then** the clipboard holds the
   whole name, a viewer opens, and the program exits cleanly afterwards.

### Edge Cases

- A close request while a dialog of the viewer opened a nested box (Find -> "not found", OK only):
  the box waits for the person (at the program's exit it is ended with OK), then the dialog is
  cancelled and the viewer closes.
- A box opened after the close request (the code after the cancelled question shows another one):
  it is ended too, unless it only informs (OK alone): that one waits for the person, then the
  viewer closes (review 2: the viewer's "copy kept in <temp file>" message must be read); when
  the program exits it is ended with OK as well (review 3: the exit does not wait for a person -
  a viewer still open after its short wait is killed, leaving its temporary copy behind).
- A close request while the window's menu or context menu is open: the menu ends without a
  command, then the viewer closes.
- A close request during a drag of the selection: the viewer closes when the drag ends.
- A second close request while one is pending: nothing more happens; the viewer closes once.
- The viewer window disabled by something other than its own loop: the close still happens (no
  endless waiting).
- The program exits while a viewer's loop cannot be ended (a drag): the exit goes on as today.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The internal viewer's window MUST never be destroyed while its thread is inside one
  of the viewer's own loops (box, dialog, menu, drag); a close request arriving there is
  remembered (pending).
- **FR-002**: A pending close MUST end the viewer's own open boxes and dialogs with their most
  conservative answer (Cancel, else No, else Abort; a box with only OK waits for the person, except at the program's
  exit, where it gets OK) and end an open menu without a command, also a
  box opened later while the close is pending.
- **FR-003**: A pending close MUST be carried out once the outermost loop has ended, before the
  viewer waits for anything from the person again; the window then closes exactly as it closes
  today (its position and settings saved as today).
- **FR-004**: The viewer's own Exit command MUST follow FR-001 to FR-003.
- **FR-005**: With no loop open, a close request MUST close the viewer at once, as before (a close the
  system sends from inside its own handling - Alt+F4, the X button - is carried out right after that
  handling returns, review 2).
- **FR-006**: The decision (close now / wait; which answer ends a box) MUST be a pure rule in a
  header under `src/common/` with `saltests` checks.
- **FR-007**: A probe MUST show the defect on the code before the fix (a negative control) and its
  absence after: the long-line question open, then (a) the viewer window closed, (b) the program
  closed - for a short path and for the 32,000-character path.
- **FR-008**: Copy Full Name and F3 at 1,000, 10,000 and 32,000 characters MUST work with
  `LongPathsEnabled` = 1 and = 0 (Windows Sandbox).
- **FR-009**: (withdrawn after review 1) A file dropped onto the internal viewer with a long name
  is left to the open item `drop-onto-user-menu-bar-command-line-or-viewer-long-names`; this
  feature does not change the drop.

### Key Entities

- **Pending close**: a remembered request to close the viewer window that arrived inside one of
  its loops.
- **Own loop**: a box, dialog, menu or drag the viewer's thread runs for that viewer.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In Windows Sandbox with full page heap, the rows "question open, then close" end with
  no access violation and no crash in 100% of runs (before the fix: every run).
- **SC-002**: The program exits with code 0 in every probe row, and the next start never reports a
  corrupted configuration.
- **SC-003**: The viewer and its question are gone within 3 seconds of the close request.
- **SC-004**: All rows of 1,000 / 10,000 / 32,000 characters pass with both values of
  `LongPathsEnabled`.

## Assumptions

- Assumption (autonomous run): the item's crash is this defect - same event, same offset, same
  timing (the test driver closed the viewer window ~2 s after F3) - although the original run kept
  no dump.
- Assumption (autonomous run): the Code Viewer plug-in and other plug-in viewers are out of scope;
  143 already covers Disk Map.
- Assumption (autonomous run): the drag of a selection is not interrupted by a close request.
- Windows Sandbox is available on the machine; page heap and `LongPathsEnabled` are changed only
  inside it.

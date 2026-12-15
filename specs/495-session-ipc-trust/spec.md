# Feature Specification: Another program of the session cannot crash, steer or freeze the program through its shared process list and copy-hook memory

**Feature Branch**: `495-session-ipc-trust`
**Created**: 2026-12-15
**Status**: Draft
**Input**: User description: "Backlog item session-ipc-objects-trust-any-writer-process-list-copy-hook - implement exactly what it describes." From backlog item session-ipc-objects-trust-any-writer-process-list-copy-hook.

## Clarifications

### Session 2026-12-15

- Q: Where do the scoped names live - the session's own namespace with the account and level in the name, or the user namespace of feature 473 with a level suffix? → A: The session's namespace (as before) with `_<account SID>_<integrity RID in hex>` appended to every name. The 473 namespace spans all sessions of the user: "only one instance" would hand a start to a copy in another Remote Desktop session the user cannot see, and the Tasks dialog would list copies of other sessions (autonomous run: conservative - keeps the list per session as it was; the item allows either form).
- Q: What does the program do when an object of its scoped name already exists but is not trusted (another owner, a lower label, a smaller view)? → A: It closes what it opened and runs without the shared process list (no commands accepted, Tasks dialog lists nothing, "only one instance" starts a new window, the settings import counts "another copy may run"); it never falls back to another name (autonomous run: conservative - refuse instead of guessing).
- Q: Which accesses does the mandatory label refuse from below? → A: Write, read and execute (wait) up: a lower level can neither change, read (the list holds panel paths) nor hold or wait on the objects (autonomous run: conservative).
- Q: How long may the program wait for the copy-hook mutex, and what happens on a timeout? → A: At most 5 seconds (the existing bound of the process list, `TASKLIST_TODO_TIMEOUT`); on a timeout the step is skipped as if no copy-hook memory existed (autonomous run: rule - the existing bound of the same area).
- Q: How does the settings import find another copy now that copies of another account or level no longer share the list? → A: The list (another entry, or the list unavailable or busy, both count as "another copy may run"), plus a process snapshot: another process of this session whose image is this program's file (by full path; a process whose path cannot be read counts) (autonomous run: conservative - keeps the import's fail-closed rule of its feature and its old coverage: every copy of the session).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A program at a lower level or of another user cannot command my copy (Priority: P1)

I run Tandem Commander (also elevated, "as administrator"). Another program of my Windows session - running at a lower integrity level (a normal program against my elevated copy, a sandboxed program against my normal copy) or under another account started with *Run as* - tries to use the copies' shared process list to break, end, retitle or re-path my copy.

**Why this priority**: The defect of the item: the objects carry an Everyone full-access descriptor without a label, so any program of the session can write commands into them. Measured at ab6b8830: objects created first with a Low label were used by the program, and a BREAK sent through them broke it.

**Independent Test**: The probe pre-creates the process-list objects with a Low mandatory label, starts the program and sends BREAK through those objects; it reads the descriptor of the program's own objects.

**Acceptance Scenarios**:

1. **Given** the program runs, **When** its process-list objects are inspected, **Then** their access list names only the user's account and the system account, and they carry a mandatory label at the program's own integrity level.
2. **Given** an object of the process list was created first by a program at a lower integrity level or owned by another account, **When** the program starts, **Then** it does not use that object (it runs without the shared process list) and a command sent through it has no effect.
3. **Given** the same user's program at the same level writes a command (the boundary is user + integrity level), **When** it fires the event, **Then** the command is still carried out (control: the shared list still works between copies of one class).

---

### User Story 2 - A corrupt shared list never crashes a copy (Priority: P1)

A program that can write the list sets an impossible item count, or pre-creates a list smaller than the program expects.

**Why this priority**: Measured at ab6b8830: a count of 0xFFFFFFFF crashed every new start, a count of 600 crashed the Tasks dialog (stack array overrun), and a pre-created 4 KB section crashed the start.

**Independent Test**: Probe rows COUNTSTART, COUNTTASKS, SMALL.

**Acceptance Scenarios**:

1. **Given** a running copy whose list claims 0xFFFFFFFF items, **When** a second copy starts, **Then** it shows its main window and nothing crashes.
2. **Given** a list claiming 600 items, **When** the Tasks dialog opens, **Then** it shows at most 500 entries and the copy keeps running.
3. **Given** a pre-created list section smaller than the list, **When** the program starts, **Then** it does not use it and starts normally.
4. **Given** text fields of a command (panel paths, title prefix) without a terminating zero, **When** the command is carried out, **Then** every text ends inside its field.

---

### User Story 3 - The copy-hook objects cannot hang or freeze the program (Priority: P2)

The copy-hook objects (mutex, memory, paste event) serve only the Explorer shell extension, which the product does not ship.

**Why this priority**: Measured at ab6b8830: holding the copy-hook mutex hung the start (no main window in 40 s); a forged paste event froze the main window (no answer within 1.5 s).

**Independent Test**: Probe rows HOLD, PASTE, DESC (copy-hook part).

**Acceptance Scenarios**:

1. **Given** no shell extension is registered (the shipped product), **When** the program runs, **Then** none of the copy-hook objects exist and no thread listens for the paste event.
2. **Given** another program holds a mutex of the copy-hook's name, **When** the program starts, **Then** the start is not delayed.
3. **Given** the shell extension is registered, **When** the program waits for the copy-hook memory, **Then** every wait is bounded and a timeout skips the step instead of hanging.

---

### User Story 4 - Copies of one class still cooperate (Priority: P2)

"Only one instance" hands a second start to the running copy; the Tasks dialog lists the copies and can break, end or highlight them; the settings import refuses while another copy runs.

**Why this priority**: The names change; the shared list must still work for copies of the same user at the same level, and the settings import must not start trusting a narrower list.

**Independent Test**: Probe row ACTIVATE; the settings-import check reviewed and covered by unit rules.

**Acceptance Scenarios**:

1. **Given** a running copy and "only one instance", **When** a second copy starts, **Then** it ends and the running copy takes its title and paths.
2. **Given** another copy of this program runs in the same session at another integrity level or under another account, **When** the user applies a settings import, **Then** the import still refuses (the other copy is found although it no longer shares the list).

### Edge Cases

- The user's account or the integrity level cannot be read: the program runs without the shared process list (fail closed: no commands accepted), and the settings import counts "another copy may run".
- Two copies start at the same moment: one creates the list, the other joins it; the list is initialised only by the copy that created the memory.
- The list is full (500 entries): stale entries are dropped first, as before; a copy that still does not fit is not listed.
- The portable edition keeps its per-copy scope (feature 428): its names carry both the copy's scope and the user + level part.
- Copies of 0.6.0 and older use the old names: they and this version neither see nor command each other (recorded limit).
- An elevated copy and a normal copy of the same user no longer share the list: each lists only its own class in the Tasks dialog (recorded limit; the old shared list was the defect).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The process-list objects (memory, mutex, two events) MUST be created with an access list naming only the user's account and the system account, and a mandatory label at the creating copy's integrity level that refuses writes, reads and waits from below.
- **FR-002**: Their names MUST stay in the session's namespace and carry the user's account identifier and the integrity level (`<name>_<account SID>_<RID hex>`), so that copies of different accounts or levels use different objects.
- **FR-003**: When an object of these names already exists, the program MUST use it only when its owner is the user's account or the copy's default owner and its integrity label is not below the copy's level; otherwise the program runs without the shared process list.
- **FR-004**: Every reader of the list MUST bound the item count to the 500 maximum before using it and read it once; commands MUST be carried out from a local copy whose text fields are forced to end inside their fields.
- **FR-005**: The mapped size of the list (and of the copy-hook memory) MUST be checked to hold the whole structure before any use; a smaller view is refused.
- **FR-006**: The copy-hook objects and the paste listener MUST exist only when the shell extension was registered at start-up; they get the same descriptor, naming and trust rules as FR-001 to FR-003.
- **FR-007**: Every wait of the program on the copy-hook mutex MUST be bounded to 5 seconds; a timeout skips the step.
- **FR-008**: The settings import's "another copy runs" check MUST keep covering every copy of this program in the session (any account, any level: a process snapshot by the program's full image path, an unreadable path counting as a copy), and MUST count "another copy may run" when the shared list is unavailable or busy.
- **FR-009**: The helper that built the Everyone descriptor (with its wrong length argument) MUST no longer be used by the program; the shell extension's copy of it gets the length fixed.
- **FR-010**: The shell extension (not shipped) and the developer tool salbreak MUST use the same naming so that they still reach the copies of their own account and level.
- **FR-011**: The pure rules (the name, the count bound, the size check, the trust decision, the text bound) MUST be covered by unit rules.

### Key Entities

- **Process list**: shared memory of the copies of one class (account + level + portable scope): item count, up to 500 items, a command (todo, its number, time, target process, start-up parameters).
- **Copy-hook memory**: shared memory between the program and the Explorer copy hook: target path, operation, paste handshake.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe rows DESC, COUNTSTART, COUNTTASKS, SMALL, SQUATLOW, HOLD and PASTE all fail at ab6b8830 and all pass after the change.
- **SC-002**: The control rows BREAKCTL and ACTIVATE pass before and after (the list still works for one class; the probe's writer is effective).
- **SC-003**: The unit rules of FR-011 pass, and a negative control (the old unbounded count) fails them.
- **SC-004**: No start of the program is delayed by any object another program created, beyond the existing 5-second bounded waits.

## Assumptions

- Assumption (autonomous run): the cross-level case with an elevated copy cannot be driven in the run (Medium IL, no UAC prompt); it is shown by the Low-labelled squat row and owed to a person as a release-checklist line.
- Assumption (autonomous run): the boundary is the user's account and integrity level; a program of the same account at the same level can still command the copy (it could inject into it anyway).
- Assumption (autonomous run): the shell extension is not shipped; its end-to-end paste through Explorer is not driven; an elevated copy's copy hook is no longer reachable from Explorer (Medium), which is the intended effect.

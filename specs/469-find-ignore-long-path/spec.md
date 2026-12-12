# Feature Specification: Long paths in Find's ignore list

**Feature Branch**: `469-find-ignore-long-path`
**Created**: 2026-12-12
**Status**: Draft
**Input**: User description: "Backlog item the-find-ignore-list-copies-a-path-longer-than-259-bytes - implement exactly what it describes." From backlog item the-find-ignore-list-copies-a-path-longer-than-259-bytes.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Ignoring a deep folder from the Find log (Priority: P1)

A search reports an error for a folder deep in the tree (its path is longer than 259 UTF-8 bytes, e.g. a folder with an accented or CJK name). The user chooses *Ignore* in the Find log so later searches skip the folder, then opens *Options > Ignore* to see the list.

**Why this priority**: This is the defect of the item: the list copies the long path into a fixed buffer of the list control and corrupts the program's memory (measured: a failure box at the exit, the program hangs, the path is not saved).

**Independent Test**: Search a fixture folder holding a deep folder whose listing is denied, Ignore it from the Find log, open the ignore list, confirm with OK, quit; the program does not fail and the configuration holds the folder's path whole.

**Acceptance Scenarios**:

1. **Given** a Find log entry for a folder whose path is 495 bytes long, **When** the user chooses Ignore and opens the ignore list, **Then** the list shows the item (its text cut at a whole letter if it does not fit the list's line), nothing fails, and after OK and the exit the stored path is the folder's whole path.

---

### User Story 2 - A long ignore path survives a restart (Priority: P1)

The user's ignore list holds a path longer than 259 bytes (added from the Find log, or present in the configuration). The program starts again.

**Why this priority**: Measured at HEAD: the loader reads the stored value into a 260-byte buffer, shows "Error Loading Configuration (More data is available)" at the start, turns the item into an empty path and saves it empty at the exit (the user's path is lost); the empty item then makes every search ignore every subfolder.

**Independent Test**: Seed the configuration with an ignore path of about 500 bytes, start the program, open the ignore list, OK, quit: nothing is asked at the start and the stored path is unchanged. Search a folder with one ignored and one normal subfolder: the normal one is found.

**Acceptance Scenarios**:

1. **Given** a stored ignore path of 496 bytes, **When** the program starts, **Then** nothing is asked and the ignore list holds the path whole.
2. **Given** a stored ignore path of 648 bytes (not an existing folder) and the relative item `ign469`, **When** the user searches a folder with `sub\a469.txt` and `ign469\b469.txt`, **Then** exactly `a469.txt` is found (the long item does not switch the ignore list off and does not ignore everything).

---

### User Story 3 - Editing a long item in place (Priority: P2)

The user opens the in-place edit (F2) on an ignore item whose path is longer than the list's text buffer.

**Why this priority**: The list's edit can hold only 259 bytes; a cut text stored back - changed or not - would replace the user's path by another one (review 1 measured a changed one stored as 258 bytes); refusing the edit instead took away renaming a long item (review 2).

**Independent Test**: F2 on the long item: the edit opens empty; Enter, OK, quit: the stored path is unchanged. A typed text replaces the item whole. F2 on a short item opens with its text as before.

**Acceptance Scenarios**:

1. **Given** an item of 496 bytes, **When** the user starts its in-place edit (F2, a typed letter, a click), **Then** the edit opens without the cut text (empty, or holding the typed letter); Enter on the empty edit or Esc keeps the whole path.
2. **Given** that edit, **When** the user types `probe469` and presses Enter, **Then** the item's path is `probe469`.
3. **Given** a short item, **When** the user opens its edit, **Then** it holds the item's text as before and a changed text is stored.

### Edge Cases

- A path of exactly 259 bytes is shown and edited whole (as before).
- A path that is not valid UTF-8 (WTF-8 with an unpaired surrogate) is shown cut at a whole code unit sequence; never more than the buffer holds.
- A stored value that cannot be read at all (missing) gives an empty item, as before.
- An item that does not fit can still be switched on / off, moved, deleted and replaced through its (empty) in-place edit; it cannot be changed partly in place.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The ignore list MUST never copy more than its text buffer holds: a path longer than the buffer is shown cut at a whole letter, for display only.
- **FR-002**: The in-place edit of an item whose text does not fit the list's buffer MUST open without the cut text (empty); an empty edit is not saved, so the item keeps its whole text unless the user types a new one, which is stored whole (too long a typed text stays refused as since feature 468). Items that fit are edited as before. This holds for both Find lists (ignore list and Find options).
- **FR-003**: The configuration loader MUST read a stored ignore path of any length whole (no length limit), without an error message.
- **FR-004**: Preparing the ignore list for a search MUST accept items of any length; one long item must not switch the whole list off.
- **FR-005**: The Find options list (feature 468's same rule, written inline) MUST keep behaving as now; the display and keep-whole rule is one shared, tested helper used by both lists.

### Key Entities

- **Ignore item**: a path (relative, rooted or full) plus an enabled flag; stored in the configuration under `Find Ignore\<n>` (`Path`, `Enabled`).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe `find469_probe.ps1` passes every row (before: 5 PASS / 9 FAIL), with no failure box, no bug report and exit code 0 in every row.
- **SC-002**: A stored ignore path of 496 and of 648 bytes is unchanged in the configuration after a start, the ignore dialog and the exit.
- **SC-003**: `saltests` checks of the shared display / keep-whole rule pass (whole copy, cut at a whole letter for 2-, 3- and 4-byte letters, unchanged / changed / shorter edits).

## Assumptions

- Assumption (autonomous run): the list control's text buffer stays `MAX_PATH` bytes (it is shared by every edit list owner; feature 027 calls it a fixed ABI of the list) - the owner adapts, as Find options did in feature 468.
- Assumption (autonomous run): the masks lists of Highlighting / Viewers / Editors copy with `lstrcpyn(..., MAX_PATH)` without a whole-letter cut, but their stored values are read into `MAX_PATH` bytes, so a longer value cannot reach the list - noted in `fix-log.md`, not changed.
- Assumption (autonomous run): the settings import (`cfgimport.cpp`) skips an ignore path of `MAX_PATH` bytes or more as incomplete - a refusal, not a cut; left as it is.
- No UI string changes; no translation refresh.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions`).

### Session 2026-12-12

- Q: How is a path that does not fit the list's line shown - cut plainly at a whole letter, or with an ellipsis mark? → A: cut plainly at a whole letter, as the Find options list does since feature 468 (an added mark would make the edit's text differ from any prefix and needs the same keep-whole rule anyway) (autonomous run: conservative)
- Q: Is a stored ignore value of unusual length (a hand edit of thousands of bytes) limited when loaded? → A: no - it is read whole into a heap buffer of its own size; a path is never cut (CLAUDE.md standing rule, 097) (autonomous run: rule)
- Q: How does the in-place edit of a long item keep the path? → A: the edit opens empty - the cut text is never in it, Enter / Esc keep the whole path, a typed text replaces it whole (review 1: keeping the path only for an unchanged cut edit still stored a changed cut text; review 2: refusing the edit took away the rename). The item's *Expected* allows "refuses or keeps the whole path"; no new string (autonomous run: item + review recommendation)

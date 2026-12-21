# Feature Specification: Delete to the Recycle Bin - lengths counted as Windows counts them, nothing lost silently, the result reported

**Feature Branch**: `518-path-length-recycle-bin`
**Created**: 2026-12-21
**Status**: Draft
**Input**: User description: "Backlog item one-path-length-rule-and-the-recycle-bin-limit - implement exactly what it describes." From backlog item one-path-length-rule-and-the-recycle-bin-limit.

## Background (measured at 1ff0b90a6)

By reading:

1. Panel, Delete to the Recycle Bin (`DeleteThroughRecycleBin`): a folder of the selected items
   whose UTF-8 form has 259 or more bytes refuses the whole delete with "Cannot finish operation
   because of too long name" - a folder of 130 Cyrillic letters (about 140 characters) is refused
   although Windows takes up to 259 characters. The result of the system's delete is stored and not
   used: the program never says that something was not deleted.
2. Find window, Delete: the result of the system's delete is not looked at either.
3. Deleting with "Use Recycle Bin for: files matching masks": a file whose path has 260 or more
   UTF-8 bytes is refused as "too long" although Windows would take it.
4. The recycle branch of removing an (empty) folder refuses 260+ bytes and then deletes permanently;
   at HEAD that branch is not reachable (every folder removal of a delete is made with "no Recycle
   Bin"; folders are removed permanently once their files were handled, by design of the masks
   mode).

Measured with a scratch program (`probe/rbmeasure.cpp`, `probe/rbm2.cpp`; LongPathsEnabled = 1;
the program's own manifest declares long-path awareness):

5. In a long-path-aware program the system's Recycle Bin takes paths up to **259 UTF-16 units**
   (fresh process; after a short item was recycled in the same process, up to about 290). A longer
   item is **deleted permanently instead**: silently when the program asked for no questions (the
   masks mode does), otherwise after the system's own question "Do you want to permanently delete
   this file/folder? ... names too long for the Recycle Bin".
6. A folder holding one item too deep for the Recycle Bin is deleted permanently **as a whole**.
7. Once the system deleted one item permanently, the **following items of the same delete** are
   deleted permanently as well - also when the user answered the question only for the first one.
8. In a program that is not long-path aware (Explorer is not) the same system code recycles items of
   at least 2,000 units. Handing the system the `\\?\` form instead fails completely.
9. The system's per-item notification ("before deleting this item", with a flag saying whether it
   will go to the Recycle Bin) can stop the delete before an item that would be destroyed: nothing is
   deleted permanently, the items after it are not touched, and no system message appears. A
   system error with a "Retry / Cancel" choice (file in use) still appears.
10. The system accepts items up to 32,700 units (32,760 fails).

## Clarifications

### Maintainer decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20) - binding
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20) - binding (an exception for Explorer's depth was dropped after review 8: the system's own surrogate `dllhost.exe` runs the Recycle Bin operation out of the program's process and recycles as deep as Explorer - nothing to ship)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): a decision about how a run works is not followed by SKILL.md step 3.0; the same counts apply to this run anyway through the batch instructions of 2026-12-20 (CLAUDE.local.md)

### Session 2026-12-21

- Q: What is "the limit of Windows" for the Recycle Bin, and how does the program find it? → A: the limit is the one the system applies in this program at the moment of the delete (measurement 5: 259 units in a fresh process, sometimes more); the program does not guess it - it hands every item to the system and lets the system say, item by item, whether the item goes to the Recycle Bin. An item the system would not recycle is never destroyed by the program's Recycle Bin delete: the delete stops before it (measurement 9), it is set aside, and the rest of the items continue in a new delete. (autonomous run: item Approach + decision 1)
- Q: What happens to the items that cannot go to the Recycle Bin? → A: the program asks once: "N items cannot be moved to the Recycle Bin because their names are too long for it" with their names, "Do you want to delete them permanently?" - Yes deletes them permanently, No leaves them. (autonomous run: item Expected "nothing is deleted permanently without a question")
- Q: The system's own questions (the Recycle Bin confirmation and "permanently delete?") appear in an order the program cannot follow (measurement 7: after one "Yes" the next items are destroyed without a question) - keep them? → A: no. The Recycle Bin delete runs without the system's questions; the program asks itself: the confirmation "move to the Recycle Bin?" exactly when Windows' own setting "Display delete confirmation dialog" asks for it (as the system asked before), and the "delete permanently?" question above. The system's error choices (file in use: Retry / Cancel) stay. (autonomous run: conservative - the only order that keeps "nothing permanently without a question")
- Q: Explorer recycles deeper paths than a long-path-aware program can (measurement 8). Does this feature run the delete in a helper program that is not long-path aware? → A: yes, in the one Windows itself provides: the Recycle Bin operation is created out of process (`CLSCTX_LOCAL_SERVER`), in the system's surrogate `dllhost.exe` (the class's AppID has a `DllSurrogate`), which is not long-path aware - like Explorer. Nothing new is shipped. Measured (reviews 8, 9): there the limit is 259 units of the path's short (8.3) form at any length of the path itself (a volume without short names: 259 units of the path), in the program's own process 259 units of the path; the program falls back to its own process when the surrogate does not start. (first answered "no - a helper to ship, a `decision` item"; review 8 of 518 showed the system's own host)
- Q: What is reported after the delete? → A: the items still there that the user did not decline: "N items were not deleted" with their names (at most 20, then "and N more") and the system's reason when it gave one. Items the user declined (No to "delete permanently?") or left by Cancel are not reported. (autonomous run: item Expected)
- Q: What counts as "the user cancelled"? → A: the user pressed Cancel in the confirmation, in the system's progress window or in the system's error box; then no error is shown for the items left. An item that failed (access denied, in use and skipped, still present after the system said done) is reported, also in a delete the user cancelled later. (autonomous run: item Expected)
- Q: Which targets does the one length function know? → A: a classic Windows path (fewer than 260 units), an extended Windows path (fewer than 32,767 units with its `\\?\` prefix), a shell item (the measured limit of measurement 10, kept a little below it) and one file system name (at most 255 units); everything counted in UTF-16 units of the UTF-8 (WTF-8) text. (autonomous run: item Expected)
- Q: Masks mode (a file matching the Recycle Bin masks that the system will not recycle)? → A: the delete's own error box (Retry / Skip / Skip all / Cancel) says "The path is too long for the Recycle Bin; the file was not deleted." - nothing is deleted permanently. The masks mode's own permanent deletes (files not matching the masks, folders) stay as they are. (autonomous run: conservative)
- Q: Find window with Shift (permanent delete)? → A: the system deletes as before (with its own question); the program reports afterwards what was not deleted. (autonomous run: item Expected - both panel and Find window report)
- Q: Does the feature change deletes the system performs on its own - the panel's context menu Delete (the shell's menu), a drop onto the Recycle Bin, a plug-in's own delete? → A: no; those are the system's (or the plug-in's) commands and behave as in Explorer; this feature covers the program's own Delete of the panel, the Find window and the masks mode. (autonomous run: conservative)
- Q: Is the delete traced for diagnosis? → A: yes, one trace line per delete with the counts of recycled / set aside / failed / cancelled items (as feature 062 traces the recycle decision). (autonomous run: conservative)
- Q: Should the panel keep the selection after the delete? → A: as before (the selection is kept; deleted items disappear on refresh). (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Delete to the Recycle Bin never destroys an item silently (Priority: P1)

The user selects items in a panel (or in the Find window) and presses Delete with "Use Recycle Bin"
on. Some items are too deep for the Recycle Bin.

**Why this priority**: today such items are destroyed - silently in the masks mode; after one "Yes"
even items that could have been recycled are destroyed (measurement 7). This is data loss.

**Independent Test**: a fixture with a short file, a 320-unit file and a folder holding a 320-unit
file; Delete; the program asks "cannot be moved to the Recycle Bin ... delete permanently?"; No ->
the short file is in the Recycle Bin, the long items are still on the disk, nothing was destroyed.

**Acceptance Scenarios**:

1. **Given** items of which some are over the system's Recycle Bin limit, **When** the user deletes them to the Recycle Bin and answers No to "delete permanently?", **Then** every item the system can recycle is in the Recycle Bin and every other item is unchanged on the disk.
2. **Given** the same, **When** the user answers Yes, **Then** the long items are deleted permanently and the others are in the Recycle Bin.
3. **Given** a short item after a long item in the selection, **When** deleted to the Recycle Bin, **Then** the short item is in the Recycle Bin (never deleted permanently because of the long one).
4. **Given** the masks mode and a matching file too long for the Recycle Bin, **When** deleted, **Then** the error box says it was not deleted because the path is too long for the Recycle Bin; the file is unchanged.

---

### User Story 2 - Lengths counted as Windows counts them (Priority: P1)

A folder name of 130 Cyrillic or 87 Chinese letters (fewer than 260 characters) is accepted by
Windows; the program must accept it as well.

**Why this priority**: the default way of deleting refuses such folders today.

**Independent Test**: delete to the Recycle Bin a file in a folder of 140 characters / 270 bytes ->
the file is in the Recycle Bin; saltests check the length function at its boundaries.

**Acceptance Scenarios**:

1. **Given** a folder whose path has fewer than 260 characters but more than 259 UTF-8 bytes, **When** its file is deleted to the Recycle Bin, **Then** the file is in the Recycle Bin.
2. **Given** the masks mode and such a file matching the masks, **When** deleted, **Then** it is in the Recycle Bin.

---

### User Story 3 - The user learns what was not deleted (Priority: P2)

After a delete from the panel or the Find window, items that are still there are named.

**Why this priority**: the user believes the files are gone (Sandbox: 115 and 320 items left
without any message).

**Independent Test**: a locked file (open by another program) and a free file; delete; Cancel in the
system's "file in use" box -> no message; Skip / failure -> "1 item was not deleted: <name>".

**Acceptance Scenarios**:

1. **Given** an item the system could not delete, **When** the delete ends, **Then** a message names it (count and names, at most 20 names).
2. **Given** the user cancelled the confirmation or the system's progress, **When** the delete ends, **Then** no error message appears.
3. **Given** the Find window, **When** items are deleted (Recycle Bin or permanent), **Then** the same report appears and the deleted items leave the list.

### Edge Cases

- A path longer than the system accepts at all (32,700+ units): reported as not deleted (too long), nothing else of the selection is affected.
- A folder whose name ends with a space or a dot: refused as before (the system would delete another item).
- The first Recycle Bin delete of the process with a 260-290-unit item: the system declines it, the program asks before a permanent delete (a known limit of the system, recorded).
- All items over the limit: only the "delete permanently?" question appears (no empty Recycle Bin step message).
- Cancel during the "delete permanently?" step: nothing permanently deleted after the Cancel; no error.
- The panel's context menu Delete, a drop onto the Recycle Bin, plug-in deletes: unchanged (the system's or the plug-in's own commands).
- Removable drives, network drives (no Recycle Bin): unchanged - they delete permanently with the program's own question as before.
- An item that the system reports as done but is still present: reported as not deleted.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: One function decides whether a path or name fits a target, counting UTF-16 units of the program's UTF-8 (WTF-8) text, with targets: classic Windows path, extended Windows path, shell item, file system name. Tested by saltests at each boundary.
- **FR-002**: The panel's Delete to the Recycle Bin no longer refuses by UTF-8 bytes; every item whose path fits the shell item limit is handed to the system; items over it are reported as not deleted (too long), never cut.
- **FR-003**: The program's Recycle Bin delete (panel, Find window, masks mode) never lets the system delete an item permanently: an item the system would not recycle stops the delete before it, is set aside, and the remaining items continue.
- **FR-004**: Items set aside by FR-003 in the panel and the Find window are named in one question "cannot be moved to the Recycle Bin ... Do you want to delete them permanently?"; Yes deletes them permanently, No leaves them.
- **FR-005**: The panel and the Find window ask "move to the Recycle Bin?" exactly when Windows' setting asks for a delete confirmation.
- **FR-006**: After a delete (Recycle Bin or permanent) the panel and the Find window name the items that are still there and were not declined by the user (count, up to 20 names, the system's reason when known); a cancelled delete shows no error.
- **FR-007**: In the masks mode a matching file that the system will not recycle is not deleted and the error box says why (path too long for the Recycle Bin); a path is measured in UTF-16 units, not bytes.
- **FR-008**: The folder-removal recycle branch (not reachable at HEAD) never falls back to a permanent delete by length.
- **FR-009**: The standing rule "lengths are counted as Windows counts them" is added to `CLAUDE.md`.
- **FR-010**: New texts are translated for every enabled language (the two-stage refresh).

### Key Entities

- **Delete item**: one selected path with its state after the delete - pending, recycled / deleted (done), cannot be recycled (set aside), too long for the system (never handed to it), declined by the user, failed (reason), not reached (cancelled). See data-model.md.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the probe, no item of a Recycle Bin delete is deleted permanently without the user's Yes (0 of every fixture item; before: the folder holding a deep file and the short file after it are destroyed).
- **SC-002**: A file in a folder of fewer than 260 characters but more than 259 bytes goes to the Recycle Bin (before: refused).
- **SC-003**: Every item left after a delete is named in a message unless the user cancelled (before: no message).
- **SC-004**: saltests cover the length function at 259/260, 255/256, 32,766/32,767 units and 4-byte characters.

## Assumptions

- Assumption (autonomous run): Windows' setting "Display delete confirmation dialog" is read from the system (the same setting the system's own confirmation followed).
- Assumption (autonomous run, review 8): the system's surrogate (`dllhost.exe`) is part of every supported Windows (the AppID of `CLSID_FileOperation` with an empty `DllSurrogate`, the same registration the elevated copy uses); where it cannot start, the program's own process is used and the limit is 259 units.
- Assumption (autonomous run): Other byte-counting places move to the function in `fixed-path-buffers-in-the-core-replaced-by-a-path-type` and `259-byte-limits-kept` (the item's Approach).

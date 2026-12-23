# Feature Specification: Names ending with a dot or a space act on exactly the chosen item

**Feature Branch**: `542-exact-names-shell-delete`
**Created**: 2026-12-23
**Status**: Draft
**Input**: User description: "Backlog item drag-and-drop-and-the-shell-context-menu-act-on-twin-when (backlog/items/drag-and-drop-and-the-shell-context-menu-act-on-twin-when/desc.md) - implement exactly what it describes." From backlog item drag-and-drop-and-the-shell-context-menu-act-on-twin-when.

## Background (measured at 89de79c0c, Windows 11 build 26300)

Windows allows names it cannot open in the ordinary way: a name ending with a dot or a space (`twin.`, `gap `), a bare
device name (`CON`, `aux`). They come from other systems, archives and programs that write exact paths. Ordinary
programs and Explorer read `twin.` as `twin` - another item when both exist. In this specification such a name is an
**altered name**, also when it is a folder on the way to the item.

- **A**: the shell turns `twin.` into `twin`, `gap ` into `gap`, `dir.\in.txt` into `dir\in.txt`. A drop of a plain list
  of names moved the wrong file. The same list with exact paths: Explorer takes nothing, and nothing is lost.
  The panel refuses the drag of `twin.` without a word; the shell context menu and Properties take `twin`.
- **B**: a folder holding a lone `dot.` cannot go to the Recycle Bin (the shell says "Item not found"); folders holding
  `twin.` beside `twin`, or `CON`, can. Items the Recycle Bin refuses are handed to the same shell again after the user
  agreed to a permanent delete, and stay: "These items were not deleted".
- **C**: Copy, Move of a single file and the permanent delete refuse a file `dot.` or `space ` with error 123, although
  the program has opened files by their exact path since feature 004.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for this batch set the same limits, so the run keeps them

### Session 2026-12-23

- Q: Drag of an altered name: refuse, or offer the exact path? → A: the exact path, as Ctrl+C does since 523; the program's own panels take it, Explorer takes nothing (autonomous run: item, "either goes as an exact path ... or the action is refused")
- Q: Shell context menu and Properties of an altered name? → A: refused with a message that names the item; the shell has no exact form of it (autonomous run: item, "the action is refused with a clear message")
- Q: Does the refusal cover opening such a file (Enter) and the external viewer or editor? → A: yes for every action that hands the name to the shell or to another program, because it would open the other item (autonomous run: item, "never on the other item"; findings of severity 5 or less are fixed in the feature)
- Q: Which deletes go to the program's own delete? → A: the items the user agreed to delete permanently after the Recycle Bin refused them, in the panel and in the Find window; Shift+Delete in the Find window only when the shell cannot handle one of the items. Otherwise the shell deletes there as today, because it can ask for administrator rights (autonomous run: item + conservative)
- Q: Is a folder with altered names inside always set aside? → A: no; the Recycle Bin is tried first without the shell's error window, and the folder is set aside only when it is refused, because most such folders can be recycled (autonomous run: conservative, nothing is deleted permanently that can be recycled)
- Q: Selected items that themselves have an altered name, deleted to the Recycle Bin? → A: in the panel refused with the message of feature 518 as today; it advises Shift+Delete, which now works. In the Find window, and for a device name (`CON`), such an item is set aside and offered with the others: the list can hold it beside its own folder (autonomous run: conservative)
- Q: May Copy, Move or Rename give a new name ending with a dot or a space? → A: no, a new name is refused as today; only a name kept from the source is written (autonomous run: item, "under its own name"; conservative)
- Q: A drive that itself drops the dot or space (some file systems)? → A: before a file with such a name is read, replaced or deleted, the program checks that the drive returns exactly that name; if not, the file is refused as today (autonomous run: conservative, never another item)
- Q: After the user agreed to delete a list of items permanently, does the program ask again? → A: only what its own permanent delete asks anyway (hidden and system files and folders, by the user's settings); the "folder is not empty" question is left out, because the user has just agreed to it (autonomous run: conservative)
- Q: How does the permanent delete show itself? → A: in the program's own progress window; in the panel as every permanent delete there, in the Find window it is waited for, so that the list then shows only what is still there (autonomous run: item, existing behaviour)
- Q: Folders of very many files: must the check for altered names finish before the delete starts? → A: it is limited; a folder too large to be checked goes to the Recycle Bin as today (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The shell never gets the other item (Priority: P1)

A folder holds `twin.` and `twin`. The user drags `twin.`, opens its context menu or its properties.

**Why this priority**: a move acts on a file the user did not choose.

**Independent Test**: a folder with both files; each action is run on `twin.`, `gap ` and an item inside `dir.`.

**Acceptance Scenarios**:

1. **Given** `twin.` and `twin`, **When** `twin.` is dragged to another panel or folder of the program, **Then** `twin.` is copied or moved and `twin` is untouched.
2. **Given** the same, **When** `twin.` is dropped on a program that cannot take the exact path, **Then** nothing is copied, moved or lost.
3. **Given** the same, **When** the context menu, Properties, or Enter is used on `twin.`, **Then** a message names the item and says why, and nothing happens to `twin`.
4. **Given** an item inside `dir.`, **When** it is dragged or cut from the panel or the Find window, **Then** the same rules hold.
5. **Given** a selection of ordinary names only, **When** any of these actions is used, **Then** it works as before.

### User Story 2 - A delete the user agreed to happens (Priority: P1)

The user deletes a folder the Recycle Bin refuses and answers Yes to "Do you want to delete them permanently?".

**Independent Test**: folders with a very deep path, with 255-character names, and with `dot.` inside.

**Acceptance Scenarios**:

1. **Given** a folder the Recycle Bin refuses because of its depth or long names, **When** the user answers Yes, **Then** the folder is gone.
2. **Given** a folder holding a lone `dot.`, **When** it is deleted to the Recycle Bin, **Then** the program's question names it, without a shell window, and Yes deletes it.
3. **Given** the same, **When** the user answers No, **Then** nothing in the folder changes.
4. **Given** a folder holding `twin.` beside `twin`, **When** it is deleted, **Then** it goes to the Recycle Bin whole.
5. **Given** a junction or symbolic link inside the folder, **When** the folder is deleted permanently, **Then** the link is removed and what it points to stays.

### User Story 3 - Copy, Move and the permanent delete work with these files (Priority: P2)

**Independent Test**: a folder with `dot.` and `space ` is copied, moved and deleted, also with `dot` and `space` beside them.

**Acceptance Scenarios**:

1. **Given** `dot.` and `dot` with different contents, **When** both are copied, **Then** the target holds both, each with its own contents.
2. **Given** the target already holds `dot`, **When** `dot.` is copied there, **Then** there is no question about `dot` and `dot` is unchanged.
3. **Given** the same files, **When** `dot.` is moved or permanently deleted, **Then** only `dot.` is.
4. **Given** a copy to a typed new name ending with a dot, **When** it runs, **Then** no name ending with a dot is written, as before (the program drops the ending or refuses the name).

### Edge Cases

- A selection mixing ordinary and altered names is judged as a whole for the menu; in a drag each item has its own form.
- A target drive that drops the trailing dot: the file is refused, an existing `dot` there is never replaced or deleted.
- A locked, protected or read-only file inside a folder being permanently deleted: the program's own questions apply.
- A hidden or system folder inside, answered No: it stays, with the folders above it, without an error.
- Cancel in the permanent delete: what was not reached stays; the Find window lists only what still exists.
- Paths of more than 260 characters and network paths take part in all of this.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The system MUST never hand an altered name to the shell or another program in a form that names another item (the text of a User Menu command, which the user composes, is outside - see *Assumptions*). This covers an external archiver and a plug-in that uploads files, and a shell or a typed command that would start in another folder than the panel's. Commands a plug-in runs in its own window (Delete in PictView, Discard in the Git Client) are outside: found by review 3, items of their own.
- **FR-002**: A drag from a panel (also its tree view) or the Find window with an altered name MUST carry the exact path of each such item and the ordinary path of the others.
- **FR-003**: Copy and Cut in the Find window MUST follow the rule of FR-002, as the panel does since feature 523.
- **FR-004**: The shell context menu, its commands, Properties and Permissions MUST be refused for a selection with an altered name, with a message that names an item concerned and says which commands can be used.
- **FR-005**: Opening an altered name through its association, or in an external viewer or editor, MUST be refused with the same message.
- **FR-006**: Items the user agreed to delete permanently after the Recycle Bin refused them MUST be deleted by the program's own delete, in the panel and in the Find window.
- **FR-007**: A folder the shell cannot recycle because of a name inside it MUST be set aside and offered like the others, without the shell's own error window.
- **FR-008**: Nothing MUST be deleted permanently without the user's Yes; a folder the Recycle Bin can take MUST still go there.
- **FR-009**: The program's own delete MUST never follow a link out of the chosen folder: no link found while the folders are read, and no folder replaced by a link by the time the reading and its questions are over. (A folder replaced later, while the delete already runs, is an older gap of every permanent delete of the program: Inbox.)
- **FR-010**: Shift+Delete in the Find window MUST delete items the shell cannot handle, after the program's question.
- **FR-011**: Copy, Move and the permanent delete MUST process a file whose name ends with a dot or a space under its own name, including its attributes, times, streams and permissions.
- **FR-012**: These operations MUST refuse such a file when the drive does not return exactly that name.
- **FR-013**: A new name ending with a dot or a space MUST never be written, as before (the program drops the ending or refuses the name).
- **FR-014**: Actions on ordinary names MUST behave as before.
- **FR-015**: The regression suite MUST expect these cases to pass; its records of known failures for them are removed.

### Key Entities

- **Altered name**: a path component Windows reads as another name or as a device.
- **Set-aside item**: an item the Recycle Bin refused, offered for a permanent delete.

## Success Criteria *(mandatory)*

- **SC-001**: In every tested pair (`twin.`/`twin`, `gap `/`gap`, `dir.\x`/`dir\x`) no action on the first changes, moves or opens the second.
- **SC-002**: 100 % of the items the user agreed to delete permanently are gone after the delete in the regression suite's Unicode and long-path groups.
- **SC-003**: The suite's copy, move and delete groups have no failure and no known failure of this item.
- **SC-004**: Every refusal is a message of the program that names the item; none is silent.

## Assumptions

- Assumption (autonomous run): Explorer not accepting an exact path is a limit of Windows; the drag is then without effect, not without a word from the program.
- Assumption (autonomous run): the *Convert* command and *Change Attributes* are not named by the item and keep their behaviour.
- Assumption (autonomous run): a real mouse drag cannot be driven on the hidden desktop; the data the drag carries is checked instead and the drag itself is owed to a person.
- Assumption (autonomous run): the User Menu and the command line pass text the user composes (it may add `\\?\` itself); the program does not judge it, and the User Menu keeps its behaviour. The folder a typed command or the Command Shell starts in is chosen by the program: one Windows would read as another folder is refused (review 2).

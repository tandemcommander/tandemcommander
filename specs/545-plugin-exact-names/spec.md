# Feature Specification: Plug-ins act on exactly the chosen item when a name ends with a dot or a space

**Feature Branch**: `545-plugin-exact-names`
**Created**: 2026-12-23
**Status**: Draft
**Input**: User description: "Backlog item plug-ins-delete-or-copy-another-file-when-a-name-ends-with (backlog/items/plug-ins-delete-or-copy-another-file-when-a-name-ends-with/desc.md) - implement exactly what it describes." From backlog item plug-ins-delete-or-copy-another-file-when-a-name-ends-with.

## Background (measured at 7b407a170, Windows 11 build 26300, Git 2.51.1)

Windows reads a name ending with a dot or a space (`twin.`, `gap `) and a bare device name (`CON`) as another name: `twin.` becomes `twin`.
As in feature 542 such a name is an **altered name**, also when it is a folder on the way to the item. Feature 542 made the program itself act
on exactly the chosen item. Its plug-ins still have places that do not:

- **PictView**: with `dir.\photo.png` open, Delete removes `dir\photo.png` and Copy To copies it. The shell reports success.
- **Git Client**: Discard Changes of the untracked `twin.` removes `twin`. Git itself is not safe either: its clean-up of untracked files,
  which "stash with untracked files" runs too, removes `twin` when told `twin.`; staging `twin.` is refused, but with one Git setting switched
  off it stores the content of `twin`. Git started for a repository in the folder `rep.` works in `rep`.
- **The other plug-ins**: every place that gives a path to Windows or to another program has to be judged; none was.

## Clarifications

### Maintainer decisions

- The findings on PictView and on the Git Client are one item (2026-12-23) - binding
- All shipped plug-ins are gone through and the build check is added in this item (2026-12-23) - binding
- Every further place found on the way where a path or name leads to another file is fixed in this item at once, whatever its severity, and not put into the Inbox (instead of stop-rules rule 11) - the maintainer does not want these mistakes to come back one by one (2026-12-23) - binding
- Other defects met in the code this item goes through are fixed in it too, whatever their severity; the Inbox is only for what lies outside that code or needs the maintainer's decision (2026-12-23) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for the batch (CLAUDE.local.md) set the same limits, so the run keeps them

### Session 2026-12-23

- Q: Delete of an item the Recycle Bin cannot take because of its altered name: refuse, or delete it permanently after a question? → A: ask, with No as the default, and delete exactly that item on Yes; Shift+Delete asks too, because the shell's own question is not available for such a name (autonomous run: item, "removes exactly the chosen file, or refuses it"; the rule of feature 542)
- Q: Git commands that sweep the whole work tree (stash with untracked files, stage all) while it holds an untracked altered name? → A: refused as a whole before anything runs, the message names one such item; Git would remove or store its neighbour (autonomous run: conservative, loses no data)
- Q: A repository whose folder, or a folder above it, is an altered name? → A: refused with a message; Git has no exact form for its working folder and would run in the neighbour (autonomous run: item, "or refuses it with a message"; conservative)
- Q: An external program (editor, viewer, Regedit, archiver helper) that would get an altered name? → A: it gets the exact form only where that program is known to take it, otherwise it is not started and a message says why (autonomous run: rule of feature 542, "its exact form or refused, never the plain path")
- Q: Which places may stay plain in the build check? → A: only what cannot hold an altered name chosen by the user, or where Windows' own reading of a typed text is wanted; each carries a mark with the reason (autonomous run: item, "a marked exception where the plain path is right")

## User Scenarios & Testing *(mandatory)*

### User Story 1 - PictView deletes and copies the shown picture (Priority: P1)

The user views a picture whose name, or whose folder's name, is an altered name, with its neighbour beside it, and deletes or copies it.

**Why this priority**: a picture the user never chose is lost, for good with Shift.

**Independent Test**: `dir.\photo.png` beside `dir\photo.png` with different content; Delete and Copy To are used in the window.

**Acceptance Scenarios**:

1. **Given** the pair, **When** Delete or Shift+Delete is used, **Then** `dir\photo.png` stays, and `dir.\photo.png` is deleted only after the user agreed to a permanent delete.
2. **Given** the pair, **When** the picture is copied, **Then** the copy has the content of the shown picture.
3. **Given** an ordinary picture, **When** it is deleted or copied, **Then** everything works as before, the Recycle Bin included.

### User Story 2 - The Git Client never touches the neighbour (Priority: P1)

A work tree holds the untracked files `twin.` and `twin`, or `dir.\x` and `dir\x`.

**Why this priority**: uncommitted work is lost and no Git command brings it back.

**Independent Test**: a repository with the pair and an ordinary file; Discard, stage, stash with untracked files, view, edit and copy path.

**Acceptance Scenarios**:

1. **Given** the pair, **When** `twin.` is discarded, **Then** `twin` stays, and `twin.` is deleted only after the user agreed to a permanent delete.
2. **Given** a selection of `twin.` and an ordinary file, **When** it is discarded, **Then** the ordinary file goes to the Recycle Bin and only `twin.` is asked about.
3. **Given** the pair, **When** a command would make Git remove or store `twin` in place of `twin.`, **Then** the command is refused with a message that names the file.
4. **Given** a repository in the folder `rep.`, **When** it is opened, **Then** it is refused with a message; the client never shows or changes the one in `rep`.
5. **Given** only ordinary names, **When** any command is used, **Then** it works as before.

### User Story 3 - The other shipped plug-ins (Priority: P2)

Any shipped plug-in is used on an item with an altered name or in a folder with one: viewers, archivers, renaming, comparing, checksums, transfers.

**Why this priority**: the same mistake, reachable from other commands; its harm differs from place to place.

**Independent Test**: every place of the list whose judgement was "wrong" has a test or a probe row with the pair and an ordinary control.

**Acceptance Scenarios**:

1. **Given** the pair, **When** a plug-in reads, writes, deletes or opens the first, **Then** it works with exactly that item or refuses with a message.
2. **Given** an external program is started for such an item, **When** no form of the name is safe for it, **Then** it is not started and the user is told why.

### User Story 4 - The mistake cannot come back (Priority: P2)

A developer adds a call that gives a plain path to Windows or the shell.

**Why this priority**: the maintainer does not want these mistakes to come back one by one.

**Independent Test**: one such call is added to a shipped plug-in; the build must fail and name the line.

**Acceptance Scenarios**:

1. **Given** a new call with a plain path, **When** the program is built, **Then** the build fails and names the place and the ways to put it right.
2. **Given** a place where the plain path is right, **When** it carries a mark with a reason, **Then** the build passes and the place can be listed.
3. **Given** a mark without a reason or one that guards nothing, **When** the program is built, **Then** the build fails.

### Edge Cases

- `twin.` exists and `twin` does not: nothing may be created, and no "not found" may be reported as a success.
- The altered name is only in a parent folder; the path is longer than 260 characters; the path is on a network share.
- A read-only file, a file in use, a folder, or a link among the discarded items; a link is removed, never what it leads to.
- A folder or name the user types into a plug-in's own dialog: Windows' reading of a typed text (`..`, a relative path) stays as it is.
- Files the program makes itself in its temporary folder, system folders, drive roots and resources have no altered names.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: PictView's Delete MUST delete exactly the shown picture or nothing; an altered name MUST be deleted only after a question that says the delete is permanent.
- **FR-002**: PictView's Copy To MUST copy exactly the shown picture to exactly the chosen place, asking before it replaces a file, or refuse with a message.
- **FR-003**: The Git Client's Discard MUST remove exactly the chosen items; those the Recycle Bin cannot take because of their name MUST be named in the question about a permanent delete, the others MUST go to the Recycle Bin as before.
- **FR-004**: The Git Client MUST refuse, with a message that names an item concerned, a command that would make Git read, store or remove another file than the listed one; this covers stash with untracked files and stage all when an untracked altered name lies anywhere in the work tree.
- **FR-005**: The Git Client MUST refuse with a message to open, create or clone a repository in a folder with an altered name in its path.
- **FR-006**: Every place where a shipped plug-in, its helper programs or the code it shares gives a path to Windows or to another program MUST be listed once with its judgement: exact, plain and right (why), or wrong and corrected.
- **FR-007**: Every place judged wrong MUST act on exactly the chosen item or refuse with a message, whatever its severity.
- **FR-008**: The build MUST fail for a new place of a shipped plug-in that gives a plain path to Windows, the shell or another program, unless it carries a mark with a reason.
- **FR-009**: The marked exceptions MUST be listable, and the check MUST prove itself with its own examples, also ones that must fail.
- **FR-010**: Actions on ordinary names MUST behave as before.
- **FR-011**: Other defects found in the code this feature goes through MUST be corrected in it; what lies outside that code or needs the maintainer's decision is recorded.

### Key Entities

- **Altered name**: a path component Windows reads as another name or as a device.
- **Exact path**: the form of a path Windows takes as it is written.
- **Place**: one line of a plug-in that gives a path to Windows or to another program, with its judgement.

## Success Criteria *(mandatory)*

- **SC-001**: In every tested pair (`twin.`/`twin`, `gap `/`gap`, `dir.\x`/`dir\x`) no action of a shipped plug-in on the first changes, removes, stores or opens the second.
- **SC-002**: 100 % of the places of the shipped plug-ins are in the list with a judgement, and none is left as wrong.
- **SC-003**: An added call with a plain path fails the build in every shipped plug-in tried.
- **SC-004**: Every refusal is a message that names the item; none is silent and none is reported as a success.
- **SC-005**: The controls with ordinary names give the same result before and after.

## Assumptions

- Assumption (autonomous run): the plug-ins that are switched off are not corrected; what is seen there is only noted (stop-rules rule 11).
- Assumption (autonomous run): the plug-in interface does not change; a plug-in shows its own message, because the program offers none to plug-ins.
- Assumption (autonomous run): the services of the program that plug-ins call are part of the program, judged by feature 542; the way a plug-in gives them a path is looked at.
- Assumption (autonomous run): a new name ending with a dot or a space is not written where it was refused before (rule of feature 542).

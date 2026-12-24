# Feature Specification: No Help buttons and commands without a manual

**Feature Branch**: `548-remove-help-buttons`
**Created**: 2026-12-24
**Status**: Draft
**Input**: User description: "Backlog item help-buttons-lead-nowhere-because-no-manual-is-shipped (backlog/items/help-buttons-lead-nowhere-because-no-manual-is-shipped/desc.md) - implement exactly what it describes." From backlog item help-buttons-lead-nowhere-because-no-manual-is-shipped.

## Background (measured at 13c1d0fb1, `probe/help548_probe.ps1`, `probe/result_before.txt`)

- Every *Help* button of the core dialogs and plug-in configurations the probe opened (30 windows) ends in the box
  *Help Error - Unable to find help file.*
- The commands behind the former Help menu (contents, index, search, keyboard) end in the same box. F1 in a panel does nothing.
- The list of buttons offered for the tool bars holds no Help button since feature 019; a tool bar **stored** with them (an older
  configuration, an import from Altap or Open Salamander) still shows both and saves them again.
- Every *Help* push button is a control of a dialog or of a property sheet; about 107 dialogs have one.

## Clarifications

### Maintainer decisions

- Buttons and other places that lead to the manual are not shown any more, in the whole program with its plug-ins; the agents go through all the code to find them - the program has no manual, so they are useless and do not work (2026-12-23) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the same as every item planned with this batch (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - the same as every item planned with this batch (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for this batch set the same limits, so the run keeps them

### Session 2026-12-24

- Q: What does an older or foreign plug-in get when it asks the program for its help? → A: its help file opens when it is installed in the help folder; otherwise nothing happens and the plug-in is told "not shown" - never an error box (autonomous run: item, "keeps loading and working"; conservative)
- Q: And when it asks for the program's own help? → A: the same without a file: there is no manual, nothing happens (autonomous run: item)
- Q: Does a message box of an older plug-in that asks for a Help button keep it? → A: yes, the plug-in may answer it itself; the program and its own plug-ins do not ask for one any more (autonomous run: conservative)
- Q: Are the plug-ins that are switched off in the build cleaned too? → A: yes, "in the whole program with its plug-ins" (the maintainer's decision, item Decisions)
- Q: What happens to a stored tool bar with the two Help buttons? → A: they are left out when it is loaded, the others stay (autonomous run: item)
- Q: May F1 and Shift+F1 be given to plug-in commands now? → A: no, they stay reserved as today (autonomous run: conservative)
- Q: How are the remaining buttons placed? → A: a centred row is centred again with its spacing kept; a row aligned to the right edge moves to that edge, buttons set apart at the left stay; in a column the buttons keep their groups (autonomous run: item, "placed evenly again, with no gap")
- Q: What about the texts that send the user to the help? → A: the sentence is dropped, the rest of the text stays (autonomous run: item)
- Q: Are the sources of the never shipped manual (`help/`) deleted? → A: no, only what the product shows changes (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Dialogs without a dead button (Priority: P1)

The user opens Rename, Copy, Change Directory or any other dialog of the program. It holds only buttons that do something, evenly
placed.

**Why this priority**: this is what the maintainer reported; it touches every user every day.

**Independent Test**: open the dialogs, look for a Help button, compare the content with the version before.

**Acceptance Scenarios**:

1. **Given** any dialog of the program in any shipped language and theme, **When** it opens, **Then** it has no Help button and its
   other controls are the same as before.
2. **Given** a dialog whose row of buttons lost its Help button, **When** it opens, **Then** the remaining buttons keep their spacing
   and alignment, without a gap or an overlap, also after the dialog is resized.
3. **Given** any of them, **When** the user uses Tab, Enter, Esc or access keys, **Then** they work as before.
4. **Given** the Configuration window, **When** it opens, **Then** OK and Cancel stand at the right edge.

---

### User Story 2 - Plug-in windows without a dead button (Priority: P1)

The same in the dialogs, configurations, menus and links of every plug-in.

**Independent Test**: open every plug-in's configuration and the plug-ins' dialogs.

**Acceptance Scenarios**:

1. **Given** the configuration of any shipped plug-in, **When** it opens, **Then** there is no Help button.
2. **Given** a plug-in window with a Help menu, **When** it opens, **Then** the menu holds only entries that work (*About*).

---

### User Story 3 - No key or command ends in an error (Priority: P1)

F1, Shift+F1 and stored tool bar buttons no longer lead to an error box.

**Acceptance Scenarios**:

1. **Given** any window of the program or a shipped plug-in, **When** the user presses F1 or Shift+F1, **Then** no error box appears.
2. **Given** a stored tool bar with the former Help buttons, **When** the program starts, **Then** they are missing and the rest of
   the bar is unchanged.

---

### User Story 4 - Older plug-ins keep working (Priority: P2)

A plug-in built for an earlier version calls the help services. It loads, its call returns, its own help opens when it is there.

**Acceptance Scenarios**:

1. **Given** an older plug-in without its help file, **When** it asks for help, **Then** the call returns "not shown" without a box.
2. **Given** an older plug-in with its help file in the help folder, **When** it asks for help, **Then** the help opens as before.

---

### User Story 5 - They do not come back (Priority: P2)

A developer adds a Help button or a call that opens the manual. The build refuses it and names the place.

**Acceptance Scenarios**:

1. **Given** a new Help button, sheet flag or help call in the core or any plug-in, **When** the build runs, **Then** it fails and
   names file and line.

### Edge Cases

- A dialog whose code moves its Help button while it is resized, or takes its distances from it.
- A dialog whose Help button starts a group of controls, stands alone in its row, or is the last of a column.
- A window that had help on F1 only: the key is consumed as before and does not reach the window behind it.
- A menu or a small popup menu that held a help entry as its last item: no separator is left at the end.
- A language whose dialogs have another width: the row follows that dialog.
- A label that only looks alike (*mask hints*, *About*, *Git Documentation*, the help of the console program zip2sfx) stays.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The feature's folder MUST list once every place of the core and all plug-ins that opens, or offers to open, the manual,
  with what became of it.
- **FR-002**: No dialog, message box or property sheet of the program and of its plug-ins may show a Help button for the manual.
- **FR-003**: No menu, popup menu, tool bar or link of the program and of its plug-ins may offer the manual; tool bars stored with
  the former buttons MUST load without them.
- **FR-004**: F1, Shift+F1 and the former help commands MUST NOT end in an error box in any window.
- **FR-005**: The remaining buttons MUST keep their order, sizes, spacing and alignment; no gap, overlap or clipped button in any
  shipped language, scaling or theme, also after resizing.
- **FR-006**: Tab order, default button, Esc and access keys of the dialogs MUST stay.
- **FR-007**: *About*, the check for a new version and help shown from the program's own texts MUST stay.
- **FR-008**: The plug-in interface MUST stay unchanged for existing plug-ins; a help request without a help file returns "not shown"
  without a box, one with an installed help file opens it.
- **FR-009**: A text that sends the user to the help MUST no longer do so.
- **FR-010**: Every build MUST run a check that refuses a new Help button, sheet flag, or call that opens the manual, anywhere in the
  core and the plug-ins; exceptions need a written reason.
- **FR-011**: All dialogs of the core and of every shipped plug-in, in every shipped language, MUST be compared before and after:
  the only control missing is the Help button, texts and all other controls are the same.

## Success Criteria *(mandatory)*

- **SC-001**: 0 Help buttons in all dialogs of the core and the plug-ins, in all shipped languages (before: about 107 dialogs per
  language and the sheets).
- **SC-002**: 0 error boxes for all F1 presses and help commands tried (before: every one).
- **SC-003**: The comparison of all dialogs in all shipped languages reports no difference other than the Help button and the moved
  buttons of its row.
- **SC-004**: The build check fails for every kind of place in the list when it is put back (one test each).

## Assumptions

- Assumption (autonomous run): the numbers a dialog passes to find its help topic stay in the sources; they show nothing.
- Assumption (autonomous run): the labels of the remaining standard buttons of plug-in property sheets (language of Windows) are the
  item `plug-in-property-sheets-show-cancel-and-help-in-the-system`, not this one.
- Assumption (autonomous run): the scaling of a real monitor other than the maintainer's is owed to a person.

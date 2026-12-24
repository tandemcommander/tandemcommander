# Feature Specification: Change Directory shows "Send path directly to plugin" only where it works

**Feature Branch**: `547-chdir-hide-plugin-option`
**Created**: 2026-12-24
**Status**: Draft
**Input**: User description: "Backlog item change-directory-hides-the-plug-in-option-where-it-does (backlog/items/change-directory-hides-the-plug-in-option-where-it-does/desc.md) - implement exactly what it describes." From backlog item change-directory-hides-the-plug-in-option-where-it-does.

## Background (measured at 0523049f5, `probe/chdir547_probe.ps1`)

- On a disk and in an archive the check box *Send path directly to plugin* is visible and always disabled; its row sits between
  the path field and the buttons.
- In a panel with a plug-in's file system (Registry Editor, Folders) it is visible and enabled in all nine shipped languages and
  both themes, its text fits, and it works: `C:\Windows` typed in a registry key that has a subkey of that name opens the subkey
  with the box ticked and the disk folder with it clear. So there is no defect in the plug-in's panel.

## Clarifications

### Maintainer decisions

- The check box is hidden where it does nothing and appears only for a plug-in's file system, instead of being disabled - the maintainer always saw it disabled (2026-12-23) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the same as every item planned with this batch (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - the same as every item planned with this batch (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for this batch set the same limits, so the run keeps them

### Session 2026-12-24

- Q: How far do the buttons move up when the row is gone? → A: they keep the distance they had from the row above them, now the path field; that distance is the dialog's own (autonomous run: item, "its row leaves no empty gap")
- Q: Which panel decides when the command is given for the panel that is not active? → A: the active one, as today: a path is sent to the plug-in of the active panel (autonomous run: conservative)
- Q: What happens to a tick when the dialog comes back in a panel that is no longer a plug-in's? → A: the option is hidden and the tick is dropped (autonomous run: conservative, nothing acts unseen)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - No dead option on a disk or in an archive (Priority: P1)

The user presses Shift+F7 in a panel with a disk folder or an archive. The dialog holds the path field and the buttons, nothing
that cannot be used.

**Why this priority**: this is what the maintainer reported; most users never open a plug-in's file system.

**Independent Test**: open the dialog on a disk and in an archive and compare its layout with the one in a plug-in's panel.

**Acceptance Scenarios**:

1. **Given** a panel on a disk, **When** Change Directory opens, **Then** the check box is not shown and the buttons follow the
   path field at the distance they otherwise have from the check box.
2. **Given** a panel in an archive, **When** Change Directory opens, **Then** it looks the same as on a disk.
3. **Given** either, **When** the user moves with Tab, **Then** the order is path field, browse button, OK, Cancel, Help.

---

### User Story 2 - The option where it works (Priority: P1)

The user presses Shift+F7 in a panel with a plug-in's file system. The check box is there, enabled, and does what it did.

**Why this priority**: the option must not be lost for those who need it.

**Independent Test**: in a registry key with a subkey named like a disk path, send that path with the box ticked and clear.

**Acceptance Scenarios**:

1. **Given** a plug-in's file system in the panel, **When** Change Directory opens, **Then** the dialog looks as before the change.
2. **Given** the box is ticked, **When** the user confirms a path that also exists on the disk, **Then** the plug-in gets it.
3. **Given** the plug-in refuses the sent path, **When** the dialog comes back, **Then** the box is still shown and ticked.

### Edge Cases

- The command of the panel that is not active (Left / Right menu): the option belongs to the active panel's file system, so the
  active panel decides, as today.
- The dialog comes back after a failed change during which the panel left (or entered) the plug-in's file system: the dialog shows
  what the panel is then, and a tick made before does not act unseen.
- The dialog is moved to a monitor with another scaling while it is open: no control returns to the hidden row's layout.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: When the active panel does not show a plug-in's file system, the dialog MUST NOT show the check box, and it MUST NOT be reachable by Tab or its access key.
- **FR-002**: Without the check box the buttons MUST start as far below the path field as they start below the check box when it is shown, and the dialog MUST be lower by exactly what the buttons moved.
- **FR-003**: When the active panel shows a plug-in's file system, the dialog MUST look and work as before, the tick kept when the dialog comes back.
- **FR-004**: Every time the dialog opens, also again after a failed change, the option MUST follow the active panel of that moment; a tick MUST have no effect when the option is not shown.
- **FR-005**: FR-001 to FR-003 MUST hold in both themes, in every shipped language and at any display scaling; the text of the check box MUST NOT be cut.
- **FR-006**: The manual MUST say that the option is shown only for a plug-in's file system.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In all nine shipped languages and both themes, on a disk and in an archive, no unusable control is shown and no empty row is left.
- **SC-002**: In a plug-in's panel the size of the dialog and the place of every control are the same as before the change.
- **SC-003**: The paths of User Story 2 lead to the same places as before the change.
- **SC-004**: The same holds at 150 % and 200 % scaling.

## Assumptions

- Assumption (autonomous run): the texts and the stored settings do not change, so no translation is needed.
- Assumption (autonomous run): the plug-ins that need a server, a device or administrator rights (FTP, SFTP, portable devices, Undelete) share one code path with Registry Editor and Folders, which are measured.

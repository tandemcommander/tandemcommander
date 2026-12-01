# Feature Specification: Plug-in hot keys on F-keys run; F-keys never run letter bindings

**Feature Branch**: `444-plugin-fkey-hotkeys`
**Created**: 2026-12-01
**Status**: Draft
**Input**: Backlog item `plug-in-hot-keys-on-f-keys-never-run-f-keys-run-commands` - "Plug-in hot keys on F-keys never run; F-keys run commands bound to letters". From backlog item plug-in-hot-keys-on-f-keys-never-run-f-keys-run-commands.

## Clarifications

### Session 2026-12-01

### Maintainer decisions

- none (the item has no `## Decisions` section)

- Q: *Expected* says "only letters are upper-cased"; which key codes does the lookup still change? → A: none. The key code of a letter key is always the upper-case letter (Caps Lock does not change it), and the codes the old case table changed (0x61..0x7A and some codes above 0x80) belong to the numeric keypad, the F-keys and OEM punctuation keys, never to letters. The lookup uses the pressed key's code as it is - this is what *Expected* asks ("an F-key is looked up as the F-key") with nothing left to upper-case. (autonomous run: item)
- Q: The same table also turns the numeric-keypad keys 1..9, `*`, `+`, separator, `-`, `.`, `/` into the letters A..O, and with code page 1250 some punctuation keys into others (`.` into `,`). Fixed here? → A: yes, it is the same lookup and the same defect (a key runs a command bound to another key); severity 4, fixed in this feature with checks (stop-rules rule 11). (autonomous run: rule)
- Q: A stored Shift+F6 plug-in binding (kept at load by feature 346) will now run instead of Rename in Place. Keep that? → A: yes - the item's *Notes* call it intended (the user's own choice wins); the changelog names it. (autonomous run: item)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A plug-in command bound to an F-key runs (Priority: P1)

A user assigns a plug-in menu command a hot key on an F-key that the program does not use itself (for example Ctrl+Alt+F6) in Plugins Manager. Pressing that key in a panel or in the command line runs the command.

**Why this priority**: today such a binding is accepted and silently never works.

**Independent Test**: bind Undelete's "Recover Deleted Files and Directories" to Ctrl+Alt+F6, press Ctrl+Alt+F6 in the panel: the Undelete dialog opens.

**Acceptance Scenarios**:

1. **Given** a plug-in command bound to Ctrl+Alt+F6, **When** the user presses Ctrl+Alt+F6 in a panel, **Then** the command runs.
2. **Given** the same binding, **When** the user presses Ctrl+Alt+U, **Then** nothing of that plug-in runs.

---

### User Story 2 - An F-key or keypad key never runs a command bound to a letter (Priority: P1)

A user presses an F-key or numeric-keypad key combination that is bound to nothing. No plug-in command bound to a letter with the same modifiers runs.

**Why this priority**: today Ctrl+Shift+F6 (when it reaches the panel) opens Undelete (Ctrl+Shift+U), and Ctrl+Alt+Numpad1 runs a Ctrl+Alt+A binding - an unexpected command runs.

**Independent Test**: with Undelete on its default Ctrl+Shift+U, Ctrl+Shift+F6 sent to the panel opens nothing; with Undelete on Ctrl+Alt+A, Ctrl+Alt+Numpad1 opens nothing, Ctrl+Alt+A opens it.

**Acceptance Scenarios**:

1. **Given** Undelete on Ctrl+Shift+U, **When** Ctrl+Shift+F6 reaches the panel's key handler, **Then** Undelete does not open; Ctrl+Shift+U still opens it.
2. **Given** a binding on Ctrl+Alt+A, **When** the user presses Ctrl+Alt+Numpad1, **Then** it does not run; Ctrl+Alt+A runs it.

### Edge Cases

- Letter bindings keep working with Caps Lock on: the key code of a letter does not depend on Caps Lock.
- A key code above 0xFF or a zero code never matches a binding (an empty binding never runs).
- The extended-key flag is kept as before (an arrow or Insert binding stored with it still matches).
- A Shift+F6 binding kept from before feature 346 now runs instead of Rename in Place (intended, named in the changelog).
- The command line passes its keys to the same lookup and behaves the same way.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The plug-in hot-key lookup MUST compare the pressed key's own code (with the pressed modifiers and the extended-key flag) with the stored bindings, without mapping it through a character case table.
- **FR-002**: A plug-in command bound to an F-key (F1..F24) or a numeric-keypad key MUST run when that key with the same modifiers is pressed in a panel or the command line and no program key takes it first.
- **FR-003**: An F-key, a numeric-keypad key or a punctuation key MUST NOT run a plug-in command bound to another key.
- **FR-004**: Letter and digit bindings MUST keep working as before, also with Caps Lock on.
- **FR-005**: The rule that builds the looked-up hot key MUST be a pure function in `src/common/` with `saltests` checks for F1..F12, letters, digits, keypad keys and modifiers.

### Key Entities

- **Plug-in hot key**: the stored binding of a plug-in menu command - the key code, the modifiers (Ctrl, Shift, Alt) and the extended-key flag.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: the probe `hk444_probe` passes all rows (before the fix 3 of its 9 rows fail: F6-NOT-U, F6-RUNS, NUM1-NOT-A).
- **SC-002**: the `saltests` checks of the lookup pass, 0 failed.
- **SC-003**: letter bindings run as before (probe rows U-RUNS, A-RUNS).

## Assumptions

- Assumption (autonomous run): the program's own keys (accelerators) still take their keys first; the fix changes only which plug-in binding a key that reaches the lookup matches.
- Assumption (autonomous run): no plug-in of the tree ships a default hot key on an F-key or a keypad key (grep of `SALHOTKEY(VK_` in `src/plugins`), so no default binding changes behaviour.
- Assumption (autonomous run): no stored data, plug-in interface or UI text changes; no translations are needed.

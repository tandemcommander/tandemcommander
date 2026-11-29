# Feature Specification: Bottom toolbar - Rename in Place (Shift+F6) in the Shift layer

**Feature Branch**: `431-shift-f6-bottom-bar`
**Created**: 2026-11-29
**Status**: Draft
**Input**: User description: "Backlog item prejmenovani-souboru (backlog/items/prejmenovani-souboru/desc.md) - implement exactly what it describes." From backlog item prejmenovani-souboru.

## Background

GitHub issue #24: since 0.3.0 (feature 346) Shift+F6 renames the focused item in place (Files >
*Rename in Place*). The bottom toolbar - the F1-F12 bar that shows what each function key does and
switches its labels while Shift, Ctrl or Alt is held - leaves F6 empty while Shift is held, so a
user who learns the keys from the bar never finds the command. The reporter also suggested Shift+F2;
the maintainer answered on the issue that Shift+F6 stays (compatibility with other commanders) and
that the bar should show the hint. Shift+F2 is not part of this feature.

Measured at `2e6ecaa0`:

- By reading: the bar's Shift row has no command at F6 (F1, F2, F5, F11 and F12 are empty too), and
  the Shift label list has an empty sixth field. The command and its enabling rule exist (the Files
  menu entry, the same rule that greys it on `..`, in archives and in a file system that cannot
  rename in place).
- The bar draws the function-key caps F1..F12 as its pictures - the same in every icon set; it shows
  no command icons. The F6 key cap is therefore the button's picture in both icon sets.
- Hidden-desktop probe (Shift held in the program's key state, buttons located by their pressed
  redraw, clicks posted): in the Normal layer F6 (Move) has a label and is enabled; with Shift held
  the layer switches (F3 reads ActFolder), F6 draws no label, cannot be pressed, and a click on it
  opens no in-place edit; with Shift released the Normal layer returns.
- Finding on the way: a label longer than the bar's per-key limit (15 bytes) is cut at a byte count.
  In the shipped Spanish translation the Ctrl+Shift label of F6, *Cargar selección* (17 bytes), is
  cut inside the letter *ó*; the cut text is not valid UTF-8 and is drawn through the code-page
  fallback (a wrong character at its end).

## Clarifications

### Maintainer decisions

None recorded for this item.

### Session 2026-11-29

- Q: Which picture does the new F6 button show ("an icon of the active icon set")? → A: The F6 key cap the bar already draws for that position - the bar shows key caps, not command icons, in every icon set; no new icon file (autonomous run: item - its *Notes* prefer avoiding a new icon; conservative)
- Q: Which label text? → A: A short label in the style of the other Shift labels (English `RenInPlace`), written by hand for every enabled language from that language's existing term for *Rename in Place* and kept within the bar's per-key limit, so no language is cut (autonomous run: item + rule 245 formal register, established terms)
- Q: Which tooltip does the button show? → A: The command's existing Files menu text without its key (*Rename in Place*), already translated in every language - no new string (autonomous run: conservative)
- Q: Does the new command also become available on the top toolbar or in its Customize dialog? → A: No - the item names only the bottom bar's Shift layer (autonomous run: conservative)
- Q: Shift+F2, F5, F11, F12 in the Shift layer? → A: Unchanged (empty) - Shift+F2 is excluded by the maintainer's comment on the issue, the others are not named (autonomous run: item)
- Q: The byte cut of over-long labels (finding, severity 3)? → A: Fixed in this feature by cutting at a whole character (CLAUDE.md "a path or name is never cut ... cut at a whole character"); the per-key limit itself stays, so no layout of any language changes (autonomous run: rule, stop-rules rule 11)
- Q: How is the "file system without in-place rename" case (a plug-in panel such as FTP) verified, when the hidden desktop cannot open a server connection? → A: The button takes its state from the very rule the Files menu entry uses (no rule of its own), the probe drives `..` and a ZIP archive, and the plug-in panel case becomes a line of the release checklist with a real keyboard (autonomous run: conservative, stop-rules rule 9)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Discover Rename in Place from the bottom toolbar (Priority: P1)

A user holds Shift and looks at the bottom toolbar to see what Shift does with each function key.
The F6 position now reads a short *Rename in Place* label; hovering it shows the tooltip *Rename in
Place*; clicking it while a file or folder is focused opens the in-place name edit, exactly as
Shift+F6 does.

**Why this priority**: it is the whole item - the bar fails to advertise a command that exists.

**Independent Test**: hidden-desktop probe: Shift held, a file focused - F6 draws a label, can be
pressed, and a click opens the in-place edit over the focused name.

**Acceptance Scenarios**:

1. **Given** a disk panel with a file focused and Shift held, **When** the user looks at the bottom
   toolbar, **Then** F6 shows the *Rename in Place* label and is enabled.
2. **Given** the same state, **When** the user clicks F6, **Then** the in-place edit opens over the
   focused item's name (same text and selection as Shift+F6); Esc cancels without renaming.
3. **Given** any enabled language, **When** Shift is held, **Then** F6 shows that language's short
   label, whole (never cut).

---

### User Story 2 - The button is unavailable where the command is (Priority: P2)

Where Shift+F6 does nothing - the `..` entry, inside an archive, a plug-in file system without
in-place rename - the F6 button in the Shift layer is greyed and a click does nothing.

**Why this priority**: a button that looks usable but does nothing would mislead.

**Independent Test**: probe: `..` focused, and inside a ZIP archive - F6 in the Shift layer cannot
be pressed and a click opens no edit.

**Acceptance Scenarios**:

1. **Given** `..` focused and Shift held, **When** the user clicks F6, **Then** nothing happens and
   the button is drawn greyed.
2. **Given** a file inside a ZIP archive focused and Shift held, **Then** F6 is greyed and a click
   opens nothing.

---

### User Story 3 - Nothing else on the bar changes (Priority: P3)

Without Shift the bar shows exactly what it showed before (F6 = Move); the other layers keep their
buttons; Shift+F2 stays empty.

**Independent Test**: probe: Normal layer F6 still labelled and enabled; Shift layer F2 empty; after
Shift is released the Normal layer returns.

**Acceptance Scenarios**:

1. **Given** no modifier held, **Then** F6 shows *Move* and works as before.
2. **Given** Shift held, **Then** F2 shows no label.

### Edge Cases

- A label of a translation longer than the per-key limit is shortened at a whole character - never
  inside a multi-byte character (the Spanish *Cargar selección* case).
- The new label of every enabled language fits the limit, so it is never shortened.
- The bar is hidden (View > bottom toolbar off): nothing changes; the key works as before.
- A plug-in file system panel without in-place rename: F6 in the Shift layer is greyed by the same
  rule as the Files menu entry (checked by a person on a real FTP/SFTP panel, release checklist).
- Saved top-toolbar layouts from earlier versions load unchanged (the new button has no place on
  the top toolbar and cannot be added there).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: With Shift held (and no other modifier), the bottom toolbar's F6 button MUST run the
  Rename in Place command (the command Shift+F6 runs).
- **FR-002**: The button MUST be enabled exactly when the Rename in Place command is available (the
  same rule as its Files menu entry) and greyed otherwise.
- **FR-003**: The button MUST show a short label in every enabled language, whole, within the bar's
  per-key limit; the tooltip MUST read the command's name (*Rename in Place*) in the user's language.
- **FR-004**: The button's picture MUST be the F6 key cap the bar shows for that position in every
  icon set; no new icon file.
- **FR-005**: The Normal, Ctrl, Alt, Ctrl+Shift, Alt+Shift and menu layers MUST keep their buttons;
  the Shift layer's F2, F5, F11 and F12 stay empty.
- **FR-006**: Labels longer than the per-key limit MUST be shortened at a whole character (finding on
  the way); labels within the limit are unchanged.
- **FR-007**: The new button MUST NOT appear on the top toolbar or in its Customize dialog, and saved
  toolbar layouts MUST keep loading as before (the toolbar button numbering is append-only).
- **FR-008**: A hidden-desktop probe MUST check the Shift layer's F6 command (its effect) and state
  (enabled on a file, greyed on `..` and in an archive), and that the Normal layer is unchanged.

### Key Entities

- **Bottom toolbar layer**: one row of twelve function-key buttons per modifier state (Normal, Alt,
  Ctrl, Shift, Ctrl+Shift, Alt+Shift, menu), each with a command, an enabling rule, a label and a
  tooltip.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With Shift held and a file focused, the F6 button carries a label and a click opens
  the in-place edit in 1 of 1 probe runs (before: no label, no effect).
- **SC-002**: On `..` and inside an archive, F6 in the Shift layer is greyed and a click opens
  nothing (2 of 2 probe rows).
- **SC-003**: The new label is whole in all 8 enabled languages (each at most the per-key limit).
- **SC-004**: No bottom-toolbar label of any shipped translation ends inside a multi-byte character
  (before: 1 in Spanish).

## Assumptions

- Assumption (autonomous run): holding Shift on a real keyboard is replaced in the probe by Shift set
  in the program's key state; a confirmation with a real keyboard is a line of the release checklist.
- Assumption (autonomous run): the bar is visible in the default configuration (View > Bottom
  Toolbar), as the probe measured.
- The command, its enabling rule and its behaviour are those of feature 346, unchanged.

# Feature Specification: A long text in a core dialog field or list edit is refused, never cut

**Feature Branch**: `468-refuse-long-field-text`
**Created**: 2026-12-12
**Status**: Draft
**Input**: User description: "Backlog item core-dialog-fields-and-list-edits-cut-a-long-name-at-a-whole - implement exactly what it describes (full input: the item's Problem, Evidence, Expected, Notes and the measurement at 992298da)." From backlog item core-dialog-fields-and-list-edits-cut-a-long-name-at-a-whole.

## Background

A text field of a dialog limits what can be typed in UTF-16 units (a letter of most scripts is one
unit). The program keeps the text in UTF-8, where a Czech letter takes 2 bytes, a Chinese or Japanese
letter 3 bytes and an emoji 4 bytes. A field limited to 259 units can therefore hold a text whose
UTF-8 form does not fit the 260-byte buffer the program copies it into. Since feature 093 such a text
is shortened at a whole letter and stored without a word. The project's rule is that a path or name
is never cut: it is refused (or kept whole in a larger buffer).

Feature 251 made a number of dialogs measure their fields whole first (`DlgItemTextFitsU8`). Two
generic readers still shorten: the dialog field transfer used by most core dialogs and configuration
pages, and the in-place edit of the core's edit list boxes (User Menu items, viewer / editor masks,
highlighting masks, packers, unpackers, archive associations, shell-extension items, Find options and
the Find ignore list).

Measured at 992298da (Debug x64, hidden desktop, probe `wt_probe.ps1 -Only limit-elb` of feature
465): a User Menu item renamed in place to 100 CJK letters (300 UTF-8 bytes), Enter, Configuration
OK - nothing was asked and the registry holds the first 86 letters after the exit.

## Clarifications

### Session 2026-12-12

- Q: Refuse a too-long text or keep it whole in a larger buffer? → A: Refuse it. The buffers behind
  the fields are the configuration's and the callers' fixed buffers (`MAX_PATH`, `TITLE_PREFIX_MAX`,
  the edit list box's fixed `EDTLB_DISPINFO` buffer the owners copy from); none of them is a cheap
  heap copy, and enlarging them changes what is stored. (autonomous run: item - *Expected* names the
  refusal; conservative)
- Q: Where is a dialog field refused? → A: Before anything is written back: in the dialog's or page's
  `Validate`, by measuring the field whole (`DlgItemTextFitsU8`, standing rule 214 / 251). The generic
  field transfer itself also refuses (message, field marked, its buffer left as it was) instead of
  cutting, as the last guard for a site without such a check. (autonomous run: rule - CLAUDE.md
  "a dialog field is measured whole before a fixed buffer reads it"; feature 465 trap "a refusal in
  Transfer comes after earlier fields were written back")
- Q: Which message? → A: "The path specified is too long." (`IDS_TOOLONGPATH`) for a field that holds
  a path or a file name; "The text is too long. Please shorten it." (`IDS_TEXTTOOLONG`) for any other
  text (masks, titles, prefixes, user names, passwords, the generic last guard). No new string.
  (autonomous run: item)
- Q: What does a refused in-place list edit do? → A: The message is shown, the in-place edit stays
  open with the typed text and the focus (all of it selected), nothing is stored; Esc still discards
  it. This holds for Enter, Tab and for the focus leaving the edit (a click elsewhere): the edit is
  then brought back after the message. (autonomous run: item - "the in-place edit stays open and keeps
  what was typed")
- Q: What if the focus leaves the refused in-place edit for another window (another page of the
  dialog, another program)? → A: The message is shown once; the focus is given back to the edit only
  when the edit is still visible and its dialog is the active window; otherwise the edit stays open
  with the typed text (nothing stored) and is checked again when the user leaves it next time.
  (autonomous run: conservative - nothing stored, nothing lost, no focus stolen from another program)
- Q: Are other readers that cut (`SalGetWindowTextU8` callers outside the edit list box, plug-ins,
  the translator and tserver tools) changed? → A: No. The item names the generic field transfer of
  the core and the edit list boxes; other callers keep their behaviour. (autonomous run: item -
  scope; conservative)

### Maintainer decisions

The item has no `## Decisions` section; there are no maintainer decisions.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A list item renamed in place to a too-long name is refused (Priority: P1)

A user renames a User Menu item (or a viewer mask, an archive association, ...) in place - F2 or a
click on the selected item - and types a name of many Chinese letters that fits the edit but not the
program's buffer. On Enter the program says the text is too long. The edit stays open with the whole
typed name, so the user can shorten it. Nothing shortened is stored.

**Why this priority**: the measured defect of the item (100 CJK letters stored as 86).

**Independent Test**: the probe row renaming a User Menu item to 100 CJK letters - a "too long"
message, the edit still open with the typed text; after Esc and Configuration OK the registry holds
the old name.

**Acceptance Scenarios**:

1. **Given** a User Menu item, **When** the user types 100 CJK letters (300 bytes) into its in-place
   edit and presses Enter, **Then** a "too long" message appears, the edit is still open and holds the
   100 letters, and the item's name is unchanged.
2. **Given** the same, **When** the user presses Tab or clicks elsewhere instead of Enter, **Then**
   the same message appears and the edit is open again with the typed text.
3. **Given** a name that fits (86 CJK letters, 258 bytes; or 259 ASCII letters), **When** Enter,
   **Then** it is stored whole, nothing asked - as before.

---

### User Story 2 - A too-long text in a core dialog field is refused before anything is stored (Priority: P1)

A user types a long text of 2-4-byte letters into a field of a core dialog or configuration page -
the title bar prefix, the information line content, the command shell program, the icon file of
Change Icon, the target of Pack / Unpack, a mask field - and presses OK. The program says the text
or path is too long, marks the field, and keeps the dialog open with the typed text. Nothing of the
dialog is applied.

**Why this priority**: the same silent cut, in every dialog without a whole-text check.

**Independent Test**: probe rows typing a too-long text into configuration fields - refused with a
"too long" message, the dialog stays, the field keeps the typed text; a fitting text is accepted and
kept whole.

**Acceptance Scenarios**:

1. **Given** Configuration > Main Window, **When** the title bar prefix holds more UTF-8 bytes than
   its buffer and OK is pressed, **Then** "The text is too long" is shown, Configuration stays open,
   the field keeps the text, and the stored prefix is unchanged.
2. **Given** a path field (Change Icon file, Pack / Unpack target, command shell program), **When** its
   UTF-8 form does not fit, **Then** "The path specified is too long." is shown and nothing is used.
3. **Given** any such field with a text that fits, **When** OK, **Then** it is accepted whole, nothing
   asked.

---

### Edge Cases

- A text that fits exactly (UTF-8 length = buffer size - 1) is accepted; one more byte is refused.
- A lone surrogate (WTF-8, 3 bytes) is measured as 3 bytes, as the stored form is.
- A field whose value is not used (the file name of Make File List while the destination is not a
  file) keeps feature 251's rule: not refused, the stored value stays.
- The generic last guard refuses inside `Transfer` only for a site without a `Validate` check; its
  buffer is left as it was (never a cut value, never an empty one).
- Without memory to measure the text, the field is refused (as feature 251 / 465).
- An in-place edit refused when the focus left it because the dialog is closing (Cancel, Esc of the
  dialog): nothing is stored; the dialog's own Cancel discards it as before.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The generic dialog field transfer MUST NOT store a shortened text: a text whose UTF-8
  form does not fit the caller's buffer is refused with "The text is too long" message, the field is
  marked, and the caller's buffer keeps its previous content.
- **FR-002**: Every core dialog and configuration page that reads a free-text field through the generic
  transfer in `Transfer` MUST measure that field whole in `Validate` first and refuse it there with the
  message of its kind (path / text), so that nothing of the dialog is applied.
- **FR-003**: The in-place edit of an edit list box MUST refuse a text whose UTF-8 form does not fit
  the owner's buffer with a "too long" message, keep the edit open with the typed text and give it the
  focus back; nothing is handed to the owner.
- **FR-004**: Texts that fit MUST behave exactly as before (accepted whole, no question).
- **FR-005**: Feature 251's exceptions (a field whose value is unused) MUST keep their behaviour.
- **FR-006**: No new UI string; the messages are the existing `IDS_TOOLONGPATH` and `IDS_TEXTTOOLONG`.

### Key Entities

- **Field buffer**: the fixed UTF-8 buffer (in bytes, with the terminator) a dialog field is copied
  into; the measure of "fits".

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe row of the item (100 CJK letters in the User Menu in-place edit) changes from
  "stored 86 letters, nothing asked" to "refused with a message, edit open with all 100 letters, name
  unchanged".
- **SC-002**: Every probed configuration field with a too-long text is refused with a message and keeps
  the typed text; every fitting text is stored whole (0 rows with a cut value).
- **SC-003**: `saltests` passes with 0 failures; the 465 and 251 probes keep their results.

## Assumptions

- Assumption (autonomous run): the edit list box's owners keep the fixed `MAX_PATH` buffer
  (`EDTLB_DISPINFO::BufferLen = MAX_PATH - 1`); the edit refuses a text of more than 259 UTF-8 bytes.
- Assumption (autonomous run): sites in the translator and tserver tools (not shipped with the
  product, built without `INSIDE_SALAMANDER`) and the plug-ins' own transfer library are not changed.
- Assumption (autonomous run): an in-place edit refused while its dialog page is hidden or the dialog
  is closing is not brought back; nothing is stored (never a cut value).

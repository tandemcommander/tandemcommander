# Feature Specification: Viewer Find finds non-ASCII text in a file shown in a code page

**Feature Branch**: `446-viewer-find-codepage`
**Created**: 2026-12-01
**Status**: Draft
**Input**: User description: "Backlog item viewer-find-does-not-find-non-ascii-text-in-a-file-shown-in - implement exactly what it describes." From backlog item viewer-find-does-not-find-non-ascii-text-in-a-file-shown-in.

## Clarifications

### Session 2026-12-01

### Maintainer decisions

- The item has no `## Decisions` section: none.

- Q: Which code page is "the code page the viewer shows it in"? → A: the system's ANSI code page (the viewer draws code-page content with the ANSI text routine and the user's character set; the Coding menu's conversion table converts the file's bytes into it before drawing and before searching; feature 398's pre-fill decodes the selection by the same code page). A system whose ANSI code page is UTF-8 (65001) shows such content as UTF-8, so the text keeps its UTF-8 bytes (autonomous run: rule - feature 398's decision).
- Q: How is a search text with a character the code page cannot hold answered - "not found" or refused? → A: refused with its own message naming the text ("Cannot search for '...': it holds characters that the code page this file is shown in cannot show."), for plain and regular-expression search alike; nothing is searched and the selection and position stay. A regular expression such as `é|ж` could still match its other branch, so "no match" would be a guess; the refusal is the conservative answer and tells the user why (autonomous run: conservative).
- Q: When is the text converted - when the dialog is confirmed or when each search runs? → A: when each search runs (Find, F3 / Shift+F3 Find Next / Previous), by the encoding the viewer shows the content in at that moment - the viewer can switch between UTF-8 and a code page (Coding menu, another file opened in the window, a viewer opened with the shared find state of 432) after the text was typed (autonomous run: conservative).
- Q: UTF-16 content? → A: not detected by the viewer yet (only code page or UTF-8); it keeps the unchanged behaviour (the UTF-8 bytes) (autonomous run: item Notes, conservative).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Find a word the viewer shows in a code-page file (Priority: P1)

A user views a Windows-1250 (or other code-page) text file in the internal viewer, sees the word `café`, opens Find (typed or pre-filled from the selection) and presses OK. The word is found and selected.

**Why this priority**: this is the defect: every non-ASCII letter of a code-page file is unfindable by plain Find today.

**Independent Test**: hidden-desktop probe: a code-page file `café au lait`, Alt+F3, Select All, Find, OK - no message, Find again pre-fills the found text; a typed `café` is found likewise.

**Acceptance Scenarios**:

1. **Given** a code-page file holding `café au lait` shown in the viewer, **When** the user selects all, opens Find and presses OK, **Then** no "Cannot find" message appears and the text is selected.
2. **Given** the same file, **When** the user types `CAFÉ` with Match case off, **Then** `café` is found.
3. **Given** the same file, **When** the user searches with the regular expression `caf[éí] au` (a character class with non-ASCII letters of the code page), **Then** `café` is found.

---

### User Story 2 - A text the code page cannot hold is refused, not searched as other bytes (Priority: P2)

A user searches a code-page file for a text with a letter the code page has no place for (e.g. Cyrillic `ж` in a Windows-1250 file). The viewer says it cannot search for that text because the file's code page cannot show it, instead of searching for some other bytes.

**Why this priority**: the item's second requirement; it prevents a false hit or a misleading answer.

**Independent Test**: probe row: the code-page file, Find `caf ж`, OK → the refusal message naming the text; the selection is unchanged.

**Acceptance Scenarios**:

1. **Given** a code-page file, **When** the user searches for a text holding `ж` (plain or regular expression), **Then** the message "Cannot search for '...': it holds characters that the code page this file is shown in cannot show." appears and nothing is searched.
2. **Given** a code-page file, **When** the text holds a letter only a best-fit look-alike could stand for (another code page's letter mapped to a similar one), **Then** it is refused the same way (never searched as the look-alike).

---

### User Story 3 - UTF-8 content and hex mode unchanged (Priority: P3)

UTF-8 files keep being searched as UTF-8; hex mode searches the bytes typed.

**Independent Test**: probe rows u8-word (UTF-8 `café` found) and hex (unchanged), 398's probe.

**Acceptance Scenarios**:

1. **Given** a UTF-8 file with `café`, **When** the user searches `café`, **Then** it is found as before.
2. **Given** hex mode, **When** the user searches `63 61 66`, **Then** behaviour is unchanged.

### Edge Cases

- The Coding menu's conversion table: the file's bytes are converted into the shown code page before searching, so the text in that code page is what is compared - a word shown after conversion is found.
- The viewer switches between UTF-8 and a code page after the text was entered: the next Find Next uses the current one.
- A system whose ANSI code page is UTF-8: unchanged (UTF-8 bytes).
- A double-byte code page (Japanese, Chinese, Korean ANSI code page): the text is converted to that code page; characters outside it are refused.
- A text that is pure ASCII: identical bytes, unchanged behaviour.
- An invalid regular expression: the error message still shows the pattern as typed (not code-page bytes as UTF-8).
- Whole words and case-insensitive search work on the code-page bytes, as for ASCII.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: For content shown in a code page, plain Find MUST search for the text converted into that code page, so a word the viewer shows is found (forward and backward, Match case on and off, Whole words).
- **FR-002**: For content shown in a code page, regular-expression Find MUST use the pattern converted into that code page.
- **FR-003**: A text holding a character the code page cannot hold exactly (no mapping, a best-fit look-alike, an unpaired surrogate) MUST be refused with a message naming the text; nothing is searched and the selection and search position stay.
- **FR-004**: UTF-8 content MUST keep searching the UTF-8 bytes; a system whose ANSI code page is UTF-8 likewise.
- **FR-005**: Hex mode MUST be unchanged.
- **FR-006**: The conversion MUST follow the encoding the viewer shows at the moment of each search.
- **FR-007**: The converted text is used whole or not at all - never cut.
- **FR-008**: The invalid-regular-expression message MUST show the pattern as typed.
- **FR-009**: The conversion rule MUST be a pure, unit-tested rule (round trip, refusals, pass-through cases).

### Key Entities

- **Search text**: the Find field's text (Unicode, stored as UTF-8) and the byte form searched for, which depends on the viewer's content encoding.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the probe, a code-page file's non-ASCII word is found by plain Find (pre-filled and typed), case-insensitively, and by a regular expression: 0 "Cannot find" answers (before: 1 of 1).
- **SC-002**: A text with a character outside the code page is refused with the new message in 100 % of the probe rows (plain and regular expression), never answered by a found selection.
- **SC-003**: The UTF-8 and hex rows of feature 398's probe stay PASS; the unit checks of the rule all pass.

## Assumptions

- Assumption (autonomous run): the shown code page is the system ANSI code page (feature 398's rule); a font chosen with another character set is outside this item.
- Assumption (autonomous run): one new UI string (the refusal) is added in a free slot of an existing string bundle and translated by the run's `.slt` refresh.
- Assumption (autonomous run): UTF-16 content is not reachable (the viewer does not detect it); it keeps the old behaviour.
- Assumption (autonomous run): a match that starts on the trail byte of a double-byte character (possible before for ASCII too) is outside this item.

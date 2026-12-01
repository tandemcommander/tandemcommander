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
- Q: How is a search text with a character the code page cannot hold answered - "not found" or refused? → A: it is never searched in a code-page form (no look-alike, no `?`); its UTF-8 bytes are searched (what the viewer did before 446), and when they are not found either the answer is its own message naming the text and the way out: "Cannot find '...'. It holds characters that the code page this file is shown in cannot show; if the file is in UTF-8, choose UTF-8 in the Convert menu." - for plain and regular-expression search alike (autonomous run: conservative - changed after review 1, see the next answer; the first answer, a refusal without searching, lost what worked before 446).
- Q: (review 1, MUST 1) The viewer detects UTF-8 only in the first 10,000 bytes, so a UTF-8 file without a BOM whose start is pure ASCII is shown as code-page content; before 446 a typed `café` / `ж` was found in it (the UTF-8 bytes were searched). Keep that? → A: yes - for code-page content the code-page form is searched first and, when it finds nothing or cannot exist, the UTF-8 bytes from the same place (a second pass); nothing that was found before 446 is lost (constitution II), and a best-fit look-alike or `?` is still never searched. A UTF-8 hit in a real code-page file needs the UTF-8 bytes to stand in it - exactly what was found before 446 (autonomous run: rule - constitution II, backward compatibility).
- Q: (review 1, NOTE 1) A double-byte ANSI code page: the regular expression parser reads the pattern byte by byte, so a trail byte that is regular expression syntax (Shift-JIS `ソ` = 83 5C, `ー` = 81 5B) would be read as `\` / `[`. → A: such a pattern keeps its UTF-8 bytes (as before 446); a plain search is not affected (autonomous run: conservative).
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

### User Story 2 - A text the code page cannot hold is never searched as other characters (Priority: P2)

A user searches a code-page file for a text with a letter the code page has no place for (e.g. Cyrillic `ж` in a Windows-1250 file). The viewer never searches a look-alike; when nothing is found it says that the text holds characters the file's code page cannot show, and that a UTF-8 file can be shown as UTF-8 (Convert menu).

**Why this priority**: the item's second requirement; it prevents a false hit or a misleading answer.

**Independent Test**: probe rows notcp-plain, notcp-regexp, bestfit: the code-page file, Find `caf ж` / `ж|café` / `cafā`, OK → the message naming the text and the reason; `cafa` never selected.

**Acceptance Scenarios**:

1. **Given** a code-page file, **When** the user searches for a text holding `ж` (plain or regular expression) that is not in the file, **Then** the message "Cannot find '...'. It holds characters that the code page this file is shown in cannot show; if the file is in UTF-8, choose UTF-8 in the Convert menu." appears.
2. **Given** a code-page file, **When** the text holds a letter only a best-fit look-alike could stand for (another code page's letter mapped to a similar one), **Then** the look-alike is never searched and the same message appears.
3. **Given** a UTF-8 file without a BOM whose first 10,000 bytes are ASCII (the viewer shows it as code-page content), **When** the user types `café` or `ж`, **Then** it is found, as before 446.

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
- A double-byte code page (Japanese, Chinese, Korean ANSI code page): the text is converted to that code page; characters outside it are never searched as look-alikes; a regular expression whose converted form has a trail byte that is regular expression syntax keeps its UTF-8 bytes.
- A UTF-8 file shown as code-page content (detection reads only the first 10,000 bytes): the UTF-8 bytes are searched as a second pass - found as before 446.
- The second (UTF-8) pass takes only a hit whose bytes are UTF-8: a code-page letter that happens to be one byte of a UTF-8 class or of a case-folded UTF-8 pair is never selected (review 3).
- A regular-expression range follows the code page's byte order (in 1250 `[é-ž]` is the bytes E9-9E, an invalid range) - the engine compares bytes (review 3, NOTE 1).
- Esc during the search keeps a hit already found and never closes the viewer (review 3).
- A text that is pure ASCII: identical bytes, unchanged behaviour.
- An invalid regular expression: the error message still shows the pattern as typed (not code-page bytes as UTF-8).
- Whole words and case-insensitive search work on the code-page bytes, as for ASCII.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: For content shown in a code page, plain Find MUST search for the text converted into that code page, so a word the viewer shows is found (forward and backward, Match case on and off, Whole words).
- **FR-002**: For content shown in a code page, regular-expression Find MUST use the pattern converted into that code page.
- **FR-003**: A text holding a character the code page cannot hold exactly (no mapping, a best-fit look-alike, an unpaired surrogate) MUST never be searched in a code-page form; when it is not found, the message names the text, the reason and the way out (Convert menu, UTF-8).
- **FR-004**: UTF-8 content MUST keep searching the UTF-8 bytes; a system whose ANSI code page is UTF-8 likewise; for code-page content the UTF-8 bytes are searched as well (up to the code-page hit; the nearer hit wins), so nothing found before 446 is lost - except a regexp hit of part of a UTF-8 character in a line that is not UTF-8 as a whole (a 10,000-byte block of a longer line), and a second-pass hit that is a code-page letter rather than UTF-8 (reviews 3-6).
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
- **SC-002**: A text with a character outside the code page is answered with the new message in 100 % of the probe rows where it is not in the file (plain and regular expression), never by a look-alike selection; in a UTF-8 file shown as code-page content it is found (2 of 2 probe rows).
- **SC-003**: The UTF-8 and hex rows of feature 398's probe stay PASS; the unit checks of the rule all pass.

## Assumptions

- Assumption (autonomous run): the shown code page is the system ANSI code page (feature 398's rule); a font chosen with another character set is outside this item.
- Assumption (autonomous run): one new UI string (the not-found message with the reason) is added in a free slot of an existing string bundle and translated by the run's `.slt` refresh.
- Assumption (autonomous run): UTF-16 content is not reachable (the viewer does not detect it); it keeps the old behaviour.
- Assumption (autonomous run): a match that starts on the trail byte of a double-byte character (possible before for ASCII too) is outside this item.
- Q: (review 2, SHOULD 1) A file holding the text both as UTF-8 and in the code page: which hit comes first? → A: the nearer one in the search direction - the UTF-8 pass runs up to the code-page hit (autonomous run: rule - constitution II, nothing found before 446 is lost).
- Q: (review 2, SHOULD 2) Match case off in a double-byte ANSI code page lowers trail bytes too (U+30A2 83 41 would match U+30C2 83 61)? → A: a plain hit is checked character by character and skipped when only a lowered trail byte matched; a regular expression whose converted form has a letter as a trail byte keeps its UTF-8 pattern (autonomous run: conservative).

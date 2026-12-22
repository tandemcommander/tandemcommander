# Feature Specification: UTF-16 text and letters outside the code page in the viewer, Find Files and the DB Viewer

**Feature Branch**: `530-viewer-utf16-text`
**Created**: 2026-12-22
**Status**: Draft
**Input**: User description: "Backlog item internal-viewer-shows-utf-16-text-as-garbage (backlog/items/internal-viewer-shows-utf-16-text-as-garbage/desc.md) - implement exactly what it describes." From backlog item internal-viewer-shows-utf-16-text-as-garbage.

## Background (measured at c76f6405b)

Probe `utf530_probe.ps1` on the unchanged program (`probe/result_before.txt`, 13 rows fail):

- **Internal viewer** - a UTF-16 text file opens as code-page text with wrong characters (little endian: "MAC CE -
  CP1250") or in hex (big endian, or no mark); no text is found in it. Windows programs and PowerShell 5.1 write such
  files. In UTF-8 files a search without *Case sensitive* finds a word with letters outside ASCII only in the case it
  was typed.
- **Find Files, Containing** - finds a text only in UTF-8 files and code-page files, never in UTF-16 ones, and letters
  outside ASCII only in the typed case ("žlutý" does not find "ŽLUTÝ"). The user gets no hint that files were left out.
- **DB Viewer, Find** - turns the typed text and every cell into the system code page. On a Czech system a Cyrillic
  word becomes "??????" and "finds" every cell with six such letters; the message quotes the question marks.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the run keeps the same limits anyway, because the maintainer's instructions for the batch of 2026-12-20 set them for every item of the batch

### Session 2026-12-22

- Q: When is a file without a mark taken for UTF-16? → A: only when it is certain: an even size, no unit that text never holds (zero, control characters other than tab / line ends / form feed, half pairs, unassigned characters), a clear share of ASCII characters, and none of that true for the other byte order; every other file opens as today and the user can choose the encoding (autonomous run: item *Expected*)
- Q: Where does the user choose UTF-16? → A: in the viewer's Convert menu, next to "UTF-8", as "UTF-16 LE" and "UTF-16 BE" - names of encodings, not translated, as "UTF-8" is (autonomous run: conservative)
- Q: What does Copy put on the clipboard for UTF-16 content? → A: the selected text as Unicode text, without the mark (autonomous run: item *Expected* "copying")
- Q: What does "Copy to file" write for a part of a UTF-16 file? → A: the selected bytes in the file's own encoding with the mark in front, so that the new file is recognised again; the whole file is written byte for byte (autonomous run: conservative)
- Q: Which letters count as the same without *Case sensitive*? → A: two letters whose capital form is the same single letter in every language (ß is not SS, and the Turkish dotless i is not special); accents are never ignored (autonomous run: conservative)
- Q: What do regular expressions support? → A: the same syntax as today; in UTF-8, UTF-16 and Unicode-cell text "." and "[...]" stand for whole characters of any language and *Case sensitive* off ignores the case of letters of all languages; expressions are matched line by line, as today (autonomous run: item *Approach* "decide and say")
- Q: What is a "whole word"? → A: a text with no letter or digit of any language directly before or after it; for content in a code page the rule stays as it is (autonomous run: conservative)
- Q: How does Find Files treat a file whose encoding is not certain? → A: it looks for the text in every form the file could hold (UTF-8, the system code page, and UTF-16 when the file holds zero bytes), so no hit found until now is lost (autonomous run: conservative)
- Q: What does hex mode do? → A: nothing changes: bytes are compared, in the viewer and in Find Files (autonomous run: item *Expected*)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Read a UTF-16 text file in the viewer (Priority: P1)

A user presses F3 / Alt+F3 on a UTF-16 text file and reads it, scrolls, wraps lines, selects, searches and copies as in
any other text file.

**Why this priority**: it is the item's title; today the file is unreadable.

**Independent Test**: probe rows `V-le*`, `V-be*`, `P-*` (the picture of a UTF-16 file equals the picture of the same
text in UTF-8).

**Acceptance Scenarios**:

1. **Given** a UTF-16 file (either byte order) with a mark, **When** it is opened, **Then** its text is shown, the mark is not, and the window title names the encoding.
2. **Given** such a file without a mark holding ordinary text, **When** it is opened, **Then** it is recognised; a binary file is not taken for UTF-16.
3. **Given** a UTF-16 file the viewer did not recognise, **When** the user chooses UTF-16 LE / BE in the Convert menu, **Then** the text is shown; choosing another entry switches back.
4. **Given** long lines and *Wrap text* on, **When** the window is resized or scrolled, **Then** lines break at whole characters, no text is lost or doubled, and scrolling up and down shows the same lines.
5. **Given** a selection made by keyboard, mouse, double-click or Select All, **When** it is copied, **Then** the clipboard holds exactly the selected characters.
6. **Given** a UTF-16 file of hundreds of megabytes, **When** it is opened, **Then** it shows at once, as a file of that size in another encoding does.

---

### User Story 2 - Find in the viewer with letters of any language (Priority: P1)

A user searches in a UTF-16 or UTF-8 file: forward, backward, whole words, without regard to case, with a regular
expression.

**Why this priority**: reading without search is half of the viewer.

**Independent Test**: probe rows `V-*` with find steps.

**Acceptance Scenarios**:

1. **Given** a file with "привет" and "ПРИВЕТ", **When** the user searches for either without *Case sensitive*, **Then** Find and Find Next select both in turn, Find Previous goes back, and the end is reported.
2. **Given** *Case sensitive*, **Then** only the exact text is found.
3. **Given** a regular expression with a class of letters outside ASCII, **Then** it matches whole letters.
4. **Given** hex mode, **Then** bytes are searched as before.
5. **Given** a file shown in a code page, **Then** everything behaves as before (feature 446).

---

### User Story 3 - Find Files finds text in every encoding (Priority: P1)

A user searches a folder for files containing a text and gets every file that holds it, whatever its encoding and the
case of the letters.

**Why this priority**: files are silently missing from the result today.

**Independent Test**: probe rows `F-*`.

**Acceptance Scenarios**:

1. **Given** the same text in UTF-8, UTF-16 LE, UTF-16 BE (with and without a mark) and in the system code page, **When** it is searched for, **Then** all those files are found.
2. **Given** "žlutý" typed and "ŽLUTÝ" in the files, **When** *Case sensitive* is off, **Then** they are found; on, they are not.
3. **Given** *Whole words* or a regular expression, **Then** the same files are found by the same rule.
4. **Given** hex mode, **Then** the bytes are searched as before.
5. **Given** a large folder of ASCII files, **Then** the search takes practically the same time as before.

---

### User Story 4 - Find in the DB Viewer (Priority: P2)

A user searches a Unicode table (CSV in UTF-8 or UTF-16) for a word in any language.

**Why this priority**: a wrong answer today, in a smaller tool.

**Independent Test**: probe rows `D-*`.

**Acceptance Scenarios**:

1. **Given** cells with Cyrillic, Czech, Chinese and emoji text, **When** one of the words is searched for, **Then** exactly the cells holding it are found, also in another case when *Case sensitive* is off, as whole words and with regular expressions.
2. **Given** a search for "?", **Then** only cells with a question mark are found.
3. **Given** a text that is not there, **Then** the message quotes it as typed.
4. **Given** a database in a code page (DBF, or CSV without Unicode), **Then** Find behaves as before.

### Edge Cases

- A UTF-16 file with an odd size, a cut pair at its end, or a half pair inside: shown with a replacement character, nothing is skipped or read beyond the end.
- A file holding only the mark; an empty file.
- A UTF-32 file (its mark begins like UTF-16's): not taken for UTF-16.
- A line longer than the viewer's limit: the same question about hex mode as today.
- A file that changes or shrinks while it is viewed: as today.
- A character of two cells (Chinese) or none (combining accent) at the edge of the window or of a wrapped line.
- A search text at the border of two blocks the viewer or Find Files reads.
- A letter whose other case has another length in UTF-8.
- A text over 200 bytes in UTF-8: refused as today (feature 311).
- A regular expression with an error: the same message as today.
- A file being read by Find Files on a drive that fails: as today.
- A short code-page file whose last byte is a letter outside ASCII is not taken for UTF-8.

## Requirements *(mandatory)*

### Functional Requirements

**Recognition**

- **FR-001**: The viewer and Find Files MUST recognise the encoding of a file by one shared rule: a mark decides; without a mark UTF-8 when the sample is valid UTF-8 with letters outside ASCII, UTF-16 only when certain; otherwise the content is code page / binary as today.
- **FR-002**: A UTF-32 mark MUST NOT be taken for UTF-16.

**Viewer**

- **FR-003**: UTF-16 content MUST be shown as text; the mark MUST NOT be drawn.
- **FR-004**: The Convert menu MUST offer UTF-16 LE and UTF-16 BE, check the one in use, and switching MUST show the text correctly without reopening; the existing entries keep their function.
- **FR-005**: Scrolling, line ends (as configured), tabs, wrapping, selecting (keyboard, mouse, double-click, Select All), Go to Offset and the hex view MUST work in UTF-16 and UTF-8 content on whole characters.
- **FR-006**: Copying to the clipboard, dragging a selection out and Auto-Copy MUST deliver the selected text as Unicode; Copy to file as clarified above.
- **FR-007**: Find, Find Next and Find Previous MUST find plain texts and regular expressions in UTF-16 and UTF-8 content, with and without *Case sensitive* and *Whole words*, for letters of all languages; Find MUST pre-fill the selected text.
- **FR-008**: Code-page content and hex mode MUST behave as before.
- **FR-009**: Opening a file MUST read no more of it than today.

**Find Files**

- **FR-010**: A content search MUST find the typed text in UTF-8, UTF-16 LE, UTF-16 BE and system-code-page files, plain and as a regular expression, with *Case sensitive* and *Whole words* as clarified.
- **FR-011**: Hex mode MUST search bytes as before.
- **FR-012**: Every file found before for an unchanged search MUST still be found, except where the old answer came from reading the bytes of a letter as separate characters ("." or *Whole words* next to a letter outside ASCII in a UTF-8 file; one byte of a UTF-16 character, whose other byte is zero, taken for a word or a line). A UTF-16 file that also holds text in single bytes is searched for both.
- **FR-013**: The time of a search over ASCII files MUST NOT rise noticeably (SC-004).

**DB Viewer**

- **FR-014**: Find MUST compare Unicode cells as Unicode, plain and as a regular expression, with *Case sensitive* and *Whole words*; the field, its history and the messages MUST hold any letters.
- **FR-015**: Find in code-page databases MUST find what it finds today.
- **FR-016**: The plug-in interface MUST NOT change.

**General**

- **FR-017**: No new or changed text in the language files is needed; the user manual MUST say which encodings are supported.

### Key Entities

- **Encoding of a content**: code page, UTF-8, UTF-16 LE, UTF-16 BE; with or without a mark; decided from a sample or chosen by the user.
- **Search text**: the typed text with, per letter, the forms that count as equal; searched in each encoding a content may have.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe's rows that fail before all pass after; every UTF-16 picture row shows 0 different pixels against the same text in UTF-8.
- **SC-002**: Of the files holding a searched text in the four encodings, 100 % are found, in either case of the letters.
- **SC-003**: DB Viewer finds exactly the cells that hold the word (0 false hits).
- **SC-004**: A search of 10,000 small and of 400 MB of large ASCII files takes at most 5 % longer than before for an ASCII text.
- **SC-005**: A UTF-16 file of 400 MB opens as fast as a code-page file of that size.
- **SC-006**: The probes of features 446, 398, 397 and 311 give the same results as before.

## Assumptions

- Assumption (autonomous run): Find Files keeps its per-line limit for regular expressions and the viewer its limits for line length, counted in characters for UTF-16 so that a UTF-16 line may be as long as the same ASCII line.
- Assumption (autonomous run): the shaping of complex scripts (joined Arabic letters, right-to-left order) stays outside; characters are drawn in the order of the file, as UTF-8 content is today.
- Assumption (autonomous run): canonically equal texts (é as one or two code points) are different texts, as today.
- Assumption (autonomous run): DBF files are always code page (they have no Unicode form in this viewer).

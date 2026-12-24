# Feature Specification: Texts of the program and its plug-ins keep their letters under every code page

**Feature Branch**: `546-loadstr-ui-letters`
**Created**: 2026-12-24
**Status**: Draft
**Input**: User description: "Backlog item under-a-code-page-that-cannot-write-the-ui-language-loadstr (backlog/items/under-a-code-page-that-cannot-write-the-ui-language-loadstr/desc.md) - implement exactly what it describes." From backlog item under-a-code-page-that-cannot-write-the-ui-language-loadstr.

## Background (measured at 9c86ff311)

Texts of a language module are Unicode, but the program and its plug-ins read most of them in the system code page. When that code
page lacks a letter, Windows puts a similar one or `?` in its place. A Czech user on a Windows with code page 1252 reads `Zmenit`
instead of `Změnit`; a Russian text there would be a row of question marks. A copy of the program whose English texts hold letters
outside code page 1250 shows it at once: DB Viewer `Charact?r`, Batch Rename `D?n't chang?`, File Comparator
`Fil? C?mparat?r C?nfigurati?n`, Code Viewer `Visual Studi? Light`.

Counted: about 1,210 places of the core and 1,500 of the 21 shipped plug-ins load a text in the code page; about 410 and 900 places show
a text through the code page.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the run keeps the same limits anyway, because the maintainer's instructions for the batch set them
- The plug-ins that are switched on in the build (`plugins.cfg`, `on`) are solved in this item together with the core; those switched off are not part of it (2026-12-23) - binding
- Everything is tested well, the plug-ins included (2026-12-23) - binding

### Session 2026-12-24

- Q: How do the places where a plug-in hands its own caption, check box text, column name or empty-panel text to the program take the letters? → A: the program recognises UTF-8 there and reads any other text in the code page, as the message box already does; no method, structure or version of the plug-in interface changes (autonomous run: conservative)
- Q: What do older plug-ins get back from the old text service? → A: exactly what they got before, code-page text (autonomous run: rule, the plug-in interface is append-only)
- Q: May a stored value change its form? → A: no; a text that is stored or compared with a stored one keeps the form older versions read, and each such place is listed with its reason (autonomous run: item)
- Q: What happens to a text that does not fit its space in the new, longer form? → A: the space grows; where a text is shortened on purpose it is cut at a whole letter (autonomous run: rule)
- Q: Which languages prove letters outside both code pages, when all shipped ones fit 1250 or 1252? → A: a test copy of the language modules with letters of other scripts in every text (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The program speaks its language whole (Priority: P1)

A user runs the program in a language whose letters the Windows code page does not have, and reads every text of the main window, the
dialogs, the messages and the viewer with its letters.

**Independent Test**: the same windows with code page 1250 and 1252, their texts compared letter by letter.

**Acceptance Scenarios**:

1. **Given** the Czech language and code page 1252, **When** the user opens the dialogs, menus, status texts and messages of the program, **Then** each text equals the one shown under 1250.
2. **Given** a language with letters outside 1250 and 1252, **When** the same windows are opened, **Then** no letter became `?` or a similar letter.

### User Story 2 - The plug-ins too (Priority: P1)

The user opens the windows of any shipped plug-in and reads its dialogs, messages, menus, lists, columns, progress and status texts whole.

**Independent Test**: windows and panels of each of the 21 plug-ins in both code pages.

**Acceptance Scenarios**:

1. **Given** the state above, **When** the user uses a shipped plug-in, **Then** its texts keep their letters, those shown by the program for it (captions, check boxes, panel columns, the text of an empty panel) included.
2. **Given** a plug-in built for an older version, **When** it hands over code-page texts, **Then** it shows the same as before.

### User Story 3 - A text with a name in it (Priority: P1)

A message that names a file with accented or Japanese letters shows both the sentence and the name right.

**Acceptance Scenarios**:

1. **Given** a file with Czech and Japanese letters, **When** a message, title or status text names it, **Then** the sentence and the name are whole and none is cut inside a letter.

### User Story 4 - It stays so (Priority: P2)

A developer adds a place that loads or shows a text through the code page; the build refuses it.

**Acceptance Scenarios**:

1. **Given** a new code-page text in the core or a shipped plug-in, **When** the build runs, **Then** it fails and names the place.
2. **Given** a place that must stay, **When** it carries a mark with a reason, **Then** the build passes and the place can be listed.

### Edge Cases

- A text is longer in its new form: Czech by about a tenth, Cyrillic twice, Japanese three times.
- Texts from Windows (dates, numbers, error messages, names of keys) join a program text.
- Low memory: the text may be missing, never wrong, and nothing is written past its space.
- A text used as a key, compared, or stored.
- Texts read before the language is loaded.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every text of a language module shown by the core MUST keep all its letters under every code page.
- **FR-002**: The same MUST hold for each plug-in that is `on` in `plugins.cfg`: dialogs, messages, menus, lists, columns, progress and status texts.
- **FR-003**: Each place that loads a text MUST be listed and judged by where the text goes; a text that is compared, stored or handed to an older interface keeps its form, with the reason recorded.
- **FR-004**: A text put together from a program text and a name, number, date or error text MUST keep every part right.
- **FR-005**: No text MAY be cut inside a letter, and none MAY be written past its space.
- **FR-006**: Plug-ins built earlier MUST load and show the same texts as before; the interface version stays 113.
- **FR-007**: The program MUST take UTF-8 as well as code-page text in the captions, check box texts, column names and empty-panel text given by plug-ins.
- **FR-008**: A check run by the build MUST refuse a new code-page text in the core and the shipped plug-ins; an exception carries a mark with a reason.
- **FR-009**: With a code page that has the letters of the language, every text MUST look as before.

### Key Entities

- **Text place**: file, line, text, where it goes, judgement (changed, kept with a reason).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the core and in each of the 21 plug-ins, all texts read from the opened windows are equal under code pages 1250 and 1252 with the Czech language (before: not equal).
- **SC-002**: With test letters outside both code pages, no text read from those windows holds `?` in place of a letter (before: many).
- **SC-003**: All places that load a text in the code page are listed; none is left without a change or a reason.
- **SC-004**: A deliberately added code-page text fails the build in the core and in a plug-in.
- **SC-005**: A plug-in built before the change gives and shows the same texts as before.

## Assumptions

- Assumption (autonomous run): texts drawn by a control that answers no text request are judged on a picture or by the way they are drawn.
- Assumption (autonomous run): plug-ins that are off keep their code; a shared file they compile must still work for them.
- Assumption (autonomous run): a window of a plug-in that needs a server, an administrator or special hardware may be left undriven, and is then recorded.

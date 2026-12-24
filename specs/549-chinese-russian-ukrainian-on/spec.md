# Feature Specification: Chinese, Russian and Ukrainian switched on again

**Feature Branch**: `549-chinese-russian-ukrainian-on`
**Created**: 2026-12-24
**Status**: Draft
**Input**: User description: "Backlog item chinese-russian-and-ukrainian-are-switched-on-again (backlog/items/chinese-russian-and-ukrainian-are-switched-on-again/desc.md) - implement exactly what it describes." From backlog item chinese-russian-and-ukrainian-are-switched-on-again.

## Background (measured at 91f0775c1)

- Simplified Chinese, Russian and Ukrainian are `enabled = off` in `translations/languages.cfg` since feature 039; the reason (letters
  shown wrong in menus and other texts) is fixed by features 464 and 546.
- Against the English texts of a full build at HEAD each of them lacks about 1,370 of 8,839 texts: Chinese and Russian 1,369 (57,214
  characters), Ukrainian 1,394 (57,597). Two whole modules (Code Viewer, Git Client) are missing.
- Their older machine texts were made before the translation tool described the place of a text (feature 055 repeated them only for the
  languages that were on). They hold wrong meanings: the field *Host:* of the SFTP window is a talk-show host in Ukrainian.
- English texts that changed while the languages were off kept their old translation there.
- DeepL has 476,202 characters left.

## Clarifications

### Maintainer decisions

- Simplified Chinese, Russian and Ukrainian are switched on again: the missing translations are filled by DeepL, the program and the 21 shipped plug-ins are gone through in each of them, and what is found is fixed in this item (2026-12-24) - binding
- What DeepL does not cover is translated by Claude, codex and agy, always all three where possible, and the best translation is chosen (2026-12-24) - binding
- A language that does not pass stays off, with the reason in the closing report; the others are switched on (2026-12-24) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the same as every item planned with this batch (2026-12-24) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - the same as every item planned with this batch (2026-12-24) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for this batch set the same limits, so the run keeps them

### Session 2026-12-24

- Q: Are the older machine texts, made without a description of their place, kept? → A: no, they are translated again with the description, as feature 055 did for the languages that were on; the quota covers it (autonomous run: item, "what is found is fixed")
- Q: What happens to a translation whose English changed while the language was off? → A: it is translated again (autonomous run: rule, stop-rules 2.13 step 2)
- Q: Are texts translated by people changed? → A: only where one is wrong: another meaning than today's English, a lost letter, a placeholder, or a text cut in its window (autonomous run: conservative)
- Q: What does the program say about the origin of the languages? → A: nothing changes: Ukrainian names machine translation as its author, the credits of the Russian and Chinese translators stay; no start-up box (autonomous run: item, "stays true")
- Q: Which higher scaling is tested? → A: 150 %, and 200 % where the text of a dialog is measured (autonomous run: conservative)
- Q: "21 files" in Russian and Ukrainian takes the form of "1 file" (21 файл, 22 файла); the program picks the form by "up to 1 / up to 4 / more" and shows "21 файлов". Is that changed? → A: yes, the program picks the form by the rule of the language for these two; other languages keep theirs (autonomous run: item, "plural forms are right")
- Q: Does the installer offer the three languages, too? → A: Russian and Ukrainian, for which the installer tool brings its texts, are added to its languages; Chinese only if the tool brings them - Romanian is missing there for the same reason (autonomous run: item, conservative)
- Q: What do readers of the texts correct? → A: another meaning, a wrong or inconsistent term, a text left in English, a grammar error, a broken plural; style is left alone (autonomous run: conservative)
- Q: 386 texts of the shipped Czech translation (and hundreds in the other seven) have less room than they need. Whose work is that? → A: this item's:
  "if something is not right, solve it all now within this item, Czech too". What people translated keeps its meaning; a text is shortened only where
  no room can be made; defects of texts found on the way in a shipped language are corrected here too, whatever their severity (**the maintainer's
  decision of 2026-12-24**, `CLAUDE.local.md`; it replaces the first form of FR-014 and SC-006)
- Q: Which plug-ins count? → A: the 21 that are on in `plugins.cfg` (the maintainer's decision, item Decisions)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The program in my language (Priority: P1)

A user whose language is Chinese, Russian or Ukrainian installs the program. It offers the language, and every menu, dialog and message is
in it.

**Why this priority**: it is what the item asks for; today nobody can choose these languages.

**Independent Test**: a full build; the language chooser lists the three; the count of English texts left without a reason is zero.

**Acceptance Scenarios**:

1. **Given** a full build, **When** the language chooser opens, **Then** Chinese (Simplified), Russian and Ukrainian are listed and can be
   chosen.
2. **Given** one of them is chosen, **When** the user opens the menus, dialogs, settings and any of the 21 plug-ins, **Then** every text is
   in that language, except names and technical tokens that stay English in every language.
3. **Given** Windows shows one of these languages, **When** the program starts for the first time, **Then** it starts in it, as in the other shipped ones.

---

### User Story 2 - Texts are whole and readable (Priority: P1)

The letters are shown right whatever the language of Windows is, and no text is cut.

**Why this priority**: wrong letters are the reason the languages were switched off.

**Independent Test**: the windows of the program and the 21 plug-ins opened in each language under the system code pages 1250 and 1252, in
both themes, at 100 % and at a higher scaling; every dialog measured.

**Acceptance Scenarios**:

1. **Given** a Windows with code page 1250 or 1252, **When** any window is opened in one of the three languages, **Then** no letter is a `?`,
   an empty box or another letter.
2. **Given** any dialog in one of the three languages, **When** it opens, **Then** no text is cut and none overlaps its neighbour.
3. **Given** a place where the program chooses the font itself (menus, title, lists, bars, buttons painted by the program), **When** it shows
   Chinese, **Then** the letters are Chinese letters, not boxes.
4. **Given** a message built from parts (names, numbers, plurals), **When** it is shown, **Then** the parts are at their place and the text is whole.

---

### User Story 3 - The right words (Priority: P2)

The texts mean what the English ones mean, use the words of Windows in that language, and one thing has one name.

**Why this priority**: a wrong word on a button of a file manager can cost data; a clumsy one only looks bad.

**Independent Test**: every text of the three languages read against its English and its place; the findings pinned.

**Acceptance Scenarios**:

1. **Given** a text of any window, **When** it is read by itself in its place, **Then** its meaning is the one of the English text.
2. **Given** two texts about the same thing in one window, **When** they are read, **Then** they use the same term.
3. **Given** a menu or dialog, **When** its access keys are used, **Then** each leads to one item, and the shortcuts shown are the real ones.

---

### User Story 4 - The papers say what ships (Priority: P3)

Whoever reads the documentation learns the right number of languages.

**Independent Test**: search for the number and the names of shipped languages.

**Acceptance Scenarios**:

1. **Given** the README, the project rules, the architecture documents and the installer, **When** they name the shipped languages, **Then**
   they agree with the build.

### Edge Cases

- A translation that breaks a placeholder, an escape or a shortcut is never taken; the text is pinned by hand.
- DeepL's quota ends before all is translated: the rest is translated by the three other sources; no text stays English without a record.
- A text longer than the buffer the program copies it to: it is shown whole or the buffer is replaced; memory is never overrun.
- Plurals: Russian and Ukrainian have three forms; the program's plural rules must choose the right one.
- Chinese access keys: a Chinese text has no Latin letter; the key follows the text in brackets as in Windows, `文件(&F)`.
- A program updated from a version with eight languages keeps the language the user chose.
- One of the languages does not pass: it stays off and the closing report says why.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every text of every built module MUST have a translation in Chinese, Russian and Ukrainian; a text that stays English does so on
  purpose and is recorded.
- **FR-002**: Missing texts MUST be translated by the project's translation tool (DeepL, with the description of the place, formal register);
  texts DeepL does not cover MUST be translated by Claude, codex and agy and the best one taken, and the closing report counts them by source.
- **FR-003**: Older machine texts made without a description of their place, and translations whose English changed while the language was
  off, MUST be translated again.
- **FR-004**: Every new and older text of the three languages MUST be compared with its English in its place; wrong ones MUST be corrected by a
  recorded pin.
- **FR-005**: A chosen text MUST keep the placeholders, escapes, shortcut names and the number of access keys of the English one; within one menu
  or dialog access keys MUST NOT repeat where a free letter exists.
- **FR-006**: The three languages MUST be `enabled = on`; the full Debug and Release builds MUST build them; the chooser MUST offer them.
- **FR-007**: The windows of the program and of the 21 plug-ins MUST be opened in each language under code pages 1250 and 1252 and show no lost
  letter; in both themes; at 100 % and a higher scaling.
- **FR-008**: No text of a dialog MUST be cut or cross its neighbour in the three languages; where the free space does not suffice, the layout or
  the wording is changed.
- **FR-009**: No text of the three languages MUST overrun or be cut by a buffer of the program or a plug-in.
- **FR-010**: Where the program chooses a font itself, the font MUST show Chinese letters.
- **FR-011**: The plural forms of the three languages MUST be those of the language, also for 21, 22, 101 and similar numbers in Russian and Ukrainian.
- **FR-012**: What the program shows about the origin of a translation MUST stay true.
- **FR-013**: `README.md`, `CLAUDE.md`, the architecture documents, the comments of `languages.cfg` and the installer MUST name the shipped
  languages right.
- **FR-014**: The texts of the eight languages that ship today MUST have the room they need, too (FR-008 for all eleven languages): room is made by the
  layout first; a text is shortened only where no room can be made, and keeps the meaning people gave it. Nothing in their dialogs MUST be lost,
  covered, moved out of its dialog or out of its row; access keys MUST NOT repeat where they did not before. Defects of their texts found on the
  way MUST be corrected.

### Key Entities

- **Text**: an English text of a module with its place (dialog, menu, string), its translation in one language and the origin of it (people,
  machine, pinned).
- **Pin**: a text chosen by hand that the translation tool never replaces, with the reason.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 0 texts without a translation or a recorded reason in the three languages (before: about 1,370 in each).
- **SC-002**: 11 of 11 translated languages ship (before: 8), or the closing report names the one that does not and why.
- **SC-003**: 0 windows with a lost letter in the three languages under both code pages.
- **SC-004**: 0 dialog texts of the three languages (and of English) cut or crossing a neighbour.
- **SC-005**: 100 % of the texts read against their English; every wrong meaning found is corrected.
- **SC-006**: 0 dialog texts without room at 96, 120, 144 and 192 DPI in each of the eight shipped languages (before: 94 to 296 in each); 0 controls
  lost, covered, outside or in another order than before; every changed text is named by a pin.

## Assumptions

- Assumption (autonomous run): the reading of the texts is done by machine readers (Claude and the two helpers); a native speaker's
  opinion is not available and is not claimed anywhere.
- Assumption (autonomous run): real keyboard layouts (access keys on a Russian keyboard, an input method for Chinese) are a check for a person.
- Assumption (autonomous run): plug-ins that are off in `plugins.cfg` are not translated.

# Feature Specification: The language list shows every language by its own name

**Feature Branch**: `551-native-language-names`
**Created**: 2026-12-25
**Status**: Draft
**Input**: User description: "Backlog item the-language-list-shows-names-in-the-language-of-windows - implement exactly what it describes."
From backlog item the-language-list-shows-names-in-the-language-of-windows.

## Background (measured at 4285cec6e)

- The window *Select Language* and the *Language* page of the configuration take the name of a language from Windows, which answers in its own display
  language. On a Czech Windows all 11 shipped languages have Czech names in a program of any language.
- Windows also knows the name each language uses for itself. For the shipped languages: `čeština (Česko)`, `Deutsch (Deutschland)`, `français (France)`,
  `Nederlands (Nederland)`, `magyar (Magyarország)`, `română (România)`, `русский (Россия)`, `slovenčina (Slovensko)`, `中文(中国)`,
  `español (España, alfabetización internacional)`, `українська (Україна)`, `English (United States)`. Eight of them begin with a lower-case letter.
- The Spanish name is the longest; whether it fits the first column of the list has to be measured.

## Clarifications

### Maintainer decisions

- Show each language by its own native name (`LOCALE_SNATIVEDISPLAYNAME`), first letter upper case, in the language list and on the Regional page - a user finds their own language whatever the language of Windows or of the program (2026-12-25) - binding

### Session 2026-12-25

- Q: Does the order of the list change with the names? → A: no, it stays the order of the files (autonomous run: conservative)
- Q: Whose rules turn the first letter into a capital? → A: those of the language itself; writing without capitals stays as it is (autonomous run: item, *Approach*)
- Q: What if a name is wider than its column? → A: the column takes the room the longest name needs, no name is cut (autonomous run: item, *Expected* "fit their place")
- Q: What is shown when Windows does not know a language? → A: `?`, as before (autonomous run: conservative)
- Q: Do the language names of the ZIP self-extractor and of the PE Viewer change? → A: no, they name the language of a package or a resource (autonomous run: item, *Notes*)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Find one's own language in the list (Priority: P1)

A person whose Windows or program runs in a language they do not read opens the language list and recognises their own language, because it is written in it.

**Why this priority**: it is the purpose of the list.

**Independent Test**: open the list in an English and in a Czech program on a Czech Windows and read the names.

**Acceptance Scenarios**:

1. **Given** a Czech Windows and an English program, **When** the list is opened from the configuration, **Then** every shipped language has its own name with a
   capital first letter and none has a Czech name except Czech.
2. **Given** the program in any other language, **When** the list is opened, **Then** the names are the same.
3. **Given** a plug-in without the language of the program, **When** the list for that plug-in opens, **Then** its names are written the same way.
4. **Given** Light or Dark, **When** the list is shown, **Then** Cyrillic and Chinese names are readable and no name is cut.

### User Story 2 - The chosen language on the configuration page (Priority: P2)

The *Language* page shows the current language by the same name as the list.

**Independent Test**: open the page in several languages of the program and read the field.

**Acceptance Scenarios**:

1. **Given** the program in Russian, **When** the page is opened, **Then** the field reads `Русский (Россия)`.
2. **Given** another language chosen in the list, **When** the list closes with OK, **Then** the field shows the name just chosen.

### Edge Cases

- A language file of a third party with a language Windows does not know: `?`, the list still works.
- Chinese has no capitals: the name stays unchanged.
- A name that does not fit its buffer is not cut in the middle of a character; it counts as unknown.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The language list MUST show every language by the name it uses for itself, independent of the language of Windows and of the program.
- **FR-002**: The configuration page MUST show the same name as the list.
- **FR-003**: The first letter MUST be a capital by the rules of that language; the rest of the name stays as Windows gives it.
- **FR-004**: No name in the list or in the field may be cut; no horizontal scroll bar appears.
- **FR-005**: The choice made in the list, its order, the pre-selected row and the stored value MUST stay as they are.
- **FR-006**: No new text to translate, option, stored value or interface change.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 11 of 11 shipped languages have the expected own name in the list, in a program in English, Czech, Russian and Chinese.
- **SC-002**: 0 names cut in Light and in Dark; 0 empty boxes in place of letters.
- **SC-003**: The field of the configuration page equals the row of the list for each language tested.

## Assumptions

- Assumption (autonomous run): Windows 11 supplies the own names of all shipped languages; the program holds no table of names.
- Assumption (autonomous run): a Windows in another display language cannot be switched on this machine; the independence is tested by the display language of the calling thread.

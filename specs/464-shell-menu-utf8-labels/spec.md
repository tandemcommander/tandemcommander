# Feature Specification: Whole menu labels and readable UI text under the UTF-8 code page

**Feature Branch**: `464-shell-menu-utf8-labels`
**Created**: 2026-12-11
**Status**: Draft
**Input**: Backlog item `polozky-v-kontextove-nabidce-jsou-orezane` (GitHub issue #40, "Položky v kontextové
nabídce jsou ořezané"), with the reporter's comment of 2026-12-11 and the maintainer's request for this run
(maximum care: independent analysis first, several independent test and review rounds, Windows Sandbox with
the system-wide UTF-8 setting and other code pages). From backlog item polozky-v-kontextove-nabidce-jsou-orezane.

## How to read this specification

- **The Windows setting.** *Beta: Use Unicode UTF-8 for worldwide language support* makes UTF-8 (code page
  65001) the "ANSI code page" of every program. Windows asks for a restart after the setting is changed.
- **Three states were measured** (fix-log, *Measurements before*):
  1. **UTF-8 on, Windows restarted** (the setting fully active). The shell's items copied into the program's
     menus lose one character from their end for every accented letter ("Otevřít" → "Otevř", "Otevřít v
     Terminálu" → "Otevřít v Termin", "Kopírovat" → "Kopírova", the shortcut column "Ctrl+D" → "Ct"). The same
     happens to the FTP plug-in's drop-down menus and to the menus of the Code Viewer and Markdown Viewer in
     the Dark theme. The copyright sign "©" shows as a replacement character "�" in About boxes, the splash and
     the Plugins Manager.
  2. **UTF-8 switched on while the program runs, Windows not yet restarted.** The running program's own texts
     drawn by its code - the main menu ("Poíkazy" for "Příkazy"), menu popups ("Zmìnit jednotku"), panel
     column headers ("Èas"), the bottom key bar ("Poejmenovat") - show wrong letters; file names stay right.
     This is the reporter's second symptom ("the accented letters of the main menu are replaced").
  3. **UTF-8 off (code page 1250, 1252, or a DBCS code page such as 932).** Everything is right today and must
     stay exactly as it is.
- **What does not change.** Which items the menus contain, what a command does, the menu layout, fonts,
  colours, keyboard access keys, the stored configuration, the plug-in interface, translations (no new UI
  strings).

## Clarifications

### Session 2026-12-11

### Maintainer decisions

The item has no `## Decisions` section; none.

- Q: Is the reporter's second symptom (main menu letters replaced after a restart of the program) part of this
  feature? → A: yes - the maintainer asked for it in the request for this run; it was reproduced in the state
  "UTF-8 switched on, Windows not restarted" (measurement row 4) and is fixed by drawing the program's text
  with the wide text functions (autonomous run: item - the maintainer's request for this run)
- Q: Which findings of the analysis are fixed here? → A: those of severity 5 or less on the way (stop-rules
  rule 11): the FTP plug-in's menus (same code), the Code / Markdown Viewer Dark menus, the copyright sign, the
  string loader's end-of-buffer check, the program's own text drawn with code-page functions; the unterminated
  reads of window text into small buffers under UTF-8 (a possible read past a buffer, severity 7) go to the
  Inbox as their own item (autonomous run: rule - stop-rules rule 11)
- Q: How is a label of unknown origin decoded for drawing when it is not valid UTF-8? → A: with the program's
  ANSI code page (the same code page Windows used to give it the text) and drawn with the wide functions;
  text known to be in the ANSI code page (the program's own strings) is decoded with the ANSI code page
  directly; text that is valid UTF-8 where the menus already prefer UTF-8 keeps that rule (autonomous run:
  rule - feature 063's tooltip rule, feature 010's menu rule)
- Q: What does the copyright sign become when it cannot be shown in the ANSI code page? → A: the sign "©" is
  shown wherever the screen can show it (UTF-8 and every code page that has it); the stored copyright text of
  a plug-in stays the same text (autonomous run: conservative - keep the visible text)
- Q: Is a per-process UTF-8 manifest a faithful stand-in for the system-wide setting? → A: no - measured: the
  drawing functions behave differently; the per-process copy is used for the menu text reads (same behaviour
  measured), Windows Sandbox with the real system-wide setting (and the not-yet-restarted state) is the
  authoritative check of what users see (autonomous run: measured)
- Q: Which own-drawn texts does FR-005 cover? → A: every place in the core that draws the program's UI text
  (its own strings, menu labels, column names, message and button texts) with a code-page drawing function;
  not the internal viewer's display of a file's content (that text is the file's bytes in the code page the
  user chose for it, a separate subject), not drawing calls without text (background fills) (autonomous run:
  item + rule - FR-005's purpose; conservative for content)
- Q: What is shown where the copyright sign must pass through a code-page-only path and the ANSI code page has
  no "©" (e.g. 932)? → A: the same as today for that code page (no change of behaviour on code pages other
  than UTF-8); under UTF-8 the sign is "©" (autonomous run: conservative)
- Q: Plug-ins draw some own texts with code-page functions too; in the "switched, not restarted" state those
  may show wrong letters. Are they fixed here? → A: only the plug-in menus named in the item's scope (the
  Dark menus of the Code and Markdown Viewers) and the copyright sign; other plug-in drawing in the
  not-restarted state is recorded as one Inbox item (severity 2, it lasts until Windows restarts) (autonomous
  run: conservative - keeps the feature to the menus and the core)
- Q: Does converting text for every paint cost noticeable time? → A: no target beyond "no visible slowdown":
  the texts are short; the menus convert once per popup build or paint as they already do for UTF-8 labels
  (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The context menus show the shell's items whole under UTF-8 (Priority: P1)

A user with the UTF-8 setting on (Windows restarted) right-clicks a file, a folder or the empty panel area,
opens the drive menu, the *New* submenu, the Find results' menu or the folder menu. Every item the Windows
shell adds - "Otevřít", "Otevřít v Terminálu", "Kopírovat jako cestu", "Vytvořit zástupce", "Nový" with its
submenu arrow - reads whole, with its shortcut column.

**Why this priority**: the reported defect (GitHub #40).

**Independent Test**: open the panel context menu of a file and the folder menu with the UTF-8 setting on and
with it off: the popups look the same, letter for letter.

**Acceptance Scenarios**:

1. **Given** the UTF-8 setting on (restarted), **When** the user opens the context menu of a file, **Then**
   every shell item's label and shortcut is whole and identical to the label shown with the setting off.
2. **Given** the empty panel area's menu (the "open"/"explore" items copied into the program's menu), **When**
   it opens under UTF-8, **Then** "Otevřít" reads "Otevřít" (not "Otev").
3. **Given** a shell extension whose label holds characters outside the ANSI code page (e.g. Japanese or an
   emoji) on a system with code page 1250, **When** the menu opens, **Then** those characters are shown, not
   "?".
4. **Given** a label longer than any fixed buffer the program used before (e.g. 3000 characters), **When** the
   menu opens, **Then** the label is not cut by the program.

---

### User Story 2 - The FTP plug-in and the viewers' Dark menus show whole labels (Priority: P2)

The FTP plug-in's drop-down menus (in its dialogs) and the menus of the Code Viewer and the Markdown Viewer in
the Dark theme read whole under UTF-8 ("&Pokračovat", "&Zavřít\tEsc", "Najít &další\tF3").

**Why this priority**: the same defect in plug-ins shipped by default.

**Independent Test**: open the viewer's File menu in the Dark theme with the UTF-8 setting on and off.

**Acceptance Scenarios**:

1. **Given** UTF-8 on, **When** the Code Viewer's menu bar opens in Dark, **Then** every label and shortcut is
   whole; the access key of an item with an accented access letter works.
2. **Given** UTF-8 on, **When** an FTP dialog's drop-down menu opens, **Then** its labels are whole.

---

### User Story 3 - The program's own texts stay readable right after the setting is switched (Priority: P2)

A user switches the UTF-8 setting on while the program runs (or the program starts before Windows was
restarted). The main menu, its popups, the panel column headers, the bottom key bar, the program's message
boxes and its other own-drawn texts keep their right letters.

**Why this priority**: the reporter's second symptom; also every user who has the program open while
changing the setting.

**Independent Test**: in Windows Sandbox, start the program, switch the code page in the registry, open the
menus and capture the main window; compare with the captures made before the switch.

**Acceptance Scenarios**:

1. **Given** the program running when the setting is switched, **When** the user opens the main menu,
   **Then** "Příkazy", "Změnit jednotku", "Přejít" read right.
2. **Given** the same state, **When** the panel is drawn, **Then** the headers "Přípona", "Čas" and the
   bottom bar "Přejmenovat" read right.

---

### User Story 4 - The copyright sign shows as "©" (Priority: P3)

Under UTF-8 the About box of the program and of each shipped plug-in, the splash screen and the Plugins
Manager show "Copyright © …", not "Copyright � …".

**Why this priority**: cosmetic, but on every About box.

**Independent Test**: open the About box of a plug-in under UTF-8 and under 1250.

**Acceptance Scenarios**:

1. **Given** UTF-8 on, **When** the user opens Help > About or a plug-in's About, **Then** the sign is "©".
2. **Given** code page 1250, **When** the same boxes open, **Then** they look as before.

---

### User Story 5 - Nothing changes without UTF-8 (Priority: P1)

A user with code page 1250 (or 1252, or 932) sees every menu, header, bar and box exactly as before.

**Why this priority**: the program's default users; the change must not cost them anything.

**Independent Test**: captures of the menus, headers and bottom bar before and after the change, both with
code page 1250, are identical.

**Acceptance Scenarios**:

1. **Given** code page 1250, **When** the same captures are taken on the build before and after, **Then**
   they are identical pixel for pixel (apart from times shown).

---

### Edge Cases

- A shell item with an empty label, a separator, an owner-drawn item or a bitmap item: copied as before (no
  text read where there is none).
- A label of exactly the length the old fixed buffer held (2047 bytes) and one much longer: whole.
- An item whose text cannot be read (Windows refuses): the menu still opens; the item keeps an empty label
  rather than a wrong one (as before for a failed read).
- A label containing an unpaired surrogate: shown as the font's missing-glyph mark, never cut (WTF-8 rule).
- The access key "&" followed by an accented letter in a copied item: still works (the popup's wide mnemonic
  rule, features 237 / 256).
- The program's text that happens to be valid UTF-8 under code page 1250 (e.g. Romanian "Ăş"): drawn as
  before where the program's own strings are concerned (no new UTF-8 guess applied to them).
- The string loader's ring buffer: a long string whose last character does not fit at the end of the buffer is
  loaded again at the start, whole.
- The panel header measures the text it draws (the sort arrow and the "Ext" part are placed after it): the
  measure and the drawing use the same text and the same function.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Menus the program builds from a Windows menu (the shell context menus, the drive menu, the
  *New* submenu, the Find results' menu, the archive menu, the plug-ins' template menus) MUST show every item
  label whole, under any ANSI code page, without a length limit of the program's own.
- **FR-002**: The empty panel area's menu MUST copy the shell's "open"/"explore" items without losing
  characters.
- **FR-003**: Labels copied from Windows menus MUST keep characters outside the ANSI code page.
- **FR-004**: The Code Viewer's and the Markdown Viewer's Dark menus MUST read, measure and draw labels whole
  under any ANSI code page and match access keys with accented letters.
- **FR-005**: Text the program draws itself (main menu bar, popups, panel headers, bottom key bar, message
  boxes, owner-drawn buttons and the other own-drawn texts found by the inventory) MUST be decoded with the
  program's ANSI code page (or as UTF-8 where it is UTF-8) and drawn so that the result does not depend on how
  the drawing functions map code pages.
- **FR-006**: The copyright sign MUST show as "©" under UTF-8 in the program's and the shipped plug-ins'
  About boxes, the splash and the Plugins Manager; under code page 1250 they MUST look as before.
- **FR-007**: The string loader MUST NOT return a string cut at the end of its ring buffer, also when the last
  character is a multi-byte one.
- **FR-008**: With code page 1250, 1252 or 932 every menu, header, bar and box MUST look exactly as before.
- **FR-009**: The unterminated window-text reads under UTF-8 (severity 7) MUST be recorded as an Inbox item,
  not changed here.
- **FR-010**: The release checklist MUST get a person check on a real machine with the system-wide setting.

### Key Entities

- **Menu item label**: the text of one menu item, with an optional access key ("&") and an optional
  shortcut column after a tab; its encoding (ANSI code page or UTF-8) decides how it is decoded for drawing.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In Windows Sandbox with the system-wide UTF-8 setting, captures of the panel context menu, the
  folder menu and the *New* submenu are identical to the captures made with code page 1250 (before: 10+ cut
  labels).
- **SC-002**: On the host, a copy of the program with a per-process UTF-8 manifest shows the same context
  menus and main menu as the program without it (menu text reads; before: cut).
- **SC-003**: In the Sandbox state "switched, not restarted", the main menu, its popups, the panel headers and
  the bottom bar are identical to the captures before the switch (before: wrong letters).
- **SC-004**: With code page 1250, the captures of the build after the change equal those of the build
  before (no regression) - except the surfaces the classification found already wrong for non-ASCII file names
  (the name layout of the Icons / Thumbnails / Tiles views and the quick-rename field width), which now follow
  the measured wide text.
- **SC-005**: The negative control (the build before) fails SC-001 to SC-003 on the same probes.
- **SC-006**: The pure rules have unit checks that pass under code page 1250 and under a UTF-8 copy of the
  test program.

## Assumptions

- Assumption (autonomous run): the reporter's "�" in the main menu is the state "switched, not restarted"
  (measured); a stable system-wide UTF-8 state showed the main menu right in every configuration tried.
- Assumption (autonomous run): DBCS (932) is checked by the per-process manifest `ja-JP` for the menu reads
  only (the drawing functions follow the system code page there); a real Japanese-locale machine is a person
  step only if the change could differ there.
- Assumption (autonomous run): plug-ins' own drawing with code-page functions in the "not restarted" state is
  outside this feature where it does not go through the core (recorded in the fix-log and the Inbox if found).
- The Windows Sandbox (wsb CLI) is available on the measuring machine; its window runs on the hidden desktop.

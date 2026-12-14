# Feature Specification: UnCAB - unsafe member and next-cabinet names

**Feature Branch**: `479-uncab-dotdot-name`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item uncab-a-member-named-with-dotdot-is-extracted-outside-target - implement exactly what it describes." From backlog item uncab-a-member-named-with-dotdot-is-extracted-outside-target.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Unpacking a downloaded cabinet never writes outside the chosen folder (Priority: P1)

A user downloads a `.cab` file and unpacks it (Unpack, Alt+F9, or opens it in the panel and copies its
files with F5). Whoever made the cabinet chose the stored member names. A name such as
`..\..\Startup\run.bat` must not place a file two folders above the target; `a.txt:s` must not hide data
in an NTFS stream of `a.txt`; `CON` or `t.txt.` must not create files that Windows programs cannot open.

**Why this priority**: it is the security defect of the item (analysis TC-SEC-002, severity 8): the UnCAB
plug-in is shipped and on by default, and unpacking an untrusted file is its normal use.

**Independent Test**: crafted cabinets unpacked by both routes on the hidden desktop; every file lands
inside the target under a safe name; nothing is written outside it; no stream is created.

**Acceptance Scenarios**:

1. **Given** a cabinet holding `..\..\esc.txt`, `sub\..\..\up.txt` and `c.txt`, **When** the user unpacks it
   into a folder with Alt+F9, **Then** the folder holds `esc.txt`, `sub\up.txt` and `c.txt` and nothing is
   written outside it, without any window.
2. **Given** the same cabinet opened in the panel, **When** the user selects all and copies (F5) to a folder,
   **Then** the result is the same as in scenario 1.
3. **Given** a cabinet holding `a.txt`, `a.txt:s`, `c.txt`, **When** it is unpacked, **Then** the target holds
   `a.txt`, `a.txt_s`, `c.txt` and `a.txt` has no extra stream.
4. **Given** a cabinet holding `CON`, `x\nul.txt`, `t.txt.`, **When** it is unpacked, **Then** they are
   written as `_CON`, `x\_nul.txt`, `t.txt_`.
5. **Given** a cabinet holding `C:\drv.txt` and `\root.txt`, **When** it is unpacked, **Then** they are
   written as `drv.txt` and `root.txt` inside the target, without an error window.
6. **Given** a cabinet whose names are all ordinary, **When** it is listed and unpacked, **Then** nothing
   changes compared with before (names byte for byte the same).

---

### User Story 2 - A cabinet naming its next volume by a path is refused with a message (Priority: P2)

A multi-volume cabinet set names the next cabinet (and the disk that holds it) in its header. That name is
appended to the folder of the current cabinet to find the next volume. A name with a path in it
(`..\evil.cab`, `sub\x.cab`, `C:x.cab`) points somewhere else.

**Why this priority**: read-only and, measured, the `..` form is not even opened at HEAD; the item asks for
it, and a clear message replaces the confusing "Unable to create or open file" box.

**Independent Test**: a crafted first cabinet whose header names `..\evil.cab` (a valid second cabinet
lying there) and one whose header names disk `..\D2`; unpacking and opening each shows one message naming
the problem; nothing is extracted; a valid set still works.

**Acceptance Scenarios**:

1. **Given** a first cabinet whose next cabinet is named `..\evil.cab`, **When** the user unpacks it,
   **Then** one message says the cabinet names its next volume otherwise than by a plain file name, the
   cabinet is refused and nothing is extracted.
2. **Given** the same cabinet, **When** the user opens it in the panel, **Then** the same message is shown
   and the panel stays where it was.
3. **Given** a first cabinet whose next disk is named `..\D2`, **When** it is unpacked, **Then** it is
   refused with the same message.
4. **Given** a valid two-cabinet set (a fixture, and a real set made by Windows' `makecab`), **When** the
   first cabinet is unpacked or opened, **Then** every file of the set is extracted / listed with no window.

### Edge Cases

- A member name that cleaning makes longer (a `_` before device-name components) still fits: the buffers
  that hold a cleaned name have room for the growth, so a listed name can also be viewed (F3) and unpacked.
- Two stored names that clean to the same name (`a.txt:s` and `a.txt_s`) meet the existing Overwrite
  question - nothing is lost silently.
- A next-cabinet name that is empty means "no next cabinet" - not refused.
- A next-cabinet name made only of dots and spaces (`..`, `. .`) names a folder, never a file - refused.
- A code-page next-cabinet name whose stored bytes are read as UTF-8 by the file-open path and as the code
  page by the plug-in: both readings are checked.
- A file that continues into the next volume (FDI asks for the next cabinet itself, by the header's name):
  the name is checked there too before FDI opens it.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every member name of a cabinet MUST be made safe by the project's archive-name rule (feature 087:
  drive, UNC and leading separators removed, `.` and `..` components dropped, `:` `<` `>` `"` `|` `?` `*` and
  control characters replaced by `_`, trailing dots / spaces replaced by `_`, device names prefixed by `_`)
  right where the name is decoded, so that the listing, the matching of the user's selection, the progress
  text and the extraction all use the same safe name.
- **FR-002**: The extraction MUST write only below the chosen target folder (the name it appends is the safe
  name of FR-001 - the second application point the item names, the security boundary).
- **FR-003**: A name already safe MUST stay byte for byte the same (no change for ordinary cabinets).
- **FR-004**: Whenever a next cabinet is named, the next-cabinet name of every cabinet header MUST be accepted
  only as a plain file name - non-empty, without `\`, `/` or `:`, not made only of dots and spaces - and the
  next-disk name only when it is empty or such a plain name (review 1: makecab writes an empty label);
  otherwise the cabinet MUST be refused with a message saying so (a new UI string,
  translated for every enabled language).
- **FR-005**: The same check MUST guard the point where the decompressor asks for the next cabinet itself
  (a file continued into the next volume), before it opens it.
- **FR-006**: A valid cabinet set MUST keep working: every file of a two-cabinet set and of a `makecab` set
  extracts and lists as before.
- **FR-007**: A cleaned name longer than the stored one MUST NOT be cut or refused for lack of buffer room
  anywhere a listed name is used (unpack, view one file).
- **FR-008**: The pure rule of FR-004 MUST be a header-only function with `saltests` checks.

### Key Entities

- **Member name**: the stored name of a file in the cabinet (code page or UTF-8), decoded to UTF-8, then made
  safe; the panel and every operation see only the safe form.
- **Next-cabinet / next-disk name**: two strings of a cabinet header naming the following volume of a set;
  used to build a path next to the current cabinet (cabinet) and shown in the next-volume dialog (disk).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Of the 9 probe rows that fail on the build before the change (escape by Unpack and by F5,
  streams by both routes, device names, drive names, the unsafe next cabinet / disk on unpack and on open),
  all pass after it; the 3 control rows (valid sets, open a valid set) pass before and after.
- **SC-002**: 0 files are written outside the target folder in every probe row.
- **SC-003**: The pure next-name rule is covered by `saltests` checks that fail when the rule is disabled
  (negative control).
- **SC-004**: An ordinary cabinet's listing and extraction are unchanged (control rows; the rule leaves a
  safe name byte for byte).

## Assumptions

- Assumption (autonomous run): the cleaning rule is the existing `SalArcCleanItemPath` of feature 087 (as the
  item's *Expected* names it), not a new rule; its result for a `..` component is to drop it (no climbing).
- Assumption (autonomous run): a cabinet whose header names an unsafe next volume is refused as a whole (as the
  existing refusal of a too long next name already does), not partly extracted.
- The UnCAB plug-in is `on` in `plugins.cfg` (shipped, default), so the defect is reachable with the default
  configuration.
- Scope: names only. The silent failure on a refused (undecodable) member name is the related item
  `uncab-a-cabinet-whose-entry-name-is-refused-fails-without` and stays out of scope.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-14

- Q: When a cabinet header names an unsafe next volume, is the whole cabinet refused or are its own files still extracted? → A: the whole cabinet is refused with the message, as the existing refusal of a too long next name does (no partial extraction, no guessed set end) (autonomous run: conservative)
- Q: The next-disk name is only shown in the next-volume dialog, never used as a path - is it still checked? → A: yes, as the item's *Expected* says, but only when a next cabinet is named (an empty next cabinet means the set ends and the disk name is unused) (autonomous run: item)
- Q: Does the refusal message quote the offending name? → A: no - a fixed sentence without a format argument (the name is attacker-chosen and may not be printable); the related item about naming refused entries stays separate (autonomous run: conservative)
- Q: Is a `..` component of a member name resolved (climbing inside the cabinet) or dropped? → A: dropped, by the existing rule `SalArcCleanItemPath` of feature 087 that the item names: `sub\..\..\up.txt` -> `sub\up.txt` (autonomous run: item)
- Q: Which reading of a next-cabinet name is checked - the decoded one or the stored bytes? → A: both: the decoded (code page) name the plug-in uses and, when the stored bytes are valid UTF-8 (WTF-8), those bytes as the file-open path reads them (autonomous run: conservative)

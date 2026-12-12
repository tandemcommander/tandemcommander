# Feature Specification: Window-text reads whole or refused under every code page

**Feature Branch**: `465-window-text-reads`
**Created**: 2026-12-12
**Status**: Draft
**Input**: User description: "Backlog item under-the-utf-8-code-page-a-window-text-reads-into-small - implement exactly what it describes (full input: the item's Problem, Evidence, Expected and the measurement at cedc5217)." From backlog item under-the-utf-8-code-page-a-window-text-reads-into-small.

## Background

When Windows runs with the ANSI code page UTF-8 (65001) - Windows' *Beta: Use Unicode UTF-8 for
worldwide language support*, or a program copy whose manifest asks for it - a letter outside ASCII
takes 2 to 4 bytes in the code page. The program and its plug-ins read many text fields through the
code-page form of the Windows calls into buffers sized in characters. When the text needs more
bytes than the buffer holds, Windows fills the buffer to the last byte and leaves it without an end
mark; the program then reads (and sometimes copies or writes) past the buffer.

Measured at cedc5217 (Debug x64, probe on the hidden desktop): setting a Master Password of 100
Czech letters (Configuration > Security) closes the program with an access violation under the
UTF-8 code page; the same password works under code page 1250. Two read-only inventories found 60
such reads in the core and 55 in the plug-ins that are built, among them packer settings stored as
garbage, numeric fields upper-cased past their buffer, and write overflows in the FTP, ZIP and
PictView plug-ins.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The Master Password works or is refused, whatever the code page (Priority: P1)

A user on a system with the UTF-8 code page sets a Master Password with accented or non-Latin
letters. The program either accepts it and later accepts the same password again, or tells the user
that the password is too long. It never closes, never stores a different password than the one
typed, and never locks the user out of the passwords it protects.

**Why this priority**: the measured crash; a garbage Master Password locks the stored FTP
passwords for good (data loss) and is a security defect.

**Independent Test**: the probe's master password rows on the UTF-8 manifest copy and on the plain
program: set, then remove with the same text.

**Acceptance Scenarios**:

1. **Given** the UTF-8 code page, **When** the user sets a Master Password of 100 Czech letters (200
   bytes), **Then** the program refuses it with a message that it is too long, keeps the dialog
   open, and stores nothing.
2. **Given** any code page, **When** the user sets a Master Password whose code-page form fits, and
   later enters it to remove it, **Then** the removal accepts it.
3. **Given** a Master Password set by an earlier version (its code-page bytes as that version read
   them), **When** the user types the same text, **Then** it is accepted (no user is locked out).

---

### User Story 2 - Settings and typed values are stored whole or refused (Priority: P1)

A user types a long value with accented or non-Latin letters into a field (packer and unpacker
commands, an info-line format, a size or speed limit, a number field, an FTP server type column, a
ZIP self-extractor text, a search text, ...). The value is either used and stored exactly as typed,
or refused with a message and the field kept as typed - never stored with garbage after it, never a
crash.

**Why this priority**: the same defect at every other field; garbage is written into the
configuration and into self-extracting archives.

**Independent Test**: probe rows that type 2- to 4-byte letters up to the field's limit into
reachable fields under the UTF-8 manifest copy, then check what was stored.

**Acceptance Scenarios**:

1. **Given** the UTF-8 code page, **When** the user fills a field up to its character limit with
   letters of 2-4 bytes and confirms, **Then** the stored value equals the typed text, or the dialog
   refuses and stays open.
2. **Given** a number field, **When** the user types non-digit letters up to its limit, **Then**
   the program reports an invalid number (as for any other wrong character) and never reads past
   its buffer.

---

### User Story 3 - Labels the program reads back stay whole (Priority: P2)

Some dialogs read back their own labels (button texts, captions, format strings from the language
module) into fixed buffers. Under the UTF-8 code page a translated label is longer in bytes. These
reads are always terminated, and the text is whole when it fits.

**Why this priority**: not driven by typed text, but translations make the labels longer in bytes;
an unterminated format string can crash.

**Independent Test**: saltests of the shared read rule; reading by review.

**Acceptance Scenarios**:

1. **Given** any code page and any label, **When** the program reads it into its buffer, **Then**
   the buffer holds a terminated text that ends at a whole letter.

### Edge Cases

- A text that fits the buffer exactly (its code-page form plus the end mark): accepted whole.
- A text one byte longer than the buffer: refused (or read whole into a larger buffer) - never cut
  in the middle of a letter.
- Surrogate pairs (emoji, 4 bytes in UTF-8) and 3-byte letters (CJK, the euro sign).
- Code pages with 1-byte letters (1250, 1252): behaviour as before for every text that fitted before.
- A page that stores its fields on every keystroke (the packer / unpacker settings): a field that
  is not whole is refused when the page is validated (OK, leaving the page), the field kept as typed
  (feature 251's pattern); between keystrokes the stored copy is terminated and ends at a whole letter.
- Not enough memory for the wide copy: the read gives an empty, terminated text (refused where
  the caller refuses), never a code-page read into the fixed buffer.
- The Master Password entered (not set) longer than 127 bytes in the code page: compared as the
  earlier versions read it (the first whole letters fitting 127 bytes), so no stored password is lost.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Under every ANSI code page, every window-text read of the core and of the built
  plug-ins into a fixed buffer MUST leave the buffer terminated, ending at a whole letter.
- **FR-002**: A read of text typed by the user MUST give the whole text, or the program MUST refuse
  it (message, the dialog stays open, the field keeps the typed text) - it MUST never use or store a
  cut text silently, except where FR-005 keeps an earlier version's reading for compatibility.
- **FR-003**: Where the text is UTF-8 in the program, the read MUST go through the wide form of the
  text and convert it to UTF-8 (WTF-8 for a lone surrogate).
- **FR-004**: Where the consumer needs code-page bytes (the Master Password, plug-in data kept in
  the code page, the ZIP self-extractor), the read MUST go through the wide form and convert it to
  the code page, giving the same bytes as the code-page read gave for every text that fitted.
- **FR-005**: The Master Password MUST keep its code-page bytes (existing verifiers stay valid). A
  new Master Password whose code-page form is longer than 127 bytes MUST be refused with a message;
  an entered one MUST be read as the earlier versions read it when it fitted (its first whole
  letters within 127 bytes), so a password that worked before still works.
- **FR-006**: Number fields MUST read their whole text, so that a non-digit letter is reported as an
  invalid number, never parsed past the buffer.
- **FR-007**: The rule that turns UTF-16 text into a code-page buffer (whole or cut at a whole
  letter, always terminated, telling whether it was whole) MUST be one shared, header-only rule with
  `saltests` checks for code pages 1250, 932 and 65001.
- **FR-008**: The existing fallbacks that read code-page text when memory for the wide copy is
  missing MUST no longer leave the buffer unterminated.
- **FR-009**: A probe with the UTF-8 manifest copy MUST type texts of 2-4-byte letters up to the
  limit of each reachable field it drives and show the stored value whole or refused.
- **FR-010**: Code that is not built or shipped - plug-ins that are off in `plugins.cfg`, the ZIP
  self-extractor stub `selfextr`, the translator tool `src/translator`, the installer sources
  `src/setup` - is out of scope; its sites are listed in `fix-log.md` only.

### Key Entities

- **Window-text read**: a site that copies a control's or window's text into a fixed buffer; its
  kind (user text / label / number), its encoding in the program (UTF-8 / code page), its buffer
  size and the field's limit.
- **Master Password bytes**: the code-page form of the typed password, at most 127 bytes, from which
  the AES key and the verifier are derived.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The master password probe rows pass on the UTF-8 manifest copy (0 crashes; every
  password either set and accepted back, or refused as too long) and on the plain program.
- **SC-002**: Every code-page window-text read of the core and the built plug-ins listed in the
  inventory is either changed or recorded as safe with a reason in `fix-log.md` (0 sites left
  unexplained).
- **SC-003**: Every probe row of a reachable user field shows the typed text stored whole or
  refused; no row shows a stored value that differs from the typed text.
- **SC-004**: `saltests` covers the shared rule (whole, exact fit, one byte over, cut at a whole
  letter, surrogate pairs, empty buffer) in three code pages, 0 failed.

## Clarifications

### Session 2026-12-12

- Q: How is a cut avoided in fields whose buffer is fixed by a stored format? → A: the field's whole
  text is measured first and refused when its form does not fit; where the buffer is local, it is
  sized for the longest text the field accepts (3 bytes per UTF-16 unit plus the end mark) so the
  text is always whole (autonomous run: rule - CLAUDE.md "a path or name is never cut - refuse or
  use a heap buffer").
- Q: The Master Password longer than its 127-byte limit? → A: a new one is refused with a new message;
  an entered one is read as before (the first whole letters within 127 bytes) - refusing it would
  lock out users whose earlier version cut it the same way (autonomous run: conservative).
- Q: Which message does a refusal show? → A: an existing message of the module when one says the
  same (`IDS_TOOLONGPATH` "The path specified is too long." for paths, feature 251; a plug-in's own
  "too long" text if it has one); otherwise one new string per module, translated by the run's
  `.slt` refresh (autonomous run: rule - CLAUDE.md "use free slots in an existing string bundle").
- Q: Is the ZIP self-extractor stub (`selfextr`, a separate program built with the ZIP plug-in and
  shipped inside every self-extracting archive) in scope? → A: no - its standalone `selfextr.vcxproj`
  is not built by `build.cmd` (it does not build here, D8003) and no `.sfx` ships (feature 379); its
  reads are listed in `fix-log.md` only. The ZIP plug-in's own dialogs that write the self-extractor
  settings are in scope (autonomous run: rule - stop-rules rule 11, code not built or shipped).
- Q: A Master Password with letters outside the code page (CJK typed under 1250 becomes `?`)? →
  A: unchanged here - it is not a window-text read defect; recorded as an Inbox finding if its
  severity is 6 or more (autonomous run: conservative, stop-rules rule 11).
- Q: Text set by the program that can never exceed its buffer (labels, captions)? → A: read with the
  same always-terminated rule, no refusal message; a cut can only happen with a translation longer
  than the buffer, which then ends at a whole letter (autonomous run: conservative).

### Maintainer decisions

- none (the item has no `## Decisions` section)

## Assumptions

- Assumption (autonomous run): the process code page is what `GetACP()` reports; the per-process
  manifest copy is the probe's stand-in for Windows' system-wide UTF-8 setting (as in feature 464).
- Assumption (autonomous run): text that the program sets itself and that is far shorter than its
  buffer (labels) is made terminated and whole-when-fitting, without a refusal message.
- Assumption (autonomous run): a new UI string (the Master Password refusal, and plug-in refusals
  where no existing message fits) is added with the two-stage `.slt` refresh of the run.
- Assumption (autonomous run): settings the program keeps in the code page (packer commands) keep
  their current encoding; only the read is made whole or refused.

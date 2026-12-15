# Feature Specification: NRG audio track names made UTF-8 and safe

**Feature Branch**: `499-nrg-audio-names`
**Created**: 2026-12-15
**Status**: Draft
**Input**: User description: "Backlog item iso-plug-in-nrg-audio-track-names-are-listed-without - implement exactly what it describes." From backlog item iso-plug-in-nrg-audio-track-names-are-listed-without.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - An audio track's CD-Text title is listed as a safe name (Priority: P1)

A user opens a Nero disc image (`.nrg`) whose audio tracks carry CD-Text titles. The ISO plug-in lists
each audio track as `NN <title>`. Today the title's bytes are listed exactly as stored: a title
`..\..\X` is listed as `01 ..\..\X` and a title `a:b|c` as `02 a:b|c` - characters no Windows file
name may hold, shown in the panel and in the Copy / Unpack questions. After the change every such
character is replaced by `_`, a trailing dot or space becomes `_`, as for every other name the ISO
plug-in lists since feature 327.

**Why this priority**: the core's rule is that a listed name is a safe item name (feature 087); this
reader is the last one of the ISO plug-in that does not follow it.

**Independent Test**: open a crafted NRG image whose track titles are `..\..\X` and `a:b|c`, focus
each track and choose Copy: the question names `01 .._.._X` and `02 a_b_c`.

**Acceptance Scenarios**:

1. **Given** an NRG image whose first track's CD-Text title is `..\..\X`, **When** the user opens it
   and copies that track, **Then** the copy question names `01 .._.._X` and extraction is refused as
   before ("Audio tracks cannot be extracted").
2. **Given** a title `a:b|c`, **When** listed, **Then** the name is `02 a_b_c`.
3. **Given** plain ASCII titles (`One`, `Two`), **When** listed, **Then** the names are `01 One`,
   `02 Two` exactly as before.

---

### User Story 2 - A Latin-1 CD-Text title is listed as the right characters in UTF-8 (Priority: P1)

CD-Text's default character set is ISO 8859-1. A title `na<EF>ve.` (Latin-1 `naïve.`) is listed today
as invalid UTF-8; the core then shows it through the system code page (code page 1250: `naďve.`),
and the name breaks the core's UTF-8 / WTF-8 rule for names. After the change the title is converted
from ISO 8859-1 to UTF-8 and made safe: `02 naïve_`.

**Why this priority**: wrong characters in names and an invalid UTF-8 name inside the core.

**Independent Test**: open a crafted NRG image whose titles are Latin-1 `Caf<E9>` and `na<EF>ve.`:
the copy questions name `01 Café` and `02 naïve_`.

**Acceptance Scenarios**:

1. **Given** a title holding bytes that are not valid UTF-8, **When** listed, **Then** every byte is
   read as the ISO 8859-1 character of the same value and the name is valid UTF-8.
2. **Given** a title that is already valid UTF-8 (`Caf<C3 A9>`), **When** listed, **Then** its bytes
   are kept as they are (`01 Café`), as the other readers of the ISO plug-in keep valid UTF-8.
3. **Given** an empty title, **When** listed, **Then** the name is `Audio Track NN` as before.

### Edge Cases

- A title that becomes longer by the conversion (every Latin-1 byte >= 0x80 becomes two bytes): the
  whole name is built, never cut; the panel listing's rule (feature 329) lists it or leaves it out
  and names it in the report.
- A title whose cleaned name would be a reserved device name: impossible - the name always starts
  with the two-digit track number and a space; the one-name rule still applies to the whole name.
- Control characters (bytes below 0x20) in a title: replaced by `_` by the one-name rule.
- A title with bytes 0x80-0x9F (only invisible C1 controls in ISO 8859-1): read as windows-1252
  (`Don<92>t` -> `Don’t`), as Windows burning programs write them and as web browsers read text
  labelled ISO 8859-1; the five bytes windows-1252 leaves undefined keep U+0081 / U+008D / U+008F /
  U+0090 / U+009D (review 1).
- Out of memory while building the name: the listing is marked incomplete and "insufficient memory"
  is reported, as today.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The listed name of an NRG audio track with a CD-Text title MUST be valid UTF-8: a title
  that is valid UTF-8 is kept byte for byte; any other title is converted from ISO 8859-1 (every byte
  to the character of the same value), with the bytes 0x80-0x9F read as windows-1252 (review 1). "Valid" is strict UTF-8 as the other readers test it: an
  overlong form, an encoded surrogate (U+D800-U+DFFF), a value above U+10FFFF or a cut sequence makes
  the whole title "not UTF-8".
- **FR-002**: The listed name MUST then be made safe by feature 087's one-name rule
  (`SalArcCleanItemName`, feature 327): characters a file name cannot hold and control characters
  become `_`, trailing dots and spaces become `_`, a reserved device name gets a `_` prefix.
- **FR-003**: The conversion MUST happen before the cleaning (feature 326's trap: cleaning raw bytes
  may change multi-byte characters), and both before the panel listing's rule decides (feature 329).
- **FR-004**: The name MUST never be cut: it is built whole on the heap (feature 331) at the size the
  conversion and the cleaning need.
- **FR-005**: Names that are already safe ASCII (`01 One`, `Audio Track 01`) MUST be listed byte for
  byte as before.
- **FR-006**: The rule MUST be a pure function in a header under `src/common/` with `saltests` checks
  (header-only: the ISO plug-in cannot compile a shared `.cpp`).
- **FR-007**: Nothing else changes: the stored label (also printed by the image information window),
  the refusal to extract audio tracks, the other readers.

### Key Entities

- **CD-Text title**: the bytes the NRG image's CDTX chunk stores for a track, 0-terminated; no
  character set is applied by the reader.
- **Listed audio track name**: `NN <title>` or `Audio Track NN`, the name the panel shows and the
  operations use.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe `nrg499_probe` goes from 8 PASS / 2 FAIL (measured at 9bf6ad47) to 10 PASS /
  0 FAIL: every listed audio track name of its five images is the expected safe UTF-8 name (12 / 0
  with review 1's windows-1252 image).
- **SC-002**: `saltests` checks of the new rule pass, and a mutant that skips the conversion or the
  cleaning makes at least one check fail.
- **SC-003**: The images whose names were already safe (plain, utf8, empty) list the same names as
  before the change (the control rows stay PASS).

## Clarifications

### Session 2026-12-15

- Q: Which character set applies to a title that is not valid UTF-8? → A: ISO 8859-1 (CD-Text's
  default, the item's *Expected*), independent of the system code page (autonomous run: item).
- Q: Is a title that is already valid UTF-8 converted too? → A: No, kept byte for byte - as
  `EnsureU8Name` of the other readers ("never rewrite name bytes"); a real Latin-1 title is valid UTF-8
  only for unusual pairs such as `Ã©` (autonomous run: conservative).
- Q: Is the character set a disc declares in its CD-Text size-information pack (ASCII, ISO 8859-1,
  MS-JIS) honoured? → A: No. ASCII is a subset of ISO 8859-1; MS-JIS titles use two-byte characters
  and two-byte terminators the reader's splitting does not know, and no sample image is available -
  such titles keep being split as before and are listed as ISO 8859-1 characters (valid UTF-8, safe).
  Recorded as a limit (autonomous run: conservative).
- Q: Is the stored label converted (which would also change the image information text)? → A: No:
  only the listed name; the information window prints the label in its code-page text as before
  (autonomous run: conservative - the item names the listed name).
- Q: Does a title with an overlong UTF-8 form, an encoded surrogate or a value above U+10FFFF count as
  valid UTF-8? → A: No - strict UTF-8, as `EnsureU8Name` tests it (`MB_ERR_INVALID_CHARS`); such a
  title is converted from ISO 8859-1 as a whole, so the listed name is always valid UTF-8 (autonomous
  run: conservative).
- Q: (review 1) What do the bytes 0x80-0x9F of a non-UTF-8 title become - ISO 8859-1's invisible C1
  control characters, or windows-1252's characters (`’`, `“`, `€`, ...)? → A: windows-1252 for those 32
  bytes (undefined ones keep their C1 code point, as Windows' code page 1252 maps them); 0xA0-0xFF stay
  ISO 8859-1 (identical in both). Windows burning programs write their code page's text into CD-Text;
  before 499 the core showed such bytes through the system code page (`’` on 1250 / 1252), the strict
  ISO 8859-1 reading made them invisible (autonomous run: review 1's recommendation, severity 3 finding
  fixed in the feature by stop-rules rule 11).

### Maintainer decisions

The item has no `## Decisions` section: none.

## Assumptions

- Assumption (autonomous run): the panel listing's rule (`SalListingAcceptsFileU8`, feature 329) keeps
  deciding after the name is built; a name it refuses is left out and reported, as today.
- Assumption (autonomous run): GUI verification is done by a hidden-desktop probe through the Copy
  question (the only place a probe can read the listed name); extraction stays refused.

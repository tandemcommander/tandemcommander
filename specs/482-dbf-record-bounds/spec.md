# Feature Specification: DB Viewer refuses a DBF whose fields do not fit its record

**Feature Branch**: `482-dbf-record-bounds`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item db-viewer-reads-past-a-dbf-record-when-field-lengths-exceed - implement exactly what it describes." From backlog item db-viewer-reads-past-a-dbf-record-when-field-lengths-exceed.

## Clarifications

### Session 2026-12-14

### Maintainer decisions

- The item has no `## Decisions` section: there are no maintainer decisions for this feature.

- Q: What does the user see for a refused file? → A: the DBF reader returns its existing "not an xBase file" status, and the viewer does what it has always done for a file the DBF reader refuses: `CDatabase::Open` opens it with the CSV reader, which shows the bytes as delimited text (measured with the probe; the "File has unrecognized database format." box appears only when the CSV reader fails too). The fallback is kept unchanged - it is the viewer's behaviour for every file that is not a DBF; no new UI text, so no translation refresh (autonomous run: conservative - the first spec draft expected the box; the probe showed the fallback, recorded in fix-log.md).
- Q: What must fit in the record - the bytes the viewer reads for a field, or its declared length? → A: both: a field is accepted only when its position plus the larger of its declared length and the bytes the viewer reads for its type is within the record size. A well-formed file always fits its declared lengths; the read width covers a fixed-width type declared too short (autonomous run: conservative - refuses rather than guesses, no file a well-formed writer produces is refused).
- Q: `GetMemoField` removed or fixed? → A: removed, together with the memo-file lookup of the open (the `.fpt` / `.dbt` file is opened and parsed only for `GetMemoField`, which has no caller); the viewer shows memo fields as `memo` exactly as before (autonomous run: item - "removed, or fixed"; removing the only consumer leaves the lookup dead).
- Q: Does the dBase II variant get the same check? → A: yes - its fields are laid out by the same unchecked sum; its header length is fixed, so only the record-size and field-fit rules apply (autonomous run: item - "any field").

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A crafted .dbf is refused instead of showing memory or crashing (Priority: P1)

A user presses F3 on a `.dbf` file received from someone else. The file's header declares fields that
do not fit in the declared record (a field longer than the record, a date or number field declared too
short at the end of the record, a record size of 0, or a header length too short to hold the header).
Today the viewer opens it as a DBF and reads past the record it holds in memory: the grid shows bytes of
other program memory, or the program crashes or hangs (a short header asks for a huge allocation). Now
the DBF reader refuses the file; the viewer then shows it as it shows every file that is not a DBF (as
delimited text through its CSV reader) - never as a DBF grid read past the record.

**Why this priority**: an out-of-bounds read or crash from an untrusted file, in a plug-in that is on by default.

**Independent Test**: open each crafted fixture with the viewer's own DBF reader; every one is refused,
nothing is read past the record.

**Acceptance Scenarios**:

1. **Given** a dBase III file whose only character field is 200 bytes long in a 2-byte record, **When** it is opened, **Then** the DBF reader refuses it (not shown as a DBF).
2. **Given** a Visual FoxPro file with a 65,535-byte character field in a 2-byte record, **When** it is opened, **Then** it is refused.
3. **Given** a file whose date field is declared 1 byte long at the end of the record (the viewer reads 8), **When** it is opened, **Then** it is refused.
4. **Given** a file with a record size of 0, **When** it is opened, **Then** it is refused.
5. **Given** a file whose header length is shorter than the fixed header plus its terminator (dBase III family: 33 bytes; Visual dBase 7: 69 bytes), **When** it is opened, **Then** the DBF reader refuses it before computing a field count - no huge allocation, no hang.
6. **Given** a dBase II or Visual dBase 7 file with a field past the record, **When** it is opened, **Then** it is refused.

---

### User Story 2 - Well-formed files open exactly as before (Priority: P1)

A user views ordinary dBase II, dBase III / IV, FoxPro and Visual dBase 7 files. They open and show
the same columns and values as before the change.

**Why this priority**: the refusal must not cost legitimate files (constitution principle II).

**Independent Test**: valid fixtures of each family open, with the same field count and cell texts.

**Acceptance Scenarios**:

1. **Given** a valid dBase III file (character, date and number fields), **When** it is opened, **Then** it opens and every field is read inside the record.
2. **Given** valid dBase II and Visual dBase 7 files, **When** opened, **Then** they open as before.
3. **Given** a valid file with a memo field and its `.dbt` / `.fpt` beside it, **When** opened, **Then** the memo column shows `memo` as before.

### Edge Cases

- A field that ends exactly at the record's last byte is accepted (fits).
- A record larger than the sum of the fields (padding) is accepted.
- A file with no fields and a record size of at least 1 opens with no columns, as before.
- Position arithmetic must not wrap: a 65,535-byte field at a high position is compared without overflow.
- A header length exactly the fixed header plus terminator (no fields) is accepted.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The DBF open MUST refuse a file (unrecognized format) when the record size is 0.
- **FR-002**: The DBF open MUST refuse a file of the dBase III / IV / V / FoxPro family whose header length is below the 32-byte header plus the 1-byte terminator, and a Visual dBase 7 file whose header length is below its 68-byte header plus the terminator; the field count is then computed from the header length without wrapping and is bounded by it.
- **FR-003**: The DBF open MUST refuse a file in which any field's position plus the larger of its declared length and the bytes the viewer reads for its type exceeds the record size - for every family (dBase II, dBase III family, Visual dBase 7).
- **FR-004**: The bytes the viewer reads per type MUST be defined in one place shared by the check and documented against the cell-text code: date, currency, double, date-time and timestamp 8; integer, long and auto-increment 4; logical 1; binary 8 in FoxPro files and 0 otherwise; memo and general 0; character and every other type their declared length.
- **FR-005**: The rule MUST be a pure function in a header under `src/common/`, usable by the plug-in (header-only), with `saltests` checks covering each refusal, each fit at the boundary and wrap-around.
- **FR-006**: `cDBF::GetMemoField` MUST be removed, with the memo-file lookup that only it used; memo columns keep showing `memo`.
- **FR-007**: Every well-formed file MUST open with the same fields and cell texts as before.

### Key Entities

- **DBF layout**: header length, record size, and per field its type, declared length and position in the record (position starts at 1 after the deletion flag).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: All 9 crafted fixtures of the measurement (7 that read past the record, 2 with a short header) are refused; 0 reads past the record in the memory-checking harness (before: 7 reads past the record, 2 refused only by a failed allocation of up to 206 GB).
- **SC-002**: All 4 valid controls (dBase II, III, III with a memo file, Visual dBase 7) open with every field read inside the record, before and after.
- **SC-003**: F3 on each crafted file never opens it as a DBF (its Properties list no record size) and the program stays responsive; F3 on each valid file opens it as a DBF.
- **SC-004**: `saltests` passes with the new checks, 0 failed.

## Assumptions

- Assumption (autonomous run): the viewer opens files read-only; the write paths of the DBF library (`PutRecord`, `AppendRecord`, the header update in the destructor) are never used by the viewer and are left unchanged.
- Assumption (autonomous run): no new UI text - the refusal reuses the existing message, so no `.slt` refresh is needed.
- Assumption (autonomous run): the CSV half of the viewer is out of scope.

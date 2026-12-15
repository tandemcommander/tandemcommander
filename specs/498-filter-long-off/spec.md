# Feature Specification: Change Filter takes a panel filter as long as the panel holds it

**Feature Branch**: `498-filter-long-off`
**Created**: 2026-12-15
**Status**: Draft
**Input**: Backlog item `filter-dialog-cannot-switch-off-a-panel-filter-longer-than` - "Filter dialog cannot switch off a panel filter longer than 259 bytes" (implement exactly what it describes). From backlog item filter-dialog-cannot-switch-off-a-panel-filter-longer-than.

## Background (measured at a86506e6)

A panel's filter (a group of file masks, e.g. `*.txt;*.doc`) can hold up to 1000 bytes: a panel
tab's filter is stored and read back with that capacity (feature 078), and activating the tab makes
it the panel's filter. Change Filter (Ctrl+F12 / the menu) shows it whole, but the dialog itself is
still limited to 259 bytes (feature 270 added a refusal at 260 bytes so that nothing is stored cut).

Measured with a new hidden-desktop probe (`probe/fltlong_probe.ps1`; 392's state: two left tabs,
tab 1 carrying a valid 300-byte filter F; fixture files `a.zzz` and `b.last`) on the Debug build of
a86506e6:

| Row | What the user does | Result at a86506e6 |
|---|---|---|
| dontuse | field unchanged, "Do not use filter", OK | "The path specified is too long.", the dialog stays, the filter stays on |
| unchanged | field unchanged, "Use filter", OK | the same refusal |
| edited | field edited to 306 bytes, OK | the same refusal |
| max-1000 | a valid 1000-byte group, OK | the same refusal |
| over-1001 | a valid 1001-byte group, OK | refused (wanted: it does not fit the panel) |
| type-at-end | one character typed at the end of the 300-character field | refused by the field's 259-character limit |
| restart | tab 1 (F) active, program closed normally, started again | box "Error Loading Configuration: (234) More data is available" at start; the panel comes up without the filter |

The last row: the panel's own `Filter` value (written whole when the configuration is saved) is read
back into a 260-byte buffer at start. The filter history (`Configuration.FilterHistory`) takes a
long text whole (it allocates by length when adding, saving and loading - checked by reading). The
directory line shows the filter after the path copied into 259 bytes: a longer filter is shown cut,
possibly inside a UTF-8 character.

## Clarifications

### Maintainer decisions

None - the item has no `## Decisions` section.

### Session 2026-12-15

- Q: What limit stays on the dialog's field? → A: the capacity of the panel's mask group, 1000 bytes of UTF-8 (`MAX_GROUPMASK` - 1); the current panel filter always fits it, so the refusal never hits the panel's own filter; a longer text is refused with the existing "too long" message and never stored cut (autonomous run: item - *Expected* names the group's limit)
- Q: Is the field's typing limit (characters) widened as well? → A: yes, to the same 1000 (characters); the byte check at OK stays the authority, because one character can take up to three bytes (autonomous run: item - "an edited text up to that length")
- Q: Are the panel's saved filter at start and the directory line in scope? → A: yes - the item's *Notes* ask to check the panel's own `Filter` value before widening the dialog, and the measurement shows a filter accepted by the dialog would be lost (with an error box) at the next start; the directory line's cut display is a finding of severity 3 fixed on the way (stop-rules rule 11) (autonomous run: item)
- Q: What happens at start to a saved panel filter longer than the panel can hold (hand-edited registry, over 1000 bytes)? → A: unchanged behaviour - the value is not read (as today for a value over 259 bytes); nothing is ever cut (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Switch a long filter off (Priority: P1)

A user has a tab whose filter is longer than 259 bytes. They open Change Filter, choose "Do not use
filter" and press OK. The filter is switched off at once, without a message, and the filter text is
kept whole for the next time they switch it on.

**Why this priority**: this is the item's main point - today the user cannot switch the filter off
without first destroying it.

**Independent Test**: probe row `dontuse`.

**Acceptance Scenarios**:

1. **Given** the panel's filter F is 300 bytes and on, **When** the user chooses "Do not use
   filter" with the field unchanged and presses OK, **Then** no message is shown, the panel lists
   every file, and the next Change Filter shows F whole with "Do not use filter" selected.

---

### User Story 2 - Keep or edit a long filter (Priority: P1)

The user presses OK with the long filter unchanged, or edits it (adds a mask, types at its end); the
text is checked and stored whole, up to the panel's capacity of 1000 bytes.

**Why this priority**: the same refusal blocks every OK of the dialog while the filter is long.

**Independent Test**: probe rows `unchanged`, `edited` (also checks the first history entry), `type-at-end`, `max-1000`, `utf8-1000`.

**Acceptance Scenarios**:

1. **Given** F (300 bytes) is on, **When** OK with the field unchanged, **Then** accepted without a
   message, the panel still filters by F, the next dialog shows F whole.
2. **Given** F is on, **When** the field is changed to F + `;*.zzz` (306 bytes) and OK, **Then**
   accepted, the panel filters by the new text, the next dialog shows it whole and the history's
   first entry is the whole text.
3. **Given** the field holds F, **When** the user types a character at its end, **Then** the field
   takes it.
4. **Given** F is on, **When** the field is changed to a valid 1000-byte group and OK, **Then**
   accepted and shown whole next time.

---

### User Story 3 - A text the panel cannot hold is refused, never cut (Priority: P2)

**Independent Test**: probe rows `over-1001`, `utf8-1003` (333 CJK letters + `*` = 1000 bytes in
334 characters accepted as `utf8-1000`; 334 + `*` = 1003 bytes in 335 characters refused).

**Acceptance Scenarios**:

1. **Given** F is on, **When** the field is changed to a 1001-byte group and OK, **Then** the
   "too long" message is shown, the dialog stays open, and after Cancel the panel still filters by
   F, unchanged.

---

### User Story 4 - A long filter survives a restart (Priority: P2)

**Independent Test**: probe row `restart`.

**Acceptance Scenarios**:

1. **Given** the active tab's filter F (300 bytes) is on, **When** the program is closed normally
   and started again, **Then** no message is shown at start, the panel filters by F, and Change
   Filter shows F whole with "Use filter" selected.

### Edge Cases

- A filter with characters outside ASCII: the 1000-byte limit counts UTF-8 bytes; a text of 1000
  characters that takes more bytes is refused at OK with the "too long" message, never cut.
- A text with a syntax error and "Use filter": refused with the syntax message as today (feature
  392), the panel's filter untouched.
- "Do not use filter" with a text over 1000 bytes typed: refused with "too long" (the text would be
  stored in the history and the panel's group, which cannot hold it).
- A history entry longer than 1000 bytes chosen from the list: refused at OK as above.
- The directory line shows the whole filter after the path (no cut inside a character).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Change Filter MUST accept OK with "Do not use filter" for any field text that fits the
  panel's filter capacity (1000 bytes of UTF-8), switch the filter off, and keep the text whole.
- **FR-002**: Change Filter MUST accept OK with "Use filter" for a valid mask group up to 1000 bytes,
  store it whole as the panel's filter and as the first history entry.
- **FR-003**: A field text longer than 1000 bytes MUST be refused with the existing "too long"
  message, the dialog staying open, and MUST never be stored cut; the panel's current filter is
  never refused (it always fits).
- **FR-004**: The field MUST let the user type up to 1000 characters.
- **FR-005**: The panel's saved filter MUST be read back whole at start when it fits the panel's
  capacity: no "Error Loading Configuration" box, the filter restored.
- **FR-006**: The directory line MUST show the whole filter after the path (finding on the way).
- **FR-007**: Behaviour for filters up to 259 bytes MUST stay as it is (feature 392's probe). The
  only intended change of feature 270's filter rows: a 260-byte text is now accepted (the limit
  moved to 1000 bytes); its byte-not-unit measurement is proven again at the new limit by the rows
  `utf8-1000` / `utf8-1003`.
- **FR-008**: No UI string, dialog layout or stored-data layout changes (same registry values, same
  history; only longer values are now read whole).

### Key Entities

- **Panel filter**: a mask group of at most 1000 bytes (UTF-8), on or off, per panel and per tab.
- **Filter history**: up to 15 previous filter texts, each stored whole.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe's rows dontuse, unchanged, edited (with its history check), type-at-end,
  max-1000, over-1001, utf8-1000, utf8-1003 and restart pass on the fixed build (6 of the first
  seven fail at a86506e6).
- **SC-002**: Feature 392's probe still passes (8 / 0); feature 270's filter rows `flt` /
  `flt-unused` (a 260-byte refusal) now show acceptance - the intended change - and `flt-ctl` passes.
- **SC-003**: Encoding guard, build and saltests pass with 0 findings / failures.

## Assumptions

- Assumption (autonomous run): the panel's filter capacity is `MAX_GROUPMASK` (1001 including the
  terminating zero), the same as the tab record's `SAL_TAB_FILTER_MAX` (static_assert in
  `paneltabs.h`); a plug-in reads it with `GetFilterFromPanel` into a `MAX_GROUPMASK` buffer
  already - the plug-in interface does not change.
- Assumption (autonomous run): `ConfigVersion < 22` conversion of an old configuration (a history
  entry used as the filter) is guarded so that it can never overrun the larger buffer either.

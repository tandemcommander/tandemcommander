# Feature Specification: ZIP - a member name never leads outside the target folder

**Feature Branch**: `481-zip-dotdot-member-names`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item zip-a-member-named-with-dotdot-is-extracted-outside-target - implement exactly what it describes." From backlog item zip-a-member-named-with-dotdot-is-extracted-outside-target.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Unpacking a crafted ZIP never writes outside the chosen folder (Priority: P1)

A user downloads a `.zip` archive and unpacks it - the whole archive (Alt+F9, the context menu's
*Unpack*) or a selection copied out of the archive panel. Whoever made the archive chose the member
names. A name such as `../../x.txt`, `..\..\x.txt` or `dir/../../../x.txt` must never create or
overwrite a file outside the folder the user chose: today the ZIP plug-in (on by default) joins such a
name to the target folder and the path's `..` steps are resolved, so the file lands two or more
folders above the target (measured: `a\escape1.txt` written next to `a\b\tgt`).

**Why this priority**: it is the security defect of the item (analysis TC-SEC-001, severity 8): an
untrusted file, default settings, a write wherever the attacker guesses (for example a Startup folder).

**Independent Test**: a crafted archive (members `../../escape1.txt`, `..\..\escape2.txt`,
`x/../../../escape3.txt`) unpacked with Alt+F9 and copied out of the panel on the hidden desktop;
nothing appears outside the target folder, every member's data appears inside it.

**Acceptance Scenarios**:

1. **Given** a ZIP holding `../../escape1.txt` and `..\..\escape2.txt`, **When** the user unpacks the
   whole archive into folder T, **Then** `T\escape1.txt` and `T\escape2.txt` are created with the
   members' data and nothing is created or changed outside T.
2. **Given** a ZIP holding `x/../../../escape3.txt`, **When** the user unpacks it into T, **Then** the
   file is `T\x\escape3.txt` (the `..` steps are dropped, never followed) and nothing is written outside T.
3. **Given** the same archive opened in a panel, **When** the user selects everything and copies it to
   folder T, **Then** the result is the same as in scenarios 1 and 2.
4. **Given** an archive with only ordinary names, **When** the user unpacks it, **Then** every file is
   extracted exactly as before (same names, same data).

---

### User Story 2 - Names Windows cannot handle become ordinary names (Priority: P2)

Member names with a `.` component (`sub/./a.txt`), a trailing dot (`trail.`) or a device name (`CON`,
`con.txt`) are extracted under names Windows handles normally - the same rule the 7-Zip and UnISO
plug-ins already apply (feature 087): `sub\a.txt`, `trail_`, `_CON`, `_con.txt`. Today `sub/./a.txt`
stops the unpacking with "Cannot create directory ...\sub\.", and `trail.` / `CON` would create files
Explorer cannot open or delete.

**Why this priority**: part of the item's *Expected* (the probe's trailing-dot and `CON` rows); not a
write outside the target, but a file the user cannot handle and an unpacking that stops half way.

**Independent Test**: the crafted archive of story 1 also holds `sub/./a.txt`, `trail.`, `CON`,
`con.txt`; after unpacking, T holds `sub\a.txt`, `trail_`, `_CON`, `_con.txt` with their data and no
error message is shown.

**Acceptance Scenarios**:

1. **Given** a member `CON`, **When** it is unpacked, **Then** the file is `_CON` with the member's data.
2. **Given** a member `trail.`, **When** it is unpacked, **Then** the file is `trail_`.
3. **Given** a member `sub/./a.txt`, **When** it is unpacked, **Then** the file is `sub\a.txt` and
   unpacking goes on without an error.
4. **Given** the archive panel, **When** the user looks at such an archive, **Then** the panel shows the
   same cleaned names that unpacking will create.

---

### User Story 3 - Deleting and adding keep each member's identity (Priority: P2)

The cleaned name is the name the panel shows and the name every archive operation uses: deleting a
member shown as `_CON` deletes exactly the member stored as `CON`; when two stored names clean to one
name (`a.` and `a_` are both shown as `a_`), deleting one of the two panel items deletes only that
member; adding a file `_CON` into a folder that shows a member `_CON` asks whether to overwrite it, as
for any other name the folder already shows, and replaces it only after Yes (never two items of one
name silently, never a member removed without the question).

**Why this priority**: the item's *Notes*: the cleaning changes what a member is called in the delete,
add and update operations; no operation may lose a member the user did not choose.

**Independent Test**: on the hidden desktop: delete the panel item `_CON` of an archive {`CON`,
`keep.txt`} -> only `keep.txt` remains; delete the first `a_` of an archive {`a.`, `a_`} -> exactly one
member remains; copy a disk file `_CON` into an archive {`CON`, `keep.txt`} and answer Yes -> the
archive holds `keep.txt` and the new `_CON`.

**Acceptance Scenarios**:

1. **Given** an archive {`CON`, `keep.txt`}, **When** the user deletes the panel item `_CON`, **Then**
   the archive holds `keep.txt` only.
2. **Given** an archive {`a.`, `a_`}, **When** the user deletes one of the two panel items `a_`,
   **Then** exactly one member remains and its data is untouched.
3. **Given** an archive {`CON` = "old", `keep.txt`}, **When** the user copies a disk file `_CON` = "new"
   into it, **Then** the plug-in asks to overwrite `_CON`; after Yes the archive holds `keep.txt` and
   `_CON` = "new".

### Edge Cases

- A name made only of separators and dots (`/`, `./`, `..`): it becomes `_` - an item always has a name
  (087's rule). A folder entry `./` therefore shows and unpacks as a folder `_`.
- A folder entry whose name ends with a separator after a `..` (`a/../`) stays a folder (`a`).
- A name that has the forbidden characters already handled today (`:`, `*`, `?`, `<`, `>`, `|`, `"`,
  control characters -> `_`; drive, UNC and leading separators removed): unchanged behaviour.
- Leading and trailing spaces of a component keep today's rule (`_`).
- Two members that clean to one name in one folder: both are listed; unpacking both writes the second
  over the first with the usual overwrite question; delete and extract of a selected item address only
  that member (matched by its position in the archive, as today).
- A cleaned name longer than the buffer that held the stored name (a crafted name of tens of thousands
  of device-name components): it is kept whole (no cut by the cleaning); unpacking refuses it as too
  long if the system limit is exceeded, as today.
- F3 (view) of a member: uses only the last name component, already safe; it now shows the cleaned name.
- The archive itself is never rewritten by listing or unpacking: the stored names stay as they are; only
  an operation that rewrites the archive (delete, add) copies the other members' stored names unchanged.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every member name the ZIP plug-in reads from an archive MUST be made safe by the project's
  shared rule for archive item names (feature 087: `..`, `.` and empty components dropped, drive / UNC /
  device prefixes removed, forbidden characters and trailing dots / spaces replaced by `_`, a device name
  prefixed with `_`, an empty result `_`) before the name is shown, matched or used to build a path.
- **FR-002**: The listing, view (F3), unpack (whole archive and selection), test, delete and add / update
  operations MUST all use the same cleaned name for a member, so the name the panel shows is the name the
  operation acts on.
- **FR-003**: Where unpacking joins a member's name to the target folder (the security boundary), the
  plug-in MUST check again that the name is safe by the same rule; a name that is not safe MUST be
  refused (the member is not written, the user sees an error with Skip / Cancel) - never joined as it is.
- **FR-004**: No member MUST ever be created, overwritten or have its folder created outside the target
  folder the user chose, for any stored name.
- **FR-005**: A member selected in the panel MUST be deleted or extracted alone even when another member
  of the same folder has the same cleaned name (identity by the member's position, as today).
- **FR-006**: Adding a file whose name equals a member's cleaned name MUST follow the plug-in's existing
  overwrite question (Yes / No / Skip / All); a member is removed only when the file replacing it is stored
  (feature 110's rule).
- **FR-007**: Names that are already safe MUST be shown and extracted byte for byte as before.
- **FR-008**: The cleaning MUST never cut a name: the cleaned name is kept whole even when it is longer
  than the stored one.
- **FR-009**: The rule MUST be covered by unit checks (the shared rule as the ZIP plug-in applies it,
  including idempotence and the folder-entry mark) and by a hidden-desktop probe that fails on the
  plug-in built from `main` (negative control) and passes on the new one.

### Key Entities

- **Stored name**: the member name as the archive's central directory holds it (bytes chosen by the
  archive's author; legacy code page or UTF-8).
- **Cleaned name**: the stored name converted to UTF-8 and made safe; what the panel shows and every
  operation matches and writes.
- **Member identity**: the member's position in the central directory; the panel item carries it, so two
  members with one cleaned name stay apart.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Unpacking the crafted archive (8 members, 3 of them climbing with `..`) by Alt+F9 and by
  copying out of the panel creates 0 files outside the target folder (before: 3) and all 8 files inside it
  with their data.
- **SC-002**: 0 error messages while unpacking the crafted archive (before: "Cannot create directory"
  for `sub/./a.txt`, which stopped the unpacking).
- **SC-003**: An archive of safe names unpacks to the same names and bytes as before (probe control row).
- **SC-004**: Delete and add rows of the probe lose 0 members the user did not choose.
- **SC-005**: The probe's crafted rows fail on the plug-in built from `main` and pass on the new build.
- **SC-006**: Opening an archive of 100,000 members takes at most 10% longer than with the plug-in built
  from `main` (median of 5 runs each).

## Clarifications

### Session 2026-12-14

- Q: Where is the name cleaned - only where the listing and the extraction read it, or in the one routine
  every operation uses? → A: in the one routine (`CZipCommon::ProcessName`), so listing, view, unpack,
  test, delete and add all see the panel's name (FR-002), plus the check at the extraction join (FR-003)
  (autonomous run: item - *Expected* names the listing and the join; *Notes* ask for identity in delete /
  add; one routine is the only way both hold).
- Q: What happens to two stored names that clean to one name (087's collision handling)? → A: both stay
  listed and are addressed by their position for delete and extract; unpacking both meets the usual
  overwrite question; adding a file of that name asks for each matching member (the existing rule for
  several members of one name, feature 110) (autonomous run: item - 087 contract: "both extract, the
  usual overwrite prompt applies"; rule 110).
- Q: What does the join check do with a name that is not clean (unreachable once the routine cleans)? →
  A: refuse the member with an error and Skip / Cancel, never clean it a second time into a longer name
  the buffers were not sized for (autonomous run: conservative - refuse rather than guess; CLAUDE.md
  "a path or name is never cut - refuse").
- Q: Must listing a large archive stay as fast as before once every name is cleaned? → A: yes - opening an
  archive of 100,000 members takes at most 10% longer than before (autonomous run: recommended; the name
  routine is marked time-critical in the code).

### Maintainer decisions

- none (the item has no `## Decisions`).

## Assumptions

- Assumption (autonomous run): a folder entry made only of dots and separators (`./`) becomes a folder
  `_`, as in the 7-Zip plug-in (087: an item always has a name); real archivers rarely store such entries.
- Assumption (autonomous run): the existing cut of a legacy code-page name that grows past 64 KiB when
  converted to UTF-8 (`ProcessName`, before this feature) stays as it is; this feature adds no cut.
- Assumption (autonomous run): no new UI string is needed; the join check's refusal reuses an existing
  message of the plug-in.
- The ZIP plug-in is `on` in `plugins.cfg` (shipped, default build).

# Feature Specification: Environment variables passed to the program keep their exact value

**Feature Branch**: `445-env-vars-wide`
**Created**: 2026-12-01
**Status**: Draft
**Input**: User description: "Backlog item environment-variables-passed-to-the-program-arrive-as - implement exactly what it describes." From backlog item environment-variables-passed-to-the-program-arrive-as.

## Clarifications

### Session 2026-12-01

### Maintainer decisions

The item has no `## Decisions` section - no maintainer decision binds this run.

- Q: Which variables does the program re-add after the regeneration, and how are names matched? → A: exactly the set it re-added before (variables of the start environment whose name is absent from the regenerated one; nothing is deleted, a variable present in both keeps the regenerated value), matched by the system's case-insensitive rule for environment names (ordinal, case-insensitive on UTF-16, as Windows itself compares them) instead of the code-page `StrICmp` (autonomous run: item - *Expected* "names compared by the system's rule"; "the regeneration still drops or refreshes what it did before").
- Q: The lookup that decides whether a remembered variable is already present after a later refresh misses entries (binary search that never checks its last candidate) - fix here? → A: yes, as a finding of severity 5 or less (stop-rules rule 11): a variable present after the refresh is always found (autonomous run: rule).
- Q: Entries whose name starts with `=` (the per-drive current directories `=C:`) → A: still ignored, as before (autonomous run: conservative).
- Q: What happens when re-adding one variable fails (the system refuses it), and to the 32-bit `PROCESSOR_ARCHITECTURE` correction? → A: as before - a failed variable is skipped (traced, the others are still re-added), and the 32-bit correction stays, written in the wide form; the shipped build is 64-bit, where it is not compiled (autonomous run: conservative).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A variable passed by the launcher arrives whole (Priority: P1)

A user (or a script, a shortcut, a parent program) starts Tandem Commander with an environment
variable whose value holds letters outside the system's ANSI code page - a CJK folder name on a
Czech or English Windows, an emoji, a Greek letter. The program, and every program it starts
(Command Shell, external viewers and editors, user-menu commands, archivers), sees exactly that
value - not question marks and not a "best-fit" look-alike, which would be another path or value.

**Why this priority**: it is the defect of the item: today the value is changed silently, and a
changed path points at another folder.

**Independent Test**: start the program with such variables and read its environment from outside
(probe `env445_probe`, rows CJK, MIXED, NAME).

**Acceptance Scenarios**:

1. **Given** the default configuration ("Reload Environment Variables" on), **When** the program is
   started with `TC445_CJK = C:\tc445\` + 90 CJK letters, **Then** its environment holds that value
   unit for unit (before: 90 `?`).
2. **Given** the same, **When** a value mixes `à`, `€`, `ř`, `Ω`, an emoji and a CJK letter,
   **Then** the value is exact (before: `à` became `a`, `Ω`, the emoji and the CJK letter `?`).
3. **Given** the same, **When** the variable's **name** holds Czech and CJK letters, **Then** the
   variable exists under exactly that name with its value (before: the name arrived with `?`).
4. **Given** the same, **When** the value is plain ASCII, **Then** it is exact (control, unchanged).

---

### User Story 2 - The refresh after an environment change keeps them whole (Priority: P2)

While the program runs, the user changes their environment variables (System settings) and
Windows notifies running programs. The program refreshes its environment; the variables the
launcher passed are re-applied - still exact - and the user's new variables arrive.

**Why this priority**: the same corruption was re-applied at every refresh (measured).

**Independent Test**: probe rows REGEN-CJK, REGEN-MIXED, REGEN-NAME, REGNEW, REGDEL.

**Acceptance Scenarios**:

1. **Given** the program started as in story 1, **When** the "Environment" change notification
   arrives, **Then** the launcher-passed CJK, mixed and non-ASCII-named variables are still exact.
2. **Given** the user added a variable with CJK letters to their user environment, **When** the
   notification arrives, **Then** the program has it exactly (was already so; kept).
3. **Given** a variable that exists both in the user's environment and from the launcher, **When**
   the program starts, **Then** it holds the user environment's value (as before); **When** the user
   deletes it and the notification arrives, **Then** it is gone (as before).

---

### Edge Cases

- A launcher-passed variable that the regeneration also produces (same name in another letter case):
  treated as present - the regenerated value is kept, as before (names compared case-insensitively
  by the system's rule).
- Names that differ only in characters the code page cannot hold (two CJK names) are no longer
  collapsed into one `?`-name.
- The per-drive current-directory entries (`=C:=C:\...`) are ignored, as before.
- A launcher-only variable that the user later adds to their user environment: after the refresh the
  user's value is kept (before: the lookup could miss it and overwrite it with the launcher's value).
- "Reload Environment Variables" off: the program does not touch its environment (unchanged).
- Very long values (up to the system limit of 32,767 characters) are copied whole.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: At start (option on), the program MUST keep every variable the launcher passed that the
  regeneration drops with exactly its original name and value, for any Unicode text (including
  letters outside the ANSI code page and characters outside the Basic Multilingual Plane).
- **FR-002**: The set of variables re-added MUST stay what it was: variables of the start
  environment whose name the regenerated environment lacks; nothing is deleted; a variable in both
  keeps the regenerated value.
- **FR-003**: Variable names MUST be matched by the system's rule for environment names (ordinal,
  case-insensitive), not by a code-page comparison.
- **FR-004**: The refresh after an "Environment" change notification MUST re-apply the remembered
  variables exactly (FR-001) and MUST NOT overwrite a variable the refreshed environment already holds.
- **FR-005**: Switching the option on in the configuration MUST behave as the start does (it uses the
  same routine).
- **FR-006**: The decision of which variables to re-add and the name lookup MUST be pure rules with
  unit checks (`saltests`), including a negative control of the old lookup.

### Key Entities

- **Start environment**: the variables the program received from its launcher.
- **Regenerated environment**: what Windows builds from the user's and the system's settings.
- **Remembered differences**: the variables of the start environment that the regenerated one lacks;
  re-applied at start and at every refresh.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Probe `env445_probe`: every row PASS (before: PASS 3 / FAIL 7, the 6 value/name rows plus
  the REGDEL row whose expectation was corrected).
- **SC-002**: 0 code units changed in a launcher-passed value or name, for values of 99 units with 90 CJK
  letters and mixed text with a surrogate pair.
- **SC-003**: `saltests` 0 failed, with new checks for the difference rule and the lookup; the old lookup
  as negative control misses at least one present name.
- **SC-004**: No change of behaviour for ASCII variables, for variables of the user environment, or with
  the option off.

## Assumptions

- Assumption (autonomous run): the observation method (reading the program's environment block from its
  process memory) is equivalent to what a child program inherits - children get a copy of that block.
- Assumption (autonomous run): the code-page form was used only because the code was written before the
  program became Unicode-aware; no caller depends on the code-page text of these variables.
- Out of scope: other code-page environment reads in the core (e.g. `GetEnvironmentVariable("COMSPEC")`
  into a code-page buffer) - they are separate sites; a finding met on the way follows rule 11.

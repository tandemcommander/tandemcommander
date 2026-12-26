# Feature Specification: Current 7-Zip engine (26.06)

**Feature Branch**: `553-7zip-2606`

**Created**: 2026-12-26

**Status**: Draft

**Input**: From backlog item update-the-7-zip-engine-from-26-03-to-26-06. "Update the 7-Zip engine from 26.03 to 26.06 (three releases fix vulnerabilities)"

## Clarifications

### Maintainer decisions

None - the item has no `## Decisions`.

### Session 2026-12-26

- Q: Are the files of the subset that the engine does not compile updated too? → A: yes, the whole subset is replaced, so the tree stays comparable with one published archive (autonomous run: item Expected, engine-build contract E1)
- Q: Does the README line that names the engine's version change now or at the release? → A: now, it states a fact this feature changes (autonomous run: rule, implement skill step 8.5a)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Archives from strangers are opened by the current engine (Priority: P1)

A user opens a 7z or RAR archive received from somebody else. The program reads it with an engine that
carries every fix its author has released, not one that is three security releases behind.

**Why this priority**: the engine works on untrusted data inside the program's process in the default configuration.

**Independent Test**: read the version of the shipped engine; run the engine checks of feature 087 on it.

**Acceptance Scenarios**:

1. **Given** an installed program, **When** the version of the engine file is read, **Then** it says 26.06.
2. **Given** the RAR and RAR5 test archives (plain, solid, encrypted, multi-volume, damaged), **When** they are
   unpacked, **Then** the results equal those of an independent 7-Zip and the damaged ones are refused cleanly.
3. **Given** an archive on a drive that is lost while it is unpacked, **When** the user gives up, **Then** the
   operation ends with an error and the program keeps running.

---

### User Story 2 - Nothing that worked before changes (Priority: P1)

A user packs, unpacks, tests, updates and lists 7z archives and unpacks RAR archives as before.

**Why this priority**: an update of a library must not cost the user a working function or data.

**Independent Test**: the same checks give the same results with the engine before and after; archives written by
one are read by the other.

**Acceptance Scenarios**:

1. **Given** files and folders with non-Latin names, **When** they are packed (plain, stored, not solid, encrypted,
   encrypted names), **Then** an independent 7-Zip confirms the archive and unpacking returns identical files.
2. **Given** an archive with links or with names leading outside the target, **When** it is unpacked, **Then** no
   link is made and nothing is written outside the target.
3. **Given** an archive made by the previous engine, **When** it is opened by the new one (and the reverse),
   **Then** the content is identical.
4. **Given** a wrong password, **When** an archive is unpacked, **Then** it fails and no damaged file stays.

---

### User Story 3 - A security review finds the true version (Priority: P2)

A company's reviewer compares the version named in the documents with the shipped file.

**Why this priority**: the review of 2026-12-13 found a document calling an outdated engine current.

**Independent Test**: a check compares every place that names the version with the engine's source.

**Acceptance Scenarios**:

1. **Given** the source tree, **When** one place names another version than the engine's source, **Then** the build fails and names the place.
2. **Given** the record of the engine's source, **When** the checksum of the author's published archive is compared, **Then** it is equal.

### Edge Cases

- A read error in the middle of any compressed RAR stream (the reader changed in 26.06).
- A RAR archive made with the text compression method (PPMd), which no earlier check covers.
- An archive that asks for more memory than allowed: refused as before.
- Threads of the engine: a crash in one is still reported with a call stack (the one local change of the engine).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The engine shipped with the 7zip plug-in MUST be 7-Zip 26.06, taken unchanged from the author's
  source archive except the recorded local change.
- **FR-002**: The record of the engine's source MUST name the version, the archive, its SHA-256 and how it was verified.
- **FR-003**: The local change that puts the engine's threads under the plug-in's call-stack tracking MUST be kept and shown to work.
- **FR-004**: The engine MUST offer the same formats as before (7z, RAR, RAR5), no more and no fewer.
- **FR-005**: All checks of feature 087 (7z read and write, RAR / RAR5, passwords, skipped links, unsafe names, memory bound) MUST pass.
- **FR-006**: Checks MUST cover PPMd-compressed RAR archives and a read error in the middle of an archive.
- **FR-007**: The documents that name the engine's version (third-party notices, the enterprise analysis, README,
  architecture) MUST name 26.06, and a check of the build MUST keep them equal to the source.
- **FR-008**: The plug-in's behaviour, its settings and its interface MUST stay unchanged.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The shipped engine reports version 26.06 and exactly three formats.
- **SC-002**: 100 % of the engine checks that passed before pass after, in both build configurations.
- **SC-003**: Archives written by the previous engine are read by the new one, and the reverse, with identical content in all five variants.
- **SC-004**: Listing 10,000 entries takes no more than 1.5 times as long as before.
- **SC-005**: Every place naming the version is found by the check when it is changed.

## Assumptions

- Assumption (autonomous run): 26.06 is the newest release (checked 2026-12-26); no newer one is taken.
- Assumption (autonomous run): old release notes and history comments that say when 26.03 came stay as they are.
- The new functions of 26.04-26.06 (split files, Z and Mach-O archives) are for formats this engine does not contain.

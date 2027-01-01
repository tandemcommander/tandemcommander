# Feature Specification: The installer and the portable edition under the GPL version 3 or later

**Feature Branch**: `571-packages-gpl3`
**Created**: 2027-01-01
**Status**: Draft
**Input**: From backlog item distribute-the-packages-under-the-gpl-version-3. "The packages say 'GNU GPL version 2 or later'. The SFTP plug-in is to be built with OpenSSL, whose licence, Apache 2.0, fits version 3 of the GPL and not version 2. A plug-in and the program are one combined program, so the whole package has to go out under version 3. It is also due without OpenSSL: the Code Viewer already ships grammars under Apache 2.0."

## Clarifications

### Maintainer decisions

- The whole distributed package (installer and portable edition) goes under the GPL version 3 or later, not only the SFTP plug-in - OpenSSL (Apache 2.0) needs it and a plug-in and the program are one combined program (2027-01-01) - binding
- Our own source files stay "GPL-2.0-or-later" - only what we build and distribute changes (2027-01-01) - binding
- This is done before the SFTP plug-in is built with OpenSSL (2027-01-01) - binding
- The Visual C++ runtime DLLs stay in both packages; the FSF's different reading is known and the remaining risk is accepted - version 3 no longer has the clause against a library that accompanies the program, and without the DLLs the program does not start on a clean computer. Requiring Microsoft's redistributable instead is the fallback if somebody objects (2027-01-01) - binding

### Session 2027-01-01 (autonomous run)

- Q: The winget entry links the licence text in the repository's `LICENSE`, which stays version 2. Where does the link lead once the entry says version 3? → A: to the version 3 text in `doc/license`; the copyright link, which led to the same file, moves with it (autonomous run: item, "the winget template says so")
- Q: Assets licensed "GPL version 3 only" were refused because the packages were "version 2 or later". Are they allowed now? → A: no; one of them would take "or later" away from the package, and the decision says "version 3 or later". The refusal stays, its stated reason changes; no grammar is added (autonomous run: conservative)
- Q: The source of the old manual holds the version 2 text as a page. Does it change? → A: no; no manual is built into a package (feature 548), so nobody receives it with the program (autonomous run: conservative)
- Q: The changelog has no section for unreleased changes since 0.8.0 was tagged. → A: the heading `## [Unreleased]` is added; it names no version, the item asks for the entry and `backlog/RELEASE.md` names that heading as the place (autonomous run: item)
- Q: The translated sentences differ only in the number. Are they translated by machine again? → A: no; the existing translations are kept with "3" in place of "2" and pinned (autonomous run: item, Approach 3)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Whoever receives a package gets the version 3 licence (Priority: P1)

A person installs the program or unpacks the portable edition and looks at the licence text beside it.

**Why this priority**: it is the legal substance; every other text refers to it.

**Independent Test**: list the licence files both packages are made with and compare `LICENSE.txt` with the version 3 text.

**Acceptance Scenarios**:

1. **Given** the installer, **When** it installs, **Then** `LICENSE.txt` is the version 3 text.
2. **Given** the portable ZIP, **When** it is unpacked, **Then** `LICENSE.txt` is the same file as in the installation.
3. **Given** either package, **When** `doc\license` is opened, **Then** both the version 2 and the version 3 texts are there.

### User Story 2 - Every text about the licence says the same (Priority: P1)

A person reads About, the Git Client's About, the notices, the README files, the winget entry, the SBOM or the release notes.

**Why this priority**: two different statements about one package would be worse than the old one.

**Independent Test**: search the repository for statements of version 2; what is left is history, licence texts, or a statement about the source files.

**Acceptance Scenarios**:

1. **Given** any of the 12 languages (English and 11 translations), **When** About is opened, **Then** it says version 3 or later and the sentence fits its place.
2. **Given** `README.md` or `doc/third_party.txt`, **When** the licence part is read, **Then** one sentence says that our own source files stay under version 2 or later.
3. **Given** the next release, **When** its notes, SBOM and winget entry are made, **Then** they state version 3 or later.

### User Story 3 - A developer knows which parts may be added (Priority: P2)

A developer wants to add a third-party part or writes a plug-in.

**Why this priority**: the next items add such a part (OpenSSL).

**Independent Test**: read the constitution, the dependency document and the table of parts.

**Acceptance Scenarios**:

1. **Given** the constitution and the dependency document, **When** the rule is read, **Then** it asks for licences compatible with GPL version 3, with the reason and a new constitution version.
2. **Given** the table of shipped parts, **When** a part is looked up, **Then** its licence, the verdict and the reason are there, and open questions are named as open.

### Edge Cases

- Released packages, old release notes and old winget manifests keep what they said.
- An outside plug-in licensed "version 2 only" does not fit the package any more; if the plug-in documentation makes a statement about licences, it is corrected.
- A change to only one of the two packages must fail the build.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: `LICENSE.txt` of the installation and of the portable ZIP MUST be the GPL version 3 text, from one source file.
- **FR-002**: Both GPL texts MUST stay in `doc\license` of both packages.
- **FR-003**: A build check MUST fail when `LICENSE.txt` of a package is not the version 3 text.
- **FR-004**: About and the Git Client's About MUST state version 3 or later in English and all 11 translations, each text fitting its place.
- **FR-005**: `doc/third_party.txt`, the portable README, `README.md`, the winget template, the SBOM and the line of the release notes MUST state version 3 or later.
- **FR-006**: `README.md` and `doc/third_party.txt` MUST say in one sentence that our own source files stay under version 2 or later.
- **FR-007**: The repository's `LICENSE` and the licence lines of our source files MUST NOT change.
- **FR-008**: The constitution and the dependency document MUST ask for GPLv3-compatible dependencies, with a new constitution version and the reason.
- **FR-009**: The Code Viewer's licence policy text MUST name version 3; which assets ship MUST NOT change.
- **FR-010**: `CHANGELOG.md` MUST explain the change in plain words.
- **FR-011**: Nothing already published MUST be rewritten.
- **FR-012**: A table of every shipped part with its licence, verdict and reason MUST exist; open questions are named as open and do not stop the change.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 2 of 2 packages carry the version 3 text as `LICENSE.txt`.
- **SC-002**: 0 statements of "version 2 or later" about the program or its packages remain outside history, licence texts and statements about the source files.
- **SC-003**: 24 of 24 interface texts (2 texts, 12 languages) state version 3 and fit their place.
- **SC-004**: 0 licence lines of source files and 0 published records changed.
- **SC-005**: Every shipped part of the SBOM has a row in the table.

## Assumptions

- This is an engineering reading of the licences, not legal advice.
- Open today and not changed by this feature: WTL (MS-PL), the Info-ZIP derived code, the unRAR restriction, the Microsoft runtime DLLs.
- The website is outside the repository; the maintainer changes it at the release if it names the licence.
- Assumption (autonomous run): statements of history ("open-sourced under GPLv2 in 2023") are facts and stay.

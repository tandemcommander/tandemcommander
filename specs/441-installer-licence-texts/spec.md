# Feature Specification: The installer installs the licence texts the notices promise

**Feature Branch**: `441-installer-licence-texts`
**Created**: 2026-12-01
**Status**: Draft
**Input**: User description: "Backlog item the-installer-ships-7-zip-without-the-lgpl-text-the-notices (backlog/items/the-installer-ships-7-zip-without-the-lgpl-text-the-notices/desc.md) - implement exactly what it describes." From backlog item the-installer-ships-7-zip-without-the-lgpl-text-the-notices.

## Background

The installed program contains 7-Zip (`plugins\7zip\7za.dll`, GNU LGPL 2.1), and the third-party
notice (`doc/third_party.txt`) says the LGPL is "a copy of which is included with this software" -
but the installer installs no LGPL text and no 7-Zip licence; it installs no licence text at all
(the GPL is only shown on the wizard's licence page). Distributing an LGPL binary without its
licence text is a licence obligation not met. Feature 428 fixed it for the portable ZIP only, which
carries `LICENSE.txt`, `doc\third_party.txt`, `doc\license\*.txt`, `doc\license\license_lgpl21.txt`
and `doc\license\7zip_license.txt`.

Measured at 9ea05478: the installer script's `[Files]` section takes two entries, both from the
Release output tree (the program and the whole tree); that tree holds no `LICENSE`, no `doc` folder,
no LGPL and no 7-Zip licence text (only `iconsets\fluent\LICENSE-fluent.txt`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The licence texts are in the installed program's folder (Priority: P1)

A user (or a distributor checking compliance) installs Tandem Commander with the installer and
looks into the installation folder: the GPL text the program is licensed under, the third-party
notice, and every licence text the notice refers to - including the GNU LGPL 2.1 and 7-Zip's own
licence with the unRAR restriction - are there, in the same places as in the portable ZIP.

**Why this priority**: it is the licence obligation itself; the rest follows from it.

**Independent Test**: install a build of the installer into a fresh folder and list the folder:
`LICENSE.txt`, `doc\third_party.txt` and `doc\license\` with the same files as the portable ZIP,
each byte-equal to its source in the repository.

**Acceptance Scenarios**:

1. **Given** a fresh installation, **When** the user opens the installation folder, **Then** it
   contains `LICENSE.txt` (the GPL text), `doc\third_party.txt` and `doc\license\` with
   `license_bsd3.txt`, `license_gpl.txt`, `license_gpl3.txt`, `license_mit.txt`,
   `license_zlib.txt`, `license_lgpl21.txt` (the LGPL 2.1) and `7zip_license.txt`.
2. **Given** the portable ZIP of the same commit, **When** its `LICENSE.txt` and `doc\` entries are
   compared with the installed ones, **Then** the two sets of names are identical.
3. **Given** an existing installation of an earlier version, **When** the user installs this
   version over it, **Then** the licence files are added and nothing else of the update changes.

---

### User Story 2 - Uninstalling removes them (Priority: P2)

A user uninstalls the program: the licence files and the `doc` folder go with the program files;
nothing new is left behind.

**Why this priority**: the item's *Expected* asks for it, and a leftover folder would contradict
the public description of what uninstalling removes.

**Independent Test**: after the install of story 1, run the uninstaller silently: no licence file
and no `doc` folder remain, and the uninstall entry is gone.

**Acceptance Scenarios**:

1. **Given** an installation made by this installer, **When** it is uninstalled, **Then**
   `LICENSE.txt` and the `doc` folder are removed.

### Edge Cases

- A source licence file is missing in the repository at compile time: the installer must not be
  produced without it (the compile fails) - never an installer that silently lacks a licence.
- A future text added to `doc\license\` reaches both packages without a second edit (the portable
  packer already takes every `*.txt` of that folder; the installer must do the same).
- An update over an earlier installation: the update's other behaviour (Restart Manager closing,
  the removal of the two named stale files of features 080 / 087) is unchanged.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The installer MUST install `LICENSE.txt` (the repository's `LICENSE`, the GPL text)
  into the installation folder.
- **FR-002**: The installer MUST install `doc\third_party.txt` and every `*.txt` file of the
  repository's `doc\license\` into `doc\` and `doc\license\` of the installation folder.
- **FR-003**: The installer MUST install the LGPL 2.1 text (`src/plugins/7zip/7za/DOC/copying.txt`)
  as `doc\license\license_lgpl21.txt` and 7-Zip's licence (`src/plugins/7zip/7za/DOC/License.txt`)
  as `doc\license\7zip_license.txt`.
- **FR-004**: The set of licence files the installer installs MUST be exactly the set the portable
  ZIP carries (same relative names, same contents).
- **FR-005**: The uninstaller MUST remove every file of FR-001 - FR-003 and the folders it created
  for them when they are empty.
- **FR-006**: The installer MUST NOT change anything else it writes or removes (no new registry
  value, no `[InstallDelete]` entry, no change of `AppId`, privileges or Restart Manager behaviour).
- **FR-007**: `PRIVACY.md`, section *Installing and uninstalling*, MUST say that the installer
  copies the licence texts with the program files and that uninstalling removes them.
- **FR-008**: A missing source licence file MUST make the installer compile fail (no installer
  without it).

### Key Entities

- **Licence file set**: the relative names `LICENSE.txt`, `doc\third_party.txt`,
  `doc\license\<each *.txt of doc/license>`, `doc\license\license_lgpl21.txt`,
  `doc\license\7zip_license.txt`, each with its source file in the repository; shared by the
  installer and the portable ZIP.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A silent install of the installer built from this branch contains all 9 licence
  files of the set, each byte-equal to its source (before the change: 0 of 9).
- **SC-002**: The installed licence set and the portable ZIP's licence set differ in 0 names.
- **SC-003**: After the silent uninstall, 0 licence files and no `doc` folder remain, and the
  uninstall entry is gone.
- **SC-004**: The installer script of `main` before the change fails the same check (negative
  control).

## Clarifications

### Session 2026-12-01

- Q: Where do the files go - the installation folder root and `doc\`, or another folder? → A: the
  same relative places as the portable ZIP (`LICENSE.txt` at the top, `doc\third_party.txt`,
  `doc\license\`) (autonomous run: item - "the same licence files as the portable ZIP").
- Q: Does a run change `PRIVACY.md`, a public claim? → A: yes, the item's *Expected* names the
  change and the CLAUDE.md standing rule requires it in the same change as a change of what the
  installer writes; the wording is a factual addition only, and looking it over is owed to the
  maintainer (autonomous run: item | rule).
- Q: How is the installer's licence set kept equal to the portable ZIP's when a licence text is added
  later? → A: both take every `*.txt` of `doc\license\` by wildcard, so a new text reaches both
  without an edit; the two 7-Zip texts are named in both; the probe's set comparison (SC-002)
  proves equality - no new build-time check (autonomous run: conservative). Amended after review 1
  (NOTE 1): `tools/check_licence_files.py`, run by `build.cmd`, compares the two lists on every build.

## Assumptions

- Assumption (autonomous run): the README the portable ZIP carries (`README-portable.txt`) is not a
  licence file and is not installed - it describes the portable edition only.
- Assumption (autonomous run): the wizard's licence page (`setup/license.txt`, byte-equal to
  `LICENSE`) stays as it is; the installed `LICENSE.txt` comes from the repository's `LICENSE`, the
  same source the portable ZIP uses.
- Assumption (autonomous run): an installation is verified by a probe that compiles a copy of the
  installer script with its own `AppId` and name, without `[Icons]` / `[Run]` entries, installs it
  silently per user into `%TEMP%` and uninstalls it - the maintainer's real installation, shortcuts
  and settings are never touched.
- The installer compile and the probe need Inno Setup (present on the build machine: Inno Setup 7).

# Feature Specification: The portable registry-site check also scans the plug-ins

**Feature Branch**: `443-portable-regsites-plugins`
**Created**: 2026-12-01
**Status**: Draft
**Input**: User description: "Backlog item portable-regsites-check-skips-plugins - implement exactly what it describes." From backlog item portable-regsites-check-skips-plugins.

## Background

The portable edition (feature 428) keeps its configuration in a private registry hive of its own
folder and promises to keep nothing of its own in the user's registry. Code reaches the
configuration through the core's registry services, which the portable edition maps to that
hive; code that names the user's registry root (`HKEY_CURRENT_USER`) directly bypasses the
mapping. Every build runs a check (`tools/check_portable_regsites.py`) that requires each such
direct use to be classified with a `// portable: <why>` marker on the same line; an unclassified
use fails the build.

The check reads only the core's sources (`src/*.cpp`, `src/*.h`, `src/common/*.cpp`, reglib).
The plug-ins (`src/plugins/**`) and the shared headers `src/common/*.h` are never read, so a
plug-in that writes the user's registry directly would pass the build and break the portable
edition's promise unnoticed.

Measured at f257310a: the check prints `OK (33 classified sites)` (exit 0). With a temporary
plug-in source and a temporary `src/common` header, each holding an unmarked
`RegCreateKeyExW(HKEY_CURRENT_USER, ..., KEY_WRITE, ...)`, it still prints
`OK (33 classified sites)` (exit 0). The plug-in sources today use the user's registry root
directly in: Markdown Viewer (reads the OS light/dark setting), PictView *Set as Wallpaper*
(writes the wallpaper style values - on the user's request), the Registry Editor plug-in (its
own root list, reads of the two halves of `HKEY_CLASSES_ROOT`, key-identity reads, a delete of
the user's half on the user's request, and *Open Folder > Active Folder* writing regedit's
`LastKey` - on the user's request), ZIP's self-extractor settings (a table of root names for a
target directory read by the self-extractor on the machine where it runs). `src/common/*.h` has
no such use in code (comments only).

## Clarifications

### Session 2026-12-01

- Q: The item asks the check to find direct *writes* to `HKEY_CURRENT_USER`; should it classify
  only writes or every direct use, as it does for the core? → A: every direct use in code (the
  core's rule). A write is usually made through a handle opened earlier (PictView opens the key
  with set-value access, then writes through the handle; the Registry Editor writes through its
  root table), so a textual "write" detection would miss real writes; classifying every use is
  fail-closed and keeps one rule for core and plug-ins. (autonomous run: conservative)
- Q: Which plug-in source files are scanned? → A: every `.c`, `.cpp` and `.h` file under
  `src/plugins`, recursively, enabled and disabled plug-ins alike (a disabled plug-in can be
  switched on without anyone re-reading its code). (autonomous run: conservative)
- Q: `RegOpenCurrentUser` opens the same user key without naming the root; is it a direct use?
  → A: yes, it is counted and classified like the root name (the Registry Editor plug-in has one
  read). (autonomous run: conservative - closes a way around the check)
- Q: Does the build's behaviour for a plug-in change? → A: no; only markers (comments) are added
  to plug-in sources, plus the finding below. PRIVACY.md is unchanged: no stored data or network
  behaviour changes. (autonomous run: item)
- Q: The Registry Editor plug-in's *Open Folder > Active Folder* writes through a key handle
  whose creation it never checks (found while measuring, severity 3) - fix here? → A: yes
  (stop-rules rule 11, severity 5 or less): when the key cannot be created or opened, nothing is
  written and regedit is still started. (autonomous run: rule)
- Q: Does the check's new test run on every build? → A: no; it is a standalone unit test of the
  tool (`python -m unittest`), as the other tool tests; every build keeps running only the check
  itself. (autonomous run: conservative - the build's steps stay as they are)
- Q: How long may the wider scan take on every build? → A: it stays a fraction of the build: at
  most 2 seconds on the full tree. (autonomous run: conservative)

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A plug-in that writes the user's registry directly fails the build (Priority: P1)

A developer adds code to a plug-in (or a shared header in `src/common`) that opens the user's
registry root directly. The build stops at the portable registry-site check and names the file
and line, until the use is either moved to the program's registry services or classified with a
`// portable:` marker giving the reason.

**Why this priority**: it is the whole item - the portable edition's promise must not depend on
reviewers remembering plug-ins.

**Independent Test**: place an unmarked direct use in a temporary plug-in source and in a
temporary `src/common` header: the check exits 1 and lists both; mark them: it exits 0.

**Acceptance Scenarios**:

1. **Given** an unmarked direct use of the user's registry root in a plug-in source (any depth
   under `src/plugins`), **When** the check runs, **Then** it exits 1 and lists that file and line.
2. **Given** the same in a header directly in `src/common`, **When** the check runs, **Then** it
   exits 1 and lists it.
3. **Given** the use carries a `// portable: <reason>` marker on the same line, **When** the
   check runs, **Then** it counts the site as classified and exits 0.
4. **Given** the name appears only in a comment or a string literal, **When** the check runs,
   **Then** it is not a site.

---

### User Story 2 - The tree as it is passes, every plug-in site with its reason (Priority: P1)

Every direct use in the plug-ins today is classified with its reason, the two writes the item
names (PictView *Set as Wallpaper*, the Registry Editor's *Open Folder > Active Folder*) saying
that they change a Windows setting on the user's explicit request.

**Why this priority**: the build must stay green, and the markers are the record of why each
site is allowed.

**Independent Test**: run the check on the tree: exit 0, the site count rises from 33 by the
number of plug-in sites; every marker states a reason.

**Acceptance Scenarios**:

1. **Given** the tree of this feature, **When** the check runs, **Then** it exits 0 and reports
   the core's 33 sites plus every plug-in site.
2. **Given** the PictView wallpaper site and the Registry Editor's `LastKey` site, **When** a
   reader looks at them, **Then** each marker says the write is a Windows setting changed on the
   user's request.

---

### User Story 3 - *Open Folder > Active Folder* never writes through an invalid key (Priority: P3)

When the Registry Editor plug-in cannot create or open regedit's settings key, it writes
nothing and still starts regedit, instead of writing through an uninitialised handle.

**Why this priority**: a defect found on the way (severity 3); unreachable in practice.

**Independent Test**: code review (the failure of creating a key under the user's own registry
cannot be driven without changing the user's registry permissions).

**Acceptance Scenarios**:

1. **Given** the settings key cannot be created, **When** the user chooses *Open Folder > Active
   Folder*, **Then** no value is written and regedit starts.

### Edge Cases

- A use of the root name inside a block comment spanning lines, or inside a string literal (the
  Registry Editor's `L"HKEY_CURRENT_USER"` display names): not a site.
- A longer identifier containing the name (`HKEY_CURRENT_USER_LOCAL_SETTINGS`): not a site.
- A plug-in folder nested several levels deep (`zip/zip2sfx/`): scanned.
- Vendored third-party code under `src/common/dep`: not scanned (only headers directly in
  `src/common`).
- A source that is not valid UTF-8: read with replacement, still scanned.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The check MUST also scan every `.c`, `.cpp` and `.h` file under `src/plugins`,
  recursively.
- **FR-002**: The check MUST also scan every `.h` file directly in `src/common` (besides the
  `.cpp` files it scans already).
- **FR-003**: The check MUST treat every use of the user's registry root name in code (outside
  comments and string / character literals) and every use of `RegOpenCurrentUser` as a site that
  needs a `// portable:` marker on the same line, and MUST exit 1 listing each unclassified site
  as `<path>:<line>: <text>`.
- **FR-004**: Every site of the current plug-in sources MUST carry a marker with its reason; the
  PictView wallpaper write and the Registry Editor's `LastKey` write MUST say they change a
  Windows setting on the user's explicit request.
- **FR-005**: The check MUST keep its command line (`--help`, no arguments = scan the repository)
  and exit codes, and MAY take a `--root <dir>` that scans another tree (for its tests).
- **FR-006**: The check MUST have an automated test that proves an unmarked site in a nested
  plug-in source and in a `src/common` header fails, a marked one passes, and comments / literals
  / longer identifiers are ignored; the test MUST fail against the check of f257310a for the
  plug-in and header cases (negative control).
- **FR-007**: *Open Folder > Active Folder* MUST write regedit's `LastKey` only through a key it
  created or opened successfully, and MUST still start regedit when it could not.
- **FR-008**: No behaviour of the program changes otherwise; the build and the encoding guard stay
  green.

### Key Entities

- **Registry site**: a line of code that names the user's registry root directly (or opens the
  current user's key); classified = it carries `// portable: <reason>` on the same line.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: An unclassified direct use placed in a plug-in source or a `src/common` header
  fails the build's check (exit 1, file and line listed) - before: exit 0.
- **SC-002**: The check on this feature's tree exits 0 with 33 + (the plug-in sites) classified
  sites; every plug-in marker gives a reason.
- **SC-003**: The new test passes on this feature's check and fails for the plug-in and header
  cases with the check of f257310a.
- **SC-004**: `build.cmd` ends with `BUILD SUCCEEDED`; the encoding guard reports 0 findings.
- **SC-005**: The check on the full tree finishes within 2 seconds.

## Assumptions

- Assumption (autonomous run): the check stays a text scan of one line at a time, as for the core;
  a use split across lines by a macro is outside its reach (as today for the core).
- Assumption (autonomous run): `src/plugins/**/*.cs` and script files are not plug-in code built
  into the shipped modules and are not scanned.
- Assumption (autonomous run): the portable edition's registry snapshot probe (428) stays the
  runtime proof; this feature only widens the static check.

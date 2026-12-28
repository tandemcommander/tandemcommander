# Feature Specification: Only the intended libraries are loaded, every shipped binary is hardened, and the parts inside a release are known

**Feature Branch**: `560-dll-loading-hardening-sbom`
**Created**: 2026-12-28
**Status**: Draft
**Input**: From backlog item dll-search-order-hardening. "The core never restricts the DLL search order, its current directory follows the active panel, several DLLs that are not on the protected list are loaded by bare name, and plug-ins load with a plain `LoadLibraryW`. Merged: none of the 27 code binaries is marked `/CETCOMPAT`, `/Qspectre` is not used, and `fcremote.exe` has neither Control Flow Guard nor buffer security checks. Merged: no SBOM exists and nothing tracks CVEs in the vendored code." Expected: "`SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)` and `SetDllDirectoryW(L"")` early at start; `/DEPENDENTLOADFLAG:0x800`; plug-ins loaded with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS`; bare-name loads use full system paths; every shipped plug-in that loads its own helper DLL still works (probe per plug-in). Release builds link with `/CETCOMPAT` and compile with `/Qspectre`; `fcremote.exe` has `/GS` and CFG; a build check fails when a shipped binary lacks ASLR, high-entropy ASLR, NX, CFG or CET. A component manifest in the repository (name, version, licence, upstream URL per vendored component) feeds a CycloneDX SBOM attached to every release (`release.py artifacts` checks it) and a CI check that compares the versions with a vulnerability source and fails on a known critical CVE."

## Clarifications

### Session 2026-12-28 (autonomous run)

- Q: Measured: the dependency flag alone stops the program on a computer without an installed C++ runtime, because the runtime lies beside the program (feature 077). Which wins? → A: both - the flag is set and the program's manifest names its own runtime files, so they come from its folder and everything else from Windows (autonomous run: item *Expected* and rule of feature 077; measured)
- Q: What does a plug-in made by somebody else lose? → A: nothing it finds in its own folder (that now works also for its static imports); a library it asks for by bare name is no longer looked for in the current folder and in PATH (autonomous run: item *Expected*)
- Q: May the libraries of Spectre mitigation be required to build? → A: no; only the code of the repository is compiled with the mitigation, the build must work with the present toolset (autonomous run: conservative - constitution principle I)
- Q: Does a new entry in a vulnerability database turn the build of an unrelated change red? → A: no; the check is a workflow of its own (weekly, on a change of the component list, by hand), the build stays offline (autonomous run: conservative)
- Q: What about a critical entry that does not concern the shipped code? → A: it is recorded in the component list with the reason and the date; without a reason the check fails (autonomous run: conservative)
- Q: Does the text of the GitHub release change? → A: only so far that the SBOM is listed with the hashes of the other attached files (autonomous run: item - "attached to every release")

- Q: The FTP Client can use an OpenSSL library the user puts into the `utils` folder. Does that stay? → A: yes; the code loads both files by full path from there, and what they need is now also found in that folder (autonomous run: conservative)
- Q: Found while implementing: the default folders the item names (`LOAD_LIBRARY_SEARCH_DEFAULT_DIRS`) contain the program's folder, and libraries of Windows still took 7 of the 32 planted ones from there. Follow the letter or the aim? → A: the aim - the process searches System32 and folders added by `AddDllDirectory` only; a plug-in of others that asks by bare name for a library in the program's folder no longer finds it, its own folder works (autonomous run: *Problem* of the item, SC-001; measured 7 -> 0)
- Q: The Spectre option made two decoders slower by more than 5 %. Which wins? → A: the ZIP decoder's copy loop is left out of the mitigation by the compiler's own attribute (0 %); bzip2 (+11 to +15 %) is accepted - vendored code stays as published and the format is rare (autonomous run: conservative; `probe/result_speed.txt`)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A planted library is not loaded (Priority: P1)

A user keeps the portable edition in a folder where other files arrive, or browses a folder with a malicious library. The program starts and works with the libraries of Windows, never with the planted ones.

**Why this priority**: measured, eight libraries planted in the program's folder run before the program's own code.

**Independent Test**: a harmless marked library under the name of each system library the program uses is put into the program's folder, the browsed folder and a PATH folder; the program is started with all plug-ins loaded, and none of the marked libraries reports itself.

**Acceptance Scenarios**:

1. **Given** marked libraries in the program's folder, **When** the program starts and loads all shipped plug-ins, **Then** none is loaded and the program works.
2. **Given** marked libraries in the browsed (current) folder or in PATH, **When** the program is used, **Then** none is loaded, also for a name Windows does not have.
3. **Given** a computer without an installed C++ runtime, **When** the program starts, **Then** it uses the runtime files shipped with it.
4. **Given** the shipped plug-ins with helper libraries (7-Zip, PictView) and helper programs (File Comparator, Git Client), and the FTP Client, **When** their function that needs the helper is used, **Then** it works as before.
5. **Given** a program started from Tandem Commander, **When** it looks for its libraries, **Then** it finds them as if it was started from elsewhere.

### User Story 2 - Every shipped binary carries the usual protections (Priority: P2)

A company's scanner looks at the installed files and reports no missing protection.

**Independent Test**: the check reads every executable file of the Release tree; the tree of the previous version fails it.

**Acceptance Scenarios**:

1. **Given** a complete Release build, **When** its files are checked, **Then** every code file has ASLR with high entropy, no-execute, Control Flow Guard, shadow stack compatibility and a buffer security cookie, and every language file the first three.
2. **Given** a file without one of them, **When** the Release build ends, **Then** the build fails and names the file and the protection.
3. **Given** a processor with shadow stacks, **When** the program runs with all shipped plug-ins, **Then** shadow stacks are on and nothing ends unexpectedly.

### User Story 3 - The parts of a release are known (Priority: P2)

An administrator downloads a machine-readable list of the third-party parts of the version they install.

**Independent Test**: make the list from the repository, validate it against the published schema, compare it with the sources and with the licence notices.

**Acceptance Scenarios**:

1. **Given** the component list of the repository, **When** a build runs, **Then** it fails if a version there differs from the source or a vendored folder is not in the list.
2. **Given** a release being made, **When** its files are checked, **Then** a missing, foreign or outdated SBOM is a finding and the release text is refused.

### User Story 4 - A known vulnerability is noticed (Priority: P3)

The maintainer is told by a failed check when a critical vulnerability of a used version becomes known.

**Independent Test**: run the check with the present versions, and with an old version that has a known critical vulnerability.

**Acceptance Scenarios**:

1. **Given** the present versions, **When** the check runs, **Then** it lists what it found and passes.
2. **Given** a version with a known critical vulnerability, **When** the check runs, **Then** it fails and names the part and the vulnerability.
3. **Given** the vulnerability source does not answer, **When** the check runs, **Then** it fails with that reason, never passes as "nothing found".

### Edge Cases

- The program's folder has letters outside the code page, or is reached through a substituted drive.
- A Debug build uses other runtime files, which are not beside the program.
- A shell extension or an e-mail client of another maker runs inside the program and loads its own libraries.
- A plug-in registered with a relative path.
- A component without a released version (code taken over by hand, abandoned projects).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Before any other code of the program runs, it MUST remove the current folder and PATH from the places where libraries are looked for.
- **FR-002**: Every library the program and the shipped plug-ins need from Windows (needed at start, loaded later on demand, or loaded by name) MUST come from the system folder only.
- **FR-003**: The C++ runtime files shipped beside the program MUST be used without an installed runtime.
- **FR-004**: A plug-in and a language file MUST be loaded by full path; libraries a plug-in needs MUST also be found in the plug-in's own folder.
- **FR-005**: Programs started by Tandem Commander MUST find their libraries as before.
- **FR-006**: The build MUST fail when a source of the core or a shipped plug-in loads a library by bare name without restricting it to the system folder; an exception names its reason.
- **FR-007**: Release binaries MUST be built with shadow stack compatibility and Spectre mitigation (one function of the ZIP plug-in named in Clarifications left out); `fcremote.exe` and `sqlite.dll` MUST have buffer security checks, `fcremote.exe` also Control Flow Guard; language files of the 7-Zip plug-in MUST have ASLR.
- **FR-008**: A Release build MUST fail when a shipped file lacks ASLR, high-entropy ASLR, no-execute, Control Flow Guard, shadow stack compatibility, the security cookie or the restricted loading of its imports; files of Microsoft's runtime are checked for the first five.
- **FR-009**: The repository MUST hold a component list with name, version (or the reason why there is none), licence, upstream address, the used subset, local changes and the binaries that contain it, for every vendored component including those the item names; the build MUST compare it with the sources.
- **FR-010**: A CycloneDX SBOM MUST be made from the list for a version, the same bytes for the same input; the release build makes it, and `release.py artifacts` checks it.
- **FR-011**: A server check MUST compare the listed versions with a public vulnerability source, fail on a critical vulnerability not recorded as not concerning the product, and fail when the source cannot be asked.
- **FR-012**: `doc/third_party.txt` MUST name the versions it lacks (md4c, the Code Viewer's packages, PNGLite, NanoSVG).

### Key Entities

- **Component**: a third-party part: identity, version, licence, origin, subset, local changes, binaries, shipped or not, identifiers in vulnerability databases, recorded assessments.
- **Assessment**: a vulnerability's identifier, the verdict (not affected, corrected here), the reason, the date.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Of the 32 planted system libraries, 0 are loaded from the program's folder, the browsed folder and PATH (before: 8 from the program's folder), with all 21 plug-ins loaded.
- **SC-002**: All shipped plug-ins load; the functions that need a helper library or program pass their probes.
- **SC-003**: 0 of the shipped files lack a listed protection (before: every own code file lacks at least one).
- **SC-004**: Every third-party part of `doc/third_party.txt` is in the SBOM, and the SBOM is valid against the published schema.
- **SC-005**: The vulnerability check passes for the present versions and fails for a version with a known critical vulnerability.
- **SC-006**: Unpacking (LZMA, Deflate, ZIP) and checksums take no more than 5 % longer than before; bzip2 no more than 15 % (see Clarifications).

## Assumptions

- Assumption (autonomous run): the protections are those of Release builds, as with feature 167; Debug builds are not shipped. The search rules of the running program hold in both.
- Assumption (autonomous run): plug-ins that are off in `plugins.cfg`, and tools not shipped (`salopen`, `salext`, `sfx7zip`, `remove`, `translator`), are outside the checks.
- Assumption (autonomous run): an attacker who may replace the program's own files is outside the scope.
- Sending the SBOM anywhere, or a privacy change, is not part of this: the product itself makes no new connection.

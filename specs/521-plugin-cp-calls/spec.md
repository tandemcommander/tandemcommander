# Feature Specification: The compiler refuses code-page Windows file calls in the plug-ins

**Feature Branch**: `521-plugin-cp-calls`
**Created**: 2026-12-21
**Status**: Draft
**Input**: User description: "Backlog item forbid-code-page-windows-file-calls-in-plug-ins - implement exactly what it describes." From backlog item forbid-code-page-windows-file-calls-in-plug-ins.

## Background (measured at 4fb089cbe)

Feature 520 made the compiler refuse the code-page ("A") Windows file functions in the core:
`src/common/salnocpcalls.h`, included last by `src/precomp.h`, marks 188 functions `#pragma deprecated`
and makes C4995 an error; `tools/check_cp_calls.py` (run by every `build.cmd`) guards the marks.
The plug-ins receive names as UTF-8 (WTF-8) from the core too and are built without `UNICODE`, so a
plain `CreateFile(name)` in a plug-in is the same trap - but nothing guards them:

- No plug-in source or project includes `salnocpcalls.h`; `check_cp_calls.py` scans only `src/*`,
  `src/common/*` and `src/reglib/src/*`.
- A text scan with the guard's names (their un-suffixed macros included) over the 21 shipped plug-ins
  finds about 280 call-shaped uses (zip 78, shared plug-in code 36 - compiled into every plug-in that
  lists it, ftp 20, portables 19, undelete 19, sftp 18, pictview 17, renamer 14, dbviewer 11, regedt
  10, ...). Example: `src/plugins/checksum/misc.cpp` `SafeOpenCreateFile` falls back to
  `CreateFileA(fileName)` with the UTF-8 name when the conversion fails.
- Built in the x64 solution configurations (what ships): the 21 plug-ins that `plugins.cfg` turns on,
  their helpers `fcremote.exe` (File Comparator) and `tcgitaskpass.exe` (Git Client, built with
  `UNICODE`), and the vendored libraries `7za.dll`, `exif.dll`, `sqlite.dll`. The shell extension
  (`salextx64` / `salextx86`, C sources, no CRT) and `salopen`, `zip2sfx`, `sfx7zip`, `setup`,
  `remove`, `translator`, `tserver` are not built in the x64 configurations.
- Every shipped plug-in project except the Git Client helper is built without `UNICODE`.

## Clarifications

### Session 2026-12-21

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - not followed (procedure): it decides how the run works, not what is built; the run implements the item whole in any case
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it changes the run's stop limits, not the product; the run applies it as the batch's local rule says, and fix-log records it

### Questions answered by the run

- Q: How do the plug-ins get the header - "through the property sheets"? → A: each guarded project's
  own precompiled header (`precomp.h` of the plug-in) includes `salnocpcalls.h` as its **last**
  include, exactly as the core does; a source that does not use the precompiled header includes it
  after its own includes. A forced include (`/FI`) of a property sheet is processed before the
  plug-in's first line: Windows headers would come before the plug-in's own macros
  (`WIN32_LEAN_AND_MEAN`, `_WIN32_WINNT`, the `winsock2.h` order of FTP / SFTP), and any later header
  that declares a listed name would itself be refused. The shared property sheets of
  `src/plugins/shared/vcxproj/` (part of the plug-in SDK) are not changed; the header stays in
  `src/common/` and is not part of the SDK, so plug-ins of other authors are unaffected.
  (autonomous run: conservative - the item's *Approach* is a suggestion; the core's proven way)
- Q: Which projects are guarded? → A: every project built in the shipped (x64) configurations from
  the repository's own sources: the plug-ins that `plugins.cfg` turns on, and their helper programs
  `fcremote.exe` and `tcgitaskpass.exe` (also built with `UNICODE`: the guard costs nothing there and
  still refuses an explicit `...A` call). Vendored third-party code (`src/common/dep/**`, the 7-Zip
  library `7za.dll`, `exif.dll`, `sqlite.dll`, vendored C sources compiled into a plug-in without the
  precompiled header) is not changed, as in the core (feature 520). (autonomous run: item + rule)
- Q: The shell extension is named by *Expected*, but it is not built in the shipped configurations.
  → A: its sources get the guard too (its `precomp.h` includes the header last), and the run proves
  it compiles by building its project directly once; it stays out of `build.cmd` (it is not in the
  normal build) - the check then reports it as "not built" rather than failing it.
  The other projects outside the x64 build (`salopen`, `zip2sfx`, `sfx7zip`, `setup`, `remove`,
  `translator`, `tserver`) are not product code that ships and are reported, not guarded.
  (autonomous run: item - *Expected* names the shell extension; conservative for the rest)
- Q: What does "a plug-in that is off is reported, not failed" mean for the check? → A: a plug-in set
  to `off` in `plugins.cfg` is not built, gets no guard include, and the check prints it in a report
  line (its name and the number of call-shaped uses its text holds) without failing; a plug-in set to
  `on` whose precompiled header does not include the guard last fails the check (turning a plug-in on
  then needs the guard first). (autonomous run: item)
- Q: What happens to a place of a plug-in that calls a listed function? → A: as in feature 520: a
  place that passes a user's path or name (or one the plug-in builds from it) calls the wide function
  with the WTF-8 text converted (`SplU8ToW*` / the header-only helpers the plug-ins already use), or a
  service of the core that takes UTF-8; a place whose argument is ASCII by construction (a system DLL
  name, a resource, a fixed name) is converted when the wide call with the same argument is an exact
  equivalent; a code-page fallback after a refused conversion is removed (the function fails as with
  a name the file system cannot hold) unless a caller can reach it with code-page text, where it is a
  marked exception; a place whose conversion would change the plug-in interface or a vendored file is
  a marked exception with its reason (and the backlog item, when one exists).
  (autonomous run: rule - feature 520's rules, standing rule *Text and names*)
- Q: Are the marks and the check the same as the core's? → A: yes - the same mark
  (`#pragma warning(suppress : 4995) // code-page call: <reason>`), the same refusals (another way to
  switch C4995 off, a code-page `SHCNF_PATH` / `SHARD_PATH` flag, a listed A name given to
  `GetProcAddress`, a shlwapi code-page path function), extended to the guarded plug-in and helper
  sources and their projects; `--list` lists the plug-ins' exceptions too. (autonomous run: rule)
- Q: Is there a negative control for the plug-ins? → A: yes - `--negative-control` also compiles a
  scratch file through one shipped plug-in's recorded compile (its precompiled header and settings)
  and expects an added code-page call to fail with C4995 and the marked one to compile.
  (autonomous run: conservative - a guard that is never shown to fail proves nothing)
- Q: Are the portable editions compiled for the count and the guard too? → A: no separate count - only
  the core differs in code between the editions (`src/Directory.Build.props`: `TC_PORTABLE` is
  defined for `salamand.vcxproj` alone; the plug-ins ask at run time); the plug-ins compile the same
  code in both, so Debug and Release x64 are counted, and `build.cmd full` / `dist` build both
  editions with the guard. (autonomous run: item - measured)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A new code-page file call in a plug-in cannot be built (Priority: P1)

A developer (or an agent) writes `DeleteFile(name)` or `CreateFileA(...)` in a shipped plug-in or its
helper. The build stops with an error at that line, so the defect never reaches a user whose files
have accented, Chinese or long names.

**Why this priority**: it is the point of the item - the core is guarded since 520, the plug-ins not.

**Independent Test**: the negative control compiles a scratch file with a shipped plug-in's settings:
an added code-page call fails with C4995, the same call marked compiles.

**Acceptance Scenarios**:

1. **Given** the tree of this feature, **When** a source of a shipped plug-in or helper calls a listed
   code-page function directly, through the un-suffixed macro, or takes its address, **Then** the
   compiler reports error C4995 at that line and the build fails (Debug and Release).
2. **Given** the same call preceded by a marked exception line with a reason, **When** built, **Then**
   it compiles; the check lists it.
3. **Given** a plug-in set to `off`, **When** the check runs, **Then** it reports the plug-in and does
   not fail for it.

---

### User Story 2 - Plug-in places that pass a user's name work with every name (Priority: P2)

A user works with files and folders whose names lie outside the code page (accented letters outside
it, Chinese, an unpaired surrogate) or are long. The plug-in places that still passed such a name to
a code-page function now pass it whole to the wide function.

**Why this priority**: the visible part for users.

**Independent Test**: a GUI probe on the hidden desktop drives converted places that have a visible
effect with names outside the code page; pure decisions get `saltests` checks.

**Acceptance Scenarios**:

1. **Given** a file or folder named outside the code page, **When** a converted plug-in place acts on
   it, **Then** it acts on that file or folder (no `?`, no other name, no error the ASCII name does
   not get).
2. **Given** a text the strict conversion refuses, **When** a converted place gets it, **Then** it
   fails as with a name the file system cannot hold and touches no other file.

---

### User Story 3 - The plug-ins' exceptions are known and justified (Priority: P3)

The maintainer can list every place of a plug-in still allowed to call a code-page function, each with
its reason; the build fails when an exception has no reason or C4995 is switched off another way.

**Independent Test**: `python tools/check_cp_calls.py --list` prints the plug-ins' exceptions; a
scratch tree with a bare suppress in a plug-in makes the check fail.

**Acceptance Scenarios**:

1. **Given** the tree, **When** the check runs, **Then** it passes, lists the exceptions of the core
   and of the plug-ins, and reports the plug-ins that are off and the projects that are not built.
2. **Given** an exception without a reason, a `disable : 4995`, a code-page flag or a `GetProcAddress`
   of a listed A name in a guarded plug-in, or a guarded plug-in whose precompiled header does not
   include the guard last, **When** the check runs, **Then** it reports it and exits 1.

### Edge Cases

- Shared plug-in code (`src/plugins/shared/*.cpp`, `lukas/`, header-only rules) is compiled inside
  each plug-in that lists it, with that plug-in's precompiled header: it is converted once and is
  guarded in every guarded plug-in. A mark in a shared header is harmless for a plug-in of another
  author (a suppress of a warning that never fires).
- A plug-in method or member named like a Windows function (`OpenFile`, `GetDiskFreeSpace`) is renamed
  or marked as in 520.
- A plug-in source compiled without the precompiled header (`mdview` `remotefetch.cpp`) includes the
  guard itself; vendored C sources (`md4c.c`, libssh2) are not ours and stay unguarded.
- The Debug handle tracker of the plug-ins (`shared/mhandles.*`) wraps code-page functions by name:
  its wrappers are marked or converted, their callers are refused at their own line.
- Code the build does not compile (`#if 0`, Win32-only branches) is not seen by the compiler; the
  counts are taken in Debug and Release x64.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every shipped plug-in (on in `plugins.cfg`) and the helpers `fcremote.exe` and
  `tcgitaskpass.exe` see `src/common/salnocpcalls.h` after every Windows header in every source the
  repository owns, so a use of a listed function is error C4995 in Debug and Release.
- **FR-002**: Every plug-in place that passes a user's path or name (or one built from it) to a listed
  function calls the wide function (or a UTF-8 service of the core) instead.
- **FR-003**: A code-page fallback after a refused conversion is removed (the call fails as with a name
  the file system cannot hold), unless a caller can reach it with code-page text - then it is a marked
  exception; a fallback after any failure of the wide call is removed.
- **FR-004**: A place that stays on a code-page call is marked on the line before with
  `#pragma warning(suppress : 4995) // code-page call: <reason>`.
- **FR-005**: `tools/check_cp_calls.py` (run by every `build.cmd`) also scans the guarded plug-in and
  helper sources and their projects with the core's rules, fails when a shipped plug-in's precompiled
  header does not include the guard last or a source of a guarded project opts out of it without
  including the guard, lists the plug-ins' exceptions with `--list`, and reports - without failing -
  the plug-ins that are off and the projects outside the shipped build.
- **FR-006**: `--negative-control` also proves the guard on a shipped plug-in's recorded compile.
- **FR-007**: The shell extension's sources include the guard and compile with it (proved once by a
  direct build of its project; it is not part of the normal build).
- **FR-008**: The behaviour of every converted ASCII-only place is unchanged (same arguments, wide call).
- **FR-009**: `CLAUDE.md` (*Standing rules*, the 520 line) and `architecture/08-code-standards.md` say
  the rule covers the shipped plug-ins and helpers.

### Key Entities

- **Guarded project**: a project built for the shipped configurations from the repository's own
  sources (a plug-in that is on, its helper).
- **Exception**: a marked line with a reason (and an item slug when one exists).

## Success Criteria *(mandatory)*

- **SC-001**: 0 unmarked code-page call sites in the guarded projects, Debug and Release x64 (the
  compiler's own count before the conversion is recorded in `fix-log.md`).
- **SC-002**: The negative control fails the scratch build of a shipped plug-in with C4995 and compiles
  the marked call.
- **SC-003**: Every exception has a reason; the check lists them and reports the off plug-ins.
- **SC-004**: The build (`build.cmd full` and `build.cmd full release`), `saltests` and the encoding
  guard pass; a GUI probe of converted places with names outside the code page passes on the hidden
  desktop.

## Assumptions

- Assumption (autonomous run): the warning state set at the end of a plug-in's `precomp.h` is carried
  into every compiland through the precompiled header, as the negative control proves for the core.
- Assumption (autonomous run): CRT narrow file functions (`fopen`, `_open`, ...) are not Windows
  functions and stay outside this item, as in 520.
- Assumption (autonomous run): the plug-in interface (`src/plugins/shared/spl_*.h`) is not changed; a
  place whose conversion would need an interface change is a marked exception naming the item that
  covers it (`plugin-ansi-services-interface-decision` or a new Inbox item).
- Assumption (autonomous run): the off plug-ins' findings are not converted (they are not built or
  shipped; stop-rules rule 11 last line).

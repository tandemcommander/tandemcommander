# Feature Specification: The compiler refuses code-page Windows file calls in the core

**Feature Branch**: `520-forbid-cp-calls`
**Created**: 2026-12-21
**Status**: Draft
**Input**: User description: "Backlog item forbid-code-page-windows-file-calls-in-the-core - implement exactly what it describes." From backlog item forbid-code-page-windows-file-calls-in-the-core.

## Background (measured at caf7533e8)

The core keeps every path and name as UTF-8 text (precisely WTF-8, standing rule 066) but is built
without `UNICODE`: a plain `CreateFile(path)` is the code-page ("A") function, which reads the UTF-8
bytes as code-page letters. Such a call compiles silently and works with ASCII names; the defect
shows only with accented, Chinese or long names. Features 058-069, 519 and others each fixed sites of
this shape after users or reviews found them; nothing stops a new one.

- No `#pragma deprecated` and no use of warning C4995 exists in the core's sources (only in the
  vendored `wil` header).
- The attached trial header (the list of code-page file functions marked deprecated, `psapi.h` left
  out) forced into the 152 core `.cpp` files of `salamand.vcxproj` with `cl /Zs`, four configurations:
  **160 distinct sites** - Release 142, Debug 159 (adds 14 handle-tracking wrappers in
  `common/handles.cpp`, `common/heap.cpp` and two `olespy.cpp` sites), Release portable 143 / Debug
  portable 160 (adds one `salamdr5.cpp` site of the portable branch).
- Feature 519 converted the medium-effect places of the attached CSV (permissions of a move,
  compressed size, volume names, the UNC sign-in chain, the bug report's module path).
- The draft rule `ansi-api-on-utf8-path` of `tools/check_encoding.py` runs only with `--draft`
  (never in the build) and recognises a path by the name of a variable.
- `src/reglib` sources are compiled into the core with the core's precompiled header (their
  `#include "precomp.h"` is replaced by the core's `/Yu` header); the reglib folder's own `precomp.h`
  serves only the separate `regliba` tool project.

## Clarifications

### Session 2026-12-21

### Maintainer decisions

- Keep the core in UTF-8 with wrappers around the wide Windows functions; no rewrite to UTF-16 - the core works and most defects found come from elsewhere (2026-12-20) - binding
- Forbid the A versions of the file functions completely and allow only marked exceptions - the check must not depend on the name of a variable (2026-12-20) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - not followed (procedure): it decides how the run works, not what is built; the run implements the item whole in any case
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it changes the run's stop limits, not the product; the run applies it as the batch's local rule says, and fix-log records it

### Questions answered by the run

- Q: What is "the core"? → A: every C++ source compiled into `salamand.vcxproj` with the core's
  precompiled header (the `src/*.cpp`, `src/common/*.cpp` and `src/reglib/src/*.cpp` files of the
  project, and every header they include after `precomp.h`). Not the vendored C sources under
  `src/common/dep/` and not `shexreg.c` (C files without the precompiled header; `shexreg.c` belongs
  to the Explorer-extension registration, already wide since 519), not plug-ins and helper programs
  (`forbid-code-page-windows-file-calls-in-plug-ins`). (autonomous run: item)
- Q: Do `saltests`, the shell extension and the helper programs of the solution get the rule too? →
  A: no - they are separate projects with their own headers; `saltests` compiles shared `src/common`
  rules for testing, the helpers belong to `forbid-code-page-windows-file-calls-in-plug-ins`. The
  wrappers added here are tested by `saltests` as usual. (autonomous run: item - "in the core")
- Q: Which functions are refused? → A: the code-page ("A") variants of every Windows function that
  takes or returns a file-system path, a file name or a module/library name: the trial list plus the
  list review (e.g. `OpenFile`, `WinExec`, `LoadModule`, `SHCreateDirectoryExA`,
  `GetFinalPathNameByHandleA`, `GetVolumePathNamesForVolumeNameA`, `SetVolumeMountPointA`, registry
  hive files `RegLoadKeyA` / `RegSaveKeyA`..., `PlaySoundA`, `AddFontResourceA`,
  `ImageList_LoadImageA`, `SetDllDirectoryA`, `GetModuleHandleExA`, the other private-profile
  functions, `GetSystemWindowsDirectoryA`). Functions of headers the core does not include up front
  (`psapi.h`, `shlwapi.h`) are not on the compiler list (their later declaration would itself be
  refused); the core uses none of their path functions, and the check (FR-005) reports a call of the
  shlwapi path queries. Environment, kernel-object names and window texts are not file functions.
  (autonomous run: item, list review)
- Q: How is an exception marked, and what is "a reason"? → A: the line before the call holds
  `#pragma warning(suppress : 4995)` followed on the same line by the comment
  `// code-page call: <reason>`; a reason is at least a few words, and an exception of a place that
  has a backlog item of its own names that item's slug. Every other way to switch C4995 off or down
  in the core is refused by the check. (autonomous run: conservative)
- Q: What happens to a "harmless" place (ASCII by construction: a system library name, a resource
  number, a drive root, a fixed web address)? → A: when the wide call with the same literal or
  argument is an exact equivalent, it is converted (no exception needed); a place whose conversion
  would change behaviour or reach into an interface is a marked exception with its reason.
  (autonomous run: conservative - fewer exceptions keep the rule meaningful, an exact equivalent changes
  nothing)
- Q: What happens to a fallback to the A call after a wide call? → A: a fallback that runs after any
  failure of the wide call (`zip.cpp` deletes, `salamdr5.cpp` directory creation) is removed: it can
  act on another file whose code-page spelling matches. A fallback that runs only when the text cannot
  be converted is removed when every caller passes the core's own UTF-8 text (a text the strict
  conversion refuses is then not a name of the file system - the A call would fail or name another
  file) and the function then fails with `ERROR_INVALID_NAME`, as `SalCreateFile` does; one that a
  caller may reach with code-page text of an older plug-in is a marked exception naming
  `plugin-ansi-services-interface-decision`.
  (autonomous run: item - "remove fallbacks that cannot be reached or are harmful, mark the rest")
- Q: The plug-in interface method `CSalamanderGeneral::GetDiskFreeSpace` is renamed by the header
  macro to `GetDiskFreeSpaceA`. → A: it stays (the plug-in interface is maintainer-owned and
  append-only); its declaration and definition are marked exceptions. (autonomous run: rule)
- Q: Is the negative control a one-time measurement or a lasting check? → A: a lasting script that
  compiles a two-line file through the core's `precomp.h` with the core's settings and expects one
  added code-page call to fail with C4995 while the wide call and a marked exception compile; it runs
  in this feature for Debug and Release, installed and portable, and is run by `build.cmd full`.
  (autonomous run: conservative - a check that is not repeated proves nothing later)
- Q: What does `check_encoding.py` keep of the draft rule? → A: the draft rule
  `ansi-api-on-utf8-path` is removed; what the compiler cannot see - a code-page *flag* of a wide-less
  function (`SHChangeNotify` with `SHCNF_PATH` / `SHCNF_PATHA`, `SHAddToRecentDocs` with
  `SHARD_PATH` / `SHARD_PATHA`), a listed A function taken by name with `GetProcAddress`, a shlwapi
  path query - is reported by the new check (FR-005). (autonomous run: item)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A new code-page file call cannot be built (Priority: P1)

A developer (or an agent) writes `DeleteFile(path)` or `CreateFileA(...)` in the core. The build
stops with an error at that line, in Debug and Release, installed and portable edition, so the
defect never reaches a user who has accented, Chinese or long names.

**Why this priority**: it is the point of the item - every earlier fix of this class came after a user
lost an operation to it.

**Independent Test**: the negative-control script adds one call to a scratch file compiled with the
core's settings and sees the build fail; removing it, the file compiles.

**Acceptance Scenarios**:

1. **Given** the tree of this feature, **When** a core source calls a listed code-page function
   directly, through the un-suffixed macro, or takes its address, **Then** the compiler reports error
   C4995 at that line and the build fails.
2. **Given** the same call preceded by a marked exception line with a reason, **When** built, **Then**
   it compiles; the check lists it.
3. **Given** the wide variant of the function, **When** built, **Then** it compiles without a mark.

---

### User Story 2 - Places that pass a user's name work with every name (Priority: P2)

A user works in folders with accented, Chinese or long names: the places that still passed such a
name to a code-page function now pass it whole through the wide wrappers (current folder set for
started programs, file-system type of a network folder, free space in Drive Information, icons of
programs, the panel's Explorer notifications, ...).

**Why this priority**: the visible part for users; most medium-effect places were fixed by 519.

**Independent Test**: a GUI probe on the hidden desktop drives the converted places that have a
visible effect with names outside the code page; `saltests` checks the new wrappers.

**Acceptance Scenarios**:

1. **Given** a folder named with letters outside the code page, **When** the converted places run on
   it, **Then** they act on that folder (no `?`, no other name, no error the ASCII name does not get).
2. **Given** a text the wide conversion refuses, **When** a converted wrapper gets it, **Then** it
   fails with `ERROR_INVALID_NAME` and touches no file.

---

### User Story 3 - The exceptions are known and justified (Priority: P3)

The maintainer can list every place still allowed to call a code-page function, each with its reason
and, where one exists, the backlog item that will remove it. The build fails when an exception has no
reason, or C4995 is switched off another way.

**Independent Test**: `python tools/check_cp_calls.py --list` prints the exceptions; a scratch copy with
a bare `#pragma warning(suppress : 4995)` makes the check fail.

**Acceptance Scenarios**:

1. **Given** the tree, **When** the check runs, **Then** it lists every exception with file, line and
   reason and ends `TOTAL: 0`.
2. **Given** an exception without a reason, a `disable : 4995`, a code-page `SHCNF_PATH` flag or a
   `GetProcAddress` of a listed A name, **When** the check runs, **Then** it reports it and exits 1.

### Edge Cases

- A class method named like a Windows function (`GetDiskFreeSpace` of the plug-in interface) is
  renamed by the SDK macro: its declaration and definition are marked exceptions.
- The handle-tracking wrappers of Debug (`C__Handles::CreateFileA` ...) forward whatever their caller
  passes; the caller is refused at its own line (the member's name is the refused identifier), the
  wrapper definitions are marked exceptions.
- A header included after `precomp.h` that declares a listed function would itself be refused: such
  headers are included by the list header before the marks, or their functions are not listed.
- Code that the build does not compile (`#if 0`, other compilers' branches) is not seen; the counts are
  taken in all four configurations.
- An exception in a header is found by the check too (headers are scanned).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: One header under `src/common/` lists the code-page file functions of Windows, is included
  by the core's `precomp.h` after every Windows header, and makes any use of a listed identifier an
  error (C4995) in every core configuration (Debug, Release; installed, portable).
- **FR-002**: Every place of the core that passes a user's path or name to a listed function calls a
  wide wrapper instead, unless a backlog item of its own covers it; such an exception names the item.
- **FR-003**: A fallback to the code-page call after any failure of the wide call is removed; a
  fallback after a refused conversion is removed (the function fails with `ERROR_INVALID_NAME`) unless
  it serves older plug-ins, where it is a marked exception.
- **FR-004**: A place that stays on a code-page call is marked on the line before with
  `#pragma warning(suppress : 4995) // code-page call: <reason>`.
- **FR-005**: A check (`tools/check_cp_calls.py`) run by every `build.cmd` lists the exceptions with
  `--list`, and fails on: an exception without a reason; C4995 disabled, lowered or pushed off any
  other way outside the list header; `SHCNF_PATH`/`SHCNF_PATHA`/`SHARD_PATH`/`SHARD_PATHA`; a listed A
  function named in a string (taken with `GetProcAddress`); an un-suffixed shlwapi path query.
- **FR-006**: A negative control (`tools/check_cp_calls.py --negative-control`) compiles a scratch file
  through the core's `precomp.h` and settings and passes only when an added code-page call fails with
  C4995 and the wide call and a marked exception compile; `build.cmd full` runs it.
- **FR-007**: `CLAUDE.md` (*Standing rules*) and `architecture/08-code-standards.md` state the rule;
  the draft rule `ansi-api-on-utf8-path` is removed from `tools/check_encoding.py`.
- **FR-008**: Behaviour of every converted ASCII-only place is unchanged (same arguments, wide call).
- **FR-009**: New wrappers live in `src/common/salfileio.*` (or next to their family) with `saltests`
  checks of their decisions.

### Key Entities

- **Forbidden list**: the code-page Windows functions that take or return a path, name or module name.
- **Exception**: a marked line with a reason (and an item slug when one exists).

## Success Criteria *(mandatory)*

- **SC-001**: 0 unmarked code-page call sites in all four configurations (from 160 at caf7533e8).
- **SC-002**: The negative control fails the scratch build in Debug and Release, installed and portable.
- **SC-003**: Every exception has a reason; the check lists them, the build runs the check.
- **SC-004**: The build, `saltests` and the encoding guard pass; a GUI probe of the converted places
  with names outside the code page passes on the hidden desktop.

## Assumptions

- Assumption (autonomous run): the warning state set in `precomp.h` is carried into every compiland
  through the precompiled header; the negative control proves it for the real settings.
- Assumption (autonomous run): CRT narrow file functions (`fopen`, ...) are not Windows functions and
  are outside this item; the three `fopen` fallbacks of `pack1.cpp` / `pack2.cpp` are noted in
  `fix-log.md`.
- Assumption (autonomous run): a place listed by a parked or open item (`encoding-sites-069-chose-not-to-convert`,
  `plugin-ansi-services-interface-decision`, `lossy-code-page-fallbacks-for-icons-shares-and-streams`)
  becomes an exception naming that item rather than being converted here.

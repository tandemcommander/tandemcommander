# Feature Specification: Core places that pass UTF-8 paths to code-page Windows calls with a visible effect

**Feature Branch**: `519-code-page-path-calls`
**Created**: 2026-12-21
**Status**: Draft
**Input**: User description: "Backlog item moving-with-permissions-reads-them-by-a-code-page-call - implement exactly what it describes." From backlog item moving-with-permissions-reads-them-by-a-code-page-call.

## Background (measured at 29abcf300)

The program keeps every path and name as UTF-8 text (precisely WTF-8, standing rule 066) but is
built without `UNICODE`, so a plain Windows call is the code-page ("A") function: Windows reads the
UTF-8 bytes as code-page letters and looks for another name. A scratch script called each A
function exactly as the program does (with the UTF-8 bytes) and the wide (W) function with the true
name, on the same real files under `%TEMP%` (no administrator rights):

| Call (site) | ASCII name | Czech name | Chinese name | 300-character path |
|---|---|---|---|---|
| read permissions (move with permissions) | A OK, W OK | A error 2, W OK | A error 2, W OK | A error 2, W OK |
| size on disk of a compressed file (Occupied Space) | A = W = 8192 | A error 2, W 8192 | A error 2, W 8192 | A error 2 |
| volume behind a mount folder (junction to the D: volume root) | `Zalohy`: A = W = the D: volume | `Zálohy`: A error 2, W the D: volume | - | - |
| listing a UNC folder (`\\localhost\C$\...\<dir>\*.*`) | A OK, W OK | A error 3, W OK | - | - |

By reading:

1. **Move with permissions** (F6 within one drive, Copy/Move option *Copy security*): the source's
   owner, group and access list are read with the A call; for an accented, Chinese or too long path
   the read fails and the user gets the "cannot read the permissions" question; Cancel stops the move.
2. **Calculate Occupied Space** on a compressed or sparse file: the A call fails, the user gets
   "Unable to get compressed file size for file ..." and the uncompressed size is counted.
3. **A UNC path that cannot be listed** (`\\server\share\...` before a sign-in): the share root is
   listed with the A call and connected with the A `WNetAddConnection3` (in a helper thread and
   with Windows' sign-in dialog); a server or share name outside ASCII reaches Windows as other
   letters - the user gets an error instead of Windows' sign-in dialog. The plug-in service
   `SalWNetAddConnection2Interactive` (UTF-8 `NETRESOURCE` by interface 104; only the Network
   plug-in calls it, which is off) also passes its strings to A calls. A last fallback asks the shell
   (`SHGetFileInfo` A) to make the path reachable.
4. **The volume of a path** (`GetVolumeNameForVolumeMountPoint` A): a mount folder whose path holds a
   letter outside ASCII has no volume for the program - the same-volume decision of a move errs to
   "different volumes" (copy + delete, slower), Drive Information shows no mount point and volume
   GUID, the SSD test and Undelete's volume services find no volume.
5. **The program's own path** (`GetModuleFileName` A): the bug report's *Module Name* line carries
   the code-page form ('?' for letters outside the code page); the start-up registration of the
   Explorer extension uses the same code-page form (and writes the registry value through the code
   page). That registration is not reachable in the shipped configuration: the extension DLLs are
   built only in the *Utils* configurations and are neither in the Release output nor the installer.

## Clarifications

### Session 2026-12-21

- Q: Which sites does the feature change? → A: Exactly the sites the item names: the permissions read
  of a move (`worker.cpp` `DoMoveFile`), the size on disk (`fileswn6.cpp` `atCountSize`), the UNC
  check-and-connect chain (`drivelst.cpp` `CheckAndConnectUNCNetworkPath`, the connection helper
  thread, `RestoreNetworkConnection` including its plug-in route, `shiconov.cpp`
  `SHGetFileInfoAux`), the volume name (`salamdr1.cpp` `HasTheSameRootPathAndVolume`,
  `PathsAreOnTheSameVolume`, `salamdr7.cpp` `GetResolvedPathMountPointAndGUID`) and the program's
  path (`bugreprt.cpp` module line, `salamdr1.cpp` Explorer-extension registration with
  `shexreg.c`). Other code-page calls belong to `forbid-code-page-windows-file-calls-in-the-core`.
  (autonomous run: item)
- Q: Is the retry of the size on disk with the 8.3 name still needed? → A: No - it existed because the
  code-page name of a file could differ from the true name; the wide call uses the exact name, so a
  "file not found" means the file is gone and an 8.3 retry would answer for nothing better. It is
  removed. (autonomous run: item Approach asks to check it; conservative - an exact name is never
  replaced by another name)
- Q: The pre-Windows-7 branches of `RestoreNetworkConnection` (CredUI A dialogs) and its mapped-drive
  branch (`name != NULL`, replaced by `RestoreNetworkDriveW` in 264) cannot be reached (Windows 11+,
  no caller passes a drive). Keep them? → A: The function is rewritten wide for what is reachable
  (Windows 7 and later, no drive letter); the unreachable code-page branches are removed rather than
  converted. Behaviour on the supported systems is unchanged. (autonomous run: conservative - no
  reachable behaviour changes; constitution IV, Windows 11+)
- Q: The plug-in service `SalWNetAddConnection2Interactive` receives a `NETRESOURCE` of `char*`: what
  encoding? → A: UTF-8, as every `char*` path crossing the interface since 104
  (`architecture/06`); the only caller (Network plug-in) builds it from UTF-8. The signature and the
  interface version do not change. Text that is not valid UTF-8 is refused (`ERROR_INVALID_NAME`),
  never converted through the code page. (autonomous run: rule - CLAUDE.md UTF-8 names, plug-in ABI
  append-only)
- Q: The Explorer-extension registration is unreachable in the shipped build: fix or leave? → A: Fix it
  (the item's Notes ask for both sites, and the ban of `forbid-code-page-windows-file-calls-in-the-core`
  needs no exception then); verified by build and reading only, recorded as not driven - a probe must
  not write the shell-extension registration of the maintainer's machine. (autonomous run: item)
- Q: The bug report's line when the program's path cannot be read wide or does not fit? → A: The line
  says the path could not be read; it never carries a cut or code-page path. (autonomous run: rule -
  a path is never cut)
- Q: Does "never cut" for the volume name (FR-005) also widen the volume walks' own `MAX_PATH`-byte
  buffers (`HasTheSameRootPathAndVolume`, `PathsAreOnTheSameVolume`, and the plug-in service
  `ResolveLocalPathWithReparsePoints` that fills them)? → A: No - the new volume-name call converts
  whatever path it is given whole and never cuts it; the walks' buffers are an older limit outside
  the item (the reparse walk is a plug-in service with a `MAX_PATH` contract). If the run finds that
  limit reachable with a visible effect, it is a finding under stop-rules rule 11. (autonomous run:
  conservative - item scope, plug-in ABI unchanged)
- Q: How is the UNC chain verified without a share that refuses the current user? → A: A Debug-only
  probe seam (absent from Release, like 285's `TC_PROBE_UNC_SIGNIN`) logs the exact root that is
  listed and connected and can stand in for Windows' answer; Windows' real dialog for a non-ASCII
  share is a person's check on the release checklist. (autonomous run: rule - stop-rules §2.9, the
  precedent of 285)

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it is about how a run works, not what is built (SKILL.md step 3.0); the run follows the same limits from CLAUDE.local.md of this batch, which state the same counts

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Moving a file with its permissions (Priority: P1)

A user moves files and folders to another folder of the same drive with the Copy/Move option to keep
the permissions. The names hold accented or Chinese letters, or the path is longer than the classic
Windows limit.

**Why this priority**: It is the item's main point; today the move asks a misleading question and
Cancel stops the move.

**Independent Test**: A probe moves files with an explicit access entry (ASCII control, Czech,
Chinese, a 300-character path, a Czech folder) with the option on and checks that no question
appears, the item is at the target, and its owner, group and access list equal the source's.

**Acceptance Scenarios**:

1. **Given** a file named with Czech letters and an explicit access entry, **When** the user moves it
   (F6) within the drive with *Copy security* on, **Then** no permission error appears and the target
   keeps the owner, group and access list of the source.
2. **Given** the same for a Chinese name, a folder with a Czech name and a path of 300 characters,
   **Then** the same.
3. **Given** an ASCII name (control), **Then** the behaviour is as before.

### User Story 2 - Occupied space of compressed files (Priority: P2)

**Why this priority**: an error box and a wrong total for every accented compressed file.

**Independent Test**: Calculate Occupied Space on a folder with compressed files named in ASCII,
Czech, Chinese and with a long path: no error box, the size on disk is the compressed size.

**Acceptance Scenarios**:

1. **Given** compressed files with accented, Chinese and long paths, **When** the user calculates the
   occupied space, **Then** no "Unable to get compressed file size" message appears and the result
   counts the compressed size.

### User Story 3 - Volume of a mount folder (Priority: P3)

**Independent Test**: Drive Information on a mount folder named `Zálohy` (a junction to another
volume's root) shows the mount point and the volume GUID as for an ASCII name.

**Acceptance Scenarios**:

1. **Given** a mount folder whose path holds a letter outside ASCII, **When** the user opens Drive
   Information there, **Then** the mount-point and volume lines are filled as for an ASCII name.
2. **Given** two paths under such a mount folder, **When** the program decides whether a move is
   within one volume, **Then** it reads the volume of each path (not "cannot tell").

### User Story 4 - Signing in to a UNC path with a non-ASCII name (Priority: P3)

**Independent Test**: not drivable without a share that refuses the current user (and Windows'
dialog cannot be driven on the hidden desktop): a Debug probe seam records the exact root that is
listed and connected; the dialog itself is a person's check.

**Acceptance Scenarios**:

1. **Given** a panel path `\\server\Zálohy\dir` that cannot be listed because a sign-in is needed,
   **When** the user opens it, **Then** the program lists and connects exactly `\\server\Zálohy` and
   Windows' sign-in dialog appears as for an ASCII share.

### User Story 5 - The program's path in the bug report (Priority: P4)

**Acceptance Scenarios**:

1. **Given** the program installed in a folder named outside the code page, **When** a bug report is
   written, **Then** its *Module Name* line names the true path in UTF-8.

### Edge Cases

- A path whose wide form is longer than the classic limit: the `\\?\` form where Windows needs it,
  never cut.
- A path that is not valid WTF-8 (unexpected): the call fails with "invalid name" - never a code-page
  conversion.
- A folder name ending with a space or dot (moved under its old name): it keeps the trailing
  backslash trick or the `\\?\` form - never trimmed to another name.
- Esc during the background connection attempt: as before (cancel).
- A plug-in `NETRESOURCE` with text that is not UTF-8: refused with `ERROR_INVALID_NAME`.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Reading the permissions of a moved item MUST use the whole, exact name (UTF-8 to UTF-16,
  the long form when long) - for files and folders, accented, Chinese and long paths.
- **FR-002**: The size on disk of a compressed or sparse file MUST be read with the whole, exact name;
  no retry with another (8.3) name.
- **FR-003**: Checking, connecting and making reachable an unlistable UNC path MUST hand Windows the
  exact server and share name (wide), in the background attempt, in Windows' sign-in dialog and in
  the shell fallback; the messages stay those of today.
- **FR-004**: The plug-in network-connection service MUST pass the plug-in's UTF-8 strings whole and
  exact to Windows; its signature and the plug-in interface version do not change.
- **FR-005**: The volume name of a path MUST be read with the wide call (whole path, `\\?\` when long,
  never cut) at every site of the item.
- **FR-006**: The bug report's *Module Name* line MUST carry the program's true path in UTF-8, or say
  it could not be read; never a code-page or cut form.
- **FR-007**: The Explorer-extension registration MUST take the program's folder wide and write and
  read the registered path wide.
- **FR-008a**: A Debug-only seam MAY record the UNC root that is listed and connected (and stand in for
  Windows' answer) for the probe; it MUST NOT exist in Release builds.
- **FR-008**: Nothing else changes: messages, questions, registry layout, plug-in interface.

### Key Entities

- **Path**: UTF-8 (WTF-8) text of a file, folder, share or mount point; converted whole to UTF-16 at
  the Windows boundary.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Moving with permissions: 0 permission errors and identical owner, group and access list
  for Czech, Chinese, long-path files and a Czech folder (before: an error for each).
- **SC-002**: Occupied space: 0 error messages for compressed accented, Chinese and long-path files;
  the counted size equals the size on disk Windows reports.
- **SC-003**: Drive Information on a mount folder named with a non-ASCII letter shows its mount point
  and volume (before: empty).
- **SC-004**: The UNC chain lists and connects the exact root (Debug seam log), 0 code-page calls left
  at the item's sites.
- **SC-005**: The encoding guard, the build and `saltests` pass; ASCII controls behave as before.

## Assumptions

- Assumption (autonomous run): Windows 11 or later (constitution IV); the code paths for Windows
  before 7 are not kept.
- Assumption (autonomous run): Windows' sign-in dialog and a real share with a non-ASCII name that
  refuses the current user cannot be produced on this machine without administrator rights; that
  check is owed to a person (release checklist).
- Assumption (autonomous run): the Explorer-extension registration cannot be driven safely (it would
  write the machine's shell-extension registration); verified by reading and build.

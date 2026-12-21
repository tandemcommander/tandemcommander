# Closing report - 519-code-page-path-calls
Backlog item: moving-with-permissions-reads-them-by-a-code-page-call - Core places that pass UTF-8 paths to code-page Windows calls with a visible effect
Outcome: closed

## What changed

The core (built without `UNICODE`) handed its UTF-8 paths to code-page (A) Windows functions in five
places named by the item and the four items merged into it. Each now calls the wide function on the
whole path:

- **Move with permissions** (`worker.cpp` `DoMoveFile`): `SalGetNamedSecurityInfo` - a move within one
  drive with *Copy security* no longer stops with "Error Reading or Writing Owner or Permissions" for a
  Czech, Chinese or long name, file or folder.
- **Occupied space** (`fileswn6.cpp` `atCountSize`): `SalGetCompressedFileSize` (new in `salfileio.h`);
  the retry through the 8.3 name is removed (not needed by the wide call).
- **Volume names** (`salamdr1.cpp` `HasTheSameRootPathAndVolume`, `PathsAreOnTheSameVolume`;
  `salamdr7.cpp` `GetResolvedPathMountPointAndGUID`): `SalGetVolumeNameForVolumeMountPointU8` (new;
  as is below `MAX_PATH` units, `\\?\` from `MAX_PATH` on). Drive Information shows the mount point and
  GUID of a mount folder named outside ASCII. `GetResolvedPathMountPointAndGUID` refuses a path of
  `MAX_PATH` bytes or more (it overran a stack buffer before).
- **UNC listing and sign-in** (`drivelst.cpp`): `CheckAndConnectUNCNetworkPath` takes the root whole
  (heap, UTF-8 + UTF-16), lists it with `FindFirstFileW`, tries the background connection with
  `NonBlockingWNetAddConnection3W`, signs in with `ConnectUncRootW` (the Windows 7+ flow of the removed
  `RestoreNetworkConnection`, same messages) and calls the shell with `SHGetFileInfoAuxW`
  (`shiconov.cpp`). The code only Windows XP / Vista and mapped drives reached is removed (ANSI
  background attempt, `GetUserName`, CredUI typedefs). The plug-in service
  `SalWNetAddConnection2Interactive` keeps its signature and now calls
  `SalWNetAddConnection2InteractiveU8` (`WNetAddConnection2W`, UTF-8 strings per interface 104, only the
  fields Windows reads). Debug seam `TC_PROBE_UNC_LOG` / `_LIST_ERR` / `_CONNECT_ERR`.
- **The program's own path** (`bugreprt.cpp`): `Module Name:` from `SalGetModuleFileNameU8` (new) and,
  after review 1, `Command Line:` from `GetCommandLineW`, both UTF-8, whole or "(cannot be read)".
  The Explorer-extension registration (`salamdr1.cpp`, `shexreg.c/.h`) reads, checks and writes the DLL
  path wide; it is not reachable in the shipped build (the DLLs are not built for Release x64).

Maintainer decisions: "one feature, never split" - followed; "ten attempts / ten reviews" - a procedure
decision, not followed as such (the batch's same limits applied through CLAUDE.local.md).

## CHANGELOG entry (no `[Unreleased]` section in the tree - for the maintainer to add)

- **Names outside the system code page broke five operations** (feature 519). With a Czech, Chinese or
  other name outside the system code page, or a long path:
  - moving a file or folder within one drive with *Copy security* on stopped with "Error Reading or
    Writing Owner or Permissions" - it now moves and keeps owner, group and permissions;
  - *Calculate Occupied Space* said "Unable to get compressed file size" for compressed files on drives
    without short (8.3) names - the size on disk is now counted;
  - *Drive Information* in a mount folder named outside ASCII showed no mount point and no GUID path -
    both are shown now;
  - a network share named outside the code page could not be listed, connected or signed in to when
    Windows first refused it - Windows' sign-in dialog now gets the share's real name;
  - a crash report written by a copy installed in such a folder showed `?` in the program's path and
    command line - both are written exactly.

  Limits: the volume checks still work on paths of at most 259 bytes of UTF-8 (a longer one is not
  resolved through mount points).

## Measurements (before / after, commands)

- `python specs/519-code-page-path-calls/probe/measure_api.py <folder> D:\` at HEAD0 29abcf300 and
  again after the change (the facts are Windows': unchanged): the A function with the UTF-8 bytes fails
  (2 / 3) for Czech, Chinese and 300-character paths in `GetNamedSecurityInfo`, `GetCompressedFileSize`,
  `GetVolumeNameForVolumeMountPoint` (junction `Zálohy`) and `FindFirstFile` over UNC; the W function
  works on the same files.
- GUI probe `probe/cp519_probe.ps1` on the hidden desktop (`tools/run_on_hidden_desktop.ps1`):
  before (build of HEAD0's sources) PASS 18 / FAIL 8 (`probe/result_before.txt`): MOVE-CZ, -ZH, -LONG,
  -DIRCZ (the permission error, nothing moved), OCC-INTL-OTHER (the size error on D:, no 8.3 names),
  DRV-CZ (empty mount point and GUID), UNC-BG and UNC-SIGNIN (no seam); after PASS 26 / FAIL 0 / NOT
  DRIVEN 0 (`probe/result_after.txt`, run again after review 1 with the same result). Registry restored
  and identical (SHA-256), fixture removed every time.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` -> BUILD SUCCEEDED (Debug x64).
- `saltests` -> 662,134 checks, 0 failed (`TestWrappers519` in `src/saltests/cp519_tests.inc`: real
  NTFS-compressed Czech / Chinese / long files, the temp volume's root and its `\\?\` form, junctions
  named `Zálohy` to that root below and above `MAX_PATH`, small buffers, invalid UTF-8, the program's own
  path; the A calls are asserted to fail on the same names). Its first version failed for the junction
  over `MAX_PATH` (the trailing backslash) - fixed and recorded.
- Probe 26 / 0 (above).
- No A call with a path left at the item's sites (Grep over the nine files).

## Reviews (findings and what was done)

- Read-only second opinions: `agy` at its quota; `codex` - two small regressions (the plug-in service
  read `lpComment`; the registration took a folder for the DLL), both fixed in 1d3936224; one inherited
  defect (the volume walk cuts at `MAX_PATH` bytes) - Inbox.
- Review 1 (independent, refute-first): no MUST; the two SHOULDs above; NOTE on the bug report's
  command line (fixed) and the service comment (fixed). It also listed a real UNC share by name without
  the seam (error 67 for the missing share, the wide pattern works).
- Review 2 (fresh, with the previous findings): no MUST; both fixes confirmed; SHOULDs only about the
  strength of the probe's proof (recorded as limits in `fix-log.md`); NOTE on dead code (Inbox).

## Owed to a person (the lines added to the release checklist)

2 checks added to `manual-checks-owed-before-the-next-release`: Windows' real sign-in dialog for a share
named outside the code page; a crash report from a copy running in such a folder.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- `GetResolvedPathMountPointAndGUID` copied its input into a `MAX_PATH` stack buffer with `strcpy`
  (overrun for a longer path, reachable from plug-ins through `IsPathOnSSD` / Undelete): now refused.
- The bug report's `Command Line:` line (code page -> UTF-8, whole).

## New Inbox items (slug - title)

- `volume-checks-cut-a-path-at-max-path-bytes-before-resolving` - Volume checks cut a path at MAX_PATH
  bytes before resolving reparse points (severity 4, review:519)
- `dead-sign-in-dialog-and-strings-left-after-the-old-network` - Dead sign-in dialog and strings left
  after the old network reconnect code was removed (severity 1, review:519)

---
title: Core places that pass UTF-8 paths to code-page Windows calls with a visible effect
type: bug
status: in-progress
severity: 5
area: file-ops
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: 2026-12-21 29abcf300
effort: L
feature: 519
related: [bug-report-module-line-install-path, forbid-code-page-windows-file-calls-in-the-core, logging-in-to-an-inaccessible-unc-path-with-a-non-ascii, occupied-space-of-a-compressed-file-fails-for-accented-names, the-core-reads-volume-names-with-the-code-page-api-on-utf-8]
depends-on: []
reason: -
---

# Core places that pass UTF-8 paths to code-page Windows calls with a visible effect

## Problem

When a user moves a file within one drive and asks to keep the permissions, the program reads them with
the code-page function and hands it a UTF-8 path. With an accented letter in the path, or with a path
over the Windows limit, the read fails and the user gets an error about permissions.

Merged from `occupied-space-of-a-compressed-file-fails-for-accented-names` (Occupied space of compressed or sparse files fails for accented names):

Calculating occupied space asks Windows for the size on disk of each compressed or sparse file. It uses
the code-page function with a UTF-8 path, so for an accented or long path the user gets an error and the
uncompressed size is counted instead.

Merged from `logging-in-to-an-inaccessible-unc-path-with-a-non-ascii` (Logging in to an inaccessible UNC path with a non-ASCII share name uses code-page APIs):

When a panel changes to a UNC path (`\\server\share\...`) that cannot be listed (for example
because the user has to log in to the server first), Tandem Commander checks the share root
and connects to it so that Windows can ask for a user name and password. The share root is
taken from the panel path, which is UTF-8, but it is handed to the code-page (ANSI) Windows
calls. A server or share name with any non-ASCII character (even a Czech one on a Czech
system) then reaches Windows as different bytes: the check and the connection go to a name
that does not exist, and the user gets an error instead of the login dialog.

Merged from `the-core-reads-volume-names-with-the-code-page-api-on-utf-8` (The core reads volume names with the code-page API on UTF-8 paths):

The core is built without `UNICODE`, so its calls of `GetVolumeNameForVolumeMountPoint` are the
code-page (A) function - and they get the core's UTF-8 paths. A mount folder whose path holds a
character outside ASCII has no volume name for the core: the volume checks end on "cannot tell"
(`"fail"` / `numOfGetVolNamesFailed`), Drive Information's mount-point line and the SSD test of
the path find no volume. This breaks the standing rule "never pass UTF-8 paths to an A API"
(066); `tools/check_encoding.py` does not list the function.

Merged from `bug-report-module-line-install-path` (Bug report's module line from an install folder outside the code page):

The last core site of the install-path chain (170-172): the bug report's module line (`bugreprt.cpp`) still takes the program's path with the code-page `GetModuleFileName`, a code-page form of the path (A API into `buf`, up to 1000 bytes), so from an install folder outside the code page the line does not carry the real path.

## Evidence

By reading at f48b4167, not driven: `src/worker.cpp`, `DoMoveFile`, line 5752, `GetNamedSecurityInfo(...)`
(the core is built without `UNICODE`, so this is the A function) with `sourceNameMvDir`. The error goes
to the progress dialog (`WM_USER_DIALOG`, 10). The wide wrapper `SalGetNamedSecurityInfo`
(`src/common/salfileio.h`) exists and the same file uses it at lines 1510, 1543 and 1566.
`sourceNameMvDirCopy` is `char[3 * MAX_PATH]`; check it with long paths as well.

Merged from `occupied-space-of-a-compressed-file-fails-for-accented-names` (Occupied space of compressed or sparse files fails for accented names):

By reading at f48b4167, not driven: `src/fileswn6.cpp`, case `atCountSize`, lines 3430 and 3435,
`GetCompressedFileSize(name, ...)` with the UTF-8 path; the error is `IDS_GETCOMPRFILESIZEERROR`.
`tools/check_encoding.py --draft` does not report these lines.

Merged from `logging-in-to-an-inaccessible-unc-path-with-a-non-ascii` (Logging in to an inaccessible UNC path with a non-ASCII share name uses code-page APIs):

At 6821f604, `src/drivelst.cpp`, `CheckAndConnectUNCNetworkPath` (line 1236), callers
`SalCheckAndRestorePath` and the path-change loop in `src/salamdr5.cpp`
(`CheckAndConnectUNCNetworkPath(parent, path, pathInvalid, ...)`):
- line 1250: `FindFirstFile(root, &data)` - the ANSI call with the UTF-8 root
  (`root` is built from `UNCPath` by `GetRootPath`);
- line 1267: `NonBlockingWNetAddConnection3(err, &ns, ...)` with `ns.lpRemoteName = root` - the
  ANSI `WNetAddConnection3` in the helper thread;
- line 1283: `RestoreNetworkConnection(parent, NULL, root)` - the ANSI `NETRESOURCE` /
  `WNetAddConnection3(... CONNECT_INTERACTIVE ...)`.
Found by reading while implementing feature 264 (which made the reconnection of a remembered
drive letter wide, `RestoreNetworkDriveW`); not measured.

Merged from `the-core-reads-volume-names-with-the-code-page-api-on-utf-8` (The core reads volume names with the code-page API on UTF-8 paths):

At 3162d8b2 (found while measuring feature 324):

- `src/salamdr1.cpp` `HasTheSameRootPathAndVolume` (two calls) and `PathsAreOnTheSameVolume` (two
  calls): `GetVolumeNameForVolumeMountPoint(ourPath, ...)` with `ourPath` from
  `ResolveLocalPathWithReparsePoints` (UTF-8).
- `src/salamdr7.cpp` `GetResolvedPathMountPointAndGUID`: `GetVolumeNameForVolumeMountPoint(resolvedPath, guidP, ...)`;
  callers `IsPathOnSSD` (salamdr7.cpp), Drive Information (`src/dialogs3.cpp`, `IDT_MOUNTPOINT`),
  Undelete (`fs2.cpp`, `dialogs.cpp`) through the plug-in service.
- `src/vcxproj/salamand.vcxproj` has no `CharacterSet` (no `UNICODE`).
- Measured (feature 324, `specs/324-undelete-unknown-volume/probe/measure_volume.py`, no admin): a
  junction named `Zálohy` to the volume root `\??\Volume{C}\` (what a mount folder is):
  `GetVolumeNameForVolumeMountPointW` returns the volume, `GetVolumeNameForVolumeMountPointA` with
  the UTF-8 bytes fails with error 2.

Merged from `bug-report-module-line-install-path` (Bug report's module line from an install folder outside the code page):

Migrated from specs/NEXT-WORK.md §A item 19 (L409) (at 7993914c). specs/171-install-path-rest/fix-log.md *Left (NEXT-WORK)*; specs/170-install-path-unicode/fix-log.md. At 7993914c: `src/bugreprt.cpp` ~1720 `GetModuleFileName(HInstance, buf + strlen(buf), 1000)`. Measure with `specs/170-install-path-unicode/probe/install_path_probe.ps1`.

## Expected

A move with permissions works for accented, Chinese and long paths, files and folders, and the target
keeps owner, group and access list as for an ASCII name.

Merged from `occupied-space-of-a-compressed-file-fails-for-accented-names` (Occupied space of compressed or sparse files fails for accented names):

The size on disk is right for compressed and sparse files with accented, Chinese and long paths, without
an error message.

Merged from `logging-in-to-an-inaccessible-unc-path-with-a-non-ascii` (Logging in to an inaccessible UNC path with a non-ASCII share name uses code-page APIs):

Connecting to an inaccessible UNC path whose server or share name holds non-ASCII
characters checks and connects exactly that path, and Windows' login dialog appears as it
does for an ASCII name.

Merged from `the-core-reads-volume-names-with-the-code-page-api-on-utf-8` (The core reads volume names with the code-page API on UTF-8 paths):

The volume name of a UTF-8 path is read with the wide function (UTF-8 -> UTF-16 whole, the `\\?\`
form when long, never cut, as `GetSubstPathVolume` of feature 301 does); the checker flags the A
function on UTF-8 paths.

Merged from `bug-report-module-line-install-path` (Bug report's module line from an install folder outside the code page):

The bug report names the module path in UTF-8 from any install folder (`SalGetModuleDirU8` / `SAL_MODULE_PATH_U8` of 170).

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Measure on the build before: move a file with a special access list and an accented name within one NTFS drive.

Merged from `occupied-space-of-a-compressed-file-fails-for-accented-names` (Occupied space of compressed or sparse files fails for accented names):

Add a wide wrapper to `src/common/salfileio.h`. Check whether the retry with the 8.3 name is still needed.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `occupied-space-of-a-compressed-file-fails-for-accented-names` (Occupied space of compressed or sparse files fails for accented names):

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `logging-in-to-an-inaccessible-unc-path-with-a-non-ascii` (Logging in to an inaccessible UNC path with a non-ASCII share name uses code-page APIs):

Not verified by a measurement: it needs a share with a non-ASCII name that refuses the
current user's credentials (the local `\\localhost\C$` accepts them, so the login branch
is not reached). Feature 264 added the wide twins this fix can reuse in `src/drivelst.cpp`:
`NonBlockingWNetAddConnection3W` (thread shared with the ANSI one) and the wide flow of
`RestoreNetworkDriveW`; `RestoreNetworkConnection` is also reached from the Network plug-in
through `src/zip.cpp` with an ANSI `NETRESOURCE` (plug-in interface - do not change its
signature).

Confirmed at f48b4167 (2026-12-20) by the compiler trial of `forbid-code-page-windows-file-calls-in-the-core`: the code-page calls are `src/drivelst.cpp:325, 715, 861, 884, 1336` and `src/shiconov.cpp:920` (called from `drivelst.cpp:1378` with the UNC path). Placed before that item, so that the ban needs no exception here. `tools/check_encoding.py --draft` misses line 1336.

Merged from `the-core-reads-volume-names-with-the-code-page-api-on-utf-8` (The core reads volume names with the code-page API on UTF-8 paths):

- Feature 324 made Undelete's same-volume guard fail closed whatever the cause (volume serials of
  the nearest existing folders); this item removes one cause in the core. The move decision
  (`HasTheSameRootPathAndVolume`) errs to "different volumes" (copy + delete) - slower, not unsafe.
- Not verified: the visible effect in Drive Information for a mount folder named outside ASCII
  (needs admin to mount a volume).

Confirmed at f48b4167 (2026-12-20) by the same trial: `src/salamdr1.cpp:1374, 1400, 1459, 1485` and `src/salamdr7.cpp:363`. The part of *Expected* about the checker is taken over by `forbid-code-page-windows-file-calls-in-the-core`, where the compiler refuses the function.

Merged from `bug-report-module-line-install-path` (Bug report's module line from an install folder outside the code page):

The effect is on a report text only; check first what the report does with the line (shown, saved, sent).

2026-12-20: the place is `src/bugreprt.cpp:1720` at f48b4167. `src/salamdr1.cpp:4650` reads the program's path the same way and then does not register the Explorer extension from such a folder; fix both here, before `forbid-code-page-windows-file-calls-in-the-core`.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — Problem of occupied-space-of-a-compressed-file-fails-for-accented-names merged in
- 2026-12-20 — Evidence of occupied-space-of-a-compressed-file-fails-for-accented-names merged in
- 2026-12-20 — Expected of occupied-space-of-a-compressed-file-fails-for-accented-names merged in
- 2026-12-20 — Approach of occupied-space-of-a-compressed-file-fails-for-accented-names merged in
- 2026-12-20 — Notes of occupied-space-of-a-compressed-file-fails-for-accented-names merged in
- 2026-12-20 — Problem of logging-in-to-an-inaccessible-unc-path-with-a-non-ascii merged in
- 2026-12-20 — Evidence of logging-in-to-an-inaccessible-unc-path-with-a-non-ascii merged in
- 2026-12-20 — Expected of logging-in-to-an-inaccessible-unc-path-with-a-non-ascii merged in
- 2026-12-20 — Notes of logging-in-to-an-inaccessible-unc-path-with-a-non-ascii merged in
- 2026-12-20 — Problem of the-core-reads-volume-names-with-the-code-page-api-on-utf-8 merged in
- 2026-12-20 — Evidence of the-core-reads-volume-names-with-the-code-page-api-on-utf-8 merged in
- 2026-12-20 — Expected of the-core-reads-volume-names-with-the-code-page-api-on-utf-8 merged in
- 2026-12-20 — Notes of the-core-reads-volume-names-with-the-code-page-api-on-utf-8 merged in
- 2026-12-20 — Problem of bug-report-module-line-install-path merged in
- 2026-12-20 — Evidence of bug-report-module-line-install-path merged in
- 2026-12-20 — Expected of bug-report-module-line-install-path merged in
- 2026-12-20 — Notes of bug-report-module-line-install-path merged in
- 2026-12-20 — merged with occupied-space-of-a-compressed-file-fails-for-accented-names, logging-in-to-an-inaccessible-unc-path-with-a-non-ascii, the-core-reads-volume-names-with-the-code-page-api-on-utf-8, bug-report-module-line-install-path to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — verified at 29abcf300: still present at 29abcf300: A calls with UTF-8 bytes fail (GetNamedSecurityInfoA, GetCompressedFileSizeA, GetVolumeNameForVolumeMountPointA err 2, FindFirstFileA on UNC err 3), W succeed; python ctypes measurement
- 2026-12-21 — run started, feature 519

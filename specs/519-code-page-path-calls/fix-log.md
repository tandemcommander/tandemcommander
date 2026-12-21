# Fix log - 519 code-page path calls

Backlog item `moving-with-permissions-reads-them-by-a-code-page-call` (merged with
`occupied-space-of-a-compressed-file-fails-for-accented-names`,
`logging-in-to-an-inaccessible-unc-path-with-a-non-ascii`,
`the-core-reads-volume-names-with-the-code-page-api-on-utf-8`, `bug-report-module-line-install-path`).
Maintainer decisions: one feature, never split (binding); ten attempts / ten reviews (procedure - the
batch's same limits apply, CLAUDE.local.md).

## Measurement before (HEAD 29abcf300, 2026-12-21)

`python specs/519-code-page-path-calls/probe/measure_api.py <%TEMP%\cpmeasure1> D:\` (no admin;
ACP 1250). Each A function gets the UTF-8 bytes, exactly as the core passes them; the W function the
true name, on the same files:

```
1. GetNamedSecurityInfo (worker.cpp DoMoveFile)
   ASCII      W=OK         A(UTF-8)=OK
   CZ         W=OK         A(UTF-8)=FAIL(2)
   ZH         W=OK         A(UTF-8)=FAIL(2)
   LONG(300)  W=OK         A(UTF-8)=FAIL(2)
2. GetCompressedFileSize (fileswn6.cpp atCountSize), files compressed by compact /c, 100000 bytes
   ASCII      W=8192       A(UTF-8)=8192
   CZ         W=8192       A(UTF-8)=FAIL(2)
   ZH         W=8192       A(UTF-8)=FAIL(2)
   LONG(300)  W=100000     A(UTF-8)=FAIL(2)
3. GetVolumeNameForVolumeMountPoint (salamdr1.cpp, salamdr7.cpp)
   volume of D:\ = \\?\Volume{861a3b99-...}\; of C:\ = \\?\Volume{42005f8f-...}\
   Zalohy\    W=\\?\Volume{861a3b99-...}\  A(UTF-8)=\\?\Volume{861a3b99-...}\
   Z\xe1lohy\ W=\\?\Volume{861a3b99-...}\  A(UTF-8)=FAIL(2)
4. FindFirstFile on a UNC path (drivelst.cpp CheckAndConnectUNCNetworkPath), through \\localhost\C$
   ASCII      W=OK         A(UTF-8)=OK
   CZ         W=OK         A(UTF-8)=FAIL(3)
```

(The LONG row of 2: `compact` did not compress the `\\?\` path - its size on disk is the plain size;
the point is the A failure.) The fixture held junctions to the D: volume root: removed with `rmdir`
of the link first, never a recursive delete through them (checked D:\ intact).

Reachability by reading (default configuration):

- F6 within one drive with the Copy/Move option *Copy security* (`Copy Move Options\Copy Security`)
  -> `DoMoveFile` -> `GetNamedSecurityInfo` A -> on failure `WM_USER_DIALOG` 10 (Ignore / Ignore all /
  Cancel; Cancel stops the move).
- Calculate Occupied Space (`CM_OCCUPIEDSPACE`) -> `BuildScriptFile` `atCountSize` on a compressed /
  sparse file of an NTFS volume -> `GetCompressedFileSize` A -> `IDS_GETCOMPRFILESIZEERROR`, the plain
  size counted.
- Drive Information (`CM_DRIVEINFO`) in a mount folder -> `GetResolvedPathMountPointAndGUID` ->
  A call fails -> the mount-point and GUID lines stay empty; the same call serves `IsPathOnSSD` and
  Undelete (plug-in services); `HasTheSameRootPathAndVolume` (move decision) and
  `PathsAreOnTheSameVolume` (Undelete) get "fail" / count a failure.
- A panel path change to an unlistable UNC path -> `SalCheckAndRestorePath` / `salamdr5.cpp` ->
  `CheckAndConnectUNCNetworkPath` -> `FindFirstFile` A on the root, `NonBlockingWNetAddConnection3`
  (A, helper thread), `RestoreNetworkConnection` -> on Windows 7+ one `WNetAddConnection3` A with
  `CONNECT_INTERACTIVE`; `SHGetFileInfoAux` (A) as the last fallback. The plug-in service
  `SalWNetAddConnection2Interactive` -> `RestoreNetworkConnection` -> `WNetAddConnection2` A (only the
  Network plug-in calls it; `nethood=off`).
- A crash -> `PrintBugReport` -> `Module Name:` from `GetModuleFileName` A.
- Explorer-extension registration (`salamdr1.cpp`): **not reachable in the shipped configuration** -
  `utils\salextx86.dll` / `salextx64.dll` are built only in the solution's *Utils* configurations
  (`salamand.sln`: no `Release|x64.Build.0` for salextx64), absent from `build\...\Release_x64\utils`
  and from `setup/`; `FileExists` fails and nothing is registered. Fixed by reading anyway (item
  Notes); not driven.

## GUI probe before (build of 894d7732b = HEAD0 sources, 2026-12-21)

`probe/cp519_probe.ps1 -Label before` on the hidden desktop -> `probe/result_before.txt`:
PASS 18, FAIL 8 (registry restored and identical, fixture removed). Copy/Move option *Copy security*
set in the probe's copy of the configuration.

| Row | Before |
|---|---|
| MOVE-ASCII (control) | PASS - moved, owner/group equal, the Everyone entry kept |
| MOVE-CZ, MOVE-ZH, MOVE-LONG, MOVE-DIRCZ | FAIL - "Error Reading or Writing Owner or Permissions", (2) file not found; the item not moved |
| OCC-ASCII, OCC-INTL (C:, 8.3 names on) | PASS - the old short-name retry hides the failure there |
| OCC-ASCII-OTHER (D:, no 8.3 names, control) | PASS |
| OCC-INTL-OTHER (D:) | FAIL - "Unable to get compressed file size for file: ..." |
| DRV-ASCII (control) | PASS - mount point and `\\?\Volume{861a3b99-...}\` shown |
| DRV-CZ (junction `Zálohy`) | FAIL - mount point and GUID path empty |
| UNC-BG, UNC-SIGNIN | FAIL - no seam in this build (the log is empty); the program shows (67) for the share |

## Decisions

See spec *Clarifications*: exactly the item's sites; the 8.3 retry removed; the pre-Windows-7 and
mapped-drive branches of `RestoreNetworkConnection` removed (unreachable); the plug-in
`NETRESOURCE` is UTF-8 (interface 104); a Debug seam for the UNC rows.

## Implementation (commit af3344583)

- `src/common/salfileio.*`: `SalGetCompressedFileSize` (\\?\ form), `SalGetVolumeNameForVolumeMountPointU8`
  (as is below MAX_PATH units, \\?\ from MAX_PATH on), `SalGetModuleFileNameU8` (no allocation; FALSE and
  "" when not whole). `saltests` `cp519_tests.inc`: real Czech / Chinese / 300-unit files compressed by
  NTFS, the root of the temp volume and its \\?\ form, junctions named `Zálohy` to that volume's root
  (short and over MAX_PATH), too small buffers, invalid UTF-8, the program's own path.
- `worker.cpp` `DoMoveFile`: `SalGetNamedSecurityInfo`.
- `fileswn6.cpp` `atCountSize`: `SalGetCompressedFileSize`; the 8.3 retry removed (the wide call needs
  no short name; it helped only on volumes with 8.3 names - OCC-INTL-OTHER before).
- `salamdr1.cpp` `HasTheSameRootPathAndVolume`, `PathsAreOnTheSameVolume`, `salamdr7.cpp`
  `GetResolvedPathMountPointAndGUID`: the wrapper; the last refuses an input of MAX_PATH bytes or more
  (was `strcpy` into a MAX_PATH stack buffer - a finding on the way, severity 4, fixed here).
- `drivelst.cpp`: `CheckAndConnectUNCNetworkPath` takes the root whole (heap, UTF-8 + UTF-16),
  lists it with `FindFirstFileW` (\\?\UNC\ when long), the background attempt is
  `NonBlockingWNetAddConnection3W`, the sign-in `ConnectUncRootW` (the Windows 7+ flow of the old
  `RestoreNetworkConnection`, same messages), the shell fallback `SHGetFileInfoAuxW`. Removed (unreachable
  on Windows 11): `RestoreNetworkConnection`, the ANSI `NonBlockingWNetAddConnection3` and its thread
  branch, `GetUserName`, the CredUI typedefs. Plug-in service `SalWNetAddConnection2Interactive` ->
  `SalWNetAddConnection2InteractiveU8` (`WNetAddConnection2W`, strings UTF-8 per interface 104; signature
  of the service unchanged). Debug seam `TC_PROBE_UNC_LOG` / `_LIST_ERR` / `_CONNECT_ERR`.
- `bugreprt.cpp`: `Module Name:` from `SalGetModuleFileNameU8` (own static buffer; "(cannot be read)").
- `salamdr1.cpp` + `shexreg.c/.h`: Explorer-extension registration wide (`GetModuleFileNameW`,
  `GetFileAttributesW`, `LoadLibraryW`, `RegQueryValueExW` / `RegSetValueExW` of `InProcServer32`).
  Not reachable in the shipped configuration (the DLLs are not built for Release|x64); not driven.

### Fix attempts

1. `SalGetVolumeNameForVolumeMountPointU8` first passed the \\?\ form of `SalPathToWExtAlloc`
   unchanged: `saltests` failed for the junction over MAX_PATH (`cp519_tests.inc` line 189) - the
   canonical form drops the trailing backslash the W call needs. Fixed: the backslash is put back.
   (Python check: `GetVolumeNameForVolumeMountPointW` on that junction works with and without the
   prefix when the backslash is there.)

## Checks after (2026-12-21)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` -> BUILD SUCCEEDED; `saltests` -> 662134 checks, 0 failed (34 new; the failing
  first version of the wrapper is the negative control of the long-mount-point check).
- Probe after (`probe/result_after.txt`): PASS 26, FAIL 0, NOT DRIVEN 0 (before: 18 / 8); registry
  restored and identical, fixture removed. The before run is the negative control of the MOVE, OCC and
  DRV rows; the UNC rows had no seam before, so their negative control is `measure_api.py` row 4 (A
  error 3 on the same kind of name) - the rows prove the root handed to Windows, whole and wide.
- `probe/measure_api.py` re-run: the API facts unchanged (A fails on CZ / ZH / long, W works).
- No A call with a path left at the item's sites (Grep over the nine files: only comments, a TRACE
  text and the ASCII GUID values of `shexreg.c`).

### Not driven (owed to a person)

- Windows' real sign-in dialog for a share named outside the code page (needs a server that refuses
  the current identity; the seam answers it on the hidden desktop).
- A bug report written by a copy installed in a folder named outside the code page (needs a crash of
  an installed copy).
- The Explorer-extension registration (not shipped - nothing to check in 0.6.x).

## Limits of the proof (review 2)

- MOVE rows: a move within one volume keeps the security descriptor anyway; the rows prove what the
  defect was (no "Error Reading or Writing Owner or Permissions", the item moved), and owner, group and
  the explicit entry are present on the target - not that the re-applied descriptor differs.
- OCC rows prove that no "compressed file size" error appears; that the counted size equals the size
  on disk rests on the unit test (`SalGetCompressedFileSize` = `GetCompressedFileSizeW` on the same
  files) and on the unchanged arithmetic after the call.

## Review

- **Second opinions** (read-only): `agy` at its quota (nothing); `codex`: (1) the plug-in service
  converted `lpComment`, which `WNetAddConnection2` never reads - fixed, only `dwType`, `lpLocalName`,
  `lpRemoteName`, `lpProvider` are copied; (2) the registration took a folder for the DLL (the old
  `FileExists` refused folders) - fixed, `SECFileExistsW`; (3) inherited: `ResolveLocalPathWithReparsePoints`
  cuts the path at `MAX_PATH` bytes before the volume walk - outside the item (spec clarification:
  MAX_PATH buffers), Inbox `volume-checks-cut-a-path-at-max-path-bytes-before-resolving` (severity 4).
- **Review 1** (independent, refute-first): no MUST. SHOULD 1 and 2 = codex (1) and (2), fixed in
  1d3936224. NOTEs: the bug report's `Command Line:` came from the code-page call while the rest of the
  report is UTF-8 bytes (the report is a byte file without a BOM; the call-stack lines carry UTF-8
  paths already; the program only saves it and tells the user where) - fixed, `GetCommandLineW` ->
  UTF-8 in its own buffer, whole or "(cannot be read)"; the service comment in `spl_gen.h` now says the
  strings are UTF-8. The reviewer also listed a real UNC share by name without the seam
  (`list \\localhost\Zálohy519 -> 67`): the wide listing and its pattern work.
- Checks after review 1: build, saltests 662134 / 0 failed, encoding guard 0, probe 26 / 0.
- **Review 2** (fresh, with the previous findings): no MUST; both fixes confirmed. SHOULDs only about
  the strength of the proof (recorded above as limits; the UNC wording corrected). NOTEs: dead
  `CEnterPasswdDialog` and `IDS_RECONNET_*` - Inbox `dead-sign-in-dialog-and-strings-left-after-the-old-network`
  (severity 1); the byte guard of `GetResolvedPathMountPointAndGUID` protects `MAX_PATH`-byte buffers
  of every caller (no visible effect, covered by the Inbox item above). A round with only severity 1-3
  findings closes the run.

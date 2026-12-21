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

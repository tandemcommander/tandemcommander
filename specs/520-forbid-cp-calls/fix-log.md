# Fix log - 520-forbid-cp-calls

Backlog item `forbid-code-page-windows-file-calls-in-the-core` - the compiler refuses code-page
Windows file calls in the core. HEAD0 = caf7533e8 (main at the start of the run).

The maintainer's decisions of the item (spec *Clarifications*): the first two are binding (the list of
forbidden functions lives in one header the core includes; a call that must stay is a marked exception
with its reason); "never split" and "ten attempts" are about the procedure - not followed as design,
honoured as the batch's stop limits (CLAUDE.local.md).

## Measurement before (HEAD0)

1. `grep -rn "pragma deprecated\|4995" src/*.cpp src/*.h src/common` - nothing: no compiler guard
   exists; `tools/check_encoding.py --strict` - `TOTAL: 0`, its rule `ansi-api-on-utf8-path` is a
   draft rule that does not run in `--strict`.
2. Trial (no source change): a header with `#pragma deprecated(<the code-page names>)` and
   `#pragma warning(1 : 4995)` was force-included (`/FI`) into the 152 core `.cpp` files and each
   was compiled with `cl /Zs` in the four configurations (script `run-variants.ps1` in the run's
   scratch folder). Distinct call sites: Release 142, Debug 159, Release portable 143, Debug
   portable 160; union 160. Debug adds the 14 handle-tracker wrappers of `handles.cpp`,
   `heap.cpp:102` and `olespy.cpp:951/969`; portable adds `salamdr5.cpp:2039`
   (`CreateDirectoryA`). (304 errors in the `reglib` sources are an artefact of `/FI` - they
   carry their own `precomp.h`; in the real build they use the core's PCH.)
3. A PCH experiment: `#pragma warning(error : 4995)` set in the precompiled header carries into
   the `/Yu` compilands - the call is an error, and `#pragma warning(suppress : 4995)` on the line
   before it compiles.
4. The real Debug build with the header included last by `src/precomp.h` at level 1
   (`build.cmd`, BUILD SUCCEEDED): **188 sites** - the trial's plus the ones `/FI` could not see:
   the `handles.cpp` wrappers of `CreateEnhMetaFile` / `CopyEnhMetaFile` / `GetEnhMetaFile` /
   `_lcreat` / `OpenFile` / `_lopen`, `dialogs5.cpp:1073` `ImageList_LoadImageA`,
   `dialogs6.cpp:786` `WNetDisconnectDialog1A`, `:960/971` and `:1005/1016`
   `WNetOpenEnumA` / `WNetEnumResourceA`, `drivelst.cpp:42/53`, `fileswn2.cpp:898`
   `WNetConnectionDialog1A`, `salamdr5.cpp:1615/1627`, and the viewer's own method `OpenFile`
   (`viewer.h:147`, `viewer2.cpp:328/891`, `viewer3.cpp:846/1179/1242`) - a member named like a
   Windows function is flagged too.

   By function: GetDriveTypeA 26; LoadImageA 13; SetCurrentDirectoryA 12; GetSystemDirectoryA 11;
   LoadLibraryA 10; GetWindowsDirectoryA 10; GetModuleFileNameA 10; OpenFile 8; CreateFileA 7;
   LoadLibraryExA 6; GetModuleHandleA 6; WNetOpenEnumA 4; WNetEnumResourceA 4;
   GetVolumeInformationA 4; ShellExecuteA 3; GetShortPathNameA 3; GetDiskFreeSpaceExA 3;
   GetDiskFreeSpaceA 3; ExtractIconExA 3; DeleteFileA 3; CreateProcessA 3; CreateDirectoryA 3;
   WNetGetConnectionA 2; SHGetPathFromIDListA 2; SHGetFolderPathA 2; GetSaveFileNameA 2;
   GetOpenFileNameA 2; GetLogicalDriveStringsA 2; GetEnhMetaFileA 2;
   FindFirstChangeNotificationA 2; FindFirstFileA 2; ExpandEnvironmentStringsA 2;
   CreateEnhMetaFileA 2; CopyEnhMetaFileA 2; _lopen 2; _lcreat 2; WNetDisconnectDialog1A 1;
   WNetConnectionDialog1A 1; SHGetFileInfoA 1; SHFileOperationA 1; ImageList_LoadImageA 1.
5. Not compiler-visible: `SHChangeNotify(..., SHCNF_PATH, ...)` (a flag, not a function) at
   `fileswnb.cpp:247, 338` and `mainwnd3.cpp:6830`.

## Treatment of the sites

- **Harmless (ASCII literals, system folders)**: the exact wide equivalent - `LoadLibraryW`,
  `LoadLibraryExW`, `GetModuleHandleW`, `LoadImageW` + `MAKEINTRESOURCEW`, `ShellExecuteW` of the
  web addresses, `ImageList_LoadImageW`; the handle tracker gained `LoadLibraryExW` and
  `LoadImageW` twins.
- **New UTF-8 services** (`src/common/salfileio.*`): `SalGetDriveTypeU8` (a refused root is
  `DRIVE_NO_ROOT_DIR`), `SalGetSystemDirectoryU8`, `SalGetWindowsDirectoryU8`,
  `SalGetDiskFreeSpaceExU8`, `SalGetDiskFreeSpaceU8`, `SalGetVolumeInformationU8`,
  `SalWNetGetConnectionU8`, `SalGetPathFromIDListU8`, `SalEnumNetDisksU8`; existing ones used
  where they fit (`SalSetCurrentDirectoryU8`, `SalGetModuleFileNameU8`, `SalGetModuleDirU8`,
  `SalCreateProcess`, `SalCreateFileNH`). The static `SalGetDriveTypeU8` of `salamdr2.cpp` (the
  plug-in service's, with its code-page fallback) became `DriveTypeU8OrCodePage`.
- **Code-page fallbacks removed** (they ran the code-page call with UTF-8 bytes - another name or
  none): `GetMappedDriveNameU8` / `GetVolumeInformationU8Menu` (drivelst), the
  `WNetGetConnection` / `WNetGetUser` retries and the change-icon `GetDlgItemText` /
  `ExtractIconEx` branches (dialogs3), `GetOurPathInRoamingAPPDATA` /
  `CreateOurPathInRoamingAPPDATA` (salamdr5), `GetModuleFileNameU8` (mainwnd3), the
  `SetCurrentDirectory` retries (salamdr3 x3, shellsup), `ExtractOneIconU8` and the archive-edit
  `SHFileOperation` (salamdr3), `CHyperLink::ExecuteIt` (gui), the path expansion of
  `fileswn9.cpp`.
- **Converted to wide**: the network enumerations (`GetNetworkDrivesBody` keeps the caller's
  static buffer - the bug report calls it), the Disconnect dialog (enumeration, the
  `WNetDisconnectDialog1W` call), `IsNetworkProviderDrive`, the Connect dialog
  (`WNetConnectionDialog1W`), the floppy and SSD device opens, the Pack/Unpack drive list
  (`GetLogicalDrives` roots), the `salopen.exe` launch, the Debug-only traces (salamdr2,
  olespy, versinfo), `EnumInstalledModules`.
- **Marked exceptions** (`#pragma warning(suppress : 4995) // code-page call: <reason>`):
  - plug-in services that may get code-page text from an older plug-in
    (`plugin-ansi-services-interface-decision`): `MyGetDiskFreeSpace` / `GetVolumeInformationU8`
    fallbacks (salamdr2), `SafeGetOpenFileName` / `SafeGetSaveFileName` (salamdr6 x4),
    `SalSHGetFileInfoIcons` (geticon, service `GetFileIcon`), the viewed file's delete in
    `ViewFileInPluginViewer` (zip.cpp, now only when the name is not UTF-8);
  - the plug-in interface's own method `GetDiskFreeSpace` (plugins.h, zip.cpp - not a call);
  - the 069 places (`encoding-sites-069-chose-not-to-convert`): DROPFAKE / CLIPFAKE
    `CreateDirectory` (shellsup x2), the icon location expansion (icncache) and its consumer
    `LoadImage` (fileswn1), `$(DOSPath)` (execute);
  - the copy-hook target path of `SHChangeNotify(SHCNF_PATH)` (fileswnb x2, mainwnd3) -
    `copy-hook-for-drag-out-of-archives` (the shell extension is not shipped);
  - the Debug handle tracker's code-page twins (`handles.cpp`), the Debug leak report
    (`heap.cpp`).
- The viewer's method `CViewerWindow::OpenFile` was renamed `OpenViewedFile`.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The Disconnect dialog showed the code-page names of the network enumeration through the UTF-8
  list (mojibake / `?` for a share outside the code page), its "(none)" and group texts were
  `LoadStr` (code page) shown as UTF-8, and its disconnect call could not find a share whose name
  is outside the code page (severity 3) - wide enumeration, `LoadStrU8`, `WNetDisconnectDialog1W`.
- `GetNetworkDrivesBody` cut a remote path at `MAX_PATH - 1` bytes (CLAUDE.md "a path is never
  cut", severity 2) - now empty when it does not fit.
- `IsNetworkProviderDrive` compared a UTF-8 UNC path with the code-page remote name (a share
  outside the code page never matched, severity 2).
- `EnumInstalledModules` could write past the plug-in's `MAX_PATH` buffer with a long plug-in
  name after the install folder (`strcpy` / `strcat` without a check, severity 3) - refused
  (empty) when it does not fit.
- The `salopen.exe` launch failed under an install folder outside the code page (severity 3).

## Notes on single places

- The `#ifndef _WIN64` block of `fileswn3.cpp` (`FindFirstFile` of the 32-bit WOW64 redirection
  check) is never built (x64 only); the compiler cannot see it and it is left as it is.
- `fileswn9.cpp`: the `file://` address is decoded by `PathCreateFromUrlW` into a heap buffer and
  converted to UTF-8; it is copied only when it fits the caller's buffer, else "The path is
  invalid." (before: `PathCreateFromUrlA` into a `MAX_PATH` buffer - a longer path failed).
  Limit kept: `PathCreateFromUrl` decodes `%`-escapes per byte, not as UTF-8 (as before).
- `salamdr4.cpp`: the `salopen.exe` launch is used only when *UseSalOpen* is on (default off).
- `T005` named `SalExpandEnvU8`: not needed - `fileswn9.cpp` already had a wide expansion and only
  its code-page fallback was removed (an unconvertible text is now refused with a trace).
- The removed draft rule `ansi-api-on-utf8-path` of `check_encoding.py` had 12 hits at the end of
  the work, all false: comments (`dialogs6.cpp`, `salamdr2.cpp`), `TRACE` texts (`mainwnd4.cpp`),
  the never-built `#ifndef _WIN64` block and the marked exceptions.
- Warnings seen in the builds that are not from this change: C4018 `salamdr2.cpp` 1069/1077,
  C4244 `zip.cpp` 6184 (present at HEAD0 too).

## Checks after

- Header in error mode (`#pragma warning(error : 4995)`): `build.cmd` (Debug), `build.cmd portable`,
  `build.cmd release` - `BUILD SUCCEEDED`; Release portable core (`MSBuild salamand.vcxproj
  /p:Configuration=Release /p:Platform=x64 /p:TcEdition=portable`) - exit 0.
- `build.cmd full` (Debug, with the wiring): `check_cp_calls: OK (144 names listed, 45 marked
  exception(s))`, negative control `OK (Debug: an added call fails, a marked one compiles)`,
  198 language modules, 21 plug-ins, `BUILD SUCCEEDED`, exit 0.
- `python tools/check_cp_calls.py --negative-control` for Debug, Release, Debug portable and
  Release portable: each of the three compiles as expected (added `CreateFile` and
  `::GetDriveTypeA` fail with error C4995, a marked `CreateFile` compiles). The control uses
  private copies of the build's PCH, PDB and IDB - their times in the build folder do not change.
- Negative controls of the source scan (a scratch copy given by `--root`): a mark without a reason,
  the header at warning level 1, `DisableSpecificWarnings 4995` in a project and an unmarked
  `SHCNF_PATH` each make it fail; the unchanged copy passes. `--self-test`: 25 checks, 0 failed.
- `--list`: 45 marked exceptions - 29 without an item (the Debug handle tracker 26, the Debug
  leak report 1, the plug-in interface method `GetDiskFreeSpace` 2), 8
  `plugin-ansi-services-interface-decision`, 5 `encoding-sites-069-chose-not-to-convert`, 3
  `copy-hook-for-drag-out-of-archives`.
- `python tools/check_encoding.py --strict` - `TOTAL: 0 finding(s)`.
- `saltests`: `662181 checks, 0 failed` (new `TestWrappers520`: system folders against the `W`
  calls and with too small buffers, drive type / free space / volume information of Czech and
  Chinese folders under `%TEMP%` - and that `GetDiskFreeSpaceExA` fails on the Chinese one when
  the code page is not UTF-8 - refusal of text that is not UTF-8, `WNetGetConnection` of an
  unmapped letter, `SalGetPathFromIDListU8`, `SalEnumNetDisksU8` against a `W` enumeration).

## GUI probe (`probe/cp520_probe.ps1`, hidden desktop, ACP 1250)

| Row | Before (HEAD0 build) | After |
|---|---|---|
| URL-ASCII: `file:///` address of an ASCII folder in Change Directory | PASS | PASS |
| URL-CZ: the same, Czech name | PASS | PASS |
| URL-ZH: the same, Chinese name | PASS | PASS |
| URL-LONG: 120 + 120 letters + Czech name (path over `MAX_PATH`) | **FAIL** - "The path is invalid." | PASS - the panel opens it |
| DRV-ASCII: Drive Information of the start folder | PASS | PASS |
| DRV-CZ: Drive Information through a junction `Zálohy` to another volume | PASS | PASS |
| NET-INTL: network share named outside the code page | NOT DRIVEN | NOT DRIVEN |

Before: PASS 11, FAIL 1, NOT DRIVEN 1; after: PASS 12, FAIL 0, NOT DRIVEN 1; both runs: no copy
left running, fixture removed, registry restored and identical (SHA-256). URL-CZ / URL-ZH pass
before too: `PathCreateFromUrlA` passed the UTF-8 bytes of the address through unchanged. DRV-CZ
passes before too: Drive Information already used wide calls (feature 519); the row guards it.
NET-INTL is a line of the release checklist (needs a second machine with a share).

Incident of the first two runs: `Get-FileHash` was not found in Windows PowerShell started from
PowerShell 7 (module path), so the registry check threw inside `finally` after the import and the
fixture (with a junction) was left. Cleaned by hand both times: the junction removed with
`rmdir` (checked to be a reparse point first), the fixture deleted, the key exported and its
SHA-256 compared with the backup - identical; the backups deleted. The probe now has a .NET
fallback for `Get-FileHash`, and `Remove-Fixture` runs even when the registry check fails.

## Fix attempts

(none failed)

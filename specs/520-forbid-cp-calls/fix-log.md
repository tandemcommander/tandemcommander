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
  `%`-escapes of UTF-8 are decoded as UTF-8 first (review 1, M1 - `salfileurl.h`).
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

## Review

### Second opinion (codex, read-only; agy was at its usage limit) - checked one by one

1. **Startup crash** (confirmed by reading, severity 7 - a regression of this change, fixed):
   `GetModuleFileNameU8` lost its code-page fallback and gives `""` when the program's path does
   not fit `MAX_PATH` as UTF-8 (e.g. 140 `é` in the folder name: 140 bytes in cp1252, 280 in
   UTF-8); `ParseCommandLineParameters` wrote through `strrchr(ConfigurationName, '\\') + 1` (NULL
   + 1) at both producers, and `ExecuteExpSalDir` likewise. Now: no `config.reg` next to the
   program is looked for (only the APPDATA one; `-C` with a relative name likewise), and the
   `$(SalDir)` expansions fail as an expansion error (`NULL`) instead of naming a cut folder.
2. **The viewed file's code-page delete** (`zip.cpp` `DeletePluginViewedFile`): `ERROR_INVALID_NAME`
   also comes from a failed allocation of a valid UTF-8 name - the code-page retry now runs only
   when the name itself is not WTF-8 (`SalU8ToW` refuses it). Severity 2 (needs an allocation
   failure), fixed.
3. **Connect dialog with a long share root** (`fileswn2.cpp` `ConnectNet`): `GetRootPath` cuts a UNC
   root at `MAX_PATH - 2` bytes (pre-existing); the root is now taken from the path itself, whole.
   Severity 2, fixed.
4. **`EnumInstalledModules` gives an empty name** when the full path does not fit the plug-in's
   `MAX_PATH` buffer: kept - it used to write past the buffer (plug-in name); the only callers are
   Check Version and DemoPlug, both `off` in `plugins.cfg`. (Its encoding: see review 1, M3.)
5. **`SalEnumNetDisksU8` reported `NO_ERROR` when its buffer could not be allocated**: now
   `ERROR_NOT_ENOUGH_MEMORY` (the Disconnect dialog shows it). Severity 1, fixed.
6. **A NULL root** (the current drive for the W calls) was refused by four new wrappers: now
   passed through (no caller passes NULL; `saltests` compare with the W calls). Severity 1, fixed.
7. **The scan missed other spellings of switching C4995 off** - `__pragma(...)`, `_Pragma("...")`,
   `#pragma /* x */ warning(...)`, a pragma continued with a backslash (even inside the number), a
   mark inside a block comment: the number 4995 may now appear in code (comments and strings
   aside, continued lines joined) only in a mark, a `_Pragma` string with it is refused, a mark
   must be code. Fixed, self-tests added.
8. **Unlisted functions**: `GetDllDirectoryA` and `QueryFullProcessImageNameA` added to the header
   (146 names); the shlwapi path *string* functions (`PathCombine`, `PathAppend`,
   `PathRemoveFileSpec`, ... - they read a path by the code page's character rules) added to the
   scan (none is used in the core; `PathIsPrefix` left out - the plug-in interface's own method).
9. **A shlwapi function named without a call** (`&PathFileExistsA`, a call split over two lines):
   the scan now flags the name itself (not a member `x.Name`, `p->Name`, `Class::Name`). Fixed.
10. **`GetProcAddress` with a raw string, joined literals or a legacy export without `A`**
    (`"OpenFile"`): raw strings on one line and adjacent literals are read, a legacy export is
    flagged when given to `GetProcAddress` on that line. Fixed.
11. **A reason's content is not judged** - by design: the script requires one, `--list` shows
    every reason to a person (the review). The inactive-mark half of the finding is item 7.

### Review 1 (independent agent, refute-first) - 4 MUST, 4 SHOULD

- **M1 `file://` with %-escaped UTF-8** (`fileswn9.cpp`): `PathCreateFromUrlW` reads each `%XX` as
  one letter, so a browser's address (`%E4%B8%AD` = U+4E2D, RFC 8089) became `ä¸­`. Measured on the
  HEAD0 build too (new probe row URL-PCT8): there the code-page call passed the bytes through, but
  cp1250 has no letter for some of them, so `中文文件` came out as `中a??a??件` - FAIL before as
  well. Fixed: `src/common/salfileurl.h` (`SalDecodeUtf8EscapesAlloc`, header-only) decodes every
  run of high-byte escapes that is valid UTF-8 (strict: no overlong form, no surrogate) before
  `PathCreateFromUrlW`; other escapes keep their meaning there (`%20`, `%25`, and File Explorer's
  one-byte `%E1` = U+00E1 - new row URL-PCT1, FAIL before). 17 `saltests` checks
  (`TestFileUrl520`: the decoding and the whole conversion). The fix-log line "limit kept (as
  before)" was wrong and is replaced by this entry.
- **M2 `HtmlHelpA` not listed** (`mainwnd3.cpp`): the plug-in help first opens `salamand.chm` with
  the code-page call and the UTF-8 path - under a non-ASCII install folder that failed silently.
  Now `HtmlHelpW`; the branch for a plug-in's code-page topic / search text (`dwDataIsAnsiPayload`,
  feature 069's limit) is a marked exception (`plugin-ansi-services-interface-decision`); the
  `HH_GET_LAST_ERROR` call (no path) is wide. `HtmlHelpA` and `SHGetDataFromIDListA` are listed
  (`salnocpcalls.h` includes `htmlhelp.h` first).
- **M3 `EnumInstalledModules` changed the encoding for older plug-ins**: the item's notes name it a
  lasting marked exception and the decision of `plugin-ansi-services-interface-decision` keeps the
  old services' behaviour - back to the code-page `GetModuleFileNameA`, marked; the bounds fix
  stays (a module name that would be cut, or a plug-in path past `MAX_PATH`, is `""`).
- **M4 startup crash**: the codex finding 1 above (already fixed in the tree when the review ended).
- **S1 project-level switches**: `/w14995`..`/w44995` (a plain warning again) and the imported
  `src/plugins/shared/vcxproj/*.props` are now checked; headers the core includes from
  `src/plugins/shared/`, `src/common/webhost/`, `src/common/dep/` get the pragma rule. Checked with
  a scratch tree: both reported.
- **S2 unlisted functions**: the `*TransactedA` family, `CreateMetaFileA` / `CopyMetaFileA` /
  `GetMetaFileA` (the Debug handle tracker's twins are marked like the enhanced-metafile ones),
  `DlgDirList*A` / `DlgDirSelect*A`, `CheckNameLegalDOS8Dot3A`, `GetICMProfileA` / `SetICMProfileA`,
  `CreateScalableFontResourceA`, `VerFindFileA` / `VerInstallFileA`, `HtmlHelpA`,
  `SHGetDataFromIDListA` - 175 names. Not listed by design (spec): environment variables
  (`GetEnvironmentVariableA`), the command line, COM interfaces (`IShellLinkA`,
  `IExtractIconA`); `mmioOpenA` is not declared before the header (mmsystem is not in the PCH).
- **S3 free space for an older plug-in's code-page path** (`MyGetDiskFreeSpace(path, total)`, the
  service `GetDiskFreeSpace`): a path that is not UTF-8 is read with the code-page
  `GetDiskFreeSpaceExA` again (marked), as its two sibling services do - the per-user quota value
  is kept.
- **S4 `__pragma` / `_Pragma`**: covered by codex finding 7.
- NOTE `mainwnd2.cpp` default panel path: `SalGetSystemDirectoryU8` is checked, `C:\` otherwise
  (never `DefaultDir[-'a']`). NOTE `fopen` fallbacks of `pack1.cpp:469` / `pack2.cpp:265, 668`:
  CRT functions are outside the item (spec assumption) - they run only when the list file's name
  cannot be converted to UTF-16, i.e. never for the program's own temporary names.

### Review 2 (independent agent) - 1 MUST, 3 SHOULD, 6 NOTE

- **M1 `SHDefExtractIconA` unlisted and unmarked** (`geticon.cpp` `ExtractIcons`): the icon file of
  an overlay handler (`shiconov.cpp`, wide from `GetOverlayInfo`, copied through `CP_ACP`), of an
  `IExtractIconW` location (`geticon.cpp`) and of the shortcut overlay (`salamdr1.cpp`, registry
  value `Shell Icons\29` read with the code-page call) became `?` outside the code page - the icon
  was lost. Now `ExtractIconsW` (`SHDefExtractIconW`) for all of them (the registry value read with
  `RegQueryValueExW`); `ExtractIcons` stays for code-page text (`IExtractIconA`'s location and the
  icon locations of `encoding-sites-069-chose-not-to-convert`, `fileswn1.cpp`) with one marked
  `SHDefExtractIconA`. Listed.
- **S1 the number in another spelling** (`0x1383`, `4995L`, octal `011603`, `4'995`) switched the
  warning off unseen: every integer literal in code is now evaluated; the lexer keeps a digit
  separator inside its number. Self-tests 45.
- **S2 more functions listed**: `WNetGetUserA`, `MultinetGetConnectionPerformanceA`,
  `DoEnvironmentSubstA`, `SHSetFolderPathA`, `TreeSetNamedSecurityInfoA`, `GetInheritanceSourceA`,
  `GetTempPath2A`, `GetDiskSpaceInformationA`, `BeginUpdateResourceA`, `CreateActCtxA`,
  `OpenBackupEventLogA`, `BackupEventLogA`, `SHDefExtractIconA` - 188 names.
- **S3 a source that never sees the header**: the check refuses a core `.cpp` whose
  `PrecompiledHeader` is not `Use` / `Create`, and a `.c` file outside `common\dep\` and the known
  `shexreg.c` (scratch tree: both reported).
- N1 vendored headers are scanned recursively; a `disable : 4995` inside the header's own
  `push` / `pop` (WIL's `resource.h`) is accepted, one outside or never popped is refused.
- N2 `mainwnd4.cpp` `=X:` current-directory variable: its code-page fallback stored another path
  for child processes - now the variable is removed (the child sees the root). Severity 2.
- N3 `geticon.cpp` `SalSHGetFileInfoIcons`: the code-page lookup only for text that is not UTF-8,
  not after an allocation failure. Severity 1.
- N4 (`CopyFilesTo` refusal shows only a trace), N5 (Latin-1 escapes that are also valid UTF-8 read
  as UTF-8 - RFC 8089), N6 (module name joins code page and UTF-8, kept by decision): recorded, no
  change.
- After the fixes: Debug build, `saltests` 662,201 checks 0 failed, negative control Debug OK,
  encoding guard `TOTAL: 0`; Release, Debug portable and Release portable built, their negative
  controls OK. The GUI probe refused at 13:10 (the maintainer's installed copy was running, rule 9)
  and was re-run at 13:31 once it had ended: 16 PASS / 0 FAIL / 1 NOT DRIVEN, registry restored
  and identical.

### Review 3 (independent agent) - no MUST

Re-ran a clean Release build of af44cff4f in a scratch worktree (exit 0) and a real negative control
there (`DeleteFile(p)` appended to `fileswn3.cpp` -> `error C4995: 'DeleteFileA'`); tried
`push, 0`, `/W0`, `/W1`, `/external:W0` without `system_header` - all still errors; read the import
table of the Release program (every path-taking `A` import comes from an object with a marked
exception); enumerated the callers of the changed functions - no regression, no path to data loss.
Findings, all severity 1-3: S1 fifteen more path-taking `A` functions not listed (none used), N1
`#pragma system_header` + `/external:W0` not checked, N2 `dbg.cpp` / `internal_e.cpp` outside the
source scan, N3 three Windows 11 functions not declared at the core's target version, N4 the
pre-existing `CP_ACP` fallback of `DriveTypeU8OrCodePage`, N5 the bug report's free-space line
allocates (as its neighbours do) and a `saltests` count difference of the reviewer's environment.
By the maintainer's rule (a round with only severity 1-3 findings closes the run) they went to the
Inbox as one item: `the-code-page-call-guard-of-the-core-has-small-gaps-left-by` (source
`review:520`).

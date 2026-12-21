# Research - 519 code-page path calls

## R1 - the wrapper form per call

- **GetNamedSecurityInfo**: `SalGetNamedSecurityInfo` exists (027) and is used by `DoCopySecurity`;
  `\\?\` form via `SalPathToWExtAlloc`. Decision: use it. The trailing-space/dot trick
  (`MakeCopyWithBackslashIfNeeded`) stays; in the `\\?\` form Windows does not trim anyway.
- **GetCompressedFileSize**: new `SalGetCompressedFileSize` through `SalPathToWExtAlloc` (measured: W
  with `\\?\` reads a 300-character path). Alternatives: GetFileInformationByHandleEx
  (FileStandardInfo AllocationSize) - another value (allocation, not compressed size); rejected.
- **8.3 retry** (`fileDOSName` on ERROR_FILE_NOT_FOUND): the comment says it serves a name whose
  code-page form does not convert back; with the exact wide name it cannot help. Removed.
- **GetVolumeNameForVolumeMountPoint**: new `SalGetVolumeNameForVolumeMountPointU8`: the whole path
  converted (`SalU8ToWAlloc`); under `MAX_PATH` units as is (the form the A call had), from
  `MAX_PATH` on the `\\?\` form (`SalPathToWExtAlloc`). The volume name (`\\?\Volume{GUID}\`, ASCII)
  converted back only when it fits the caller's buffer (refused, never cut). saltests checks that
  `\\?\C:\` and `C:\` give one volume, and a junction named outside ASCII to a volume root.
- **GetModuleFileName**: new `SalGetModuleFileNameU8` (twin of `SalGetModuleDirU8` of 170).

## R2 - the UNC chain

- At HEAD, on Windows 7+ (always: Windows 11+), `RestoreNetworkConnection(parent, NULL, root)` sets
  `connectInteractive = TRUE` at once and makes exactly one `WNetAddConnection3(parent, ns, NULL, NULL,
  CONNECT_INTERACTIVE)`; then: cancel -> FALSE; credential conflict -> message, FALSE; already
  assigned -> drives change, TRUE; logon-failure class -> provider text or the error, FALSE (the
  retry is skipped because the attempt already was interactive); other error -> message, FALSE;
  success -> drives change, TRUE. `ConnectUncRootW` is that flow, wide (as `SignInToUncServerW` of 285
  and `RestoreNetworkDriveW` of 264).
- The plug-in route (`lpNetResource != NULL`) on Windows 7+: `serverName` stays empty, so it is
  exactly `WNetAddConnection2(lpNetResource, NULL, NULL, CONNECT_INTERACTIVE)`. Wide: the strings
  (`lpLocalName`, `lpRemoteName`, `lpProvider`; `lpComment` is not an input) converted from UTF-8
  (interface 104), `WNetAddConnection2W`; not valid UTF-8 -> `ERROR_INVALID_NAME`.
- Unreachable on Windows 7+: the CredUI A dialogs, the `name != NULL` (mapped drive) branch - its
  callers moved to `RestoreNetworkDriveW` in 264 - and therefore `GetUserName` and the ANSI branch of
  the helper thread (the background attempt of the UNC check becomes `NonBlockingWNetAddConnection3W`).
  Removed. `CEnterPasswdDialog` and `IDS_RECONNET_*` stay defined (removing resources would need a
  `.slt` refresh for nothing).
- The share root is taken whole from the path (`SkipRoot`, heap) - `GetRootPath` caps at
  `MAX_PATH - 2` bytes; a root that long cannot exist (share name <= 80 characters) but is refused
  rather than cut.
- Debug seam (absent from Release): `TC_PROBE_UNC_LOG` (a file; lines `list <root> -> <err>`,
  `background <root> -> <err>`, `connect <root>`, `shell <path>`), `TC_PROBE_UNC_LIST_ERR` (the
  listing's error replaced) and `TC_PROBE_UNC_CONNECT_ERR` (Windows' interactive answer replaced -
  its dialog cannot be driven on the hidden desktop).

## R3 - the Explorer-extension registration

- Unreachable in the shipped build (`salextx64` is built only in the Utils configurations). The
  core passes the path wide (`GetModuleFileNameW`); `shexreg.c` (C) gets `const WCHAR*`; the
  existing registration is read with `RegQueryValueExW` and checked with `GetFileAttributesW` /
  `LoadLibraryW`; the value is written with `RegSetValueExW` (REG_SZ, same key and value).
- Not driven: a probe would write the machine's shell-extension registration.

## R4 - the bug report

- `PrintBugReport` runs in a crash; it uses static buffers. The module line gets its own static
  buffer sized for `2 * MAX_PATH` UTF-16 units of UTF-8 (3 bytes each); `SalGetModuleFileNameU8`
  failing -> `Module Name: (cannot be read)`. No allocation.

## R5 - found while reading

- `GetResolvedPathMountPointAndGUID` copies its input with `strcpy` into `MAX_PATH` bytes; its
  callers pass at most `MAX_PATH`-byte panel paths today, but the plug-in service `IsPathOnSSD` takes
  any path. A longer input is refused (FALSE) instead of overrunning the stack - fixed on the way
  (stop-rules rule 11, severity <= 5: no caller passes one today).

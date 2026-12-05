# Research - feature 453

## R1 The dialog

- **Decision**: `IFileOpenDialog` (`CLSID_FileOpenDialog`) with options added to its defaults:
  `FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR`; `SetTitle` with
  the wide title; `Show(owner)`; `GetResult` -> `IShellItem::GetDisplayName(SIGDN_FILESYSPATH)`.
  `HRESULT_FROM_WIN32(ERROR_CANCELLED)` = nothing picked.
- **Rationale**: it is the Windows folder picker of the standard Open dialog family (address bar,
  navigation pane, search, resizable, themed by Windows) - the maintainer's decision.
  `FOS_FORCEFILESYSTEM` keeps the old `BIF_RETURNONLYFSDIRS` rule (no virtual items).
  `FOS_NOCHANGEDIR` keeps the process's current directory (the program sets it per panel).
- **Alternatives**: `SHBrowseForFolderW` with `BIF_NEWDIALOGSTYLE` (still the tree, no address
  bar - not the standard picker, and the code comment of the old dialog records focus problems);
  `IFileDialogCustomize::AddText` for the old comment (first rejected as a stray label at the
  bottom; taken by review 2: for Undelete and UnCAB the comment is the only explanation).

## R2 The start folder

- **Decision**: a pure rule (`SalFolderPickStartW`, `SalFolderPickParentW`): accept only an
  absolute drive path (`X:`, `X:\...`) or a UNC path with a share (`\\server\share...`), also with
  the `\\?\` / `\\?\UNC\` prefix (removed); `/` is treated as `\`; trailing backslashes removed
  except at the root (`X:\`); `X:` becomes `X:\`. The caller then tries the folder and each parent
  up to the root: the first that exists as a directory (`GetFileAttributesW`) and parses
  (`SHCreateItemFromParsingName`) is given to `SetFolder`. Nothing usable = no `SetFolder`
  (Windows' remembered folder).
- **Rationale**: an archive path (`C:\a.zip\dir`) or a plug-in path (`ftp://...`) must never be
  parsed into a non-folder item; a gone folder should show the place it was in (measured: the
  old dialog left the field unchanged).
- **Alternatives**: `SetDefaultFolder` (only used when Windows remembers nothing - the picker
  would not open where the user is); parsing the text without a check (an `ftp://` URL parses to
  an Internet item).

## R3 Encodings and the plug-in service

- **Decision**: the core's `GetTargetDirectory` takes the title and the start folder as UTF-8
  (core callers: `LoadStrU8`; Change Directory's caption is already UTF-8). The plug-in
  forwarder `CSalamanderGeneral::GetTargetDirectory` converts the plug-in's title and start
  folder with `SalLegacyToU8Alloc` (valid UTF-8 kept, else code page -> UTF-8, the 052 intake
  rule) and keeps converting the result to the code page (069). The comment (review 2) likewise.
- **Rationale**: plug-ins pass code-page captions (FTP: `GetWindowText`) and sometimes UTF-8
  folders (FTP reads its field wide and converts to UTF-8); the legacy-intake helper accepts
  both. The result's encoding is a frozen contract (069, FR-009 there).
- **Alternatives**: a new UTF-8 service for plug-ins (an ABI change - not needed, the helper
  `SplBrowseForFolderU8` already is the UTF-8 route, rule 104).

## R4 The theme

- **Decision**: no theming code. The picker is dark when Windows apps are dark.
- **Rationale**: the program's Dark theme is its own setting; forcing a system dialog dark needs
  the undocumented `SetPreferredAppMode` / `AllowDarkModeForWindow`, which the project avoids
  (features 044, 049: `themes.cpp`). The maintainer's machine has `AppsUseLightTheme = 1`: the
  picker is light there - recorded as a limit in the closing report and the changelog entry.
- **Alternatives**: a dark DWM title bar only (`ThemeApplyToTopLevel` via `IFileDialogEvents`) -
  a dark caption on a light body; rejected as inconsistent.

## R5 Placement

- **Decision**: `Show(owner)`; no centring. The `hCenterWindow` / `centerWindow` arguments are
  accepted and ignored.
- **Rationale**: the standard dialog places itself relative to its owner and remembers its size;
  moving it needs its window (`IOleWindow` from an event hook) - complexity without value.

## R6 Network only

- **Decision**: `SHGetKnownFolderItem(FOLDERID_NetworkFolder)` -> `SetFolder`. No lock to the
  network (impossible in this dialog); any picked file-system folder is returned.
- **Rationale**: the callers (Change Drive > network) only change the panel path - any folder is
  valid there.

## R7 Exceptions and failures

- **Decision**: the core keeps its `__try` / `GTDExceptionHasOccured` around the call (raw COM
  pointers only, no C++ objects with destructors, so `__try` compiles). A failed creation or
  `Show` error other than cancel: `TRACE_E` in the core, nothing picked.

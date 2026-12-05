# Contract - `src/common/salfolderpick.h` (feature 453)

Header-only; included by the core (`shellib.cpp`), by the plug-ins' `splfiledlg.h`
(`../../common/salfolderpick.h`) and by `saltests`. Needs `<windows.h>`, `<shobjidl.h>`,
`<knownfolders.h>` (it includes them).

## Pure part (tested by saltests)

```cpp
// The first folder to try for the start text 'in' (UTF-16): TRUE and 'out' (outCount units)
// holds the normalized absolute folder; FALSE = no usable folder (relative, a URL, a server
// without a share, empty, or it does not fit 'out').
BOOL SalFolderPickStartW(const WCHAR* in, WCHAR* out, size_t outCount);

// In place: removes the last component of a normalized folder; FALSE at the root (unchanged).
BOOL SalFolderPickParentW(WCHAR* path);
```

## Dialog part

```cpp
// Shows the modern folder picker (IFileOpenDialog, FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM).
// owner: the owner window (a child stands for its top-level window, review 1); title: the
// caption (NULL = Windows' own); comment: a line of text in the picker (NULL / "" = none,
// review 2); startDir: the start text (NULL / "" = none); network: TRUE = start at Network
// (startDir ignored).
// S_OK: *picked = the picked folder (file-system path, CoTaskMemFree it);
// S_FALSE: cancelled; an error HRESULT: the dialog could not be shown (nothing picked).
// Any thread (reviews 1 and 2): without COM, OLE is initialised for the call; in the
// multithreaded apartment, the picker runs on a helper STA thread while the caller dispatches
// its messages; an STA is used as it is.
HRESULT SalPickFolderW(HWND owner, const WCHAR* title, const WCHAR* comment, const WCHAR* startDir,
                       BOOL network, WCHAR** picked);
```

## Callers (unchanged signatures)

| Function | Title / start folder in | Result out | Unchanged rules |
|---|---|---|---|
| `GetTargetDirectory` (core, `shellib.cpp`) | UTF-8 (`comment` shown as a text line since review 2; `hCenterWindow` ignored) | UTF-8, `MAX_PATH` bytes | too long -> `IDS_TOOLONGPATH`, `path` written only on success; NetHood resolved (`ResolveNetHoodPath`) |
| `CSalamanderGeneral::GetTargetDirectory` (plug-in service) | plug-in text: code page or UTF-8 (`SalLegacyToU8Alloc`) | code page when convertible (069), else UTF-8 | as above |
| `SplBrowseForFolderU8` (plug-ins' helper) | `titleW` UTF-16, `initDir` UTF-8 (`commentW` shown as a text line since review 2; `centerWindow` ignored) | UTF-8, `pathSize` bytes | too long -> `SplShowNameTooLongW`; NetHood via `ResolveNetHoodFolderW` (121, 304) |

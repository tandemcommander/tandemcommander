# Contract - 519 wrappers and changed internal functions

All paths are UTF-8 (WTF-8, 066) in display form. None of these is part of the plug-in interface.

## src/common/salfileio.h (new)

```cpp
// GetCompressedFileSizeW of a UTF-8 path (\\?\ form, never cut): the low DWORD, '*hi' the high one;
// INVALID_FILE_SIZE with GetLastError() as the W call sets it, ERROR_INVALID_NAME for a path that
// cannot be converted.
DWORD SalGetCompressedFileSize(const char* u8path, DWORD* hi);

// GetVolumeNameForVolumeMountPointW of a UTF-8 mount point / root ("C:\", "C:\mnt\Zálohy\"; the
// trailing backslash is the caller's, as for the W call): the whole path, as is below MAX_PATH
// UTF-16 units, the \\?\ form from MAX_PATH on. The volume name ("\\?\Volume{...}\") as UTF-8 into
// 'volumeName' (size in bytes); FALSE when the call fails (GetLastError() kept), the path cannot be
// converted (ERROR_INVALID_NAME) or the name does not fit (ERROR_INSUFFICIENT_BUFFER; the buffer
// then holds "").
BOOL SalGetVolumeNameForVolumeMountPointU8(const char* u8mountPoint, char* volumeName, int volumeNameSize);

// The full path of 'module' (NULL: the program) as UTF-8 into 'buf' (bufSize bytes); FALSE (and "")
// when it cannot be read whole or does not fit - never a code-page or cut form. No allocation.
BOOL SalGetModuleFileNameU8(HMODULE module, char* buf, int bufSize);
```

## Changed internal functions

- `RestoreNetworkConnection(HWND, const char* name, const char* remoteName, DWORD*, LPNETRESOURCE)`
  is removed. Its two routes:
  - the core's UNC root -> `static BOOL ConnectUncRootW(HWND parent, const WCHAR* root)` in
    `drivelst.cpp` (the Windows 7+ flow, same messages);
  - the plug-in service -> `DWORD SalWNetAddConnection2InteractiveU8(LPNETRESOURCE)` (consts.h):
    `WNetAddConnection2W(..., CONNECT_INTERACTIVE)` with the UTF-8 strings converted whole;
    `ERROR_INVALID_NAME` for text that is not UTF-8, `ERROR_NOT_ENOUGH_MEMORY` when a copy fails.
- `NonBlockingWNetAddConnection3` (ANSI) and `GetUserName` (drivelst.cpp) are removed;
  `NonBlockingWNetAddConnection3W` serves the background attempt.
- `SHGetFileInfoAux(LPCTSTR, ..., SHFILEINFO*, ...)` -> `SHGetFileInfoAuxW(LPCWSTR, ..., SHFILEINFOW*, ...)`.
- `SECRegisterToRegistry(const char*, BOOL, REGSAM)` -> `SECRegisterToRegistry(const WCHAR*, BOOL, REGSAM)`.
- `GetResolvedPathMountPointAndGUID`: an input of `MAX_PATH` bytes or more -> FALSE (was a stack
  overrun); signature (and the plug-in service) unchanged.

## Debug seam (Debug builds only)

`TC_PROBE_UNC_LOG=<file>`: `CheckAndConnectUNCNetworkPath` appends UTF-8 lines
`list <root> -> <err>`, `background <root> -> <err>`, `connect <root> -> <err>`, `shell <path>`.
`TC_PROBE_UNC_LIST_ERR=<n>`: the listing of the root answers `n` instead of the real result.
`TC_PROBE_UNC_CONNECT_ERR=<n>`: `ConnectUncRootW` answers `n` instead of Windows' interactive dialog.

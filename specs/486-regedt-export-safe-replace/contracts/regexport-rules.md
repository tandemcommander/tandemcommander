# Contract - `src/common/salregexport.h` (feature 486)

Header-only, wide, pure (no system calls); used by `regedt.spl` and `saltests`.

## `void SalRegExportAppendArg(std::wstring& cmd, const WCHAR* arg)`

Appends one space (when `cmd` is not empty) and `arg` always in double quotes, escaped by the rules
`CommandLineToArgvW` and the MSVC CRT use: a run of n backslashes followed by `"` becomes 2n+1
backslashes and `"`; a run of n backslashes at the end becomes 2n; any other character is copied.
Round trip: `CommandLineToArgvW` of the result gives `arg` back for every input.

## `BOOL SalRegExportBuildCommand(const WCHAR* toolDir, BOOL wholeRegistry, const WCHAR* key, const WCHAR* outFile, std::wstring& cmd)`

- `toolDir` empty or NULL -> FALSE (never a bare program name).
- A backslash is added after `toolDir` when it does not end with one.
- `wholeRegistry`: `"<toolDir>regedit.exe" /e "<outFile>"` (`key` ignored).
- otherwise: `"<toolDir>reg.exe" EXPORT "<key>" "<outFile>" /y` (`key` NULL or empty -> FALSE).
- Result longer than 32,766 characters (CreateProcessW's limit with the NUL) -> FALSE, `cmd` cleared.

## `BOOL SalRegExportEnvWithVar(const WCHAR* block, const WCHAR* name, const WCHAR* value, std::wstring& out)`

`block` is an environment block (`a=b\0c=d\0\0`, NULL = empty). `out` = every entry of `block`
except one whose name equals `name` (ordinal, case-insensitive; entries starting with `=` such as
`=C:=C:\x` are kept as they are), then `name=value`, then the closing NUL - so `out.c_str()` is a
valid block. FALSE when `name` is empty or holds `=`.

## `BOOL SalRegExportSucceeded(DWORD exitCode, ULONGLONG outSize)`

TRUE only for exit code 0 and a non-empty output.

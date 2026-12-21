# Implementation Plan: The compiler refuses code-page Windows file calls in the core

**Branch**: `520-forbid-cp-calls` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/520-forbid-cp-calls/spec.md`

## Summary

A list header `src/common/salnocpcalls.h`, included at the end of `src/precomp.h`, marks every
code-page ("A") Windows function that takes or returns a path or a module name with
`#pragma deprecated` and turns C4995 into an error. The 160 sites measured at caf7533e8 are then
converted to the wide wrappers (`salfileio.h` family, new small wrappers where needed), removed
(harmful or unreachable fallbacks) or marked `#pragma warning(suppress : 4995) // code-page call: <reason>`.
`tools/check_cp_calls.py` lists the exceptions, refuses unmarked or reason-less suppressions and what the
compiler cannot see, runs in every `build.cmd`; its `--negative-control` mode proves an added call fails
(run by `build.cmd full`). The draft rule `ansi-api-on-utf8-path` of `check_encoding.py` is removed;
`CLAUDE.md` and `architecture/08-code-standards.md` state the rule.

Maintainer decisions followed: the core stays UTF-8 with wrappers around the wide functions (no UTF-16
rewrite); the A versions of the file functions are forbidden completely with marked exceptions only - the
compiler checks identifiers, never variable names. (The two procedure decisions - never split, ten
attempts / reviews - govern the run, not the product.)

## Technical Context

**Language/Version**: C++ (`/std:c++latest`), MSVC v143, Python 3 for the check
**Primary Dependencies**: Windows SDK headers; existing wrappers `src/common/salfileio.h`, `salunicode.h`, `salpath.h`, `salshell.h` (`SalGetEnvVarU8`), `consts.h` (`SalSetCurrentDirectoryU8`, `SalGetFolderPathU8`)
**Storage**: N/A
**Testing**: `saltests` (new wrappers), `tools/check_cp_calls.py` (+ its own `--self-test`), negative control, a hidden-desktop GUI probe for converted places with a visible effect
**Target Platform**: Windows 11 x64; Debug and Release, installed and portable editions
**Project Type**: desktop application (core `salamand.vcxproj`)
**Constraints**: plug-in ABI unchanged (interface method `GetDiskFreeSpace` stays); behaviour of ASCII places unchanged; never cut a path (refuse instead)
**Scale/Scope**: ~160 sites in ~40 files

## Constitution Check

- I Build reproducibility: the check is a Python script in the tree, the list header is source; no new dependency. PASS
- II Backward compatibility: no setting, file format or plug-in interface changes; code-page services for older plug-ins stay (marked). PASS
- III Incremental modernization: sites converted one by one to existing wrappers; no rewrite (maintainer decision). PASS
- IV Windows commitment: wide Windows APIs. PASS
- V Plugin architecture: `spl_*.h` untouched; the interface method named like a Windows function is a marked exception. PASS
- VI UI consistency: no UI change. PASS

## Design

### D1 - The list header

`src/common/salnocpcalls.h`: includes the SDK headers whose functions it lists (`windows.h`,
`shellapi.h`, `shlobj.h`, `commdlg.h`, `winver.h`, `aclapi.h`, `commctrl.h`, `mmsystem.h` via windows.h,
`winnetwk.h`) so that no later include re-declares a listed name; then `#pragma deprecated(<name>)` for
every listed A function; then `#pragma warning(error : 4995)`. `precomp.h` includes it last. Not listed:
`psapi.h` / `shlwapi.h` functions (their headers are included later by some sources; the core uses none
of their path functions; the check covers shlwapi path queries by text).

### D2 - Exception mark and the check

Mark: `#pragma warning(suppress : 4995) // code-page call: <reason>` on the line before the call (the
suppression covers the next line). `tools/check_cp_calls.py` scans the core's `.cpp` and `.h` files
(`src/*`, `src/common/*` except `dep/` and `webhost/`, `src/reglib/src/*`; not `plugins/`, `saltests/`,
`shellext/`):

- every `4995` in a `#pragma warning` other than the mark form → finding (`disable`, `default`, a level,
  `push` + `disable`, `__pragma`);
- a mark without a reason of at least three words → finding;
- a mark whose next line names no listed function (stale mark) → finding;
- `SHCNF_PATH`, `SHCNF_PATHA`, `SHARD_PATH`, `SHARD_PATHA`, `SHCNF_PRINTER`, `SHCNF_PRINTERA` → finding;
- a listed A name inside a string literal (taken with `GetProcAddress`) → finding;
- an un-suffixed shlwapi path query (`PathFileExists(`, `PathIsDirectory(`, ...) → finding;
- `#pragma deprecated` lines of the list header are the list: the script reads the names from it.

`--list` prints every exception (file:line, function, reason); `--self-test` runs the rules on built-in
samples; `--negative-control [--config Debug|Release] [--portable]` writes a scratch `.cpp` under `%TEMP%`
and compiles it with `cl /Zs` through `src/precomp.h` with the core's defines and include paths: one
added `DeleteFile(p)` must fail with C4995; the same file with the call marked, and with
`DeleteFileW`, must compile. `build.cmd` runs the scan after the encoding guard; `build.cmd full` also
runs `--negative-control` for the configuration being built.

### D3 - Site treatment (per class)

| Class | Treatment |
|---|---|
| fixed system library / module name (`LoadLibrary("x.dll")`, `GetModuleHandle`) | `...W(L"x.dll")` - exact equivalent |
| resource number (`LoadImage(h, MAKEINTRESOURCE(n), ...)`) | `LoadImageW(h, MAKEINTRESOURCEW(n), ...)` |
| fixed web address (`ShellExecute`) | `ShellExecuteW` with the literal |
| drive root / path to `GetDriveType` | new `SalGetDriveTypeU8(const char*)` (wide; a text the conversion refuses → `DRIVE_NO_ROOT_DIR`, what Windows returns for an invalid root) |
| `GetSystemDirectory` / `GetWindowsDirectory` into a char buffer | new `SalGetSystemDirectoryU8` / `SalGetWindowsDirectoryU8` (wide + `SalWToU8`, 0 when it does not fit) |
| `SetCurrentDirectory(utf8)` | existing `SalSetCurrentDirectoryU8` |
| `GetVolumeInformation` / `GetDiskFreeSpaceEx` of a UTF-8 path | the existing core helpers made public in `salfileio.h` (`SalGetVolumeInformationU8`, `SalGetDiskFreeSpaceExU8`) |
| `GetShortPathName` of system folders | `SalGetShortPathName` |
| `ExpandEnvironmentStrings` | new `SalExpandEnvU8` (wide + UTF-8) |
| `GetModuleFileName` of the core | existing `SalGetModuleFileNameU8` |
| A fallback after any failure | removed |
| A fallback after a refused conversion, core-own text | removed, fails with `ERROR_INVALID_NAME` |
| A fallback / service reachable with older plug-ins' code-page text | marked: `plugin-ansi-services-interface-decision` |
| place with an item of its own | marked naming the item |
| handle-tracking wrapper definitions (`handles.cpp`), interface method `GetDiskFreeSpace` | marked |
| `SHChangeNotify(..., SHCNF_PATH, utf8)` (check finding) | `SHCNF_PATHW` with the wide path |

Each site's treatment is recorded in `fix-log.md` (site table), with its measured class.

### D4 - Order

1. Header + check + negative control with the warning at level 1 (build stays green) → count again in
   the real build (Debug, Release, portable) - the count is the work list.
2. Wrappers + `saltests`.
3. Convert by file group, rebuilding; remove fallbacks; mark the rest.
4. Switch to `error`, full builds of the four configurations, negative control of each.
5. Probe of the converted places with a visible effect; docs; review.

## Project Structure

```text
src/common/salnocpcalls.h        (new) the list
src/precomp.h                    includes it last
src/common/salfileio.h/.cpp      new wrappers
src/**/*.cpp                     the sites
src/saltests/saltests.cpp        checks of the wrappers
tools/check_cp_calls.py          (new) exceptions check, self-test, negative control
build.cmd                        runs the check (+ negative control in full)
tools/check_encoding.py          draft rule removed
CLAUDE.md, architecture/08-code-standards.md
specs/520-forbid-cp-calls/       fix-log, probe/, closing report
```

## Complexity Tracking

None.

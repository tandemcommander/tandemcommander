---
title: The code-page call guard of the core has small gaps left by review 3
type: tech-debt
status: new
severity: 2
area: encoding
source: review:520
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# The code-page call guard of the core has small gaps left by review 3

## Problem

Feature 520 made every listed code-page Windows file function an error in the core
(`src/common/salnocpcalls.h`, checked by `tools/check_cp_calls.py`). Its third refute-first review
found no defect, only gaps that let a future code-page call compile unseen; none of them is used or
present in the core today (severity 2: nothing goes wrong now, the guard is just less complete):

1. Path-taking `A` functions the core's headers declare but the list misses:
   `GetWindowModuleFileNameA`, `PrivateExtractIconsA`, `WinHelpA`, `TreeResetNamedSecurityInfoA`,
   `WNetAddConnection4A`, `WNetUseConnection4A`, `RegLoadMUIStringA`, `SHCreateFileExtractIconA`,
   `Shell_GetCachedImageIndexA`, `SHGetIconOverlayIndexA`, `SHUpdateImageA`, `IsLFNDriveA`,
   `PathIsSlowA`, `SHSetUnreadMailCountA`, `NeedCurrentDirectoryForExePathA`. Later, when the target
   version moves past `_WIN32_WINNT=0x0601`: `CreateDirectory2A`, `RemoveDirectory2A`,
   `DeleteFile2A` (declared only for `NTDDI_WIN11_GE`).
2. `#pragma system_header` in a core header together with `/external:W0`
   (`<ExternalWarningLevel>` in the project) switches C4995 off; the check looks at neither.
3. Two core sources compiled with the core's precompiled header are outside the source scan:
   `src/plugins/shared/dbg.cpp` and `src/common/dep/bzip2/internal_e.cpp` (only headers of those
   folders get the pragma rule).
4. `src/salamdr2.cpp` `DriveTypeU8OrCodePage` keeps a `MultiByteToWideChar(CP_ACP, ...)` fallback for
   the plug-in path (pre-existing, not a listed function).

## Evidence

- Review 3 of feature 520 at commit af44cff4f, recorded in `specs/520-forbid-cp-calls/fix-log.md`
  section *Review 3*: the reviewer compared every `A` declaration of SDK 10.0.26100 with the list,
  and measured item 2 with a standalone `cl` (the call errors without `/external:W0`, builds with
  exit 0 with it).
- `tools/check_cp_calls.py` `scan_files` (globs `src/*.cpp`, `src/common/*.cpp`,
  `src/reglib/src/*`), `PROJECT_OFF_RE` (no `ExternalWarningLevel` / `/external:`).

## Expected

The functions of point 1 are listed (each still compiles the core: none is used); the check refuses
`#pragma system_header` in a core source or header and `/external:W<n>` / `ExternalWarningLevel` in
the core's project files; `dbg.cpp` and `internal_e.cpp` get at least the pragma rule; point 4 is
either removed (a refusal, as the other fallbacks of feature 520) or marked with its reason.

## Notes

Related to `forbid-code-page-windows-file-calls-in-plug-ins` (the same guard for the plug-ins).
Found after feature 520's review rounds; by the maintainer's rule (findings of severity 1-3 after a
review go to the Inbox, not into more rounds) they were not fixed in 520.

## Log

- 2026-12-21 — created (source review:520)
- 2026-12-21 — related item forbid-code-page-windows-file-calls-in-plug-ins done in feature 521

# Implementation Plan: Core places that pass UTF-8 paths to code-page Windows calls with a visible effect

**Branch**: `519-code-page-path-calls` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/519-code-page-path-calls/spec.md`

## Summary

Every site the item names hands Windows the core's UTF-8 path through the code-page (A) function. Each
call becomes the wide one with the whole, exact name, through wrappers in `src/common/salfileio.*`
(UTF-8 -> UTF-16 whole, the `\\?\` form where the path is long, never cut, never through the code
page): the permissions read of a move, the size on disk of a compressed or sparse file, the volume
name of a path, the program's own path; the UNC check-and-connect chain becomes wide end to end (the
background attempt, Windows' sign-in dialog, the shell fallback, and the plug-in service
`SalWNetAddConnection2Interactive` whose `NETRESOURCE` is UTF-8 by interface 104). The Explorer-
extension registration (`shexreg.c`) reads and writes the registered path wide.

Maintainer decisions followed: the item is one feature and is never split (binding). The second
decision (ten attempts / ten reviews) is about the procedure; the run follows the batch's same limits.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), C for `shexreg.c`; MSVC v143
**Primary Dependencies**: Win32 only (advapi32, kernel32, mpr, shell32 - all linked already)
**Storage**: the shell-extension registration value (unchanged location and type, now written wide)
**Testing**: `saltests` (real-file checks of the new wrappers under `%TEMP%`); GUI probe on the hidden
desktop (`specs/519-code-page-path-calls/probe/cp519_probe.ps1`); the API measurement script
`probe/measure_api.py`
**Target Platform**: Windows 11+ x64
**Project Type**: desktop application (core `salamand`)
**Performance Goals**: no change (one allocation per call, as the other Sal* wrappers)
**Constraints**: plug-in ABI unchanged (signatures, interface version); no UI string added or changed
(no `.slt` refresh); `check_encoding.py --strict` TOTAL 0
**Scale/Scope**: about 10 call sites in 9 files, 3 new wrappers

## Constitution Check

| Principle | Status |
|---|---|
| I Build reproducibility | no new file in the projects (wrappers go into the existing `salfileio.cpp`), no dependency |
| II Backward compatibility | bug fix; messages, questions, registry layout, plug-in interface unchanged; the 8.3 retry of the size on disk removed (it existed only for the code-page name); unreachable pre-Windows-7 code removed |
| III Incremental modernization | wrappers in `src/common/salfileio.*` with `saltests` checks |
| IV Windows commitment | wide Win32 calls, Windows 11+ (pre-7 branches dropped) |
| V Plugin architecture | `SalWNetAddConnection2Interactive` keeps its signature; its strings are read as UTF-8 per interface 104; no version bump |
| VI UI consistency | same messages and dialogs |

Gate: PASS (re-checked after design: PASS).

## Project Structure

### Documentation (this feature)

```text
specs/519-code-page-path-calls/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/wrappers.md      # the new salfileio wrappers and the changed internal functions
├── fix-log.md
└── probe/                     # measure_api.py, cp519_probe.ps1, results
```

### Source Code

```text
src/common/salfileio.h/.cpp   SalGetCompressedFileSize, SalGetVolumeNameForVolumeMountPointU8, SalGetModuleFileNameU8
src/worker.cpp                DoMoveFile: SalGetNamedSecurityInfo
src/fileswn6.cpp              atCountSize: SalGetCompressedFileSize, no 8.3 retry
src/salamdr1.cpp              HasTheSameRootPathAndVolume, PathsAreOnTheSameVolume: volume name wide;
                              the Explorer-extension registration: program folder wide
src/salamdr7.cpp              GetResolvedPathMountPointAndGUID: volume name wide, input length checked
src/drivelst.cpp              CheckAndConnectUNCNetworkPath wide; ConnectUncRootW (Windows 7+ flow of
                              RestoreNetworkConnection for a UNC root); the plug-in service wide; the
                              ANSI helper thread branch, GetUserName and the CredUI branches removed;
                              Debug seam TC_PROBE_UNC_*
src/shiconov.cpp              SHGetFileInfoAux -> wide
src/consts.h, src/zip.cpp     declaration / plug-in service call updated
src/bugreprt.cpp              Module Name line from SalGetModuleFileNameU8
src/shexreg.c, src/shexreg.h  SECRegisterToRegistry takes the wide path; reads, checks and writes wide
src/saltests/cp519_tests.inc  wrapper checks on real files
```

**Structure Decision**: existing core files only; tests as one `.inc` included by `saltests.cpp`.

## Complexity Tracking

None.

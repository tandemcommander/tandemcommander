# Implementation Plan: Registry Editor keeps its top-index memory inside its bounds below deep keys

**Branch**: `494-regedt-topindex-deep` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/494-regedt-topindex-deep/spec.md`

## Summary

The Registry Editor remembers the panel's scroll position (top index) per level entered by Enter in
`CTopIndexMem`, whose path is `WCHAR Path[MAX_PATH]` while the panel's path can be 511 characters;
`Push` copies it with `wcscpy` (measured: Debug assertion "Buffer is too small" at a 370-character
path). The memory's rules move into a header-only template `CSalTopIndexMemW<PathCap, Levels>` in
`src/common/saltopindexmem.h`: the path buffer is `PathCap` characters, `Push` measures the path
first and clears the memory instead of copying a path that does not fit, the rest of the rules stay
word for word. The Registry Editor instantiates it with `MAX_FULL_KEYNAME` (545) and 50 levels.
`saltests` checks the rules, the bound and a canary after the object. On the way: the three Find
routes and the menu Export pass `MAX_FULL_KEYNAME - len` to `GetCurrentPathW`; Find's *Focus*
closes the key it opens.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI only (`CompareStringW`)
**Storage**: N/A (in-memory state of the plug-in's file-system object)
**Testing**: `saltests` (header rules), hidden-desktop probe `probe/topindex494_probe.ps1`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`regedt.spl`)
**Performance Goals**: N/A (one `wcslen` more per Enter)
**Constraints**: header-only (plug-ins cannot compile a `.cpp` from `src/common`); plug-in ABI untouched
**Scale/Scope**: 1 new header, 1 tests include, 6 sites in `src/plugins/regedt/`

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; the header is vendored source |
| II Backward compatibility | no stored data, no ABI change; behaviour for paths that fit is unchanged |
| III Incremental modernization | only the bound of one class and four size arguments change |
| IV Windows commitment | WinAPI only |
| V Plugin architecture preservation | `spl_*.h` untouched; the change is inside the plug-in |
| VI UI consistency | no UI string, dialog or menu changes |

Gate: PASS (before and after design).

## Project Structure

### Documentation (this feature)

```text
specs/494-regedt-topindex-deep/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/topindexmem.md
├── probe/topindex494_probe.ps1 (+ result_*.txt)
└── fix-log.md
```

### Source Code (repository root)

```text
src/common/saltopindexmem.h          new: CSalTopIndexMemW<PathCap, Levels>
src/saltests/topindex494_tests.inc   new: its checks; included and called from saltests.cpp
src/plugins/regedt/regedt.h          CTopIndexMem = CSalTopIndexMemW<MAX_FULL_KEYNAME, TOP_INDEX_MEM_SIZE>
src/plugins/regedt/precomp.h         includes the header
src/plugins/regedt/fs.cpp            the old Push / FindAndPop bodies removed
src/plugins/regedt/fs3.cpp           CMD_SEARCH: MAX_FULL_KEYNAME - len
src/plugins/regedt/fs5.cpp           OpenFindDialog: MAX_FULL_KEYNAME - len
src/plugins/regedt/menu.cpp          MID_FIND and MID_EXPORT: MAX_FULL_KEYNAME - len
src/plugins/regedt/finddlg2.cpp      CMD_FINDFOCUS: RegCloseKey of the opened key
```

**Structure Decision**: the rule in `src/common/` (header-only, `saltests`), the plug-in uses it.

## Complexity Tracking

None.

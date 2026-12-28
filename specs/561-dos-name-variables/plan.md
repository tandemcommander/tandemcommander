# Implementation Plan: Commands of external programs no longer use short DOS names

**Branch**: `561-dos-name-variables` | **Date**: 2026-12-28 | **Spec**: [spec.md](spec.md)

## Summary

1. `src/common/salarcdosvar.h` (header-only, pure): converts one field of an archiver command, keeps the quotation state for the next field.
2. `PackConvertDosVariables` (`src/packers.cpp`) applies it to the external entries at every load of the settings; `salamdr1.cpp` saves them at once when something changed.
3. The four variables, their functions, the substitute archive name and the two DOS length limits leave `pack1/2/3.cpp`; the list file with *long file names* off
   gets relative short names.
4. The menus of `execute.cpp` and of Batch Rename / Registry Editor lose the DOS entries; the expansion tables stay. The texts go, `.slt` refresh.

Decisions of the maintainer followed: 1 (remove and convert archivers), 2 (menus only elsewhere).

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI
**Primary Dependencies**: none new
**Storage**: registry, `Packers & Unpackers\Custom Packers|Custom Unpackers`; same values, same version 106
**Testing**: `saltests` (`dosvar561_tests.inc`); hidden-desktop probe `probe/dos561_probe.ps1` with a folder without short names
**Target Platform**: Windows 11 x64
**Project Type**: desktop application
**Performance Goals**: nothing measurable at start
**Constraints**: never cut a command; settings stay usable by older versions; plug-in interface unchanged
**Scale/Scope**: about 10 source files, 3 language modules

## Constitution Check

| Principle | |
|---|---|
| I. Build reproducibility | no new tool |
| II. Backward compatibility | the full-name variables exist since 0.1.x; stored commands elsewhere untouched |
| III. Incremental modernization | code for DOS programs leaves, no new abstraction |
| IV. Windows | - |
| V. Plug-in architecture | no interface change |
| VI. UI consistency | shorter menus of the same kind |

No violation. Re-checked after the design: the same.

## Project Structure

```text
src/common/salarcdosvar.h        the conversion (pure)
src/packers.cpp, pack.h, zip.h   applied to the loaded entries
src/mainwnd2.cpp, salamdr1.cpp   called after loading; saved once
src/pack1.cpp, pack2.cpp, pack3.cpp   variables, substitute name, limits
src/common/sallonglimits.h, salpacklist.h   helpers that lose their use
src/execute.cpp, src/texts.rh2, src/lang/texts.rc2   menus, texts
src/plugins/renamer, src/plugins/regedt   menus, texts
src/saltests/dosvar561_tests.inc
translations/*/{salamand,renamer,regedt}.slt
help/src/hh/salamand/*.htm, CHANGELOG.md
```

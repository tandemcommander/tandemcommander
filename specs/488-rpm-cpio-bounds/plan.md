# Implementation Plan: TAR plug-in refuses RPM headers and cpio names that point outside the file

**Branch**: `488-rpm-cpio-bounds` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/488-rpm-cpio-bounds/spec.md`

## Summary

The TAR plug-in's RPM viewer (F3 on `.rpm`) and RPM header reader trust the header's index count,
section size and every entry's offset / count; the cpio name reader trusts a name size of 0. A
header-only rule set `src/common/salrpmbounds.h` (`SalRpmHeaderSizesFit`, `SalRpmEntryFits`,
`SalRpmElementSize`, `SalCpioNameSizeValid`) with `saltests` checks decides; `rpmview.cpp`
(`RPMReadHeader`, `PrintIndexEntry`, `RPMReadSignature`) and `untar.cpp` (`ReadCpioName`) apply it;
`compress/uncompress.cpp` gets the whole-table clear and the `MaxBitsNumber < 9` refusal.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (MSVC v143, `/std:c++latest`)
**Primary Dependencies**: none new; the TAR plug-in (`src/plugins/tar`) includes headers of `src/common/` (header-only rules, as `salcpiolink.h`)
**Storage**: N/A
**Testing**: `saltests` (pure rules); GUI probe `probe/rpm488_probe.ps1` on the hidden desktop with fixtures from `probe/mkrpm488.py`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (DLL `.spl`)
**Performance Goals**: an entry check is O(entry bytes); a string array's scan stops at the section's end
**Constraints**: plug-in ABI unchanged; no new UI string (existing `IDS_CPIOERR_HEADER`, `IDS_GZERR_BADFLAGS`); no `.slt` refresh
**Scale/Scope**: 4 source files + 1 new header + saltests

## Constitution Check

- I Build reproducibility: no new dependency, header-only rule - PASS.
- II Backward compatibility: well-formed packages / archives behave as before (probe controls); rpm's own limits refuse nothing rpm writes - PASS.
- III Incremental modernization: local fixes at the sites - PASS.
- IV Windows commitment: unchanged - PASS.
- V Plugin architecture preservation: no change to `spl_*.h` or `LAST_VERSION_OF_SALAMANDER` - PASS.
- VI UI consistency: existing message texts and titles - PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/488-rpm-cpio-bounds/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/salrpmbounds.md
├── fix-log.md
├── probe/ (mkrpm488.py, rpm488_probe.ps1, results)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salrpmbounds.h            # new: the pure rules
src/saltests/saltests.cpp            # TestRpmBounds488
src/plugins/tar/rpm/rpmview.cpp      # RPMReadHeader, PrintIndexEntry, RPMReadSignature
src/plugins/tar/untar.cpp            # ReadCpioName
src/plugins/tar/compress/uncompress.cpp  # PrefixTab clear, MaxBitsNumber >= 9
```

**Structure Decision**: rules in `src/common/` (header-only: the TAR plug-in cannot compile a `.cpp` of `src/common`), consumers in the plug-in.

## Complexity Tracking

None.

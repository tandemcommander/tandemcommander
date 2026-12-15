# Implementation Plan: An ISO 9660 folder met again marks the listing incomplete

**Branch**: `492-uniso-met-again-mark` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/492-uniso-met-again-mark/spec.md`

## Summary

The ISO 9660 reader of the ISO plug-in (`CISO9660::ListDirectoryRe`, `src/plugins/uniso/iso9660.cpp`)
returns `ERR_OK` for a folder whose (block, length) pair its walk met before - listed empty, nothing
marked - so a whole Unpack with "Delete archive after unpacking" deletes an image whose second path was
never extracted. The fix: on a folder met again, the **listing walk** marks the listing incomplete
(`Image->ListingLeftOut.SetIncomplete()`), exactly as the UDF and Xbox walks do since feature 400; the
quiet fit walk and the Rock Ridge count walks (`FitCheck` TRUE) never mark. The decision is a pure rule
in `src/common/salisowalk.h` (`SalIsoMetAgainMarks`) with saltests checks, including a model of a listing
walk that shares its visited set with a quiet count walk. A new probe `iso492_probe.ps1` repeats 401's
five rows with IS-HLINK and IS-LOOP expecting the image kept.

Maintainer decisions of the item: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143  
**Primary Dependencies**: none new (plug-in `uniso`, header-only `src/common/salisowalk.h`)  
**Storage**: N/A  
**Testing**: `saltests` (pure rule + walk model), GUI probe on the hidden desktop (`iso492_probe.ps1`), regression probes of 328, 400, 401  
**Target Platform**: Windows 11 x64  
**Project Type**: desktop application plug-in  
**Performance Goals**: no change (one flag set per folder met again)  
**Constraints**: plug-in ABI unchanged; no UI text; loops stay bounded (the visited set is unchanged)  
**Scale/Scope**: one site in `iso9660.cpp`, one inline rule, one saltests function, one probe

## Constitution Check

- I. Build reproducibility: no new dependency, no build change - PASS.
- II. Backward compatibility: well-formed images (one record per directory) list and unpack as before;
  only crafted images with a folder met again now keep the image after a whole unpack (fail closed,
  as UDF / Xbox) - PASS.
- III. Incremental modernization: a minimal change at one site; the rule in a shared header - PASS.
- IV. Windows commitment: unchanged - PASS.
- V. Plugin architecture: no plug-in interface change (`LAST_VERSION_OF_SALAMANDER` untouched) - PASS.
- VI. UI consistency: no new window or text - PASS.

Re-check after design: unchanged - PASS.

## Project Structure

### Documentation (this feature)

```text
specs/492-uniso-met-again-mark/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── fix-log.md
├── probe/iso492_probe.ps1
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salisowalk.h            # SalIsoMetAgainMarks (feature 492)
src/plugins/uniso/iso9660.cpp      # CISO9660::ListDirectoryRe: a folder met again marks the listing
src/saltests/saltests.cpp          # TestIsoWalk492: the rule and a listing / count walk model
```

**Structure Decision**: the existing layout; no new project or file outside the feature's probe.

## Complexity Tracking

None.

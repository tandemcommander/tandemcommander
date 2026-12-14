# Implementation Plan: UnCAB - unsafe member and next-cabinet names

**Branch**: `479-uncab-dotdot-name` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/479-uncab-dotdot-name/spec.md`

## Summary

The UnCAB plug-in joins a cabinet member's stored name to the target folder as it is; `..` components
escape the target, `:` writes an NTFS stream, device names and trailing dots create unusable files. The
fix makes every member name safe with the project's existing rule `SalArcCleanItemPath` (feature 087,
`src/common/salarcname.h`) **once, where the notify callback decodes the name** (`fdintCOPY_FILE`,
`fdintPARTIAL_FILE`), so the listing (`ListFile`), the selection matching (`DoThisFile`), the progress text
and the extraction (`UnpackFile` -> `SalPathAppend(TargetDir, name)`) all use one safe name - the item's
"at listing and again in `UnpackFile`" both receive the cleaned name, and the extraction path is the
security boundary. Buffers that hold a listed name grow to room for the cleaning's `_` prefixes.

The next-cabinet and next-disk names of every cabinet header are accepted only as plain file names (a new
header-only rule `CabNextNameAccepted` in `src/plugins/uncab/cabname.h`, `saltests` checks) at every
`fdintCABINET_INFO` and again at `fdintNEXT_CABINET`; otherwise the cabinet is refused with a new message
`IDS_UNSAFENEXTCAB` (the `.slt` refresh of module `uncab`, stop-rules §2.13).

Maintainer decisions followed: none (the item has none). The run's own choices are the spec's
*Clarifications* (whole cabinet refused; disk name checked only with a next cabinet; fixed message; `..`
dropped; both readings of a stored next name checked).

## Technical Context

**Language/Version**: C++20 (MSVC v143, `/std:c++latest`)
**Primary Dependencies**: Microsoft FDI (cabinet decompressor, vendored in the plug-in), Salamander plug-in API
**Storage**: N/A (files written by the extraction)
**Testing**: `saltests` (pure rules), GUI probe `cab479_probe.ps1` on the hidden desktop (fixture `mkcab479.py`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`uncab.spl`)
**Performance Goals**: no measurable change (one pass over each name)
**Constraints**: plug-in ABI unchanged; names UTF-8 / WTF-8 (066); never cut a name (097); header-only rules
for plug-ins (`salarcname.h` is already used by 7zip, tar, uniso)
**Scale/Scope**: one plug-in source file, one plug-in header, one string, saltests

## Constitution Check

- I Build reproducibility: no new dependency; header-only rule. PASS
- II Backward compatibility: ordinary names unchanged byte for byte (FR-003); valid sets unchanged (FR-006,
  control rows). Changed only for names that were unsafe. PASS
- III Incremental modernization: reuses 087's rule. PASS
- IV Windows commitment: PASS
- V Plug-in architecture: no interface change (`LAST_VERSION_OF_SALAMANDER` untouched). PASS
- VI UI consistency: a message box through the plug-in's existing `Error()` path, translated. PASS

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/479-uncab-dotdot-name/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/name-rules.md
├── fix-log.md
├── probe/ (mkcab479.py, cab479_probe.ps1, result_*.txt)
└── tasks.md
```

### Source Code (repository root)

```text
src/plugins/uncab/uncab.cpp        # Notify: clean member names; check next names; buffers
src/plugins/uncab/uncab.h          # U8_MAX_CAB_ITEM (room for a cleaned name)
src/plugins/uncab/cabname.h        # CabNextNameIsPlain / CabNextNameAccepted (pure, saltests)
src/plugins/uncab/uncab.rh2        # IDS_UNSAFENEXTCAB 1044 (free slot of the 1040-1055 bundle)
src/plugins/uncab/lang/lang.rc2    # its English text
src/saltests/saltests.cpp          # TestCabNames479
translations/*/uncab.slt, .origin  # the refresh of the new string
```

**Structure Decision**: existing plug-in layout; no new project.

## Complexity Tracking

None.

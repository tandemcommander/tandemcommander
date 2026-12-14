# Implementation Plan: The ISO plug-in's ISZ reader refuses a crafted header before using it

**Branch**: `484-uniso-isz-header` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/484-uniso-isz-header/spec.md`

## Summary

`CISZFile::CISZFile` (`src/plugins/uniso/isz.cpp`) takes the ISZ header's sector size, pointer width, chunk
count and chunk size unchecked: a sector size of 0 divides by zero, count x width overflows the 32-bit table
size (a read gigabytes past the table), a width of 0 reads before it, and a failed table allocation frees
the block table but keeps its pointer (use after free, double free). The fix moves the decision into a new
header-only rule `src/common/salisz.h` - `SalIszGeometryValid` (every limit of FR-001 in 64-bit arithmetic,
giving the table size, image size and last chunk size), `SalIszChunkPointer` (decodes one pointer) and
`SalIszChunkValid` (FR-003) - checked with saltests (`isz484_tests.inc`), and rewrites the constructor to
check before allocating, to refuse every failure with `IDS_ERR_ISZ_NO_HEADER`, and to leave `pBlocks` NULL on
every failure path. A hidden-desktop probe (`isz484_probe.ps1`, images by `isz484.py`) shows 5 valid images
unpacking and 11 crafted ones refused.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: the core's zlib / bzip2 services (unchanged); no new dependency
**Storage**: N/A
**Testing**: `saltests` (pure rule), hidden-desktop GUI probe (PowerShell 5.1 + Python generator)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (uniso, on by default)
**Performance Goals**: N/A (a few integer checks per open, one per chunk)
**Constraints**: no new UI string; plug-in ABI untouched; valid images open as before
**Scale/Scope**: `isz.cpp` constructor, a new header in `src/common/`, a saltests include

## Constitution Check

- I. Build reproducibility: no new dependency; a header-only rule; PASS.
- II. Backward compatibility: valid ISZ images keep opening (probe rows V-*); refused are only images the
  reader could not compute with or whose geometry contradicts its own assumption; PASS.
- III. Incremental modernization: a local fix, upstream names kept; PASS.
- IV. Windows commitment: PASS.
- V. Plugin architecture: no change of the plug-in interface; the rule is header-only so the plug-in can
  include it (CLAUDE.md: shared rules for plug-ins are header-only); PASS.
- VI. UI consistency: the existing message; no new text, no translations; PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/484-uniso-isz-header/
├── plan.md  research.md  data-model.md  quickstart.md
├── contracts/salisz.md
├── probe/   isz484_probe.ps1, isz484.py, results
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salisz.h                  new: the ISZ geometry and chunk-pointer rules
src/plugins/uniso/isz.cpp            the constructor checks before it allocates; pBlocks NULL on failure
src/saltests/isz484_tests.inc        new: checks of salisz.h
src/saltests/saltests.cpp            includes and calls the new tests
```

**Structure Decision**: the project's own layout (the model is feature 475's `saldmg.h` /
`dmg475_tests.inc` / `dmg475_probe.ps1`).

## Complexity Tracking

None.

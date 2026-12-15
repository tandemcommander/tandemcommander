# Implementation Plan: NRG CUEX index records make one track per track number

**Branch**: `502-nrg-cuex-index-records` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/502-nrg-cuex-index-records/spec.md`

## Summary

The ISO plug-in's NRG reader (`readCUEX`, `src/plugins/uniso/nrg.cpp`) pairs Nero's 8-byte CUEX index
records into 16-byte "entries" and makes a track of each, so a disc with index points gets extra tracks;
on a two-session image session 2's DAOX entry then fills one of session 1's extra tracks and session 2 is
not read (measured at 1f862e42: 3 index-point rows fail, 2 controls pass). The reader will read the
chunk whole (it is at most 79,216 bytes by feature 350's bound), decode it with a new pure rule
`SalNrgCuexDecode` in `src/common/salnrgcdtext.h` - one track per track number from its index 1 record,
the lead-in / lead-out never tracks, more than 99 tracks = damaged - and add those tracks; a chunk that
holds no track's index 1 record (the zero-filled chunks of earlier probes) keeps the old 16-byte reading.
Feature 350's / 501's bounds and incomplete marks stay. The item has no maintainer decisions to follow.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143  
**Primary Dependencies**: none new (the plug-in's `CFile`, `CISOImage`; header-only rule)  
**Storage**: N/A (reads an image file)  
**Testing**: `saltests` (pure rule), hidden-desktop probe `probe/nrg502_probe.ps1`, regression probes of
features 350, 365, 369, 501  
**Target Platform**: Windows 11 x64  
**Project Type**: desktop application plug-in (`uniso.spl`)  
**Performance Goals**: no slower than today for real images (one read of at most 79,216 bytes a chunk)  
**Constraints**: the bounds of 350 / 501 (chunk within the image, at most 2 + 99 x 100 records, image-wide
4,950 + 99 tracks), no plug-in ABI change, no UI string, header-only rule (the plug-in cannot compile a
`.cpp` from `src/common`)  
**Scale/Scope**: one function in `nrg.cpp`, one rule + doc in `salnrgcdtext.h`, saltests checks, probe

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

- I. Build reproducibility: no new dependency, vendored nothing; PASS.
- II. Backward compatibility: images without index points read as before (records give the same index 1
  sectors the pairing took; non-record chunks keep the pairing); registry / settings untouched; PASS.
- III. Incremental modernization: a local reader fix with a tested rule; PASS.
- IV. Windows commitment: N/A; PASS.
- V. Plugin architecture: no change to `spl_*.h` or the plug-in interface; PASS.
- VI. UI consistency: no UI change, no string; PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/502-nrg-cuex-index-records/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/cuex-decode.md   # the pure rule's contract
├── fix-log.md
├── probe/ (img502.py, nrg502_probe.ps1, results)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salnrgcdtext.h          # SalNrgCuexDecode + SAL_NRG_CUEX_MAX_TRACKS, header comment updated
src/plugins/uniso/nrg.cpp          # readCUEX: read whole, decode, add tracks (old layout fallback)
src/saltests/saltests.cpp          # TestNrgCuexRecords502
```

**Structure Decision**: existing layout; the rule joins the NRG chunk rules of features 331 / 350 / 365 /
369 / 501 in `salnrgcdtext.h`.

## Complexity Tracking

No violations.

# Implementation Plan: NRG ETNF chunk bounds

**Branch**: `501-nrg-etnf-bounds` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/501-nrg-etnf-bounds/spec.md`

## Summary

`readETNF` (`src/plugins/uniso/nrg.cpp`) allocates and zeroes the chunk size an NRG image claims and builds
one track per 20 bytes of it. It is rewritten in the shape `readETN2` has since feature 365: the chunk is used
only when `SalNrgChunkFits` says it lies within the image, only when it holds at most a disc's 99 entries
(new `SalNrgEtnChunkPlausible(size, v2)`; `SalNrgEtn2ChunkPlausible` keeps its meaning through it), and only
when its tracks keep the image's track table within the image-wide bound of the CUEX reader (new
`SalNrgEtnTotalPlausible(tracks, entries)`, the same 4,950 + 99 as `SalNrgCuexTotalPlausible`); entries are
read one by one into a 20-byte stack buffer with the read length checked, decoded exactly as before, and the
reader ends at the chunk's declared end. `readETN2` gets the image-wide bound too (finding on the way,
measured: E-ETN2MANY hung 180 s). Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new (WinAPI; the uniso plug-in's `CFile`)
**Storage**: N/A
**Testing**: `saltests` (pure rules of `src/common/salnrgcdtext.h`), hidden-desktop probe
`specs/501-nrg-etnf-bounds/probe/nrg501_probe.ps1` with images from `img501.py`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (UnISO)
**Performance Goals**: a damaged image opens or is refused within 5 s, peak working set within the control's + 150 MB
**Constraints**: well-formed ETNF / ETN2 images give the same tracks; plug-in ABI untouched; no UI strings
**Scale/Scope**: two readers in one file, two inline rules in one header, saltests checks, one probe

## Constitution Check

- I. Build Reproducibility: no new dependency, header-only rule (uniso cannot compile a `.cpp` of `src/common`). PASS
- II. Backward Compatibility: well-formed images unchanged (probe controls E-OK, E-ODD, E-T99). PASS
- III. Incremental Modernization: a local fix in the reader, no refactor beyond it. PASS
- IV. Windows Platform Commitment: unchanged. PASS
- V. Plugin Architecture Preservation: no plug-in interface change. PASS
- VI. UI Consistency: no UI change. PASS

Re-check after design: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/501-nrg-etnf-bounds/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── fix-log.md
├── checklists/requirements.md
├── probe/ (img501.py, nrg501_probe.ps1, result_*.txt)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salnrgcdtext.h      SalNrgEtnChunkPlausible, SalNrgEtnTotalPlausible
src/plugins/uniso/nrg.cpp      readETNF rewritten; readETN2 + image-wide bound
src/saltests/saltests.cpp      checks of the two rules
```

**Structure Decision**: the existing files of features 331 / 350 / 365 / 369; no contracts (no external
interface changes - `contracts/` is not created).

## Complexity Tracking

None.

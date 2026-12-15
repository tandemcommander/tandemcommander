# Implementation Plan: NRG audio track names made UTF-8 and safe

**Branch**: `499-nrg-audio-names` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/499-nrg-audio-names/spec.md`

## Summary

The ISO plug-in lists an NRG image's audio track as `NN <CD-Text title>` with the title's bytes as
stored (`CAudio::ListDirectory` -> `SalNrgAudioTrackNameAlloc`). The fix builds the listed name by one
pure, header-only rule in `src/common/salnrgcdtext.h`: the title made UTF-8 (kept when it is strict
UTF-8, else converted from ISO 8859-1), the name formatted whole on the heap, then made safe by
feature 087's one-name rule `SalArcCleanItemName` (feature 327) in a buffer one byte larger (room for
the device-name prefix). `CAudio::ListDirectory` calls it instead of `SalNrgAudioTrackNameAlloc`; the
panel listing's rule (329) still decides afterwards. `saltests` checks the rule with mutants; the
hidden-desktop probe `nrg499_probe` (8 / 2 before) proves the listed names.

Maintainer decisions followed: the item has none.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new; `salarcname.h` (feature 087 / 327) included by `salnrgcdtext.h`
**Storage**: N/A
**Testing**: `saltests` (new group `TestNrgAudioName499`), hidden-desktop probe
`specs/499-nrg-audio-names/probe/nrg499_probe.ps1` with images from `img499.py`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application, plug-in `uniso` (ISO / NRG reader)
**Performance Goals**: N/A (one name per audio track, at most 99)
**Constraints**: header-only (plug-ins cannot compile a shared `.cpp`); never cut a name; convert
before cleaning (326's trap); no Windows code-page API (the conversion is ISO 8859-1, independent of
the system code page)
**Scale/Scope**: one header, one call site, one test group, one probe

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

- I. Build reproducibility: no new dependency, no build change - PASS.
- II. Backward compatibility: names already safe ASCII list byte for byte as before (FR-005); no
  stored data, no registry, no plug-in ABI change - PASS.
- III. Incremental modernization: a pure rule in `src/common/` with `saltests`, the call site changes
  one line - PASS.
- IV. Windows commitment: N/A - PASS.
- V. Plugin architecture preservation: no change of `spl_*.h` or `LAST_VERSION_OF_SALAMANDER` - PASS.
- VI. UI consistency: no UI string, menu or dialog changes; no `.slt` refresh needed - PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/499-nrg-audio-names/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/listed-name.md
├── checklists/requirements.md
├── probe/ (img499.py, nrg499_probe.ps1, result_*.txt)
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salnrgcdtext.h        # + SalNrgTextIsStrictUtf8, SalNrgLabelToU8Alloc, SalNrgAudioTrackListedNameAlloc
src/plugins/uniso/audio.cpp      # CAudio::ListDirectory uses SalNrgAudioTrackListedNameAlloc
src/saltests/saltests.cpp        # TestNrgAudioName499
```

**Structure Decision**: the rule joins the NRG header of feature 331, which already holds the listed
name's builder; the call site stays in the uniso plug-in.

## Complexity Tracking

No violations.

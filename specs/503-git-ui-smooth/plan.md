# Implementation Plan: Smooth Git Client operation feedback

**Branch**: `503-git-ui-smooth` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/503-git-ui-smooth/spec.md`

## Summary

The Git Client's progress window, veil, strip, toolbar look and the stale banner become calm:
buffered painting of the progress window (statics, bar, dialog background), paced texts and one
monotonic bar per step, a 1 s minimum visible time for every element once shown (the lock itself
still ends at a clean success's end), a veil fade, the strip appearing with the window and lying
over the views of the locked tab, the toolbar's disabled look following the veil, a reserved note
line, and no stale banner while AutoRefresh is on.

Maintainer decisions followed: **the fix is tested several times, independently** - probe503 is
run at least three times on the instrumented build before the fix and three times after it, and the
independent reviewer runs it again (FR-015).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 (user32, gdi32, uxtheme, comctl32 v6), GDI+ (existing `GcRoundRect`)
**Storage**: none (no setting added)
**Testing**: `saltests` (pure rules in `src/common/salgitprogress.h`), GUI probe `specs/503-git-ui-smooth/probe/probe503.ps1` on the hidden desktop; regression probes 461 / 457 flicker
**Target Platform**: Windows 10 / 11 x64
**Project Type**: desktop plug-in (`src/plugins/gitclient`)
**Performance Goals**: paints straight to the screen while running ≤ 0.5 / s; texts ≤ 4 changes / s
**Constraints**: plug-in ABI untouched; no new UI strings; 461's lock semantics kept
**Scale/Scope**: ~5 source files of the plug-in + one pure header

## Constitution Check

- I Build reproducibility: no new dependency - PASS.
- II Backward compatibility: no setting, registry or ABI change; behaviour changes only in timing and painting - PASS.
- III Incremental modernization: local changes in the plug-in - PASS.
- IV Windows commitment: Win32 only - PASS.
- V Plugin architecture: no interface change - PASS.
- VI UI consistency: the same controls and colours; the fade follows Windows' animation setting as 463 - PASS.

## Project Structure

### Documentation (this feature)

```text
specs/503-git-ui-smooth/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/smooth-feedback.md
├── probe/probe503.ps1 (+ results)
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salgitprogress.h          pure rules: pace, hold, overall bar, fade (+ saltests)
src/common/tests/ (saltests)         TestGitSmooth503
src/plugins/gitclient/gcprogress.cpp progress window painting, pacing, linger, strip
src/plugins/gitclient/gcprogress.h   window / run state
src/plugins/gitclient/gcveil.cpp/.h  veil fade, hold, toolbar look, seams
src/plugins/gitclient/gcframe.cpp/.h layout (strip overlay), banner, activation refresh
src/plugins/gitclient/gcchrome.cpp   toolbar / commit bar look
src/plugins/gitclient/gcwidgets.cpp  animation setting shared
```

**Structure Decision**: all changes inside the Git Client plug-in and its pure header.

## Complexity Tracking

None.

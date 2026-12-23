# Implementation Plan: PictView refuses image sizes it cannot hold

**Branch**: `537-pictview-image-buffer-sizes` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

One header-only rule computes the row and the buffer size of a picture in 64 bits and refuses what a 32-bit size
cannot state. PictView's engine asks it at every place that hands a size to a decoder or takes memory; the
thumbnail limit and Image Information use the exact numbers too. Maintainer decisions followed: the item is done
whole, never split (binding); the other one is about the procedure.

## Technical Context

**Language/Version**: C++20, MSVC v143, MSBuild
**Primary Dependencies**: Windows Imaging Component, GDI; nothing new
**Testing**: `saltests`; the harness in `probe/` (the plug-in's own engine source, stand-in decoders); the pixel
harness of feature 120 as the regression check; a hidden-desktop probe of the viewer
**Target Platform**: Windows 11 x64
**Constraints**: plug-in interface, stored data and texts unchanged

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - one header added |
| II Backward compatibility | PASS - pictures that open today are decoded by the same calls with the same numbers |
| III Incremental modernization | PASS - only the size computations change |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | PASS - no new text or control |

Re-checked after the design: PASS.

## Structure

- `src/common/salimagebuf.h` - the rules (see `research.md`)
- `src/saltests/imagebuf537_tests.inc`, `saltests.cpp`, `src/vcxproj/saltests/saltests.vcxproj` - checks
- `src/plugins/pictview/wicengine.cpp` - `DecodeFrame`, `DecodeSourceToDib`, `TryReducedDecode`, `OpenFromCallbacks`
- `src/plugins/pictview/thumbs.cpp` - the megapixel limit
- `src/plugins/pictview/dialogs.cpp` - Image Information
- `src/plugins/pictview/render1.cpp`, `render2.cpp` - the ranges and the zoom of the viewer (found on the way)
- `specs/537-pictview-image-buffer-sizes/probe/` - harness, fixtures, viewer probe

## Complexity Tracking

None.

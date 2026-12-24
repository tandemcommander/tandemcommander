# Implementation Plan: Dark theme - calmer panel, smooth button corners, dark FTP wait windows

**Branch**: `550-dark-calmer-panel` | **Date**: 2026-12-24 | **Spec**: [spec.md](spec.md)

## Summary

Three parts, one commit each. **Buttons**: the band of `ThemeRemapPushRing` is 2 pixels at every scaling (the outline of Windows is 1 pixel at every scaling), and in
each corner the five pixels of the third row and column take the outline's colour when they are brighter than it. **FTP**: both wait windows are erased with the theme's
face brush, draw their text in the theme's colour and answer `WM_CTLCOLOR*` with the theme; the other light places of shipped plug-ins found by the search are
corrected the same way. **Panel**: eleven palette values, a pure rule for the colour of the other columns, icons dimmed while they are drawn, the tab's folder icon
dimmed in a copy, header / information line / sort arrow with colours of their own.

Maintainer decisions followed: the corners have the colours of the column *Wanted*; the FTP wait windows are part of the feature; the panel gets variant E of the brief;
one feature, each part a commit of its own.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI only
**Primary Dependencies**: none new
**Storage**: nothing stored (the new constants are not in `CurrentColors`)
**Testing**: `saltests` (pure rules), probes on the hidden desktop against the build before (`D:\tc550_before`) and after
**Target Platform**: Windows 11+
**Performance Goals**: painting of a full panel within 5 % of the time before
**Constraints**: Default theme and High Contrast pixel-identical; plug-in interface unchanged
**Scale/Scope**: about 10 core files, 5 plug-ins

## Constitution Check

- I Build reproducibility: no new input of the build. PASS
- II Backward compatibility: nothing stored or read differently; interface of plug-ins unchanged. PASS
- III Incremental modernization: pure rules in `src/common/` with unit tests. PASS
- IV Windows commitment: PASS
- V Plug-in architecture preservation: plug-ins use services they already have. PASS
- VI UI consistency: Dark only; function first, no window or text removed. PASS

After the design: the same.

## Project Structure

```text
src/common/themes_controls.h          corner rule of push buttons
src/common/themes_palette.h           palette values, constants of the look, dimming of one icon pixel
src/common/themes_panel.h             NEW: which colour a column of a row takes
src/themes.cpp                        band of the ring
src/iconlist.{h,cpp}, src/fileswn4.cpp, src/tabwnd.cpp     icons and columns
src/filesbx2.cpp, src/salamdr1.cpp, src/stswnd.cpp         header, sort arrow, information line
src/plugins/ftp/                      wait windows, list views after a change of colours
src/plugins/{filecomp,pictview,zip,diskmap}/               light places found by the search
src/saltests/saltests.cpp             checks
specs/550-dark-calmer-panel/probe/    measurements
```

**Structure Decision**: existing places; one new header for the rule of the columns.

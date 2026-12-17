# Implementation Plan: Dark PictView chrome and readable disabled menu items

**Branch**: `511-dark-pictview-menus` | **Date**: 2026-12-17 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/511-dark-pictview-menus/spec.md`

## Summary

In Dark, disabled items of the core's shared popup menu are drawn etched in two near-background
greys (1.46:1), PictView's chrome above the image has a light rebar line and a light sunken edge,
the area around the picture is `#ABABAB`, and the UI review found PictView's settings sheet frame,
tab strip and Histogram window light. The fix:

1. **Menus (program-wide)** - one pure rule `src/common/themes_menu.h` decides the Dark disabled
   look (flat, `COLOR_GRAYTEXT`; selected row `COLOR_INACTIVECAPTIONTEXT`); `src/menu3.cpp` draws
   disabled text, icons, check bitmaps, bitmap items and the submenu arrow by it in Dark and keeps
   the old etched code for Default. `saltests` checks the contrasts on the Dark palette.
2. **PictView chrome** - the rebar gets the Dark colour scheme / background / band colours (the
   File Comparator 427 pattern) at creation and on every theme switch; the image window and the
   Histogram's graph repaint their client / static edge in the Dark 3D colours in `WM_NCPAINT`;
   the `SCF_DEFAULT` background becomes `#202020` in Dark (`RebuildColors`), so it follows a switch.
3. **PictView windows** - the Histogram window gets a Dark title bar (`ThemeApplyToTopLevel`, also
   on a switch) and its separator pens come from the theme.
4. **Plug-in settings sheets** - the centring helper of PictView, File Comparator and FTP (and the
   two sample plug-ins) becomes a comctl subclass that removes itself, so the core's Dark frame
   subclass survives; the core's `ThemeSubclassPropSheetFrame` also paints the sheet's tab strip in
   Dark (all plug-in sheets of winliblt; Default passes through).

Maintainer decisions followed: 1 (three independent UI agents, consolidated - spec *Clarifications*,
`fix-log.md` *UI review*), 2 (the disabled look fixed at its one source, the core's shared popup
menu, measured across the main window's 8 menus and PictView's menus), 3 (`#202020` default
background; the rebar line dark), 4 (before / after captures on the hidden desktop, independent
verification agents in iterations until clean, then the run's own review).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI, comctl32 v6 (rebar, tab control, property sheets, `SetWindowSubclass`), uxtheme/DWM
**Storage**: none new (PictView's colour values keep their registry format; only the meaning of `SCF_DEFAULT` per theme)
**Testing**: `saltests` (pure rule), hidden-desktop probe `probe/pvdark511_probe.ps1` (before / after, Dark and Default), UI verification agents
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core + plug-ins)
**Performance Goals**: no measurable change (a menu item is drawn with one text pass instead of two in Dark)
**Constraints**: Default theme pixel-identical (menus, PictView window); no plug-in interface change; no new UI strings
**Scale/Scope**: `src/menu3.cpp`, `src/menu.h`, `src/themes.cpp`, `src/common/themes_menu.h`, `src/saltests/saltests.cpp`, `src/plugins/pictview/{pictview.cpp,pictview.h,histwnd.cpp,histwnd.h?,dialogs.cpp}`, `src/plugins/filecomp/dialogs4.cpp`, `src/plugins/ftp/dialogs1.cpp`, `src/plugins/demoplug/dialogs.cpp`, `src/plugins/demoview/dialogs.cpp`, `src/plugins/shared/spl_sheetcenter.h` (new, header-only)

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; headers only; `build.cmd` unchanged |
| II Backward compatibility | no ABI change (uses interface 105/106 services); stored colours unchanged; Default identical |
| III Incremental modernization | targeted Dark fixes, the legacy etched code stays for Default |
| IV Windows commitment | WinAPI only |
| V Plugin architecture | plug-ins use the existing theme services; the core change serves every plug-in through the existing menu / sheet services |
| VI UI consistency | disabled items look the same as in the plug-ins' own dark menus (`COLOR_GRAYTEXT`) |

Gate: PASS (pre- and post-design).

## Project Structure

### Documentation (this feature)

```text
specs/511-dark-pictview-menus/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/dark-look.md      # the colours and the Default passthrough promised by this feature
├── fix-log.md, closing-report.md
└── probe/                      # pvdark511_probe.ps1, menu_open_try.ps1, results, captures_before/after
```

### Source Code

```text
src/common/themes_menu.h                 # new: pure rule for the disabled menu look
src/menu.h, src/menu3.cpp                # CMenuSharedResources + DrawItem / DrawCheckBitmap / DrawCheckImage / arrow
src/themes.cpp                           # sheet tab strip Dark paint in ThemeSubclassPropSheetFrame
src/saltests/saltests.cpp                # checks of the rule on the Dark palette
src/plugins/shared/spl_sheetcenter.h     # new: header-only comctl-subclass centring of a plug-in sheet
src/plugins/pictview/pictview.cpp        # rebar colours, image-window edge, RebuildColors, histogram caption on switch
src/plugins/pictview/histwnd.cpp         # Dark title bar, theme pens, graph static edge
src/plugins/pictview/dialogs.cpp         # centring helper -> spl_sheetcenter.h
src/plugins/filecomp/dialogs4.cpp, src/plugins/ftp/dialogs1.cpp, src/plugins/demoplug/dialogs.cpp, src/plugins/demoview/dialogs.cpp
```

**Structure Decision**: existing core + plug-in layout; pure rule in `src/common/` (CLAUDE.md
*Working method*), shared plug-in code header-only in `src/plugins/shared/` (standing rule).

## Complexity Tracking

None.

# Implementation Plan: Per-monitor DPI awareness

**Branch**: `536-per-monitor-dpi` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

The program's own threads enter the per-monitor v2 mode; the process default stays system aware for plug-in
threads. Everything the program sizes by "the DPI" already goes through `GetSystemDPI()` and a handful of
globals (fonts, image lists, SVG sprites, `IconSizes`). These become per-DPI: the functions answer for the
calling thread, the shared graphics live in one set per DPI. `WM_DPICHANGED` of the main window runs the
existing rebuild (`ColorsChanged` + `SetFont` + `SetEnvFont`) for the new DPI.

Maintainer decisions followed: the item is one feature, never split.

## Technical Context

C++20, WinAPI only, MSVC v143, Windows 11+. `_WIN32_WINNT` of the core is 0x0601, so the DPI functions are
declared in one file. Tests: `saltests` (pure rules), hidden-desktop probe with a synthetic `WM_DPICHANGED`.
Constraints: plug-in ABI unchanged, registry layout unchanged, 100 % look unchanged.

## Constitution Check

| Principle | Result |
|---|---|
| II Backward compatibility | Plug-in threads keep the system mode; rectangles given to plug-ins stay system coordinates |
| III Incremental modernization | The existing rebuild path is reused |
| V Plug-in architecture | No interface change |
| VI UI consistency | "DPI-awareness model MUST be a deliberate, versioned decision applied across the whole application": decided here for all windows of the program; plug-ins' own-thread windows keep the mode they were written for |

## Structure

- `src/common/saldpiscale.h` - pure rules (icon step, scaling of lengths and font heights); `saltests` `TestDpiRules536`
- `src/saldpi.h`, `src/saldpi.cpp` - thread mode, DPI of a thread / window, metrics and fonts for a DPI, graphics set per DPI, scaling of a dialog that lays out its own controls, rectangle for plug-ins
- `src/salamdr1.cpp`, `mainwnd1.cpp`, `mainwnd3.cpp`, `consts.h`, `svg.*` - sets, main window
- `finddlg1.cpp`, `finddlg2.cpp`, `packac.cpp`, `common/sheets.cpp` - own-layout dialogs
- `viewer*.cpp` - character size per window
- `themes.cpp` - DPI of the window instead of the device context
- `fileswn5.cpp`, `zip.cpp`, DiskMap - rectangles for system-aware windows
- `architecture/11`, `architecture/13`, `src/manifest.xml` (comment)

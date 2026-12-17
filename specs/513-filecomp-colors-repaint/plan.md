# Implementation Plan: File Comparator's Colors settings page works in Dark

**Branch**: `513-filecomp-colors-repaint` | **Date**: 2026-12-17 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/513-filecomp-colors-repaint/spec.md`

## Summary

In Dark, creating File Comparator's *Colors* settings page crashes the program (measured at
`b3ce291a`, stack and crash report in `probe/`): the shared page code of the plug-ins
(`winliblt.cpp`, `CPropSheetPage::CPropSheetPageProc`, feature 036) themes the page's controls
before the page's own `WM_INITDIALOG`; the colour push button `IDB_LINENUM1` (id 111) sends
`WM_NOTIFY` to the page; `CPropPageColors::DialogProc` handles only `PSN_SETACTIVE` and otherwise
falls through into `WM_SYSCOLORCHANGE`, which calls `UpdateColors(CB_GETCURSEL = -1)` →
`ItemChanged(-1)` → `ColorItems[-1]` → access violation (`dialogs2.cpp`, the `SetWindowText` line).

The fix stays inside File Comparator (`src/plugins/filecomp/dialogs2.cpp`, `dialogs.h`):

1. `WM_NOTIFY`: `break` after the `PSN_SETACTIVE` test for every code - no fall-through into the
   colour refresh (FR-003).
2. `CPropPageColors`: `Preview1`, `Preview2` and the colour-button pointers are `NULL` from the
   constructor; `UpdateColors` / `ItemChanged` / `WM_SYSCOLORCHANGE` / `WM_QUERYNEWPALETTE` /
   `WM_PALETTECHANGED` / `PSN_SETACTIVE` do nothing for the parts that do not exist yet, and an
   item index outside `0..CD_NUMBER_OF_ITEMS-1` (no selection) skips the item part (FR-004).

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20, MSVC v143, plug-in `filecomp.spl`
**Primary Dependencies**: winliblt (the plug-ins' copy of winlib), the core's theme provider
**Storage**: N/A (no configuration change)
**Testing**: hidden-desktop probe `probe/fccolors_probe.ps1` (per page and theme: idle CPU, a
timed synchronous repaint with median of repeats, content inventory, captures; the item list
walked; Default captures compared with the before run); `saltests` unaffected (no `src/common`
change)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (plug-in)
**Performance Goals**: SC-005 - repaint medians no slower than before (max(+20 %, +5 ms))
**Constraints**: Default theme byte-identical captures; no change in the shared winliblt order
**Scale/Scope**: one page class in one plug-in

## Constitution Check

- I Build reproducibility: no build change - PASS.
- II Backward compatibility: no stored data, no ABI change, Default unchanged - PASS.
- III Incremental modernization: a local fix of an upstream fall-through - PASS.
- IV Windows commitment: WinAPI only - PASS.
- V Plugin architecture preservation: the plug-in interface and winliblt untouched - PASS.
- VI UI consistency: no UI text or dialog change (no `.slt` refresh needed) - PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/513-filecomp-colors-repaint/
├── spec.md, plan.md, research.md, quickstart.md, tasks.md, fix-log.md
├── checklists/requirements.md
└── probe/   fccolors_probe.ps1, result_*.txt, stack_before_DARK1.txt, crash report excerpt, captures_*/
```

### Source Code (repository root)

```text
src/plugins/filecomp/dialogs.h     # CPropPageColors members
src/plugins/filecomp/dialogs2.cpp  # constructor, ItemChanged, UpdateColors, DialogProc
```

**Structure Decision**: plug-in local change; no data model, no contracts (no interface changes).

## Complexity Tracking

None.

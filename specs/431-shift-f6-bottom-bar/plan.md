# Implementation Plan: Bottom toolbar - Rename in Place (Shift+F6) in the Shift layer

**Branch**: `431-shift-f6-bottom-bar` | **Date**: 2026-11-29 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/431-shift-f6-bottom-bar/spec.md`

## Summary

The bottom toolbar's Shift layer gets Rename in Place at F6: a new bottom-bar-only button entry
`TBBE_QUICK_RENAME_INPLACE` (99, appended to `ToolBarButtons[]`; `TBBE_TERMINATOR` becomes 100) with
command `CM_QUICKRENAMEINPLACE`, enabler `EnablerQuickRename`, tooltip `IDS_MENU_FILES_RENAMEINPLACE`
(its key part is stripped by the bottom bar's tooltip code) and `ImageIndex 0xFFFF` (like
`TBBE_MENU` / `TBBE_EXIT`: never on a top toolbar, no Fluent 2 name needed; the bar draws the F6 key
cap). `BottomTBData[btbsShift][F6]` points to it, and the sixth field of `IDS_BTBTEXTS_S` gets the
label `RenInPlace`; the eight enabled languages get hand-written labels pinned in
`translations/ui-overrides.json` (whole row of `IDS_BTBTEXTS_S`, the other fields kept as they are).

On the way (severity 3): `CBottomToolBar::InitDataResRow` shortens an over-long label at a whole
UTF-8 character through a new header-only rule `src/common/salbottombar.h`
(`SalBottomBarLabelLen`) with `saltests` checks.

Maintainer decisions followed: none recorded for the item. Autonomous choices: spec *Clarifications*.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI
**Primary Dependencies**: none new; `salu8letter.h` (`SalU8IsUnitBoundary`, feature 254)
**Storage**: none (no configuration change; saved toolbar layouts unaffected)
**Testing**: `saltests` (new rule), hidden-desktop probe `probe/btb431_probe.ps1`, `check_iconset.py`, `check_encoding.py --strict`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core module `salamand`)
**Performance Goals**: n/a (twelve labels parsed once at start)
**Constraints**: `ToolBarButtons[]` is append-only (numbers stored in saved toolbar layouts); label <= 15 bytes (`BOTTOMTB_TEXT_MAX`); UTF-8 labels cut only at whole characters
**Scale/Scope**: 3 source files, 1 new header, 1 string, 8 language pins

## Constitution Check

- I. Build reproducibility: no new dependency; header-only rule. PASS
- II. Backward compatibility: `TBBE_*` numbers only appended; old layouts load unchanged; an older
  version reading a layout never sees 99 (the button cannot be placed on a top toolbar). PASS
- III. Incremental modernization: a small local change, a pure rule with tests. PASS
- IV. Windows commitment: WinAPI only. PASS
- V. Plugin architecture: no plug-in interface touched. PASS
- VI. UI consistency: the label follows the other Shift labels' abbreviation style; the tooltip is
  the menu's own text; translations formal and term-consistent (pins). PASS

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/431-shift-f6-bottom-bar/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── fix-log.md, closing-report.md
└── probe/ (btb431_probe.ps1, result_*.txt, captures/)
```

### Source Code (repository root)

```text
src/toolbar4.cpp            # TBBE_QUICK_RENAME_INPLACE, ToolBarButtons[] row, BottomTBData Shift F6, InitDataResRow cut
src/common/salbottombar.h   # new: SalBottomBarLabelLen (whole-character cut)
src/lang/texts.rc2          # IDS_BTBTEXTS_S sixth field "RenInPlace"
src/saltests/saltests.cpp   # TestBottomBarLabel431
translations/<lang>/salamand.slt/.origin, translations/ui-overrides.json  # labels of 8 languages
help/src/hh/salamand/advwork_rename.htm  # Rename in Place table: a "Toolbar:" row (Shift + F6 on the bottom toolbar)
```

**Structure Decision**: core module only; no plug-in, no installer. The help page of the command
(`advwork_rename.htm`, *Remarks* table of Rename in Place) gets the *Toolbar:* row the other
commands' tables have.

## Complexity Tracking

No violations.

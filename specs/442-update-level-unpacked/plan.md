# Implementation Plan: The update level is not offered in a copy that can only notify

**Branch**: `442-update-level-unpacked` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/442-update-level-unpacked/spec.md`

## Summary

Configuration > General enables the list *When a new version is found* on the start-up check box
alone; a copy that the installer did not install can only notify, so the two higher levels do
nothing there. The notification window (421) already enables its copy of the list only for an
installed copy with the check on. This feature puts that rule into one pure function
`SalUpdLevelChoiceEnabled(checkOn, eligible)` in `src/common/salupdinstall.h` (saltests: all four
combinations), and makes both `CCfgPageGeneral::EnableControls` (`src/dialogs4.cpp`) and
`CUpdateNoticeDialog::RefreshLevel` (`src/upddlg.cpp`) use it. The page asks
`UpdInstall_IsEligible(NULL)` (cached after the first call, no cost). Nothing else changes: no
text, no layout, no stored data; the portable edition keeps hiding the list (428); the page still
writes a level only when the user changed it, which a disabled list cannot.

Maintainer decisions followed: none (the item has no `## Decisions`). Own choices (spec
*Clarifications*): disable, no new text; the disabled list shows the stored level.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI only
**Storage**: unchanged (`HKCU\Software\Tandem Commander\Settings\Update Check`, `Update Level`, `Check At Startup`) - read and written as before
**Testing**: `saltests` (pure rule), hidden-desktop probe `specs/442-update-level-unpacked/probe/level442_probe.ps1` (rows U1-U4 unpacked copy, I1-I3 installed via the Debug seam `TC_UPDATE_PROBE_UNINSTALL`)
**Target Platform**: Windows 11+, x64
**Project Type**: desktop application (core `salamand`)
**Performance Goals**: none (one cached boolean)
**Constraints**: no UI string or dialog change (no `.slt` refresh needed); portable build (`TC_PORTABLE`) unchanged
**Scale/Scope**: 3 source files, ~20 lines

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | no build change - PASS |
| II. Backward compatibility | no stored data or format change; the stored level is kept, never rewritten by a disabled list - PASS |
| III. Incremental modernization | small, local change; rule in a header with tests - PASS |
| IV. Windows commitment | WinAPI `EnableWindow` - PASS |
| V. Plugin architecture | no plug-in interface touched - PASS |
| VI. UI consistency | the page now matches the notification window (same rule, same disabled look) - PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/442-update-level-unpacked/
├── spec.md
├── plan.md
├── research.md
├── quickstart.md
├── fix-log.md
├── checklists/requirements.md
├── probe/level442_probe.ps1 (+ results)
└── tasks.md
```

No `data-model.md` (no data changes) and no `contracts/` (no interface outside the core changes;
the rule is internal).

### Source Code (repository root)

```text
src/common/salupdinstall.h   # + SalUpdLevelChoiceEnabled(checkOn, eligible)
src/saltests/saltests.cpp    # + checks of the four combinations
src/dialogs4.cpp             # CCfgPageGeneral::EnableControls uses the rule with UpdInstall_IsEligible
src/upddlg.cpp               # CUpdateNoticeDialog::RefreshLevel uses the same rule
```

**Structure Decision**: the existing core layout; the pure rule joins the update rules of 420.

## Complexity Tracking

None.

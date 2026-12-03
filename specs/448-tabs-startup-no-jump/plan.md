# Implementation Plan: Panel tabs are in place from the first frame at start-up

**Branch**: `448-tabs-startup-no-jump` | **Date**: 2026-12-03 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/448-tabs-startup-no-jump/spec.md`

## Summary

With panel tabs on, the main window is shown and both panels are painted before the tab strips are
created; creating them moves everything in the panels down by the strip's height (measured: directory
line 0 -> 30, file list 23 -> 52 after the window was shown; research R1). The fix creates the strip
windows in `CMainWindow::LoadConfig` just before the window is first shown (the saved tabs are loaded
by then), seeds an empty active-tab location from the panel's saved start-up path so the first frame
has a title, and keeps the existing capture of the active tab at the end of `LoadConfig`, which then
only repaints the strip (research R2).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 only (WinAPI); no new dependency
**Storage**: none changed (registry layout of 078 unchanged)
**Testing**: `saltests` (pure rule in `src/common/saltabs.*`); GUI probe `probe/startup448_probe.ps1` on the hidden desktop (WinEvent order); encoding guard
**Target Platform**: Windows 11+, x64
**Project Type**: desktop application (two-panel file manager)
**Performance Goals**: start-up not measurably slower (the same work, done earlier)
**Constraints**: no change to the configuration, plug-in ABI, UI strings, `PRIVACY.md`; never cut a path
**Scale/Scope**: two call sites in `mainwnd2.cpp`, one small method in `paneltabs.cpp`, one pure function

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Assessment |
|---|---|
| I. Build Reproducibility | No build or dependency change. PASS |
| II. Backward Compatibility | Same configuration read and written; tabs, active tab and closed-tab history unchanged; tabs-off and first-start paths unchanged. The only visible difference is the missing jump. PASS |
| III. Incremental Modernization | Small change at the one cause; pure rule extracted with tests. PASS |
| IV. Windows Platform Commitment | Win32 only. PASS |
| V. Plugin Architecture Preservation | No plug-in or ABI change (`LAST_VERSION_OF_SALAMANDER` stays 110). PASS |
| VI. UI Consistency | The window looks as before once started; Light/Dark, both tab styles and icon sets follow the existing paint code. PASS |
| Release documentation | User-visible fix: changelog entry. The tree has no `## [Unreleased]` section, so the entry text goes into `closing-report.md` for the maintainer (implement skill §8.5). `PRIVACY.md`: nothing stored, sent or installed changes - no edit. PASS |
| CLAUDE.md rules | Paths UTF-8 and never cut (seed only when the whole path fits); no literal registry key; no new strings (no `.slt` refresh); GUI checks on the hidden desktop with registry backup/restore. PASS |

Post-design re-check: unchanged - PASS.

## Project Structure

### Documentation (this feature)

```text
specs/448-tabs-startup-no-jump/
├── spec.md
├── plan.md            # this file
├── research.md        # R1 measurement and cause, R2 decision, R3 touch points, R4 checks
├── data-model.md      # no stored data changes; the start-up state sequence
├── quickstart.md      # how to run the checks
├── checklists/requirements.md
├── probe/             # startup448_probe.ps1 and its results
├── fix-log.md         # running log (implementation)
└── tasks.md           # /speckit-tasks
```

No `contracts/`: the change has no external interface (no plug-in API, file format, command line or
registry change).

### Source Code (repository root)

```text
src/
├── mainwnd2.cpp           # CMainWindow::LoadConfig: create the strips before SetWindowPlacement
├── paneltabs.cpp          # CFilesWindow::CreateTabStripBeforeShow (seed + ToggleTabStrip)
├── fileswnd.h             # its declaration
├── common/saltabs.h/.cpp  # SalTabTakeStartLocation (pure: the start-up path, never cut)
└── saltests/saltests.cpp  # checks of SalTabTakeStartLocation
```

**Structure Decision**: existing files of feature 078; no new source file.

## Complexity Tracking

None.

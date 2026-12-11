# Implementation Plan: Git Client — a dragged tab follows the mouse, the neighbours slide, the tabs glide into place

**Branch**: `463-git-tab-drag-live` | **Date**: 2026-12-11 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/463-git-tab-drag-live/spec.md`

## Summary

The Git Client's tab strip (`CGcTabs`, `src/plugins/gitclient/gcwidgets.*`) gets the live drag of
the main window's panel tab strip (`CTabWindow`, `src/tabwnd.cpp`, features 404 / 413): the
dragged tab is drawn at the pointer (minus the grab offset, clamped to the run of repository
tabs) on top of the others; every other tab is drawn at its layout place plus an offset that
eases to zero over 150 ms (`1 - (1 - t)^3`, a 16 ms timer); a layout change caused by the drag
(the landing slot moved, the drop reordered the tabs, a cancel restored the order) starts such a
glide from where each tab is drawn ("first, last, invert, play" keyed by a stable item id); a press
ends a glide; animation effects off -> no glide. The landing slot becomes the panel strip's rule
generalised to unequal widths (`SalGitDragSlotAt`, header-only in `src/common/salgitpage.h`,
replacing 462's `SalGitDragSlot`); the ease is `SalGitEaseOut` (header-only, checked equal to the
core's `SalTabEaseOut` by saltests). Two probe seams: `GC_TABS_DRAWNRECT` and the Debug-only
environment variable `TC463_GIT_NOANIM`.

The item has no maintainer decisions; nothing to follow or set aside.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 (GDI, timers, capture) - no new dependency
**Storage**: N/A (the saved tab order is 462's, unchanged)
**Testing**: `saltests` (pure rules), hidden-desktop probe `probe463.ps1` (+ 462's `probe462.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (Git Client, `gitclient.spl`)
**Performance Goals**: a frame every 16 ms while tabs move; painting is the existing double
buffer (`CGcBuffer`)
**Constraints**: no new UI strings; plug-in ABI untouched; plug-in code cannot compile a `.cpp`
from `src/common` (header-only rules)
**Scale/Scope**: one widget (`CGcTabs`), one item struct field, one frame line, one header

## Constitution Check

- I Build reproducibility: no new dependency, no tool change - PASS.
- II Backward compatibility (baseline 0.1.0): no stored data, no ABI, no command changes; the
  order logic of 462 unchanged - PASS.
- III Incremental modernization: a widget change in place, rules in a header with tests - PASS.
- IV Windows commitment: Win32 only - PASS.
- V Plug-in architecture preservation: the plug-in interface (`spl_*.h`) untouched - PASS.
- VI UI consistency: the Git Client's drag becomes the same as the panel strip's - PASS (the aim).

Post-design: unchanged - PASS.

## Project Structure

### Documentation (this feature)

```text
specs/463-git-tab-drag-live/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/tab-drag.md
├── checklists/requirements.md
├── probe/probe463.ps1, result_*.txt
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salgitpage.h               # SalGitDragSlotAt, SalGitDragLeftMax, SalGitEaseOut, SalGitGlideOffset (replaces SalGitDragSlot)
src/plugins/gitclient/gcwidgets.h     # CGcTabItem::Id; CGcTabs drag / glide state; GC_TABS_DRAWNRECT
src/plugins/gitclient/gcwidgets.cpp   # CGcTabs: Relayout (glide capture), drag, timer, Paint order
src/plugins/gitclient/gcframe.cpp     # UpdateTabs: the item's Id
src/saltests/git463_tests.inc         # new tests; saltests.cpp includes it
src/saltests/git452_tests.inc         # 462's SalGitDragSlot test replaced by the new rule's
```

**Structure Decision**: the existing plug-in and test layout; no new project.

## Complexity Tracking

None.

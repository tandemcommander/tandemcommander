# Implementation Plan: The internal viewer closes safely while one of its own boxes, dialogs or menus is open

**Branch**: `515-viewer-close-in-box` | **Date**: 2026-12-20 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/515-viewer-close-in-box/spec.md`

## Summary

The internal viewer (`CViewerWindow`, one window per thread) is destroyed when a `WM_CLOSE` reaches
it, also when the message is dispatched by a modal loop its own code opened (the long-line
question in `FindPreviousEOL` while `OpenFile` runs; any box, dialog, menu or drag). WinLib deletes
the `ooAllocated` object at `WM_DESTROY` and the code that opened the loop runs on in freed memory:
the measured heap corruption of the item (0.6.1, Windows Sandbox) and an access violation in the
Debug build (local probe, 4 of 4 rows).

Fix (the rule of 143, applied to the core viewer): the viewer's thread counts how deep the
viewer's own code is on its stack - every entry of `CViewerWindow::WindowProc`, and the thread
body's direct `OpenFile` call. The counter lives in thread-local storage, not in the object, so a
legitimate destroy inside a handler (Exit -> `DestroyWindow`) never touches freed memory. A close
request (`WM_CLOSE`, the viewer's Exit command) at depth 1 (its own call only) closes at once, as
before; deeper, it is **pending**: the menu is ended (`EndMenu`), the viewer's own dialogs on the
thread (owned by the viewer window, directly or through another dialog) get their most
conservative button (Cancel, else No, else Abort; a box with only OK is left for the person, except at the program's exit - review 3), a dialog opened later while the close
is pending gets it from a 100 ms timer the loops dispatch; the thread's main loop carries the pending close
out (`SendMessage(WM_CLOSE)` at depth 0) as soon as it is back at the top. Pure rule in
`src/common/salloopclose.h` (extension of 143's header), `saltests` checks. (A long name dropped
onto the viewer is cut at `MAX_PATH` - left to the open item
`drop-onto-user-menu-bar-command-line-or-viewer-long-names`, review 1.)

Maintainer decisions followed: the item is one feature, never split (binding); the procedure
decision (ten attempts / ten review rounds) is not a design decision - recorded as *not followed
(procedure)* in the spec, applied anyway through the maintainer's batch instructions.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 API, the project's WinLib (`src/common/winlib.*`)
**Storage**: N/A (the viewer's settings are saved at `WM_DESTROY` as today)
**Testing**: `saltests` (pure rule), hidden-desktop probe `probe/hcf3_probe.ps1`, Windows Sandbox
run with full page heap and both `LongPathsEnabled` values (`probe/sbx_run.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core)
**Performance Goals**: no measurable cost (one TLS increment per window message)
**Constraints**: plug-in ABI unchanged; no UI string changes; behaviour without an open loop unchanged
**Scale/Scope**: `src/viewer.h`, `src/viewer2.cpp`, `src/viewer3.cpp`, `src/common/salloopclose.h`,
`src/saltests/saltests.cpp`

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | no new dependency, no build change - PASS |
| II. Backward compatibility | no stored data, no plug-in interface, no setting changes; a close with no loop open behaves as before - PASS |
| III. Incremental modernization | a header-only rule reused from 143, a small change in the viewer - PASS |
| IV. Windows commitment | Win32 only - PASS |
| V. Plugin architecture | plug-ins untouched - PASS |
| VI. UI consistency | no new UI; a cancelled box answers as Esc / Cancel would - PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/515-viewer-close-in-box/
├── plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/viewer-close-in-loop.md
├── probe/ (hcf3_probe.ps1, sbx_run.ps1, results, Sandbox reports)
├── fix-log.md, closing-report.md
```

### Source Code (repository root)

```text
src/common/salloopclose.h     # + nested-close rule and the cancel-button choice (515)
src/saltests/saltests.cpp     # + TestNestedClose515
src/viewer.h                  # CViewerWindow: close helpers
src/viewer2.cpp               # thread body: depth around OpenFile, pending close in the main loop
src/viewer3.cpp               # WindowProc: depth scope, WM_CLOSE / CM_EXIT / the pending-close timer
```

**Structure Decision**: core only, the existing files of the viewer and the 143 header.

## Complexity Tracking

None.

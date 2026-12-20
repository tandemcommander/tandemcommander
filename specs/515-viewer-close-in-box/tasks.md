# Tasks: The internal viewer closes safely while one of its own boxes, dialogs or menus is open

**Input**: Design documents from `specs/515-viewer-close-in-box/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/viewer-close-in-loop.md, quickstart.md

Tests: the spec asks for them (FR-006 saltests, FR-007 probe with a negative control).

## Phase 1: Setup

- [X] T001 Copy the probe and the Sandbox scripts from the run's scratch folder into `specs/515-viewer-close-in-box/probe/` (`hcf3_probe.ps1`, `sbx_run.ps1`, `run.wsb` template, `run_sandbox.ps1` that fills the map folders), the before-fix results (`result_neg_debug.txt`, Sandbox `sbx-A/B/C` summaries, the bug-report excerpts) under `specs/515-viewer-close-in-box/probe/before/`
- [X] T002 Start `specs/515-viewer-close-in-box/fix-log.md` with every measurement of step 3 (local Code Viewer rows, Sandbox phases A/B/C, local negative control, the clipboard incident of the clipboard rows)

## Phase 2: Foundational (the pure rule)

- [X] T003 Add to `src/common/salloopclose.h` the nested-close state `CSalNestedCloseState` with `SalNestedEnter`, `SalNestedLeave`, `SalNestedCloseRequest`, `SalNestedTakePending` and the button choice `SalLoopCancelCommand` (contract points 1-3)
- [X] T004 Add `TestNestedClose515` to `src/saltests/saltests.cpp` (depth 0/1 closes now, depth 2+ defers, pending taken once only at depth 0, leave never below 0, button order Cancel > No > Abort > none; OK only at the program's exit - reviews 2 and 3) and call it from the test list

## Phase 3: User Story 1 + 2 - closing while the viewer's question is open (P1)

Goal: a `WM_CLOSE` (program exit or the window itself) or Exit while one of the viewer's loops is
open never destroys the window inside the loop. Independent test: probe rows Q1000, Q32000, X1000,
X32000 PASS (before: access violation).

- [X] T005 [US1] In `src/viewer3.cpp` `CViewerWindow::WindowProc`: a thread-local depth scope at entry (contract point 4); `WM_CLOSE` -> `SalNestedCloseRequest`; deferred -> `EndMenu` + cancel the viewer's own dialogs (helper in `src/viewer3.cpp`, declared in `src/viewer.h`), return 0
- [X] T006 [US1] In `src/viewer3.cpp`: both `CM_EXIT` -> `DestroyWindow` sites go through the same close decision
- [X] T007 [US1] In `src/viewer3.cpp`: while a close is pending a 100 ms timer ends a box or menu opened later (`WM_ENTERIDLE` dropped after review 1)
- [X] T008 [US1] In `src/viewer2.cpp` `ThreadViewerMessageLoopBody`: a depth scope around the direct `OpenFile`; after it and after every dispatched message, a pending close at depth 0 -> `SendMessage(WM_CLOSE)` once
- [X] T009 [US1] Build (`.\build.cmd`), saltests, then the probe rows Q1000, Q32000, X1000, X32000, I32000 on the hidden desktop -> `specs/515-viewer-close-in-box/probe/after/`

## Phase 4: User Story 3 - long paths keep working (P2)

Goal: F3 and Copy Full Name at 1,000 / 10,000 / 32,000 characters with both `LongPathsEnabled`
values. Independent test: probe rows L*, Sandbox phases A-C.

- [X] T010 [US3] Probe rows L1000, L10000, L32000, L32000s on the hidden desktop (clipboard rows NOT DRIVEN locally) -> `specs/515-viewer-close-in-box/probe/after/`
- [X] T011 [US3] Windows Sandbox run of the fixed build: full page heap, `LongPathsEnabled` 1 and 0, clipboard rows and the Q / X rows (SC-001) included -> `specs/515-viewer-close-in-box/probe/after/sandbox/`

## Phase 5: Finding on the way (FR-009, withdrawn after review 1)

- [X] T012 (done, then reverted after review 1: the open item `drop-onto-user-menu-bar-command-line-or-viewer-long-names` owns this site) In `src/viewer3.cpp` `WM_DROPFILES`: read the dropped name whole (`DragQueryFileW` length first, heap buffer, `SalWToU8` into a `SAL_MAX_PATH_UTF8` buffer), refuse a name that does not fit, drop the code-page fallback

## Phase 6: Polish

- [X] T013 `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`; clang-format style of the changed lines
- [X] T014 Record after-fix results, the negative control and the remaining limits in `specs/515-viewer-close-in-box/fix-log.md`

## Dependencies

T001-T002 -> T003-T004 -> T005-T008 -> T009 -> T010-T011; T012 after T005 (same file), before T009's build.

## Parallel

T001/T002 and T003/T004 touch different files; T010 and T011 can run side by side (hidden desktop / Sandbox).

## Strategy

MVP = Phase 3 (the crash). Then the long-path rows and the Sandbox confirmation.

# Tasks: Git Client â€” live, animated tab drag (463)

**Input**: `specs/463-git-tab-drag-live/` (spec, plan, research, data-model, contracts/tab-drag.md, quickstart)
**Tests**: requested by the run's rules (saltests for the pure rules, the hidden-desktop probe).

## Phase 1: Setup

- [X] T001 Start `specs/463-git-tab-drag-live/fix-log.md` with the measurement before (probe463 11 FAIL, `probe/result_before.txt`)

## Phase 2: Foundational (pure rules and the item id)

- [X] T002 Add `SalGitDragSlotAt`, `SalGitDragLeftMax`, `SalGitEaseOut`, `SalGitGlideOffset` to `src/common/salgitpage.h` and remove `SalGitDragSlot` (462) per `contracts/tab-drag.md`
- [X] T003 [P] Add `src/saltests/git463_tests.inc` (slot rule = `SalTabDragSlot` for equal widths over every left; both ends reachable, monotonic in the left, `from` at its own left, for random widths and maxSlot; `SalGitDragLeftMax`; `SalGitEaseOut` = `SalTabEaseOut` 0..200 ms; `SalGitGlideOffset` ends) and include it from `src/saltests/saltests.cpp`; replace `TestGitDragSlot462` in `src/saltests/git452_tests.inc`
- [X] T004 Add `CGcTabItem::Id` in `src/plugins/gitclient/gcwidgets.h` and set it in `CGcFrame::UpdateTabs` (`src/plugins/gitclient/gcframe.cpp`): the tab's `Id`, the page `-1`

## Phase 3: User Story 1 â€” the dragged tab follows the mouse (P1)

**Independent test**: probe rows FOLLOW-PIXELS, FOLLOW-SEAM, ON-TOP, CLAMP-LEFT, CLAMP-RIGHT.

- [X] T005 [US1] `CGcTabs` (`src/plugins/gitclient/gcwidgets.h/.cpp`): `GrabDx`, `DragLeft`; at the drag start `DragLeft` = the item's left, tooltips off (`TTM_ACTIVATE`), the timer on; `DragUpdate` computes `DragLeft` clamped by `SalGitDragLeftMax` and the slot by `SalGitDragSlotAt` over the widths in the items' order
- [X] T006 [US1] `CGcTabs::Paint`: draw every other item at its drawn rect, the dragged item last at `DragLeft`, filled opaque (strip fill, then active / hover back); separators hidden while a drag or a glide is on
- [X] T007 [US1] `GC_TABS_DRAWNRECT` (`WM_USER + 2`) seam in `CGcTabs::WndProc`

## Phase 4: User Story 2 â€” the neighbours slide (P1)

**Independent test**: probe rows SLIDE, ANIM-OFF-SLIDE.

- [X] T008 [US2] Glides keyed by `Id` in `CGcTabs`: `Relayout` takes the drawn lefts before laying out (while a drag or glide is on, or armed) and starts `SalGitGlideOffset` glides from them; an id-set change ends drag and glides; `WM_TIMER` advances them (16 ms), repaints, stops the timer when idle; animation effects off (`SPI_GETCLIENTAREAANIMATION`, Debug `TC463_GIT_NOANIM`) start none

## Phase 5: User Story 3 â€” glide on release / cancel (P2)

**Independent test**: probe rows DROP-GLIDE, DROP-ORDER, CANCEL-GLIDE, CANCEL-ORDER, PRESS-STOPS-GLIDE, ACTIVE-DRAG, ANIM-OFF-DROP.

- [X] T009 [US3] `DragEnd(drop)` arms the glide, the dragged item glides from `DragLeft`; the move is sent as in 462; cancel (`CancelDrag`, the timer's Esc, `WM_CANCELMODE`, `WM_CAPTURECHANGED`) glides back; a press ends every glide at once; `WM_DESTROY` kills the timer

## Phase 6: Polish

- [X] T010 Build (`build.cmd`), `saltests`, encoding guard (`tools/check_encoding.py --strict`)
- [X] T011 Run `probe463.ps1` after (hidden desktop) -> `probe/result_after.txt`; all PASS but MOUSE-REAL
- [X] T012 Run `specs/462-git-tab-order-drag/probe/probe462.ps1` (regression) -> `probe/result_462_after.txt`
- [X] T013 Record measurements, decisions and NOT DRIVEN rows in `fix-log.md`; release-checklist line for the real mouse

## Dependencies

T001 -> T002 -> T003, T004 -> T005 -> T006, T007 -> T008 -> T009 -> T010 -> T011, T012 -> T013.
US2 and US3 build on US1's drag state; one widget, so the stories are done in order.

## Parallel examples

T003 (tests) alongside T004 (frame id): different files.

## Implementation strategy

MVP = US1 + US2 (the reported "nothing happens while dragging"); US3 completes the motion. All in
this feature.

# Tasks: Code Viewer search - reuse the Find window text and the last term, select it

**Input**: `specs/432-viewer-find-state/` (spec, plan, research, data-model, contracts/plugin-api-110.md)
**Tests**: requested by the item (`saltests` checks of the new methods' rules, a hidden-desktop probe).

## Phase 1: Setup

- [X] T001 Start `specs/432-viewer-find-state/fix-log.md` with the measurement at e78aaeb9 (by reading)
- [X] T002 Write the probe `specs/432-viewer-find-state/probe/cvfind432_probe.ps1` (rows SELECT, BSELECT, FROMFIND, PANEL, TOBUILTIN, FROMBUILTIN, LONG, LONGCV, RESTART; registry backed up / restored)
- [X] T003 Run the probe on the unchanged build → `specs/432-viewer-find-state/probe/result_before.txt`; record point 3 (Code Viewer and built-in viewer selection) in `fix-log.md`

## Phase 2: Foundational (the interface and the guarded core state)

- [X] T004 [P] Pure rules header-only in `src/common/salviewerfind.h` (flags pack / unpack, read fit, write conversion UTF-16 → UTF-8 refusing NULL / empty / too long, read conversion UTF-8 → UTF-16 refusing a too small buffer, take-for-view rule, apply-write rule)
- [X] T005 [P] `TestViewerFind432` in `src/saltests/saltests.cpp` (200 bytes accepted, 201 refused, 67 CJK refused, lone surrogate round trip, small buffer refused with text[0] = 0, flags, Hex / Regular not taken, write keeps Forward and clears Hex / Regular) and its call in `main`
- [X] T006 Append `SALVIEWERFIND_*` and `GetViewerFindStateW` / `SetViewerFindStateW` to `src/plugins/shared/spl_gen.h`; 110 entry and `LAST_VERSION_OF_SALAMANDER 110` in `src/plugins/shared/spl_vers.h`
- [X] T007 The guard `ViewerFindStateCS` and the helpers `ViewerFindStateGet` / `ViewerFindStateStore` in `src/viewer.h` / `src/viewer.cpp`; `HistoryComboBox` trailing parameter `CCriticalSection* historyCS` held only around the history update and the list fill; `ClearViewerHistory` data loop under the guard
- [X] T008 Every core access of `GlobalFindDialog` under the guard: `src/finddlg1.cpp` (`UpdateInternalViewerData`, work on a copy, history under the guard), `src/viewer2.cpp` (`OpenViewer`), `src/viewer3.cpp` (`WM_DESTROY`), `src/viewer.cpp` (`CFindSetDialog::Transfer` history), `src/mainwnd2.cpp` (save / load of the state and of `ViewerHistory`), `src/cfgimport.cpp` (the settings import's `ViewerHistory` write)
- [X] T009 `CSalamanderGeneral::GetViewerFindStateW` / `SetViewerFindStateW` in `src/plugins.h` / `src/zip.cpp` (static_assert of the flag values)

## Phase 3: User Story 1 - the Find window's text in the Code Viewer (P1)

- [X] T010 [US1] `src/plugins/codeview/viewer.cpp` `ViewFile`: read the state (main thread), pass the taken term and flags through `CViewerThread` to `CViewerWindow` (`src/plugins/codeview/viewer.h`)

## Phase 4: User Story 2 - the last term carries over (P1)

- [X] T011 [US2] `src/plugins/codeview/viewer.cpp` / `viewer.h`: `FindText` as `std::wstring`; the dialog reads the whole text; `DoFind` writes the term and Case / Whole words with `SetViewerFindStateW` after posting a search

## Phase 5: User Story 3 - the pre-filled term selected (P2)

- [X] T012 [US3] `src/plugins/codeview/viewer.cpp` `FindDlgProc`: focus the edit, `EM_SETSEL(0, -1)`, return FALSE; the built-in viewer's dialog only if T003 shows it unselected (`src/viewer.cpp`)

## Phase 6: Polish

- [X] T013 [P] `architecture/06-plugin-architecture.md`: the two methods (interface 110); `CLAUDE.md` *Product identity* interface line (110 in the tree, 432)
- [X] T014 [P] Manual: the Code Viewer's / viewer's Find page in `help/` if it describes the find term (look it up)
- [X] T015 Encoding guard, `build.cmd` (and `full` if any resource changed), `saltests`, probe `result_after.txt`; negative control; `fix-log.md` before / after
- [X] T016 `CHANGELOG.md` entry under `## [Unreleased]`

## Dependencies

T001-T003 before any code change. T004-T009 before US1-US3. T010 and T011 touch the same file (sequential). T012 independent of T010/T011 in logic, same file. T015 after all.

## Parallel examples

T004 with T006; T013 with T014.

## Implementation strategy

MVP = Phase 2 + US1; US2 and US3 complete the item; all three ship together in this feature.

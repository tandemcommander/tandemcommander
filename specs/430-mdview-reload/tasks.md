# Tasks: Markdown Viewer - reload the file (F5, automatic refresh), keep the scroll position

**Input**: `specs/430-mdview-reload/` (plan.md, spec.md, research.md, data-model.md, contracts/, quickstart.md)

Tests: requested by the item (*Expected*: a hidden-desktop probe) and by the project rules (pure
rules with `saltests` checks).

## Phase 1: Setup

- [X] T001 Start `specs/430-mdview-reload/fix-log.md` with the measurement of step 3 (fa700a08, the sites read) and the decisions followed

## Phase 2: Foundational (blocks every story)

- [X] T002 Add `ExecuteScript` and `Callbacks::OnNavigationCompleted(latest, success)` with the last own-document navigation id to `src/common/webhost/webhost.h` and `src/common/webhost/webhost.cpp` per `contracts/webhost-script.md` (alive guard on the completion)
- [X] T003 Feasibility: a Debug seam in `src/plugins/mdview/viewer.cpp` (`TC_MDVIEW_PROBE_SCROLL_LOG`) plus a probe `specs/430-mdview-reload/probe/feas430_probe.ps1` that shows a host script reads and sets `scrollY` on the locked-down page; record in fix-log before relying on it (research R1)
- [X] T004 [P] Write `src/common/salviewrefresh.h`: `SalParseScrollOffset`, `SalFormatScrollOffset`, `CSalScrollKeep`, `CSalReloadWait` (data-model.md)
- [X] T005 [P] Add `TestViewRefresh430` to `src/saltests/saltests.cpp` (parse/format edge cases, every row of both tables in data-model.md, negative control recorded)

## Phase 3: User Story 2 - every rebuild keeps the reading place (P1)

Goal: a scheme, Follow System Theme, View Source, Remote Images, Page Width, a new term without a match and the configuration broadcast keep `scrollY`.
Independent test: probe rows SCHEME, SOURCE, RAPID.

- [X] T006 [US2] Route `ShowDocument` / `OnReady` / `DoFind` of `src/plugins/mdview/viewer.cpp` through `NavigateKept` driven by `CSalScrollKeep`; restore at the latest `OnNavigationCompleted`; seam lines; `viewer.h` members

## Phase 4: User Story 1 - F5 refresh (P1)

Goal: *View > Refresh* (F5) reads the file again, keeps the modes and the offset; an unreadable file is reported and the content kept.
Independent test: probe rows F5, CLAMP, F5-GONE.

- [X] T007 [US1] Split the read of `RenderDocument` into `ReadSource` and add `Reload(bool automatic)` with the error box (`IDS_RELOAD_ERROR`, `ErrorBoxOpen`) and the unchanged-text skip of an automatic reload (FR-013) in `src/plugins/mdview/viewer.cpp`
- [X] T008 [US1] Ids `CM_VIEW_REFRESH`, `CM_VIEW_AUTOREFRESH` (`src/plugins/mdview/mdview.h`), strings `IDS_MENU_VIEW_REFRESH` 2018, `IDS_MENU_VIEW_AUTOREFRESH` 2019, `IDS_RELOAD_ERROR` 2196 (`mdview.rh2`, `lang/lang.rc2`), F5 accelerator and the menu items in `viewer.cpp`

## Phase 5: User Story 3 - automatic refresh (P2)

Goal: the global option, watched files, 300 ms wait, retries, no reload while off.
Independent test: probe rows AUTO-OFF, AUTO, BURST, LOCKED, GONE, CFG.

- [X] T009 [US3] `g_autoRefresh` + value `AutoRefresh` (default 0) in `src/plugins/mdview/mdview.cpp`, Configuration checkbox `IDC_CFG_AUTOREFRESH` (`mdview.rh2`, `lang/lang.rc2` IDD_CFG), broadcast `WM_USER_AUTOREFRESHCHNG` from the dialog and the menu
- [X] T010 [US3] The watch (folder handle, overlapped `ReadDirectoryChangesW`, thread-pool wait posting `WM_APP + 2`, name filter by `SalNameEqualOrdinalCI` long/short, stop on close/off - the plug-in's unload closes the windows first (FR-014); a watch that cannot start is silent (FR-015)) and `CSalReloadWait` wiring with the 300 ms timer in `src/plugins/mdview/viewer.cpp`

## Phase 6: Probe and polish

- [X] T011 Probe `specs/430-mdview-reload/probe/reload430_probe.ps1` (quickstart rows), run before (HEAD build: rows FAIL) and after
- [X] T012 Code Viewer unchanged: build + the 081 regression probe or a smoke open; record
- [X] T013 `architecture/11-webview2-integration.md` §2.3: host scripts and navigation completion (contract 430)
- [X] T014 Translations: stop-rules §2.13 for module `mdview` (2 menu strings, 1 message, 1 dialog control, the dialog size)
- [X] T015 Checks: encoding guard, `build.cmd full`, `saltests`; fix-log *Translations*, *Checks*

## Dependencies

T002 -> T003 -> T006 -> T007/T008 -> T009/T010 -> T011; T004/T005 before T006; T014 after T008/T009.
US2 is the base of US1 and US3 (the reload rebuild keeps the offset through it).

## Implementation strategy

MVP: T002-T008 (scroll keep + F5). Then the automatic mode, the probe, the translations.

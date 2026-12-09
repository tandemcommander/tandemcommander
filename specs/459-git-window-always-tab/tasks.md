# Tasks: Git Client — the window always has a tab

**Input**: `specs/459-git-window-always-tab/` (spec, plan, research, data-model, contracts)

## Phase 1: Setup

- [X] T001 Start `specs/459-git-window-always-tab/fix-log.md` with the measurement of research R1 / R6 and the probe's refusal (installed program running)
- [X] T002 Copy the probe written during the measurement to `specs/459-git-window-always-tab/probe/probe459.ps1` (rows of spec US1–US4, FR-008)

## Phase 2: Foundational (pure rules)

- [X] T003 `src/common/salgitpage.h`: `SalGitPagePlace` gains `tabs`, `pageHasFolder` (contract `contracts/window-tabs.md`); `SalGitNewTabOn`; comment of `SalGitPageCloseTarget`
- [X] T004 `src/saltests/git452_tests.inc`: the 452 checks with the new arguments (tabs >= 1 unchanged) and the new cases (lone page: interactive any route → replace; restore without folder → replace; restore with folder → quiet; `SalGitNewTabOn`)

## Phase 3: US1 + US2 — no window without a tab (P1)

- [X] T005 [US2] `gcframe.cpp` `CreateFrame`: show the page (`ShowPage(nullptr)`) before the requests; drop the `Layout()` of the empty window
- [X] T006 [US2] `gcdialogs.cpp` `GcAddRepoTab` / `GcActivateOpenTab`: pass `Tabs.size()` and `!Page.Folder.empty()`
- [X] T007 [US1] `gcframe.cpp` `ClosePage`: no tab would remain → post `WM_CLOSE`, keep the page
- [X] T008 [US2] `gcframe.cpp` `CloseTab`: the last tab → `ShowPage(nullptr)` (the existing page keeps its folder)
- [X] T009 [US2] FR-008: `PendingRestores` in `gcframe.h`; filled by `CreateFrame`, emptied per folder in `OpenPathDone`; `SaveOpenTabs` keeps them

## Phase 4: US3 + US4 — "+" (P2)

- [X] T010 [US3] `gcchrome.cpp` `CmdEnabled(CM_NEWTAB)` = `SalGitNewTabOn(PageActive())`
- [X] T011 [US3] `gcwidgets.h/.cpp` `CGcTabs::PlusOff`: painted disabled, no hover, click ignored, tooltip `IDS_L_TAB_NEW_OPEN`; `gcframe.cpp` `UpdateTabs` sets it and the probe property `TcGit.PlusOff` (removed in `WM_DESTROY`)
- [X] T012 [US4] `gccommands.cpp` `CM_NEWTAB`: `ShowPage` with an empty folder
- [X] T013 [US2] `gcchrome.cpp` start panel: the page's heading and hint everywhere; remove `IDS_L_WELCOME`, `IDS_L_WELCOMEHINT` (`gitclient.rh2`, `lang/lang.rc2`); add `IDS_L_TAB_NEW_OPEN` 2411 "A New Tab is already open"; comments naming the empty window updated

## Phase 5: Polish & verification

- [X] T014 Probe 452 (`probe452.ps1`, `inventory.py`) follows the 459 rules (EMPTY-* rows: the page; MENU-STATE: New Tab grayed on the page; the loop closing every tab stops at the lone page)
- [X] T015 Encoding guard, `build.cmd`, `saltests`
- [X] T016 Two-stage `.slt` refresh of module `gitclient` (stop-rules §2.13), `build.cmd full`
- [X] T017 Run probe459 and probe452 on the hidden desktop when no installed program runs; otherwise record NOT DRIVEN and the release checklist lines
- [X] T018 `fix-log.md`: before / after, commands, results

# Tasks: Git Client — the *New tab* page and a Help menu that offers only what exists

**Input**: `specs/452-git-client-new-tab-panel/` (spec, plan, research, data-model, contracts, quickstart)
**Tests**: requested by the project's rules - `saltests` for the pure rules, a hidden-desktop
GUI probe with a negative control, the 449 / 451 probes as regression.

Paths: `GC` = `src/plugins/gitclient/`.

## Phase 1: Setup

- [X] T001 Reserve the retired help ids and append the new command ids (`CM_W_RECENT0 = 40120` .. +19, `CM_W_REMOVERECENT` after `CM_PROGRESS_SHOW`) without renumbering any existing id in GC/gccmds.h
- [X] T002 [P] Create the pure rules header per contracts/page-rules.md in src/common/salgitpage.h
- [X] T003 [P] Create the saltests of every case of contracts/page-rules.md in src/saltests/git452_tests.inc and include / run them from src/saltests/saltests.cpp

## Phase 2: Foundational (the page as a frame state)

- [X] T004 Add `CGcNewTabPage Page`, `NextPageSerial`, `PageActive()`, `ContextRepo()`, `ShowPage(folder, serial, setFolder)`, `ClosePage()`, `LeaveActiveRepo()` declarations and the `pageSerial` parameter of `OpenPath` in GC/gcframe.h
- [X] T005 Strip mapping: `UpdateTabs` inserts the page item (label `IDS_L_TAB_NEW`, `Page` flag) at `SalGitPageStrip`, `TabStrip.Active` from `SalGitTabToStrip`; `OnTabsCommand` maps strip indices back (select / close / context of the page) in GC/gcframe.cpp; `CGcTabItem.Page` and its `IDR_GCI_ADD` icon in GC/gcwidgets.h, GC/gcwidgets.cpp
- [X] T006 `ActivateTab`: leaving the page (index valid while `Page.Exists`), saving the draft of a repository left for the page (`LeaveActiveRepo`), `PrevTabId`; `CloseTab`: `Page.Pos` after a close (`SalGitPagePosAfterClose`), the empty-window case only when no page exists, else the page or the close target in GC/gcframe.cpp
- [X] T007 `ShowPage` / `ClosePage` (close target `SalGitPageCloseTarget`, folder cleared), `UpdateTitle` ("New Tab — Git Client"), the probe properties `TcGit.Page`, `TcGit.PagePos`, `TcGit.StripActive`, `TcGit.WelcomeItems`, `TcGit.RecentCount` (and their removal at destroy) in GC/gcframe.cpp

## Phase 3: User Story 1 — "+" offers every way to add a repository (P1)

Goal: "+", Ctrl+T, *File > New Tab* show the page; choices on it take its place.
Independent test: probe rows PLUS-PAGE, PLUS-AGAIN, PAGE-RECENT, PAGE-RECENT-OPEN, PAGE-OPEN, PAGE-CLONE, PAGE-INIT, PAGE-CANCEL, PAGE-ESC, PAGE-CLOSE-X, PAGE-SWITCH, MENU-ROUTE, CTRLTAB.

- [X] T008 [US1] `CM_NEWTAB` -> `ShowPage` (no picker); `CM_OPENREPO` keeps the picker (start = parent of `ContextRepo()`); `CM_B_WELCOME_OPEN` / `CLONE` / `INIT` and `CM_W_RECENT0+n` carry `Page.Serial` when the page is active (0 in the empty window); `CM_CLOSETAB` closes the page when it is active; `CM_ESCAPE` on the page (error panel first); `CM_NEXTTAB` / `CM_PREVTAB` over the strip (`SalGitStripCycle`) in GC/gccommands.cpp
- [X] T009 [US1] `CmdEnabled`: `CM_CLOSETAB` enabled on the page; `CM_W_RECENT0` range enabled in GC/gcchrome.cpp
- [X] T010 [US1] `OpenPath(request, interactive, pageSerial)`: the serial through the asynchronous discovery to `GcAddRepoTab` and `GcOpenWithSafeDir`; `WM_GC_OPENPATH` / held paths / `?open` / `?clone` / `?init` stay serial 0 in GC/gcframe.cpp, GC/gcdialogs.h
- [X] T011 [US1] `GcAddRepoTab(.., pageSerial)`: already open -> activate (+ close the page when `SalGitPagePlace` says so); replace -> insert at `Page.Pos`, drop the page, activate; append -> as today with "nothing active" = `Active < 0 && !Page.Exists` in GC/gcdialogs.cpp
- [X] T012 [US1] `GcCloneDialog(f, startParent, pageSerial)` (parent field = page folder when set; the completion opens with the serial) and `GcInitDialog(f, folder, pageSerial)` in GC/gcdialogs.h, GC/gcdialogs.cpp; callers (menu routes, `?init`) pass serial 0
- [X] T013 [US1] `CGcWelcome`: items with their own commands, recent items remember path / identity / open state; heading `IDS_L_WELCOME` without repository tabs else `IDS_L_NEWTAB_HEADING`; the window text; focus when the page is shown in GC/gcchrome.cpp, GC/gcframe.h
- [X] T014 [US1] New strings `IDS_L_NEWTAB_HEADING` in GC/gitclient.rh2 and GC/lang/lang.rc2

## Phase 4: User Story 2 — a folder outside a repository leads to the page (P1)

Goal: no not-a-repository box anywhere; the page with the folder line instead.
Independent test: probe rows G-NOTREPO-NEW, G-NOTREPO-OPEN, G-NOTREPO-REUSE, PAGE-FOLDER-START, PICK-NOTREPO, RECENT-NOTREPO, RESTORE-KEEPS-PAGE, NO-BOX.

- [X] T015 [US2] `OpenPath`'s `gdrNotRepo`: `SalGitNotRepoAction` -> silent / this page gets the folder / `ShowPage(folder)`; remove `GcNoRepoDialog` in GC/gcframe.cpp, GC/gcdialogs.h, GC/gcdialogs.cpp
- [X] T016 [US2] `CGcWelcome`: the folder line (information icon + `IDS_E_NOTREPO`, `DT_PATH_ELLIPSIS`), a tooltip with the whole path on the line and on recent items; the panel's layout height counts the line in GC/gcchrome.cpp
- [X] T017 [US2] Dialog starts from a page with a folder: picker start, create folder, clone parent (whole path, never the display text) in GC/gccommands.cpp
- [X] T018 [US2] Remove `IDS_G_INITHERE`, `IDS_G_OPENOTHER` from GC/gitclient.rh2 and GC/lang/lang.rc2 (ids left free)

## Phase 5: User Story 3 — removing a recent repository (P2)

Goal: *Remove from List* / Delete on a recent item; refused for an open repository.
Independent test: probe rows RECENT-REMOVE-DEL, RECENT-REMOVE-MENU, RECENT-REMOVE-OPEN-REFUSED, RECENT-REMOVE-MENU-FILE, RECENT-REMOVE-SETTINGS.

- [X] T019 [P] [US3] `GcRepoForget(identity, path)` in GC/gcconfig.h, GC/gcconfig.cpp
- [X] T020 [US3] `CGcWelcome`: `WM_CONTEXTMENU` (mouse on a recent item / keyboard on the focused one), Delete, `CM_W_REMOVERECENT` -> the frame removes (refused + beep for an open repository), saves the configuration, rebuilds the panel and *Recent* menu, focus by `SalGitFocusAfterRemove` in GC/gcchrome.cpp, GC/gccommands.cpp
- [X] T021 [US3] New string `IDS_W_REMOVERECENT` "&Remove from List" in GC/gitclient.rh2 and GC/lang/lang.rc2

## Phase 6: User Story 4 — Help offers no help that does not exist (P1)

Independent test: probe rows HELP-MENU, F1, inventory.

- [X] T022 [P] [US4] Remove the *Git Client Help* item (GC/gcchrome.cpp `BuildMenu`), the F1 accelerator (GC/gcframe.cpp), the `CM_HELP` / `CM_HELPF1` cases (GC/gccommands.cpp, GC/gcchrome.cpp `CmdEnabled`)
- [X] T023 [P] [US4] Remove `SetHelpFileName("gitclient.chm")`; `HelpForMenuItem` returns FALSE in GC/gitclient.cpp
- [X] T024 [US4] Remove `IDS_M_HELPCONTENTS`, `IDS_L_HELPMISSING` from GC/gitclient.rh2 and GC/lang/lang.rc2

## Phase 7: User Story 5 — every offered item leads to something that exists (P2)

- [X] T025 [US5] Source inventory script: every command id of every menu / toolbar / band / panel / context menu has a handler; every shortcut in a menu string matches an accelerator; hint texts name existing items; no help string; writes the inventory table in specs/452-git-client-new-tab-panel/probe/inventory.py (+ probe/inventory.md)
- [X] T026 [US5] Fix whatever the inventory finds (severity <= 5) or record it (>= 6 -> Inbox) in specs/452-git-client-new-tab-panel/fix-log.md

## Phase 8: Probe, translations, polish

- [X] T027 GUI probe (rows of US1-US5, RESTART: the page is not restored after closing and reopening the window, live menu dump, registry backup / restore, the user's open tabs and recent list neutralised, both themes, shots) in specs/452-git-client-new-tab-panel/probe/probe452.ps1
- [X] T028 Build (`build.cmd`), saltests, probe light + dark, negative control on `%TEMP%\tc452_before`, 449 I1-I4 and probe451 regression; results in specs/452-git-client-new-tab-panel/probe/ and fix-log.md
- [X] T029 Translations: the two-stage `.slt` refresh of module `gitclient` (stop-rules §2.13), pins, `slt --verify`, `build.cmd full` in translations/*/gitclient.slt, translations/ui-overrides.json
- [X] T030 Encoding guard `python tools/check_encoding.py --strict` and clang-format of the changed sources
- [X] T031 Independent reviews (refute-first code review; UX / UI review with screenshots), fixes, re-checks; recorded in specs/452-git-client-new-tab-panel/fix-log.md
- [X] T032 Closing: CHANGELOG.md (Unreleased), specs/FEATURE-HISTORY.md entry + index, closing-report.md, release-checklist lines for NOT DRIVEN rows (backlog person-step item), fast-forward of main

## Dependencies

- T001 before T008/T013/T020/T022; T002 before T005-T011, T015, T020; T003 with T002.
- Phase 2 before every user story. US1 before US2 (US2 reuses `ShowPage` and the serial), US3
  needs only Phase 2 + T013; US4 independent of US1-US3 (only T001); US5 after US1-US4.
- T027 needs all stories; T029 after the last string change; T031 after T028/T029; T032 last.

## Parallel opportunities

- T002 + T003 (header and tests) alongside T001.
- T019 (config) and T022 / T023 (help) alongside US1 work - different files.

## Implementation strategy

MVP = Phase 1-3 (US1): the page from "+" works end to end. Then US2 (removes the box), US4
(help, small), US3 (removal), US5 (inventory), then the probe, translations and reviews. One
feature, committed in steps on the branch.

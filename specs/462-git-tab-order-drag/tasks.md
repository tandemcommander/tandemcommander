# Tasks: 462 Git Client tab order, *New Tab* last, drag and drop

**Input**: `specs/462-git-tab-order-drag/` (spec, plan, research, data-model, contracts/tab-strip.md)

## Phase 1: Measure (before any product change)

- [x] T001 Write `specs/462-git-tab-order-drag/probe/probe462.ps1` (fixture of four repositories outside every repository, slow-git wrapper of 455 for the lookup order, rows of quickstart.md; registry backup / restore; `OpenTabs` neutralised first)
- [x] T002 Build Debug before the change, run probe462 on the hidden desktop -> `probe/result_before.txt`; record in `fix-log.md` which rows fail (expected: PAGE-LAST-RESTORE, ORDER-SLOW, drag / key rows) and that REOPEN-WINDOW / RESTART pass (the persistence verified)

## Phase 2: Pure rules (foundational)

- [x] T003 `src/common/salgitpage.h`: `SalGitRestoreInsertAt`, `SalGitRestorePlace`, `SalGitDragSlot`, `SalGitTabMoveTarget` (contract tab-strip.md)
- [x] T004 `src/saltests/git452_tests.inc`: 462 checks incl. a stability property of `SalGitDragSlot` (random widths, sweep left and right: no slot flips back at a fixed x) and a negative control of the old append-after-page placement

## Phase 3: US1 - *New Tab* always last (P1)

- [x] T005 [US1] `gcframe.h/.cpp`, `gcdialogs.cpp`: `PagePos()` = `Tabs.size()`; remove the stored `Page.Pos` uses (`ShowPage`, `UpdateTabs`, `CloseTab`, `ActivateStrip`, `OnTabsCommand`, `ClosePage`, `GcAddRepoTab`); `TcGit.PagePos` unchanged meaning

## Phase 4: US2 - ordered restore, saved active tab (P1)

- [x] T006 [US2] `gcconfig.h/.cpp`, `gitclient.cpp`: `OpenTabsActive` load / save / delete, *Clear History*
- [x] T007 [US2] `gcframe.h/.cpp`: `SessionOrder`, `WantActive` / `WantActivePage` at `CreateFrame`; `SaveOpenTabs` in strip order with pending restores merged by rank and the active index; save on activation
- [x] T008 [US2] `gcdialogs.cpp` `GcAddRepoTab`: `Rank`, insertion by `SalGitRestoreInsertAt`, `SalGitRestorePlace`; `OpenPathDone`: the end of the wanted restore without a tab -> leftmost fallback
- [x] T009 [US2] `PRIVACY.md`: the stored order and active tab

## Phase 5: US3 - drag and drop, keys (P2)

- [x] T010 [US3] `gcwidgets.h/.cpp` `CGcTabs`: press / capture / drag / drop / cancel, visual order in `Relayout`, `GC_TABS_ITEMRECT`, window text
- [x] T011 [US3] `gcframe.h/.cpp`: `WM_GC_TABMOVE` -> `MoveTab(from, to, activate)`; `CM_ESCAPE` cancels a drag first
- [x] T012 [US3] `gccmds.h`, `gcframe.cpp` (accelerators, tab context menu), `gccommands.cpp`, `gcchrome.cpp` (`CmdEnabled`): `CM_MOVETABLEFT` / `CM_MOVETABRIGHT`
- [x] T013 [US3] `gitclient.rh2`, `lang/lang.rc2`: `IDS_M_MOVETABLEFT` 1008, `IDS_M_MOVETABRIGHT` 1009; two-stage `.slt` refresh (`translate.merge --templates`), DeepL register pins if needed

## Phase 5b: Additions of the maintainer (2026-12-11)

- [x] T017 FR-018: reproduce the cut text of *File Status* (probe462 `-HeaderRun`, Czech UI, four widths), find the cause, fix, a probe row that measures it, before / after
- [x] T018 FR-019: terminology review of the Git Client in all 8 enabled languages (one reviewer per language: glossary + changed rows); pins into `translations/ui-overrides.json` (`gitclient/<language>`, a `_feature_462` note), merge, `translate.slt --verify`, `build.cmd full`; an automated check that no literal term (e.g. "háček") is left

## Phase 6: Verify and close

- [ ] T014 Build, saltests 0 failed; probe462 after -> `probe/result_after.txt` (0 FAIL); regression 452, 459, 460, `inventory.py`
- [x] T015 Independent refute-first review; fix findings (severity <= 5 here, >= 6 to the Inbox)
- [ ] T016 Records: `fix-log.md`, `specs/FEATURE-HISTORY.md` entry 462, `CHANGELOG.md` under `[Unreleased]`, person checks into the *Manual checks owed* item, `closing-report.md`

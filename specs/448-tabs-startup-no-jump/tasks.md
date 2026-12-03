# Tasks: Panel tabs are in place from the first frame at start-up

**Input**: Design documents from `specs/448-tabs-startup-no-jump/` (plan.md, spec.md, research.md, data-model.md, quickstart.md)
**Tests**: the project's rules require them (pure rule under `saltests`, GUI probe with a negative control).

Format: `- [ ] [ID] [P?] [Story] Description` - `[P]` = can run in parallel (different files, no open dependency).

## Phase 1: Setup

- [x] T001 Build Debug x64 of the unchanged tree and preserve it as the negative-control build in `build/pre448/Debug_x64/` (exe, pdb, plugins, lang, toolbars, convert, utils)
- [x] T002 Write the start-up probe `specs/448-tabs-startup-no-jump/probe/startup448_probe.ps1` (WinEvent order: main show vs strip show, panel-child top moves; cases A-L; registry backup/restore with hash)
- [x] T003 Run the probe on the preserved build -> `specs/448-tabs-startup-no-jump/probe/result_before.txt` (expected: tabs-on cases FAIL, tabs-off J and no-configuration L PASS)
- [x] T004 Start `specs/448-tabs-startup-no-jump/fix-log.md` with the measurement (R1) and the decision (R2)

## Phase 2: Foundational (pure rule)

- [x] T005 Add `SalTabSeedStartLocation` (renamed `SalTabTakeStartLocation` in review 1: replaces the active tab's location when the whole path fits) `(char* location, int locationSize, const char* startPath)` to `src/common/saltabs.h` and `src/common/saltabs.cpp`: seeds only an empty location, only when the whole path fits (never cut), returns whether it seeded
- [x] T006 Add `saltests` checks for `SalTabTakeStartLocation` in `src/saltests/saltests.cpp` (empty + fits, non-empty kept, exactly-fits boundary, one byte too long refused and left empty, empty / NULL start path, UTF-8 path kept byte for byte)

## Phase 3: User Story 1 - start with tabs on: the window appears complete and still (P1) MVP

**Goal**: both strips exist, laid out, before the main window is first shown; nothing moves afterwards.
**Independent test**: probe cases A (x10, saved tabs identical), B, C, I PASS.

- [x] T007 [US1] Add `CFilesWindow::CreateTabStripBeforeShow(const char* startPath)` in `src/paneltabs.cpp` (declaration in `src/fileswnd.h`): seed the active tab's empty location via `SalTabSeedStartLocation` (icon kind left unknown), then create the strip with `ToggleTabStrip` when it does not exist yet
- [x] T008 [US1] In `CMainWindow::LoadConfig` (`src/mainwnd2.cpp`), just before the window is shown (`SetWindowPos` / `SetWindowPlacement` block), call it for both panels with their saved start-up paths when `Configuration.PanelTabs` is on; keep the final `SetTabsEnabled` (capture + repaint) and adjust its comment
- [x] T009 [US1] Build Debug x64 (`build.cmd`), run `saltests` and `python tools/check_encoding.py --strict`
- [x] T010 [US1] Run the probe on the new build -> `specs/448-tabs-startup-no-jump/probe/result_after.txt`; cases A, B, C, I PASS

## Phase 4: User Story 2 - start with tabs off: nothing changes (P2)

**Independent test**: probe case J (x10) PASS, K (toggle at run time) PASS.

- [x] T011 [US2] Check from `result_after.txt` that J1-J10 show no strip and no move and K toggles the strips off and on; record in `fix-log.md`

## Phase 5: User Story 3 - the same still start in every start-up shape (P3)

**Independent test**: probe cases D, E, F, G, H, L PASS.

- [x] T012 [US3] Check from `result_after.txt` cases D (saved maximized), E (shortcut maximized), F (minimized then restored), G (Dark), H (rounded), L (no configuration); record in `fix-log.md`; list the shapes the hidden desktop cannot drive (display scaling, Release build by eye) as person steps

## Phase 6: Polish & cross-cutting

- [x] T013 Independent refute-first review of the change (agent given the diff and the code, not the conclusion); fix findings of severity <= 5 with a check, backlog >= 6 (`/tandem-backlog add`, source `review:448`); record in `fix-log.md`
- [x] T014 Re-run build, `saltests`, encoding guard and the probe after review fixes; final `result_after.txt`
- [x] T015 [P] Append the 448 entry to `specs/FEATURE-HISTORY.md` (and its number to the panels/tabs row of the index)
- [x] T016 [P] Write `specs/448-tabs-startup-no-jump/closing-report.md` (what changed, measurements, checks, reviews, person steps, the CHANGELOG entry text - the tree has no `## [Unreleased]` section)
- [x] T017 Add the person checks (another display scaling; the Release build by eye) as lines of the *Manual checks owed before the next release* backlog item via `bin/backlog.sh`; `BL check` TOTAL 0
- [x] T018 Commit `[448] ...` on the branch, fast-forward `main` (no push)

## Dependencies

- T001-T003 done before any code change (measure first). T005-T006 before T007. T007-T008 before T009-T010.
- US2 and US3 are checked by the same probe run as US1 (T010); they need no own code.
- T013 after T010; T014 after review fixes; T015-T017 after T014; T018 last.

## Parallel opportunities

- T005/T006 (common + saltests) can be written side by side with T007 once the signature is fixed.
- T015 and T016 are independent documents.

## Implementation strategy

MVP = US1 (T005-T010): it removes the reported jump. US2 and US3 are regression checks of the same
change in the probe; no further code is expected unless a probe case fails.

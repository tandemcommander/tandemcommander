# Tasks: Git Client - a tab read in the background shows its History when the user returns to it

**Input**: `specs/508-git-history-background-tab/` (plan.md, spec.md, research.md, data-model.md,
contracts/history-rules.md, quickstart.md)

**Tests**: requested by the item (a GUI probe with a negative control) and by stop-rules §2.5 (pure
rules with saltests).

## Phase 1: Setup

- [ ] T001 Start `specs/508-git-history-background-tab/fix-log.md` with the measurement before the fix (probe508 `result_before.txt`: 4 FAIL rows, the commands) and the plan's decisions

## Phase 2: Foundational (pure rules)

- [ ] T002 Add `CSalGitHistoryOnRead` / `SalGitHistoryOnRead` and `CSalGitActivateHistory` / `SalGitActivateHistory` (contract `contracts/history-rules.md`) to `src/common/salgitpage.h`
- [ ] T003 Add `src/saltests/git508_tests.inc` (`TestGit508`: every row of both tables, and the pre-508 rules as the negative control that fails the new rows) and include / call it in `src/saltests/saltests.cpp`
- [ ] T004 Add `bool HistoryWanted = false;` to `CGcTabRepo` in `src/plugins/gitclient/gcframe.h`

## Phase 3: User Story 1 + 2 - a tab read in the background shows its commits (P1)

**Goal**: a read that ends for a hidden tab keeps its history load; the activation loads it.
**Independent test**: probe508 SWITCH-DURING-LOAD and RESTORE-START PASS.

- [ ] T005 [US1] (FR-001, FR-006) In `CGcFrame::Refresh`'s completion (`src/plugins/gitclient/gcframe.cpp`) decide with `SalGitHistoryOnRead(history, refsChanged, repo->HistoryWanted, repo == Repo())`: a hidden tab keeps `HistoryWanted = true` before its early return; the shown tab loads on `sghrLoad`
- [ ] T006 [US1] Clear `repo->HistoryWanted` in `CGcFrame::LoadHistory` (`src/plugins/gitclient/gcframe.cpp`)
- [ ] T007 [US1] In `CGcFrame::ActivateTab` (`src/plugins/gitclient/gcframe.cpp`) replace `if (repo->Stale || !repo->Loaded) Refresh(repo, !repo->Loaded)` by `SalGitActivateHistory(repo->Loaded, repo->Stale, repo->HistoryWanted, repo->GraphMode == sggmFiltered)`: read with / without history, load, or restore the focus as before

## Phase 4: User Story 3 - no other tab's header or filter left behind (P2)

**Goal**: the switch clears the changed-files header and the filter fields.
**Independent test**: probe508 HEADER-CLEARED and FILTER-SWITCH PASS.

- [ ] T008 [US3] In `CGcFrame::ActivateTab` (`src/plugins/gitclient/gcframe.cpp`) clear `Changed.Header` item 1 with the list
- [ ] T009 [US3] In `CGcFrame::ActivateTab` (`src/plugins/gitclient/gcframe.cpp`) clear the text of `History.AuthorEdit` and `History.MessageEdit` with the filters (a filtered list reloads through T007's `filteredList`)

## Phase 5: Polish & verification

- [ ] T010 `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [ ] T011 `build.cmd` -> `BUILD SUCCEEDED`; `saltests.exe` -> `0 failed`
- [ ] T012 Run probe508 after the fix (`probe/result_after.txt`, `shots_after/`): every row PASS
- [ ] T013 [P] Regression probes of the tab area: `specs/462-git-tab-order-drag/probe/probe462.ps1` and `specs/459-git-window-always-tab/probe/probe459.ps1` keep their results (results into `probe/regress_462.txt`, `probe/regress_459.txt`)
- [ ] T014 Record before / after, commands and results in `specs/508-git-history-background-tab/fix-log.md`

## Dependencies

T001 -> T002 -> T003; T004 -> T005 -> T006 -> T007 -> T008 -> T009 (same file) -> T010 .. T014.
US3 does not depend on US1 except through the file; the FILTER-SWITCH reload uses T007.

## Parallel opportunities

T003 (saltests) can be written while T004-T009 change the plug-in; T013's two probes run one after
the other (one program at a time on the hidden desktop).

## Implementation strategy

MVP = Phase 2 + Phase 3 (the defect of the item); Phase 4 completes the switch.

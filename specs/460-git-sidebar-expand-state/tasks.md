# Tasks: Git Client — the sidebar remembers per repository which groups are expanded

**Input**: Design documents from `specs/460-git-sidebar-expand-state/` (plan.md, spec.md,
research.md, data-model.md, contracts/sidebar-state.md, quickstart.md)
**Prerequisites**: plan.md, spec.md

**Note**: generated after the implementation in the same session; the tasks that were done are
checked (evidence in `fix-log.md`). Tests: the project's working method requires saltests for pure
rules and a GUI probe per feature, so test tasks are included.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: can run in parallel (different files, no dependency on an unfinished task)
- **[Story]**: US1 = folds come back (P1), US2 = new defaults (P1), US3 = no invisible flip (P3)

## Phase 1: Setup

- [x] T001 Measure today's behaviour and record it (defaults, per-tab memory, empty-section and filter display, hidden flip) in specs/460-git-sidebar-expand-state/research.md (R1)
- [x] T002 Open the running log specs/460-git-sidebar-expand-state/fix-log.md

---

## Phase 2: Foundational (blocking prerequisites)

**Purpose**: the pure rules and the storage every story uses.

- [x] T003 [P] Create the header-only rules (defaults, `SalGitSidebarKeyOk`, `SalGitSidebarEncode`, `SalGitSidebarDecode`, `SalGitSidebarPrune`, `SalGitSidebarCanToggle`, bounds 256 keys / 1024 bytes) in src/common/salgitsidebar.h per specs/460-git-sidebar-expand-state/contracts/sidebar-state.md
- [x] T004 [P] Write saltests of every rule (defaults, round trip, `1\n` vs no state, damaged / other version, invalid keys, UTF-8, bounds, prune incl. nested folders and look-alike names, can-toggle) in src/saltests/git460_tests.inc
- [x] T005 Include git460_tests.inc and call `TestGit460()` in src/saltests/saltests.cpp
- [x] T006 Add `std::string Sidebar` to `CGcRepoSettings` and the declaration of `GcRepoSetSidebar` in src/plugins/gitclient/gcconfig.h
- [x] T007 Load / save `Recent\<n>\Sidebar` (UTF-8 `REG_BINARY`, written only when not empty) and implement `GcRepoSetSidebar` (entry updated in place, not reordered) in src/plugins/gitclient/gcconfig.cpp
- [x] T008 Include salgitsidebar.h; `CGcTabRepo::SidebarCollapsed` defaults from `SalGitSidebarDefaultCollapsed()` in src/plugins/gitclient/gcframe.h

**Checkpoint**: saltests green (657,571 checks, 0 failed); negative control with the old defaults fails 5 checks.

---

## Phase 3: User Story 1 — the sidebar comes back as the user left it (Priority: P1) 🎯 MVP

**Goal**: every fold of a repository is restored after closing the tab, the window or the program.

**Independent Test**: probe rows TOGGLE, REOPEN-TAB, OTHER-REPO, STORED, RESTART, PRUNE.

- [x] T009 [US1] Decode `Settings.Sidebar` into `SidebarCollapsed` (else defaults) when the tab is made in `GcAddRepoTab` in src/plugins/gitclient/gcdialogs.cpp
- [x] T010 [US1] In `GcToggleCollapsed`, prune (only when `Loaded && RefsOk`), encode into `Settings.Sidebar` and call `GcRepoSetSidebar` in src/plugins/gitclient/gcviews.cpp
- [x] T011 [US1] Add `CGcTabRepo::RefsOk` in src/plugins/gitclient/gcframe.h and set it from the refresh's `RefsErr` in src/plugins/gitclient/gcframe.cpp (review SHOULD-1)
- [x] T012 [US1] Keep an existing entry's `Sidebar` in `GcRepoTouch` so a stale copy (second window, splitter drag, trust box) never moves the state back in src/plugins/gitclient/gcconfig.cpp (review MUST-1)
- [x] T013 [P] [US1] Probe seam `TcGit.SideFold` (set at the end of `Rebuild`, 0 without a repository) and `TcGit.SideSection` (in `ListSelChanged`) in src/plugins/gitclient/gcviews.cpp; remove both at `WM_DESTROY` in src/plugins/gitclient/gcframe.cpp
- [x] T014 [US1] Write the GUI probe (fixture repo + other, rows TOGGLE, REOPEN-TAB, OTHER-REPO, STORED, RESTART, PRUNE, LEAKS, EXIT, BUGREPORTS) in specs/460-git-sidebar-expand-state/probe/probe460.ps1

**Checkpoint**: probe rows of US1 PASS (`probe/result_after.txt`).

---

## Phase 4: User Story 2 — a new repository opens with only BRANCHES expanded (Priority: P1)

**Goal**: WORKSPACE and BRANCHES expanded, TAGS, REMOTES, STASHES collapsed without a remembered state.

**Independent Test**: probe row DEFAULTS (and OTHER-REPO); saltests `TestGitSidebarDefaults460`.

- [x] T015 [US2] Defaults `{S:remotes, S:stashes, S:tags}` in `SalGitSidebarDefaultCollapsed` in src/common/salgitsidebar.h (maintainer decision, WORKSPACE kept expanded)
- [x] T016 [US2] Probe row DEFAULTS (a repository not in the recent list) in specs/460-git-sidebar-expand-state/probe/probe460.ps1

---

## Phase 5: User Story 3 — a fold that cannot be seen is not changed by accident (Priority: P3)

**Goal**: no click / Left / Right changes a fold while the filter holds text or on an empty section.

**Independent Test**: probe row FILTER-NOFLIP; saltests `TestGitSidebarToggle460`; the mouse part by hand.

- [x] T017 [US3] Add `CGcSidebar::Filtering()` in src/plugins/gitclient/gcframe.h and its definition in src/plugins/gitclient/gcviews.cpp
- [x] T018 [US3] Guard `ListClick` (focus only) and `ListKey` with `SalGitSidebarCanToggle` via `GcCanToggle` in src/plugins/gitclient/gcviews.cpp
- [x] T019 [US3] Probe row FILTER-NOFLIP (filter text, Left on BRANCHES and STASHES, cleared filter) and the NOT DRIVEN row CLICK-EMPTY in specs/460-git-sidebar-expand-state/probe/probe460.ps1

---

## Phase 6: Polish & Cross-Cutting Concerns

- [x] T020 [P] Name the stored sidebar state in the *Git Client* section of PRIVACY.md (same change, CLAUDE.md rule)
- [x] T021 [P] Add `Sidebar` to the `Recent\<n>` row of specs/449-git-client-plugin/contracts/gitclient-storage.md
- [x] T022 [P] CHANGELOG entry under `## [Unreleased]` in CHANGELOG.md
- [x] T023 [P] Entry `- 460-git-sidebar-expand-state` and the area index row in specs/FEATURE-HISTORY.md
- [x] T024 Build Debug x64 (`build.cmd`), `tools/check_encoding.py` TOTAL 0, clang-format of the touched lines
- [x] T025 Run probe460 on the hidden desktop (`tools/run_on_hidden_desktop.ps1`) → specs/460-git-sidebar-expand-state/probe/result_after.txt (11 PASS / 0 FAIL / 1 NOT DRIVEN)
- [x] T026 [P] Regression probe459 and probe452 on the same build → specs/460-git-sidebar-expand-state/probe/regress459.txt, specs/460-git-sidebar-expand-state/probe/regress452.txt (0 FAIL each)
- [x] T027 Independent refute-first review; fix MUST-1, MUST-2, SHOULD-1, SHOULD-2; record in specs/460-git-sidebar-expand-state/fix-log.md
- [x] T028 Append the person check (mouse clicks, default look in Light / Dark / High Contrast) to backlog/items/manual-checks-owed-before-the-next-release/desc.md via `bin/backlog.sh body --section Steps`
- [x] T029 Commit the feature on branch `460-git-sidebar-expand-state` (local, not pushed)
- [ ] T030 Person check: the *Git Client sidebar remembers its folds* line of backlog/items/manual-checks-owed-before-the-next-release/desc.md (maintainer, before the next release)

---

## Dependencies & Execution Order

- Phase 1 → Phase 2 (T003–T008) → user stories.
- US1 (T009–T014) depends on T006–T008; US2 (T015–T016) depends on T003 only and is checked
  together with US1's opening path (T009); US3 (T017–T019) depends on T003 and T010.
- Polish: T020–T023 independent of each other; T024 before T025–T027; T027's fixes (T011, T012,
  T013's reset) re-run T024–T026; T029 after everything; T030 is a person's step.

## Parallel Opportunities

- T003 ∥ T004 (header and its tests in different files).
- T013 ∥ T009–T012 (probe seam touches separate functions).
- T020 ∥ T021 ∥ T022 ∥ T023 (documentation files).
- T025 ∥ T026 cannot run at the same time (one program instance at a time) — run in sequence.

## Implementation Strategy

- **MVP**: Phase 2 + US1 (remembering) — the request's main point; US2 is one line of defaults
  delivered with it; US3 closes the trap that remembering would make lasting.
- Delivered in one increment; all stories verified by probe460 and saltests.

# Tasks: Dark theme - Code View and MD View chrome, submenu arrows, one dark look across the program

**Input**: `specs/512-dark-program-wide/` (plan.md, spec.md, research.md, data-model.md, contracts/, quickstart.md)
**Tests**: saltests for the pure rules (`TestDarkControls512`) and hidden-desktop probe rows -
required by the project's method (stop-rules §2.5, §2.7) and maintainer decision 5.

The phases follow *The system* of `plan.md` (maintainer decision 1); the user-story phases hold the
implementation packages.

## Phase 1: Setup

- [X] T001 Write the system, the material catalogue and the measurement-before section in specs/512-dark-program-wide/fix-log.md (decision 1: before any fix)
- [X] T002 Build the HEAD0 tree (`.\build.cmd full`) and record the build in specs/512-dark-program-wide/fix-log.md

## Phase 2: Foundational - material and review (blocks every fix)

- [X] T003 [P] Agent M1 (material, core): write specs/512-dark-program-wide/probe/dark512_core.ps1 per contracts/material.md and the catalogue (main window, menus, context menu, every Configuration page with control states, the core's dialogs)
- [X] T004 [P] Agent M2 (material, plug-ins): write specs/512-dark-program-wide/probe/dark512_plugins.ps1 per contracts/material.md (every shipped plug-in's windows, menus with submenus, configuration dialogs / sheets, main dialogs; Code View and MD View menu-bar row and submenu arrows measured)
- [X] T005 Run both probes with label `before` (one at a time) -> specs/512-dark-program-wide/probe/captures_before/index.tsv; record NOT DRIVEN entries in fix-log.md
- [X] T006 [P] Agents R-A, R-B, R-C (independent UI review) -> specs/512-dark-program-wide/review/reviewer_A.md, reviewer_B.md, reviewer_C.md per contracts/findings.md; each also judges the three related 511 items (group box frames, PictView Zoom combo focus frame, sheet tab strip DPI insets) and notes File Comparator's Colors page
- [X] T007 Agent C1 (coordinator) -> specs/512-dark-program-wide/review/consolidated.md with the palette table, findings F-nn, packages; copy the palette table into fix-log.md
- [X] T008 Add the pure rules header src/common/themes_controls.h and saltests TestDarkControls512 in src/saltests/saltests.cpp (checkbox colours, field border colours, submenu arrow box; Default = native)

## Phase 3: User Story 1 - viewer chrome and submenu arrows (P1)

**Goal**: no light line under Code View / MD View menu bars; arrows drawn in the item's colour in Code View, MD View and Git Client menus.
**Independent test**: probe rows `VIEW-LINE-*`, `MENU-ARROW-*` (quickstart.md).

- [X] T009 [P] [US1] Agent I1: menu-bar line paint in src/plugins/codeview/viewer.cpp and src/plugins/mdview/viewer.cpp (WM_NCPAINT / WM_NCACTIVATE, Dark only)
- [X] T010 [P] [US1] Agent I1: submenu arrows in src/plugins/codeview/darkmenu.cpp, src/plugins/mdview/darkmenu.cpp, src/plugins/gitclient/gcdarkmenu.cpp (own arrow in the text colour, system arrow clipped) and any other I1 finding of consolidated.md

## Phase 4: User Story 2 - controls in one dark palette (P1)

**Goal**: checkboxes, edit / combo borders, group boxes and the other core-control findings follow the palette table.
**Independent test**: probe rows `CHECK-*`, `FIELD-FOCUS-*`, `GROUP-*`, `DEFAULT-SAME`.

- [X] T011 [US2] Agent I2: checkbox overlay in src/themes.cpp (ThemeApplyChildEnumProc + subclass, rules from themes_controls.h)
- [X] T012 [US2] Agent I2: edit and combo box rest / focus borders in src/themes.cpp
- [X] T013 [US2] Agent I2: group box frame and sheet tab strip DPI insets in src/themes.cpp, plus the other I2 findings of consolidated.md

## Phase 5: User Story 3 - the rest of the review (P2)

**Goal**: every consolidated finding has a status; plug-in specific ones fixed.

- [X] T014 [US3] Agent I3 (only if consolidated.md has I3 findings): fixes in the plug-ins' own code under src/plugins/<name>/
- [X] T015 [US3] Merge the I1 / I2 / I3 work into the branch, `.\build.cmd full`, saltests; write specs/512-dark-program-wide/review/addressed_1.md
- [X] T016 [US3] Run both probes with label `after1`; measured rows recorded in fix-log.md
- [X] T017 [US3] UI checker iteration 1: two independent agents, each given the before captures, review/consolidated.md, the after1 captures and review/addressed_1.md -> review/check_1_x.md, review/check_1_y.md; fix every RETURN of severity 4+
- [X] T018 [US3] UI checker iteration 2 (and further until ITERATION PASS): review/addressed_<n>.md, a new after label, fresh checker agents with the same four inputs; severity 1-3 leftovers to the Inbox

## Phase 6: Polish

- [X] T019 Live theme switch rows (Dark <-> Default with a viewer and a dialog open) in the probes; idle CPU / GDI object row
- [X] T020 Default and Classic icon set unchanged (`DEFAULT-SAME` rows against `before`) (Default: DEFAULT-SAME classified in fix-log *Material after2*; Classic icon set: no icon-set code or asset changed - not captured separately)
- [X] T021 Encoding guard, build, saltests; plug-in ABI unchanged (no change under src/plugins/shared/spl_*.h, FR-012); fix-log.md complete; the closing report's per-item statement for the three related 511 items

## Dependencies

T001-T002 -> T003/T004 -> T005 -> T006 -> T007 -> T008 -> (T009, T010, T011-T013, T014 in parallel worktrees) -> T015 -> T016 -> T017 -> T018 -> T019-T021.

## Parallel examples

- T003 and T004 write their probes in parallel; their runs are serialised by the mutex.
- T006: three reviewers at once.
- I1 (T009-T010), I2 (T011-T013) and I3 (T014) in separate worktrees at once.

## Implementation strategy

MVP = US1 (the maintainer's reported viewer defects) - but nothing is fixed before the material and
the consolidated review exist (decision 1). Then US2 and US3 in the same fix round; iterations until
the checkers pass.

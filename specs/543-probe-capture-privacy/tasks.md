# Tasks: Probe captures never show the maintainer's screen

**Input**: Design documents from `specs/543-probe-capture-privacy/`

## Phase 1: Setup

- [X] T001 Record the measurements and the review of all images (FR-001) in specs/543-probe-capture-privacy/fix-log.md

## Phase 2: Foundational

- [X] T002 Write the capture helper tools/probe_capture.cs and tools/probe_capture.ps1 per contracts/probe-capture.md (FR-004, FR-005)

## Phase 3: User Story 2 - A new probe cannot repeat it (P1)

**Goal**: safe pictures by construction. **Independent test**: `capture543_probe.ps1`, `test_check_probe_captures.py`

- [X] T003 [US2] Write the hidden-desktop test specs/543-probe-capture-privacy/probe/capture543_probe.ps1 with control rows without the helper, a window that grew, a borderless one, a menu bar, a child control, a hung window; run it (SC-002)
- [X] T004 [P] [US2] Write the guard tools/check_probe_captures.py with --images (FR-010) and its test tools/test_check_probe_captures.py (FR-007, SC-004)
- [X] T005 [US2] Run the guard in build.cmd; record the old scripts in tools/probe_captures.tsv
- [X] T006 [US2] Write the rule in CLAUDE.md, .claude/skills/tandem-backlog-implement/stop-rules.md and tools/README.md (FR-008)

## Phase 4: User Story 1 - Nothing private in the committed captures (P1)

**Goal**: the tree is clean. **Independent test**: `mask543.py --check`, a look at every masked picture

- [X] T007 [US1] Write specs/543-probe-capture-privacy/probe/mask543.py and masks543.tsv: 032 / 033 / 034 main windows, 039, 071, 512 desktop listing, volume list and recent pictures (FR-002)
- [X] T008 [US1] Mask the captures, look at each distinct result, check that attachments are byte-identical (FR-003, SC-001)

## Phase 5: User Story 3 - The old probes are safe to run again (P2)

- [X] T009 [US3] Move the captures of specs/071-configurable-command-shell/verification/Gui071.ps1, specs/081-mdview-shared-webhost/probe/render_diff.ps1, specs/120-pictview-leftovers/probe/pv120_probe.ps1, specs/376-qs-enter-no-flash/probe/qs376_probe.ps1 and specs/511-dark-pictview-menus/probe/pvdark511_probe.ps1 to the helper (FR-006)
- [X] T010 [US3] Prepare the surface in specs/512-dark-program-wide/probe/{dark512_core,dark512_plugins,diag512_paint}.ps1 and specs/514-diskmap-block-table/probe/diskmap514_probe.py (FR-006)
- [X] T011 [US3] Use the helper in tools/regression/native.cs and its loader
- [X] T012 [US3] Run a changed probe on the hidden desktop (511 hot key rows) and check that the scripts compile

## Phase 6: User Story 4 - The decision about the published history (P2)

- [X] T013 [US4] Create the decision item in backlog/items/ with the counted pictures, branches, options, recommendation (FR-009, SC-005)

## Phase 7: Polish

- [X] T014 Run the checks: encoding guard, build.cmd, the guard's tests, the probe; record them in specs/543-probe-capture-privacy/fix-log.md

## Dependencies

T001 -> T002 -> T003, T009-T012; T004 -> T005; T007 -> T008; T013 after T008. T004 and T007 can run beside T002.

## Implementation strategy

US2 first (the helper), then US1 (clean tree), US3, US4.

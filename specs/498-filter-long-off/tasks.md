# Tasks: Change Filter takes a panel filter as long as the panel holds it

**Input**: `specs/498-filter-long-off/` - spec.md, plan.md, research.md, data-model.md, quickstart.md
**Tests**: the hidden-desktop probe `probe/fltlong_probe.ps1` (measured before the fix at a86506e6);
regression probe of feature 392.

## Phase 1: Setup

- [X] T001 Start `specs/498-filter-long-off/fix-log.md` with the measurement at a86506e6 (commands, rows, results from `probe/result_before.txt` and `probe/result_before_groups.txt`)

## Phase 2: Foundational

- [X] T002 Add rows `utf8-1000` (333 CJK letters + `*`, 1000 bytes, accepted and shown whole) and `utf8-1003` (334 + `*`, refused "too long", F kept) to `specs/498-filter-long-off/probe/fltlong_probe.ps1`; make the probe self-contained in its folder: default `-Lib` resolves to `specs/098-long-path-overruns/probe/fix_probe_lib.ps1` from `specs/498-filter-long-off/probe/fltlong_probe.ps1`; file saved as UTF-8 with BOM like the other probes

## Phase 3: User Story 1 + 2 - switch off, keep or edit a long filter (P1)

**Goal**: OK of Change Filter works for any text up to 1000 bytes in both modes.
**Independent Test**: probe rows dontuse, unchanged, edited, type-at-end, max-1000.

- [X] T003 [US1] In `src/dialogs3.cpp` `CFilterDialog::Validate`: measure the field against `MAX_GROUPMASK` (`DlgItemTextFitsU8`) and read it into the check group with `ti.EditLine(..., MAX_GROUPMASK)`; update the comments (feature 498)
- [X] T004 [US2] In `src/dialogs3.cpp` `CFilterDialog::Transfer`: `CB_LIMITTEXT` to `MAX_GROUPMASK - 1`, `SalGetWindowTextU8(..., MAX_GROUPMASK)`

## Phase 4: User Story 3 - over the capacity refused (P2)

**Independent Test**: probe row over-1001 (passes before and after: the control row).

- [X] T005 [US3] Confirm no other path stores the field: `Transfer` runs only after a good `Validate` (`src/dialogs3.cpp`); nothing else to change

## Phase 5: User Story 4 - a long filter survives a restart (P2)

**Independent Test**: probe row restart.

- [X] T006 [US4] In `src/mainwnd2.cpp` (panel configuration load, `PANEL_FILTER`): read the panel's `Filter` value into `char[MAX_GROUPMASK]`; bound the `ConfigVersion < 22` conversion so that `"|"` + the history entry is used only when it fits the buffer (never `strcat` past it)

## Phase 6: Polish & cross-cutting

- [X] T007 Finding on the way (severity 3): `src/fileswn1.cpp` `DirectoryLineSetText` - size the buffer `pathLen + strlen(filter) + 4` and copy the filter whole (was `lstrcpyn(..., MAX_PATH)` into `pathLen + MAX_PATH + 4`)
- [X] T008 `.\build.cmd` -> BUILD SUCCEEDED; `python tools/check_encoding.py --strict` -> TOTAL: 0; saltests -> 0 failed
- [X] T009 Run `probe/fltlong_probe.ps1` after the fix (all rows PASS) -> `probe/result_after.txt`; run feature 392's probe as regression -> `probe/regress_392.txt` (8 / 0) and feature 270's `flt`, `flt-unused`, `flt-ctl` rows -> `probe/regress_270_flt.txt` (expected: `flt` / `flt-unused` now accepted - the intended change, recorded in fix-log; `flt-ctl` PASS)
- [X] T010 Record before / after, checks and the finding in `specs/498-filter-long-off/fix-log.md`

## Phase 7: Review 1 follow-ups

- [X] T011 SHOULD 1: move the directory line's text into `src/common/saldirlinefilter.h` (`SalDirLineWithFilterAlloc`), use it in `src/fileswn1.cpp`, checks in `src/saltests/dirlinefilter498_tests.inc`; negative control recorded
- [X] T012 SHOULD 2: move feature 270's filter rows to the new limit in `specs/270-mask-filter-label-fits/probe/mask270_probe.ps1`; run them -> `probe/regress_270_flt.txt`
- [X] T013 NOTE 1: probe row `restart-utf8` in `specs/498-filter-long-off/probe/fltlong_probe.ps1`; full probe run -> `probe/result_after.txt`

## Dependencies

T001-T002 first; T003-T004 (same file, sequential); T006 and T007 independent of them; T008 after all
code; T009 after T008; T010 last.

## Parallel opportunities

T006 (`mainwnd2.cpp`) and T007 (`fileswn1.cpp`) can be written in parallel with T003-T004.

## Implementation strategy

MVP = Phase 3 (the item's main point); Phases 4-6 complete the item (restart, display).

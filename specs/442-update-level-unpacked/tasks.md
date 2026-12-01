# Tasks: The update level is not offered in a copy that can only notify

**Input**: `specs/442-update-level-unpacked/` - plan.md, spec.md, research.md, quickstart.md
**Tests**: the spec asks for unit checks of the rule (SC-004) and the probe rows (SC-001..003).

## Phase 1: Setup

- [ ] T001 Start `specs/442-update-level-unpacked/fix-log.md` with the measurement before (probe `level442_probe.ps1` on HEAD 3ec788c7: U1, U2 FAIL; U3, U4, I1-I3 PASS)

## Phase 2: Foundational

- [ ] T002 Add `SalUpdLevelChoiceEnabled(BOOL checkOn, BOOL eligible)` (TRUE only when both) after `SalUpdLevelFromStored` in `src/common/salupdinstall.h`
- [ ] T003 Add `saltests` checks for the four combinations of `SalUpdLevelChoiceEnabled` next to the feature 420 checks in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - a copy that cannot install does not offer installing (P1)

**Independent test**: probe rows U1-U4 PASS on the build tree.

- [ ] T004 [US1] In `CCfgPageGeneral::EnableControls` (`src/dialogs4.cpp`) enable `IDC_UPDATELEVEL_LABEL` / `IDC_UPDATELEVEL` by `SalUpdLevelChoiceEnabled(check, UpdInstall_IsEligible(NULL))`; check the header `updinstall.h` is included there
- [ ] T005 [US1] In `CUpdateNoticeDialog::RefreshLevel` (`src/upddlg.cpp`) replace `Eligible && check` by `SalUpdLevelChoiceEnabled(check, Eligible)` (same result, one rule - FR-004)

## Phase 4: User Story 2 - an installed copy keeps its choice (P1)

**Independent test**: probe rows I1-I3 PASS (Debug seam `TC_UPDATE_PROBE_UNINSTALL`).

- [ ] T006 [US2] Confirm `CCfgPageGeneral::Transfer` (`src/dialogs4.cpp`) still writes a changed level for an installed copy and nothing for a disabled list (no code change expected; record in fix-log)

## Phase 5: Polish & verification

- [ ] T007 `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`; `git diff main...HEAD --stat -- src/lang src/texts.rh2` → empty (FR-006: no text, dialog or resource change, so no `.slt` refresh)
- [ ] T008 `.\build.cmd` → `BUILD SUCCEEDED`; `saltests.exe` → `0 failed`
- [ ] T009 Run the probe after the fix (quickstart step 2) → 7 PASS, registry restored; record in `specs/442-update-level-unpacked/fix-log.md`
- [ ] T010 Negative control: the probe's U1/U2 rows FAIL on the build before the fix (recorded in T001) - and the saltests checks fail when the rule ignores `eligible` (recorded in fix-log)
- [ ] T011 [P] `.\build.cmd portable` (Debug portable edition, its own output folder) → `BUILD SUCCEEDED`: the page's `#ifdef TC_PORTABLE` branch (list hidden, FR-005) still compiles with the changed `EnableControls`; record in fix-log

## Dependencies

T001 → T002 → T003 → T004/T005 → T006 → T007-T011. US1 and US2 share the same edit (T004); US2 is the regression guard.

## Parallel opportunities

T004 and T005 touch different files ([P]-able once T002 exists); T011 independent of T009.

## Implementation strategy

MVP = US1 (T002-T005); US2 is verified, not built.

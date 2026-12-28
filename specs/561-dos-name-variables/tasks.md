# Tasks: Commands of external programs no longer use short DOS names

**Input**: spec.md, plan.md, research.md | Order: US1, US3 (guarded by the probe), US2, polish

## Phase 1: Setup

- [X] T001 Measure at HEAD with `probe/dos561_probe.ps1` -> `probe/result_before.txt`

## Phase 2: US1 - a stored archiver command works on every disk (P1)

**Independent test**: probe rows CONV-*, PACK-*, UNP-*, WSL-*, ONCE

- [ ] T002 [US1] `src/common/salarcdosvar.h` + `src/saltests/dosvar561_tests.inc` (FR-002, FR-003, FR-005)
- [ ] T003 [US1] `PackConvertDosVariables` in `src/packers.cpp`; call in `src/mainwnd2.cpp`; saved at once in `src/salamdr1.cpp` (FR-002, FR-004)
- [ ] T004 [US1] `src/pack3.cpp`, `src/pack.h`: the four variables and the substitute name leave (FR-001); `src/common/sallonglimits.h`
- [ ] T005 [US1] `src/pack1.cpp`, `src/pack2.cpp`: limits of DOS programs leave; relative short names in the list; renaming after the run leaves (FR-006, FR-010 kept)

## Phase 3: US2, US3 - menus and texts (P1 / P2)

**Independent test**: probe rows MENU-*, UM, VIEW, MFL, UMKEEP

- [ ] T006 [US2] Menus and template comments in `src/execute.cpp`; texts in `src/texts.rh2`, `src/lang/texts.rc2` (FR-007, FR-009); expansion tables untouched (FR-008)
- [ ] T007 [US2] Menus and texts of `src/plugins/renamer`, `src/plugins/regedt`
- [ ] T008 [US2] `.slt` refresh of salamand, renamer, regedt in 11 languages; pins without a text leave

## Phase 4: Polish

- [ ] T009 Sources of the old manual, `CHANGELOG.md` (FR-011)
- [ ] T010 `build.cmd full`, saltests, guards, `translator.vcxproj` from scratch, probe after, probe of feature 554 (its `X-dos*` rows)
- [ ] T011 Independent review; `fix-log.md`, `closing-report.md`

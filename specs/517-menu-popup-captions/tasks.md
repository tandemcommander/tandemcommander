# Tasks: Translated menus keep a caption per popup; string bundles need no re-key

**Input**: Design documents from `specs/517-menu-popup-captions/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/menucheck-cli.md, quickstart.md

## Phase 1: Setup

- [X] T001 Start `specs/517-menu-popup-captions/fix-log.md` with the step-3 measurement (66 menus, 3945ecf7 = 0, built modules, English then/now) and copy the measurement scripts to `specs/517-menu-popup-captions/probe/` (`dupkeys.py`, `export_built_slg.ps1`) with the before results

## Phase 2: Foundational

- [X] T002 Write failing unit tests in `tools/test_translate_match.py` (fixtures built in code: a menu with 5 popups, a nested popup pair, a popup inserted, a removed string bundle with machine provenance, the menu check rule) with a `NEG_TOOLS` switch for the negative control
- [X] T003 Implement popup slots and string identity in `tools/translate/match.py` (`section_keys`, `entry_key`, `identity_key`, provenance via the legacy row's key, `redo_accelerators` parameter)

## Phase 3: User Story 2 - the merge keeps captions (P1)

- [X] T004 [US2] Adapt `tools/translate/merge.py` to the new keys (`build_slt`, `collect_gaps`, `load_origin` without the template-key demotion, `redo_accelerators` passed to `match`)
- [X] T005 [US2] Run the unit tests (pass) and the negative control against `main`'s `tools/` (fail); record in fix-log

## Phase 4: User Story 1 - restore the captions (P1)

- [X] T006 [US1] Write `specs/517-menu-popup-captions/probe/restore_popup_captions.py` (all 11 language folders, 5 modules; `.origin` popup-key migration for every module) and run it; record per language what was restored / kept / made a gap
- [X] T007 [US1] Pin wrong legacy texts met in restored captions (e.g. a typo) in `translations/ui-overrides.json` under `_feature_517`
- [X] T008 [US1] Two-stage refresh for salamand, filecomp, diskmap, ftp, zip (stop-rules §2.13: build, export templates, dry run, real merge `--formality prefer_more`, read-back, pins, `slt --verify`); then a scoped diff of every changed `.slt` proving that only popup rows and dialog geometry (layout drift) changed (FR-006), and a second dry run + real merge reporting 0 gaps and changing 0 popup rows (SC-002)

## Phase 5: User Story 3 - the check (P2)

- [X] T009 [P] [US3] Implement `tools/translate/menucheck.py` per `contracts/menucheck-cli.md`
- [X] T010 [US3] Call the rule in `tools/translate/merge.py` (coverage line, exit 1 after writing)
- [X] T011 [US3] Run the check in `src/vcxproj/build_langs.ps1` build mode (fresh template export to `menucheck-templates`, fail on findings or exit 2)
- [X] T012 [US3] Measure the check: `main`'s translations -> 66 findings exit 1; repaired -> 0; missing template -> exit 2

## Phase 6: User Story 4 - no bundle re-key (P2)

- [X] T013 [US4] Verify the bundle-removal test on real data: a copy of a committed `salamand.slt` with one bundle removed from a template copy -> dry-run gaps only for real new strings; record

## Phase 7: Polish

- [X] T014 [P] Update `tools/translate/README.md` (popup key, string identity, menucheck), `.claude/skills/tandem-backlog-implement/stop-rules.md` §2.13 step 2, `CLAUDE.md` rule 084 line
- [X] T015 `python tools/check_encoding.py --strict`, `.\build.cmd full` (menucheck 0 findings), export built `.slg` and run menucheck on it (0, before 48); fix-log after-measurements
- [X] T016 Add the person check line (open a translated viewer / File Comparator menu) to the release checklist at closing

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005 -> T006 -> T007 -> T008; T009 after T003, T010 after T009, T011 after T009; T012 after T008 + T011; T013 after T004; T014-T016 last.

## Implementation strategy

US2 (tool) before US1 (data), because the restore and the refresh need the new keys; the check (US3) before the final full build.

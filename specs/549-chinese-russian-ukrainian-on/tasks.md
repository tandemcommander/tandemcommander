# Tasks: Chinese, Russian and Ukrainian switched on again

**Input**: `specs/549-chinese-russian-ukrainian-on/` (plan.md, spec.md, research.md, contracts/)

## Phase 1: Setup

- [ ] T001 Record the measurements before in `specs/549-chinese-russian-ukrainian-on/fix-log.md` (gaps, stale texts, wrong meanings, plural forms, access keys)
- [ ] T002 `probe/english_changed549.py`: texts whose English changed since 220cb72b8; set them to `english_fallback` in `translations/{chinesesimplified,russian,ukrainian}/*.origin`

## Phase 2: Foundational

- [ ] T003 Chinese access keys by `contracts/chinese-access-keys.md` in `tools/translate/{validate,deepl,layout,merge}.py`, with tests in `tools/translate/test_accel_zh.py`
- [ ] T004 [P] Plural rule `src/common/salplural.h` by `contracts/plural-rule.md`, used in `src/salamdr4.cpp`, checks in `src/saltests/`

## Phase 3: User Story 1 - the program in my language (P1)

**Goal**: every text translated, the languages built and offered. **Independent test**: `probe/coverage549.py`, the chooser.

- [ ] T005 [US1] Merge with DeepL: gaps, stale and older machine texts of the three languages in `translations/`
- [ ] T006 [US1] Texts DeepL does not cover: three sources, best one, counted by source in `fix-log.md`
- [ ] T007 [US1] Plural texts of the three languages by hand in `translations/ui-overrides.json`
- [ ] T008 [US1] `enabled = on` and comments in `translations/languages.cfg`; `build.cmd full` builds 22 x 11 modules
- [ ] T009 [US1] `probe/coverage549.py`: texts left in English, stale pins, repeated access keys, placeholders

## Phase 4: User Story 3 - the right words (P2, before the windows are measured)

**Goal**: meaning and terms. **Independent test**: every text read against its English.

- [ ] T010 [US3] Read all texts of the three languages (`probe/read549.py`), judge the corrections, pin them in `translations/ui-overrides.json`
- [ ] T011 [US3] Terms of one thing the same in the core and the plug-ins (`probe/terms549.py`)

## Phase 5: User Story 2 - whole and readable (P1)

**Goal**: letters, fonts, layout, buffers. **Independent test**: dialogs measured, windows driven.

- [ ] T012 [US2] `probe/layout549.py`: every dialog measured at 100, 150, 200 % against the shipped languages; fix findings by wording (pins) or room in `src/**/lang.rc`
- [ ] T013 [US2] Fixed buffers that take a text of the program compared with the lengths of the three languages (`probe/buffers549.py`); fix in `src/`, `src/plugins/`
- [ ] T014 [US2] Texts painted by the program (menus, bars, columns, Git Client, Disk Map): fonts and widths looked at on pictures
- [ ] T015 [US2] Windows of the program and the 21 plug-ins in each language, light and dark, 100 % and a higher scaling: `probe/ui549.ps1` on the hidden desktop
- [ ] T016 [US2] The same under code pages 1250 and 1252 in Windows Sandbox: `probe/sbx549.ps1`

## Phase 6: User Story 4 - the papers (P3)

- [ ] T017 [P] [US4] What the program shows about the origin of a translation stays true (`translations/languages.cfg`, FR-012); `README.md`, `CLAUDE.md`, `architecture/12-project-reference.md`, `translations/languages.cfg`, `translations/readme.txt`, `tools/translate/README.md`
- [ ] T018 [P] [US4] `setup/tandemcommander.iss`: Russian, Ukrainian, Chinese; its own message in them

## Phase 7: Polish

- [ ] T019 Checks: `build.cmd full`, `build.cmd full release`, `translator.vcxproj` from scratch, saltests, `check_encoding.py --strict`, `translate.slt --verify`, `translate.menucheck`; the eight languages unchanged
- [ ] T020 Independent review, findings, `closing-report.md`, `specs/FEATURE-HISTORY.md`, `CHANGELOG.md`, the release checklist

## Dependencies

T002, T003 before T005; T005 before T006-T011; T010 before T012; T008 before T012-T016; T004, T017, T018 independent.
MVP: Phase 3. Parallel: T004 with T003; T017 with T018.

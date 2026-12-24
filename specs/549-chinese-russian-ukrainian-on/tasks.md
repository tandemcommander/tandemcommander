# Tasks: Chinese, Russian and Ukrainian switched on again

**Input**: `specs/549-chinese-russian-ukrainian-on/` (plan.md, spec.md, research.md, contracts/)

## Phase 1: Setup

- [X] T001 Record the measurements before in `specs/549-chinese-russian-ukrainian-on/fix-log.md` (gaps, stale texts, wrong meanings, plural forms, access keys)
- [X] T002 `probe/english_changed549.py`: texts whose English changed since 220cb72b8; set them to `english_fallback` in `translations/{chinesesimplified,russian,ukrainian}/*.origin`

## Phase 2: Foundational

- [X] T003 Chinese access keys by `contracts/chinese-access-keys.md` in `tools/translate/{validate,deepl,layout,merge}.py`, with tests in `tools/test_translate_accel_zh.py`
- [X] T004 [P] Plural rule `src/common/salplural.h` by `contracts/plural-rule.md`, used in `src/salamdr4.cpp`, checks in `src/saltests/`

## Phase 3: User Story 1 - the program in my language (P1)

**Goal**: every text translated, the languages built and offered. **Independent test**: `probe/coverage549.py`, the chooser.

- [X] T005 [US1] Merge with DeepL: gaps, stale and older machine texts of the three languages in `translations/`
- [X] T006 [US1] Texts DeepL does not cover: three sources, best one, counted by source in `fix-log.md`
- [X] T007 [US1] Plural texts of the three languages by hand in `translations/ui-overrides.json`
- [X] T008 [US1] `enabled = on` and comments in `translations/languages.cfg`; `build.cmd full` builds 22 x 11 modules
- [X] T009 [US1] `probe/coverage549.py`: texts left in English, stale pins, repeated access keys, placeholders

## Phase 4: User Story 3 - the right words (P2, before the windows are measured)

**Goal**: meaning and terms. **Independent test**: every text read against its English.

- [X] T010 [US3] Read all texts of the three languages (`probe/review549.py`), judge the corrections, pin them in `translations/ui-overrides.json`
- [X] T011 [US3] Terms of one thing the same in the core and the plug-ins (`probe/terms549.py`)

## Phase 5: User Story 2 - whole and readable (P1)

**Goal**: letters, fonts, layout, buffers. **Independent test**: dialogs measured, windows driven.

- [X] T012 [US2] `probe/layout549.py`: every dialog measured at 100, 150, 200 % against the shipped languages; fix findings by wording (pins) or room in `src/**/lang.rc`
- [X] T013 [US2] Fixed buffers that take a text of the program compared with the lengths of the three languages (`probe/buffers549.py`); fix in `src/`, `src/plugins/`
- [X] T014 [US2] Texts painted by the program (menus, bars, columns, Git Client, Disk Map): fonts and widths looked at on pictures
- [X] T015 [US2] Windows of the program and the 21 plug-ins in each language, light and dark, 100 % and a higher scaling: `probe/run549.ps1` on the hidden desktop
- [X] T016 [US2] The same under code pages 1250 and 1252 in Windows Sandbox: `probe/sbx549.ps1`

- [X] T021 [US2] The eight shipped languages (maintainer, 2026-12-24): the measured layout for every language in `tools/translate/fit.py`, shorter texts as pins, 0 findings of `probe/layout549.py`; the texts of the closed lists: `probe/lists549.py`
- [X] T022 [US2] Their dialogs before and after compared (`probe/dialogs549.py`): nothing lost, covered, outside, out of its row; access keys; windows in Czech, German and French, light and dark
- [X] T023 [US3] Defects of their texts found on the way: Romanian diacritics (`probe/diacritics549.py`)

## Phase 6: User Story 4 - the papers (P3)

- [X] T017 [P] [US4] What the program shows about the origin of a translation stays true (`translations/languages.cfg`, FR-012); `README.md`, `CLAUDE.md`, `architecture/12-project-reference.md`, `translations/languages.cfg`, `translations/readme.txt`, `tools/translate/README.md`
- [X] T018 [P] [US4] `setup/tandemcommander.iss`: Russian, Ukrainian, Chinese; its own message in them

## Phase 7: Polish

- [X] T019 Checks: `build.cmd full`, `build.cmd full release`, `translator.vcxproj` from scratch, saltests, `check_encoding.py --strict`, `translate.slt --verify`, `translate.menucheck`
- [ ] T020 Independent review, findings, `closing-report.md`, `specs/FEATURE-HISTORY.md`, `CHANGELOG.md`, the release checklist

## Dependencies

T002, T003 before T005; T005 before T006-T011; T010 before T012; T008 before T012-T016; T004, T017, T018 independent; T021 after T012, T022 after T021.
MVP: Phase 3. Parallel: T004 with T003; T017 with T018.

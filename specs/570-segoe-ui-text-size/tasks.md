# Tasks: One modern font, Segoe UI, everywhere, following the Windows text size

**Input**: plan.md, research.md, data-model.md, contracts/ui-font.md | Order: foundation, US1, US2, US3, US4, polish

## Phase 1: Setup

- [X] T001 Measure at HEAD: what Windows reports, texts that do not fit, sizes of the dialogs (`specs/570-segoe-ui-text-size/research.md`, `probe/result_windows_text_size.txt`)

## Phase 2: Foundational

- [X] T002 The rule in `src/common/saluitext.h` with checks in `src/saltests/uifont570_tests.inc` (FR-003, FR-004, FR-005)
- [X] T003 Its use in `src/common/saluifont.h`: metrics with the limit, fallback font, `CSalUiTemplate`, Debug seam `TC_PROBE_TEXT_SIZE`

## Phase 3: US1 - one look (P1)

**Independent test**: every template of the built program created in every language: no control in an old font, no text cut at 9 points

- [X] T004 [US1] Templates to `FONT 9, "Segoe UI"`: `src/lang/lang.rc`, `src/lang/lang.rc2`, `src/salamand.rc`, `lang.rc` / `lang.rc2` of the shipped plug-ins, `src/plugins/diskmap/DiskMap/Resources/`
- [X] T005 [US1] Creation of dialogs from the rule: `src/common/winlib.cpp`, `src/common/saltextu8.h`, `src/plugins/shared/winliblt.cpp`; direct calls in `src/plugins/codeview`, `mdview`, `regedt`, `gitclient`, `diskmap`, `zip`, `pictview`
- [X] T006 [US1] Configuration window and its pages: `src/common/sheets.cpp`; property sheets of plug-ins with their frame: `src/plugins/shared/winliblt.cpp`
- [X] T007 [US1] Texts drawn by the core: `src/common/sheets.cpp` (heading), `src/logo.cpp`, `src/gui.cpp`, `src/common/themes_darkmenu.h`, `src/salamdr1.cpp`, `src/salamdr2.cpp`
- [X] T008 [P] [US1] Texts drawn by plug-ins: `src/plugins/ftp/fs1.cpp`, `renamer/rendlg.cpp`, `pictview/render1.cpp`, `codeview/darkmenu.cpp`, `mdview/darkmenu.cpp`, `gitclient/gcdarkmenu.cpp`, `portables/wtl/atlapp.h`
- [X] T009 [US1] `tools/translate/fit.py` with Segoe UI 7 to 13 points, `tools/test_translate_fit.py` also for English; English layouts in the `.rc` files corrected
- [X] T010 [US1] Translations laid out again (`translate.relayout`, all modules and languages, `translations/`)
- [X] T011 [US1] Pixel sizes in the code that a larger font breaks: `src/msgbox.cpp`, `src/dialogs*.cpp`, `src/finddlg*.cpp`, `src/upddlg.cpp`, plug-in dialogs with their own layout; stored window sizes (FR-011)

## Phase 4: US2 - larger text (P1)

**Independent test**: `TC_PROBE_TEXT_SIZE` 100 / 125 / 150 / 225: fonts read from windows; 150 = 225; the text size changed in Windows Sandbox while the program runs

- [X] T012 [US2] The limit for menus, panels, bars and tooltips of the core: `src/saldpi.cpp`, `src/common/themes_darkmenu.h`
- [X] T013 [P] [US2] The limit in plug-ins that read the fonts of Windows: `codeview`, `mdview`, `gitclient`, `dbviewer`, `diskmap`, `filecomp`, `regedt`, `portables` under `src/plugins/`
- [X] T014 [US2] A change while running: main window, caches of fonts in `src/common/themes_darkmenu.h` and plug-ins; an open dialog keeps working (FR-007)
- [X] T015 [US2] Large text on a small screen: sizes chosen for every template at 1366 x 768 and at 1920 x 1080 with 150 % (FR-005), checked by `probe/dialogs570.py`

## Phase 5: US3 - self-extracting archives (P2)

**Independent test**: the stubs are compiled; their templates are created at 100 and 150 %

- [X] T016 [P] [US3] ZIP's stub: `src/plugins/zip/selfextr/dialog.cpp`, `extract.cpp`, `selfextr.cpp`, `language/*/main.rc`, its preview `src/plugins/zip/dialogs2.cpp`, `prevsfx.cpp`
- [X] T017 [P] [US3] The 7-Zip stub: `src/sfx7zip/install.c`, `resource.rc`

## Phase 6: US4 - the old fonts do not come back (P3)

**Independent test**: planted places are found

- [X] T018 [US4] `tools/check_ui_fonts.py`, `tools/test_check_ui_fonts.py`, called by `build.cmd`

## Phase 7: Polish

- [X] T019 `probe/dialogs570.py` (all templates, all languages) and `probe/run570.ps1` (running program, both themes), before and after
- [X] T020 `probe/sbx570.ps1`: the real text size of Windows, change while running, in Windows Sandbox
- [X] T021 Full Debug build, `saltests`, encoding guard, `translator.vcxproj` from scratch, stop-rules checks
- [X] T022 `CHANGELOG.md`, `specs/FEATURE-HISTORY.md`, `CLAUDE.md` (one rule), `README.md` if it states a changed fact, release checklist lines

## Dependencies

T002 -> T003 -> T005, T006, T007, T008, T012, T013; T004 -> T009 -> T010; T005 and T010 before T019; US3 needs T002; US4 after T004 to T008.

## Implementation strategy

US1 alone is a usable step (one look at 100 %); US2 adds the size with the same rule. Parallel: T008, T013, T016, T017.

# Tasks: First start without a matching language module starts in English, no blocking selector

**Input**: `specs/472-first-start-language/` (spec.md, plan.md, research.md, contracts/start-language-choice.md, quickstart.md)
**Tests**: requested by the spec (FR-005 unit checks, FR-007 probe).

## Phase 1: Setup

- [ ] T001 Start `specs/472-first-start-language/fix-log.md` with the measurement of step 3 (probe before: 2 PASS / 5 FAIL, COPY shows the selector) and copy the probe from the run's scratchpad to `specs/472-first-start-language/probe/firstlang_probe.ps1` with `result_before.txt`

## Phase 2: Foundational

- [ ] T002 Create the pure rule `src/common/salslgpick.h` (`SalSlgPickIndex`, `SalSlgParseProbeLangId`) per `contracts/start-language-choice.md`
- [ ] T003 [P] Add `src/saltests/slg472_tests.inc` (exact, primary, English, first, exactOnly -1, empty list, parse: valid / empty / 5 digits / non-hex / zero / prefix) and include + call it in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - unsupported UI language starts in English (P1)

**Independent test**: probe rows COPY, PL, PTBR, STALE.

- [ ] T004 [US1] `src/dialogs2.cpp`: `GetPreferredLanguageIndex` keeps its name match, then delegates to `SalSlgPickIndex`; the UI language comes from `GetUserDefaultUILanguage()` or, in Debug builds, from `TC_PROBE_UI_LANGUAGE` accepted by `SalSlgParseProbeLangId`
- [ ] T005 [US1] `src/salamdr1.cpp` (`WinMainBody`, `FIND_NEW_SLG_FILE`): with no stored module take `GetPreferredLanguageIndex(NULL, FALSE)`; remove the selector (`slgDialog.Execute()`, the `OFFER_OTHERLANGUAGE_VERSIONS` block) from the start-up

## Phase 4: User Story 2 - shipped and stored languages unchanged (P1)

**Independent test**: probe rows CS, DEAT, KEPT.

- [ ] T006 [US2] Confirm by the saltests checks (exact / primary order) and the probe rows that the order of T004 equals the old one for matches, and that the saving of `Configuration.SLGName` (and `newSLGFile` / `langChanged`) after the choice is unchanged (FR-003a)

## Phase 5: User Story 3 - the language stays changeable (P2)

- [ ] T007 [US3] Check that the Languages page (`src/dialogs4.cpp`) and the plug-in alternative selector (`src/plugins1.cpp`) call paths are untouched (grep the callers of `CLanguageSelectorDialog`); add one sentence to `help/src/hh/salamand/configuration_reg.htm`: the first start uses the Windows language when installed, otherwise English, and the language is changed here

## Phase 6: Polish

- [ ] T008 Build `.\build.cmd` and `.\build.cmd portable` → BUILD SUCCEEDED; `saltests.exe` → 0 failed; `python tools/check_encoding.py --strict` → TOTAL: 0; grep: the read of `TC_PROBE_UI_LANGUAGE` is inside `#ifdef _DEBUG` (FR-006)
- [ ] T009 Run the probe after (portable edition, `-LangDir` of the Debug build) → all rows PASS; save `specs/472-first-start-language/probe/result_after.txt`
- [ ] T010 Record the deviation (machine default language) as an Inbox item (`leftover:472`, depends on `enterprise-decide-policy-root-and-semantics`) and in `fix-log.md`; complete `fix-log.md` (before / after, commands)

## Dependencies

T001 → T002 → T003, T004 → T005 → T006, T007 → T008 → T009 → T010. US2 and US3 are checks of the US1 change.

## Parallel

T003 alongside T004 (different files).

## Implementation strategy

One increment: the rule, the two call sites, the checks, the probe.

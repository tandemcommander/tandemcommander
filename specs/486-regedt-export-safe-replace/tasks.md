# Tasks: Registry Editor Export never loses the file it replaces

**Input**: Design documents from `specs/486-regedt-export-safe-replace/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/regexport-rules.md, quickstart.md
**Tests**: requested by the spec (FR-012 saltests; SC-001..SC-003 probe rows).

## Phase 1: Setup

- [X] T001 Start `specs/486-regedt-export-safe-replace/fix-log.md` with the step-3 measurement (direct tool measurements, probe before 4 / 4, `result_before.txt`)

## Phase 2: Foundational (the pure rules)

- [X] T002 Create `src/common/salregexport.h` per `contracts/regexport-rules.md` (`SalRegExportAppendArg`, `SalRegExportBuildCommand`, `SalRegExportEnvWithVar`, `SalRegExportSucceeded`)
- [X] T003 [P] Create `src/saltests/regexport486_tests.inc` (`TestRegExport486`: quoting incl. a `CommandLineToArgvW` round trip over hostile names, command forms, refusal of an empty tool folder and of a too long line, environment block replace / append / `=C:` entries kept, success rule; negative controls = the pre-486 forms) and include + call it in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 + 2 - a failed export keeps the old file; a successful one replaces it (P1)

**Goal**: the target is touched only by `SalReplaceWithTempW` after a successful, non-empty export.
**Independent test**: probe rows NEW, REPLACE, ANSWER-NO, READONLY, KEY-GONE, NO-CREATE.

- [X] T004 [US1] Include `salsafereplace.h` and `salregexport.h` in `src/plugins/regedt/precomp.h`
- [X] T005 [US1] Rewrite the tail of `ExportKey` in `src/plugins/regedt/export.cpp`: no delete after *Yes*; resolve a file symbolic link (`SalReplaceTargetOfLinkW`); reserve `tcrXXXX.tmp` (`SalCreateTempNextToW`), close it; build the command (`SalRegExportBuildCommand`, refuse on FALSE); start, wait, exit code + size (`SalRegExportSucceeded`); `SalReplaceWithTempW`; delete the temporary file on every failure except `srrLeftAtTemp`; return TRUE only on success; explicit error codes (`ErrorL`)
- [X] T006 [US1] Add `IDS_EXPORTLEFTAT` to `src/plugins/regedt/lang/lang.rh` and `src/plugins/regedt/lang/lang.rc2` (a free id; the kept temporary file named by `%s`)

## Phase 4: User Story 3 - quoted key names and the whole registry (P2)

**Independent test**: probe rows QUOTE, WHOLE.

- [X] T007 [US3] In `src/plugins/regedt/export.cpp` start `regedit.exe` with the environment of `SalRegExportEnvWithVar(GetEnvironmentStringsW(), L"__COMPAT_LAYER", L"RunAsInvoker")` and `CREATE_UNICODE_ENVIRONMENT`; the key argument goes through `SalRegExportAppendArg` (inside `SalRegExportBuildCommand`)

## Phase 5: Polish & cross-cutting

- [X] T008 Build `.\build.cmd`, run saltests, run the probe `specs/486-regedt-export-safe-replace/probe/regexport486_probe.ps1` (after: 8 / 0), record in fix-log
- [X] T009 Translations of the module `regedt` (stop-rules §2.13): export templates, dry run, merge, read back, pins, `slt --verify`, `.\build.cmd full`
- [X] T010 [P] `PRIVACY.md` *Temporary files*: the Registry Editor export paragraph
- [X] T011 [P] Help: check `help/` for a Registry Editor Export page that describes the replace; update if it states the old behaviour
- [X] T012 `python tools/check_encoding.py --strict` -> TOTAL: 0; fix-log complete

## Dependencies

T001 -> T002 -> T003, T004 -> T005 -> T006 -> T007 -> T008 -> T009 -> T012; T010, T011 any time after T005.

## Implementation strategy

One change: the foundational header, then `ExportKey` (US1+US2 share the code path), then US3 (two
lines of the same function), then checks and translations.

# Tasks: Registry Editor keeps its top-index memory inside its bounds below deep keys

**Input**: `specs/494-regedt-topindex-deep/` (spec.md, plan.md, research.md, data-model.md, contracts/topindexmem.md, quickstart.md)

## Phase 1: Setup

- [ ] T001 Start `specs/494-regedt-topindex-deep/fix-log.md` with the measurement of cc7e41fd (probe DEEP: "Buffer is too small" at the second Enter) and copy the probe to `specs/494-regedt-topindex-deep/probe/topindex494_probe.ps1` with its before result `probe/result_before.txt`

## Phase 2: Foundational

- [ ] T002 Write the header-only rule `CSalTopIndexMemW<PathCap, Levels>` in `src/common/saltopindexmem.h` per `contracts/topindexmem.md` (measure before copy, clear on a path that does not fit, decisions of the old `CTopIndexMem` unchanged)
- [ ] T003 Write the `saltests` checks in `src/saltests/topindex494_tests.inc` (Registry Editor instantiation keeps a 544-character path; a `PathCap`-length path refused, canary intact; continuation / drop-oldest / pop / trailing-backslash / case rules; negative control: capacity 260 does not keep a 370-character path) and include and call them from `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - Enter down a deep chain (P1)

**Independent test**: probe row DEEP passes; row SHORT still passes.

- [ ] T004 [US1] Replace the class in `src/plugins/regedt/regedt.h` by `typedef CSalTopIndexMemW<MAX_FULL_KEYNAME, TOP_INDEX_MEM_SIZE> CTopIndexMem;`, include the header in `src/plugins/regedt/precomp.h`, remove the old `Push` / `FindAndPop` bodies from `src/plugins/regedt/fs.cpp`
- [ ] T005 [US1] Build (`.\build.cmd`), run `saltests`, run the probe after the fix (`probe/result_after.txt`)

## Phase 4: User Story 2 - Find and Export routes (P3)

- [ ] T006 [P] [US2] Pass `MAX_FULL_KEYNAME - len` to `GetCurrentPathW` in `src/plugins/regedt/fs3.cpp` (CMD_SEARCH), `src/plugins/regedt/fs5.cpp` (OpenFindDialog) and `src/plugins/regedt/menu.cpp` (MID_FIND, MID_EXPORT)

## Phase 5: User Story 3 - Find's Focus closes its key (P3)

- [ ] T007 [P] [US3] Close the key opened by CMD_FINDFOCUS in `src/plugins/regedt/finddlg2.cpp` after the value query when the open succeeded

## Phase 6: Polish

- [ ] T008 Encoding guard `python tools/check_encoding.py --strict`, clang-format of the changed files, final build and `saltests`
- [ ] T009 Inbox item for the three "too long path name" boxes on entering a key over 259 characters (`measure:494`); record it and the checks in `specs/494-regedt-topindex-deep/fix-log.md`

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005; T006, T007 independent of T004 (different files); T008, T009 last.
MVP: Phases 1-3.

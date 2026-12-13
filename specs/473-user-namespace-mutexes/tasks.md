# Tasks: Another user cannot hang or misguide the program's start through its shared kernel objects

**Input**: `specs/473-user-namespace-mutexes/` (plan.md, spec.md, research.md, data-model.md, contracts/user-namespace.md, quickstart.md)
**Tests**: required by the spec (FR-009 saltests; SC-001..SC-004 probe rows).

## Phase 1: Setup

- [ ] T001 Start `specs/473-user-namespace-mutexes/fix-log.md` with the measurement of cae5f3ca (probe rows, commands) from `probe/result_before.txt`

## Phase 2: Foundational (blocks every story)

- [ ] T002 Write the pure rules in `src/common/salcfglock.h`: namespace constants (boundary, alias), `SalUserNsObjectNameW` (alias + `\` + base, FALSE when it does not fit), the per-thread state `CSalCfgLockThread`, wait length (`SalCfgLockWaitMs`), next step after a wait (`SalCfgLockAfterWait`), after the answer (`SalCfgLockAfterAnswer`), entry and leave bookkeeping (`SalCfgLockBeginEntry`, `SalCfgLockEntered`, `SalCfgLockLeave`) per data-model.md
- [ ] T003 [P] Write `src/saltests/cfglock473_tests.inc` (`TestCfgLock473`) covering every transition of data-model.md, and include it in `src/saltests/saltests.cpp`
- [ ] T004 Implement the user namespace in `src/salamdr6.cpp` (declared in `src/salamand.h`): `SalUserNamespaceOpen` (once per process, boundary + user SID, descriptor of contracts/user-namespace.md, create / open / retry of research R4, handle kept), `SalUserCreateMutex(base, initialOwner, &existed)` and `SalUserOpenMutex(base, &err)` in the namespace, and `SalUserLocalCreateMutex` / open for the `Local\` fallback with the user-only descriptor; Debug-only seam `TC_PROBE_NO_USERNS=1` = namespace unavailable (FR-011)

## Phase 3: User Story 1 - another user cannot hang my start (P1)

**Independent test**: probe row LOADSAVE (main window within 40 s with the old global name held), row NSFOREIGN.

- [ ] T005 [US1] `CLoadSaveToRegistryMutex::Init` in `src/dialogs4.cpp`: create / open the lock in the namespace (fallback `Local\`), no `Global\` name, no Everyone descriptor
- [ ] T006 [US1] `CLoadSaveToRegistryMutex::Enter` / `Leave` in `src/dialogs4.cpp` (+ members in `src/cfgdlg.h`): thread-local state, bounded wait and box per `salcfglock.h`; `IsInitialized` unchanged

## Phase 4: User Story 2 - the first-copy and legacy marks cannot be faked (P1)

**Independent test**: probe rows FIRSTCTL / FIRST, LEGACYCTL / LEGACY.

- [ ] T007 [US2] First-instance mark in `CTaskList::Init`, `src/tasklist.cpp`: namespace object; unavailable -> `FirstInstance_3_or_later = FALSE`
- [ ] T008 [US2] Legacy-session mark in `src/mainwnd2.cpp` (`HoldLegacyConfigSession`, `CfgMigLegacySessionRuns`, `CfgMigLegacySessionName` removed): namespace object, fallback `Local\`; "exists but cannot be opened" stays fail-closed

## Phase 5: User Story 3 - a copy of my own that does not finish (P2)

**Independent test**: probe row TIMEOUT.

- [ ] T009 [US3] String `IDS_CFGLOCK_TIMEOUT` = 13761 in `src/texts.rh2` and `src/lang/texts.rc2`; the built-in English copy in `src/dialogs4.cpp` for the time before the language module
- [ ] T010 [US3] The box in `src/dialogs4.cpp`: `MessageBoxW`, no owner, Retry / Cancel (default Retry), `MB_ICONWARNING | MB_TASKMODAL | MB_TOPMOST | MB_SETFOREGROUND`; never under `UnattendedClose`

## Phase 6: Polish & cross-cutting

- [ ] T011 `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`; `.\build.cmd` -> BUILD SUCCEEDED; saltests -> 0 failed
- [ ] T012 Translations of `IDS_CFGLOCK_TIMEOUT` (stop-rules §2.13: export, dry run, merge with `--formality prefer_more`, read-back, pins, `slt --verify`, `.\build.cmd full`)
- [ ] T013 Probe after: `probe/mutexsquat_probe.ps1` on the hidden desktop -> `probe/result_after.txt`, every row PASS; add row FALLBACK (seam set: main window shows, no TEMP question - fail closed, no lock box, settings saved to Settings)
- [ ] T014 `fix-log.md`: before / after, translations, person checks (two sessions on RDS; elevated + normal copy) for the release checklist
- [ ] T015 Update `architecture/13-enterprise-readiness.md` §10 row "Medium ... Global\TandemCommanderLoadSaveRegistry_<SID>" with "Done by feature 473"

## Dependencies

T001 -> T002 -> (T003, T004) -> US1 (T005, T006) -> US2 (T007, T008) -> US3 (T009, T010) -> T011 -> T012 -> T013 -> T014, T015.
US2 depends only on T004; US3 extends T006.

## Parallel examples

- T003 (tests) alongside T004 (namespace code): different files.
- T007 and T008 touch different files.

## Implementation strategy

MVP = US1 (the hang). US2 reuses the same namespace; US3 completes the item's "timeout with a message". All land in one feature.

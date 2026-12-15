# Tasks: Another program of the session cannot crash, steer or freeze the program through its shared process list and copy-hook memory

**Input**: Design documents from `specs/495-session-ipc-trust/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/session-ipc.md

## Phase 1: Setup

- [X] T001 Start `specs/495-session-ipc-trust/fix-log.md` with the measurement at ab6b8830 (probe `-Naming old`: rows and results)

## Phase 2: Foundational (blocks every story)

- [X] T002 Write the pure rules in `src/common/salipcobj.h` (C-compatible): `SalIpcScopedNameW`, `SalIpcSddlW`, `SalIpcClampCount`, `SalIpcViewHolds`, `SalIpcObjectTrusted`, `SalIpcForceNul`
- [X] T003 [P] Unit rules in `src/saltests/ipcobj495_tests.inc`, included from `src/saltests/saltests.cpp` (names refused when cut / backslash / non-ASCII / empty; SDDL; clamp at 0, 500, 501, 0xFFFFFFFF; view sizes; trust matrix owner x label; text bound)
- [X] T004 Runtime helpers in `src/salamdr6.cpp` + declarations in `src/salamand.h`: identity once per process (user SID text, RID, user SID, default owner SID), `SalIpcObjectName`, `SalIpcCreateAttributes`, `SalIpcCheckFound`, `SalIpcCheckView`; remove `CreateAccessableSecurityAttributes` (Everyone helper, `GetLengthSid(PSID*)`)

## Phase 3: User Story 1 + 2 - the process list (P1)

**Goal**: only the user's copies at the same level can command a copy; a corrupt list never crashes.
**Independent Test**: probe rows DESC (process-list part), SQUATLOW, COUNTSTART, COUNTTASKS, SMALL, controls BREAKCTL, ACTIVATE.

- [X] T005 [US1] `CTaskList::Init` in `src/tasklist.cpp`: first-instance mark first (independent of the list); `OpenProcessList` with scoped names, the new descriptor, the trust check for every found object, the view check, initialisation only by the creator of the memory, fail closed (all handles closed)
- [X] T006 [US2] Clamp the count (read once) in `Init` (adding itself), `RemoveKilledItems`, `GetItems`, `FireEvent`, `ActivateRunningInstance`, `SetProcessState`, `~CTaskList` in `src/tasklist.cpp`
- [X] T007 [US2] `FControlThread` in `src/tasklist.cpp`: local copy of the list with `SalIpcForceNul` on the four texts; wait set rebuilt on a process-local re-arm event; the copy-hook branch uses the bounded lock
- [X] T008 [US1] `src/tasklist.h`: re-arm event member, `ListenForShellExtPaste()`; comments of the names

## Phase 4: User Story 3 - copy-hook objects (P2)

**Goal**: no copy-hook object without the shell extension; bounded waits.
**Independent Test**: probe rows HOLD, PASTE, DESC (copy-hook part).

- [X] T009 [US3] `InitSalShLib` in `src/salshlib.cpp`: scoped names, descriptor, trust and view checks, bounded lock, paste event created here, `TaskList.ListenForShellExtPaste()`; `SalShExtLockSharedMem()` in `src/salshlib.cpp` / `src/salshlib.h`
- [X] T010 [US3] `src/salamdr1.cpp`: call `InitSalShLib` after the registration block, only when `SalShExtRegistered`; paste event no longer created in `CTaskList::Init`
- [X] T011 [US3] Bounded waits (skip on timeout) in `src/salshlib.cpp`, `src/mainwnd3.cpp`, `src/fileswn9.cpp`, `src/shellib.cpp`, `src/shellsup.cpp`
- [X] T012 [P] [US3] Shell extension `src/shellext/copyhook.c`: open the scoped names of Explorer's token; `src/shellext/shellext.c`: `GetLengthSid(*psidEveryone)`

## Phase 5: User Story 4 - copies still cooperate (P2)

- [X] T013 [US4] `CfgImpOtherInstanceRuns` in `src/cfgimport.cpp`: list unavailable or busy → TRUE; another entry → TRUE; process snapshot of the session by image path (unreadable counts)
- [X] T014 [P] [US4] `tools/salbreak/tasklist.cpp`: the scoped names; try to build `tools/salbreak/salbreak.sln`

## Phase 6: Polish

- [X] T015 Encoding guard `python tools/check_encoding.py --strict`, `build.cmd`, saltests, negative control of the clamp rule
- [X] T016 Probe `-Naming new` on the hidden desktop → `specs/495-session-ipc-trust/probe/result_after.txt`, all rows PASS
- [X] T017 Release-checklist line: the elevated-copy check (person); fix-log, review, FEATURE-HISTORY, CHANGELOG, closing report

## Dependencies

T002 → T003, T004 → T005-T008 → T009-T011 → T013; T012, T014 after T002. Stories 1 and 2 share `tasklist.cpp` and are done together.

## Implementation Strategy

MVP = Phases 2-3 (the process list: the item's main point); then the copy-hook objects, then the cooperation checks.

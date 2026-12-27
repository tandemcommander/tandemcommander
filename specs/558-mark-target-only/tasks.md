# Tasks: Mark only files unpacked into the target folder

**Input**: Design documents from `/specs/558-mark-target-only/`

## Phase 1: Setup

- [x] T001 Measure the defects and the facts for the design (`probe/facts558.cpp`, fix-log.md)

## Phase 2: Foundational

- [x] T002 `src/common/salzonework.h`: Cancel without waiting, a canceller for each thread; the walk and the owner rule made smaller (FR-004, FR-005)
- [x] T003 `src/common/salzonewatch.h`: the watch of one target written anew (FR-001, FR-009, FR-010, FR-013)
- [x] T004 `src/common/salzonerun.h`: the run with temporary folder and target written anew (FR-001, FR-002, FR-006, FR-009)

## Phase 3: User Story 1 - Cancel and the window on a server (P1)

- [x] T005 [US1] `src/arcmark.h`, `src/arcmark.cpp`: a run for every external unpack, orders as bits, mark read by the thread, processes given to it (FR-004, FR-005, FR-008)
- [x] T006 [US1] `src/pack3.cpp`, `src/pack.h`: no wait on the main thread without messages (FR-004)
- [x] T007 [US1] `src/pack1.cpp`, `src/packers.cpp`: every removal of the temporary folder through the run (FR-005, FR-007)

## Phase 4: User Story 2 - Only the target folder is marked (P1)

- [x] T008 [US2] Remove `src/common/salcmdpaths.h`, its tests and its lines in `src/vcxproj/` (FR-003)
- [x] T009 [US2] `src/saltests/mark558_tests.inc` in place of `mark557_tests.inc`; `TestZoneWatch555` in `saltests.cpp` (FR-012)
- [x] T010 [US2] Rows of other places in `specs/554-*/probe/` and `specs/557-*/probe/` changed to "no mark" (FR-002, FR-012)

## Phase 5: User Story 3 - Cancel and closing stay safe (P2)

- [x] T011 [US3] `probe/mark558_probe.ps1`: *Cancel* in every phase, held files, closing, several unpacks, renamed and replaced target (FR-006, FR-007, FR-008, FR-009, FR-012)

## Phase 6: User Story 4 - The texts say what is true (P3)

- [x] T012 [US4] `src/lang/texts.rc2` and the `.slt` refresh of `salamand` in 11 languages (FR-011)
- [x] T013 [US4] `PRIVACY.md`, `CHANGELOG.md` (FR-011)

## Phase 7: Verification

- [X] T014 `build.cmd full`, encoding guard, saltests, `translator` Release|Win32 from scratch
- [X] T015 Probes 558, 557, 554 / 555 and the older ones on the final code
- [X] T016 Windows Sandbox: ReFS, exFAT, policy; a mounted volume; the built-in plug-ins from the panel; the Release build
- [X] T017 Independent review until no MUST is left
- [X] T018 History, closing report, backlog

## Dependencies

T002 -> T003 -> T004 -> T005 -> T006, T007; T008 and T009 after T004; T011 after T007; T012 before T014.

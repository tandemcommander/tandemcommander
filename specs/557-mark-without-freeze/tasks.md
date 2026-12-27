# Tasks: Unpacked files get the mark while the window answers

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [data-model.md](data-model.md), [quickstart.md](quickstart.md)

Tests are asked for by the item (*Expected*: new probe rows). Order: the phases as written; [P] = another file, independent.

## Phase 1: Setup

- [X] T001 Copy the probe and the results of the old build to specs/557-mark-without-freeze/probe/ and start specs/557-mark-without-freeze/fix-log.md

## Phase 2: Foundational

- [X] T002 Progress, work on threads, walk of folders, removal of the temporary folder in src/common/salzonework.h
- [X] T003 One file marked in one go, the volume question given by the caller in src/common/salzonemark.h
- [X] T004 Stop and Collect, no marker file on a local disk, folder time put back, ReFS rule in src/common/salzonewatch.h
- [X] T005 [P] Paths of a command line in src/common/salcmdpaths.h
- [X] T006 Tests of T002 to T005 in src/saltests/mark557_tests.inc, included by src/saltests/saltests.cpp

## Phase 3: User Story 1 - The window answers (P1)

**Goal**: marking on a thread under the wait window. **Test**: probe rows GAP, PLAIN, CANCEL, STUCK, CLOSE, TIMES.

- [X] T007 [US1] CArchiveMarkRun (thread, shared state, abandon) in src/arcmark.h and src/arcmark.cpp
- [X] T008 [US1] Order of the run, text and layout of the wait window in src/pack3.cpp and src/pack.h
- [X] T009 [US1] Callers and the temporary folder in src/pack1.cpp and src/packers.cpp

## Phase 4: User Story 2 - The right files (P1)

**Goal**: archive's folder, named folders, links, ReFS. **Test**: rows ARCPATH, FIXED, FIXEDBAT, FIXEDNET, JUNC, OTHER; ReFS in Windows Sandbox.

- [X] T010 [US2] Zones and late paths of the run in src/common/salzonerun.h and src/arcmark.cpp
- [X] T011 [US2] The note about files of other programs in src/lang/texts.rc2 and src/pack3.cpp

## Phase 5: User Story 3 - The user learns (P2)

**Goal**: one message per unpack. **Test**: rows DENY.

- [X] T012 [US3] Message of a run and of a plug-in's unpack in src/arcmark.cpp, strings in src/lang/texts.rc2 and src/texts.rh2
- [X] T013 [US3] Two-stage refresh and reading of translations/*/salamand.slt in all 11 languages

## Phase 6: User Story 4 - Network (P3)

**Goal**: half the time. **Test**: rows GAP-*-N before and after.

- [X] T014 [US4] The volume asked once per folder for plug-ins in src/arcmark.cpp; times before and after in fix-log.md

## Phase 7: Polish

- [X] T015 [P] CHANGELOG.md, PRIVACY.md
- [X] T016 Encoding guard, build.cmd full, saltests, translator.vcxproj from scratch, the probe, results in specs/557-mark-without-freeze/probe/
- [X] T017 Older probes 554, 524, 204, 176, 153, 113, 093
- [X] T018 ReFS and exFAT in Windows Sandbox: specs/557-mark-without-freeze/probe/mark557_sbx.ps1

- [X] T019 Independent review of the whole; its findings repaired, each with a test in src/saltests/mark557_tests.inc or a probe row
- [X] T020 *Measured after* in specs/557-mark-without-freeze/fix-log.md; dry run of the translations: 0 gaps, no change

## Dependencies

T001; T002 -> T003, T004 -> T006; US1 needs phase 2; US2, US3 and US4 need US1. Parallel: T005 beside T002 to T004; T015 beside the checks.
MVP: phases 1 to 3. All of it is delivered in this run.

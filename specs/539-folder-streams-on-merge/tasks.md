# Tasks: A folder's own streams survive a move into an existing folder

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [X] T001 Write the probe specs/539-folder-streams-on-merge/probe/ads539_in.ps1 and ads539_sbx.ps1, run it on the build before the change and record the result in specs/539-folder-streams-on-merge/fix-log.md

## Phase 2: Foundational

- [ ] T002 Write the rule for one stream of a merge in src/common/saldirstreams.h (FR-001, FR-004)
- [ ] T003 [P] Write its checks in src/saltests/dirstreams539_tests.inc and add them to src/saltests/saltests.cpp and src/vcxproj/saltests/saltests.vcxproj

## Phase 3: User Story 1 - merging on NTFS keeps the streams (P1)

**Independent test**: probe rows MOVE-SAME, MOVE-OTHER, COPY, NESTED, RACE, SAMEDATA, READONLY, FULL, NOSTREAM, NEW

- [ ] T004 [US1] Read the streams for an existing target folder too in CFilesWindow::BuildScriptDir in src/fileswn6.cpp (FR-001)
- [ ] T005 [US1] Merge streams into an existing folder in DoCopyADS in src/worker.cpp: what is missing is added, an error's Skip or a Cancel takes back what was added, a read-only target keeps its attribute (FR-001, FR-005, FR-006)
- [ ] T006 [US1] Call it from the "directory exists" branch of DoCreateDir in src/worker.cpp, never removing the existing folder (FR-005, FR-007)

## Phase 4: User Story 2 - a target that cannot hold streams (P1)

**Independent test**: probe rows FAT-*

- [ ] T007 [US2] Ask for an existing target folder too and keep the folder around a skipped one in CFilesWindow::BuildScriptDir in src/fileswn6.cpp (FR-003)

## Phase 5: User Story 3 - a stream of the same name (P2)

**Independent test**: probe rows DIFF-*

- [ ] T008 [US3] Ask before anything is written, in DoCopyADS in src/worker.cpp (FR-004)
- [ ] T009 [US3] Keep the source folder of a skipped stream: the mark in src/worker.h, ThreadWorkerBody in src/worker.cpp (FR-002)

## Phase 6: Checks

- [ ] T010 [P] Say in help/src/hh/salamand/basicwork_move.htm and basicwork_copy.htm what happens to a folder's streams
- [ ] T011 Run tools/check_encoding.py, build.cmd, saltests and the probe after the change (FR-008) and record them in specs/539-folder-streams-on-merge/fix-log.md

## Dependencies

T001 first; T002 before T003, T005, T008; T005 before T006; T008 before T009; T011 last. T004 and T007 touch one
function, T005, T006, T008, T009 one file: in this order. T003 and T010 can be done beside them. MVP: phases 1 to 4.

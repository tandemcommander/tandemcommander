# Tasks: Disk Map works with a folder of any number of files

**Input**: Design documents from `specs/514-diskmap-block-table/`
**Prerequisites**: plan.md, spec.md, research.md, quickstart.md
**Tests**: asked for by the item (the store alone, failing before the fix)

## Phase 1: Setup

- [X] T001 Put the harness and its build script into specs/514-diskmap-block-table/probe/ and record the "before" results in specs/514-diskmap-block-table/fix-log.md

## Phase 2: User Story 1 - The map of a very large folder (P1)

**Goal**: no limit on the blocks, blocks reused. **Independent test**: `fill 6000000`; `TestDiskMapBlocks514`.

- [X] T002 [US1] Add TestDiskMapBlocks514 (300 blocks of 64 bytes, guard behind the store, reuse after FreeAll(FALSE), a failed request) to src/saltests/saltests.cpp and see it fail on the store before the fix (FR-001, FR-002)
- [X] T003 [US1] Take over a201fa3 in src/plugins/diskmap/DiskMap/Utils.CRegionAllocator.h (FR-001, FR-002)

## Phase 3: User Story 2 - Not enough memory (P2)

**Goal**: a message instead of a crash. **Independent test**: harness `all`.

- [X] T004 [US2] Layout: catch in PrepareView, drop the map, release the blocks, mark the state, in src/plugins/diskmap/DiskMap/TreeMap.CDiskMap.h and TreeMap.TreeData.CTreeMap.h (FR-004, FR-005)
- [X] T005 [US2] Scan: throwing names, log lines and file array, guards for the search handle and the item, the catch in the thread procedure, in src/plugins/diskmap/DiskMap/TreeMap.FileData.CZFile.h, TreeMap.FileData.CZDirectory.cpp, TreeMap.FileData.CZRoot.h, Utils.CZString.h, System.CLogger.h (FR-003, FR-005, FR-006)
- [X] T006 [US2] The string IDS_DISKMAP_NOMEMORY_TITLE (47) in src/plugins/diskmap/DiskMap/Resources/DiskMap.rh2 and DiskMap.Language.English.rc2 and its drawing in src/plugins/diskmap/DiskMap/GUI.DiskMapView.h (FR-003, FR-004)
- [X] T007 [US2] The two-stage .slt refresh of the module diskmap in translations/*/diskmap.slt and .origin, read back, pins in translations/ui-overrides.json (FR-008)

## Phase 4: Verification

- [X] T008 Harness after the fix (`fill`, `all`, the time of the layout of 1 M files before and after), results in specs/514-diskmap-block-table/fix-log.md (SC-001, SC-002, plan performance goal)
- [X] T009 GUI probe specs/514-diskmap-block-table/probe/diskmap514_probe.py on a portable copy: the map before and after pixel by pixel, the message under a memory limit, mouse and keys over it, the map back after Ctrl+R (FR-004, FR-006, FR-007, SC-003)
- [X] T011 [US2] No core box inside the scan and the layout, the stack of both threads allocated at their start, in src/plugins/diskmap/DiskMap/Utils.CNoMemoryScope.h, System.WorkerThread.h, TreeMap.FileData.CZRoot.h, TreeMap.CDiskMap.h and DiskMapPlugin/DiskMapPlugin.cpp (FR-003 to FR-005; found by T009)
- [X] T010 build.cmd full, saltests, encoding guard, slt --verify (SC-004)

## Dependencies

T001 → T002 → T003 → T004 → T005 → T006 → T007 → T008..T010. T008 and T009 can run at the same time.

## Implementation strategy

US1 (T002, T003) alone removes the corruption; US2 makes the remaining limit - the memory - safe.

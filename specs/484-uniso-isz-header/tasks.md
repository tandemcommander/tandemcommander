# Tasks: The ISO plug-in's ISZ reader refuses a crafted header before using it

**Input**: `specs/484-uniso-isz-header/` - plan.md, spec.md, research.md, data-model.md, contracts/salisz.md, quickstart.md
**Tests**: requested by the spec (FR-005 saltests, SC-001 / SC-002 probe rows, SC-003 mutants).

## Phase 1: Setup

- [X] T001 Start `specs/484-uniso-isz-header/fix-log.md` with the measurement at 1b83c114 (probe `result_before_debug.txt`, `result_before_bigchunk_debug.txt`) and the generator fix (the last chunk stored short)

## Phase 2: Foundational (the pure rule)

- [X] T002 Write `src/common/salisz.h` per `contracts/salisz.md`: constants, `SalIszGeometry`, `SalIszGeometryValid`, `SalIszChunkPointer`, `SalIszChunkValid` (64-bit, no overflow for any input)
- [X] T003 Write `src/saltests/isz484_tests.inc` (`TestIszGeometry484`): the valid geometries of the probe (2048 / 512 / 2352 sectors, width 3 / 4, exact multiple, short last chunk, table ending at the end of the file), each refusal of FR-001 and its boundary (sector 0, not dividing, chunk 0 / 64 MiB / 64 MiB + 1, width 0 / 1 / 4 / 5 / 255, count 0 / 2^26 / 2^26 + 1, the item's 255 x 16,843,010, table one byte past the file, image 0, one chunk too many / too few, maximal fields without overflow), pointer decoding of widths 1-4 and refusal of 0 / 5, `SalIszChunkValid` at 128 MiB / + 1 for zlib, bzip2, copy, zero
- [X] T004 Include and call the tests in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 + 2 - crafted headers refused at open (P1 / P2)

- [X] T005 [US1] Rewrite `CISZFile::CISZFile` in `src/plugins/uniso/isz.cpp`: get the file size (`GetFileSizeEx`), call `SalIszGeometryValid` before any allocation (false -> `IDS_ERR_ISZ_NO_HEADER`), allocate with the checked sizes, decode every pointer with `SalIszChunkPointer`, refuse a chunk failing `SalIszChunkValid`, take the last chunk's size and the image size from the rule
- [X] T006 [US1] In `src/plugins/uniso/isz.cpp` make every failure path after the block table exists free it once and set `pBlocks = NULL`; free the pointer table on every path (FR-004)
- [X] T007 [US1] Build (`.\build.cmd`) and run saltests; run the probe `specs/484-uniso-isz-header/probe/isz484_probe.ps1` (label `after`) - every C-* row PASS

## Phase 4: User Story 3 - valid images still open (P1)

- [X] T008 [US3] In the same probe run, V-ZLIB, V-BZIP2, V-COPY, V-WIDTH4, V-SECT512 PASS (as on main)

## Phase 5: Polish

- [X] T009 Mutants of `salisz.h` (each check removed in turn, in a copy) are caught by saltests; record in `fix-log.md`
- [X] T010 Encoding guard `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [ ] T011 Add the person check (open a real UltraISO ISZ image) to the release checklist at closing; complete `fix-log.md`

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005 -> T006 -> T007/T008 -> T009 -> T010 -> T011. T003 and T005 touch
different files but T005 needs T002's API.

## Implementation strategy

One increment: the rule with its tests, then the reader, then the probe; MVP = US1.

# Tasks: Undelete checks every on-disk NTFS, FAT and exFAT value before using it

**Input**: Design documents from `specs/489-undelete-disk-structures/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/salundeletedisk.md, quickstart.md

Tests: requested by the item (pure checks with saltests; a mutation pass over small images).

## Phase 1: Setup

- [X] T001 Record the before measurement (probe `-Expect before` on `build\tandemcommander\Debug_x64_pre489`) in specs/489-undelete-disk-structures/fix-log.md with result_before.txt
- [X] T002 [P] Make the FAT32 fixture full size (no read past the image end) and check mix-kind's content in specs/489-undelete-disk-structures/probe/make_images489.py and probe/undel489_probe.ps1

## Phase 2: Foundational (blocking)

- [X] T003 Create the pure rules per contracts/salundeletedisk.md in src/common/salundeletedisk.h (UTF-8 BOM)
- [X] T004 Add saltests for every rule (boundaries, wraps, huge values, cycles, LZNT1 truncation / overflow, negative controls) in src/saltests/undel489_tests.inc and register TestUndeleteDisk489 in src/saltests/saltests.cpp

## Phase 3: User Story 1 - crafted NTFS image never crashes or hangs (P1)

**Independent test**: probe rows ntfs-* OPEN PASS.

- [X] T005 [US1] Refuse a bad NTFS boot sector (SalNtfsRecordGeometry) in CVolume::Open, src/plugins/undelete/library/volume.h
- [X] T006 [US1] In CMFTSnapshot::Update: geometry from the rule, $MFT size >= 1 record and <= volume bytes, whole records inside the scan buffer - src/plugins/undelete/library/ntfs.h
- [X] T007 [US1] In CMFTSnapshot::ParseRecord: SalNtfsUsaFits, SalNtfsRecordAttributesOk after the fixup, SalNtfsRecordNumber for BaseRecord; skip (record 0: refuse); a non-resident $VOLUME_INFORMATION ignored - src/plugins/undelete/library/ntfs.h
- [X] T008 [US1] Bound IsValidRef by MFTItems in src/plugins/undelete/library/ntfs.h

## Phase 4: User Story 2 - restore reads only what the record holds (P1)

**Independent test**: probe rows ntfs-mix-kind / cu-255 / runs-wide RESTORE PASS, mix-kind CONTENT PASS.

- [X] T009 [US2] One data kind per stream (the first attribute's) in ParseRecord, src/plugins/undelete/library/ntfs.h
- [X] T010 [P] [US2] Run fields > 8 bytes refused, values from SalNtfsRunValue* in src/plugins/undelete/library/dataruns.h
- [X] T011 [P] [US2] Compressed units through SalLznt1DecompressUnit (input = datasize, output = BufferSize) in src/plugins/undelete/library/stream.h
- [X] T012 [US2] NTFS LoadClusterBitmap: at least one cluster per step, bitmap bytes capped by the volume's clusters - src/plugins/undelete/library/ntfs.h

## Phase 5: User Story 3 - crafted FAT volumes (P1)

**Independent test**: probe rows fat12-* / fat32-* PASS, fat12-fat2 CONTENT PASS.

- [X] T013 [US3] Refuse a bad FAT boot sector (SalFatGeometryCheck), FAT_* fields from the rule, in CVolume::Open, src/plugins/undelete/library/volume.h
- [X] T014 [US3] FAT array of FatEntries + 2 zeroed entries, loader writes bounded - src/plugins/undelete/library/fat.h
- [X] T015 [US3] Chain walks by SalClusterChainLength: AddToProgress, ScheduleDirectory, EncodeExistingChain - src/plugins/undelete/library/fat.h

## Phase 6: User Story 4 - crafted exFAT volumes (P1)

**Independent test**: probe rows exfat-* PASS.

- [X] T016 [US4] Refuse a bad exFAT boot sector (SalExFatGeometryCheck) in CVolume::Open, src/plugins/undelete/library/volume.h
- [X] T017 [US4] GetFATItem: outside the FAT = chain end, no NULL cache read; GetClusterChainLen by SalClusterChainLength capped at SalExFatDirClusterLimit - src/plugins/undelete/library/exfat.h
- [X] T018 [US4] LoadClusterChain: contiguous directories by SalExFatContiguousFits, empty chain = not read; LoadDirectoryTree: no scan of an empty chain, second pass bounded by the first pass's count, recursion depth 200 - src/plugins/undelete/library/exfat.h
- [X] T019 [US4] EncodeClusterChain by the distinct chain length; LoadClusterBitmap at least one cluster per step, bitmap capped - src/plugins/undelete/library/exfat.h

## Phase 7: Polish

- [X] T020 Encoding guard `python tools/check_encoding.py --strict` -> TOTAL: 0
- [X] T021 Build `.\build.cmd` -> BUILD SUCCEEDED; saltests -> 0 failed
- [X] T022 Probe after on the hidden desktop -> every row PASS; fix-log before / after
- [X] T023 Findings on the way recorded (stop-rules rule 11) in specs/489-undelete-disk-structures/fix-log.md

## Dependencies

T003 -> T004 -> all story phases; T005..T008 before T009 (same file); US3, US4 independent of US1/US2 except volume.h (T005, T013, T016 sequential). T020..T023 last.

## Parallel examples

T010 and T011 (different files); T002 with T003.

## Implementation strategy

MVP = US1 (the item's measured crash). All four stories ship together (one feature).

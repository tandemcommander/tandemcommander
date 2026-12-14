# Tasks: The ISO plug-in's DMG reader refuses crafted ADC blocks, property lists and block tables

**Input**: `specs/475-uniso-dmg-adc-bounds/` (plan.md, spec.md, research.md, data-model.md, contracts/saldmg.md)
**Tests**: requested by the item (saltests for the header, probe rows with crafted and valid DMGs).

## Phase 1: Setup

- [X] T001 Copy the probe (`img475.py`, `dmg475_probe.ps1`, `big475.txt`) and the before result into specs/475-uniso-dmg-adc-bounds/probe/ and record the measurement in specs/475-uniso-dmg-adc-bounds/fix-log.md

## Phase 2: Foundational

- [X] T002 Create the header-only rules `SalAdcDecode`, `SalDmgPlistRange`, `SalDmgMishBlockCount`, `SalDmgBlockValid` per contracts/saldmg.md in src/common/saldmg.h
- [X] T003 Add `TestDmgAdc475` (each bound on both sides, every result code, overlapping copies, trailing input, the item's input, range and block checks, overflow cases) to src/saltests/saltests.cpp and call it from `main`

## Phase 3: User Story 1 - ADC block bounds (P1)

**Goal**: a crafted ADC block is refused, nothing outside its buffers is touched. **Independent test**: probe rows A-* (A-PAD: the former V-ADCPAD).

- [X] T004 [US1] Add `IDS_ERR_BF_ADC` 1081 to src/plugins/uniso/uniso.rh2 and its English text to src/plugins/uniso/lang/lang.rc2
- [X] T005 [US1] Replace the token loop of `CDMGFile::CADCBlock::CADCBlock` with `SalAdcDecode`; on failure free the buffer and show `IDS_ERR_BF_ADC` in src/plugins/uniso/dmg.cpp
- [X] T006 [US1] In `CBlockedFile::LoadBlock` delete a `CADCBlock` that is not OK and return NULL (no cache entry), as for ZLIB / BZIP2, in src/plugins/uniso/BlockedFile.cpp

## Phase 4: User Story 2 - property list and block table (P1)

**Goal**: refused before allocating, with the property-list message. **Independent test**: probe rows P-*, B-*.

- [X] T007 [US2] In `CDMGFile::CDMGFile` take the file size, check the property list with `SalDmgPlistRange` before `malloc`, NUL-terminate it, in src/plugins/uniso/dmg.cpp
- [X] T008 [US2] Bound `UnBase64` to its string, skip short `mish` records (`SalDmgMishBlockCount`), grow the block list without losing it, validate each entry with `SalDmgBlockValid`, refuse an image with no block, in src/plugins/uniso/dmg.cpp

- [X] T013 [US1] Finding on the way (FR-009): `CFile::HadDamagedBlock`, set by `CBlockedFile::LoadBlock` on a failed block; `CISOImage::ListImage` marks the listing incomplete - src/plugins/uniso/file.h, BlockedFile.h, BlockedFile.cpp, isoimage.cpp; probe row A-FILE in specs/475-uniso-dmg-adc-bounds/probe/

## Phase 5: User Story 3 - valid images (P1)

- [X] T009 [US3] Run the probe's V-rows after the change (V-ADC, V-ZLIB, V-BZIP2, V-RAW) - specs/475-uniso-dmg-adc-bounds/probe/result_after_debug.txt

## Phase 6: Polish

- [X] T010 Translations: the two-stage `.slt` refresh of module `uniso` (stop-rules §2.13) in translations/*/uniso.slt
- [X] T011 Checks: encoding guard, `build.cmd full`, saltests, the whole probe; record in specs/475-uniso-dmg-adc-bounds/fix-log.md
- [X] T012 Negative control: a saltests mutant without one decoder bound fails; record in specs/475-uniso-dmg-adc-bounds/fix-log.md

## Dependencies

T002 → T003, T005, T007, T008; T004 → T005; T005 → T006 → T009; T007/T008 → T009; T009 → T010 → T011 → T012.
Parallel: T003 with T004; US1 and US2 touch different functions of dmg.cpp (sequential edits of one file).

## Implementation strategy

MVP = US1 (the heap write). US2 and US3 complete the item in the same feature.

# Tasks: ISO plug-in keeps a multi-session image whose earlier session holds an HFS+ / UDF part when session folders are off

**Input**: Design documents from `specs/509-uniso-flat-earlier-hfs/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, quickstart.md

## Phase 1: Setup

- [X] T001 Start `specs/509-uniso-flat-earlier-hfs/fix-log.md` with the measurement of step 3 (e983772a, iso505_probe R-FLAT / R-MS: 704 files, image deleted)

## Phase 2: Foundational (the pure rule)

- [X] T002 Add `SAL_ISO_PARTS_NONE / ISO9660 / OTHER` and `SalIsoFlatTrackOutcome(sessions, parts)` to `src/common/salisotrack.h` (table of data-model.md; header comment line for feature 509)
- [X] T003 Add `TestIsoFlatTrack_509` to `src/saltests/saltests.cpp` (every cell of the table, unknown bits and negative masks, one / zero / negative / many sessions, the combination with `SalIsoTrackMarksListing` for every old FSType mapping) and call it after `TestIsoReadTrack_505`
- [X] T004 Mutation check: a rule that returns the old outcome (`NOT_TRIED` for OTHER with sessions > 1) and one that leaves out the unknown-bits case make `TestIsoFlatTrack_509` fail; record in fix-log.md

## Phase 3: User Story 1 - the image is kept (P1)

**Goal**: flat whole unpack of a multi-session image with an earlier UDF / HFS+ / APFS / Xbox part keeps the image.
**Independent Test**: iso509_probe rows R-FLAT, R-FLATH, R-FLATV: image KEPT.

- [X] T005 [US1] Add `static int FlatParts(CISOImage::ETrackFSType)` to `src/plugins/uniso/isoimage.cpp` (every enum value named, default OTHER) and use `SalIsoFlatTrackOutcome(Session.Count, FlatParts(...))` in the flat branch of `CISOImage::ListTracks`; update its comment
- [X] T006 [US1] Write `specs/509-uniso-flat-earlier-hfs/probe/mkimg509.sh` (udf1.iso: genisoimage -udf from sector 0, TC509V, v.txt = VVV1, plus its sector count in v.lba)
- [X] T007 [US1] Write `specs/509-uniso-flat-earlier-hfs/probe/iso509_probe.ps1` (built on 505's probe, its seeds by mkimg505.sh / img505.py): ms2, ms5 (hyb_w + hyb_c), msv (udf1 + hyb_b0 relocated to v.lba), ms, msu; rows R-FLAT, R-FLATH, R-FLATV (KEPT), R-FLATQ, R-FLATS (DELETED), R-F5 (flat copy of one file), R-MS2 (folders on, DELETED)
- [X] T008 [US1] Build (`.\build.cmd`), saltests, run the probe with this build (`result_after.txt`) and with main's plug-in (`result_main.txt`, negative control: the three KEPT rows FAIL)

## Phase 4: User Story 2 - nothing else changes (P2)

**Goal**: every probe of the ISO area gives the same rows.
**Independent Test**: regress505.ps1 after vs main.

- [X] T009 [US2] Run `specs/505-uniso-hfs-listed-track/probe/regress505.ps1` with `-OutDir specs\509-uniso-flat-earlier-hfs\probe` and `-MainExe` (main's plug-in), compare every row; record in fix-log.md

## Phase 5: Polish

- [X] T010 `python tools/check_encoding.py --strict` -> TOTAL: 0
- [X] T011 Inbox item (decision) for the earlier ISO 9660-only session the last session does not import (Clarifications Q3)
- [X] T012 fix-log.md before / after, commands, results (note: 505's iso505_probe is not in regress505.ps1; its R-FLAT is re-expressed in iso509_probe, analyze C1)

## Phase 6: Review 1

- [X] T013 S1 / N1: `SalIsoFlatTrackOutcome(sessions, parts, listedParts, afterListed)` in `src/common/salisotrack.h`, the call in `src/plugins/uniso/isoimage.cpp`, `TestIsoFlatTrack_509` in `src/saltests/saltests.cpp`, probe row R-FLATI in `specs/509-uniso-flat-earlier-hfs/probe/iso509_probe.ps1`; S2 / N2 done

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005 -> T006/T007 -> T008 -> T009 -> T010-T012. T006 and T007 [P] with T005.

## Implementation Strategy

MVP = US1 (T002-T008); US2 is the regression proof.

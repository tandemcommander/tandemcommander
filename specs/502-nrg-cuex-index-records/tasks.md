# Tasks: NRG CUEX index records make one track per track number

**Input**: Design documents from `specs/502-nrg-cuex-index-records/` (plan.md, spec.md, research.md,
data-model.md, contracts/cuex-decode.md, quickstart.md)

**Tests**: requested by the spec (FR-006, SC-001..SC-003): saltests checks and the hidden-desktop probe.

## Phase 1: Setup

- [X] T001 Record the measurement before (done at 1f862e42) and the run's decisions in specs/502-nrg-cuex-index-records/fix-log.md

## Phase 2: Foundational (the pure rule)

- [X] T002 Add `SAL_NRG_CUEX_MAX_TRACKS`, `SalNrgCuexTrack`, `SalNrgCuexLayout` and `SalNrgCuexDecode` per contracts/cuex-decode.md to src/common/salnrgcdtext.h and update its header comment (the CUEX bullet)
- [X] T003 Add `TestNrgCuexRecords502` to src/saltests/saltests.cpp (2 tracks of index 1..99 -> 2 tracks at their index 1 sectors; 20 tracks of index 1..10 -> 20; one track of index 0,1,2 (40 bytes) -> 1; lead-in / lead-out never tracks; all-zero chunk -> not records; a trailing partial record ignored; a repeated index 1 of the same track -> one track; a track with index 0 but no index 1 -> no track; 100 tracks -> too many; equivalence with the 16-byte pairing's sectors for every chunk of index 0 and 1 only) and call it from main
- [X] T004 Build (`.\build.cmd`) and run saltests; run a negative control (the decode replaced by the pairing rule) and record that it fails, in specs/502-nrg-cuex-index-records/fix-log.md

## Phase 3: User Story 1 - multi-session image with index points opens whole (P1)

**Independent test**: probe/nrg502_probe.ps1 rows R-DIDX3, R-DIDX99, R-AIDX pass.

- [X] T005 [US1] Rewrite `readCUEX` in src/plugins/uniso/nrg.cpp: bounds as before (fits, size plausible), read the chunk whole into a heap buffer (short read / no memory -> incomplete, no track), decode with `SalNrgCuexDecode`, too many -> incomplete, the image-wide bound checked with the real track count (fail -> incomplete), add one `CAudioTrack` per decoded track with `ExtentOffset` = its sector; continue after the chunk
- [X] T006 [US1] Run probe/nrg502_probe.ps1 after the fix -> specs/502-nrg-cuex-index-records/probe/result_after.txt (5 / 0 RUN rows)

## Phase 4: User Story 2 - images without index points as before (P1)

**Independent test**: the regression probes give their recorded results.

- [X] T007 [US2] In `readCUEX` (src/plugins/uniso/nrg.cpp) keep the old 16-byte reading from the buffer for `salNrgCuexNotRecords` (entries = `SalNrgCuexEntryCount`, sector = bytes 4..7 of each entry)
- [X] T008 [US2] Run the regression probes 350, 365, 369, 501 (quickstart.md step 3) -> specs/502-nrg-cuex-index-records/probe/regress_<NNN>.txt

## Phase 5: User Story 3 - single-session audio disc has exactly its tracks (P2)

**Independent test**: saltests checks of T003 (idx 1..99, 1..10, odd record count) and 350's N-IDX2 / N-IDX20 rows.

- [X] T009 [US3] Confirm the N-IDX2 / N-IDX20 / N-ODD rows of 350's probe in specs/502-nrg-cuex-index-records/probe/regress_350.txt and record in fix-log.md

## Phase 6: Polish

- [X] T010 `python tools/check_encoding.py --strict` -> TOTAL: 0; check in `git diff main...HEAD` that no other chunk reader, interface header or string changed (FR-007); record in specs/502-nrg-cuex-index-records/fix-log.md
- [X] T011 Update the comments in src/common/salnrgcdtext.h (and src/plugins/uniso/isoimage.cpp if any) that describe the 16-byte pairing as the only CUEX reading

## Dependencies

T002 -> T003 -> T004 -> T005/T007 (same function, done together) -> T006, T008, T009 -> T010, T011.
US1 and US2 share `readCUEX`; US3 needs only the rule.

## Parallel opportunities

T006, T008 and T009 are probe runs (sequential on the hidden desktop, independent of each other).

## Implementation strategy

MVP = Phases 2-4 (rule + reader + both P1 stories); US3 is covered by the same rule's checks.

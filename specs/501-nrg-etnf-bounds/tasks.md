# Tasks: NRG ETNF chunk bounds

**Input**: Design documents from `specs/501-nrg-etnf-bounds/` (spec.md, plan.md, research.md, data-model.md, quickstart.md)
**Tests**: required by the project (pure rules → `saltests`; the reader → hidden-desktop probe).

## Phase 1: Setup

- [X] T001 Copy the measuring probe and image generator from the run's scratch folder into specs/501-nrg-etnf-bounds/probe/ (nrg501_probe.ps1, img501.py, result_before.txt, result_before_log.txt) and start specs/501-nrg-etnf-bounds/fix-log.md with the measurement at 3d0d02b9

## Phase 2: Foundational (pure rules)

- [X] T002 Add `SalNrgEtnChunkPlausible(size, v2)` and `SalNrgEtnTotalPlausible(tracks, entries)` to src/common/salnrgcdtext.h; make `SalNrgEtn2ChunkPlausible` call `SalNrgEtnChunkPlausible(size, true)` (CRLF line endings kept)
- [X] T003 Add `saltests` checks of both rules (ETNF 0 / 20 / 99x20 / 99x20+19 / 100x20 / 0x40000000 / 0xFFFFFFF0; totals at the bound, past it, no wrap) next to the 365 checks in src/saltests/saltests.cpp

## Phase 3: User Story 1 - a damaged image does not exhaust memory (P1)

**Independent test**: probe rows E-PAST, E-HUGE, E-INSIDE, E-MANY, E-ETN2MANY within the bound.

- [X] T004 [US1] Rewrite `readETNF` in src/plugins/uniso/nrg.cpp: `SalNrgChunkFits` (else seek past, return FALSE), `SalNrgEtnChunkPlausible(size, false)` and `SalNrgEtnTotalPlausible(GetTrackCount(), entries)` (else seek to the declared end), entries read one by one into a 20-byte stack buffer with the read length checked, decoded as before, seek to the declared end at the end
- [X] T005 [US1] Add the `SalNrgEtnTotalPlausible` check to `readETN2` in src/plugins/uniso/nrg.cpp (finding on the way, E-ETN2MANY)

## Phase 4: User Story 2 - well-formed images list as before (P1)

**Independent test**: probe rows E-OK, E-ODD, E-T99.

- [X] T006 [US2] Build (`.\build.cmd`), run saltests, run the probe after the fix into specs/501-nrg-etnf-bounds/probe/result_after.txt - all rows PASS, registry identical
- [X] T007 [US2] Negative control: confirm the probe fails E-PAST..E-ETN2MANY on the build of 3d0d02b9 (result_before.txt) and record it in fix-log.md

## Phase 5: Polish

- [X] T008 `python tools/check_encoding.py --strict` → TOTAL: 0; clang-format the changed C++ files; fix-log.md complete (before / after, commands)

## Dependencies

T001 → T002 → T003 → T004 → T005 → T006 → T007 → T008 (one file each step; no parallel work worth splitting).

## Implementation strategy

US1 and US2 are one change in one reader; the MVP is the whole feature.

# Tasks: Files unpacked from an archive keep the Mark of the Web

**Input**: Design documents from `/specs/554-mark-of-the-web/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, quickstart.md

## Phase 1: Setup

- [X] T001 Measure the build before: `probe/motw554_probe.ps1`, `probe/result_before.txt`, `probe/ads_facts.py`
- [X] T002 Start `fix-log.md` in `specs/554-mark-of-the-web/`

## Phase 2: Foundational

- [X] T003 Write `src/common/salzonemark.h`: the mark, the rules (missing / unreadable / too long, the Windows setting), reading it, marking an open file and a folder's files (FR-001, FR-006, FR-007, FR-008)
- [X] T004 Add `TestZoneMark554` to `src/saltests/saltests.cpp`: rules and real files - read-only, hidden, long path, name ending with a dot, symbolic link, mark held open, too long, empty, times put back (FR-006, FR-008, edge cases)
- [X] T005 Write `src/arcmark.h` and `src/arcmark.cpp` (`CArchiveMarkScope`, the Windows setting) and add them with the header to `src/vcxproj/` (FR-003, FR-005)

## Phase 3: User Story 1 - Unpacked files stay marked (P1)

**Goal**: every unpacked file has the archive's mark. **Independent test**: probe rows N-*, U-*, OVER, ZONE1, F5.

- [X] T006 [US1] Mark the created file in `src/safefile.cpp` `SafeFileCreate` (FR-001, FR-009)
- [X] T007 [US1] Put the scope around `UnpackArchive` and `UnpackWholeArchive` in `src/plugins1.cpp` (FR-002, FR-003)
- [X] T008 [US1] Mark the temporary folder of an external archiver in `src/pack1.cpp` `PackUniversalUncompress` (FR-003, FR-009)

## Phase 4: User Story 2 - A file opened from inside an archive is marked (P1)

**Goal**: the temporary copy has the mark. **Independent test**: probe rows VIEW-zip, VIEW-7zext, NEST-zip.

- [X] T009 [US2] Put the scope around `UnpackOneFile` in `src/plugins1.cpp`; mark the file in `src/pack1.cpp` `PackUnpackOneFile` (FR-002)
- [X] T010 [US2] Probe row NEST-zip: an archive opened from inside a marked archive, in `probe/motw554_probe.ps1`

## Phase 5: User Story 3 - The Windows setting is honoured (P2)

**Goal**: the setting turns the mark off. **Independent test**: Windows Sandbox.

- [X] T011 [US3] `probe/motw554_sbx.ps1` + `probe/motw554_in.ps1`: the setting on / off / for the computer and the user (FR-005)

## Phase 6: Polish

- [X] T012 Probe rows for a target without marks (a FAT or exFAT disk, WSL) and the time of 2,000 files (FR-007, SC-004)
- [X] T013 [P] `PRIVACY.md`, `CHANGELOG.md`, `architecture/13-enterprise-readiness.md` (FR-010)
- [X] T014 Build, encoding guard, `saltests`, probes, `translator.vcxproj` from scratch; results in `fix-log.md` (SC-001 to SC-004)

## Dependencies

T003 -> T004, T005 -> T006-T009 -> T010-T012, T014. T013 at any time. US2 and US3 need the foundation only.

## Implementation strategy

US1 alone closes most of the gap (MVP); US2 reuses the scope; US3 is in the foundation and only its test stands apart.

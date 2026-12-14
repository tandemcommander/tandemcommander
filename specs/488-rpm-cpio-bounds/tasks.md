# Tasks: TAR plug-in refuses RPM headers and cpio names that point outside the file

**Input**: `specs/488-rpm-cpio-bounds/` (plan.md, spec.md, research.md, data-model.md, contracts/salrpmbounds.md, quickstart.md)
**Tests**: requested by the item ("Fixtures for both") and by the project's working method (saltests for pure rules, a GUI probe).

## Phase 1: Setup

- [ ] T001 Start `specs/488-rpm-cpio-bounds/fix-log.md` with the before measurement (probe `probe/result_before.txt`, `probe/result_before2.txt`: 32 FAIL rows: 8 crashes, 3 hangs, heap bytes in 5 dumps)

## Phase 2: Foundational (the pure rules)

- [ ] T002 Rules `SalRpmHeaderSizesFit`, `SalRpmElementSize`, `SalRpmEntryFits`, `SalCpioNameSizeValid` in `src/common/salrpmbounds.h` per `contracts/salrpmbounds.md`
- [ ] T003 `TestRpmBounds488` in `src/saltests/saltests.cpp` (include the header, call from `main`): every type at the boundary (fits exactly / one byte over), offset past / at the end with count 0, 32-bit wrap (offset 0xFFFFFFFE, count 0x80000000 x 8), STRING with NUL as the last byte / without NUL, STRING_ARRAY count larger than the bytes left, I18N as array, header limits (0xFFFF / 0x10000, 0x0FFFFFFF / 0x10000000, the file-size fit), cpio name size 0 / 1 / 10000 / 10001; a guard-zone buffer so a read past the section would be seen

## Phase 3: User Story 1 - F3 never shows memory or crashes (P1)

- [ ] T004 [US1] `PrintIndexEntry` in `src/plugins/tar/rpm/rpmview.cpp`: take the section size; when `SalRpmEntryFits` fails print `damaged entry - its data lies outside the header section` as the Data text; static_assert the rpm.h types equal `SAL_RPM_TYPE_*`
- [ ] T005 [US1] Print `RPM_I18NSTRING_TYPE` as a string array (finding, R4) in `src/plugins/tar/rpm/rpmview.cpp`
- [ ] T006 [US1] Pass `SectionSize` at both callers (`RPMReadSignature`, `RPMReadSection`) in `src/plugins/tar/rpm/rpmview.cpp`

## Phase 4: User Story 2 - impossible header sizes reported (P1)

- [ ] T007 [US2] `RPMReadHeader` in `src/plugins/tar/rpm/rpmview.cpp`: after the preamble, `SalRpmHeaderSizesFit(IndexCount, SectionSize, InputSize - StreamPos)` else the box `IDS_CPIOERR_HEADER` / `IDS_ERR_RPMTITLE` and FALSE, before any allocation (viewer and panel paths); `long j` loop made unsigned
- [ ] T008 [US2] `RPMReadSignature` in `src/plugins/tar/rpm/rpmview.cpp`: drop the second "Error reading archive file" box after `RPMReadHeader` failed (it reported already; FR-008)

## Phase 5: User Story 3 - cpio name size 0 refused (P1)

- [ ] T009 [US3] `ReadCpioName` in `src/plugins/tar/untar.cpp`: `SalCpioNameSizeValid` instead of `> 10000` (checked before the allocation), `memcpy` of the known size instead of `strcpy`

## Phase 6: User Story 4 - `.Z` hygiene (P3)

- [ ] T010 [US4] `src/plugins/tar/compress/uncompress.cpp`: clear the whole `PrefixTab` (`MAXCODE(BITS) * sizeof(unsigned short)`) at start and on CLEAR; refuse `MaxBitsNumber < INIT_BITS` with `IDS_GZERR_BADFLAGS`

## Phase 7: Polish & verification

- [ ] T011 Encoding guard `python tools/check_encoding.py --strict` -> TOTAL 0; `.\build.cmd` -> BUILD SUCCEEDED; saltests 0 failed
- [ ] T012 Probe rows added before the after run: OPEN-RPMHDR-IDX-HUGE / OPEN-RPMHDR-SEC-PAST (the panel path of FR-003) and OPEN-Z-OK (a well-formed `.Z` of a tar opened in the panel, US4 regression); then the probe after: `specs/488-rpm-cpio-bounds/probe/rpm488_probe.ps1` -> 0 FAIL (`probe/result_after.txt`); negative control (a build without the entry check) shows the probe fails
- [ ] T013 Regression probes of the area: `specs/393-cpio-long-name/probe/cpio393_probe.ps1`, `specs/395-cpio-solo-empty-name/probe/cpiosolo_probe.ps1` -> 0 FAIL
- [ ] T014 `specs/488-rpm-cpio-bounds/fix-log.md`: after measurements, findings fixed on the way, checks

## Dependencies

T001 -> T002 -> T003; T004-T010 depend on T002; T011-T014 last. US1-US4 are independent of each other (different functions / files: US1 and US2 share `rpmview.cpp`, so not parallel).

## Parallel opportunities

T009 (untar.cpp) and T010 (uncompress.cpp) in parallel with T004-T008 (rpmview.cpp).

## Implementation strategy

MVP = T002-T009 (all three P1 stories: the crashes and reads). T010 is the item's severity-1 extra.

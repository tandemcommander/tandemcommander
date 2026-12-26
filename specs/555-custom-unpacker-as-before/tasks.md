# Tasks: Custom unpackers work as before feature 554

- [X] T001 Rows for the table of variables and targets, error code, Cancel, long targets in `specs/554-mark-of-the-web/probe/motw554_probe.ps1`
- [X] T002 Measure the build before 554 (731b3b2a9) and the build before the fix (28cbc3956)
- [X] T003 [US1] The watch in `src/common/salzonewatch.h` with `TestZoneWatch555` in `src/saltests/saltests.cpp` (FR-002, FR-005)
- [X] T004 [US1] [US3] `CUnpackerConfig::ExecuteUnpacker` in `src/packers.cpp` runs the command as at 731b3b2a9 (FR-001, FR-004, FR-006)
- [X] T005 [US2] `CArchiveTargetWatch` in `src/arcmark.cpp` around the run, also after an error code and Cancel (FR-002, FR-003)
- [ ] T006 Build, `saltests`, `translator.vcxproj` from scratch
- [ ] T007 The 554 probe whole on the fixed build (SC-001 to SC-004)
- [ ] T008 The older probes of the area: 204, 176, 153, 113, 524, 093 command line (SC-005)
- [ ] T009 `CHANGELOG.md` without the limits that are gone (FR-007)
- [ ] T010 Independent review looking for further differences from 731b3b2a9

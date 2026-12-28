# Tasks: The user is told where the Tree view is not supported

- [X] T001 Probe `probe/notree565_probe.ps1`, run on the build before (42 rows: 25 PASS, 17 FAIL)
- [ ] T002 [US1] Strings `IDS_TREE_NOTSUPPORTED`, `IDS_TREE_NOTSUPPORTED_NOTE` (free slots 13696, 13697) in `src/texts.rh2`, `src/lang/texts.rc2`
- [ ] T003 [US1] `ChooseViewTemplate()` in `src/fileswn2.cpp`; the five calls in `src/fileswn0.cpp`, `src/editwnd.cpp`, `src/mainwnd3.cpp`; the skip flags before it (FR-001, FR-002)
- [ ] T004 [US2] `TreeGoneNote` in `src/fileswnd.h`, `src/fileswn1.cpp`; set and ended in `src/fileswnt.cpp`, `src/fileswn2.cpp`, `src/fileswnb.cpp`; empty places in `src/fileswn3.cpp` (FR-003, FR-004)
- [ ] T005 [US3] Start, tabs, wheel, failed archive stay silent - rows of the probe (FR-002, FR-003, FR-005)
- [ ] T006 `.slt` refresh of `salamand` in 11 languages, read back (FR-006)
- [ ] T007 Builds, `saltests`, guards, the probe on the build after, pictures looked at
- [ ] T008 Independent review, corrections, closing

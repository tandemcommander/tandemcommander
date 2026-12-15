# Tasks: ISO plug-in - HFS+ hard links extract with their data

**Input**: `specs/500-uniso-hfs-hard-links/` (spec.md, plan.md, research.md, data-model.md, quickstart.md)
**Tests**: required by the project (pure rules with `saltests`, FR-006; a GUI probe per feature).

## Phase 1: Setup

- [ ] T001 Start `specs/500-uniso-hfs-hard-links/fix-log.md` with the measurement before the fix (probe `probe/result_before.txt`, 8 / 0 with the `-Before` expectations on `b84392b0`)

## Phase 2: Foundational (the pure rules)

- [ ] T002 Add `SalHfsFileLinkKind`, `SalHfsINodeName`, `SalHfsIsPrivateDataFolder` and `CSalHfsINodeIndex` to `src/common/salhfscatalog.h`; `SalHfsCatalogRecordClass` uses the shared metadata-name test (behaviour unchanged)
- [ ] T003 Add `TestHfsLinks500` to `src/saltests/saltests.cpp` (link kinds, iNode names, the metadata folder test, the index; feature 332's record-class checks stay green) and call it from the test list

## Phase 3: User Story 1 + 2 - links extract with their data, iNode files not listed (P1)

**Independent test**: probe row H-LINK (both links = LINKED, no iNode101, image deleted).

- [ ] T004 [US1] Add the members `PrivateDataID`, `HasPrivateData` and `INodes` (`CSalHfsINodeIndex`) to `CHFS` in `src/plugins/uniso/hfs.h`
- [ ] T005 [US2] In `CHFS::ListDirectory` (`src/plugins/uniso/hfs.cpp`) find the metadata folder in the first pass, index its intact `iNode<n>` file records in a second pass, and add its ID to `leftOutFolders` (FR-003)
- [ ] T006 [US1] In `CHFS::ListRecord` (`src/plugins/uniso/hfs.cpp`) resolve a file hard link to its iNode record: size, date, read-only and `CFilePos::Extent` from the iNode (FR-001, FR-002)

## Phase 4: User Story 3 - a link without its data (P2)

**Independent test**: probe row H-NOLINK (link1 not written, image kept).

- [ ] T007 [US3] In `CHFS::ListRecord` (`src/plugins/uniso/hfs.cpp`) leave out a file link whose iNode is not indexed (or is itself a link) and mark the listing incomplete (FR-004)

## Phase 5: User Story 4 - directory hard links reported (P3)

**Independent test**: probe row H-DIRLINK (no `c/dlink`, `dir_7/in.txt` extracted, image kept).

- [ ] T008 [US4] In `CHFS::ListRecord` (`src/plugins/uniso/hfs.cpp`) leave out a directory hard link and mark the listing incomplete (FR-005)

## Phase 6: Polish and checks

- [ ] T009 Build (`.\build.cmd`), run `saltests`, `python tools/check_encoding.py --strict`
- [ ] T010 Run `specs/500-uniso-hfs-hard-links/probe/iso500_probe.ps1` after the fix (`probe/result_after.txt`), and the regression probes of 332, 339 and 349 (`probe/regress_<n>.txt`)
- [ ] T011 Negative control: a mutant of the rule (e.g. the link test removed) fails `TestHfsLinks500`; record in `fix-log.md`
- [ ] T012 Record before / after, commands and results in `specs/500-uniso-hfs-hard-links/fix-log.md`

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005 -> T006 -> T007 -> T008 -> T009 -> T010 -> T011 -> T012. T003 and
T004 touch different files ([P] possible after T002); T006-T008 are one function, done in order.

## Implementation strategy

MVP = Phases 2-3 (links resolved, iNodes hidden); US3 and US4 are small guards in the same function and
belong to the same change (data safety). No UI strings, so no translation refresh.

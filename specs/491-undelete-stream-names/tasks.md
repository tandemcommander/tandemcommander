# Tasks: Undelete never writes a crafted NTFS stream outside the cache or the restore target

**Input**: Design documents from `specs/491-undelete-stream-names/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/stream-name.md, quickstart.md

## Phase 1: Setup

- [X] T001 Start `specs/491-undelete-stream-names/fix-log.md` with the measurement before (probe `probe/result_before.txt`, 19 / 13 FAIL) and the sites at HEAD

## Phase 2: Foundational (the rule)

- [X] T002 Add `SalUndeleteStreamNameUsableU8` to `src/common/salundeletedisk.h` (empty, `\`, `/`, `:` refused; review 1: dots and spaces accepted) with its header comment
- [X] T003 Add `TestUndeleteStreamName491` in `src/saltests/undel491_tests.inc` (refused: NULL, "", `\..\..\x`, `/../../x`, `:$DATA`, `a:b`; accepted: `Zone.Identifier`, `x.`, ` x`, `..x`, `.`, `..`, `.. `, a CJK name, 255-unit name; equal to an oracle and to `SalCacheTmpNameIsOneComponentU8` except dots-and-spaces names over the corpus) and wire it into `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - a crafted stream name cannot place a file outside the folder (P1)

**Independent test**: probe rows bs / fs VIEW, VESCAPE, RESTORE, ESCAPE PASS.

- [X] T004 [US1] Add `IDS_BADSTREAMNAME` 106 to `src/plugins/undelete/undelete.rh2` and its English text to `src/plugins/undelete/lang/lang.rc2`
- [X] T005 [US1] Add `BOOL SkipAllBadStreamNames` to `CPluginFSInterface` in `src/plugins/undelete/undelete.h`; reset it where `SkipAllLongPaths` is reset and at the start of `ViewFile` in `src/plugins/undelete/fs2.cpp`
- [X] T006 [US1] In `CPluginFSInterface::CopyFile` (`src/plugins/undelete/fs2.cpp`) decide every named stream while collecting `copyStreams`: refused -> `DialogError(BUTTONS_SKIPCANCEL, "<source>:<stream>", IDS_BADSTREAMNAME)` unless skip-all; Skip / Skip all leave it out (progress counted), Cancel returns FALSE before anything is written; no stream left -> nothing written, FALSE on view, TRUE on restore; the file times are still set on the last kept stream (FR-003)
- [X] T007 [US1] Leave refused names out of the EFS raw enumeration in `src/plugins/undelete/library/stream.h` (`EncryptedFileImportCallback`) and skip them in `TestUndeleteOnExistingFile` (`src/plugins/undelete/fs2.cpp`, _DEBUG)

## Phase 4: User Story 2 - `:$DATA` cannot disturb the file (P2)

- [X] T008 [US2] Confirm by the probe's colon rows (no overwrite question, own data and Zone.Identifier restored) - covered by T006

## Phase 5: User Story 3 - well-named streams as before (P1)

- [X] T009 [US3] Probe ok rows and CONTENT rows PASS; re-run feature 489's probe `specs/489-undelete-disk-structures/probe/undel489_probe.ps1` (no regression)

## Phase 6: Polish

- [X] T010 Two-stage `.slt` refresh of the module `undelete` (stop-rules §2.13), pins if needed, `slt --verify`, `build.cmd full`
- [X] T011 Encoding guard, build, saltests, probe `result_after.txt`; record in `fix-log.md`
- [ ] T012 Independent review; FEATURE-HISTORY, CHANGELOG, closing report

## Dependencies

T002 -> T003, T006, T007; T004, T005 -> T006; T006 -> T008, T009; T010 after T004; T011 after all code.
Parallel: T003 with T004 / T005 (different files).

## Implementation Strategy

MVP = US1 (T002-T007); US2 and US3 are verified by the same probe.

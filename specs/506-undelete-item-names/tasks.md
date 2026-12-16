# Tasks: Undelete never restores a crafted file or folder name outside the target

**Input**: `specs/506-undelete-item-names/` (plan.md, spec.md, research.md, data-model.md, contracts/item-name-rule.md)
**Tests**: requested (FR-006 saltests; the maintainer decision: before / after, regression probes, negative controls)

## Phase 1: Setup

- [X] T001 Start `specs/506-undelete-item-names/fix-log.md` with the step-3 measurement (`probe/result_before.txt`, PASS 99 / FAIL 51; the LIST rows 3 FAIL)

## Phase 2: Foundational

- [X] T002 Add `SalUndeleteItemNameUsableU8` (include `salcachename.h`) and its index line to `src/common/salundeletedisk.h`
- [X] T003 Add `TestUndeleteItemName506` to `src/saltests/saltests.cpp` (refused / accepted names of the contract, parity with `SalCacheTmpNameIsOneComponentU8`, the difference to the stream rule) and call it from the test list
- [X] T004 Add `IDS_BADITEMNAME 107` to `src/plugins/undelete/undelete.rh2` and its English text to `src/plugins/undelete/lang/lang.rc2`

## Phase 3: User Story 1 + 2 - crafted files and folders never land outside the target (P1)

- [X] T005 [US1] Declare `SkipAllBadItemNames` and `SkipBadItemName(FILE_RECORD_I<char>*)` in `src/plugins/undelete/undelete.h`; reset the flag in `CopyOrMoveFromFS` (`src/plugins/undelete/fs2.cpp`)
- [X] T006 [US1] Implement `SkipBadItemName` in `src/plugins/undelete/fs2.cpp` (DialogError Skip / Skip all / Cancel with `SourcePath`, UTF-8 text; a skip adds the item's share of the total progress)
- [X] T007 [US1] In `CopyFile` (restore only) check the listed name before `FixDamagedName` and the chosen name after it, in `src/plugins/undelete/fs2.cpp`
- [X] T008 [US2] The same in `CopyDir`; restore `SourcePath` when the damaged-name dialog is cancelled, in `src/plugins/undelete/fs2.cpp`
- [X] T009 [US1] `CFileList::RenameDuplicateFiles`: a refused name is not numbered, in `src/plugins/undelete/fs2.cpp`
- [X] T010 [US1] `CopyFileList` returns its result (Cancel inside a folder ends the restore); `CopyOrMoveFromFS` keeps its old result handling; the partial-recovery question's No skips only that file, in `src/plugins/undelete/fs2.cpp`

## Phase 4: User Story 4 - the ".." folder in the listing (P3)

- [X] T011 [US4] `ListCurrentPath` leaves out a folder named exactly ".." (besides the plug-in's up-dir), in `src/plugins/undelete/fs2.cpp`

## Phase 5: Probe, translations, checks (US1-US4)

- [X] T012 [US1] Probe: a `partial` case (NTFS file whose runs end before its size; answered No; ok.txt and zz.txt restored) in `specs/506-undelete-item-names/probe/make_images506.py` and `undel506_probe.ps1`; re-run before (result_before.txt)
- [X] T013 Translations of module `undelete` (stop-rules 2.13): export, dry run, merge, read-back, pins, `slt --verify`, `build.cmd full`
- [X] T014 Encoding guard, `build.cmd full`, saltests
- [X] T015 [US1] Probe after (Copy) -> `probe/result_after.txt`; `-Move` is not offered by Undelete -> `probe/result_move_not_offered.txt`
- [X] T016 [US3] Regression probes of the area with this build: 114 (`undelnames_probe.ps1`, 148's rows), 115 (`undelleft_probe.ps1`), 489 (`undel489_probe.ps1`), 491 (`undel491_probe.ps1`) -> `probe/result_regress_*.txt`; compare with their recorded results
- [X] T017 Negative controls: rule forced TRUE (ESCAPE rows fail), nested Cancel not propagated (cancel rows fail), listing filter off (LIST rows fail) - built in a copy, results in `fix-log.md`

## Phase 6: Polish

- [X] T018 `fix-log.md` complete (measurements, translations, findings fixed on the way, negative controls)

## Dependencies

T002-T004 before T005-T011; T012 before T015; T013 before T014; T015-T017 after the code. US1 and US2 share `CopyFile` / `CopyDir` (one file - no [P]).

## Implementation strategy

MVP = T002-T010 (the escape closed); then the listing, translations and the full verification.

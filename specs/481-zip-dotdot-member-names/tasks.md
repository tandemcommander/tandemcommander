# Tasks: ZIP - a member name never leads outside the target folder

**Input**: `specs/481-zip-dotdot-member-names/` (spec.md, plan.md, research.md, data-model.md,
contracts/zip-member-names.md, quickstart.md)
**Tests**: requested by the spec (FR-009: saltests + hidden-desktop probe with a negative control).

## Phase 1: Setup

- [X] T001 Start `specs/481-zip-dotdot-member-names/fix-log.md` with the measurement at 1a968776 (probe `result_before.txt`: UNP-DOTDOT / COPY-DOTDOT wrote `a\escape1-3.txt` outside the target; ADD-OVER stored `_CON` beside `CON`; the DEL-TWIN FAIL of that run was a probe defect - one member returned as a string - fixed in the probe before the after run)

## Phase 2: Foundational (blocks every story)

- [X] T002 Add `SALZIP_CLEAN_NAME_SIZE`, `SalZipCleanMemberName` (the old ProcessName pass + `SalArcCleanItemPath`, folder mark, scratch at `2*(len+1)`) and `SalZipMemberPathIsSafe` to `src/common/salzipname.h` (contract Z1-Z3; include `salarcname.h`)
- [X] T003 [P] Add `src/saltests/zipname481_tests.inc` (`TestZipNames481`): a verbatim copy of the old pass as reference; hostile corpus (`../../x`, `..\..\x`, `x/../../../y`, `a/./b`, `trail.`, `CON`, `con.txt`, `nul.`, `/`, `./`, `..`, `a/../`, `C:\x`, `\\srv\sh\x`, `a:b`, control characters, leading / trailing spaces, UTF-8 names); folder mark; safety (`SalArcCleanItemPath(out) == out`) and idempotence; random parity with the old pass for safe names; never cut (every kept component present); buffer bound (`outSize` one byte short -> -1; 16,383 `con/` components fit `SALZIP_CLEAN_NAME_SIZE`); `SalZipMemberPathIsSafe` true / false cases; include it from `src/saltests/saltests.cpp` and call it from `main`
- [X] T004 Add `ZIP_NAME_BUFFER_SIZE (3 * MAX_HEADER_SIZE)` to `src/plugins/zip/typecons.h`

## Phase 3: User Story 1 - unpacking never writes outside the target (P1)

**Goal**: no stored name creates a file or folder outside the chosen folder.
**Independent test**: probe rows UNP-DOTDOT, COPY-DOTDOT, UNP-PLAIN.

- [X] T005 [US1] `CZipCommon::ProcessName` in `src/plugins/zip/common.cpp`: after the UTF-8 conversion call `SalZipCleanMemberName` into `outputName`, set `FILE_ATTRIBUTE_DIRECTORY` from `dirMark`; document the buffer contract in `src/plugins/zip/common.h`
- [X] T006 [US1] Every `ProcessName` output buffer to `ZIP_NAME_BUFFER_SIZE`: `src/plugins/zip/list.cpp` (listing `fileInfo.Name`), `src/plugins/zip/extract.cpp` (`FindFile`, `MatchFilesToMask`), `src/plugins/zip/common.cpp` (`MatchFiles`), `src/plugins/zip/del.cpp`, `src/plugins/zip/add.cpp` (`inZip`); check every other use of these buffers (copies by length, no fixed-size assumption)
- [X] T007 [US1] Join check in `CZipUnpack::ExtractSingleFile` (`src/plugins/zip/extract.cpp`): `SalZipMemberPathIsSafe(fileInfo->Name + RootLen + (RootLen ? 1 : 0))` before the join, else `ProcessError(IDS_ERRFORMAT, ...)` with Skip / Skip all / Cancel and nothing written (the skip path as the other refusals of the function)
- [X] T008 [US1] Build (`.\build.cmd`), run saltests, run the probe after (`probe/result_after.txt`)
- [X] T009 [US1] Mutant (one-off, in a worktree copy, not committed): `ProcessName` without the cleaning -> the join check refuses `../../escape1.txt` with "Incorrect data format." and writes nothing outside; record in `fix-log.md`

## Phase 4: User Story 2 - names Windows cannot handle (P2)

**Goal**: `.` components, trailing dots and device names become ordinary names, shown and created alike.
**Independent test**: probe UNP-DOTDOT / COPY-DOTDOT data for `sub\a.txt`, `trail_`, `_CON`, `_con.txt`; no error box.

- [X] T010 [US2] Confirm in the after run that the panel shows the cleaned names (COPY-DOTDOT selects them all) and no error box appears; record in `fix-log.md`

## Phase 5: User Story 3 - delete and add keep identity (P2)

**Goal**: operations address exactly the member the user chose.
**Independent test**: probe rows DEL-CON, DEL-TWIN, ADD-OVER.

- [X] T011 [US3] Review `src/plugins/zip/common.cpp` `MatchFiles` / `BSearchName`, `src/plugins/zip/del.cpp` root count, `src/plugins/zip/add.cpp` matching and `src/plugins/zip/extract.cpp` `FindFile` (F3 / `UnpackOneFile`: the panel's cleaned name against `ProcessName`'s) with cleaned names (folder prefix checks use the same cleaned names on both sides); record the walk-through and the probe rows in `fix-log.md`

## Phase 6: Polish

- [X] T012 [P] Timing (SC-006): `specs/481-zip-dotdot-member-names/probe/timing481.cpp` - old pass vs `SalZipCleanMemberName` over 100,000 names, and opening a 100,000-member archive before / after (median of 5); record in `fix-log.md`
- [X] T013 Encoding guard `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [X] T014 Update `specs/087-7zip-2603-rar/contracts/item-names.md` N4 table with the ZIP sites (pointer to this contract)

## Dependencies

T001 -> T002 -> (T003, T004) -> T005 -> T006 -> T007 -> T008 -> (T009, T010, T011, T012) -> T013 -> T014.
US2 and US3 come with US1's change (same routine); their phases are verification.

## Parallel examples

T003 (tests) and T004 (constant) touch different files; T012 (timing) runs beside T009-T011.

## Implementation strategy

MVP = Phase 1-3 (the security fix). US2 / US3 are verified on the same build.

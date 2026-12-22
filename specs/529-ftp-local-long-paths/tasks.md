# Tasks: Local long paths in the FTP client and long new names in Batch Rename (529)

**Input**: `specs/529-ftp-local-long-paths/` - spec.md, plan.md, research.md (R1-R10), data-model.md,
contracts/registry-values.md, quickstart.md
**Tests**: `saltests` checks of the new pure rule (CLAUDE.md working method) and the GUI probes.

## Phase 1: Setup

- [X] T001 Start `specs/529-ftp-local-long-paths/fix-log.md`: before measurements (FTP probe 5 / 16, Renamer probe 22 / 14 on 9234eae93), the carried 282 state, the maintainer decisions
- [X] T002 Update the probe rows that change meaning in `specs/529-ftp-local-long-paths/probe/ren529_probe.ps1`: deep-guard (now 4,100 levels) expects the walk to list and rename; re-deep keeps "renamed or a box, the program alive"; man-wrap (one real line for two files) expects the "lines must match" refusal - the whole long line renamed is man-long's row

## Phase 2: Foundational (blocking)

- [X] T003 Add `SalPathJoinUnitsU8`, `SalPathJoinFitsU8`, `SalPathNameRoomU8` (R2) to `src/common/salpathfits.h`
- [X] T004 Add `saltests` checks of the three functions (drive, UNC, `\\?\`, trailing backslash, empty folder, surrogate pairs, edges 32,766 / 32,767, names 255 / 256) in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - Download into a deep local folder (P1)

**Goal**: a download writes into a local folder of any length Windows takes. **Independent test**: probe rows `A300/C900/A3000 DOWN`, EDGE-FIT, EDGE-OVER.

- [X] T005 [US1] `CFTPDiskWork::Path` / `Name` heap-owned (ctor, dtor, `SetPathName`), `NameCut` removed, `CFTPFileToClose::FileName` heap in `src/plugins/ftp/operats.h`
- [X] T006 [US1] `InitDiskWork` without cutting, `TooLong` by `SalPathJoinFitsU8`, allocation failure -> `ITEMPR_LOWMEM` in `src/plugins/ftp/operats3.cpp`
- [X] T007 [US1] Disk thread: `CopyFrom` deep copy-in / copy-back without Path/Name; `fullName` / `nameBackup` heap per thread; `CFTPFileToClose` ctor/dtor; `DoCreateDir` / `DoCreateFile` joins and the automatic rename in units (R4) in `src/plugins/ftp/operats5.cpp`
- [X] T008 [US1] `TgtDiskFileName` heap and its too-long test by units in `src/plugins/ftp/datacon.h`, `src/plugins/ftp/datacon1.cpp` (check the caller in `ctrlcon5.cpp`)
- [X] T009 [US1] `SolveErrorOnItem`'s `diskPath` / `diskName` as `CFTPHeapBuf(FTP_MAX_PATH)` in `src/plugins/ftp/operats1.cpp`
- [X] T010 [US1] The explore of a local target folder joins on the heap (`targetPath`) in `src/plugins/ftp/operats6.cpp`

## Phase 4: User Story 2 - Upload and move from a deep local folder (P1)

**Goal**: upload and move read, list and delete local items of any length. **Independent test**: probe rows `UP`, `MOVEUP`.

- [X] T011 [US2] `DoListDirectory` (heap `srcPath`, listed names through `SplWToU8Alloc`, link target by units), `DoDeleteDir`, `DoDeleteFile`, `DoOpenFileForReading` on heap joins in `src/plugins/ftp/operats5.cpp`
- [X] T012 [US2] The explore of a local source folder (`sourcePath`) on the heap in `src/plugins/ftp/operatsa.cpp`
- [X] T013 [US2] Search the FTP plug-in for any remaining local path in a `MAX_PATH` buffer (`operats*.cpp`, `datacon*.cpp`, `ctrlcon*.cpp`) and fix or record each in `fix-log.md`

## Phase 5: User Story 3 - Batch Rename builds long names (P1)

**Goal**: new names of any length Windows takes, in every mode, subfolders, manual lines, regex safe. **Independent test**: `ren529_probe.ps1` rows of 282 + re-deep, man-wrap, man-long.

- [X] T014 [US3] Replace `RenNameFitsPath` / `RenU16Units` with the rules of T003 in `src/plugins/renamer/crenamer.cpp`, `src/plugins/renamer/rendlg2.cpp`, `src/plugins/renamer/preview.cpp`
- [X] T015 [US3] `LoadSubdir` as a loop over a heap stack, no depth guard, a path over the limit -> the existing refusal (R5) in `src/plugins/renamer/rendlg.cpp`
- [X] T016 [US3] `_resetstkoflw()` after the stack-overflow handler in `src/plugins/renamer/regexp.cpp`; `RESubst` returns the error state in `src/plugins/renamer/crenamer.cpp` (R6)
- [X] T017 [US3] Manual mode reads real lines (`CManualLines`, R7) in `src/plugins/renamer/utils.h`, `src/plugins/renamer/utils.cpp`, used by `Validate` / the caret sync / the error cursor in `src/plugins/renamer/rendlg.cpp`, `GetManualModeNewName` in `src/plugins/renamer/rendlg2.cpp`, the preview in `src/plugins/renamer/preview.cpp`

## Phase 6: User Story 4 - Long patterns and a deep panel folder (P2)

**Goal**: patterns up to 32,767 units, stored under the contract; the dialog opens in a long folder. **Independent test**: rows pat-long, pat-replace, root-deep.

- [X] T018 [US4] `CRenamerOptions` pattern fields of `REN_MAX_PATTERN`, `CRenamer::ReplaceWith` and the search's `pattern` buffers on the heap in `src/plugins/renamer/crenamer.h`, `src/plugins/renamer/crenamer.cpp`
- [X] T019 [US4] The fields' limits (`HistoryComboBox` 32,767 units, transfers with `REN_MAX_PATTERN`) in `src/plugins/renamer/dialogs.cpp`, `src/plugins/renamer/rendlg.cpp`
- [X] T020 [US4] Load / save of options and histories per `contracts/registry-values.md` in `src/plugins/renamer/crenamer.cpp`, `src/plugins/renamer/utils.cpp`, `src/plugins/renamer/renamer.cpp`
- [X] T021 [US4] `Root` of `REN_MAX_NAME`, `CRenamer` / preview take it by pointer, the panel-folder check by units in `src/plugins/renamer/rendlg.h`, `src/plugins/renamer/crenamer.h`, `src/plugins/renamer/preview.h`, `src/plugins/renamer/menu.cpp`, `src/plugins/renamer/rendlg.cpp`

## Phase 7: Polish & verification

- [ ] T022 Encoding guard `python tools/check_encoding.py --strict`, path-buffer / plug-in checks of the build, `.\build.cmd`, `saltests`
- [ ] T023 Probes after: `ftp529_probe.ps1` (passive FTP), `ren529_probe.ps1`, regressions of 215 and 199 / 206 / 207 / 209 / 210 / 254; record in `fix-log.md`
- [X] T024 Inbox item for View (F3) of a remote file whose disk-cache copy exceeds 259 bytes (R10, source `leftover:529`)
- [ ] T025 `CHANGELOG.md` entry under `## [Unreleased]`, `specs/FEATURE-HISTORY.md` entry (at close, SKILL step 8)

## Dependencies

T003-T004 before T006-T008, T014, T015. US1 before US2 (same files, `operats5.cpp`). US3 before US4
(`crenamer.*`). Polish last.

## Parallel opportunities

US1/US2 (FTP) and US3/US4 (Renamer) touch disjoint files and can proceed in parallel after Phase 2.

## Implementation strategy

MVP: US1 (download), then US2, US3, US4; one build and the probes after each plug-in.

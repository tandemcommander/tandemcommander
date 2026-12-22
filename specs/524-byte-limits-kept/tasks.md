# Tasks: Path limits counted as Windows counts them (524)

**Input**: `specs/524-byte-limits-kept/` (spec.md, plan.md, research.md, data-model.md, contracts/, quickstart.md)
**Tests**: `saltests` checks for every pure rule; probe rows per area (spec SC-001..SC-005).

## Phase 1: Setup

- [X] T001 Start `specs/524-byte-limits-kept/fix-log.md` with the measurement of step 3 and research R1-R5 (commands and results of `probe/m524.cpp`)
- [X] T002 Write the GUI probe skeleton `specs/524-byte-limits-kept/probe/pr524_probe.ps1` (registry backup/restore, fixture root under `%TEMP%`, folder builder by units with ASCII / accented / CJK / emoji names) in the style of `specs/241-pack-long-nested-folder/probe/pack241_probe.ps1`; run it against the build of `main` (`result_before.txt`)

## Phase 2: Foundational

- [ ] T003 Add targets `SAL_PATHFIT_WORKDIR` and `SAL_PATHFIT_CMDLINE` to `src/common/salpathfits.h`
- [ ] T004 Create `src/common/sallonglimits.h` (external archiver capability by UID, the older copy's 520-byte field rule, working-folder choice helper decision) and add `TestLongLimits524` checks to `src/saltests/saltests.cpp`
- [ ] T005 Add a core helper that picks a working folder for a started program (`SalFitWorkingDirU8`: the folder, else its short form, else refused) in `src/salamdr3.cpp` + declaration in `src/consts.h`

## Phase 3: User Story 1 - Compare Directories (P1)

**Independent test**: probe rows CMP-259, CMP-300, CMP-600 (CJK / emoji, by content and subfolders) complete and mark only the differing file.

- [ ] T006 [US1] Move every path buffer of the folder reader, the recursion and the by-content comparison in `src/mainwnd5.cpp` to heap buffers; "too long" by `SAL_PATHFIT_EXTENDED`
- [ ] T007 [US1] An unreadable folder or file in `src/mainwnd5.cpp` offers Skip / Cancel; Skip continues with the rest
- [ ] T008 [US1] Probe rows CMP-* in `probe/pr524_probe.ps1`

## Phase 4: User Story 2 - `-L/-R/-A` and the hand-over (P1)

**Independent test**: probe rows CMDL-L600, CMDL-HANDOVER-600, CMDL-HANDOVER-SHORT.

- [ ] T009 [US2] Append the long-path fields to `CCommandLineParams`, rename `Reserved1` to `Capabilities` in `src/tasklist.h` per `contracts/command-line-handover.md`
- [ ] T010 [US2] In-process heap paths (`CCommandLinePanelPaths`): parsing in `src/salamdr1.cpp`, use at start-up in `src/mainwnd2.cpp` and in `ApplyCommandLineParams` (`src/mainwnd3.cpp`), the main loop copy in `src/salamdr1.cpp`
- [ ] T011 [US2] Requester and receiver of the hand-over in `src/tasklist.cpp` (capability, mapping, duplicate, refusal for an older receiver with a message)
- [ ] T012 [US2] `-c` refuses a path that does not fit instead of cutting it (`src/salamdr1.cpp`)
- [ ] T013 [US2] Probe rows CMDL-* in `probe/pr524_probe.ps1`

## Phase 5: User Story 3 - Hot paths (P2)

**Independent test**: probe row HOTPATH-600 (assign through the registry, restart, Go to hot path 1).

- [ ] T014 [US3] `src/mainwnd1.cpp` (`SetUnescapedHotPath`, `GetExpandedHotPath`, registry load), `src/fileswn1.cpp`, `src/drivelst.cpp`, `src/salamdr3.cpp`, `src/salamdr1.cpp` (`-aj`): heap buffers, limit = Windows' limit of the expansion
- [ ] T015 [US3] `src/dialogs4.cpp` (hot path page), `src/jumplist.cpp`, `src/cfgimport.cpp`: heap buffers; the jump list leaves out what it cannot take
- [ ] T016 [US3] Probe rows HOTPATH-* in `probe/pr524_probe.ps1`

## Phase 6: User Story 4 - External archivers (P2)

**Independent test**: probe rows ARC7Z-LIST/UNPACK/PACK in a 300-unit CJK folder with 7-Zip configured as an external archiver.

- [ ] T017 [US4] `src/pack3.cpp`, `src/pack.h`: external-archiver name rule by archiver (7-Zip extended, RAR classic units), heap command line checked by `SAL_PATHFIT_CMDLINE`, heap expansion buffer (`SPackExpData::Buffer`, a file name of 255 units), working folder through `SalFitWorkingDirU8`; the archivers' program paths (configuration fields, `PackExpExeName`) held for 259 units of any characters (research R9)
- [ ] T018 [US4] `src/pack1.cpp` (list, unpack, extract one file) and `src/pack2.cpp` (pack, delete): heap temporary folder / list names / current folder; byte checks removed where the buffers grew
- [ ] T019 [US4] Probe rows ARC7Z-* in `probe/pr524_probe.ps1`

## Phase 7: User Story 5 - User Menu (P2)

**Independent test**: probe rows UM-LIST-FIRSTLONG (feature 280's reproduction), UM-INITDIR-258/259, UM-ARGS-CJK.

- [ ] T020 [US5] `src/mainwnd4.cpp`: first item / item folders / initial folder / `ExpandCommand2` file names on the heap; working folder through `SalFitWorkingDirU8`; arguments by units
- [ ] T021 [US5] `src/mainwnd2.cpp` (load of arguments, initial folder, icon), `src/dialogs4.cpp` (edit fields), `src/usermenu.h` + `src/salamdr3.cpp` (icon file heap, short form when > 259 units)
- [ ] T022 [US5] Probe rows UM-* in `probe/pr524_probe.ps1`

## Phase 8: User Story 6 - Copy Selected To (P3)

- [ ] T023 [US6] `src/salamdr3.cpp` `CFileTimeStamps::CopyFilesTo`: shell copy for items that fit, the program's own long-path copy for the rest (folders created, ask before replacing, failure reported)
- [ ] T024 [US6] Release-checklist line (folder browser not drivable on the hidden desktop); a unit-level check of the copy decision in saltests if a pure rule results

## Phase 9: User Story 7 - Rescue path (P3)

- [ ] T025 [US7] `src/cfgdlg.h`, `src/salamdr6.cpp`, `src/consts.h`: heap `IfPathIsInaccessibleGoTo`, `GetIfPathIsInaccessibleGoTo(path, size)`
- [ ] T026 [US7] Callers `src/fileswn2.cpp`, `src/dialogs5.cpp`, `src/mainwnd2.cpp` (load/save), `src/zip.cpp` (plug-in value per research R7)
- [ ] T027 [US7] Probe rows RESCUE-* (feature 386's route) in `probe/pr524_probe.ps1`

## Phase 10: User Story 8 - Shared list edit / archiver auto-configuration (P3)

- [ ] T028 [US8] `src/edtlbwnd.h/.cpp`: buffer 3 x `MAX_PATH`, 259 units; audit every owner (`src/dialogs4.cpp`, `src/dialogs5.cpp`, `src/dialogse.cpp`, `src/dialogsp.cpp`, `src/finddlg2.cpp`, `src/packac.cpp`)
- [ ] T029 [US8] `src/packac.cpp`: copy with the real size, `Cut` when it does not fit
- [ ] T030 [US8] Probe rows EDTLB-259B, EDTLB-259CJK in `probe/pr524_probe.ps1`

## Phase 11: Polish

- [ ] T031 Encoding guard, build (`build.cmd`, `full` if strings changed), saltests, the probe after (`result_after.txt`)
- [ ] T032 Translations (stop-rules §2.13) if a UI string was added
- [ ] T033 Inbox item: measure RAR's console program at 259/260 units and long paths (leftover:524)
- [ ] T034 Records: fix-log, FEATURE-HISTORY, CHANGELOG, closing report

## Dependencies

Phase 2 before every story. Stories are independent of each other (different files), except that
`src/salamdr3.cpp`, `src/mainwnd2.cpp` and `src/dialogs4.cpp` are touched by several - do them in order.
MVP: US1 + US2.

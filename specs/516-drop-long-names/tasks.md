# Tasks: Drop and paste of files - long names safe, no code-page fallbacks

**Input**: `specs/516-drop-long-names/` (spec.md, plan.md, research.md, data-model.md,
contracts/drop-path-reader.md, quickstart.md)

**Tests**: requested by the spec (FR-009): `saltests` checks for the pure reader, written with it.

## Phase 1: Setup

- [X] T001 Start `specs/516-drop-long-names/fix-log.md` with the measurement at eb5178e6a (the four cases of `%TEMP%\tc516m\measure.cpp`, its output) and the decisions of the spec

## Phase 2: Foundational (blocks every story)

- [X] T002 Declare `SAL_DROPPATH_*`, `SalDropFilesFirstPathU8` and `SalEditInsertFits` in `src/common/salclip.h` per `contracts/drop-path-reader.md`
- [X] T003 Implement both in `src/common/salclip.cpp` (validate the whole block with `SalScanDropFiles`, `pFiles >= sizeof(DROPFILES)`, wide / narrow with `MB_ERR_INVALID_CHARS`, the 32,767-unit limit, `SalWToU8Alloc`)
- [X] T004 `saltests` checks in `src/saltests/saltests.cpp`: wide 300 units whole; `C:\T\` + 87 x U+4E2D exact UTF-8; narrow 1252 (`voilà`) and 932 decoding; narrow 400 bytes whole; invalid narrow bytes in 932 → BADTEXT; 32,766 units OK / 32,767 TOOLONG; malformed: block shorter than header, `pFiles` past the block, `pFiles` into the header, first name without terminator, missing list end; empty list → NONE; count of 1 and 3; lone surrogate kept (WTF-8); `SalEditInsertFits` boundaries and overflow
- [X] T005 Add `SalGetDropFirstPathU8(IDataObject*, char**, int*)` (GetData CF_HDROP + GlobalSize + the reader, `CP_ACP`) to `src/shellib.cpp` / `src/shellib.h`

## Phase 3: User Story 1 - user menu bar (P1)

**Independent test**: reader checks of T004; person: drag the files of quickstart step 5.

- [X] T006 [US1] `GetPathFromDataObject` returns a heap path + `tooLong` through `SalGetDropFirstPathU8` (exactly one file, `FileExists`) in `src/toolbar5.cpp`
- [X] T007 [US1] `DragEnter` / `DragOver` / `Drop`: no `char[MAX_PATH]` for the dropped path; `Drop` builds the name part and the `$`-doubled command on the heap; too long → `IDS_TOOLONGPATH` message in `src/toolbar5.cpp`
- [X] T008 [US1] FR-004a: `HitTest`'s expanded name and `DropTargetFileName` are heap buffers of `SAL_MAX_PATH_UTF8` owned by `CUMDropTarget` (allocated once) in `src/toolbar5.cpp`

## Phase 4: User Story 2 - command line (P1)

- [X] T009 [US2] `GetNameFromDataObject` returns a heap path + `tooLong`; the private real-path format: plug-in FS path keeps its `MAX_PATH`-after-name contract in a `2 * MAX_PATH` heap copy, an archive path is taken whole below 32,767 UTF-16 units; `CF_HDROP` through `SalGetDropFirstPathU8` in `src/editwnd.cpp`
- [X] T010 [US2] `Drop`: too long → message; no code-page fallback when converting to UTF-16; `InsertText` refuses a path that does not fit the field's limit (`SalEditInsertFits`, `EM_GETLIMITTEXT`) with a message instead of letting the edit cut it, in `src/editwnd.cpp`

## Phase 5: User Story 3 - viewer (P1)

- [X] T011 [US3] `WM_DROPFILES`: length query, heap buffer, whole name, no `DragQueryFile` (A); too long → message; `SalGetFullName` in a `CSalMaxPathBuffer` in `src/viewer3.cpp`

## Phase 6: User Story 4 - paste / drop into a folder (P2)

- [X] T012 [US4] `CCopyMoveRecord`: `Failed` member in `src/shellib.h`; `AllocChars` without code-page / raw-byte fallbacks, comment on what fails in `src/shellib.cpp`
- [X] T013 [US4] `ProcessClipboardData`: a `Failed` record refuses the whole operation (both loops) in `src/shellib.cpp`

## Phase 7: User Story 5 - directory line (P3)

- [X] T014 [US5] `CTextDropTarget::Buffer` becomes a heap `SAL_MAX_PATH_UTF8` buffer; every `_countof(Buffer)` updated; `GetDirFromDataObject` uses `SalGetDropFirstPathU8` (no code-page fallback) in `src/stswnd.cpp`

## Phase 8: Polish

- [X] T015 `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`
- [X] T016 `.\build.cmd` → `BUILD SUCCEEDED`; `saltests` → `0 failed`
- [X] T017 Repeat the measurement against the new reader (`%TEMP%\tc516m\measure_after.cpp` linking `src/common/salclip.cpp`) and record before / after in `fix-log.md`
- [X] T018 Record the person checks (quickstart step 5) as NOT DRIVEN in `fix-log.md`

## Phase 9: Review findings

- [X] T019 [US1] Review 2 (MUST M2, the binding decision on lengths): the user menu keeps a dropped item's name and command whole - `SalUMItemTextFits` (UTF-16 units) in `src/common/salclip.*`; the registry load (`src/mainwnd2.cpp`, `USRMNU_TEXT_SIZE` in `src/usermenu.h`), the configuration page's check, limit and list text (`src/dialogs4.cpp`), the run (`ExpandCommand2` and the command line in `src/mainwnd4.cpp`, `CheckIfCanBeExecuted` in units), the icon (`src/salamdr3.cpp`), the tooltip and the button text (`src/toolbar5.cpp`), the settings import (`src/common/salcfgimport.h`, `src/cfgimport.cpp`); saltests rows and a negative control

## Dependencies

T001 → T002 → T003 → T004 → T005 → (US1 T006-T008, US2 T009-T010, US5 T014 use T005; US3 T011 and US4 T012-T013 are independent of T005) → T015-T018.

## Parallel opportunities

US3 (`viewer3.cpp`) and US4 (`shellib.cpp` record) can be done alongside US1 / US2 (different files).

## Implementation strategy

MVP = Phase 2 + US1 (the stack overwrite). Then US2, US3, US4, US5; one build and test round at the end of each.

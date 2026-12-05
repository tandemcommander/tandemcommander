# Tasks: The modern Windows folder picker; Change Directory without its hint link

**Input**: `specs/453-modern-folder-picker/` (plan.md, spec.md, research.md, data-model.md,
contracts/folder-picker.md, quickstart.md)
**Tests**: requested by the spec (SC-001 probe, SC-003 saltests with a negative control).

## Phase 1: Setup

- [X] T001 Start `specs/453-modern-folder-picker/fix-log.md` with the measurement before (probe `result_before.txt` at `c9571a26`, 7 FAIL) and the maintainer decisions

## Phase 2: Foundational (blocks US1 and US3)

- [X] T002 Create `src/common/salfolderpick.h`: `SalFolderPickStartW`, `SalFolderPickParentW` (pure, data-model.md) and `SalPickFolderW` (IFileOpenDialog, contracts/folder-picker.md); UTF-8-BOM, SPDX header, English comments
- [X] T003 Add `TestFolderPick453` to `src/saltests/saltests.cpp` (include `salfolderpick.h`): drive / root / UNC / `\\?\` / `\\?\UNC\` / slashes / trailing separators / relative / URL / server without share / empty / too small buffer; parent walk to the root for drive and UNC; call it from `main`
- [X] T004 Negative control: break the rule on purpose (e.g. accept a relative path), run saltests, record the failing checks in `fix-log.md`, restore

## Phase 3: User Story 1 - Browse from Change Directory with the modern picker (P1)

**Goal**: the core's `GetTargetDirectory` shows the modern picker with a correct title in the given folder.
**Independent test**: probe rows `cd-title-cs`, `cd-child`, `cd-missing`, `cd-cancel`.

- [X] T005 [US1] Rewrite `GetTargetDirectoryAux` in `src/shellib.cpp` on `SalPickFolderW` (title / initDir UTF-8 -> UTF-16, result UTF-16 -> UTF-8 into `MAX_PATH`, too long -> `*tooLong`, network -> `network = TRUE`, `__try` kept); remove `DirectoryBrowse` and `CBrowseData`; keep `SalSHGetPathFromIDListU8` only if still used
- [X] T006 [US1] Update the comment of `GetTargetDirectory` in `src/shellib.h` / `src/shellib.cpp` (UTF-8 title and start folder; comment and centre window ignored)
- [X] T007 [US1] Core callers pass UTF-8 titles: `LoadStr` -> `LoadStrU8` for the title (and comment) in `src/dialogs2.cpp`, `src/dialogs5.cpp`, `src/execute.cpp`, `src/fileswn0.cpp`, `src/fileswn3.cpp`, `src/finddlg1.cpp`, `src/salamdr3.cpp` (2 sites), `src/toolbar6.cpp`

## Phase 4: User Story 2 - Change Directory without the hint link (P1)

**Independent test**: probe row `cd-hint`.

- [X] T008 [P] [US2] Remove the `CHyperLink` on `IDC_CHANGEDIR_HINT` from `CChangeDirDlg::DialogProc` in `src/dialogs3.cpp`
- [X] T009 [P] [US2] Remove the `RTEXT "path hints"` control from `IDD_CHANGEDIR` in `src/lang/lang.rc` and `IDC_CHANGEDIR_HINT` from `src/lang/lang.rh`
- [X] T010 [P] [US2] Remove `IDS_CHANGEDIR_HINT` from `src/lang/texts.rc2` and `src/texts.rh2`

## Phase 5: User Story 3 - The same picker everywhere (P2)

**Independent test**: probe rows `drv-browse`, `cd-long`; plug-in builds.

- [X] T011 [US3] `CSalamanderGeneral::GetTargetDirectory` in `src/zip.cpp`: convert the plug-in's title and initDir with `SalLegacyToU8Alloc` before calling the core; result to the code page as before
- [X] T012 [US3] Rewrite `SplBrowseForFolderU8` (wide overload) in `src/plugins/shared/splfiledlg.h` on `SalPickFolderW` (include `../../common/salfolderpick.h`); keep NetHood resolution and the too-long message; `onlyNet` -> `network = TRUE` (FR-008); remove `SplFileDlgDetail::CBrowseData` / `BrowseCallback`; update its comment
- [X] T013 [US3] Update the `GetTargetDirectory` comment in `src/plugins/shared/spl_gen.h` (comment / centre window ignored; the modern picker) - comment only, no ABI change

## Phase 6: Polish & cross-cutting

- [X] T014 Translations of module `salamand` (stop-rules §2.13): export, dry run (0 new gaps expected: only removals), merge, `slt --verify`, record in `fix-log.md`
- [X] T015 `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [X] T016 `.\build.cmd full` -> BUILD SUCCEEDED (core, plug-ins PictView / UnCAB / Undelete / FTP, language modules)
- [X] T017 `saltests` -> 0 failed
- [X] T018 Move the probe to its final place (`specs/453-modern-folder-picker/probe/`), run it after: 7 PASS, `result_after.txt`
- [X] T019 Check the manual (`help/`) for the hint link or the old Browse dialog; update if described
- [X] T020 Record everything in `fix-log.md` (after measurements, translations, person checks)

## Dependencies

T002 -> T003 -> T004; T002 -> T005 -> T006/T007; T002 -> T012; T005 -> T011; US2 (T008-T010)
independent; T014 after T009/T010; T016-T018 after all code.

## Parallel examples

- T008, T009, T010 (different files) together.
- T007's call sites are independent edits.

## Implementation strategy

MVP = US1 + US2 (the maintainer's report), then US3 (the remaining routes share the same code,
so they come almost for free), then polish.

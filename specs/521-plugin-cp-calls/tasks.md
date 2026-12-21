# Tasks: The compiler refuses code-page Windows file calls in the plug-ins

**Input**: `specs/521-plugin-cp-calls/` (spec.md, plan.md, research.md, quickstart.md)

## Phase 1: Setup

- [ ] T001 Include `salnocpcalls.h` last in the `precomp.h` of the 21 shipped plug-ins (`src/plugins/<name>/precomp.h`, `diskmap/DiskMapPlugin/precomp.h`, `undelete/library/precomp.h`) and record the compiler's first count in `specs/521-plugin-cp-calls/fix-log.md`

## Phase 2: Foundational

- [ ] T002 Mark the Debug handle tracker's twins of the code-page functions in `src/plugins/shared/mhandles.cpp` / `mhandles.h` (as `src/common/handles.cpp`)
- [ ] T003 Convert or mark the shared plug-in code sites (`src/plugins/shared/*.cpp|*.h`, `src/plugins/shared/lukas/*`)
- [ ] T004 Fix the sites in headers of the precompiled headers (`src/plugins/undelete/library/os.h`, `src/plugins/diskmap/DiskMap/GUI.*.h`, `src/plugins/dbviewer/parser.h`, `src/plugins/undelete/undelete.h`) and re-compile to find the sites they hid

## Phase 3: User Story 1 - a new code-page call in a plug-in cannot be built (P1)

Independent test: an added call in a shipped plug-in fails with C4995 (negative control).

- [ ] T005 [US1] Include the guard in sources of guarded projects compiled without the precompiled header: `src/plugins/mdview/remotefetch.cpp`, `src/plugins/filecomp/fcremote/*.cpp` (+ `src/plugins/shared/lukas/messages.cpp` as compiled in `fcremote`), `src/plugins/gitclient/askpass/tcgitaskpass.cpp`
- [ ] T006 [US1] Include the guard last in `src/shellext/precomp.h` (C); build `src/vcxproj/shellext/salextx64.vcxproj` directly with a scratch `OPENSAL_BUILD_DIR`; convert or mark its sites
- [ ] T007 [US1] Extend `tools/check_cp_calls.py`: guarded plug-in / helper / shell-extension sources and headers get the full scan; project checks (PCH includes the guard last, opt-out sources include it, no C4995 off switch in plug-in projects); report of off plug-ins and unbuilt projects; `--list` covers them; `--self-test` fixtures for the new rules
- [ ] T008 [US1] Extend `--negative-control` in `tools/check_cp_calls.py` to a shipped plug-in (Checksum) from its recorded compile, Debug and Release

## Phase 4: User Story 2 - plug-in places that pass a user's name work with every name (P2)

Independent test: GUI probe with names outside the code page; the compiler list is empty.

- [ ] T009 [P] [US2] FTP sites (`src/plugins/ftp/*.cpp`)
- [ ] T010 [P] [US2] Undelete sites (`src/plugins/undelete/*.cpp`, `library/*`)
- [ ] T011 [P] [US2] DB Viewer sites (`src/plugins/dbviewer/*`)
- [ ] T012 [P] [US2] PictView sites (`src/plugins/pictview/*`)
- [ ] T013 [P] [US2] Renamer sites (`src/plugins/renamer/*`)
- [ ] T014 [P] [US2] Registry Editor sites (`src/plugins/regedt/*`)
- [ ] T015 [P] [US2] ZIP sites (`src/plugins/zip/*`)
- [ ] T016 [P] [US2] Checksum, CodeView, Disk Map, MD View, Portables, File Comparator, Folders, 7-Zip, Git Client, PE Viewer, SFTP, UnISO sites
- [ ] T017 [US2] Build Debug and Release (`build.cmd`, `build.cmd full release`) to 0 C4995; record the after count in `fix-log.md`; every ASCII-only conversion keeps its argument (FR-008)
- [ ] T018 [US2] GUI probe `specs/521-plugin-cp-calls/probe/` for converted places with a visible effect on names outside the code page (hidden desktop, registry backup / restore)

## Phase 5: User Story 3 - the exceptions are known and justified (P3)

- [ ] T019 [US3] `python tools/check_cp_calls.py --list` lists every plug-in exception with a reason; record the list in `fix-log.md`; Inbox items for severity >= 6 places that stay marked

## Phase 6: Polish

- [ ] T020 Update `src/common/salnocpcalls.h` comment, `CLAUDE.md` (520 line), `architecture/08-code-standards.md`
- [ ] T021 Encoding guard, `build.cmd full`, `saltests`, negative control (Debug, Release); `fix-log.md` before / after

## Dependencies

T001 -> T002-T004 -> US1 (T005-T008) and US2 (T009-T018) -> US3 (T019) -> Polish. Plug-in tasks
T009-T016 touch separate folders and run in parallel once the shared code (T002-T004) compiles.

## Implementation strategy

MVP = T001-T008 (the guard and its check). Then the plug-ins one by one (US2), then the list (US3).

# Tasks: Plug-ins act on exactly the chosen item when a name ends with a dot or a space

**Input**: `/specs/545-plugin-exact-names/` - spec.md, plan.md, research.md, contracts/plain-path-mark.md, quickstart.md

**Tests**: `saltests` for the pure rules, the self-test of the check, a Windows Sandbox probe on the builds before and after.

## Phase 1: Setup

- [X] T001 Release build of the tree before the fix in `D:\tc545\before` (for the probe)
- [X] T002 Start `specs/545-plugin-exact-names/fix-log.md` with the measurements of the shell, Git and the Windows calls

## Phase 2: Foundational

**Blocks every story.**

- [X] T003 Wide variants of the rule in `src/common/salexactpath.h` (`SalPathWin32AltersW`, exact wide form) and their checks in saltests
- [X] T004 First version of `tools/check_plain_paths.py` (scan, `--list`, `--self-test`, `--help`): it finds every place of FR-006

## Phase 3: User Story 1 - PictView (P1)

**Goal**: Delete and Copy To act on exactly the shown picture. **Independent test**: the pair `dir.\photo.png` / `dir\photo.png` and a control.

- [X] T005 [US1] Delete: question and exact delete of an altered name, Recycle Bin for the others, in `src/plugins/pictview/render1.cpp`
- [X] T006 [US1] Copy To: exact source and target, question before replacing, in `src/plugins/pictview/render1.cpp` and `dialogs.cpp`
- [X] T007 [US1] The other places of PictView (image library path, thumbnails, first folder of the dialogs) in `src/plugins/pictview/`
- [X] T008 [US1] New texts in `src/plugins/pictview/lang/`

## Phase 4: User Story 2 - Git Client (P1)

**Goal**: no command touches the neighbour. **Independent test**: a repository with `twin.` / `twin`, `dir.\x` / `dir\x` and a control.

- [X] T009 [US2] Pure rules in `src/common/salgitrules.h`: which step touches the work tree by name; an altered name in Git's listing; checks in saltests
- [X] T010 [US2] Guard where Git is started and where jobs run, in `src/plugins/gitclient/gcprocess.cpp` and `gcops.cpp`: altered names, sweeps, altered work folder
- [X] T011 [US2] Discard and Remove: altered items asked about and deleted exactly, others to the Recycle Bin, in `src/plugins/gitclient/gccommands.cpp`
- [X] T012 [US2] Every file call of the Git Client takes the exact form (`src/plugins/gitclient/*.cpp`)
- [X] T013 [US2] Open, create and clone refuse a folder with an altered name (`gcgit.cpp`, `gcdialogs.cpp`, `gcframe.cpp`)
- [X] T014 [US2] New texts in `src/plugins/gitclient/lang/`

## Phase 5: User Story 3 - the other shipped plug-ins (P2)

**Goal**: every place is exact, refused or marked. **Independent test**: the probe rows of each corrected place.

- [X] T015 [P] [US3] Disk Map: menus, default command, icons, free space (`src/plugins/diskmap/`)
- [X] T016 [P] [US3] Renamer and Registry Editor: command shell, export, editor (`src/plugins/renamer/`, `src/plugins/regedt/`)
- [X] T017 [P] [US3] Checksum, Undelete, SFTP (`src/plugins/checksum/`, `undelete/`, `sftp/`)
- [X] T018 [P] [US3] ZIP and the other archivers (`src/plugins/zip/`, `7zip/`, `tar/`, `uncab/`, `uniso/`)
- [X] T019 [P] [US3] Shared helpers, helper programs and shell extension (`src/plugins/shared/`, `src/shellext/`)
- [X] T020 [US3] Every remaining place the check lists, in the other shipped plug-ins; other defects met in the code gone through (FR-011) are corrected with it and recorded in fix-log

## Phase 6: User Story 4 - the mistake cannot come back (P2)

**Goal**: a new plain path fails the build. **Independent test**: an added call in several plug-ins.

- [X] T021 [US4] Marks with reasons; `tools/check_plain_paths.py` prints TOTAL: 0; the check runs in `build.cmd`; `README.md` and `tools/README.md` name it
- [X] T022 [US4] Negative control: a call added to each shipped plug-in is refused (fix-log)
- [X] T023 [US4] The list of FR-006 in `specs/545-plugin-exact-names/places.md`

## Phase 7: Polish

- [X] T024 Translations of the new texts (`translations/<language>/<module>.slt`, two-stage refresh)
- [X] T025 Probe `specs/545-plugin-exact-names/probe/exact545_sbx.ps1` in Windows Sandbox on the builds before and after
- [X] T026 `build.cmd full`, saltests, `check_encoding.py --strict`; results in fix-log
- [X] T027 A second opinion of an outside helper on the diff, findings checked
- [X] T028 `CHANGELOG.md` (*Unreleased*), `specs/FEATURE-HISTORY.md`, a line in `CLAUDE.md` for the new check

## Dependencies

- T003, T004 before all stories. US1, US2 and US3 do not depend on each other. US4 needs US1-US3 (TOTAL: 0). T024 needs all texts; T025 needs a Release build of the result.

## Parallel example

T015 to T019 touch different folders and can be done in any order.

## Strategy

US1 and US2 first (data loss), then US3 along the list of the check, then the check goes into the build.

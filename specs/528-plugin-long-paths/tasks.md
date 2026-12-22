# Tasks: Plug-in file systems and archives work with paths longer than 259 bytes

**Input**: `specs/528-plugin-long-paths/` (spec, plan, research, data-model, contracts/plugin-api-113.md)

## Phase 1: Setup

- [X] T001 Measure before the change: probes 494 DEEP, 380 LONG/CJK, `probe/arc528_probe.ps1`; results in `fix-log.md`
- [X] T002 Keep the 112 build outside the tree as the old plug-in control; contract `contracts/plugin-api-113.md` reviewed twice

## Phase 2: Foundational (blocks every story)

- [X] T003 Pure rules in `src/common/salfspathfits.h` (whole path, user part, old limits) and `src/common/sallistingname.h` (listing limit, folders, depth); checks in `src/saltests/saltests.cpp`
- [X] T004 Interface 113 in `src/plugins/shared/spl_fs.h`, `spl_arc.h`, `spl_com.h`, `spl_gen.h`, `spl_vers.h` exactly as the contract
- [X] T005 Limits of a plug-in read once after loading and kept in `CPluginData`; wrappers in `src/plugins.h`, `src/plugins1.cpp` choose the method, judge every path by the receiver (contract, section 1)

## Phase 3: User Story 1 - deep folders in archives (P1)

**Independent test**: `probe/arc528_probe.ps1` all rows PASS.

- [X] T006 [US1] Listing: limit per object, inherited, whole path checked first, `GetLastError`, heap paths, loops instead of recursion along a path, depth measured; `src/zip.h`, `src/zip.cpp`
- [X] T007 [US1] Enumeration `_PanelSalEnumSelection`: limit from the receiving plug-in, heap texts; `src/fileswnd.h`, `src/fileswn7.cpp`, callers in `src/fileswn8.cpp`, `src/fileswna.cpp`, `src/salshlib.cpp`, `src/zip.cpp`
- [X] T008 [US1] Panels in an archive: change of path, typed path, F5 target, drag and clipboard, history, file viewing; `src/fileswn2.cpp`, `src/fileswn8.cpp`, `src/shellsup.cpp`, `src/salshlib.*`, `src/salamdr5.cpp`; archive root judged by the receiver in `src/plugins1.cpp`, `src/pack1.cpp`, `src/pack2.cpp`
- [X] T009 [P] [US1] ZIP declares and works: `src/plugins/zip/`
- [X] T010 [P] [US1] 7-Zip: `src/plugins/7zip/`
- [X] T011 [P] [US1] TAR and CAB: `src/plugins/tar/`, `src/plugins/uncab/`
- [X] T012 [P] [US1] Disc images: `src/plugins/uniso/`
- [X] T013 [US1] Run `probe/arc528_probe.ps1` and a hostile archive (depth at, over and far over the limit)

## Phase 4: User Story 3 - registry keys without boxes (P1)

**Independent test**: probe 494 DEEP 0 boxes; probe 380 LONG, CJK open.

- [X] T014 [US3] Program: file system paths in heap buffers with their size in `src/fileswn0.cpp`, `fileswn1.cpp`, `fileswn2.cpp`, `fileswn3.cpp`, `fileswn5.cpp`, `fileswn8.cpp`, `fileswn9.cpp`, `fileswna.cpp`, `fileswnb.cpp`, `mainwnd1.cpp`, `mainwnd3.cpp`, `mainwnd4.cpp`, `paneltabs.cpp`, `editwnd.cpp`, `stswnd.cpp`, `shellsup.cpp`, `salshlib.*`, `zip.cpp`, `dialogs6.cpp`, `bugreprt.cpp`, `salamdr3.cpp`, `salamdr5.cpp`; the name for the focus whole or not used; a history item too long to be read back is not saved (FR-011)
- [X] T015 [US3] Registry Editor: `src/plugins/regedt/`
- [X] T016 [US3] Probe of the focus name: `probe/focus528_probe.ps1` (two values sharing their first 259 bytes)
- [X] T017 [US3] Run probes 494, 380 and the regression probes of the Registry Editor

## Phase 5: User Story 2 - deep folders of a server (P1)

**Independent test**: a folder 600 characters deep on a local SFTP and FTP server.

- [X] T018 [P] [US2] SFTP: `src/plugins/sftp/`
- [X] T019 [P] [US2] FTP: `src/plugins/ftp/`
- [X] T020 [P] [US2] Portables, undelete, folders: `src/plugins/portables/`, `src/plugins/undelete/`, `src/plugins/folders/` (declared only when every user part buffer is converted)
- [X] T021 [US2] Probe `probe/srv528_probe.ps1` (SFTP and FTP, passive mode, no listening socket)

## Phase 6: User Story 4 - older plug-ins (P1)

**Independent test**: the 112 `regedt.spl` and `zip.spl` in the new program.

- [X] T022 [US4] `probe/old528_probe.ps1`: 112 plug-ins load and answer as before; a longer path is refused with the message

## Phase 7: Polish

- [X] T023 The sample shows the declaration: `src/plugins/demoplug/`; it and the switched-off plug-ins that compile here build
- [X] T024 `tools/path_buffers.tsv` without the converted buffers; `architecture/06-plugin-architecture.md`; `tools/check_plugin_services.py` if it lists versions
- [X] T025 All checks of `quickstart.md`, regression probes of the touched areas, performance of a large archive; results in `fix-log.md`

## Dependencies

T003 -> T004 -> T005 -> everything. T006, T007 -> T008 -> T013; T009-T012 need T004 and T006. T014 -> T015-T021. T022 last.
Parallel: T009-T012; T018-T020 (each its own plug-in folder, no build of its own while another builds).

## Implementation strategy

First the interface and the archives (story 1, usable alone), then the program's file system paths with the Registry Editor, then servers,
then the old plug-in proof. One commit per part.

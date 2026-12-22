# Tasks: Plug-in services get UTF-8 or wide variants beside the code-page ones

**Input**: `specs/527-plugin-utf8-services/` (plan, research, data-model, contracts, quickstart)

## Phase 1: Setup

- [X] T001 Measure the old services with a plug-in built for interface 111, three languages (`probe/svcprobe.cpp`, `probe/before/`)
- [X] T002 Inventory of the encoding of every service with a text (`service-encodings.tsv`)
- [X] T003 Independent review of `contracts/plugin-api-112.md`, findings worked in, before any code

## Phase 2: Foundational (the program's side; blocks all stories)

- [X] T004 `src/common/salconvname.h`: UTF-8 names of conversion tables, comparison, stored spellings; checks in `src/saltests` (`TestConvName527`)
- [X] T005 `src/plugins/shared/spl_gen.h`, `spl_gui.h`, `spl_vers.h`: new services appended, version 112
- [X] T006 `src/codetbl.cpp/.h`: UTF-8 names, lookup, recognition
- [X] T007 `src/salamdr4.cpp`, `salamdr6.cpp`, `consts.h`: sizes, times and counts composed whole; old functions untouched in result
- [X] T008 `src/zip.cpp`, `src/plugins.h`, `src/plugins1.cpp`, `src/plugins2.cpp`: the methods; module list, commands, error texts, hot keys, folder picker, regular-expression error
- [X] T009 `src/gui.cpp/.h`: progress bar with a UTF-8 text
- [X] T010 `probe/svcnew.inc`: every new service called - right text, exact fit, one byte less, NULL, aliasing, other thread

## Phase 3: User Story 3 - older plug-ins work as before (P1)

- [X] T011 [US3] `svcold.spl` (never rebuilt) in the new program, three languages: `svc_probe.py compare` with `probe/before/` gives 0 different

## Phase 4: User Stories 1 and 2 - right texts, the picked folder (P1)

Each plug-in is one commit with its own check with letters outside the code page.

- [X] T012 [US2] FTP `src/plugins/ftp/dialogs8.cpp`: target folder by `GetTargetDirectoryU8`, as long as Windows allows
- [X] T013 [US1] FTP `dialogs2.cpp`, `dialogs5.cpp`, `dialogs6.cpp`, `operats1.cpp`, `operats3.cpp`, `operatsb.cpp`, `fs3.cpp`, `fs4.cpp`, `parser3.cpp`: sizes, times, menus, progress word
- [X] T014 [P] [US1] DB Viewer `src/plugins/dbviewer/`: sizes (`fieldlen.h` removed), conversion names, regular-expression error, clipboard
- [X] T015 [P] [US1] File Comparator `src/plugins/filecomp/`, `src/plugins/shared/lukas/`: conversion names, clipboard, file dialog
- [X] T016 [P] [US1] Registry Editor `src/plugins/regedt/`: menus, file dialog, regular-expression error
- [X] T017 [P] [US1] Code Viewer `src/plugins/codeview/`: conversion names without its own conversions
- [X] T018 [P] [US1] Undelete, SFTP, Batch Renamer, Checksum, PictView, UnCAB, ZIP: the remaining calls
- [X] T019 [P] [US1] Off and sample plug-ins: automation, checkver, demoplug, mmviewer, unmime, unrar; those that build are compiled once
- [X] T020 [US1] GUI checks of the shipped plug-ins with patched languages (`probe/`)

## Phase 5: User Story 4 - the encoding of every text is known (P2)

- [X] T021 [US4] SDK headers `src/plugins/shared/spl_*.h`: encoding at every service with a text; old ones marked with their replacement
- [X] T022 [US4] `tools/check_plugin_services.py` with self-test and `--help`, run by `build.cmd`; negative control
- [X] T023 [US4] `architecture/06-plugin-architecture.md`: interface 112

## Phase 6: Polish

- [X] T024 Encoding guard, builds (normal and portable), `saltests`, all probes; results in `fix-log.md`
- [X] T025 Backlog item for the captions and column names taken only in the code page
- [X] T026 Independent review of the whole feature; findings worked in

## Dependencies

T003 -> T004-T010 -> T011 -> T012-T019 -> T020 -> T022 -> T024 -> T026. T021 and T023 after T005.

## Parallel work

T014-T019 touch different folders.

## Strategy

The program's side with the proof for old plug-ins first (T004-T011), then plug-in after plug-in, FTP first.

# Tasks: Window-text reads whole or refused under every code page

**Input**: `specs/465-window-text-reads/` (spec.md, plan.md, research.md, contracts/window-text-read.md)
**Tests**: requested by the spec (FR-007 saltests, FR-009 probe).

Each site changed is recorded in `fix-log.md` *Sites* (file:line, class, change).

## Phase 1: Setup

- [X] T001 Record the measurement before (plain 8/0, UTF-8 copy 6/4) and the inventory in specs/465-window-text-reads/fix-log.md

## Phase 2: Foundational (the shared rule)

- [X] T002 Write the header-only rule `SalWToCpBuf`, `SalGetWindowTextCp`, `SalGetDlgItemTextCp`, `SalWindowTextFitsCp` in src/common/salwintext.h (contract contracts/window-text-read.md)
- [X] T003 Add saltests checks of `SalWToCpBuf` (code pages 1250, 932, 65001: whole, exact fit, one byte over, whole-character cut, surrogate pair, lone surrogate, empty, bufSize 0/1) and of `SalGetWindowTextCp` against a real hidden EDIT window compared with `GetWindowTextA` for texts that fit, in src/saltests (new test file registered in its project)
- [X] T004 Remove the code-page fallbacks without memory: `SalGetWindowTextU8` and `CTransferInfo::EditLine(char*)` in src/common/winlib.cpp, `CTransferInfo::EditLine(char*)` in src/plugins/shared/winliblt.cpp (empty + refused, never an A read)

## Phase 3: User Story 1 - the Master Password (P1)

**Independent test**: probe rows `mp-*` on the plain exe and the UTF-8 copy.

- [X] T005 [US1] Read all ten password fields through `SalGetDlgItemTextCp(..., SAL_AES_MAX_PWD_LENGTH, &whole)`, wipe the buffers, limit the new / retype fields to 127 units, refuse a new password that is not whole, in src/pwdmngr.cpp
- [X] T006 [US1] Add `IDS_MASTERPASSWORD_TOOLONG` in a free slot of an existing bundle in src/lang/texts.rc2 and src/lang/lang.rh
- [X] T007 [US1] Run the probe rows `mp-*` (plain + UTF-8 copy) and record them in specs/465-window-text-reads/fix-log.md

## Phase 4: User Story 2 - typed values whole or refused (P1)

**Independent test**: probe field rows on the UTF-8 copy; saltests.

- [X] T008 [US2] Numeric `EditLine` reads (double / int / __int64) whole, not whole = invalid number, in src/common/winlib.cpp
- [X] T009 [P] [US2] Numeric `EditLine` reads (double / int) whole in src/plugins/shared/winliblt.cpp
- [X] T010 [US2] Packer / unpacker / external archiver pages: code-page reads through `SalGetWindowTextCp`, the 1047 copy whole, refusal of a field that is not whole where the page validates, in src/dialogsp.cpp
- [X] T011 [P] [US2] Info-line template (`dialogs5.cpp` Validate), size-results cluster combo (`dialogs2.cpp`), speed limits (`dialogs.cpp`, `dialogs3.cpp`), drive-info caption and pack-dialog fallback (`dialogs3.cpp`), quick rename fallback (src/fileswn5.cpp), filter size field (src/filter.cpp) - wide / whole reads
- [X] T012 [P] [US2] FTP: `CheckboxEditLine` (dialogs1), parsing-rules edits (dialogs3), server type column (dialogs4), test-parser listings (dialogs4), LIST command and browse (dialogs8), proxy script (dialogs8), chmod fields (dialogs4, dialogs7) in src/plugins/ftp/
- [X] T013 [P] [US2] ZIP: volume size (dialogs.cpp), SFX target dir / command / texts (dialogs2.cpp), comment (dialogs3.cpp), wait-for (dialogs3.cpp) in src/plugins/zip/
- [X] T014 [P] [US2] PictView `CleanNonNumericChars`, zoom / page, print numbers in src/plugins/pictview/dialogs.cpp and print.cpp
- [X] T015 [P] [US2] DBViewer find combo, go-to, CSV separator in src/plugins/dbviewer/dialogs.cpp; RegEdt value fields in src/plugins/regedt/dialogs.cpp; SFTP chmod / mtime and its UTF-8 helper fallback in src/plugins/sftp/dialogs.cpp; CodeView `GetDlgInt` in src/plugins/codeview/config.cpp
- [X] T016 [US2] Extend the probe with reachable field rows (packer command, info line, numeric field, FTP / ZIP fields that the probe can open) typed with 2-4-byte letters up to each field's limit, in specs/465-window-text-reads/probe/wt_probe.ps1

## Phase 5: User Story 3 - labels the program reads back (P2)

- [X] T017 [P] [US3] Core labels / captions / formats: dialogs.cpp, dialogs2.cpp, dialogs5.cpp, finddlg1.cpp, finddlg2.cpp, menu4.cpp, salamdr6.cpp (and its return-value arithmetic), edtlbwnd.cpp, gui.cpp, dialogs5 task list
- [X] T018 [P] [US3] Plug-in labels: ftp dialogs5/6/8, pictview About / FillContextMenuFromButtons / status bar, undelete dialogs.cpp, zip prevsfx.cpp, filecomp controls.cpp

## Phase 6: Polish

- [X] T019 Two-stage `.slt` refresh of the modules with new strings (stop-rules §2.13), pins, `slt --verify`, in translations/
- [X] T020 `build.cmd full`, `saltests` (plain and UTF-8 manifest copy), `check_encoding.py --strict`, the probe after (plain + UTF-8 copy); record in fix-log.md
- [X] T021 Record every inventory site (changed or safe with the reason, off / not-built ones noted) in fix-log.md *Sites*

## Dependencies

T002 → everything; T003 after T002; US1 (T005-T007) and US2 / US3 independent after T002/T004; T019 after T006 and plug-in strings; T020 last.

## Parallel opportunities

T009, T011-T015, T017, T018 touch different files.

## Implementation strategy

MVP = Phase 2 + US1 (the measured crash). Then US2 (stored data), US3 (labels), polish.

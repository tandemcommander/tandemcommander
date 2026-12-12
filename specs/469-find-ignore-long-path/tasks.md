# Tasks: Long paths in Find's ignore list (469)

**Input**: `specs/469-find-ignore-long-path/` (spec.md, plan.md, research.md, contracts/elb-long-text.md)
**Tests**: saltests for the header rule; GUI probe `probe/find469_probe.ps1` (hidden desktop).

## Phase 1: Setup

- [X] T001 Start `specs/469-find-ignore-long-path/fix-log.md` with the measurement before (probe 5/9, rows and causes)

## Phase 2: Foundational (the shared rule)

- [X] T002 Create `src/common/salelbtext.h` (`SalElbDisplayCopyU8`; `SalElbEditKeepsStored` removed again in T015) per contracts/elb-long-text.md
- [X] T003 Add `src/saltests/elb469_tests.inc` (whole copy, 2/3/4-byte letter cuts, a WTF-8 surrogate sequence at the cut, exact-fit boundary, NULL / zero sizes, no write past bufSize, keep-whole true / false cases - removed with the helper in T015) and include + call it from `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - Ignore a deep folder from the Find log (P1)

- [X] T004 [US1] `src/finddlg2.cpp` `CFindIgnoreDialog` EDTLBN_GETDISPINFO `edtlbGetData`: `SalElbDisplayCopyU8(dispInfo->Buffer, MAX_PATH, item->Path)` instead of `strcpy`

## Phase 4: User Story 2 - A long path survives a restart (P1)

- [X] T005 [US2] `src/find.cpp` `CFindIgnore::Load`: read `Path` at its own size (`GetSize` + heap buffer), no MAX_PATH buffer
- [X] T006 [US2] `src/find.cpp` `CFindIgnore::Prepare`: heap buffer of the path's length, no 2*MAX_PATH refusal

## Phase 5: User Story 3 - In-place edit of a long item (P2)

- [X] T007 [US3] (superseded by T013 / T015) `src/finddlg2.cpp` `CFindIgnoreDialog` edtlbSetData for an existing item: keep the path when `SalElbEditKeepsStored(item->Path, dispInfo->Buffer, MAX_PATH)`
- [X] T008 [US3] `src/finddlg2.cpp` `CFindOptionsDialog`: replace the inline 468 display / keep-whole code with the helper (same behaviour)

## Phase 6: Polish and checks

- [X] T009 Build (`.\build.cmd`), saltests, encoding guard `--strict`
- [X] T010 Probe after: `find469_probe.ps1` all rows PASS; record in fix-log; negative control = the before run on dfb64651
- [X] T011 The 468 probe has no Find options row (468 checked Find options by reading); the shared helper keeps its rule exactly (saltests) - recorded in fix-log
- [X] T012 fix-log: other edit-list owners enumerated (research R5), findings on the way

## Dependencies

T002 -> T003, T004, T007, T008; T004-T008 -> T009 -> T010.

## Review 1

- [X] T013 M1: `EDTLB_DISPINFO::Cut` + `CEditListBox::OnBeginEdit` refuses the edit of an item shown cut (`src/edtlbwnd.h`, `src/edtlbwnd.cpp`); both Find owners set it (`src/finddlg2.cpp`)
- [X] T014 Probe rows edit-refused (F2), edit-char (typed letter), edit-new (short item still edited); 468 probe re-run

## Review 2

- [X] T015 S1: the in-place edit of an item shown cut opens empty instead of being refused (`src/edtlbwnd.cpp`); the keep-whole helper and its checks removed (unreachable, and wrong for a typed text equal to the cut prefix) (`src/common/salelbtext.h`, `src/saltests/elb469_tests.inc`, `src/finddlg2.cpp`)
- [X] T016 Probe rows edit-empty, edit-char, edit-replace, edit-new, options-rename; 468 probe re-run

---
description: "Tasks for 482 - DB Viewer refuses a DBF whose fields do not fit its record"
---

# Tasks: DB Viewer refuses a DBF whose fields do not fit its record

**Input**: `specs/482-dbf-record-bounds/` (plan.md, spec.md, research.md, data-model.md, contracts/dbf-layout.md)
**Tests**: requested by the item (a pure rule with saltests) and by the run (ASan harness, GUI probe).

## Phase 1: Setup

- [X] T001 Copy the measurement tools into `specs/482-dbf-record-bounds/probe/` (`make_dbf.py`, `harness.cpp`, `build_harness.cmd`, `run_all.ps1`; `make_dbf.py` adds a valid `ok_memo.dbf` with a memo field and its `ok_memo.dbt`; the harness prints the bytes of every cell it reads so the controls' texts can be compared before / after) and record the before-run (main's dbflib, 7 ASan heap-buffer-overflow, 2 refused by allocation) in `specs/482-dbf-record-bounds/fix-log.md`

## Phase 2: Foundational

- [X] T002 Write the header-only rule `src/common/saldbflayout.h` per `contracts/dbf-layout.md` (type constants, `SalDbfFieldReadBytes`, `SalDbfHeaderLengthValid`, `SalDbfFieldCountFromHeader`, `SalDbfFieldFits`; 64-bit arithmetic)
- [X] T003 Add `src/saltests/dbf482_tests.inc` (`TestDbfLayout482`: read widths per type and FoxPro flag; header-length boundaries 32/33, 68/69, 0; field count bounds; fit at the boundary, one past, record size 0, 65,535-byte field at a high position, U32 maximum position without wrap) and wire it into `src/saltests/saltests.cpp` (include of the header, `.inc`, call in `main`)

## Phase 3: User Story 1 - a crafted .dbf is refused (P1)

**Goal**: every crafted fixture refused at open. **Independent test**: ASan harness `run_all.ps1` -> 9 `refused`.

- [X] T004 [US1] In `src/plugins/dbviewer/dbflib/dbflib.cpp` constructor: static_assert the `SAL_DBF_TYPE_*` constants equal `DBF_FTYPE_*`; refuse (`DBFE_NOT_XBASE`) a record size of 0 (all families), a header length below fixed + 1 before computing the field count (dBase III family 32, Visual dBase 7 68, via `SalDbfFieldCountFromHeader`), and after each family's field loop any field failing `SalDbfFieldFits` (dBase II, dBase III family, Visual dBase 7)
- [X] T005 [US1] In `src/plugins/dbviewer/parser.cpp` `CParserInterfaceDBF::GetCellText`: return an empty cell when `SalDbfFieldFits` fails for the field (defence in depth), with a comment pointing at `saldbflayout.h` for the read widths
- [X] T006 [US1] Remove `cDBF::GetMemoField`, the memo-file lookup of the constructor and the `fmemo` / `memoBlockSize` members (`src/plugins/dbviewer/dbflib/dbflib.cpp`, `dbflib.h`)

## Phase 4: User Story 2 - well-formed files open as before (P1)

**Independent test**: the 4 `ok_*` fixtures open in the harness and in the viewer.

- [X] T007 [US2] Run the ASan harness against the branch's dbflib (`run_all.ps1`): 9 refused, 4 opened inside the record (`ok_*`, incl. `ok_memo`) with the same printed cell bytes as main's dbflib; record in `fix-log.md`; negative control: the same harness on main's dbflib still shows the overflows
- [X] T008 [US2] Write the GUI probe `specs/482-dbf-record-bounds/probe/dbv482_probe.ps1` (style of `specs/130-plugin-mixed-templates/probe/plugmix_probe.ps1`: registry backup/restore, fixture under `%TEMP%`): F3 on each crafted file -> the "unrecognized database format" box, no grid; F3 on each valid file -> the viewer window without a box; run it on the hidden desktop before (main's build) and after

## Phase 5: Polish

- [X] T009 Encoding guard `python tools/check_encoding.py --strict` -> TOTAL: 0; `build.cmd` -> BUILD SUCCEEDED; `saltests` -> 0 failed
- [X] T010 `fix-log.md` complete (before / after, commands, results)

## Dependencies

T001 -> T002 -> T003, T004 -> T005, T006 -> T007 -> T008 -> T009 -> T010. T003 and T004 can run in parallel after T002.

## Implementation strategy

One increment: the rule (T002-T003), the open's checks (T004-T006), then the evidence (T007-T008).

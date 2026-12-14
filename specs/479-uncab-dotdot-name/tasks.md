# Tasks: UnCAB - unsafe member and next-cabinet names

**Input**: Design documents from `specs/479-uncab-dotdot-name/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/name-rules.md, quickstart.md
**Tests**: required by the project's method (saltests for the pure rule, the GUI probe with a negative control).

## Phase 1: Setup

- [X] T001 Copy the measured fixture and probe into specs/479-uncab-dotdot-name/probe/ (mkcab479.py, cab479_probe.ps1, result_before.txt) and start specs/479-uncab-dotdot-name/fix-log.md with the measurement before (9 FAIL / 15 PASS at 1f4c7f56)

## Phase 2: Foundational

- [X] T002 Add `CabNextNameIsPlain` and `CabNextNameAccepted` (contract C1, C2) to src/plugins/uncab/cabname.h
- [X] T003 [P] Add `TestCabNames479` to src/saltests/saltests.cpp: C1 / C2 accept and refuse lists (empty, `..`, `. .`, `a\b`, `a/b`, `C:x`, `x.cab`, DBCS-looking bytes, WTF-8 stored form with a separator) and the probe's member names through `SalArcCleanItemPath` (expected safe names); register it in main
- [X] T004 Add `U8_MAX_CAB_ITEM` (2 x `U8_MAX_CAB_NAME`) to src/plugins/uncab/uncab.h

## Phase 3: User Story 1 - member names made safe (P1)

**Goal**: nothing written outside the target, no streams, no device names. **Independent test**: probe rows DOTDOT-UNP/-COPY, STREAM-UNP/-COPY, DRIVE-UNP, DEV-UNP.

- [X] T005 [US1] In src/plugins/uncab/uncab.cpp `Notify` (`fdintCOPY_FILE`, `fdintPARTIAL_FILE`): pass the decoded name through `SalArcCleanItemPath` into a `U8_MAX_CAB_ITEM` buffer; use only that name (include `../../common/salarcname.h`)
- [X] T006 [US1] In src/plugins/uncab/uncab.cpp: size the buffers that hold a listed / cleaned name by `U8_MAX_CAB_ITEM` (`UnpackOneFile` check and `rootDir`, `UnpackFile` `message` and `nameInArc`)

## Phase 4: User Story 2 - unsafe next volume refused (P2)

**Goal**: a header naming its next cabinet / disk by a path is refused with a message. **Independent test**: probe rows NEXT-UNP, NEXTDISK-UNP, NEXT-OPEN; controls NEXTOK-UNP, MAKECAB-UNP, NEXTOK-OPEN.

- [X] T007 [US2] Add `IDS_UNSAFENEXTCAB` 1044 to src/plugins/uncab/uncab.rh2 and its English text to src/plugins/uncab/lang/lang.rc2
- [X] T008 [US2] In src/plugins/uncab/uncab.cpp: a helper checking psz1 / psz2 by contract C3; call it at every `fdintCABINET_INFO` and at `fdintNEXT_CABINET` (`fdie == FDIERROR_NONE`) before anything else; on refusal `SetLastError(0)`, `Error(IDS_UNSAFENEXTCAB)`, return -1

## Phase 5: Polish & checks

- [X] T009 Two-stage `.slt` refresh of module `uncab` (stop-rules §2.13) in translations/*/uncab.slt / .origin; record in fix-log.md *Translations*
- [X] T010 `python tools/check_encoding.py --strict` -> TOTAL: 0; `.\build.cmd full` -> BUILD SUCCEEDED; saltests -> 0 failed
- [X] T011 Probe after (specs/479-uncab-dotdot-name/probe/result_after.txt): every row PASS; negative control (the old uncab.spl) fails the 9 rows; regression probe specs/381-uncab-wtf8-name/probe/cab381_probe.ps1 unchanged
- [X] T012 CHANGELOG entry (no `## [Unreleased]` section in the tree prepared for 0.6.0: the entry text goes into closing-report.md, owed to the maintainer as for 478); fix-log.md complete

## Dependencies

T001 -> T002 -> T003, T004 -> T005 -> T006 -> T007 -> T008 -> T009 -> T010 -> T011 -> T012. US1 and US2 touch the same function (`Notify`) and are done in order; each is testable alone by its probe rows.

## Implementation strategy

MVP = US1 (the security defect). US2 follows in the same feature (the item's *Expected*).

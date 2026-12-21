# Tasks: Delete to the Recycle Bin - lengths as Windows counts them, nothing lost silently, the result reported

**Input**: `specs/518-path-length-recycle-bin/` (plan.md, spec.md, research.md, data-model.md, contracts/shell-delete.md)
**Tests**: saltests for the pure rules and a hidden-desktop probe (the project's method - CLAUDE.md *Working method*).

## Phase 1: Setup

- [X] T001 Find the exact shell item parse limit (binary search 32,700-32,760 units with `probe/rbm2.cpp` mode `parse`) and record it in `specs/518-path-length-recycle-bin/fix-log.md`
- [X] T002 Write the before-probe `specs/518-path-length-recycle-bin/probe/rb518_probe.ps1` (registry backup/restore, fixtures under `%TEMP%\tc518`, own Recycle Bin entries purged by original path) and run it on `main`'s build: result in `probe/result_before.txt`

## Phase 2: Foundational

- [X] T003 [P] Create `src/common/salpathfits.h` (`SalUtf16UnitsU8`, `SalPathFitsU8`, targets CLASSIC / EXTENDED / SHELLITEM / NAME, `SAL_SHELLITEM_MAX_UNITS`)
- [X] T004 [P] Create `src/common/salshdelete.h` (states, `SalShDelAfterOperation`, `SalShDelIsReported`, `SalShDelNextStart`, list-text builder bounded to 20 names)
- [X] T005 Add `src/saltests/rb518_tests.inc` (`TestPathFits518`, `TestShellDelete518`) and include + call it in `src/saltests/saltests.cpp`
- [X] T006 Create `src/salshdelete.h` / `src/salshdelete.cpp` (`CShellDelete` with the per-item veto sink, `Run`, COM init; `SalWindowsConfirmsRecycle`, `SalAskDeleteSetAside`, `SalReportShellDelete`, trace line) and add it to `src/vcxproj/salamand.vcxproj` and `.filters`
- [X] T007 Add the strings (free slots 14152, 14154, 14160-14162) to `src/texts.rh2` and `src/lang/texts.rc2`

## Phase 3: User Story 1 - never destroyed silently (P1)

**Independent test**: probe rows SETASIDE-NO, SETASIDE-YES, ORDER, MASKS-DEEP.

- [X] T008 [US1] `src/fileswn8.cpp` `DeleteThroughRecycleBin`: build items with `CShellDelete` (heap paths, no `MAX_PATH` buffer), keep the trailing space / dot refusals, run Recycle, ask about set-aside items, Permanent run on Yes, report
- [X] T009 [US1] `src/fileswn8.cpp` `FilesAction`: for `recycle == 1` build the question text and ask "move to the Recycle Bin?" when `SalWindowsConfirmsRecycle()`
- [X] T010 [US1] `src/worker.cpp` `SalRecycleSingleItem` -> `CShellDelete` (silent, one item); `DoDeleteFile` / `DoDeleteDir`: no byte checks, a set-aside item gives the error box text "too long for the Recycle Bin", never a permanent fallback

## Phase 4: User Story 2 - lengths as Windows (P1)

**Independent test**: probe row CYRILLIC (270-byte folder) and MASKS-CYRILLIC; saltests boundaries.

- [X] T011 [US2] Check every length test of the touched code uses `SalPathFitsU8` (no `strlen` against `MAX_PATH` left in `DeleteThroughRecycleBin`, `DoDeleteFile`, `DoDeleteDir`, `SalRecycleSingleItem`, `OnDelete`)

## Phase 5: User Story 3 - the report (P2)

**Independent test**: probe rows LOCKED (report names it), CANCEL (no message), FIND.

- [X] T012 [US3] `src/finddlg2.cpp` `CFindDialog::OnDelete`: items from the selected list, confirmation when Windows asks (recycle), Recycle run + set-aside question + Permanent run, or Permanent with the system's questions (Shift), report, `CheckAndRemoveSelectedItems`

## Phase 6: Polish

- [ ] T013 `CLAUDE.md` standing rule (lengths counted as Windows counts them, `salpathfits.h`, 518)
- [X] T014 Build, saltests, `python tools/check_encoding.py --strict`
- [ ] T015 Translations: stop-rules §2.13 for module `salamand` (5 new strings), `build.cmd full`
- [ ] T016 Run the probe after (`probe/result_after.txt`), all rows PASS or NOT DRIVEN; negative control recorded
- [ ] T017 `decision` item for the helper process (Explorer depth) and the person checks for the release checklist; `fix-log.md` complete

## Dependencies

T001 -> T003; T003, T004 -> T005, T006; T006, T007 -> T008-T012; T008-T012 -> T014-T016.
Parallel: T003 / T004; T008 / T010 / T012 after T006 (different files).

## Implementation strategy

US1 first (the data-loss part), US2 follows from the same code, US3 completes the Find window.

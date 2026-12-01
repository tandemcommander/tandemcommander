# Tasks: Viewer Find finds non-ASCII text in a file shown in a code page

**Input**: `specs/446-viewer-find-codepage/` (plan.md, spec.md, research.md, data-model.md, contracts/viewer-find-bytes.md, quickstart.md)
**Tests**: required by the project (pure rule in saltests, GUI probe on the hidden desktop).

## Phase 1: Setup

- [X] T001 Start `specs/446-viewer-find-codepage/fix-log.md` with the measurement at 0aca1c89 (398's probe, row `legacy`: "Cannot find the string 'café au lait'.")

## Phase 2: Foundational

- [X] T002 Pure rule `SalViewerFindBytes` per `contracts/viewer-find-bytes.md` in `src/common/salviewfind.h`
- [X] T003 saltests `TestViewerFindBytes446` in `src/saltests/saltests.cpp`: pass-through (UTF-8 / UTF-16 content, CP_UTF8), 1250 / 1252 / 1251 / 932 conversions with round trip, best fit refused (`ā` in 1250, `č` in 1252), unmapped refused (`ж` in 1250), WTF-8 lone surrogate and invalid UTF-8 refused, too small buffer refused without writing, bad arguments, empty text; a negative control (a version without the best-fit check) recorded in fix-log

## Phase 3: User Story 1 - find a word the viewer shows (P1)

- [X] T004 [US1] `src/viewer.h`: `InitFindDialog` only copies the dialog state; declare `BOOL PrepareFindPattern()`
- [X] T005 [US1] `src/viewer3.cpp`: `CViewerWindow::PrepareFindPattern` - hex mode as before, else `SalViewerFindBytes(FindDialog.Text, ..., ContentEncoding, CP_ACP, ...)` -> `RegExp.Set` / `SearchData.Set`; called in `CM_FINDNEXT` before the search
- [X] T006 [US1] `src/viewer3.cpp`: the invalid-regular-expression message shows `FindDialog.Text` (the typed pattern), not `RegExp.GetPattern()`
- [X] T007 [US1] Probe `specs/446-viewer-find-codepage/probe/find446_probe.ps1` (rows of quickstart.md) - run before (expected FAIL on seed / typed / upper / regexp / notcp rows) and after

## Phase 4: User Story 2 - refusal of a text the code page cannot hold (P2)

- [X] T008 [US2] `src/texts.rh2` + `src/lang/texts.rc2`: `IDS_VIEWERFIND_NOTINCP` 12358 "Cannot search for '%s': it holds characters that the code page this file is shown in cannot show."
- [X] T009 [US2] `src/viewer3.cpp`: `SVFB_NOTINCODEPAGE` -> that message (UTF-8 template, `LoadStrU8`), nothing searched, selection and position unchanged; another failure -> `IDS_TOOLONGPATH`
- [X] T010 [US2] Translations: two-stage `.slt` refresh of module `salamand` (stop-rules §2.13), pins as needed, `slt --verify`, `build.cmd full`

## Phase 5: User Story 3 - UTF-8 and hex unchanged (P3)

- [X] T011 [US3] Probe rows `u8-word`, `hex` of find446; regressions: 398's `seed398_probe.ps1`, 397's `hex397_probe.ps1`

## Phase 6: Polish

- [X] T012 Encoding guard `python tools/check_encoding.py --strict` -> TOTAL: 0; `build.cmd`; saltests 0 failed
- [X] T013 `fix-log.md` complete (before / after, commands, translations section)

## Dependencies

T002 -> T003, T005; T004 -> T005 -> T006, T009; T008 -> T009 -> T010; T007 / T011 after T005 and T009.
Parallel: T003 with T004; T008 with T005.

## Implementation strategy

MVP = US1 (T002-T007); US2 adds the refusal message and translations; US3 is regression proof.

# Tasks: File Comparator's Colors settings page works in Dark

**Input**: `specs/513-filecomp-colors-repaint/` (spec.md, plan.md, research.md, quickstart.md)
**Tests**: the hidden-desktop probe is the test (the item asks for a measurement before and after).

## Phase 1: Setup

- [X] T001 Start `specs/513-filecomp-colors-repaint/fix-log.md` with the measurement at b3ce291a (probe rows, cdb stack, crash report, 33 earlier reports)
- [X] T002 Extend `specs/513-filecomp-colors-repaint/probe/fccolors_probe.ps1`: `-BeforeLabel`, captures per page and theme into `probe/captures_<Label>/`, repaint median of 7 timed repeats (`FC-REPAINT-*` with the median), a content inventory per page (`FC-CONTENT-*`: visible children class/id/text, Colors page: list, colour buttons, both previews painted with more than one colour), the item list walked (`FC-ITEMS`: CB_SETCURSEL + CBN_SELCHANGE per item, the visible colour buttons per item), `FC-SYSCOLOR` (WM_SYSCOLORCHANGE posted to the Colors page: the program survives and the page repaints), `FC-DEFAULTBTN` (*Restore Defaults* pressed: the page repaints; the sheet is cancelled afterwards so nothing is stored), `FC-CRASH` (no new crash report of the run in `%LOCALAPPDATA%\Tandem Commander`), `FC-SPEED-*` and `FC-SAME-*` against the before run, OutDir fixed to the probe folder

## Phase 2: Foundational

- [X] T003 Run the extended probe on the unchanged build as `before2` (Dark crash expected; Default captures and medians recorded) in `specs/513-filecomp-colors-repaint/probe/result_before2*.txt`

## Phase 3: User Story 1 - Open the Colors page in Dark (P1)

**Goal / independent test**: in Dark every page opens, repaints within 2 s, the program stays alive.

- [X] T004 [US1] `src/plugins/filecomp/dialogs2.cpp` `CPropPageColors::DialogProc`: `break` after the `WM_NOTIFY` block for every notification code
- [X] T005 [US1] `src/plugins/filecomp/dialogs2.cpp` constructor: `Preview1`, `Preview2` and `ColorButtons` start as NULL; `ItemChanged` returns for an index outside `0..CD_NUMBER_OF_ITEMS-1` and skips a NULL colour button; `UpdateColors` and the palette / system-colour / `PSN_SETACTIVE` paths skip a NULL preview
- [X] T006 [US1] Build (`build.cmd`) and run the probe as `after` in `specs/513-filecomp-colors-repaint/probe/`

## Phase 4: User Story 2 - Default unchanged (P2)

- [X] T007 [US2] Check the `after` run's DEFAULT rows: `FC-SAME-*` (captures equal to before2), `FC-SPEED-*`, `FC-CONTENT-*`

## Phase 5: User Story 3 - Colours still update (P3)

- [X] T008 [US3] Check `FC-ITEMS`, `FC-SYSCOLOR` and `FC-DEFAULTBTN` in both themes (the colour buttons follow the selected item; the counts per item 2 / 4 / 4 as `ColorItems` defines)

## Phase 6: Polish

- [X] T009 Encoding guard `python tools/check_encoding.py --strict`
- [X] T010 fix-log before/after, findings, the item measurement repeated

## Dependencies

T001-T003 before T004; T004-T005 before T006; T007-T008 read T006's result; T009-T010 last.
MVP: US1 (T004-T006).

# Tasks: Bottom toolbar - Rename in Place (Shift+F6) in the Shift layer

**Input**: `specs/431-shift-f6-bottom-bar/` (spec.md, plan.md, research.md, data-model.md, quickstart.md)
**Tests**: the spec asks for a hidden-desktop probe (FR-008) and the pure rule gets `saltests` checks (stop-rules §2.5).

## Phase 1: Setup

- [X] T001 Probe `specs/431-shift-f6-bottom-bar/probe/btb431_probe.ps1` defaults its `-Lib` / `-CapLib` to the 098 / 416 helpers relative to `$PSScriptRoot`; run it once on `main` and keep `probe/result_before.txt` (done in step 3: S-F6-TEXT, S-F6-ON, S-F6-CLICK FAIL)

## Phase 2: Foundational

- [X] T002 Create `src/common/salbottombar.h` (UTF-8 BOM, SPDX header, header-only): `SalBottomBarLabelLen(const char* text, int len, int maxBytes)` - `len` when `len <= maxBytes`, else the largest `n <= maxBytes` with `SalU8IsUnitBoundary(text, text + len, text + n)`; 0 for `len <= 0` or `maxBytes <= 0`
- [X] T003 Add `TestBottomBarLabel431` to `src/saltests/saltests.cpp` (include `salbottombar.h`, call from the test list): fits unchanged; ASCII cut at 15; `Cargar selección` (17 bytes) -> 14 (before the `ó`); a Cyrillic 16-byte label -> 14; a 4-byte character across the limit; a WTF-8 lone surrogate across the limit; `len` 0; `maxBytes` 0; a cut exactly at a boundary keeps 15

## Phase 3: User Story 1 - Discover Rename in Place from the bottom toolbar (P1)

**Goal**: with Shift held F6 shows *Rename in Place*, its tooltip, and runs the command.
**Independent test**: probe rows S-F6-TEXT, S-F6-ON, S-F6-CLICK.

- [X] T004 [US1] In `src/toolbar4.cpp`: `#define TBBE_QUICK_RENAME_INPLACE 99` after `TBBE_SMART_COLUMN_MODE`, `TBBE_TERMINATOR` 100; append the row `/*TBBE_QUICK_RENAME_INPLACE*/ {0xFFFF, 0, IDS_MENU_FILES_RENAMEINPLACE, CM_QUICKRENAMEINPLACE, 0, 0, 0, 0, 0, &EnablerQuickRename, NULL, NULL, NULL},` to `ToolBarButtons[]` (comment: feature 431, bottom bar only)
- [X] T005 [US1] In `src/toolbar4.cpp` `BottomTBData` btbdShift: F6 = `{TBBE_QUICK_RENAME_INPLACE}` (comment: feature 431)
- [X] T006 [US1] In `src/lang/texts.rc2` `IDS_BTBTEXTS_S`: sixth field `RenInPlace` -> `"CtxHelp,,ActFolder,EditNew,,RenInPlace,ChDir,Delete,HotPaths,CtxMenu,,"`
- [X] T007 [US1] In `src/toolbar4.cpp` `CBottomToolBar::InitDataResRow`: shorten an over-long field with `SalBottomBarLabelLen(begin, count, BOTTOMTB_TEXT_MAX)` (include `common/salbottombar.h`), keep the TRACE
- [X] T008 [US1] Translations (stop-rules §2.13) for module `salamand`: pins of `IDS_BTBTEXTS_S` for czech, slovak, german, french, dutch, hungarian, romanian, spanish in `translations/ui-overrides.json` (each language's current row with the sixth field set: cs `PřejmNaMístě`, sk `PremNaMieste`, de `An Ort umben.`, fr `RenomSurPlace`, nl `NaamTerPlaatse`, hu `HelybenÁtnev`, ro `RedenPeLoc`, es `CambNomEnLugar`) + `"_feature_431"` note; the changed entry marked `english_fallback` in each `translations/<lang>/salamand.origin`; build, export template, dry run, merge, read back, `slt --verify`, `build.cmd full`
- [X] T009 [US1] Help: `help/src/hh/salamand/advwork_rename.htm`, Rename in Place table - add `<tr><td class="hdr">Toolbar:</td><td>Hold Shift and choose the F6 button on the Bottom toolbar.</td></tr>`

## Phase 4: User Story 2 - The button is unavailable where the command is (P2)

**Independent test**: probe rows S-F6-UPDIR, S-F6-ARC.

- [X] T010 [US2] Confirm by reading that the bottom bar's state comes only from `ToolBarButtons[].Enabler` (`CBottomToolBar::SetState` + `UpdateItemsState`) = `EnablerQuickRename`, the Files menu entry's enabler; and that the tooltip is `IDS_MENU_FILES_RENAMEINPLACE` with its key stripped (`CBottomToolBar::OnGetToolTip`, `PrepareToolTipText(.., TRUE)`) and no `&` in its eight translations (analyze C1: the probe cannot read the tooltip window); record in `specs/431-shift-f6-bottom-bar/fix-log.md`

## Phase 5: User Story 3 - Nothing else changes (P3)

**Independent test**: probe rows NORMAL-F6, S-F2, RELEASED; `check_iconset.py`.

- [X] T011 [US3] Run `python tools/brand/fluent-icons/check_iconset.py` - the count of buttons with an image unchanged; enumerate every reader of `TBBE_TERMINATOR` / `ToolBarButtons[]` (`toolbar4.cpp`, `mainwnd2.cpp`, `saliconset.h`, `check_iconset.py`) and record that 99 with `0xFFFF` is refused on top toolbars (`FillTII`) in `fix-log.md`
- [X] T012 [US3] Label scan: every field of 10400-10408 in the eight enabled `.slt` after the merge, cut by the new rule, ends on a whole character; the new labels <= 15 bytes; result in `fix-log.md`

## Phase 6: Polish & verification

- [X] T013 `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [X] T014 `.\build.cmd full` -> `BUILD SUCCEEDED`; `saltests.exe` -> `0 failed`
- [X] T015 Probe after: `probe/result_after.txt` all PASS; captures `probe/captures/btb431_after_*.png`
- [X] T016 Negative control: the probe's S-F6 rows FAIL on `main` (result_before) - recorded; the `saltests` checks fail against a byte cut (recorded in fix-log)
- [X] T017 `fix-log.md`: after measurements, translations section, release-checklist lines (real keyboard Shift + F6 click; FTP/SFTP panel)

## Dependencies

T002 -> T003, T007. T004 -> T005. T006 -> T008. T004-T008 -> T013-T016. US2 and US3 rely on US1's code.

## Parallel opportunities

T002/T003 with T004-T006 (different files); T009 with anything.

## Implementation strategy

One increment: US1 carries the code; US2 and US3 are verification of the same change.

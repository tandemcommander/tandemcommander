# Fix log - 431-shift-f6-bottom-bar

Backlog item `prejmenovani-souboru` (GitHub #24): the bottom toolbar shows nothing at F6 while
Shift is held, although Shift+F6 is Rename in Place (feature 346).

Maintainer decisions of the item: none.

## Measured before (main at 2e6ecaa0)

Reading:

- `src/toolbar4.cpp` `BottomTBData[btbsShift]`: F6 = `{TBBE_TERMINATOR}` (F1, F2, F5, F11, F12
  empty too). `IDS_BTBTEXTS_S` (`src/lang/texts.rc2`) =
  `"CtxHelp,,ActFolder,EditNew,,,ChDir,Delete,HotPaths,CtxMenu,,"` - sixth field empty.
- `CM_QUICKRENAMEINPLACE` (`mainwnd3.cpp`), menu entry `menu4.cpp` with `EnablerQuickRename`.
- The bar's pictures are the key caps of `IDB_BOTTOMTOOLBAR` (`CBottomToolBar::CreateWnd`:
  `tii.ImageIndex = i`, the key position) - identical in Classic and Fluent 2; no command icons.
  Bottom-bar-only `ToolBarButtons[]` entries (`TBBE_MENU`, `TBBE_EXIT`, `TBBE_ALTVIEW`, ...) carry
  `ImageIndex 0xFFFF`, which `FillTII` refuses (never on a top toolbar) and `check_iconset.py`
  skips (no Fluent name needed).
- Layer choice: `CMainWindow::UpdateBottomToolBar` reads `GetKeyState` for every queued key message
  of the main loop (`salamdr1.cpp`) and in the idle part (`mainwnd1.cpp`), and only while
  `CaptionIsActive` (WM_NCACTIVATE) - otherwise the Normal layer.

Probe `probe/btb431_probe.ps1` (written for this feature) on the hidden desktop:

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log <scratch>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\btb431_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before -Lib specs\098-...\fix_probe_lib.ps1 -CapLib specs\416-...\capture416_lib.ps1 -PngDir <scratch>\png"
```

Result `probe/result_before.txt`: PASS 8, FAIL 3 - MAP, NORMAL-F6, LAYER, S-F2, S-F6-UPDIR,
S-F6-ARC, RELEASED pass; **S-F6-TEXT FAIL (0 text pixels), S-F6-ON FAIL (no press drawn = grayed,
ID 0), S-F6-CLICK FAIL (no edit)**. Capture `probe/captures/btb431_before_shift_atxt.png`: F6 empty.

Probe technique, found while writing it (four attempts):

1. Button rectangles from a posted WM_LBUTTONDOWN's redraw: the release outside does not redraw
   the button (CToolBar WM_LBUTTONUP sets HotIndex -1 and draws only when it equals DownIndex), so
   the next diff also held the old button -> `RedrawWindow` before and after each press.
2. F1 of the Normal layer is empty (help removed, 019) and draws no press -> taken as the space
   before F2 when exactly 11 buttons were found.
3. The layer stayed Normal: the hidden desktop activates no window (`CaptionIsActive` FALSE) -> the
   probe sends WM_NCACTIVATE(1) to the main window.
4. The layer still fell back: the idle part re-reads `GetKeyState`, so a Shift set only around the
   posted key was gone at the capture -> Shift stays down in the attached key state ("held") for the
   whole Shift-layer step and is released before keys are sent to the panel. In attempt 3 the click
   meant for Shift+F6 hit the Normal layer's F6 = Move and moved the fixture's a.txt (fixture only,
   `%TEMP%\tc431`) -> the probe now clicks only after proving the Shift layer (F3 differs from the
   Normal layer's F3).

## Finding on the way (severity 3, fixed here)

`CBottomToolBar::InitDataResRow` cuts a label longer than `BOTTOMTB_TEXT_MAX` (15 bytes) at a byte
count. Checked over all `.slt` (a Python scan of the ids 10400-10408): enabled languages - Spanish
10404 field 6 `Cargar selección` (17 bytes) is cut inside `ó` (invalid UTF-8; `SalU8ToWAlloc` fails
and `DrawText` draws the bytes in the code page). Other over-long labels of enabled languages (fr,
nl, es) are cut at whole characters already. Off languages (ru, uk) have many mid-character cuts,
and ru 10402 / uk 10400 exceed the 180-byte row buffer (`lstrcpyn`, the row then lacks fields and
`InitDataFromResources` fails) - off languages: noted only (stop-rules rule 11).

## Implementation

- `src/toolbar4.cpp`: `TBBE_QUICK_RENAME_INPLACE 99` (appended; `TBBE_TERMINATOR` 100); its
  `ToolBarButtons[]` row `{0xFFFF, 0, IDS_MENU_FILES_RENAMEINPLACE, CM_QUICKRENAMEINPLACE, 0, 0, 0,
  0, 0, &EnablerQuickRename, NULL, NULL, NULL}`; `BottomTBData[btbsShift]` F6 points to it;
  `InitDataResRow` shortens an over-long label with `SalBottomBarLabelLen`.
- `src/common/salbottombar.h` (new, header-only): `SalBottomBarLabelLen` - the longest prefix
  within the limit that ends on a whole UTF-8 / WTF-8 unit (`SalU8IsUnitBoundary`, 254).
- `src/lang/texts.rc2`: `IDS_BTBTEXTS_S` sixth field `RenInPlace`.
- `src/saltests/saltests.cpp`: `TestBottomBarLabel431` (fits, ASCII, the Spanish label, Cyrillic,
  4-byte, 3-byte at the edge, WTF-8 surrogate, stray byte, empty / no room / NULL, the nine new
  labels fit uncut).
- `help/src/hh/salamand/advwork_rename.htm`: the Rename in Place table gets the *Toolbar:* row the
  other commands' tables have.

Readers enumerated (T010, T011): `ToolBarButtons[]` and `TBBE_TERMINATOR` are read only in
`src/toolbar4.cpp` (`mainwnd2.cpp` has a comment, `saliconset.h` maps numbers, `check_iconset.py`
parses the table). For row 99: `FillTII` returns FALSE on `ImageIndex 0xFFFF` (never inserted on a
top / left / right toolbar, also not from a saved layout string - `CMainToolBar::Load` skips it);
`GetSVGIconsMainToolbar` gives it `SVGName NULL` (`SalIconSetFluentButtonName(99, NULL)` = NULL),
`RenderSVGImages` skips NULL names, the shell-icon loops skip `Shell32ResID 0`. The bottom bar's
state comes only from the row's `Enabler` (`CBottomToolBar::SetState`, `UpdateItemsState`) =
`EnablerQuickRename`, the Files menu entry's enabler. Tooltip: `CBottomToolBar::OnGetToolTip` loads
`IDS_MENU_FILES_RENAMEINPLACE` and strips the `\t` part (`PrepareToolTipText(.., TRUE)`); its eight
translations hold no `&`. `check_iconset.py`: 0 problems; table rows 99 -> 100, rows with an image
85 -> 85.

## Checks

- saltests: `saltests: 287720 checks, 0 failed` (Debug x64).
- Negative control of the rule: `SalBottomBarLabelLen` reduced to a byte cut (the boundary loop
  removed, in place, then restored) -> `saltests: 287720 checks, 5 failed` (the Spanish, Cyrillic,
  4-byte, 3-byte-edge and WTF-8 rows).
- Probe after (English, before the translations): `probe/result_after.txt` PASS 11 / FAIL 0;
  F6 column 338-402 -> 338-419 (the label `RenInPlace` widens the column by 17 px; the bar's
  columns are as wide as the widest label of all layers). Capture
  `probe/captures/btb431_after_shift_atxt.png`.
- clang-format: the touched lines conform (the whole files have pre-existing differences:
  `toolbar4.cpp` line 782, the include block of `saltests.cpp`).

## Translations (stop-rules §2.13)

- Step 0: changed entry `IDS_BTBTEXTS_S` (10403, the sixth field filled); no new ids.
- Step 1: `build.cmd` BUILD SUCCEEDED; `build_langs.cmd --export-templates --module salamand` ->
  template key `STRINGTABLE:25:10403`.
- Step 2: `STRINGTABLE:25:10403` set to `english_fallback` in the eight `.origin` (cs, sk, de, nl, hu,
  ro were `human`, fr and es `machine`).
- Step 5 done first: pins `IDS_BTBTEXTS_S` for the eight languages in `translations/ui-overrides.json`
  (each language's existing row, the sixth field set; `_feature_431` note): cs `PřejmNaMístě` (15
  bytes), sk `PremNaMieste` (12), de `An Ort umben.` (13), fr `RenomSurPlace` (13), nl
  `NaamTerPlaatse` (14), hu `HelybenÁtnev` (13), ro `RedenPeLoc` (10), es `CambNomEnLugar` (14) -
  each abbreviates the language's menu text of `IDS_MENU_FILES_RENAMEINPLACE`. Why pinned: a
  machine translation of a comma list of abbreviations would rewrite the other eleven labels and
  could exceed 15 bytes.
- Step 3 dry run: 1 unique gap per language, ~70 characters each.
- Step 4 merge: `--budget 3120`; DeepL characters sent 560; validation failures 0; accelerators
  reassigned 0. The pins replaced the machine text (`.origin` back to `human`).
- Read-back: in every language only row 10403 changed (plus the `.slt` header lines `TEXTVERSION` /
  `VERSION`, which the pipeline writes from the tree: 0.3.0/196 -> 0.4.0/197). Re-laid-out
  controls: 0.
- Step 6: `translate.slt --verify` -> round-trip byte-exact (298 files).
- Step 7: `build.cmd full` -> BUILD SUCCEEDED (21 modules x 8 languages).
- Probe after in Czech (`-Language czech.slg`, the 15-byte label `PřejmNaMístě` at the limit):
  `probe/result_after_cs.txt` PASS 11 / FAIL 0; captures `probe/captures/btb431_after_cs_*.png`.
- Registry: every probe run restored the key byte-identical to what it found. The hash before the
  Czech run (18:05, `CC4AFE04...`) differs from the English runs (17:50, `6806BC3F...`): the key was
  written between them by something outside the run - `build.cmd`, `build_langs.cmd` and
  `translate.merge` never start the program (checked: no `tandemcommander.exe` call), no
  `tandemcommander.exe` was running at either probe start (the probe refuses then). Most likely
  the maintainer's own program on this machine; the probe's own restore is verified per run.

## Review

### Review 1 (independent agent, refute-first)

MUST: none. Re-ran the probe on the hidden desktop (PASS 11 / FAIL 0, registry identical), saltests
(287720 / 0), `check_encoding --strict` (0), `check_iconset` (0 problems); checked `TBBE_TERMINATOR`
99 -> 100 for saved layouts, the top toolbar / Customize lists, the icon code, the row's field order,
the eight translations (only field 6 of 10403 changed, each label <= 15 bytes, tooltip 13019 without
`&`), the data path (the command keeps its own refusals, `fileswn5.cpp`).

- SHOULD 1 - the release-checklist lines were not written yet: added at closing (step 8.3), three
  lines: real keyboard Shift + F6; FTP/SFTP panel; the tooltip text.
- SHOULD 2 - the tooltip (FR-003) is shown by reading only (the probe cannot read the custom tooltip
  window): stated as a limit, and a release-checklist line.
- NOTE - the bar sizes each column to its widest label of all layers, so F6 is wider (+17 px in
  English) and F7-F12 move right also without Shift: named in the CHANGELOG entry and the closing
  report (labels and commands of the other layers are unchanged).
- NOTE - whole-row pins of `IDS_BTBTEXTS_S`: a later English change of a Shift label must edit the
  pins too (the `_feature_431` note says why the whole row is pinned). fr / es 10403 became `human`.
- NOTE - `.slt` header version lines 0.3.0/196 -> 0.4.0/197: the pipeline's output from the tree.
- NOTE - off languages (ru, uk, zh-CN) keep an empty F6 label: not shipped, noted only.
- NOTE - a plug-in bound to Shift+F6 before 346 still runs from the key; the bar's button runs Rename
  in Place - the existing pattern of the bar (its buttons run the program's commands).
- NOTE - the probe checks the command by its effect (only `CM_QUICKRENAMEINPLACE` opens the in-place
  edit; F2's `CM_RENAMEFILE` opens a dialog): accepted.
- NOTE - **finding on the way, fixed (severity 2)**: `CMainToolBar::FillTII` read
  `ToolBarButtons[-1].ImageIndex` for a separator (`tbbeIndex == -1`, every `-1` of a saved or
  default top / middle toolbar layout - the maintainer's *Top ToolBar* holds six) before the `-1`
  branch below handled it: an out-of-bounds read of the memory before the table; had that word been
  `0xFFFF`, every separator would have been dropped. Now `tbbeIndex != -1 &&` guards the read.
  Test: none can tell old from new on today's build (the stray word is not `0xFFFF` - the separators
  show today), so it is verified by reading; a probe row that tried to count the top toolbar's
  separators by pixels picked the drive bar and counted icons - removed rather than kept as a
  misleading PASS. After the guard: build succeeded, probe PASS 11 / FAIL 0, saltests 0 failed.

### Review 2 (independent agent, covering the FillTII guard)

MUST: none; SHOULD: none. Re-ran build (nothing to recompile), saltests 287720 / 0, probe PASS 11 /
FAIL 0 (registry identical), its own negative control of the label rule (a stand-alone build of
`TestBottomBarLabel431`: real header 36 / 0, byte cut 5 failed), `check_encoding` 0, `check_iconset`
0. The guard caller by caller: `CMainToolBar::Load` is the only caller that passes -1 (separators of
saved layouts and of `DefTopToolBar`) - the only change is the undefined read gone; a saved `99` is
skipped by the `0xFFFF` image; `OnEnumButton` and the Customize dialog never pass -1 or 99.

- NOTE 1 - the CHANGELOG / FEATURE-HISTORY entries and the release-checklist lines are closing work
  (step 8): written there.
- NOTE 2 - the last block of `TestBottomBarLabel431` checks copies of the nine labels, not the
  shipped `.slt`; a translation that later grows past 15 bytes is cut at a whole character, not
  caught by the test. Accepted as a limit (the cut itself is the safety net).
- NOTE 3 - S-F6-UPDIR and S-F6-ARC pass on `main` too (the empty button was greyed); they prove the
  rule only together with S-F6-ON on the same build, which they do.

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

# Research - 431-shift-f6-bottom-bar

## R1 - How a command gets onto the bottom toolbar

- Decision: append `TBBE_QUICK_RENAME_INPLACE 99` to the `TBBE_*` list and its row to
  `ToolBarButtons[]`, `TBBE_TERMINATOR` 100; `BottomTBData[btbsShift][5] = {TBBE_QUICK_RENAME_INPLACE}`.
- Rationale: `CBottomToolBar::SetState` takes the command id and enabler from
  `ToolBarButtons[BottomTBData[state][i].Index]`; the tooltip from its `ToolTipResID`
  (`CBottomToolBar::OnGetToolTip`, key part stripped). The table is append-only ("Do tohoto pole
  lze pouze pridavat na konec") because top-toolbar layouts store the numbers.
- Alternatives: reuse `TBBE_QUICK_RENAME` (26) - wrong command (F2's dialog); a special case in
  `SetState` - hides the button from the table every other path reads.

## R2 - Image and icon set

- Decision: `ImageIndex 0xFFFF`, `Shell32ResID 0`, `SVGName NULL`.
- Rationale: the bottom bar draws `IDB_BOTTOMTOOLBAR` key caps by key position
  (`CBottomToolBar::CreateWnd`: `tii.ImageIndex = i`), never `ToolBarButtons[].ImageIndex`; the
  bottom-only entries `TBBE_MENU`, `TBBE_ALTVIEW`, `TBBE_EXIT`, `TBBE_HOTPATHS`, `TBBE_CONTEXTMENU`,
  `TBBE_VIEWWITH`, `TBBE_EDITWITH`, `TBBE_FILEHISTORY`, `TBBE_DIRHISTORY`, `TBBE_FULLSCREEN`,
  `TBBE_DIRMENU` use `0xFFFF`. `FillTII` refuses `0xFFFF` (the Customize dialog never offers it),
  `GetSVGIconsMainToolbar` / `CreateToolbarBitmaps` skip it as for those entries,
  `check_iconset.py` skips `0xFFFF` rows (no Fluent 2 file, rule 416 satisfied).
- Alternatives: a Fluent 2 icon + dark variant - drawn nowhere on the bottom bar; the item's
  *Notes* prefer avoiding a new icon.

## R3 - Tooltip

- Decision: `IDS_MENU_FILES_RENAMEINPLACE` ("Rename in Place\tShift+F6"), already translated in all
  languages; the bottom bar strips the `\t` part (`PrepareToolTipText(..., TRUE)`).
- Checked: the translations of 13019 contain no `&` (cs, de, fr, nl, hu, ro, sk, es), so the
  tooltip shows no accelerator character.
- Alternative: a new `IDS_TBTT_*` string - a new string to translate for the same text.

## R4 - Labels

- Decision: `RenInPlace` (en); pins: cs `PřejmNaMístě` (15 bytes), sk `PremNaMieste` (12),
  de `An Ort umben.` (13), fr `RenomSurPlace` (13), nl `NaamTerPlaatse` (14), hu `HelybenÁtnev` (13),
  ro `RedenPeLoc` (10), es `CambNomEnLugar` (14) - each from the language's menu text of 13019
  (cs "Přejmenovat na místě", sk "Premenovať na mieste", de "An Ort und Stelle umbenennen",
  fr "Renommer sur place", nl "Naam ter plaatse veranderen", hu "Helyben átnevezés",
  ro "Redenumire pe loc", es "Cambiar nombre en el mismo lugar"), abbreviated in the style of the
  language's other Shift labels, all <= 15 bytes (`BOTTOMTB_TEXT_MAX`).
- Rationale: DeepL would translate a comma-separated list of abbreviations unpredictably and
  could exceed 15 bytes or change other fields; a pin of the whole row keeps the other eleven
  fields byte-identical (stop-rules §2.13 step 5: pins for established terms).

## R5 - The whole-character cut (finding on the way)

- Decision: `SalBottomBarLabelLen(const char* text, int len, int maxBytes)` in
  `src/common/salbottombar.h`: `len` when it fits, else the largest length <= `maxBytes` that ends
  on a unit boundary (`SalU8IsUnitBoundary`, feature 254), never negative.
- Rationale: CLAUDE.md "if text must be shortened, cut at a whole character" (097, 098, 101);
  raising the limit would change the bar's layout in fr / es / nl and grow the struct.
- Measured: Spanish 10404 field 6 `Cargar selección` cut inside `ó` today.

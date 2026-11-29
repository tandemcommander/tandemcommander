# Data model - 431-shift-f6-bottom-bar

## Toolbar button entry (`ToolBarButtons[]`, `src/toolbar4.cpp`)

| Field | `TBBE_QUICK_RENAME_INPLACE` (99) |
|---|---|
| ImageIndex | `0xFFFF` (bottom bar only; never on a top toolbar) |
| Shell32ResID | 0 |
| ToolTipResID | `IDS_MENU_FILES_RENAMEINPLACE` |
| ID | `CM_QUICKRENAMEINPLACE` |
| LeftID / RightID | 0 |
| DropDown / WholeDropDown / Check | 0 |
| Enabler | `&EnablerQuickRename` |
| SVGName | NULL |

Rule: numbering append-only; `TBBE_TERMINATOR` = 100.

## Bottom toolbar layer row (`BottomTBData[btbsShift]`)

F1 -, F2 -, F3 Open Active Folder, F4 Edit New, F5 -, **F6 Rename in Place**, F7 Change Directory,
F8 Delete, F9 Hot Paths, F10 Context Menu, F11 -, F12 -.

Label row `IDS_BTBTEXTS_S`: twelve comma-separated fields; a field longer than 15 bytes is shortened
by `SalBottomBarLabelLen` to a whole character.

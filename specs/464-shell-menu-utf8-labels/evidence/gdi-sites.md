# Code-page GDI text calls in the core (feature 464 research, read-only)

Scope: src\*.cpp, src\common\*.cpp|*.h (not src\plugins, not src\translator). Build is non-UNICODE, so
`DrawText` = `DrawTextA`, `TextOut` = `TextOutA` and so on. Line numbers are taken at HEAD of
`464-shell-menu-utf8-labels`.

Legend for the recommendations:
- **CONVERT-ACP**: the text is in the code page (LoadStr, `GetWindowTextA`, `WideCharToMultiByte(CP_ACP)`,
  a code-page plug-in contract). Convert with `MultiByteToWideChar(CP_ACP)` and call the W function.
  "(read W)" means the text was read from a window with `GetWindowTextA`. It is better to read it with
  `GetWindowTextW`, because the A read already lost every character outside the ANSI code page.
- **CONVERT-UTF8FIRST**: mixed or UTF-8 text. The site already tries `SalU8ToW*` first, or should. The A
  fallback is converted with CP_ACP and drawn with W. Measure and draw must take the same decision.
- **NO-TEXT**: `ExtTextOut` with "" or NULL and count 0, used as an opaque fill. Nothing is decoded.
- **ASCII-ONLY**: a literal ASCII string. It is decoded the same in every ASCII-compatible code page.
- **CONTENT**: file content, out of scope.
- **DEAD**: inside a `/* ... */` block, not compiled.
- **NEEDS-CARE**: see the note in the row.

## Table

| file:line | function | text and where it comes from | W path before it? | byte offsets / per-char arrays from the call | paired measure/draw | recommendation |
|---|---|---|---|---|---|---|
| dialogs3.cpp:1818 | GetTextExtentPoint32 | `buff` = `GetWindowTextA` of IDT_CAPACITY/FREESPACE/USEDSPACE(_SHORT) + "M". Those statics were set by `SalSetDlgItemTextU8(PrintDiskSize(...,TRUE))` (dialogs3:1624-1633), so the text is UTF-8 → W → read back as CP_ACP. That read is lossy: a French U+202F thousands separator becomes "?" | no | none (only `sz.cx` for the width) | measures the text the static control draws itself | CONVERT-ACP (read W: `GetWindowTextW` + `GetTextExtentPoint32W`) |
| dialogs3.cpp:2749 | DrawText DT_CALCRECT | `CWaitWindow::Text`. Mixed: callers pass `LoadStr` (CP), `LoadStrU8`+UTF-8 path (fileswn3:329, fileswnb:1698, fileswnt:741, salamdr5:490), plug-in text through `CreateSafeWaitWindow` (no encoding contract), and plugins2:3094/3110 = `LoadStr` (CP) + "\n" + plug-in DLL name (UTF-8) | yes, 2745-2747 (`SalU8ToWAlloc` → `DrawTextW`) | none | measure (single line) ↔ draw 2916 | CONVERT-UTF8FIRST (A fallback → CP_ACP→W) |
| dialogs3.cpp:2757 | DrawText DT_CALCRECT\|DT_WORDBREAK | same `Text` | yes, 2754-2755 | none | measure (wrapped) ↔ draw 2916 (`NeedWrap`) | CONVERT-UTF8FIRST |
| dialogs3.cpp:2916 | DrawText | same `Text` | yes, 2909-2913 | none | draw ↔ 2749/2757 | CONVERT-UTF8FIRST |
| dialogs5.cpp:3585 | GetTextExtentPoint32 | `" :"` with buff[0] = 'A'..'Z' (FIRST_DRIVE+i) | no | none | max char size for the 3642 owner-draw | ASCII-ONLY |
| dialogs5.cpp:3642 | DrawText | the same drive letters | no | none | ↔ 3585 | ASCII-ONLY |
| dialogs6.cpp:99 | DrawText | tip line from help\tips.txt | - | - | - | DEAD (dialogs6.cpp:19-377 is one `/* */` block) |
| dialogs6.cpp:161 | DrawText | `LoadStr(IDS_TOD_DIDYOUKNOW)` | - | - | - | DEAD (same block) |
| editwnd.cpp:1742 | DrawText (after `PathCompactPath` A) | `CInnerText::Message` = the command-line prompt path + '>' (UTF-8) | yes, 1729-1734 (`SalU8ToW` + `PathCompactPathW` + `DrawTextW`) | `PathCompactPathA` changes `buff` in place. Only the changed string is drawn; no offsets are kept | draw ↔ measure 1813 | CONVERT-UTF8FIRST (fallback: CP_ACP→W buffer with MAX_PATH headroom, `PathCompactPathW`) |
| editwnd.cpp:1813 | GetTextExtentPoint32 | same `Message` | yes, 1805-1810 | none | ↔ 1742 | CONVERT-UTF8FIRST |
| edtlbwnd.cpp:714 | DrawTextEx (DT_END_ELLIPSIS, no DT_MODIFYSTRING) | `Buffer` filled by the parent (EDTLBN_GETDISPINFO): UTF-8 owner data, CP for some parents | yes, 701-709 | none (`dtp` margins only) | draw only | CONVERT-UTF8FIRST |
| filesbx1.cpp:437 | DrawText | `LoadStr(IDS_NOITEMSINPANEL)` (CP), or the plug-in FS `GetNoItemsInPanelText`. spl_fs.h:765 has no UTF-8 note (nethood: `LoadString` A = CP) | no | none | draw only | CONVERT-ACP |
| filesbx1.cpp:1997 | GetTextExtentPoint32 | `s` = `AlterFileName` result, a UTF-8 file name, `len` bytes (the Name part) | **no**. A is the primary path. This is a defect today: UTF-8 bytes are measured as code-page characters, so the label rect of `CFilesBox::GetIndex(..., labelRect)` is too wide for non-ASCII names | none | should match the W measure in fileswn4:747/760 and filesmap:153 | CONVERT-UTF8FIRST (SalU8ToW like filesmap.cpp:151) |
| filesbx2.cpp:230 | TextOut | `column->Name`: core `LoadStr(IDS_COLUMN_NAME_*)` (fileswn9:2310/2348, salamdr4:1832), plug-in columns (CColumn::Name, no UTF-8 contract in spl_com.h:477 → CP) | no | none | draw ↔ 249 (sort arrow x) / 265 | CONVERT-ACP |
| filesbx2.cpp:249 | GetTextExtentPoint32 | same `column->Name` | no | `sz.cx` positions the sort arrow and the "Ext" label | ↔ 230 | CONVERT-ACP |
| filesbx2.cpp:265 | GetTextExtentPoint32 | same | no | `sz.cx` | ↔ 230/270 | CONVERT-ACP |
| filesbx2.cpp:270 | TextOut | `colExtStr` = `ColExtStr` = `LoadStr(IDS_COLUMN_NAME_EXT)` stored after the NUL of Name (salamdr1:923, fileswn9:2354) | no | none | draw ↔ 275 | CONVERT-ACP |
| filesbx2.cpp:275 | GetTextExtentPoint32 | same `colExtStr` | no | `sz.cx` positions the sort arrow | ↔ 270 | CONVERT-ACP |
| filesbx2.cpp:344 | GetTextExtentPoint32 | `column->Name` (SetMinWidths) | no | `MinWidth` | must equal 230/249 | CONVERT-ACP |
| filesbx2.cpp:358 | GetTextExtentPoint32 | `colExtStr` (SetMinWidths) | no | `MinWidth` | must equal 270/275 | CONVERT-ACP |
| filesbx2.cpp:401 | GetTextExtentPoint32 | `column->Name` (HitTest: where "Ext" starts) | no | x threshold | must equal 249 | CONVERT-ACP |
| filesmap.cpp:156 | GetTextExtentPoint32 | UTF-8 file name (`AlterFileName`), or s==NULL/len 0 for ".." | yes, 150-153 | none | mirrors fileswn4 | CONVERT-UTF8FIRST (fallback: invalid UTF-8 name; could stay) |
| fileswn0.cpp:4473 | GetTextExtentPoint32 | quick-search prefix of the UTF-8 formatted name (`qsLen` bytes) | yes, 4467-4471 | `s.cx` places the caret | ↔ panel W drawing | CONVERT-UTF8FIRST (fallback for invalid UTF-8; could stay) |
| fileswn5.cpp:2860 | GetTextExtentPoint32 | `text`: caller 3050 = `formatedFileName` (UTF-8); caller 2915 = UTF-8 from `GetWindowTextW`+`SalWToU8`, or CP from `GetWindowTextA` when that does not fit | **no**. A is the primary path. This is a defect today: UTF-8 bytes are measured as CP, so the quick-rename editor is too wide for non-ASCII names | none | sizes the edit control (Unicode) | NEEDS-CARE: measure W (pass the WCHAR text; 2915 already has `buffW`). If only char* is kept: UTF8FIRST + CP_ACP fallback |
| fileswn9.cpp:1838 | GetTextExtentPoint32 | drag image text: `ExpandPluralFilesDirs(..., TRUE)` (UTF-8, feature 156) or a UTF-8 file name | yes, 1835-1836 (`SalU8ToWDisplayAlloc`, which is lenient: NULL only on OOM) | width of the bitmap | ↔ 1888/1897 | CONVERT-UTF8FIRST (A reachable only on OOM; may stay) |
| fileswn9.cpp:1888 | DrawText | same | yes, 1885-1886 | none | ↔ 1838 | CONVERT-UTF8FIRST (OOM-only) |
| fileswn9.cpp:1897 | DrawText (mask DC) | same | yes, 1894-1895 | none | ↔ 1838 | CONVERT-UTF8FIRST (OOM-only) |
| finddlg1.cpp:4080 | DrawText DT_PATH_ELLIPSIS (no DT_MODIFYSTRING) | `SearchingText` = `LoadStrU8(IDS_FF_SEARCHING)` + UTF-8 path (feature 127) | yes, 4073-4077 | none | draw only | CONVERT-UTF8FIRST |
| finddlg1.cpp:4310 | ExtTextOut "" | - | - | - | - | NO-TEXT |
| finddlg1.cpp:4339 | DrawText (after `PathCompactPath` A) | `item2->Path` (UTF-8 found-file path) | yes, 4326-4334 | `PathCompactPathA` changes the buffer in place; no offsets kept | draw only | CONVERT-UTF8FIRST (fallback: CP_ACP→W + `PathCompactPathW`) |
| finddlg2.cpp:576 | DrawText | `CFindTBHeader::Text` = `sprintf(Text, GetWindowTextA(own window), foundCount)` (finddlg2:466-467). The format is the window text = template/LoadStr text read back in CP_ACP; `%d` is ASCII | no | none | draw only | CONVERT-ACP (read W, or convert Text with CP_ACP) |
| gui.cpp:195 | ExtTextOut "" | - | - | - | - | NO-TEXT |
| gui.cpp:208 | ExtTextOut "" | - | - | - | - | NO-TEXT |
| gui.cpp:221 | ExtTextOut "" | - | - | - | - | NO-TEXT |
| gui.cpp:245 | GetTextExtentPoint32 | `CProgressBar::Text`. Set only by plug-ins through `CGUIProgressBar::SetProgress(2)` (plugins3:50-58); spl_gui.h:87 has no encoding (FTP passes `LoadStr`, CP, ftp/dialogs5.cpp:711). Otherwise `"%d %%"` (ASCII) | no | `sz` centres the text | ↔ 262/270 | CONVERT-ACP |
| gui.cpp:262 | ExtTextOut (clipped, left part) | same | no | none | ↔ 245 | CONVERT-ACP |
| gui.cpp:270 | ExtTextOut (clipped, right part) | same | no | none | ↔ 245 | CONVERT-ACP |
| gui.cpp:1501 | ExtTextOut NULL,0 | - | - | - | - | NO-TEXT |
| gui.cpp:1895 | DrawState DST_BITMAP\|DSS_DISABLED | bitmap, not text | - | - | - | NO-TEXT |
| gui.cpp:1926 | DrawText (DT_HIDEPREFIX optional) | `CButton` caption = `GetWindowTextA(HWindow)` | no | none (the `&` prefix is handled by DrawText) | draw only | CONVERT-ACP (read W) |
| gui.cpp:2624 | ExtTextOut NULL,0 | - | - | - | - | DEAD (gui.cpp:2602-2633) |
| gui.cpp:2695 | DrawText "ABC" | literal | no | none | draw only | ASCII-ONLY |
| gui.cpp:2900 | DrawText (DT_HIDEPREFIX/DT_PREFIXONLY) | `CToolbarHeader` caption = `GetWindowTextA(HWindow, buff, 100)` | no | none | draw only | CONVERT-ACP (read W) |
| gui.cpp:3307 | ExtTextOut "" | - | - | - | - | DEAD (gui.cpp:2991-3315, CAnimate) |
| gui.cpp:3434 | GetTextExtentPoint32 " " | literal space | no | `spaceWidth` is added between the W-measured label widths (3453 `GetTextExtentPoint32W`) | pairs with W measures | ASCII-ONLY (convert to `L" "` for consistency) |
| gui.cpp:3639 | GetTextExtentPoint32 " " | literal space | no | same, ArrangeHorizontalLines; the labels are measured W | pairs with W | ASCII-ONLY (L" " for consistency) |
| gui.cpp:3739 | GetTextExtentPoint32 " " | literal space | no | same | pairs with W | ASCII-ONLY (L" " for consistency) |
| logo.cpp:64 | GetTextExtentPoint32 | `"Tandem "` literal | no | `s1.cx` = x of part 2 | ↔ 75/77 | ASCII-ONLY |
| logo.cpp:65 | GetTextExtentPoint32 | `"Commander"` literal | no | fit test | ↔ 77 | ASCII-ONLY |
| logo.cpp:75 | TextOut | `"Tandem "` | no | none | ↔ 64 | ASCII-ONLY |
| logo.cpp:77 | TextOut | `"Commander"` | no | none | ↔ 64/65 | ASCII-ONLY |
| logo.cpp:91 | ExtTextOut "" | - | - | - | - | NO-TEXT |
| logo.cpp:196 | DrawText (`CSplashScreen::PaintText`) | callers: `SALAMANDER_TEXT_VERSION` (ASCII); `VERSINFO_COPYRIGHT_TANDEM` / `_OPENSAL` (versinfo.rh2:30-31, "Copyright ©" narrow literal); status texts from `IfExistSetSplashScreenText(LoadStr(IDS_STARTUP_*))` (CP; icncache:1156, mainwnd2, salamdr1/2) | no | none | draw only | NEEDS-CARE: LoadStr status = CONVERT-ACP. The "©" literal is **not** runtime-CP_ACP. No `/utf-8` or `/execution-charset` in sal_base.props (only `/MP /J`), so MSVC stores "©" in the *build machine's* code page (0xA9 for 1250/1252). Under UTF-8 ACP, CP_ACP conversion gives U+FFFD, exactly the spec's "Copyright �". It needs a wide/known-encoding literal (e.g. `L"Copyright © ..."` or a UTF-8 literal + UTF-8 conversion) |
| logo.cpp:237 | ExtTextOut "" | - | - | - | - | NO-TEXT |
| logo.cpp:663 | ExtTextOut "" | - | - | - | - | NO-TEXT |
| mainwnd1.cpp:1448 | GetTextExtentPoint32 "..." | literal | no | `TextEllipsisWidth`, used by the panel's W ellipsis logic (fileswn4 `L"..."`) | pairs with W draws of `L"..."` | ASCII-ONLY (convert to `L"..."` for consistency) |
| mainwnd1.cpp:1486 | GetTextExtentPoint32 "..." | literal | no | `TextEllipsisWidthEnv` | pairs with W | ASCII-ONLY (L"..." for consistency) |
| menu1.cpp:341 | DrawText DT_CALCRECT | `ColumnL1` = part of `CMenuItem::String` before the first '\t'. Mixed: menu templates `LoadStr` (CP, menu2:1200/1249), shell items through `GetMenuItemInfoA` (CP_ACP, menu2:1006/1060), UTF-8 labels (paths, plug-ins, feature 010) | yes, 330-337 | none | measure → `ColumnL1Width` ↔ draw menu3:943/952/960 | CONVERT-UTF8FIRST (CP_ACP fallback; this is the feature's core) |
| menu1.cpp:356 | DrawText DT_CALCRECT | `ColumnL2` | yes, 345-352 | none | ↔ menu3:986/997/1007 | CONVERT-UTF8FIRST |
| menu1.cpp:371 | DrawText DT_CALCRECT | `ColumnR` (shortcut column) | yes, 360-367 | none | ↔ menu3:1034/1045/1054 | CONVERT-UTF8FIRST |
| menu3.cpp:943 | DrawText (grayed emboss) | `item->ColumnL1` | yes, 926-940 | none (DT_HIDEPREFIX handles `&`) | ↔ menu1:341 | CONVERT-UTF8FIRST |
| menu3.cpp:952 | DrawText | ColumnL1 | yes | none | ↔ menu1:341 | CONVERT-UTF8FIRST |
| menu3.cpp:960 | DrawText | ColumnL1 | yes | none | ↔ menu1:341 | CONVERT-UTF8FIRST |
| menu3.cpp:986 | DrawText | ColumnL2 | yes, 971 | none | ↔ menu1:356 | CONVERT-UTF8FIRST |
| menu3.cpp:997 | DrawText | ColumnL2 | yes | none | ↔ menu1:356 | CONVERT-UTF8FIRST |
| menu3.cpp:1007 | DrawText | ColumnL2 | yes | none | ↔ menu1:356 | CONVERT-UTF8FIRST |
| menu3.cpp:1034 | DrawText | ColumnR | yes, 1019 | none | ↔ menu1:371 | CONVERT-UTF8FIRST |
| menu3.cpp:1045 | DrawText | ColumnR | yes | none | ↔ menu1:371 | CONVERT-UTF8FIRST |
| menu3.cpp:1054 | DrawText | ColumnR | yes | none | ↔ menu1:371 | CONVERT-UTF8FIRST |
| menubar.cpp:203 | DrawText | `item->String`, `ColumnL1Len` (main menu captions: LoadStr CP / UTF-8) | yes, 195-200 | none | draw ↔ 275 (`MinWidth`, also HitTest) | CONVERT-UTF8FIRST |
| menubar.cpp:275 | DrawText DT_CALCRECT | same | yes, 266-272 | `MinWidth` | ↔ 203 | CONVERT-UTF8FIRST |
| msgbox.cpp:263 | GetTextExtentExPoint (alpDx) | `src` = message body when not valid UTF-8 (CP text) | the W twin `DuplicateStrAndInsertEOLsW` (283-304) is chosen by the caller at 690 | **yes**: per-byte `alpDx[i+1]`, the per-unit advances go to `SalMsgWrapBreaks`, and '\n' is inserted at byte positions | its result is measured at 705 and shown by `SetDlgItemText` A at 706 | NEEDS-CARE: drop the A route. Convert the CP body with CP_ACP → W, then `DuplicateStrAndInsertEOLsW` + `SetWindowTextW`. Then no index mapping is needed |
| msgbox.cpp:663 | DrawText DT_CALCRECT | `"ABCDEabcde12345"` literal | no | average char width | - | ASCII-ONLY |
| msgbox.cpp:682 | DrawText DT_CALCRECT (body) | `Text.Get()` when not valid UTF-8 (CP). The static shows it through `SalSetDlgItemTextU8` → `SetWindowTextA` → CP_ACP | yes, 680 (`bodyW`) | none | must measure what the static shows (CP_ACP) | CONVERT-UTF8FIRST (fallback CP_ACP) |
| msgbox.cpp:705 | DrawText DT_CALCRECT (wrapped body) | `newText` from 263 (CP) | yes, 689-697 | none | ↔ 706 SetDlgItemText A | CONVERT-UTF8FIRST (see 263) |
| msgbox.cpp:724 | DrawText DT_CALCRECT (shrink loop) | `Text.Get()` (CP) | yes, 721-722 | none | same | CONVERT-UTF8FIRST |
| msgbox.cpp:736 | DrawText DT_CALCRECT | `urlText` = `URLText` or `URL` (plug-in/core). **Displayed** with `SalSetDlgItemTextU8` (UTF-8 first, 480) but **measured** A only | **no** | `urlR.bottom` (height only) | ↔ display 480 | CONVERT-UTF8FIRST (match `SalSetDlgItemTextU8`'s rule) |
| msgbox.cpp:743 | DrawText DT_CALCRECT DT_EXPANDTABS | `CheckText` (caller-supplied, CP in practice), displayed by `SetDlgItemText` A (544) → CP_ACP | no | `tRCheck` width | ↔ display 544 | CONVERT-ACP (it must follow the display: CP_ACP) |
| msgbox.cpp:749 | DrawText DT_CALCRECT | `hintLabel` (part of CheckText), displayed by `SetDlgItemText` A (523) | no | `hintWidth` | ↔ display 523 | CONVERT-ACP |
| msgbox.cpp:939 | GetTextExtentPoint32 | alias button name (`AliasBtnNames`, the "id\tname" list), displayed with `SalSetWindowTextU8` (922) | yes, 932-936 | `sz.cx` widens the button | ↔ display 922 | CONVERT-UTF8FIRST |
| pack3.cpp:1919 | GetTextExtentPoint32 | `CExecuteWindow::Text` = copy of `LoadStr(textResID)` (pack3:1884, only IDS_PACK_EXECUTING) | no | window size | ↔ 2009 | CONVERT-ACP (or store `LoadStrW`) |
| pack3.cpp:2009 | DrawText | same | no | none | ↔ 1919 | CONVERT-ACP |
| salamdr4.cpp:295 | GetTextExtentExPoint (fit + alpDx) | `CTruncatedString::Text` when not valid UTF-8 (CP format + substring) | yes, 175-271 (UTF-16 branch, maps U8 byte → WCHAR indices) | **yes**: `fitChars` is a byte count, then `memcpy(..., SubStrIndex + fitChars)` cuts at a byte (it can split a DBCS pair) | result → TruncatedText → msgbox display / measure | NEEDS-CARE: map CP byte offsets to UTF-16 (`MultiByteToWideChar(CP_ACP)` of the prefixes `Text[0..SubStrIndex)` and the substring). Simpler: convert Text to UTF-8 (`SalLegacyToU8`-like, recomputing SubStrIndex/SubStrLen) and reuse the W branch, which already gives UTF-8 |
| salamdr4.cpp:323 | GetTextExtentExPoint (alpDx, no fit) | same | same | **yes**: `alpDx[index]-alpDx[index-1]` per byte, cut at byte `index` | same | NEEDS-CARE (as 295) |
| salamdr4.cpp:328 | GetTextExtentPoint32 "..." | literal | no | ellipsis width | inside the CP branch | ASCII-ONLY (goes with 295/323) |
| stswnd.cpp:244 | GetTextExtentExPoint (AlpDX) | directory line `Text` (UTF-8 path + filter/quick-search text). `TextW` = `SalU8ToWDisplayAlloc` (lenient, NULL only on OOM) | yes, 241-242 | **yes**: AlpDX per byte; HotTrackItems Offset/Chars in bytes. For TextW they are remapped by `U8BytesToWChars` (372-384) | ↔ `DrawTextSeg` 735 | CONVERT-UTF8FIRST (A only on OOM; leave or drop. A CP fallback would need CP-byte→WCHAR mapping) |
| stswnd.cpp:345 | GetTextExtentExPoint (AlpDX) | bottom info line `Text`, SubTexts byte offsets (producers give UTF-8 offsets) | yes, 342-343 | same as 244 | ↔ 735 | CONVERT-UTF8FIRST (OOM only) |
| stswnd.cpp:735 | ExtTextOut (segment) | `Text + offset`, `count` bytes | yes, 732-733 | uses the byte Offset/Chars | ↔ 244/345 | CONVERT-UTF8FIRST (OOM only) |
| stswnd.cpp:744 | ExtTextOut "..." | literal | yes, 741-742 (`L"..."`) | none | - | ASCII-ONLY |
| stswnd.cpp:983 | GetTextExtentPoint32 | `Size` = `PrintDiskSize(buf, size, 0)` with the default `u8 = FALSE` (stswnd:621): CP units (LoadStr IDS_SIZE_*) + UTF-8 decimal separator (salamdr1:169, feature 041) | yes, 980-981 (`SizeW` = `SalU8ToWAlloc`, strict) | `SizeRect` | ↔ 1315 | CONVERT-UTF8FIRST + fix the producer: `PrintDiskSize(..., TRUE)` (mixed encodings, see summary) |
| stswnd.cpp:1315 | ExtTextOut | same `Size` | yes, 1312-1313 | none | ↔ 983 | CONVERT-UTF8FIRST (+ producer fix) |
| stswnd.cpp:2462 | GetTextExtentPoint32 | drag text = `GetItemText` (UTF-8 path part) | yes, 2459-2460 | bitmap size; caps at the monitor width, then DT_PATH_ELLIPSIS (no DT_MODIFYSTRING) | ↔ 2505 | CONVERT-UTF8FIRST |
| stswnd.cpp:2505 | DrawText DT_PATH_ELLIPSIS | same | yes, 2502-2503 | none | ↔ 2462 | CONVERT-UTF8FIRST |
| svg.cpp:223 | ExtTextOut "" | - | - | - | - | NO-TEXT |
| themes.cpp:169 | ExtTextOut NULL,0 | - | - | - | - | NO-TEXT |
| themes.cpp:175 | ExtTextOut NULL,0 | - | - | - | - | NO-TEXT |
| themes.cpp:182 | ExtTextOut NULL,0 | - | - | - | - | NO-TEXT |
| themes.cpp:188 | ExtTextOut NULL,0 | - | - | - | - | NO-TEXT |
| toolbar2.cpp:310 | DrawText DT_CALCRECT | `item->Text`/`TextLen`. Mixed: LoadStr (e.g. finddlg2:371 IDS_FINDTB_FOCUS), bottom-bar texts (toolbar4:1411 LoadStr, CP), UTF-8 (drive/hot-path/plug-in) | yes, 301-306 | none | ↔ 664/680 | CONVERT-UTF8FIRST |
| toolbar2.cpp:664 | DrawText (grayed emboss) | same | yes, 657-660 | none | ↔ 310 | CONVERT-UTF8FIRST |
| toolbar2.cpp:680 | DrawText | same | yes, 674-677 | none | ↔ 310, toolbar4:1505 | CONVERT-UTF8FIRST |
| toolbar3.cpp:507 | DrawText | customize-dialog list: `LoadStr(IDS_SEPARATOR)` (CP) or `AllItems[].Name` (toolbar4:1119 `LoadStr` CP; user-menu/plug-in names UTF-8) | yes, 500-504 | none | draw only | CONVERT-UTF8FIRST |
| toolbar4.cpp:1505 | DrawText DT_CALCRECT | `BottomTBData[][].Text` = `LoadStr(textResID)` split per key (toolbar4:1411-1432) | yes, 1496-1501 | `maxWidth` → item width | ↔ draw toolbar2:680 | CONVERT-UTF8FIRST (the source is always CP: CONVERT-ACP would be the strict choice; it must take the same decision as toolbar2:310/680) |
| viewer.cpp:754 | TextOut (via `MyTextOut`, mapped) | file content bytes in the viewer's code page | - | - | - | CONTENT |
| viewer.cpp:757 | TextOut (via `MyTextOut`) | file content | - | - | - | CONTENT |
| viewer.cpp:1696 | DrawTextEx DT_CALCRECT (one byte 0..255) | measures every byte of the viewer font for fixed pitch | - | - | - | CONTENT |
| common/sheets.cpp:636 | DrawText | `CTPHCaptionWindow::Text` = page `Title`. Core pages pass NULL, so the title is the W dialog caption converted by `WideCharToMultiByte(CP_ACP)` (sheets.cpp:1305-1314), which is lossy | no | none | draw only | CONVERT-ACP (better: keep the W caption). Also linked into tserver.vcxproj |

## Excluded files (claim check)

- **fileswn2.cpp**: the claim holds. Each of its 17 A `GetTextExtentPoint32` calls (4098...4635) is the
  `else` of a `SalU8ToW` → `GetTextExtentPoint32W` that comes just before it. 4393 measures the attribute
  letters, which are ASCII by construction.
- **fileswn4.cpp**: the claim holds only **partly**.
  - The draw/measure sites 750/762/781/819/827/945/980/995/1007/1018/1654/1667/2071/2090/2105 are fallbacks
    after `SalU8ToW`.
  - These fallbacks are also reached by valid *code-page* column text, not only by an invalid UTF-8 name:
    `PrintDiskSize(..., u8=FALSE)` units (salamdr4:1503/1510 Size column, fileswn4:1772 tile size) and
    `LoadStr(IDS_INVALID_DATEORTIME)` (fileswn4:1845/1861). Once their non-ASCII bytes make the text
    invalid UTF-8, they are drawn A.
  - **fileswn4.cpp:1125 `SplitText` and fileswn4.cpp:1702 `TruncateSringToFitWidth` are NOT fallbacks.**
    They measure UTF-8 bytes (file names in Icons/Thumbnails, tile lines) with `GetTextExtentExPointA` as
    the primary path.
    - Today the per-byte `DrawItemAlpDx` is wrong for every non-ASCII name, because each UTF-8 byte is
      measured as a code-page character.
    - The returned `out1Width/out2Width` centre the lines that 1651/1664 draw with W, so the centring and
      the "..." cut points are off.
    - These two need UTF-8-byte ↔ UTF-16-index mapping: convert to W, run `GetTextExtentExPointW`, and map
      the UTF-16 cut indices back to UTF-8 byte offsets (SnapToU8Boundary is no longer needed then).

## Other spellings / wrappers searched (core, not plug-ins)

- No `DrawTextExA`/`DrawStateA` with `DST_TEXT`/`DST_PREFIXTEXT` (the only `DrawState` is gui.cpp:1895,
  `DST_BITMAP`).
- No `GrayString`, `PolyTextOut`, `GetCharacterPlacement`, `TabbedTextOut`, `GetTabbedTextExtent`,
  `GetTextExtentPoint` (non-32), `GetCharWidth*`/`GetCharABCWidths*` in the core.
- No `#define` wrappers and no function pointers to these functions.
- `common/salmsgwrap.h` holds pure logic (`SalMsgWrapBreaks` template on advances). It makes no GDI call.
  Its `char` instantiation is used only by msgbox.cpp:263.
- Explicit `...A` spellings exist only in plug-ins (codeview/mdview darkmenu, dbviewer, filecomp).
- `tooltip.cpp:307` is W-only.
- src\translator (a separate tool, not tandemcommander.exe) has A sites: datacnfl:1631, wndlayt:173/441,
  wndtext:713. They are out of scope.

## Window A calls (user32/comctl32)

- `SetWindowTextA`, `SetDlgItemTextA`, `SendMessageA(WM_SETTEXT)`, `MessageBoxA`, `InsertMenuItemA` and
  `GetMenuItemInfoA` convert with the process ANSI code page (the same table `LoadStringA` uses).
- The comctl32 A messages (LVM_*A, TVM_*A, TB_*A, SB_SETTEXTA, TTM_*A) also convert with CP_ACP.
- So for code-page *bytes* they are consistent. No core call passes a code-page override (no
  `EM_SETTEXTEX` codepage, no CP_THREAD_ACP).
- **Exception (the bytes are not runtime-CP_ACP):** logo.cpp:723/724 `SetDlgItemText(...,
  VERSINFO_COPYRIGHT_TANDEM/_OPENSAL)` and plugins2.cpp:1599/1604 (internal plug-ins' copyright) pass the
  "©" literal compiled in the build machine's code page. Under UTF-8 ACP, 0xA9 is invalid, so it shows
  as U+FFFD.

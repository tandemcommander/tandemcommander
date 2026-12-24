# Contract - texts of the user interface (feature 546)

1. **Load**: core `LoadStrU8` / `LoadStrW`; plug-in `LoadStrU8` (`SplLoadStrU8`, kept until the unload) or `LoadStrW`. There is no `LoadStr` in
   the core or in a shipped plug-in. `LoadStrCodePage` (core) serves only the old services of the plug-in interface.
2. **Join**: every other part of the text is UTF-8 too: names, `GetErrorText`, numbers and dates (wide Windows functions). A buffer has room for
   three bytes per UTF-16 unit, or the text is on the heap; a text shortened on purpose is cut at a whole letter.
3. **Show**: `saltextu8.h` or a wide function. These helpers take UTF-8 first; a text that is not UTF-8 is read in the code page (older plug-ins).
   A UTF-8 text whose last letter was torn by a length is shown without that letter.
4. **A window whose procedure is a code-page one** gets its text by the registered message `SAL_WM_SETTEXTW` (`lParam` = UTF-16 text; answered with
   `SAL_SETTEXTW_DONE`), handled by winlib, winliblt, `CStaticText`, `CButton`. Without an answer `SetWindowTextW` is used.
   A control is subclassed with a procedure of its own kind (`AttachToWindowKeepKind`, `AttachToControl`, the constructor with a control id):
   with a code-page procedure a control reads its own text through the code page when it paints, and `LB_ADDSTRING`, `CB_ADDSTRING`,
   `EM_REPLACESEL` lose letters. A literal with a letter outside ASCII (`VERSINFO_COPYRIGHT`) is `SAL_U8_LITERAL(...)` or `L""`.
   Windows also takes the title of a dialog made by `DialogBoxParamA` / `CreateDialogParamA` and of a property page through the code page: `CDialog`,
   `CPropSheetPage`, `SalDialogBoxParamU8` and `SalCreateDialogParamU8` store the title of the template again in `WM_INITDIALOG`.
5. **Plug-in interface 113**: unchanged methods, structures and version. The program now also takes UTF-8 in: `CheckBoxText`, the titles of
   `DialogError` / `DialogQuestion`, the caption of `CreateSafeWaitWindow`, `CColumn::Name` / `Description`, `SetColumnName`,
   `GetNoItemsInPanelText`, the text of `SetProgress` / `SetProgress2`, the plug-in name of `LoadLanguageModule`. Texts a plug-in gets from the old
   services stay in the code page; `GetColumn` gives the standard columns' names in the code page.
6. **Guard**: `salnocptexts.h` (C4995) and `tools/check_cp_texts.py`; an exception is
   `#pragma warning(suppress : 4995) // code-page call: <reason>` or, for what only the script sees, `// code-page text: <reason>`.

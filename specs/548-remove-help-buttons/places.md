# Every place that opened, or offered, the manual (FR-001)

Measured on the tree before the feature (13c1d0fb1): `tools/check_help_ways.py` run over the old sources finds 344 places
(the list at the end holds the 320 calls and buttons with their old line numbers; the other 24 are the names of help files in texts and
two texts, rows *F1 in a dialog* and *Texts*); on the tree of the feature it finds 0 and lists the places that stay.
The ways that are no call and no button (modes, texts, tables) were found by reading and are in the first two tables.

## What became of them

| Kind of place | Where | Now |
|---|---|---|
| Help button in a dialog template | every `lang.rc` below | gone; the rest of its row is placed again (`probe/rmhelp548.py`), dialogs with a column of buttons closed up |
| Help button of a property sheet (`PSH_HASHELP`, `PSP_HASHELP`) | `src/dialogs4.cpp`, `src/common/sheets.cpp`; checkver, demoplug, demoview, filecomp, ftp, pictview, zip | flags and the button gone |
| Help button of a message box (`MSGBOXEX_HELP`) | command shell, command line, panels, user menu, Compare Directories, zip | flag gone; the box has OK only. `msgbox.cpp` still knows the flag for an older plug-in |
| Layout code that moved the button | `src/dialogs3.cpp`, `src/dialogs6.cpp`, `src/packac.cpp`; dbviewer, ftp, pictview, regedt, undelete | the button is no longer in the lists |
| F1 in a dialog (`WM_HELP`, `SetupWinLibHelp`, `IDHELP`) | `src/common/winlib.cpp`, every plug-in | swallowed: nothing opens. The hook of winliblt stays for a plug-in that brings its help file |
| F1 / Shift+F1, commands 2210 - 2214, the mode "What is This?" | `src/mainwnd1.cpp`, `src/mainwnd3.cpp`, `src/mainwnd4.cpp`, `src/menubar.cpp`, `src/menu2.cpp`, `src/toolbar*.cpp`, `src/salamand.rc` | the commands, the mode, its cursor and its accelerators are gone |
| Tool bar buttons 52 and 53 | `src/toolbar4.cpp` | retired entries: skipped when a stored bar is loaded, so its other buttons stay; gone from the stored text when the bar is stored again (customised, switched off or on) |
| Help menus | internal viewer, DB Viewer, PictView, File Comparator, Renamer, the window FTP Logs (the one of Find went in 019, its dead commands now) | entries of the manual gone; a menu that held nothing else is gone; *About* stays |
| Links | *Help* in the popup of regular expressions (Find, internal viewer, Renamer), *a comprehensive list of shortcuts* on the Keyboard page, *it is not secure* in FTP (dialogs 560, 920) | the first two gone; in FTP the words stay as a plain text (they are a warning), no tab stop |
| Texts | "... see Help" of the user menu's *too long* message; "see Tandem Commander documentation" in the status bar of the Registry Editor's Find (`IDS_REGEXPHELP`); the note about the Help menu in the compatibility-mode box (dialog 1050) | the sentence is gone |
| Help for a plug-in's menu item (`HelpForMenuItem`) | 7zip, checksum, checkver, demomenu, demoplug, demoview, diskmap, filecomp, ftp, mmviewer, pictview, regedt, renamer, undelete, zip | the function is part of the interface; the shipped ones answer FALSE and the program does not ask |

## What stays, and why

| Place | Why |
|---|---|
| `SetHelpFileName`, `OpenHtmlHelp`, `OpenHtmlHelpForSalamander`, `MSGBOXEX_HELP`, `HelpForMenuItem`, `SetHelpMode`, `SetupWinLibHelp` | the plug-in interface and the library of plug-ins: `contracts/help-services.md`. Only a plug-in that brings its own help file sees a window |
| *Help* menu of the main window with *About*, *Check for New Version* and the web pages; *About* of every plug-in | not the manual (FR-007) |
| "mask hints", "line hints" and the other small help links of the dialogs | shown from the program's own texts (FR-007) |
| "Help Directory" in the dialog that chooses the language | information from the language file, opens nothing |
| `IDH_*` numbers of the dialogs | numbers in the sources; they show nothing |
| The labels "Help" and "CtxHelp" of the bar of function keys (`src/toolbar*.cpp`, `src/lang`) | not shown since feature 019 |
| `help/src` | the sources of the old manual; not built, not shipped |

## The list (old line numbers)

**`src/cmdshell.cpp`**

- 54: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`
- 162: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`

**`src/common/winlib.cpp`**

- 102: `BOOL SetupWinLibHelp(CWinLibHelp* winLibHelp)`
- 718: `case IDHELP:`

**`src/common/winlib.h`**

- 44: `BOOL SetupWinLibHelp(CWinLibHelp* winLibHelp);`

**`src/consts.h`** (some stay, marked `// help way:`)

- 57: `BOOL OpenHtmlHelp(char* helpFileName, HWND parent, CHtmlHelpCommand command, DWORD_PTR dwData, BOOL quiet);`

**`src/dialogs3.cpp`**

- 954: `hdwp = OffsetControl(hdwp, IDHELP, yOffset);`
- 1304: `static const int buttons[] = {IDOK, IDCANCEL, IDHELP};`

**`src/dialogs4.cpp`**

- 795: `PSH_NOAPPLYNOW | PSH_HASHELP,`

**`src/dialogs5.cpp`**

- 4068: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, CM_HELP_KEYBOARD, FALSE);`

**`src/dialogs6.cpp`**

- 1613: `hdwp = OffsetControl(hdwp, IDHELP, yOffset);`

**`src/editwnd.cpp`**

- 522: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`

**`src/fileswn0.cpp`**

- 2270: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`

**`src/fileswn2.cpp`**

- 879: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`
- 958: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`

**`src/fileswn5.cpp`**

- 702: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`
- 1183: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`
- 1541: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`

**`src/finddlg1.cpp`**

- 3699: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, IDH_REGEXP, FALSE);`
- 4132: `OpenHtmlHelp(NULL, HWindow, HHCDisplayTOC, 0, TRUE); // avoid two message boxes in a row`
- 4139: `OpenHtmlHelp(NULL, HWindow, command, dwData, FALSE);`

**`src/lang/lang.rc`**

- 83: IDD_SELECTMASK - `PUSHBUTTON "Help",IDHELP,135,50,50,14`
- 96: IDD_DESELECTMASK - `PUSHBUTTON "Help",IDHELP,135,50,50,14`
- 304: IDD_COPYMOVEDIALOG - `PUSHBUTTON "Help",IDHELP,147,43,50,14`
- 315: IDD_COPYMOVEDIALOG_CB - `PUSHBUTTON "Help",IDHELP,147,43,50,14`
- 327: IDD_COPYMOVEDIALOG_CB_BT - `PUSHBUTTON "Help",IDHELP,161,43,50,14`
- 339: IDD_COPYMOVEDIALOG_CB_BTSML - `PUSHBUTTON "Help",IDHELP,153,43,50,14`
- 376: IDD_COPYMOVEMOREDIALOG - `PUSHBUTTON "Help",IDHELP,186,191,50,14`
- 411: IDD_SIZERESULTS - `PUSHBUTTON "Help",IDHELP,131,169,50,14`
- 634: IDD_ATTRIBUTES - `PUSHBUTTON "Help",IDHELP,126,181,50,14`
- 721: IDD_CFGIMPORT_SOURCE - `PUSHBUTTON "Help",IDHELP,323,249,50,14`
- 739: IDD_CFGIMPORT_GROUPS - `PUSHBUTTON "Help",IDHELP,323,249,50,14`
- 758: IDD_CFGIMPORT_PASSWORD - `PUSHBUTTON "Help",IDHELP,323,249,50,14`
- 773: IDD_CFGIMPORT_PREVIEW - `PUSHBUTTON "Help",IDHELP,323,249,50,14`
- 787: IDD_CFGIMPORT_RESULT - `PUSHBUTTON "Help",IDHELP,323,249,50,14`
- 838: IDD_DRIVEINFO - `PUSHBUTTON "Help",IDHELP,199,268,50,14`
- 864: IDD_CHANGECASE - `PUSHBUTTON "Help",IDHELP,148,173,50,14`
- 891: IDD_CHANGECODING - `PUSHBUTTON "Help",IDHELP,134,174,50,14`
- 906: IDD_CHANGEFILTER - `PUSHBUTTON "Help",IDHELP,151,73,50,14`
- 926: IDD_ENTERPASSWD - `PUSHBUTTON "Help",IDHELP,159,95,50,14`
- 1075: IDD_CHANGEDIR - `PUSHBUTTON "Help",IDHELP,164,55,50,14`
- 1121: IDD_PACK - `PUSHBUTTON "Help",IDHELP,147,91,50,14`
- 1140: IDD_UNPACK - `PUSHBUTTON "Help",IDHELP,147,134,50,14`
- 1369: IDD_FILELIST - `PUSHBUTTON "Help",IDHELP,186,115,50,14`
- 1384: IDD_TASKLIST - `PUSHBUTTON "Help",IDHELP,267,129,50,14`
- 1399: IDD_CHANGEICON - `PUSHBUTTON "Help",IDHELP,149,174,50,14`
- 1435: IDD_PLUGINS - `PUSHBUTTON "&Help",IDHELP,331,231,50,14,WS_GROUP`
- 1455: IDD_PLUGINKEYS - `PUSHBUTTON "Help",IDHELP,278,165,50,14`
- 1471: IDD_USERMENUCOMPAREARGS - `PUSHBUTTON "Help",IDHELP,180,79,50,14`
- 1519: IDD_FINDIGNORE - `PUSHBUTTON "Help",IDHELP,258,163,50,14`
- 1545: IDD_FINDSETTINGS - `PUSHBUTTON "Help",IDHELP,253,197,50,14`
- 1587: IDD_FINDADVANCED - `PUSHBUTTON "Help",IDHELP,170,199,50,14`
- 1602: IDD_AUTOCONF - `PUSHBUTTON "Help",IDHELP,354,133,50,14`
- 1614: IDD_ACDRIVES - `PUSHBUTTON "Help",IDHELP,223,158,50,14`
- 1628: IDD_ARCHIVEUPDATE - `PUSHBUTTON "&Help",IDHELP,218,73,77,14`
- 1646: IDD_CUSTOMIZETOOLBAR - `PUSHBUTTON "&Help",IDHELP,364,54,50,14`
- 1676: IDD_CONVERSION_TABLES - `PUSHBUTTON "&Help",IDHELP,241,130,50,14`
- 1737: IDD_SKILLLEVEL - `PUSHBUTTON "Help",IDHELP,152,109,50,14`
- 1789: IDD_SHARES - `PUSHBUTTON "Help",IDHELP,288,219,50,14`
- 1802: IDD_DISCONNECT - `PUSHBUTTON "Help",IDHELP,186,215,50,14`
- 1822: IDD_LOADSELECTION - `PUSHBUTTON "Help",IDHELP,129,138,50,14`
- 1835: IDD_SAVESELECTION - `PUSHBUTTON "Help",IDHELP,129,59,50,14`
- 1876: IDD_COMPAREDIRS - `PUSHBUTTON "Help",IDHELP,191,269,50,14`
- 1921: IDD_FIND_DUPLICATE - `PUSHBUTTON "Help",IDHELP,127,75,50,14`
- 1934: IDD_FIND_LOG - `PUSHBUTTON "Help",IDHELP,329,201,50,14`
- 2174: IDD_SETSPEEDLIM - `PUSHBUTTON "Help",IDHELP,151,67,50,14`
- 2215: IDD_CHANGE_MASTERPWD - `PUSHBUTTON "Help",IDHELP,144,114,50,14`
- 2228: IDD_REMOVE_MASTERPWD - `PUSHBUTTON "Help",IDHELP,150,114,50,14`
- 2241: IDD_ENTER_MASTERPWD - `PUSHBUTTON "Help",IDHELP,148,43,50,14`
- 2264: IDD_FINDSET - `PUSHBUTTON "Help",IDHELP,139,122,50,14`
- 2295: IDD_VIEWERGOTOOFFSET - `PUSHBUTTON "Help",IDHELP,135,59,50,14`

**`src/lang/lang.rc2`**

- 95: IDM_VIEWERMENU - `MENUITEM "&Contents\tF1", CM_VIEWERHLP_INTRO`

**`src/lang/texts.rc2`**

- 160: `IDS_MENU_HELP_CONTENTS, "&Contents\tF1"`
- 164: `IDS_MENU_HELP_CONTEXT, "&What is This?\tShift+F1"`
- 787: `IDS_TBTT_CONTEXTHELP, "What is This?\tShift+F1"`

**`src/mainwnd3.cpp`** (some stay, marked `// help way:`)

- 144: `OpenHtmlHelp(NULL, MainWindow->HWindow, HHCDisplayContext, (UINT)helpInfo->dwContextId, FALSE); // MSGBOXEX_PA`
- 154: `OpenHtmlHelp(NULL, hWindow, HHCDisplayContext, helpID, FALSE);`
- 169: `BOOL OpenHtmlHelp(char* helpFileName, HWND parent, CHtmlHelpCommand command, DWORD_PTR dwData, BOOL quiet)`
- 330: `HtmlHelpW(NULL, mainHelpW, HH_DISPLAY_TOC, 0); // ignore potential error; feature 520: wide (UTF-8 path)`
- 351: `helpWnd = HtmlHelpW(NULL, helpPathW, uCommand, dwData);`
- 355: `helpWnd = HtmlHelpA(NULL, helpPath, uCommand, dwData);`
- 362: `if (HtmlHelpW(NULL, NULL, HH_GET_LAST_ERROR, (DWORD_PTR)&lasterror) != NULL) // no path: the same struct for A`
- 3070: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, IDH_SYSMENUCMDS, FALSE);`
- 3076: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, nItemID, FALSE);`
- 3179: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, id, FALSE);`
- 3708: `OpenHtmlHelp(NULL, HWindow, HHCDisplayTOC, 0, TRUE); // we don't want two message boxes in a row`
- 3734: `OpenHtmlHelp(NULL, HWindow, command, dwData, FALSE);`
- 5216: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`
- 5244: `params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;`

**`src/mainwnd4.cpp`**

- 2174: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, dwContext, FALSE);`

**`src/msgbox.cpp`** (some stay, marked `// help way:`)

- 77: `if (Flags & MSGBOXEX_HELP)`
- 112: `if (Flags & MSGBOXEX_HELP)`
- 831: `if (flagsMisc & MSGBOXEX_HELP)`
- 840: `btnID[btnCount++] = IDHELP;`
- 1134: `if (Flags & MSGBOXEX_HELP)`
- 1135: `DialogProc(WM_COMMAND, IDHELP, 0);`
- 1149: `case IDHELP:`
- 1223: `if (uType & MSGBOXEX_HELP)`
- 1226: `uType &= ~MSGBOXEX_HELP;`

**`src/packac.cpp`**

- 379: `GetWindowRect(GetDlgItem(HWindow, IDHELP), &br);`
- 415: `hdwp = HANDLES(DeferWindowPos(hdwp, GetDlgItem(HWindow, IDHELP), NULL,`

**`src/plugins/7zip/7zip.cpp`**

- 134: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 167: `SalamanderGeneral->SetHelpFileName("7zip.chm");`
- 178: `SetupWinLibHelp(HTMLHelpCallback);`
- 1713: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/7zip/lang/lang.rc`**

- 88: IDD_CONFIGURATION - `PUSHBUTTON "Help",IDHELP,163,181,50,14`
- 121: IDD_NEWARCHIVE - `PUSHBUTTON "Help",IDHELP,230,204,50,14`

**`src/plugins/automation/entry.cpp`**

- 67: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 110: `SetupWinLibHelp(HTMLHelpCallback);`
- 113: `SalamanderGeneral->SetHelpFileName("automation.chm");`

**`src/plugins/automation/lang/lang.rc`**

- 78: IDD_CONFIG - `PUSHBUTTON "&Help",IDHELP,207,121,50,14`

**`src/plugins/checksum/checksum.cpp`**

- 84: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 119: `SalamanderGeneral->SetHelpFileName("checksum.chm");`
- 123: `SetupWinLibHelp(HTMLHelpCallback);`
- 350: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/checksum/lang/lang.rc`**

- 100: IDD_CONFIGURATION - `PUSHBUTTON "Help",IDHELP,124,88,50,14`

**`src/plugins/checkver/checkver.cpp`**

- 137: `SalGeneral->SetHelpFileName("checkver.chm");`
- 537: `SalGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/checkver/dialogs.cpp`**

- 58: `SalGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, IDD_INTERNET, FALSE);`
- 96: `case IDHELP:`
- 99: `SalGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, IDD_INTERNET, FALSE);`
- 287: `SalGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, IDD_CONFIGURATION, FALSE);`
- 297: `case IDHELP:`
- 300: `SalGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, IDD_CONFIGURATION, FALSE);`
- 601: `SalGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, IDD_MAIN, FALSE);`
- 663: `case IDHELP:`
- 666: `SalGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, IDD_MAIN, FALSE);`

**`src/plugins/checkver/lang/lang.rc`**

- 68: IDD_MAIN - `PUSHBUTTON "Help",IDHELP,279,220,50,14`
- 106: IDD_CONFIGURATION - `PUSHBUTTON "Help",IDHELP,301,227,50,14`
- 131: IDD_INTERNET - `PUSHBUTTON "Help",IDHELP,199,181,50,14`

**`src/plugins/dbviewer/dbviewer.cpp`**

- 260: `SalGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 305: `SetupWinLibHelp(HTMLHelpCallback);`
- 362: `SalGeneral->SetHelpFileName("dbviewer.chm");`
- 1894: `SalGeneral->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_INTRODUCTION, TRUE); // avoid showing two message box`
- 1911: `SalGeneral->OpenHtmlHelp(HWindow, command2, dwData, FALSE);`

**`src/plugins/dbviewer/dbviewer.rc2`**

- 34: IDA_ACCELERATORS - `VK_F1, CM_HELP_CONTENTS, VIRTKEY, NOINVERT`

**`src/plugins/dbviewer/dialogs.cpp`**

- 664: `static int moveIDs[] = {IDOK, IDCANCEL, IDHELP};`

**`src/plugins/dbviewer/lang/lang.rc`**

- 86: IDD_CONFIGURATION - `PUSHBUTTON "Help",IDHELP,223,85,50,14`
- 99: IDD_COLUMNS - `PUSHBUTTON "Help",IDHELP,225,159,50,14`
- 126: IDD_CSV_CONFIG - `PUSHBUTTON "Help",IDHELP,246,118,50,14`
- 148: IDD_FIND - `PUSHBUTTON "Help",IDHELP,140,110,50,14`

**`src/plugins/dbviewer/lang/lang.rc2`**

- 140: `IDS_MENU_HELP_CONTENTS, "&Contents\tF1"`

**`src/plugins/demomenu/demomenu.cpp`**

- 127: `SalamanderGeneral->SetHelpFileName("demomenu.chm");`

**`src/plugins/demomenu/menu.cpp`**

- 49: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/demoplug/demoplug.cpp`**

- 470: `SalamanderGeneral->SetHelpFileName("demoplug.chm");`

**`src/plugins/demoplug/dialogs.cpp`**

- 71: `: CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGEFIRST, IDD_CFGPAGEFIRST, PSP_HASHELP, NULL)`
- 136: `: CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGEVIEWER, IDD_CFGPAGEVIEWER, PSP_HASHELP, NULL)`
- 196: `LastCfgPage, PSH_USECALLBACK | PSH_NOAPPLYNOW | PSH_HASHELP,`

**`src/plugins/demoplug/lang/lang.rc`**

- 110: IDD_PATHDLG - `PUSHBUTTON "Help",IDHELP,136,55,50,14`

**`src/plugins/demoplug/menu.cpp`**

- 862: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/demoplug/viewer.cpp`**

- 99: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 107: `SetupWinLibHelp(HTMLHelpCallback);`

**`src/plugins/demoview/demoview.cpp`**

- 161: `SalamanderGeneral->SetHelpFileName("demoview.chm");`

**`src/plugins/demoview/dialogs.cpp`**

- 68: `: CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGEVIEWER, IDD_CFGPAGEVIEWER, PSP_HASHELP, NULL)`
- 128: `LastCfgPage, PSH_USECALLBACK | PSH_NOAPPLYNOW | PSH_HASHELP,`

**`src/plugins/demoview/menu.cpp`**

- 49: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/demoview/viewer.cpp`**

- 95: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 103: `SetupWinLibHelp(HTMLHelpCallback);`

**`src/plugins/diskmap/DiskMapPlugin/DiskMapPlugin.cpp`**

- 306: `SalamanderGeneral->SetHelpFileName("diskmap.chm");`
- 825: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/filecomp/dialogs2.cpp`**

- 93: `: CCommonPropSheetPage(NULL, HLanguage, IDD_CFGCOLORS, IDD_CFGCOLORS, PSP_HASHELP, NULL)`

**`src/plugins/filecomp/dialogs3.cpp`**

- 365: `: CCommonPropSheetPage(NULL, HLanguage, IDD_CFGDEFOPTIONS, IDD_CFGDEFOPTIONS, PSP_HASHELP, NULL)`

**`src/plugins/filecomp/dialogs4.cpp`**

- 16: `: CCommonPropSheetPage(NULL, HLanguage, IDD_CFGGENERAL, IDD_CFGGENERAL, PSP_HASHELP, NULL)`
- 253: `LastCfgPage, PSH_HASHELP | PSH_NOAPPLYNOW | PSH_USECALLBACK, NULL, &LastCfgPage,`

**`src/plugins/filecomp/dlg_com.cpp`**

- 420: `SG->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 434: `SetupWinLibHelp(HTMLHelpCallback);`

**`src/plugins/filecomp/filecomp.cpp`**

- 245: `SG->SetHelpFileName("filecomp.chm");`
- 888: `SG->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/filecomp/lang/lang.rc`**

- 101: IDM_MENU - `MENUITEM "&Contents\tF1", CM_HELP`
- 241: IDD_ADVANCEDOPTIONS - `PUSHBUTTON "Help",IDHELP,160,266,50,14`

**`src/plugins/filecomp/mainwnd.cpp`**

- 1721: `SG->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_INTRODUCTION, TRUE);`
- 1722: `SG->OpenHtmlHelp(HWindow, HHCDisplayTOC, 0, FALSE); // avoid showing two message boxes in a row`
- 1728: `SG->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_KEYBOARD, FALSE);`
- 1930: `SG->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_INTRODUCTION, FALSE);`
- 1931: `SG->OpenHtmlHelp(HWindow, HHCDisplayTOC, 0, TRUE); // avoid showing two message boxes in a row`

**`src/plugins/ftp/dialogs1.cpp`**

- 58: `CConfigPageGeneral::CConfigPageGeneral() : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGGENERAL, IDD_CFGGENERA`
- 221: `CConfigPageDefaults::CConfigPageDefaults() : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGDEFAULTS, IDD_CFGDEF`
- 681: `Config.LastCfgPage, PSH_HASHELP | PSH_USECALLBACK | PSH_NOAPPLYNOW,`
- 1551: `SalamanderGeneral->OpenHtmlHelpForSalamander(HWindow, HHCDisplayContext, HTMLHELP_SALID_PWDMANAGER, FALSE);`

**`src/plugins/ftp/dialogs2.cpp`**

- 733: `SalamanderGeneral->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_FTPLOGSWINDOW, FALSE);`
- 785: `SalamanderGeneral->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_FTPLOGSWINDOW, FALSE);`

**`src/plugins/ftp/dialogs3.cpp`**

- 12: `CConfigPageServers::CConfigPageServers() : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGSERVERTYPES, IDD_CFGSE`

**`src/plugins/ftp/dialogs4.cpp`**

- 1014: `HWND buttonHelp = GetDlgItem(HWindow, IDHELP);`
- 1100: `GetWindowRect(GetDlgItem(HWindow, IDHELP), &r9);`

**`src/plugins/ftp/dialogs5.cpp`**

- 1178: `hdwp = HANDLES(DeferWindowPos(hdwp, GetDlgItem(HWindow, IDHELP), NULL,`

**`src/plugins/ftp/dialogs6.cpp`**

- 168: `GetWindowRect(GetDlgItem(HWindow, IDHELP), &r2);`

**`src/plugins/ftp/dialogs7.cpp`**

- 975: `CConfigPageOperations::CConfigPageOperations() : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGOPERATIONS, IDD_`
- 1017: `CConfigPageOperations2::CConfigPageOperations2() : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGOPERATIONS2, I`

**`src/plugins/ftp/dialogs8.cpp`**

- 1301: `CConfigPageConfirmations::CConfigPageConfirmations() : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGCONFIRMATI`
- 1328: `CConfigPageAdvanced::CConfigPageAdvanced() : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGADVANCED, IDD_CFGADV`
- 1405: `CConfigPageLogs::CConfigPageLogs() : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGLOGS, IDD_CFGLOGS, PSP_HASHE`
- 2168: `SalamanderGeneral->OpenHtmlHelpForSalamander(HWindow, HHCDisplayContext, HTMLHELP_SALID_PWDMANAGER, FALSE);`

**`src/plugins/ftp/fs1.cpp`**

- 37: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 61: `SetupWinLibHelp(HTMLHelpCallback);`

**`src/plugins/ftp/ftp.cpp`**

- 314: `SalamanderGeneral->SetHelpFileName("ftp.chm");`

**`src/plugins/ftp/lang/lang.rc`**

- 223: IDD_CONNECT - `PUSHBUTTON "Help",IDHELP,358,142,50,14`
- 279: IDD_CONNECTADVANCED - `PUSHBUTTON "Help",IDHELP,200,279,50,14`
- 404: IDD_SENDCOMMANDDLG - `PUSHBUTTON "Help",IDHELP,177,79,50,14`
- 458: IDD_EDITSERVERTYPE - `PUSHBUTTON "Help",IDHELP,364,221,50,14`
- 481: IDD_EDITSRVTYCOLUMN - `PUSHBUTTON "Help",IDHELP,157,113,50,14`
- 498: IDD_SRVTYPETESTPARSER - `PUSHBUTTON "Help",IDHELP,352,241,50,14`
- 524: IDD_OPERATIONDLG - `PUSHBUTTON "Help",IDHELP,341,100,50,14`
- 552: IDD_COPYMOVEDLG - `PUSHBUTTON "Help",IDHELP,157,42,50,14`
- 600: IDD_CHANGEATTRSDLG - `PUSHBUTTON "Help",IDHELP,174,178,50,14`
- 668: IDD_SOLVEITEMERRDETAILED - `PUSHBUTTON "Help",IDHELP,231,88,50,14`
- 693: IDD_SOLVEITEMERRDETAILEDEX - `PUSHBUTTON "Help",IDHELP,285,88,50,14`
- 716: IDD_SOLVEITEMERRDETAILED2 - `PUSHBUTTON "Help",IDHELP,231,101,50,14`
- 740: IDD_SOLVEITEMERRDETAILED3 - `PUSHBUTTON "Help",IDHELP,207,101,50,14`
- 766: IDD_SOLVEITEMERRDETAILED3EX - `PUSHBUTTON "Help",IDHELP,285,101,50,14`
- 789: IDD_SOLVEITEMERRSIMPLE - `PUSHBUTTON "Help",IDHELP,232,70,50,14`
- 812: IDD_SOLVEITEMERRSIMPLEEX - `PUSHBUTTON "Help",IDHELP,309,70,55,14`
- 835: IDD_SOLVEITEMERRASCIITR - `PUSHBUTTON "Help",IDHELP,281,70,50,14`
- 857: IDD_SOLVEITEMERRUNKATTR - `PUSHBUTTON "Help",IDHELP,231,70,50,14`
- 893: IDD_SOLVEITEMSETNEWATTR - `PUSHBUTTON "Help",IDHELP,189,144,50,14`
- 913: IDD_SOLVELOWMEMORYERR - `PUSHBUTTON "Help",IDHELP,205,46,50,14`
- 930: IDD_SOLVEITEMSIMPLEERR - `PUSHBUTTON "Help",IDHELP,231,46,50,14`
- 947: IDD_SOLVESERVERCMDERR - `PUSHBUTTON "Help",IDHELP,205,82,50,14`
- 966: IDD_SOLVESERVERCMDERR2 - `PUSHBUTTON "Help",IDHELP,210,106,50,14`
- 991: IDD_SOLVESERVERCMDERR2EX - `PUSHBUTTON "Help",IDHELP,285,106,50,14`
- 1014: IDD_SOLVESERVERCMDERR3 - `PUSHBUTTON "Help",IDHELP,205,70,50,14`
- 1068: IDD_PROXYSERVER - `PUSHBUTTON "Help",IDHELP,173,210,50,14`
- 1190: IDM_LOGSMENU - `MENUITEM "&FTP Logs\tF1", CM_HELPFORLOGSWND`

**`src/plugins/ftp/menu.cpp`**

- 315: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/mmviewer/mmviewer.cpp`**

- 293: `SalGeneral->SetHelpFileName("mmviewer.chm");`
- 1251: `SalGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/nethood/entry.cpp`**

- 107: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 144: `SalamanderGeneral->SetHelpFileName("nethood.chm");`
- 167: `SetupWinLibHelp(HTMLHelpCallback);`

**`src/plugins/nethood/lang/lang.rc`**

- 80: IDD_CONFIG - `PUSHBUTTON "Help",IDHELP,140,106,50,14`

**`src/plugins/pictview/dialogs.cpp`**

- 299: `: CCommonPropSheetPage(NULL, HLanguage, DLG_CFGPAGE_APPEARANCE, DLG_CFGPAGE_APPEARANCE, PSP_HASHELP, NULL)`
- 323: `: CCommonPropSheetPage(NULL, HLanguage, DLG_CFGPAGE_COLORS, DLG_CFGPAGE_COLORS, PSP_HASHELP, NULL)`
- 483: `: CCommonPropSheetPage(NULL, HLanguage, DLG_CFGPAGE_KEYBOARD, DLG_CFGPAGE_KEYBOARD, PSP_HASHELP, NULL)`
- 499: `: CCommonPropSheetPage(NULL, HLanguage, DLG_CFGPAGE_TOOLS, DLG_CFGPAGE_TOOLS, PSP_HASHELP, NULL)`
- 626: `: CCommonPropSheetPage(NULL, HLanguage, DLG_CFGPAGE_ADVANCED, DLG_CFGPAGE_ADVANCED, PSP_HASHELP, NULL)`
- 699: `G.LastCfgPage, PSH_USECALLBACK | PSH_NOAPPLYNOW | PSH_HASHELP,`
- 1558: `static int ids[] = {IDC_IMGEXIF_HIGHLIGHT, IDC_IMGEXIF_COPY, IDOK, IDCANCEL, IDHELP, IDC_IMGEXIF_GROUP};`

**`src/plugins/pictview/lang/lang.rc`**

- 186: DLG_IMGPROP - `PUSHBUTTON "Help",IDHELP,118,182,50,14`
- 222: DLG_IMGEXIF - `PUSHBUTTON "Help",IDHELP,334,132,50,14`
- 271: DLG_CAPTURE - `PUSHBUTTON "Help",IDHELP,120,172,50,14,BS_CENTER`
- 323: IDD_COPYTO - `PUSHBUTTON "Help",IDHELP,256,100,50,14`
- 391: IDD_PRINT - `PUSHBUTTON "Help",IDHELP,362,208,50,14`

**`src/plugins/pictview/lang/lang.rc2`**

- 600: `IDS_MENU_HELP_CONTENTS, "&Contents\tF1"`

**`src/plugins/pictview/pictview.cpp`**

- 595: `SalamanderGeneral->SetHelpFileName("pictview.chm");`
- 1440: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`
- 1450: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 1545: `SetupWinLibHelp(HTMLHelpCallback);`

**`src/plugins/pictview/pictview.rc2`**

- 81: IDA_ACCELERATORS - `VK_F1, CMD_HELP_CONTENTS, VIRTKEY, NOINVERT`

**`src/plugins/pictview/render1.cpp`**

- 4765: `SalamanderGeneral->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_INTRODUCTION, TRUE); // we do not want two mes`
- 4783: `SalamanderGeneral->OpenHtmlHelp(HWindow, command, dwData, FALSE);`

**`src/plugins/portables/fx.cpp`**

- 346: `SetupWinLibHelp(&CFxPluginInterface::WinLibHtmlHelpCallback);`
- 352: `SalamanderGeneral->SetHelpFileName(s);`
- 437: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/regedt/dialogs.cpp`**

- 84: `SG->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 92: `SetupWinLibHelp(HTMLHelpCallback);`

**`src/plugins/regedt/finddlg2.cpp`**

- 81: `GetWindowRect(GetDlgItem(HWindow, IDHELP), &br);`
- 170: `hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDHELP), NULL, //IDC_FIND_FINDNOW`

**`src/plugins/regedt/lang/lang.rc`**

- 151: IDD_SEARCH - `PUSHBUTTON "&Help",IDHELP,268,24,50,14,WS_GROUP`

**`src/plugins/regedt/menu.cpp`**

- 154: `SG->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/regedt/regedt.cpp`**

- 362: `SG->SetHelpFileName("regedt.chm");`

**`src/plugins/renamer/dialogs.cpp`**

- 41: `SG->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 60: `SetupWinLibHelp(HTMLHelpCallback);`

**`src/plugins/renamer/lang/lang.rc`**

- 229: IDD_CONFIG - `PUSHBUTTON "Help",IDHELP,200,142,50,14`

**`src/plugins/renamer/lang/lang.rc2`**

- 66: `IDS_MENU_BATCHRENDLG, "&Batch Rename Dialog\tF1"`

**`src/plugins/renamer/menu.cpp`**

- 76: `SG->OpenHtmlHelp(parent, HHCDisplayContext, IDH_BATCHRENAME, FALSE);`

**`src/plugins/renamer/renamer.cpp`**

- 220: `SG->SetHelpFileName("renamer.chm");`

**`src/plugins/renamer/rendlg.cpp`**

- 93: `{MNTT_IT, IDS_MENU_BATCHRENDLG, MNTS_ALL, IDHELP, -1, 0, NULL},`
- 2300: `SG->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_REGEXP, FALSE);`

**`src/plugins/undelete/lang/lang.rc`**

- 93: IDD_CONNECT - `PUSHBUTTON "Help",IDHELP,386,264,50,14`
- 140: IDD_CONFIG - `PUSHBUTTON "Help",IDHELP,201,80,50,14`
- 154: IDD_RESTORE - `PUSHBUTTON "Help",IDHELP,169,74,50,14`

**`src/plugins/undelete/undelete.cpp`**

- 219: `SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);`
- 249: `SalamanderGeneral->SetHelpFileName("undelete.chm");`
- 260: `SetupWinLibHelp(HTMLHelpCallback);`
- 434: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins/uniso/uniso.cpp`**

- 232: `SalamanderGeneral->SetHelpFileName("uniso.chm");`

**`src/plugins/zip/dialogs.cpp`**

- 282: `case IDHELP:`
- 283: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_EXPACKOPTIONS, FALSE);`
- 289: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_EXPACKOPTIONS, FALSE);`
- 869: `case IDHELP:`
- 870: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_CONFIG, FALSE);`
- 876: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_CONFIG, FALSE);`
- 2145: `case IDHELP:`
- 2146: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_CREATESFX, FALSE);`
- 2152: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_CREATESFX, FALSE);`

**`src/plugins/zip/dialogs2.cpp`**

- 156: `case IDHELP:`
- 157: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_ADVANCEDSE, FALSE);`
- 200: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_ADVANCEDSE, FALSE);`
- 289: `id == IDCANCEL || id == IDHELP)`
- 1811: `case IDHELP:`
- 1812: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_SFXTEXTS, FALSE);`
- 1818: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_SFXTEXTS, FALSE);`

**`src/plugins/zip/dialogs3.cpp`**

- 352: `case IDHELP:`
- 353: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_WAITFOR, FALSE);`
- 359: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_WAITFOR, FALSE);`
- 466: `case IDHELP:`
- 467: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_CHANGELANG, FALSE);`
- 472: `SalamanderGeneral->OpenHtmlHelp(Dlg, HHCDisplayContext, IDD_CHANGELANG, FALSE);`

**`src/plugins/zip/lang/lang.rc`**

- 93: IDD_EXPACKOPTIONS - `PUSHBUTTON "Help",IDHELP,221,180,55,14`
- 138: IDD_CONFIG - `PUSHBUTTON "Help",IDHELP,219,256,50,14`
- 270: IDD_ADVANCEDSE - `PUSHBUTTON "Help",IDHELP,188,283,50,14`
- 314: IDD_CREATESFX - `PUSHBUTTON "Help",IDHELP,136,94,50,14`
- 356: IDD_SFXTEXTS - `PUSHBUTTON "Help",IDHELP,186,333,50,14`
- 384: IDD_WAITFOR - `PUSHBUTTON "Help",IDHELP,148,128,50,14`
- 395: IDD_CHANGELANG - `PUSHBUTTON "Help",IDHELP,158,48,50,14`

**`src/plugins/zip/main.cpp`**

- 154: `SalamanderGeneral->SetHelpFileName("zip.chm");`
- 783: `SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);`

**`src/plugins.h`** (some stay, marked `// help way:`)

- 2461: `virtual void WINAPI SetHelpFileName(const char* chmName);`
- 2462: `virtual BOOL WINAPI OpenHtmlHelp(HWND parent, CHtmlHelpCommand command, DWORD_PTR dwData, BOOL quiet);`
- 2511: `virtual BOOL WINAPI OpenHtmlHelpForSalamander(HWND parent, CHtmlHelpCommand command, DWORD_PTR dwData, BOOL qu`

**`src/salamand.rc`**

- 147: IDA_VIEWERACCELS - `VK_F1, CM_VIEWERHLP_INTRO, VIRTKEY`

**`src/salamdr1.cpp`**

- 4609: `SetupWinLibHelp(&SalamanderHelp);`

**`src/viewer.cpp`**

- 556: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, IDH_REGEXP, FALSE);`

**`src/viewer3.cpp`**

- 2431: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, IDH_VIEWERKEYBOARD, FALSE);`
- 2437: `OpenHtmlHelp(NULL, HWindow, HHCDisplayTOC, 0, TRUE); // we do not want two message boxes in a row`
- 2438: `OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, IDH_VIEWERINTRO, FALSE);`

**`src/zip.cpp`** (some stay, marked `// help way:`)

- 4985: `void CSalamanderGeneral::SetHelpFileName(const char* chmName)`
- 4994: `BOOL CSalamanderGeneral::OpenHtmlHelp(HWND parent, CHtmlHelpCommand command, DWORD_PTR dwData, BOOL quiet)`
- 5004: `return ::OpenHtmlHelp(HelpFileName, parent, command, dwData, quiet);`
- 5008: `BOOL CSalamanderGeneral::OpenHtmlHelpForSalamander(HWND parent, CHtmlHelpCommand command, DWORD_PTR dwData, BO`
- 5026: `return ::OpenHtmlHelp(NULL, parent, command, newData, quiet);`
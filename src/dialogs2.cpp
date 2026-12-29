// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "cfgdlg.h"
#include "cfgstretch.h" // feature 569
#include "dialogs.h"
#include "usermenu.h"
#include "execute.h"
#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "gui.h"
#include "shellib.h"
#include "salwintext.h"
#include "salslgpick.h" // feature 472: the start-up language choice

//****************************************************************************
//
// CViewerMasksItem
//

// this number keeps growing - is used as a source for unique IDs
DWORD ViewerHandlerID = 0;

CViewerMasksItem::CViewerMasksItem(const char* masks, const char* command, const char* arguments, const char* initDir,
                                   int viewerType, BOOL oldType)
{
    CALL_STACK_MESSAGE7("CViewerMasksItem(%s, %s, %s, %s, %d, %d)",
                        masks, command, arguments, initDir, viewerType, oldType);
    OldType = oldType;
    Masks = NULL;
    Command = Arguments = InitDir = NULL;
    ViewerType = viewerType;
    HandlerID = ViewerHandlerID++;
    Set(masks, command, arguments, initDir);
}

CViewerMasksItem::CViewerMasksItem()
{
    CALL_STACK_MESSAGE1("CViewerMasksItem()");
    Masks = NULL;
    Command = Arguments = InitDir = NULL;
    ViewerType = VIEWER_EXTERNAL;
    HandlerID = ViewerHandlerID++;
    OldType = FALSE;
    Set("", "", "\"$(Name)\"", "$(FullPath)");
}

CViewerMasksItem::CViewerMasksItem(CViewerMasksItem& item)
{
    CALL_STACK_MESSAGE1("CViewerMasksItem(&)");
    Masks = NULL;
    Command = Arguments = InitDir = NULL;
    ViewerType = item.ViewerType;
    OldType = item.OldType;
    HandlerID = item.HandlerID;
    Set(item.Masks->GetMasksString(), item.Command, item.Arguments, item.InitDir);
}

CViewerMasksItem::~CViewerMasksItem()
{
    if (Masks != NULL)
        delete Masks;
    if (Command != NULL)
        free(Command);
    if (Arguments != NULL)
        free(Arguments);
    if (InitDir != NULL)
        free(InitDir);
}

BOOL CViewerMasksItem::IsGood()
{
    return Masks != NULL && Command != NULL && Arguments != NULL && InitDir != NULL;
}

BOOL CViewerMasksItem::Set(const char* masks, const char* command, const char* arguments, const char* initDir)
{
    CALL_STACK_MESSAGE5("CViewerMasksItem::Set(%s, %s, %s, %s)", masks, command, arguments, initDir);

    char* commandName = (char*)malloc(strlen(command) + 1);
    char* argumentsName = (char*)malloc(strlen(arguments) + 1);
    char* initDirName = (char*)malloc(strlen(initDir) + 1);

    if (Masks == NULL)
        Masks = new CMaskGroup;
    if (Masks == NULL || commandName == NULL || argumentsName == NULL || initDirName == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    Masks->SetMasksString(masks);
    strcpy(commandName, command);
    strcpy(argumentsName, arguments);
    strcpy(initDirName, initDir);

    if (Command != NULL)
        free(Command);
    if (Arguments != NULL)
        free(Arguments);
    if (InitDir != NULL)
        free(InitDir);

    Command = commandName;
    Arguments = argumentsName;
    InitDir = initDirName;

    return TRUE;
}

BOOL CViewerMasks::Load(CViewerMasks& source)
{
    CALL_STACK_MESSAGE1("CViewerMasks::Load()");
    CViewerMasksItem* item;
    DestroyMembers();
    int i;
    for (i = 0; i < source.Count; i++)
    {
        item = new CViewerMasksItem(*source[i]);
        if (!item->IsGood())
        {
            delete item;
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
        Add(item);
        if (!IsGood())
        {
            delete item;
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
    }
    return TRUE;
}

//****************************************************************************
//
// CEditorMasksItem
//

// this number keeps growing - is used as a source for unique IDs
DWORD EditorHandlerID = 0;

CEditorMasksItem::CEditorMasksItem(char* masks, char* command, char* arguments, char* initDir)
{
    CALL_STACK_MESSAGE5("CEditorMasksItem(%s, %s, %s, %s)", masks, command, arguments, initDir);
    Masks = new CMaskGroup;
    Command = Arguments = InitDir = NULL;
    HandlerID = EditorHandlerID++;
    Set(masks, command, arguments, initDir);
}

CEditorMasksItem::CEditorMasksItem()
{
    CALL_STACK_MESSAGE1("CEditorMasksItem()");
    Masks = new CMaskGroup;
    Command = Arguments = InitDir = NULL;
    HandlerID = EditorHandlerID++;
    Set("", "", "\"$(Name)\"", "$(FullPath)");
}

CEditorMasksItem::CEditorMasksItem(CEditorMasksItem& item)
{
    CALL_STACK_MESSAGE1("CEditorMasksItem(&)");
    Masks = new CMaskGroup;
    Command = Arguments = InitDir = NULL;
    HandlerID = item.HandlerID;
    Set(item.Masks->GetMasksString(), item.Command, item.Arguments, item.InitDir);
}

CEditorMasksItem::~CEditorMasksItem()
{
    if (Masks != NULL)
        delete Masks;
    if (Command != NULL)
        free(Command);
    if (Arguments != NULL)
        free(Arguments);
    if (InitDir != NULL)
        free(InitDir);
}

BOOL CEditorMasksItem::Set(const char* masks, const char* command, const char* arguments, const char* initDir)
{
    CALL_STACK_MESSAGE5("CEditorMasksItem::Set(%s, %s, %s, %s)", masks, command, arguments, initDir);
    char* commandName = (char*)malloc(strlen(command) + 1);
    char* argumentsName = (char*)malloc(strlen(arguments) + 1);
    char* initDirName = (char*)malloc(strlen(initDir) + 1);
    if (commandName == NULL || argumentsName == NULL || initDirName == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    if (Masks != NULL)
        Masks->SetMasksString(masks);
    strcpy(commandName, command);
    strcpy(argumentsName, arguments);
    strcpy(initDirName, initDir);

    if (Command != NULL)
        free(Command);
    if (Arguments != NULL)
        free(Arguments);
    if (InitDir != NULL)
        free(InitDir);

    Command = commandName;
    Arguments = argumentsName;
    InitDir = initDirName;
    return TRUE;
}

BOOL CEditorMasksItem::IsGood()
{
    return Masks != NULL && Command != NULL && Arguments != NULL && InitDir != NULL;
}

BOOL CEditorMasks::Load(CEditorMasks& source)
{
    CALL_STACK_MESSAGE1("CEditorMasks::Load()");
    CEditorMasksItem* item;
    DestroyMembers();
    int i;
    for (i = 0; i < source.Count; i++)
    {
        item = new CEditorMasksItem(*source[i]);
        if (!item->IsGood())
        {
            delete item;
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
        Add(item);
        if (!IsGood())
        {
            delete item;
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
    }
    return TRUE;
}

//
// ****************************************************************************
// CCommonDialog
//

void CCommonDialog::NotifDlgJustCreated()
{
    ArrangeHorizontalLines(HWindow);
    ThemeApplyToDialog(HWindow); // feature 028: dark title bar + control theming
}

INT_PTR
CCommonDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    // feature 028: central dark-theme WM_CTLCOLOR* handling for all dialogs
    INT_PTR themeResult;
    if (ThemeHandleCtlColor(uMsg, wParam, lParam, &themeResult))
        return themeResult;

    if (uMsg == ThemeSwitchedMessage()) // feature 552: the theme was switched while this dialog is open
    {
        ThemeApplyToDialog(HWindow);
        return TRUE;
    }

    switch (uMsg)
    {
    case WM_THEMECHANGED:
    case WM_SYSCOLORCHANGE:
    {
        // a visual-style refresh resets SetWindowTheme state and a system
        // color change may retint controls; re-apply the per-child theming
        // for open dialogs (feature 049, defects G2/G5; idempotent, strict
        // no-op for dialogs never darkened)
        ThemeApplyToDialog(HWindow);
        break;
    }

    case WM_INITDIALOG:
    {
        // prevent panels from refreshing on the background of modal dialogs or messageboxes
        if (Modal && MainWindow != NULL && Parent != NULL && Parent == MainWindow->HWindow)
        {
            BeginStopRefresh(FALSE, TRUE); // the sniffer takes a break
            CallEndStopRefresh = TRUE;
        }
        else
            CallEndStopRefresh = FALSE;

        // when opening the dialog set the plug-ins' msgbox parent to this dialog (main thread only)
        if (Modal && MainThreadID == GetCurrentThreadId())
        {
            HOldPluginMsgBoxParent = PluginMsgBoxParent;
            PluginMsgBoxParent = HWindow;
        }

        HWND hCenterBy;
        if (HCenterAgains != NULL)
            hCenterBy = HCenterAgains;
        else
            hCenterBy = Parent;

        if (hCenterBy != NULL)
            MultiMonCenterWindow(HWindow, hCenterBy, TRUE);
        else
            MultiMonCenterWindow(HWindow, NULL, FALSE);

        break;
    }

        /* j.r.: the VK_ESCAPE variant seems better because clicking IDCANCEL does not set a variable
    case WM_COMMAND:
    {
      if (LOWORD(wParam) == IDCANCEL) // measure to avoid interrupting panel listing after each ESC
        WaitForESCReleaseBeforeTestingESC = TRUE;
      break;
    }
    */

    case WM_DESTROY:
    {
        if (GetKeyState(VK_ESCAPE) & 0x8000) // measure to avoid interrupting panel listing after each ESC
            WaitForESCReleaseBeforeTestingESC = TRUE;

        // the dialog is closing - the user might have changed the clipboard
        // (for example pasted text from an editline), so we'll verify it
        IdleRefreshStates = TRUE;  // force the state variables check during the next Idle
        IdleCheckClipboard = TRUE; // also let the clipboard be checked

        // when closing the dialog restore the msgbox parent for plug-ins
        if (HOldPluginMsgBoxParent != NULL)
            PluginMsgBoxParent = HOldPluginMsgBoxParent;

        if (CallEndStopRefresh)
        {
            EndStopRefresh(TRUE, FALSE, TRUE); // the sniffer will start again now
            CallEndStopRefresh = FALSE;
        }
        break;
    }
    }

    return CDialog::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCommonPropSheetPage
//

void CCommonPropSheetPage::NotifDlgJustCreated()
{
    ArrangeHorizontalLines(HWindow);
    // feature 028: theme the page and (idempotently) the sheet frame around it
    ThemeApplyToDialog(HWindow);
    ThemeSubclassPropSheetFrame(::GetParent(HWindow));
}

INT_PTR
CCommonPropSheetPage::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    // feature 028: central dark-theme WM_CTLCOLOR* handling for config pages
    INT_PTR themeResult;
    if (ThemeHandleCtlColor(uMsg, wParam, lParam, &themeResult))
        return themeResult;

    // feature 049 (defect G2): re-apply after a visual-style refresh resets
    // the SetWindowTheme state (idempotent; no-op for never-darkened pages)
    if (uMsg == WM_THEMECHANGED)
        ThemeApplyToDialog(HWindow);

    if (uMsg == ThemeSwitchedMessage()) // feature 552: the theme was switched while the sheet is open
    {
        ThemeApplyToDialog(HWindow);
        ThemeSubclassPropSheetFrame(::GetParent(HWindow));
        return TRUE;
    }

    if (uMsg == WM_INITDIALOG) // feature 569: the page's own part is done, it still has its design width
        ElasticHorizontalLayout(CfgPageStretchTable, _countof(CfgPageStretchTable));

    return CPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CSizeResultsDlg
//

CSizeResultsDlg::CSizeResultsDlg(HWND parent, const CQuadWord& size, const CQuadWord& compressed,
                                 const CQuadWord& occupied, int files, int dirs, TDirectArray<CQuadWord>* sizes)
    : CCommonDialog(HLanguage, IDD_SIZERESULTS, IDD_SIZERESULTS, parent)
{
    Size = size;
    Compressed = compressed;
    Occupied = occupied;
    Files = files;
    Dirs = dirs;
    Sizes = sizes;
}

void CSizeResultsDlg::UpdateEstimate()
{
    // feature 465: the whole text, always terminated (an A read of 11 bytes left 'buf' unterminated
    // under the UTF-8 code page and atoi read on); a text that does not fit is not a number
    char buf[100];
    BOOL whole;
    SalGetDlgItemTextCp(HWindow, IDC_EST_CLUSTER, buf, _countof(buf), &whole); // code-page text: the digits of a number
    int bytesPerCluster = whole ? atoi(buf) : 0;

    if (Sizes != NULL && Sizes->IsGood() && bytesPerCluster > 0)
    {
        if (Sizes->Count != Files)
            TRACE_E("Sizes array is not consistent with number of files.");

        CQuadWord estimated(0, 0);
        CQuadWord s;
        int i;
        for (i = 0; i < Sizes->Count; i++)
        {
            s = Sizes->At(i);
            estimated += s - ((s - CQuadWord(1, 0)) % CQuadWord(bytesPerCluster, 0)) +
                         CQuadWord(bytesPerCluster - 1, 0);
        }

        // feature 067: u8=TRUE - the localized "bytes" plural must be UTF-8 to
        // compose with the UTF-8 number into a string the U8 sink can convert
        SalSetDlgItemTextU8(HWindow, IDC_EST_SIZE, PrintDiskSize(buf, estimated, 1, TRUE));

        if (estimated == CQuadWord(0, 0))
            strcpy(buf, "0 %");
        else
        {
            sprintf(buf, "%-1.4lg %%", 100 * Size.GetDouble() / estimated.GetDouble());
            PointToLocalDecimalSeparator(buf, _countof(buf));
        }
        SalSetDlgItemTextU8(HWindow, IDC_EST_UTIL, buf);

        EnableWindow(GetDlgItem(HWindow, IDC_EST_SIZE), TRUE);
        EnableWindow(GetDlgItem(HWindow, IDC_EST_UTIL), TRUE);
    }
    else
    {
        EnableWindow(GetDlgItem(HWindow, IDC_EST_SIZE), FALSE);
        EnableWindow(GetDlgItem(HWindow, IDC_EST_UTIL), FALSE);
        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_EST_SIZE), UnknownText);
        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_EST_UTIL), UnknownText);
    }
}

INT_PTR
CSizeResultsDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CSizeResultsDlg::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        SalGetDlgItemTextU8(HWindow, IDS_OCCUPIED, UnknownText, _countof(UnknownText)); // obtain the "unknown" string for later use (feature 465: terminated)

        char buf[100];

        SalSetDlgItemTextU8(HWindow, IDS_FILESCOUNT, NumberToStr(buf, CQuadWord(Files, 0)));
        SalSetDlgItemTextU8(HWindow, IDS_DIRSCOUNT, NumberToStr(buf, CQuadWord(Dirs, 0)));

        if (Occupied != CQuadWord(-1, -1))
        {
            SalSetDlgItemTextU8(HWindow, IDS_OCCUPIED, PrintDiskSize(buf, Occupied, 1, TRUE)); // feature 067: u8
            if (Occupied == CQuadWord(0, 0))
                strcpy(buf, "0 %");
            else
            {
                double result = 100 * Size.GetDouble() / Occupied.GetDouble();
                // patch for a 2GB sparse file where 3.052e+006 % was shown instead of 3051757.83 %
                // for values above 1000, lg prints exponential form so we use lf
                // for smaller numbers lg is better because it prints 100 rather than 100.00
                if (result > 1000)
                    sprintf(buf, "%-1.2lf %%", result);
                else
                    sprintf(buf, "%-1.4lg %%", result);
                PointToLocalDecimalSeparator(buf, _countof(buf));
            }
            SalSetDlgItemTextU8(HWindow, IDS_DISKUTILIZATION, buf);
        }
        else
        {
            EnableWindow(GetDlgItem(HWindow, IDS_OCCUPIED), FALSE);
            EnableWindow(GetDlgItem(HWindow, IDS_DISKUTILIZATION), FALSE);
        }

        SalSetDlgItemTextU8(HWindow, IDS_SIZE, PrintDiskSize(buf, Size, 1, TRUE)); // feature 067: u8
        if (Compressed != CQuadWord(-1, -1))
        {
            SalSetDlgItemTextU8(HWindow, IDS_COMPSIZE, PrintDiskSize(buf, Compressed, 1, TRUE)); // feature 067: u8
            if (Size == CQuadWord(0, 0))
            {
                strcpy(buf, "100 %");
            }
            else
            {
                sprintf(buf, "%-1.4lg %%", 100 * Compressed.GetDouble() / Size.GetDouble());
                PointToLocalDecimalSeparator(buf, _countof(buf));
            }
            SalSetDlgItemTextU8(HWindow, IDS_COMPRATIO, buf);
        }
        else
        {
            EnableWindow(GetDlgItem(HWindow, IDS_COMPSIZE), FALSE);
            EnableWindow(GetDlgItem(HWindow, IDS_COMPRATIO), FALSE);
        }

        // fill the combobox

        DWORD clusterSize = 2048; // most likely used for CDs
        CFilesWindow* panel = MainWindow->GetNonActivePanel();
        if (panel->Is(ptDisk))
        {
            DWORD sectorsPerCluster, bytesPerSector, numberOfFreeClusters, totalNumberOfClusters;
            if (MyGetDiskFreeSpace(MainWindow->GetNonActivePanel()->GetPath(),
                                   &sectorsPerCluster, &bytesPerSector,
                                   &numberOfFreeClusters, &totalNumberOfClusters))
            {
                clusterSize = sectorsPerCluster * bytesPerSector;
            }
        }

        HWND hCombo = GetDlgItem(HWindow, IDC_EST_CLUSTER);
        SendMessage(hCombo, CB_RESETCONTENT, 0, 0);
        SendMessage(hCombo, CB_LIMITTEXT, 11, 0);

        int selIndex = -1;
        DWORD arr[] = {512, 1024, 2048, 4096, 8192, 16384, 32768, 65536, 131072, 262144, (DWORD)-1};
        int i;
        for (i = 0; arr[i] != -1; i++)
        {
            itoa(arr[i], buf, 10);
            SalSendTextU8(hCombo, CB_ADDSTRING, 0, buf);
            if (clusterSize == arr[i])
                selIndex = i;
        }

        if (selIndex != -1)
            SendMessage(hCombo, CB_SETCURSEL, selIndex, 0);
        else
        {
            itoa(clusterSize, buf, 10);
            SalSendTextU8(hCombo, WM_SETTEXT, 0, buf);
        }

        if (Sizes == NULL || !Sizes->IsGood())
            EnableWindow(hCombo, FALSE);

        UpdateEstimate();

        break;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == CBN_SELCHANGE)
        {
            PostMessage(HWindow, WM_COMMAND, MAKELPARAM(0, CBN_EDITCHANGE), 0);
        }
        if (HIWORD(wParam) == CBN_EDITCHANGE)
        {
            UpdateEstimate();
        }
        break;
    }
    }

    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CSelectDialog
//

void CSelectDialog::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CSelectDialog::Validate()");
    HWND hWnd;
    if (ti.GetControl(hWnd, IDE_FILEMASK))
    {
        if (ti.Type == ttDataFromWindow)
        {
            // feature 270: a mask whose UTF-8 form does not fit is refused - cut, it selected other files
            if (!DlgItemTextFitsU8(HWindow, IDE_FILEMASK, &ti, MAX_PATH))
                return;
            char buf[MAX_PATH];
            strcpy(buf, Mask);                        // backup
            SalGetWindowTextU8(hWnd, Mask, MAX_PATH); // mask matched against UTF-8 names (feature 005)
            CMaskGroup mask(Mask);
            int errorPos;
            if (!mask.PrepareMasks(errorPos))
            {
                SalMessageBox(HWindow, LoadStrU8(IDS_INCORRECTSYNTAX), LoadStrU8(IDS_ERRORTITLE),
                              MB_OK | MB_ICONEXCLAMATION);
                SetFocus(hWnd);
                SendMessage(hWnd, CB_SETEDITSEL, 0, MAKELPARAM(errorPos, errorPos + 1));
                ti.ErrorOn(IDE_FILEMASK);
            }
            strcpy(Mask, buf); // restoration
        }
    }
}

void CSelectDialog::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CSelectDialog::Transfer()");
    char** history = Configuration.SelectHistory;
    HWND hWnd;
    if (ti.GetControl(hWnd, IDE_FILEMASK))
    {
        if (ti.Type == ttDataToWindow)
        {
            LoadComboFromStdHistoryValues(hWnd, history, SELECT_HISTORY_SIZE);
            SendMessage(hWnd, CB_LIMITTEXT, MAX_PATH - 1, 0);
            SalSetWindowTextU8(hWnd, Mask); // mask matched against UTF-8 names (feature 005)
        }
        else
        {
            SalGetWindowTextU8(hWnd, Mask, MAX_PATH);
            AddValueToStdHistoryValues(history, SELECT_HISTORY_SIZE, Mask, FALSE);
        }
    }
}

INT_PTR
CSelectDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CSelectDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        InstallWordBreakProc(GetDlgItem(HWindow, IDE_FILEMASK)); // install WordBreakProc to the combobox

        CHyperLink* hl = new CHyperLink(HWindow, IDC_FILEMASK_HINT, STF_DOTUNDERLINE);
        if (hl != NULL)
            hl->SetActionShowHint(LoadStrU8(IDS_MASKS_HINT));

        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

//****************************************************************************
//
// CImportConfigDialog
//

CImportConfigDialog::CImportConfigDialog()
    : CCommonDialog(HLanguage, IDD_IMPORTCONFIG, NULL)
{
}

CImportConfigDialog::~CImportConfigDialog()
{
}

extern const char* SalamanderConfigurationVersions[SALCFG_ROOTS_COUNT];

void CImportConfigDialog::Transfer(CTransferInfo& ti)
{
    if (ti.Type == ttDataToWindow)
    {
        char buff[5000];
        char buff2[5000];

        // CAPTION: Welcome to %s
        SalGetWindowTextU8(HWindow, buff, 5000); // feature 465: terminated
        _snprintf_s(buff2, _TRUNCATE, buff, SALAMANDER_TEXT_VERSION);
        SalSetWindowTextU8(HWindow, buff2);

        // COMBOBOX Import Configuration
        SalSendDlgItemTextU8(HWindow, IDC_IMPORTCONFIG, CB_ADDSTRING, 0, LoadStrU8(IDS_IMPORTCFG_DEFCFG));
        int selIndex = 0; // use the default item if nothing better is found
        int i;
        for (i = 0; i < SALCFG_ROOTS_COUNT; i++)
        {
            if (ConfigurationExist[i])
            {
                // detect the product family the configuration root belongs to
                BOOL tandemCommander = StrIStr(SalamanderConfigurationRoots[i], "Tandem Commander") != NULL;
                BOOL openSalamander = StrIStr(SalamanderConfigurationRoots[i], "Open Salamander") != NULL;
                const char* name = tandemCommander  ? "Tandem Commander %s"
                                   : openSalamander ? "Open Salamander %s"
                                                    : "Salamander %s";
                sprintf(buff, name, SalamanderConfigurationVersions[i]);
                SalSendDlgItemTextU8(HWindow, IDC_IMPORTCONFIG, CB_ADDSTRING, 0, buff);
                if (selIndex == 0)
                    selIndex = 1; // the last configuration becomes default
            }
        }
        if (selIndex == 0) // nothing to choose from, disable the combobox
        {
            EnableWindow(GetDlgItem(HWindow, IDC_IMPORTCONFIG), FALSE);
        }
        SendDlgItemMessage(HWindow, IDC_IMPORTCONFIG, CB_SETCURSEL, selIndex, NULL);

        // LISTVIEW Remove Configuration
        HWND hListView = GetDlgItem(HWindow, IDC_REMOVECONFIG);
        selIndex = -1;
        int index = 0;
        for (i = 0; i < SALCFG_ROOTS_COUNT; i++)
        {
            if (ConfigurationExist[i])
            {
                LVITEM lvi;
                lvi.mask = LVIF_TEXT | LVIF_STATE;
                lvi.iItem = index;
                lvi.iSubItem = 0;
                lvi.state = 0;

                // detect the product family the configuration root belongs to
                BOOL tandemCommander = StrIStr(SalamanderConfigurationRoots[i], "Tandem Commander") != NULL;
                BOOL openSalamander = StrIStr(SalamanderConfigurationRoots[i], "Open Salamander") != NULL;
                const char* name = tandemCommander  ? "Tandem Commander %s"
                                   : openSalamander ? "Open Salamander %s"
                                                    : "Salamander %s";
                sprintf(buff, name, SalamanderConfigurationVersions[i]);
                lvi.pszText = buff;
                SalListViewInsertItemU8(hListView, &lvi);
                index++;
                if (selIndex == -1)
                {
                    DWORD state = LVIS_SELECTED | LVIS_FOCUSED;
                    ListView_SetItemState(hListView, 0, state, state);
                    selIndex = 0;
                }
            }
        }
    }
    else
    {
        // COMBOBOX Import Configuration
        int sel = (int)SendDlgItemMessage(HWindow, IDC_IMPORTCONFIG, CB_GETCURSEL, 0, NULL);
        if (sel > 0)
        {
            sel--; // the first item is Don't import
            int index = 0;
            int i;
            for (i = 0; i < SALCFG_ROOTS_COUNT; i++)
            {
                if (ConfigurationExist[i])
                {
                    if (sel == index)
                    {
                        IndexOfConfigurationToLoad = i;
                        break;
                    }
                    index++;
                }
            }
        }

        // LISTVIEW Remove Configuration
        HWND hListView = GetDlgItem(HWindow, IDC_REMOVECONFIG);
        int itemsCount = ListView_GetItemCount(hListView);
        int index = 0;
        int i;
        for (i = 0; i < SALCFG_ROOTS_COUNT; i++)
        {
            if (ConfigurationExist[i])
            {
                DWORD state = ListView_GetItemState(hListView, index, LVIS_STATEIMAGEMASK);
                if (state == INDEXTOSTATEIMAGEMASK(2))
                    DeleteConfigurations[i] = TRUE;
                index++;
            }
        }
    }
}

INT_PTR
CImportConfigDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        // under W2K when launched via a shortcut set to MAXIMIZED
        // the dialog appeared maximized; SC_RESTORE fixes it
        INT_PTR ret = CCommonDialog::DialogProc(uMsg, wParam, lParam);
        SendMessage(HWindow, WM_SYSCOMMAND, SC_RESTORE, 0);

        // checkboxes for the listview
        HWND hListView = GetDlgItem(HWindow, IDC_REMOVECONFIG);
        DWORD exFlags = LVS_EX_FULLROWSELECT | LVS_EX_CHECKBOXES;
        DWORD origFlags = ListView_GetExtendedListViewStyle(hListView);
        ListView_SetExtendedListViewStyle(hListView, origFlags | exFlags); // 4.71

        // add the Name column to the listview with columns
        LVCOLUMN lvc;
        lvc.mask = LVCF_TEXT | LVCF_FMT;
        char buff[] = "aa";
        lvc.pszText = buff;
        lvc.fmt = LVCFMT_LEFT;
        lvc.iSubItem = 0;
        SalListViewInsertColumnU8(hListView, 0, &lvc);
        ListView_SetColumnWidth(hListView, 0, LVSCW_AUTOSIZE);

        return ret;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

//****************************************************************************
//
// CLanguageSelectorDialog
//

CLanguageSelectorDialog::CLanguageSelectorDialog(HWND hParent, char* slgName, const char* pluginName)
    : CCommonDialog(NULL, pluginName == NULL ? IDD_SLGSELECTOR : IDD_SLGSELECTORPLUG, hParent), Items(5, 5)
{
    Web = NULL;
    SLGName = slgName;
    OpenedFromConfiguration = hParent != NULL && pluginName == NULL;
    OpenedForPlugin = pluginName != NULL;
    HListView = NULL;
    PluginName = pluginName;
    ExitButtonLabel[0] = 0;
}

CLanguageSelectorDialog::~CLanguageSelectorDialog()
{
    int i;
    for (i = 0; i < Items.Count; i++)
        Items[i].Free();
}

int CLanguageSelectorDialog::Execute()
{
    HINSTANCE hTmpLanguage = NULL;
    if (OpenedFromConfiguration || OpenedForPlugin)
    {
        // use the template from the currently running language version
        Modul = HLanguage;
    }
    else
    {
        // load the template from the best available SLG
        int index = GetPreferredLanguageIndex(SLGName);
        char path[SAL_MODULE_PATH_U8]; // feature 170: UTF-8, loaded wide (install folder outside the code page)
        if (SalGetModuleDirU8(HInstance, path, MAX_PATH * 3) &&
            _snprintf_s(path + strlen(path), _countof(path) - strlen(path), _TRUNCATE, "lang\\%s", Items[index].FileName) >= 0)
            hTmpLanguage = SalLoadLibrary(path); // (a path that would be cut is not loaded)
        if (hTmpLanguage != NULL)
            Modul = hTmpLanguage;
    }
    WCHAR exitLabel[100];
    if (LoadStringW(Modul, IDS_SELLANGEXITBUTTON, exitLabel, _countof(exitLabel)) == 0 ||
        SalWToU8(exitLabel, -1, ExitButtonLabel, _countof(ExitButtonLabel)) == 0)
        strcpy(ExitButtonLabel, "Exit");
    int ret = (int)CCommonDialog::Execute();
    if (hTmpLanguage != NULL)
    {
        Modul = NULL;
        HANDLES(FreeLibrary(hTmpLanguage));
    }

    return ret;
}

BOOL CLanguageSelectorDialog::GetSLGName(char* path, int index)
{
    if (index >= Items.Count)
        return FALSE;
    lstrcpy(path, Items[index].FileName);
    return TRUE;
}

BOOL CLanguageSelectorDialog::SLGNameExists(const char* slgName)
{
    int i;
    for (i = 0; i < Items.Count; i++)
    {
        if (StrICmp(Items[i].FileName, slgName) == 0)
            return TRUE;
    }
    return FALSE;
}

void CLanguageSelectorDialog::FillControls()
{
    int index = ListView_GetNextItem(HListView, -1, LVIS_FOCUSED);
    if (index != -1)
    {
        SetDlgItemTextW(HWindow, IDC_SLG_AUTHOR, Items[index].AuthorW);
        SalSetDlgItemTextU8(HWindow, IDC_SLG_WEB, Items[index].Web);
        SetDlgItemTextW(HWindow, IDC_SLG_COMMENT, Items[index].CommentW);
        if (PluginName == NULL)
            SalSetDlgItemTextU8(HWindow, IDC_SLG_HELPDIR, Items[index].HelpDir); // path is UTF-8 (feature 005)
        if (Web != NULL)
        {
            char buff[300];
            sprintf(buff, "http://%s", Items[index].Web);
            Web->SetActionOpen(buff);
        }
    }
}

void CLanguageSelectorDialog::LoadListView()
{
    char buff[500];
    int i;
    for (i = 0; i < Items.Count; i++)
    {
        LVITEM lvi;
        lvi.mask = 0;
        lvi.iItem = i;
        lvi.iSubItem = 0;
        SalListViewInsertItemU8(HListView, &lvi);

        // feature 043: GetLanguageName() returns UTF-8. The ANSI
        // ListView_SetItemText drew those bytes as legacy code-page text, so
        // every language name in the picker was mojibake.
        // Feature 551: it is the name the language uses for itself.
        Items[i].GetLanguageName(buff, 200);
        SalListViewSetItemTextU8(HListView, i, 0, buff);
        sprintf(buff, "lang\\%s", Items[i].FileName);
        // encoding-check: allow utf8-to-legacy-sink - the .slg file name comes from the ANSI
        //   FindFirstFile, so it is legacy text and must not be treated as UTF-8 (feature 043)
        SalListViewSetItemTextU8(HListView, i, 1, buff);
    }

    int preferredIndex = GetPreferredLanguageIndex(SLGName);
    DWORD state = LVIS_SELECTED | LVIS_FOCUSED;
    ListView_SetItemState(HListView, preferredIndex, state, state);
    ListView_EnsureVisible(HListView, preferredIndex, FALSE);

    FillControls();

    // we do not want a horizontal scrollbar, so first fill items and only then set the column widths;
    // feature 551: the names take the room the longest of them needs (also after Refresh)
    RECT r;
    GetClientRect(HListView, &r);
    int nameWidth = (int)(r.right / 1.6);
    ListView_SetColumnWidth(HListView, 0, LVSCW_AUTOSIZE);
    if (ListView_GetColumnWidth(HListView, 0) < nameWidth)
        ListView_SetColumnWidth(HListView, 0, nameWidth);
    ListView_SetColumnWidth(HListView, 1, LVSCW_AUTOSIZE_USEHEADER);
}

void CLanguageSelectorDialog::Transfer(CTransferInfo& ti)
{
    if (PluginName != NULL) // show this checkbox only when selecting an alternative language for a plug-in
        ti.CheckBox(IDC_USESAMESLGINOTHERPLUGINS, Configuration.UseAsAltSLGInOtherPlugins);

    if (ti.Type == ttDataToWindow)
    {
        LoadListView();
    }
    else
    {
        int index = ListView_GetNextItem(HListView, -1, LVIS_FOCUSED);
        if (index != -1)
        {
            lstrcpy(SLGName, Items[index].FileName);
            if (PluginName != NULL) // store the alternative language name only when selecting an alternative language for a plug-in
            {
                if (Configuration.UseAsAltSLGInOtherPlugins)
                    lstrcpy(Configuration.AltPluginSLGName, SLGName);
                else
                    Configuration.AltPluginSLGName[0] = 0;
            }
        }
    }
}

BOOL CLanguageSelectorDialog::Initialize(const char* slgSearchPath, HINSTANCE pluginDLL)
{
    // feature 170: the pattern is UTF-8 (the program's or a plug-in's folder may be outside the code
    // page) and the folder is listed wide
    char path[SAL_MODULE_PATH_U8];
    if (slgSearchPath == NULL)
    {
        if (!SalGetModuleDirU8(NULL, path, MAX_PATH * 3))
            return TRUE; // no folder - no language found (the caller reports it)
        strcat_s(path, "lang\\*.slg");
    }
    else
    {
        if (strlen(slgSearchPath) >= sizeof(path))
            return TRUE;
        strcpy_s(path, slgSearchPath);
    }

    WIN32_FIND_DATAW file;
    HANDLE hFind = SalFindFirstFile(path, &file);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            char fileName[SAL_FIND_NAME_U8];
            // a name that does not fit the SLG name buffers (Configuration.SLGName, MAX_PATH) is left
            // out - never cut (review of 170)
            if (SalWToU8(file.cFileName, -1, fileName, sizeof(fileName)) == 0 || strlen(fileName) >= MAX_PATH)
                continue;
            char* point = strrchr(fileName, '.');
            if (point != NULL && stricmp(point + 1, "slg") == 0) // it was returning *.slg*
            {
                CLanguage lang;
                if (lang.Init(fileName, pluginDLL))
                {
                    Items.Add(lang);
                    if (!Items.IsGood())
                    {
                        Items.ResetState();
                        lang.Free();
                        return FALSE;
                    }
                }
            }
        } while (SalFindNextFile(hFind, &file));
        HANDLES(FindClose(hFind));
    }
    return TRUE;
}

// feature 472: the Windows UI language the language choice goes by; in Debug builds the probe seam
// TC_PROBE_UI_LANGUAGE=<LANGID in hex> stands for it (specs/472-first-start-language/probe)
static WORD GetUILanguageForSLGChoice()
{
    WORD langID = GetUserDefaultUILanguage();
#ifdef _DEBUG
    char seam[16];
    DWORD seamLen = GetEnvironmentVariableA("TC_PROBE_UI_LANGUAGE", seam, sizeof(seam));
    if (seamLen > 0 && seamLen < sizeof(seam))
        SalSlgParseProbeLangId(seam, &langID); // not 1-4 hex digits: the real UI language stays
#endif
    return langID;
}

int CLanguageSelectorDialog::GetPreferredLanguageIndex(const char* selectSLGName, BOOL exactMatch)
{
    int englishIndex = -1; // index of the file "english.slg"
    int i;
    for (i = 0; i < Items.Count; i++)
    {
        if (selectSLGName != NULL && stricmp(Items[i].FileName, selectSLGName) == 0)
            return i;
        if (englishIndex == -1 && stricmp(Items[i].FileName, "english.slg") == 0)
            englishIndex = i;
    }
    if (Items.Count == 0)
        return exactMatch ? -1 : 0; // as before 472 (callers never ask with an empty list)
    // the user's language exactly, else its primary language; unless 'exactMatch', else
    // english.slg, else the first module (salslgpick.h, feature 472)
    WORD* ids = (WORD*)malloc(Items.Count * sizeof(WORD));
    if (ids == NULL)
        return exactMatch ? -1 : (englishIndex >= 0 ? englishIndex : 0); // low memory: no locale match
    for (i = 0; i < Items.Count; i++)
        ids[i] = Items[i].LanguageID;
    int index = SalSlgPickIndex(ids, Items.Count, englishIndex, GetUILanguageForSLGChoice(), exactMatch);
    free(ids);
    return index;
}

INT_PTR
CLanguageSelectorDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {

        // JRY: For AS 2.53 which ships with Czech, German and English we send other translations to the "Translations" section on the forum
        //     https://forum.altap.cz/viewforum.php?f=23 - in the hope that someone will be motivated to create a translation.

        // There is no download page for languages yet, so this button is disabled
        // EnableWindow(GetDlgItem(HWindow, IDB_GETMORELANGS), FALSE);

        if (!OpenedFromConfiguration && !OpenedForPlugin)
        {
            // put the program name in the title since this is the first window the user sees
            SalSetWindowTextU8(HWindow, MAINWINDOW_NAME);
        }
        else
        {
            if (PluginName != NULL)
            {
                // put the plug-in name in the title so the user knows which plug-in the language is for
                char title[300];
                CSalHeapString buf;
                if (SalGetWindowTextU8(HWindow, title, _countof(title)) && buf.Printf("%s: %s", PluginName, title))
                    SalSetWindowTextU8(HWindow, buf.Text());
            }
        }
        if (!OpenedFromConfiguration && PluginName == NULL) // turn the Cancel button into Exit
            SalSetDlgItemTextU8(HWindow, IDCANCEL, ExitButtonLabel);
        if (PluginName != NULL) // disable closing
            EnableMenuItem(GetSystemMenu(HWindow, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);

        Web = new CHyperLink(HWindow, IDC_SLG_WEB, STF_HYPERLINK_COLOR);

        HListView = GetDlgItem(HWindow, IDC_SLG_LIST);

        DWORD exFlags = LVS_EX_FULLROWSELECT;
        DWORD origFlags = ListView_GetExtendedListViewStyle(HListView);
        ListView_SetExtendedListViewStyle(HListView, origFlags | exFlags); // 4.71

        // add the Language and Path columns to the listview
        char buff[300];
        LVCOLUMN lvc;
        lvc.mask = LVCF_TEXT | LVCF_SUBITEM;
        lvc.pszText = buff;
        lvc.iSubItem = 0;
        SalGetDlgItemTextU8(HWindow, IDC_SLG_DESCR, buff, _countof(buff)); // feature 465: terminated
        DestroyWindow(GetDlgItem(HWindow, IDC_SLG_DESCR));
        SalListViewInsertColumnU8(HListView, 0, &lvc);

        lvc.iSubItem = 1;
        SalGetDlgItemTextU8(HWindow, IDC_SLG_PATH, buff, _countof(buff)); // feature 465: terminated
        DestroyWindow(GetDlgItem(HWindow, IDC_SLG_PATH));
        SalListViewInsertColumnU8(HListView, 1, &lvc);

        // under W2K when launched via a shortcut set to MAXIMIZED
        // the dialog appeared maximized; SC_RESTORE fixes it
        INT_PTR ret = CCommonDialog::DialogProc(uMsg, wParam, lParam);
        SendMessage(HWindow, WM_SYSCOMMAND, SC_RESTORE, 0);
        return ret;
    }

    case WM_COMMAND:
    {
        if (PluginName != NULL && LOWORD(wParam) == IDCANCEL)
            return 0;
        if (LOWORD(wParam) == IDB_GETMORELANGS)
            ShellExecuteW(HWindow, L"open", L"https://github.com/tandemcommander/tandemcommander", NULL, NULL, SW_SHOWNORMAL);
        if (LOWORD(wParam) == IDB_REFRESHLANGS)
        {
            ListView_DeleteAllItems(HListView);
            int i;
            for (i = 0; i < Items.Count; i++)
                Items[i].Free();
            Items.DestroyMembers();
            Initialize();
            if (GetLanguagesCount() == 0) // should not happen because this dialog is loaded from the .slg module (that .slg cannot be deleted)
            {
                SalWinMessageBoxU8(HWindow, "Unable to find any language file (.SLG) in subdirectory LANG.\n"
                                    "Please reinstall Tandem Commander.",
                           SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONERROR);
                TRACE_E("CLanguageSelectorDialog: unexpected situation (no language file): calling ExitProcess(667).");
                //          ExitProcess(667);
                TerminateProcess(GetCurrentProcess(), 667); // harder exit (this call still performs some operations)
            }
            LoadListView();
        }
        break;
    }

    case WM_NOTIFY:
    {
        if (wParam == IDC_SLG_LIST)
        {
            LPNMHDR nmh = (LPNMHDR)lParam;
            switch (nmh->code)
            {
            case NM_DBLCLK:
            {
                LVHITTESTINFO ht;
                DWORD pos = GetMessagePos();
                ht.pt.x = GET_X_LPARAM(pos);
                ht.pt.y = GET_Y_LPARAM(pos);
                ScreenToClient(HListView, &ht.pt);
                ListView_HitTest(HListView, &ht);
                int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
                if (index != -1 && ht.iItem == index)
                {
                    PostMessage(HWindow, WM_COMMAND, MAKELPARAM(IDOK, BN_CLICKED),
                                (LPARAM)GetDlgItem(HWindow, IDOK));
                    return 0;
                }
                break;
            }

            case LVN_ITEMCHANGED:
            {
                FillControls();
                return 0;
            }
            }
        }
        break;
    }

    case WM_SYSCOLORCHANGE:
    {
        ListView_SetBkColor(HListView, ThemeSysColor(COLOR_WINDOW));
        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

//****************************************************************************
//
// CSkillLevelDialog
//

CSkillLevelDialog::CSkillLevelDialog(HWND hParent, int* level)
    : CCommonDialog(HLanguage, IDD_SKILLLEVEL, IDD_SKILLLEVEL, hParent)
{
    Level = level;
}

void CSkillLevelDialog::Transfer(CTransferInfo& ti)
{
    ti.RadioButton(IDC_SL_BEGINNER, SKILL_LEVEL_BEGINNER, *Level);
    ti.RadioButton(IDC_SL_INTERMEDIATE, SKILL_LEVEL_INTERMEDIATE, *Level);
    ti.RadioButton(IDC_SL_ADVANCED, SKILL_LEVEL_ADVANCED, *Level);
}

//****************************************************************************
//
// CCompareArgsDlg
//

CCompareArgsDlg::CCompareArgsDlg(HWND parent, BOOL comparingFiles, char* compareName1,
                                 char* compareName2, int* cnfrmShowNamesToCompare)
    : CCommonDialog(HLanguage, IDD_USERMENUCOMPAREARGS, comparingFiles ? IDH_USERMENUCOMPAREARGS_F : IDH_USERMENUCOMPAREARGS_D, parent)
{
    ComparingFiles = comparingFiles;
    CompareName1 = compareName1;
    CompareName2 = compareName2;
    CnfrmShowNamesToCompare = cnfrmShowNamesToCompare;
}

void CCompareArgsDlg::Validate(CTransferInfo& ti)
{
    // feature 389: both names whole before anything else - Transfer read them cut at 259 bytes and
    // the command was started with other names; feature 524: any Windows path (UM_ADV_PATH_SIZE, the
    // fields take SAL_MAX_PATH_W - 1 UTF-16 units) - they were 259 bytes
    if (!DlgItemTextFitsU8(HWindow, IDE_UMC_NAME1, &ti, UM_ADV_PATH_SIZE) ||
        !DlgItemTextFitsU8(HWindow, IDE_UMC_NAME2, &ti, UM_ADV_PATH_SIZE))
        return;
    if (GetWindowTextLengthW(GetDlgItem(HWindow, IDE_UMC_NAME1)) == 0)
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_FF_EMPTYSTRING), LoadStrU8(IDS_ERRORTITLE),
                      MB_OK | MB_ICONEXCLAMATION);
        ti.ErrorOn(IDE_UMC_NAME1);
        return;
    }
    if (GetWindowTextLengthW(GetDlgItem(HWindow, IDE_UMC_NAME2)) == 0)
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_FF_EMPTYSTRING), LoadStrU8(IDS_ERRORTITLE),
                      MB_OK | MB_ICONEXCLAMATION);
        ti.ErrorOn(IDE_UMC_NAME2);
        return;
    }
}

void CCompareArgsDlg::Transfer(CTransferInfo& ti)
{
    ti.EditLine(IDE_UMC_NAME1, CompareName1, UM_ADV_PATH_SIZE); // feature 524: the buffers of CUserMenuAdvancedData
    ti.EditLine(IDE_UMC_NAME2, CompareName2, UM_ADV_PATH_SIZE);
    if (ti.Type == ttDataToWindow) // a path as Windows counts it (EditLine set the buffer's bytes as units)
    {
        SendDlgItemMessageW(HWindow, IDE_UMC_NAME1, EM_LIMITTEXT, SAL_MAX_PATH_W - 1, 0);
        SendDlgItemMessageW(HWindow, IDE_UMC_NAME2, EM_LIMITTEXT, SAL_MAX_PATH_W - 1, 0);
    }

    int c = !*CnfrmShowNamesToCompare;
    ti.CheckBox(IDC_UMC_SHOWTHISDLG, c);
    *CnfrmShowNamesToCompare = !c;
}

INT_PTR
CCompareArgsDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        if (!ComparingFiles)
        {
            SalSetWindowTextU8(HWindow, LoadStrU8(IDS_USERMENUCOMPAREARGSTITLE));
            SalSetDlgItemTextU8(HWindow, IDT_UMC_NAME1, LoadStrU8(IDS_USERMENUCOMPAREARG1));
            SalSetDlgItemTextU8(HWindow, IDT_UMC_NAME2, LoadStrU8(IDS_USERMENUCOMPAREARG2));
        }
        CHyperLink* hl = new CHyperLink(HWindow, IDT_UMC_HOWTOREVERT, STF_DOTUNDERLINE);
        if (hl != NULL)
            hl->SetActionShowHint(LoadStrU8(IDS_UMCCONFIRMHOWTOREV));
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDB_UMC_BROWSENAME1:
        case IDB_UMC_BROWSENAME2:
        {
            int editID = LOWORD(wParam) == IDB_UMC_BROWSENAME1 ? IDE_UMC_NAME1 : IDE_UMC_NAME2;
            if (ComparingFiles)
                BrowseCommand(HWindow, editID, IDS_ALLFILTER);
            else
            {
                // feature 251: never browse from a cut path; feature 524: the folders at any length
                // (the fields take 32,766 units; were MAX_PATH bytes)
                CSalMaxPathBuffer pathBuf;
                char* path = pathBuf.Get();
                if (path == NULL || !DlgItemTextFitsU8(HWindow, editID, NULL, pathBuf.Size()))
                    return TRUE;
                SalGetDlgItemTextU8(HWindow, editID, path, pathBuf.Size()); // path is UTF-8 (feature 005)
                if (GetTargetDirectory(HWindow, HWindow, LoadStrU8(IDS_BROWSEUMCDIRTITLE),
                                       LoadStrU8(IDS_BROWSEUMCDIRTEXT), path, FALSE, path, pathBuf.Size()))
                {
                    SalSetDlgItemTextU8(HWindow, editID, path);
                }
            }
            return TRUE;
        }
        }
        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

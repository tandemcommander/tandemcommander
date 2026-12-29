// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "../../common/themes_bitmap.h" // feature 427: Dark adaptation of the toolbar glyphs
#include "../../common/themes_darkmenu.h" // feature 512 (F-03): the Dark look of the native menus

using namespace std;

// ****************************************************************************
//
// CMainWindow
//

HCURSOR HWaitCursor;

HPALETTE Palette = NULL; // palette for a 256-color display
BOOL UsePalette = FALSE; // TRUE when we only have 256 colors available

CBandParams BandsParams[2];

const char* MAINWINDOW_CLASSNAME = "SFC Window Class";

// feature 102: the dropped name 'index' as UTF-8 (WTF-8) in 'buf' of 'bufSize' bytes; the
// name is queried with its real length (DragQueryFileW into a MAX_PATH buffer cut it)
static BOOL DropNameToU8(HDROP drop, UINT index, char* buf, int bufSize)
{
    UINT len = DragQueryFileW(drop, index, NULL, 0);
    if (len == 0)
        return FALSE;
    WCHAR* w = (WCHAR*)malloc(((size_t)len + 1) * sizeof(WCHAR));
    if (w == NULL)
        return FALSE;
    BOOL ret = DragQueryFileW(drop, index, w, len + 1) > 0 && SplWToU8(w, buf, bufSize) > 0;
    free(w);
    return ret;
}

CMainWindow::CMainWindow(char* path1, char* path2, CCompareOptions* options, UINT showCmd)
{
    CALL_STACK_MESSAGE1("CMainWindow::CMainWindow(, , )");
    Path1 = path1;
    Path2 = path2;
    FileView[fviLeft] = NULL;
    FileView[fviRight] = NULL;
    Active = 0;
    Initialized = FALSE;
    SelectedDifference = -1;
    DataValid = FALSE;
    FirstCompare = TRUE;
    Options = *options;
    DifferencesCount = 0;
    ViewMode = ::Configuration.ViewMode;
    ShowWhiteSpace = ::Configuration.ShowWhiteSpace;
    ShowCaret = FALSE;
    WorkerEvent = CreateEvent(NULL, TRUE, TRUE, NULL);
    OptionsChanged = FALSE;
    DetailedDifferences = ::Configuration.DetailedDifferences;
    InputEnabled = TRUE;
    CancelWorker = CW_CONTINUE; // feature 118: read by WM_USER_WORKERNOTIFIES (was set first by SpawnWorker)
    OutOfRange = FALSE; // Used only in binary/hex view
    ShowCmd = showCmd;
    bOptionsChangedBeingHandled = FALSE;
    HToolbarBitmap = NULL; // feature 427
}

CMainWindow::~CMainWindow()
{
    CALL_STACK_MESSAGE1("CMainWindow::~CMainWindow()");
    DataValid = FALSE;
    if (WorkerEvent)
        CloseHandle(WorkerEvent);
    MainWindowQueue.Remove(HWindow);
    ::Configuration.ViewMode = ViewMode;
    ::Configuration.ShowWhiteSpace = ShowWhiteSpace;
    if (HToolbarBitmap != NULL) // feature 427: the toolbar works from its own image-list copy
        DeleteObject(HToolbarBitmap);
    //::Configuration.DetailedDifferences = DetailedDifferences;
}

BOOL CMainWindow::Init()
{
    CALL_STACK_MESSAGE1("CMainWindow::Init()");
    RECT r;
    GetClientRect(HWindow, &r);
    Height = r.bottom;
    Width = r.right;
    PrevSplitProp = SplitProp = 0.5;
    HeaderHeight = EnvFontHeight + 4;

    TBBUTTON buttons[7];
    int i;
    for (i = 0; i < SizeOf(buttons); i++)
    {
        buttons[i].fsStyle = TBSTYLE_BUTTON;

        switch (i)
        {
        case 0:
            buttons[i].iBitmap = 5;
            buttons[i].idCommand = CM_RECOMPARE;
            break;
        case 1:
            buttons[i].iBitmap = 0;
            buttons[i].idCommand = CM_COPY;
            break;
        case 2:
            buttons[i].iBitmap = 2;
            buttons[i].idCommand = 0;
            buttons[i].fsStyle = TBSTYLE_SEP;
            break;
        default:
            buttons[i].iBitmap = i - 2;
            buttons[i].idCommand = CM_COPY + i - 2;
        }
        buttons[i].fsState = TBSTATE_ENABLED;
        buttons[i].iString = 0;
    }
    HToolbarBitmap = CreateToolbarBitmap();
    HToolbar = CreateToolbarEx(HWindow,
                               WS_VISIBLE | WS_CHILD |
                                   WS_CLIPCHILDREN | WS_CLIPSIBLINGS |
                                   CCS_NORESIZE | CCS_NODIVIDER | CCS_NOPARENTALIGN |
                                   TBSTYLE_FLAT | TBSTYLE_TOOLTIPS,
                               IDC_TOOLBAR,
                               8,
                               0, //DLLInstance,
                               (UINT_PTR)HToolbarBitmap,
                               buttons,
                               SizeOf(buttons),
                               16,
                               16,
                               16,
                               16,
                               sizeof(TBBUTTON));
    if (!HToolbar)
    {
        TRACE_E("CreateToolbarEx has failed; last error: " << GetLastError());
        return FALSE;
    }
    SendMessage(HToolbar, TB_SETUNICODEFORMAT, TRUE, 0); // feature 546: it asks for UTF-16 tool tips

    ComboBox = new CComboBox();
    if (!ComboBox)
        return Error(HWND(NULL), IDS_LOWMEM);
    // feature 102: the list of differences names the files; the combo box and its edit are
    // Unicode controls (comctl32 6) and are attached keeping them Unicode - the code-page
    // attach of CWindow::CreateEx turned them into code-page windows, and the items, filled
    // from UTF-8 names through the code page, showed every non-ASCII name garbled
    HWND comboHWnd = CreateWindowExW(0,
                                     L"ComboBox",
                                     L"",
                                     WS_CHILD | WS_VSCROLL | WS_CLIPSIBLINGS | WS_VISIBLE |
                                         CBS_DROPDOWN | CBS_AUTOHSCROLL,
                                     //CBS_DROPDOWNLIST,
                                     0, 0, 150, Height / 2,
                                     HWindow,             // parent
                                     (HMENU)IDC_DIFFLIST, // id
                                     DLLInstance,
                                     NULL);
    if (comboHWnd == NULL)
    {
        TRACE_E("CreateWindowEx has failed; last error: " << GetLastError());
        return FALSE;
    }
    ComboBox->AttachToWindowKeepKind(comboHWnd);
    HWND editHWnd = GetWindow(ComboBox->HWindow, GW_CHILD);
    SendMessage(editHWnd, EM_SETREADONLY, TRUE, 0);
    SendMessage(ComboBox->HWindow, WM_SETFONT, (WPARAM)EnvFont, FALSE);

    CComboBoxEdit* edit = new CComboBoxEdit();
    if (edit)
        edit->AttachToWindowKeepKind(editHWnd); // feature 102: see above
    else
        TRACE_E("LOW MEMORY");
    ComboBox->ChangeColors(); // feature 427: the drop-down list's scrollbar style in Dark

    Rebar = new CRebar();
    if (!Rebar)
        return Error(HWND(NULL), IDS_LOWMEM);
    if (!Rebar->CreateEx(WS_EX_TOOLWINDOW,
                         REBARCLASSNAME,
                         "",
                         WS_VISIBLE | WS_BORDER | WS_CHILD |
                             WS_CLIPCHILDREN | WS_CLIPSIBLINGS |
                             RBS_VARHEIGHT | CCS_NODIVIDER |
                             RBS_BANDBORDERS | CCS_NOPARENTALIGN |
                             RBS_AUTOSIZE | RBS_DBLCLKTOGGLE,
                         0, 0, 0, 0,       // dummy
                         HWindow,          // parent
                         (HMENU)IDC_REBAR, // id
                         DLLInstance,
                         Rebar))
    {
        TRACE_E("CreateWindowEx on " << REBARCLASSNAME);
        return FALSE;
    }

    // we do not want visual styles for the rebar
    if (SalGUI->DisableWindowVisualStyles(Rebar->HWindow))
    {
        // force WS_BORDER back in case it "disappeared"
        DWORD style = GetWindowLong(Rebar->HWindow, GWL_STYLE);
        style |= WS_BORDER;
        SetWindowLong(Rebar->HWindow, GWL_STYLE, style);
    }

    // Initialize and send the REBARINFO structure.
    REBARINFO rbi;
    rbi.cbSize = sizeof(REBARINFO); // Required when using this struct.
    rbi.fMask = 0;
    rbi.himl = (HIMAGELIST)NULL;
    if (!SendMessage(Rebar->HWindow, RB_SETBARINFO, 0, (LPARAM)&rbi))
        return NULL;

    REBARBANDINFO rbbi;
    rbbi.cbSize = sizeof(REBARBANDINFO);
    rbbi.fMask = RBBIM_STYLE | RBBIM_CHILD | RBBIM_CHILDSIZE |
                 RBBIM_ID;
    rbbi.fStyle = RBBS_GRIPPERALWAYS;
    rbbi.hwndChild = HToolbar;
    rbbi.wID = IDC_TOOLBAR;
    rbbi.cxMinChild = 0;
    rbbi.cyMinChild = HIWORD(SendMessage(HToolbar, TB_GETBUTTONSIZE, 0, 0));

    Rebar->InsertBand(-1, &rbbi);

    //SendMessage(Rebar->HWindow, RB_GETBANDBORDERS, (WPARAM)0, (LPARAM)&r);
    //rbbi.fMask  = RBBIM_SIZE;
    //rbbi.cx = size.cx + r.left;
    //SendMessage(Rebar->HWindow, RB_SETBANDINFO, (WPARAM)0, (LPARAM)&rbbi);

    rbbi.fMask = RBBIM_STYLE | RBBIM_CHILD | RBBIM_CHILDSIZE |
                 RBBIM_SIZE | RBBIM_ID | RBBIM_TEXT;
    rbbi.lpText = (char*)LoadStrU8(IDS_DIFFERENCES);
    rbbi.hwndChild = ComboBox->HWindow;
    rbbi.wID = IDC_DIFFLIST;
    rbbi.cxMinChild = LOWORD(GetDialogBaseUnits()) * 4;
    GetWindowRect(ComboBox->HWindow, &r);
    rbbi.cyMinChild = r.bottom - r.top;
    //rbbi.cx         = 200;

    Rebar->InsertBand(-1, &rbbi);

    RestoreRebarLayout();
    ApplyRebarColors(FALSE); // feature 427: the Dark palette for the rebar and its bands (Dark only here)

    RebarHeight = LONG(SendMessage(Rebar->HWindow, RB_GETBARHEIGHT, 0, 0)) + 4 + REBAR_BORDER;

    // create the window caption
    LeftHeader = new CFileHeaderWindow("");
    if (!LeftHeader)
        return Error(HWND(NULL), IDS_LOWMEM);
    if (!LeftHeader->CreateEx(WS_EX_STATICEDGE,
                              CWINDOW_CLASSNAME,
                              "",
                              WS_VISIBLE | WS_CHILD,
                              0, 0, 0, 0,
                              HWindow, // parent
                              NULL,    // menu
                              DLLInstance,
                              LeftHeader))
    {
        TRACE_E("CreateWindowEx has failed; last error: " << GetLastError());
        return FALSE;
    }

    RightHeader = new CFileHeaderWindow("");
    if (!RightHeader)
        return Error(HWND(NULL), IDS_LOWMEM);
    if (!RightHeader->CreateEx(WS_EX_STATICEDGE,
                               CWINDOW_CLASSNAME,
                               "",
                               WS_VISIBLE | WS_CHILD,
                               0, 0, 0, 0,
                               HWindow, // parent
                               NULL,    // menu
                               DLLInstance,
                               RightHeader))
    {
        TRACE_E("CreateWindowEx has failed; last error: " << GetLastError());
        return FALSE;
    }

    // create the file view windows
    LeftFileViewHWnd = SalCreateWindowExU8(WS_EX_STATICEDGE,
                                      FILEVIEWWINDOW_CLASSNAME,
                                      "",
                                      WS_VISIBLE | WS_CHILD | WS_VSCROLL | WS_HSCROLL,
                                      0, 0, 0, 0,
                                      HWindow,                 // parent
                                      (HMENU)IDC_LEFTFILEVIEW, // menu
                                      DLLInstance,
                                      NULL);
    if (!LeftFileViewHWnd)
    {
        TRACE_E("CreateWindowEx has failed; last error: " << GetLastError());
        return FALSE;
    }

    RightFileViewHWnd = SalCreateWindowExU8(WS_EX_STATICEDGE,
                                       FILEVIEWWINDOW_CLASSNAME,
                                       "",
                                       WS_VISIBLE | WS_CHILD | WS_VSCROLL | WS_HSCROLL,
                                       0, 0, 0, 0,
                                       HWindow,                  // parent
                                       (HMENU)IDC_RIGHTFILEVIEW, // menu
                                       DLLInstance,
                                       NULL);
    if (!RightFileViewHWnd)
    {
        TRACE_E("CreateWindowEx has failed; last error: " << GetLastError());
        return FALSE;
    }

    // disable the scrollbars
    EnableScrollBar(LeftFileViewHWnd, SB_BOTH, ESB_DISABLE_BOTH);
    EnableScrollBar(RightFileViewHWnd, SB_BOTH, ESB_DISABLE_BOTH);

    // create the split bar
    SplitBar = new CSplitBarWindow(Configuration.HorizontalView ? sbHorizontal : sbVertical);
    if (!SplitBar)
        return Error(HWND(NULL), IDS_LOWMEM);
    if (!SplitBar->Create(SPLITBARWINDOW_CLASSNAME,
                          "",
                          WS_VISIBLE | WS_CHILD,
                          0, 0, 0, 0,
                          HWindow, // parent
                          NULL,    // menu
                          DLLInstance,
                          SplitBar))
    {
        TRACE_E("CreateWindowEx has failed; last error: " << GetLastError());
        return FALSE;
    }

    // feature 427: the core's control theming for the children - the "Difference" combo box
    // (DarkMode_CFD) and the views' scrollbars (DarkMode_Explorer) stayed light in Dark; a strict
    // no-op in the Default theme
    SG->ThemeApplyToDialog(HWindow);

    // feature 570: after a change of the text size Windows posts the children their old size, too: only LayoutChilds sizes them
    // (the rebar and the combo box refuse it in their WindowProc)
    for (HWND child : {HToolbar, LeftHeader->HWindow, RightHeader->HWindow, LeftFileViewHWnd, RightFileViewHWnd, SplitBar->HWindow})
        SalChildOwnSize(child);

    UpdateToolbarButtons(UTB_ALL);

    if (InputEnabled)
        DragAcceptFiles(HWindow, TRUE);

    Initialized = TRUE;

    // ensure the worker thread gets started
    PostMessage(HWindow, WM_COMMAND, CM_RECOMPARE, 0);

    // activate the main window
    PostMessage(HWindow, WM_USER_ACTIVATEWINDOW, 0, 0);

    return TRUE;
}

HBITMAP
CMainWindow::CreateToolbarBitmap()
{
    CALL_STACK_MESSAGE1("CMainWindow::CreateToolbarBitmap()");
    COLORMAP cm;
    cm.from = 0x00FF00FF;
    // feature 427: the background is mapped to the SYSTEM face colour - the toolbar takes that
    // colour of a TB_ADDBITMAP bitmap as transparent (with the Dark face colour the disabled glyphs
    // came out as solid squares); the dark strip of the rebar shows through. The Default theme is
    // unchanged (there both colours are the same).
    cm.to = GetSysColor(COLOR_BTNFACE);
    HBITMAP bmp = CreateMappedBitmap(DLLInstance, IDB_TOOLBAR, 0, &cm, 1);
    // feature 427: in the Dark theme the legacy glyphs get the core's Dark adaptation (feature 028)
    // and the 3:1 lift of low-contrast colours; the mapped background stays as it is (the key)
    if (bmp != NULL && SG->IsDarkThemeActive())
        ThemeDarkAdaptBitmapLift(bmp, cm.to, SG->GetThemeSysColor(COLOR_BTNFACE));
    return bmp;
}

void CMainWindow::ApplyRebarColors(BOOL resetInDefault)
{
    CALL_STACK_MESSAGE2("CMainWindow::ApplyRebarColors(%d)", resetInDefault);
    // feature 427: the unthemed rebar paints its background, band text and borders with the
    // classic system colours (the light-grey strip of GitHub #25) - the Dark palette, as the core
    // gives its own top rebar; back to the defaults after a switch to the Default theme
    BOOL dark = SG->IsDarkThemeActive();
    if (!dark && !resetInDefault)
        return;
    SendMessage(Rebar->HWindow, RB_SETBKCOLOR, 0, (LPARAM)(dark ? SG->GetThemeSysColor(COLOR_BTNFACE) : CLR_DEFAULT));
    SendMessage(Rebar->HWindow, RB_SETTEXTCOLOR, 0, (LPARAM)(dark ? SG->GetThemeSysColor(COLOR_BTNTEXT) : CLR_DEFAULT));
    COLORSCHEME cs;
    cs.dwSize = sizeof(cs);
    cs.clrBtnHighlight = dark ? SG->GetThemeSysColor(COLOR_BTNHIGHLIGHT) : CLR_DEFAULT;
    cs.clrBtnShadow = dark ? SG->GetThemeSysColor(COLOR_BTNSHADOW) : CLR_DEFAULT;
    SendMessage(Rebar->HWindow, RB_SETCOLORSCHEME, 0, (LPARAM)&cs);
    SendMessage(HToolbar, TB_SETCOLORSCHEME, 0, (LPARAM)&cs);
    // 427 review M3: every band keeps the colours it got when it was inserted - set them too, or a
    // window opened in Default kept a light-grey strip after a switch to Dark
    int bands = (int)SendMessage(Rebar->HWindow, RB_GETBANDCOUNT, 0, 0);
    for (int i = 0; i < bands; i++)
    {
        REBARBANDINFOW rbbi;
        memset(&rbbi, 0, sizeof(rbbi));
        rbbi.cbSize = sizeof(REBARBANDINFOW);
        rbbi.fMask = RBBIM_COLORS;
        rbbi.clrFore = dark ? SG->GetThemeSysColor(COLOR_BTNTEXT) : CLR_DEFAULT;
        rbbi.clrBack = dark ? SG->GetThemeSysColor(COLOR_BTNFACE) : CLR_DEFAULT;
        SendMessage(Rebar->HWindow, RB_SETBANDINFOW, i, (LPARAM)&rbbi);
    }
    InvalidateRect(Rebar->HWindow, NULL, TRUE);
}

void CMainWindow::RefreshThemeChrome()
{
    CALL_STACK_MESSAGE1("CMainWindow::RefreshThemeChrome()");
    // feature 427: a live theme switch (PLUGINEVENT_COLORSCHANGED -> CC_COLORS) - the glyphs, the
    // rebar colours and the control theming follow it, so no Dark part stays in Default and back
    if (HToolbar != NULL)
    {
        HBITMAP fresh = CreateToolbarBitmap();
        if (fresh != NULL)
        {
            TBREPLACEBITMAP rb;
            rb.hInstOld = NULL;
            rb.nIDOld = (UINT_PTR)HToolbarBitmap;
            rb.hInstNew = NULL;
            rb.nIDNew = (UINT_PTR)fresh;
            rb.nButtons = 8;
            if (HToolbarBitmap != NULL && SendMessage(HToolbar, TB_REPLACEBITMAP, 0, (LPARAM)&rb))
            {
                DeleteObject(HToolbarBitmap);
                HToolbarBitmap = fresh;
            }
            else
                DeleteObject(fresh);
        }
    }
    if (Rebar != NULL && Rebar->HWindow != NULL)
        ApplyRebarColors(TRUE);
    if (ComboBox != NULL)
        ComboBox->ChangeColors(); // its own frame pens (427 review 2: light frame after Default -> Dark)
    SG->ThemeApplyToDialog(HWindow); // undoes itself in Default (THEME_DARKENED_PROP)
    RedrawWindow(HWindow, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

void CMainWindow::EnableInput(BOOL enable)
{
    CALL_STACK_MESSAGE2("CMainWindow::EnableInput(%d)", enable);
    InputEnabled = enable;
    EnableWindow(LeftFileViewHWnd, enable);
    EnableWindow(RightFileViewHWnd, enable);
    EnableWindow(ComboBox->HWindow, enable);
    UpdateToolbarButtons(UTB_ALL | (enable ? 0 : UTB_FORCEDISABLE));
    if (enable)
        SetFocus(LeftFileViewHWnd);
    // a disabled window must not accept drag&drop requests
    DragAcceptFiles(HWindow, enable);
}

void CMainWindow::LayoutChilds()
{
    CALL_STACK_MESSAGE1("CMainWindow::LayoutChilds()");
    HDWP hdwp = BeginDeferWindowPos(6);
    if (hdwp)
    {
        LONG splitPos, height;

        if (sbVertical == SplitBar->GetType())
        {
            splitPos = (LONG)(SplitProp * Width - 1);
            if (splitPos < 2)
                splitPos = 2;
            if (splitPos > Width - 5)
                splitPos = Width - 5;
            height = 0;
        }
        else
        {
            height = Height - RebarHeight - 2 * HeaderHeight - 2;
            splitPos = (LONG)(SplitProp * height - 1);
            if (splitPos < 2)
                splitPos = 2;
            if (splitPos > height - 5)
                splitPos = height - 5;
        }
        hdwp = DeferWindowPos(hdwp, Rebar->HWindow, 0, 0, 0, Width, RebarHeight, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
        if (sbVertical == SplitBar->GetType())
        {
            hdwp = DeferWindowPos(hdwp, LeftHeader->HWindow, 0, 0, RebarHeight, splitPos, HeaderHeight, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
            hdwp = DeferWindowPos(hdwp, RightHeader->HWindow, 0, splitPos + 3, RebarHeight, Width - splitPos - 3, HeaderHeight, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
            hdwp = DeferWindowPos(hdwp, LeftFileViewHWnd, 0, 0, RebarHeight + HeaderHeight + 2, splitPos, Height - HeaderHeight - RebarHeight - 2, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
            hdwp = DeferWindowPos(hdwp, RightFileViewHWnd, 0, splitPos + 3, RebarHeight + HeaderHeight + 2, Width - splitPos - 3, Height - HeaderHeight - RebarHeight - 2, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
            hdwp = DeferWindowPos(hdwp, SplitBar->HWindow, 0, splitPos, RebarHeight, 3, Height - RebarHeight, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
        }
        else
        {
            hdwp = DeferWindowPos(hdwp, LeftHeader->HWindow, 0, 0, RebarHeight, Width, HeaderHeight, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
            hdwp = DeferWindowPos(hdwp, RightHeader->HWindow, 0, 0, RebarHeight + HeaderHeight + 2 + splitPos + 3, Width, HeaderHeight, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
            hdwp = DeferWindowPos(hdwp, LeftFileViewHWnd, 0, 0, RebarHeight + HeaderHeight + 2, Width, splitPos, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
            hdwp = DeferWindowPos(hdwp, RightFileViewHWnd, 0, 0, RebarHeight + 2 * HeaderHeight + 2 + splitPos + 3, Width, height - splitPos - 3, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
            hdwp = DeferWindowPos(hdwp, SplitBar->HWindow, 0, 0, RebarHeight + HeaderHeight + 2 + splitPos, Width, 3, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
        }
        EndDeferWindowPos(hdwp);
        if (DataValid)
        {
            FileView[fviLeft]->UpdateScrollBars();
            FileView[fviRight]->UpdateScrollBars();
        }
    }
}

void CMainWindow::SelectDifference(int i, int cmd, BOOL setSel, BOOL center)
{
    CALL_STACK_MESSAGE2("CMainWindow::SelectDifference(%d)", i);
    if (!DataValid)
        return;
    if (FileView[fviLeft]->Is(fvtText))
    {
        if (i < 0 || i >= DifferencesCount)
        {
            if (!DifferencesCount)
                return;
            i = DifferencesCount - 1;
        }
        int len = int(ChangesLengths[i]);
        ((CTextFileViewWindowBase*)FileView[fviLeft])->SelectDifference(int(ChangesToLines[ViewMode][i]), len, center);
        ((CTextFileViewWindowBase*)FileView[fviRight])->SelectDifference(int(ChangesToLines[ViewMode][i]), len, center);
        if (setSel)
            SendMessage(ComboBox->HWindow, CB_SETCURSEL, i, 0);
        SelectedDifference = i;
        UpdateToolbarButtons(UTB_DIFFSSELECTION);
    }
    else
    {
        QWORD offset;
        QWORD length = 0;

        //if (DifferencesCount && (i < 0 || i >= DifferencesCount)) i = DifferencesCount - 1;

        if (i < 0 && int(Changes.size()) < MaxBinChanges)
            i = int(Changes.size()) - 1;

        if (i >= 0 && i < int(Changes.size()) && !OutOfRange)
        {
            offset = Changes[i].Offset;
            length = Changes[i].Length;
        }
        else
        {
            if (i < 0 || Changes.empty() || OutOfRange || Changes.size() >= MaxBinChanges)
            {
                OutOfRange = TRUE;
                length = ((CHexFileViewWindow*)FileView[fviLeft])->FindDifference(cmd, &offset);
            }
        }

        if (length)
        {
            ((CHexFileViewWindow*)FileView[fviLeft])->SelectDifference(offset, length, center);
            ((CHexFileViewWindow*)FileView[fviRight])->SelectDifference(offset, length, center);

            if (OutOfRange)
                SelectedDifference = FindDifference(offset);
            else
                SelectedDifference = i;

            if (SelectedDifference == -1)
            {
                OutOfRange = TRUE;
                char buf1[32];
                char buf2[32];
                char report[500], fmt[400];
                SG->ExpandPluralString(fmt, sizeof(fmt), LoadStrU8(IDS_BINREPORT2), 1, &CQuadWord().SetUI64(length));
                sprintf(report, fmt, _ui64toa(length, buf1, 10),
                        QWord2Ascii(offset, buf2, FileView[fviLeft]->GetLineNumDigits()));
                SalSendTextU8(ComboBox->HWindow, WM_SETTEXT, 0, report);
                SendMessage(GetWindow(ComboBox->HWindow, GW_CHILD), EM_SETSEL, 0, -1);
            }
            else
            {
                OutOfRange = FALSE;
                if (setSel)
                    SendMessage(ComboBox->HWindow, CB_SETCURSEL, SelectedDifference, 0);
            }
        }
        UpdateToolbarButtons(UTB_DIFFSSELECTION);
    }
}

void CMainWindow::SelectDifferenceByLine(int line, BOOL center)
{
    CALL_STACK_MESSAGE2("CMainWindow::SelectDifferenceByLine(%d)", line);
    int i = int(LinesToChanges[line]);
    if (i != -1)
        SelectDifference(i, 0, TRUE, center);
}

BOOL CMainWindow::GetDifferenceRange(int line, int* start, int* end)
{
    CALL_STACK_MESSAGE2("CMainWindow::GetDifferenceRange(%d, , )", line);
    int i = int(LinesToChanges[line]);
    if (i == -1)
        return FALSE;
    *start = int(ChangesToLines[ViewMode][i]);
    *end = *start + int(ChangesLengths[i]) - 1;
    return TRUE;
}

void CMainWindow::SelectDifferenceByOffset(QWORD offset, BOOL center)
{
    CALL_STACK_MESSAGE1("CMainWindow::SelectDifferenceByOffset()");

    if (Changes.size() == 0 ||
        Changes[Changes.size() - 1].Offset +
                Changes[Changes.size() - 1].Length <=
            offset)
        return;

    int l = 0;
    int r = int(Changes.size()) - 1;
    int mid;

    while (l <= r)
    {
        mid = ((l + r) / 2);

        if (Changes[mid].Offset <= offset &&
            Changes[mid].Offset + Changes[mid].Length > offset)
        {
            OutOfRange = FALSE;
            SelectDifference(mid, 0, TRUE, center);
            return; // found it
        }
        if (Changes[mid].Offset < offset)
            l = mid + 1;
        else
            r = mid - 1;
    }
}

int CMainWindow::FindDifference(QWORD offset)
{
    CALL_STACK_MESSAGE1("CMainWindow::FindDifference()");
    if (Changes.size() == 0 ||
        Changes[Changes.size() - 1].Offset < offset)
        return -1;

    int l = 0;
    int r = int(Changes.size()) - 1;
    int mid;

    // we know it is there; keep searching until we find it
    while (1)
    {
        mid = ((l + r) / 2);

        if (Changes[mid].Offset == offset)
            return mid;
        if (Changes[mid].Offset < offset)
            l = mid + 1;
        else
            r = mid - 1;
    }
}

BOOL CMainWindow::EnableToolbarButton(UINT cmd, BOOL enable)
{
    CALL_STACK_MESSAGE3("CMainWindow::EnableToolbarButton(0x%X, %d)", cmd, enable);
    if (SendMessage(HToolbar, TB_ISBUTTONENABLED, cmd, 0) == enable)
        return TRUE;
    return SendMessage(HToolbar, TB_ENABLEBUTTON, cmd, enable) != 0;
}

void CMainWindow::UpdateToolbarButtons(DWORD flags)
{
    CALL_STACK_MESSAGE2("CMainWindow::UpdateToolbarButtons(0x%X)", flags);
    HMENU menu = GetMenu(HWindow);
    if (DataValid && (flags & UTB_FORCEDISABLE) == 0)
    {
        if (flags & UTB_TEXTSELECTION)
        {
            BOOL bIsSelection = FileView[fviLeft]->IsSelected() || FileView[fviRight]->IsSelected();
            EnableToolbarButton(CM_COPY, bIsSelection);
            EnableMenuItem(menu, CM_COPY, bIsSelection ? (MF_BYCOMMAND | MF_ENABLED) : (MF_BYCOMMAND | MF_GRAYED));
        }
        if (flags & UTB_DIFFSSELECTION)
        {
            EnableToolbarButton(CM_FIRSTDIFF, SelectedDifference != 0 && SelectedDifference != -1 || OutOfRange);
            EnableToolbarButton(CM_PREVDIFF, SelectedDifference != 0 && SelectedDifference != -1 || OutOfRange);
            EnableToolbarButton(CM_NEXTDIFF, DifferencesCount != 0 && SelectedDifference != DifferencesCount - 1);
            EnableToolbarButton(CM_LASTDIFF, DifferencesCount != 0 && SelectedDifference != DifferencesCount - 1);
            EnableMenuItem(menu, CM_FIRSTDIFF, MF_BYCOMMAND | (SelectedDifference != 0 && SelectedDifference != -1 || OutOfRange ? MF_ENABLED : MF_GRAYED));
            EnableMenuItem(menu, CM_PREVDIFF, MF_BYCOMMAND | (SelectedDifference != 0 && SelectedDifference != -1 || OutOfRange ? MF_ENABLED : MF_GRAYED));
            EnableMenuItem(menu, CM_NEXTDIFF, MF_BYCOMMAND | ((DifferencesCount != 0 && SelectedDifference != DifferencesCount - 1) ? MF_ENABLED : MF_GRAYED));
            EnableMenuItem(menu, CM_LASTDIFF, MF_BYCOMMAND | ((DifferencesCount != 0 && SelectedDifference != DifferencesCount - 1) ? MF_ENABLED : MF_GRAYED));
        }
        if (flags & UTB_MENU)
        {
            bool bHorizontalView = SplitBar->GetType() == sbHorizontal;

            CheckMenuItem(menu, CM_VIEW_HORIZONTAL, bHorizontalView ? (MF_BYCOMMAND | MF_CHECKED) : (MF_BYCOMMAND | MF_UNCHECKED));
            if (bHorizontalView)
            {
                SalModifyMenuU8(menu, CM_MAXLEFTVIEW, MF_BYCOMMAND | MF_STRING, CM_MAXLEFTVIEW, LoadStrU8(IDS_MAXTOPVIEW));
                SalModifyMenuU8(menu, CM_MAXRIGHTVIEW, MF_BYCOMMAND | MF_STRING, CM_MAXRIGHTVIEW, LoadStrU8(IDS_MAXBOTTOMVIEW));
                FcDarkMenuSync(HWindow); // feature 512: ModifyMenu gave the two items the native type back
            }
            EnableMenuItem(menu, CM_RECOMPARE, MF_BYCOMMAND | MF_ENABLED);
            EnableToolbarButton(CM_RECOMPARE, TRUE);
            if (FileView[fviLeft] == NULL || FileView[fviLeft]->Is(fvtText))
            {
                CheckMenuItem(menu, CM_ONLYDIFFERENCES, MF_BYCOMMAND | (ViewMode == fvmStandard ? MF_UNCHECKED : MF_CHECKED));
                EnableMenuItem(menu, CM_ONLYDIFFERENCES, MF_BYCOMMAND | MF_ENABLED);
                CheckMenuItem(menu, CM_SHOWWHITESPACE, MF_BYCOMMAND | (ShowWhiteSpace ? MF_CHECKED : MF_UNCHECKED));
                EnableMenuItem(menu, CM_SHOWWHITESPACE, MF_BYCOMMAND | MF_ENABLED);
                CheckMenuItem(menu, CM_DETAILDIFF, MF_BYCOMMAND | (DetailedDifferences ? MF_CHECKED : MF_UNCHECKED));
                EnableMenuItem(menu, CM_DETAILDIFF, MF_BYCOMMAND | MF_ENABLED);
                CheckMenuItem(menu, CM_SHOWCARET, MF_BYCOMMAND | (ShowCaret ? MF_CHECKED : MF_UNCHECKED));
                EnableMenuItem(menu, CM_SHOWCARET, MF_BYCOMMAND | MF_ENABLED);
            }
            else
            {
                CheckMenuItem(menu, CM_ONLYDIFFERENCES, MF_BYCOMMAND | MF_UNCHECKED);
                EnableMenuItem(menu, CM_ONLYDIFFERENCES, MF_BYCOMMAND | MF_GRAYED);
                CheckMenuItem(menu, CM_SHOWWHITESPACE, MF_BYCOMMAND | MF_UNCHECKED);
                EnableMenuItem(menu, CM_SHOWWHITESPACE, MF_BYCOMMAND | MF_GRAYED);
                CheckMenuItem(menu, CM_DETAILDIFF, MF_BYCOMMAND | MF_UNCHECKED);
                EnableMenuItem(menu, CM_DETAILDIFF, MF_BYCOMMAND | MF_GRAYED);
                CheckMenuItem(menu, CM_SHOWCARET, MF_BYCOMMAND | MF_UNCHECKED);
                EnableMenuItem(menu, CM_SHOWCARET, MF_BYCOMMAND | MF_GRAYED);
            }
            CheckMenuItem(menu, CM_AUTOCOPY, Configuration.AutoCopy ? (MF_BYCOMMAND | MF_CHECKED) : (MF_BYCOMMAND | MF_UNCHECKED));
        }
    }
    else
    {
        if (flags & UTB_TEXTSELECTION)
        {
            EnableToolbarButton(CM_COPY, FALSE);
            EnableMenuItem(menu, CM_COPY, MF_BYCOMMAND | MF_GRAYED);
        }
        if (flags & UTB_DIFFSSELECTION)
        {
            EnableToolbarButton(CM_FIRSTDIFF, FALSE);
            EnableToolbarButton(CM_PREVDIFF, FALSE);
            EnableToolbarButton(CM_NEXTDIFF, FALSE);
            EnableToolbarButton(CM_LASTDIFF, FALSE);
            EnableMenuItem(menu, CM_FIRSTDIFF, MF_BYCOMMAND | MF_GRAYED);
            EnableMenuItem(menu, CM_PREVDIFF, MF_BYCOMMAND | MF_GRAYED);
            EnableMenuItem(menu, CM_NEXTDIFF, MF_BYCOMMAND | MF_GRAYED);
            EnableMenuItem(menu, CM_LASTDIFF, MF_BYCOMMAND | MF_GRAYED);
        }
        if (flags & UTB_MENU)
        {
            EnableMenuItem(menu, CM_RECOMPARE, MF_BYCOMMAND | MF_GRAYED);
            EnableToolbarButton(CM_RECOMPARE, FALSE);
            CheckMenuItem(menu, CM_ONLYDIFFERENCES, MF_BYCOMMAND | MF_UNCHECKED);
            EnableMenuItem(menu, CM_ONLYDIFFERENCES, MF_BYCOMMAND | MF_GRAYED);
            CheckMenuItem(menu, CM_SHOWWHITESPACE, MF_BYCOMMAND | MF_UNCHECKED);
            EnableMenuItem(menu, CM_SHOWWHITESPACE, MF_BYCOMMAND | MF_GRAYED);
            CheckMenuItem(menu, CM_SHOWCARET, MF_BYCOMMAND | MF_UNCHECKED);
            EnableMenuItem(menu, CM_SHOWCARET, MF_BYCOMMAND | MF_GRAYED);
            CheckMenuItem(menu, CM_SHOWCARET, MF_BYCOMMAND | MF_UNCHECKED);
            EnableMenuItem(menu, CM_SHOWCARET, MF_BYCOMMAND | MF_GRAYED);
        }
    }

    if (flags & UTB_MENU)
    {
        UINT enable = InputEnabled ? (MF_BYCOMMAND | MF_ENABLED) : (MF_BYCOMMAND | MF_GRAYED);

        EnableMenuItem(menu, CM_COMPARE, enable);
        //EnableMenuItem(menu, CM_RECOMPARE, enable);
        EnableMenuItem(menu, CM_MAXIMIZE, enable);
        EnableMenuItem(menu, CM_VIEW_HORIZONTAL, enable);
        EnableMenuItem(menu, CM_OPTIONS, enable);
        EnableMenuItem(menu, CM_ABOUT, enable);
    }
}

BOOL CMainWindow::RebuildFileViewScripts(BOOL& cancel)
{
    CALL_STACK_MESSAGE1("CMainWindow::RebuildFileViewScripts()");

    DataValid = FALSE;
    cancel = FALSE;

    CTextFileViewWindowBase* leftFileView = (CTextFileViewWindowBase*)FileView[fviLeft];
    CTextFileViewWindowBase* rightFileView = (CTextFileViewWindowBase*)FileView[fviRight];

    int maxWidth = 0;
    if (leftFileView->RebuildScript(ChangesLengths, ChangesToLines, ViewMode,
                                    TRUE, maxWidth, cancel) &&
        rightFileView->RebuildScript(ChangesLengths, ChangesToLines, ViewMode,
                                     FALSE, maxWidth, cancel) &&
        leftFileView->SetMaxWidth(maxWidth) &&
        rightFileView->SetMaxWidth(maxWidth))
    {
        // compute LinesToChanges
        LinesToChanges.resize(leftFileView->GetScriptSize());
        fill(LinesToChanges.begin(), LinesToChanges.end(), -1);
        DWORD i;
        for (i = 0; i < ChangesLengths.size(); ++i)
        {
            fill(
                LinesToChanges.begin() + ChangesToLines[ViewMode][i],
                LinesToChanges.begin() + ChangesToLines[ViewMode][i] + ChangesLengths[i],
                i);
        }

        ((CTextFileViewWindowBase*)FileView[fviLeft])->SetDetailedDifferences(DetailedDifferences);
        ((CTextFileViewWindowBase*)FileView[fviRight])->SetDetailedDifferences(DetailedDifferences);

        DataValid = TRUE;

        if (SelectedDifference != -1)
            SelectDifference(SelectedDifference);

        // ensure all windows get repainted
        InvalidateRect(LeftFileViewHWnd, NULL, FALSE);
        UpdateWindow(LeftFileViewHWnd);
        InvalidateRect(RightFileViewHWnd, NULL, FALSE);
        UpdateWindow(RightFileViewHWnd);
        ShowWindow(HWindow, SW_SHOW);
        SetForegroundWindow(HWindow);
        UpdateWindow(HWindow);

        return TRUE; // success
    }

    // something went wrong
    FileView[fviLeft]->InvalidateData(); // ensure the windows are repainted
    FileView[fviRight]->InvalidateData();
    LeftHeader->SetText("");
    RightHeader->SetText("");
    return FALSE;
}

void CMainWindow::ResetComboBox(BOOL* cancel)
{
    CALL_STACK_MESSAGE1("CMainWindow::ResetComboBox()");
    SendMessage(ComboBox->HWindow, WM_SETREDRAW, FALSE, 0);
    SendMessage(ComboBox->HWindow, CB_RESETCONTENT, 0, 0);
    if (ChangesToLines[ViewMode].size())
    {
        GetAsyncKeyState(VK_ESCAPE); // init GetAsyncKeyState - viz help

        size_t i;
        for (i = 0; i < TextChanges.size();)
        {
            size_t deleted = TextChanges[i].Deleted;   // # lines of file 0 changed here.
            size_t inserted = TextChanges[i].Inserted; // # lines of file 1 changed here.
            size_t line0 = TextChanges[i].DeletePos;   // Line number of 1st deleted line.
            size_t line1 = TextChanges[i].InsertPos;   // Line number of 1st inserted line.
            const char* path0 = SG->SalPathFindFileName(Path1);
            const char* path1 = SG->SalPathFindFileName(Path2);
            // feature 102: UTF-8 templates and names, exact-size buffers (two names of 255
            // Chinese characters are 1,530 bytes - the 780-byte buffer could overflow), added as
            // UTF-16 to the Unicode combo box
            char* buf = NULL;

            ++i;

            if (deleted)
            {
                if (inserted)
                {
                    // change
                    char* buf2;
                    if (deleted > 1)
                        buf2 = SprintfAlloc(LoadStrU8(IDS_CHANGEFROM2), i, line0 + 1, line0 + deleted, path0);
                    else
                        buf2 = SprintfAlloc(LoadStrU8(IDS_CHANGEFROM1), i, line0 + 1, path0);
                    if (buf2 != NULL)
                    {
                        if (inserted > 1)
                            buf = SprintfAlloc(LoadStrU8(IDS_CHANGETO2), buf2, line1 + 1, line1 + inserted, path1);
                        else
                            buf = SprintfAlloc(LoadStrU8(IDS_CHANGETO1), buf2, line1 + 1, path1);
                        free(buf2);
                    }
                }
                else
                {
                    // delete
                    if (deleted > 1)
                        buf = SprintfAlloc(LoadStrU8(IDS_DELETE2), i, line0 + 1, line0 + deleted, path0);
                    else
                        buf = SprintfAlloc(LoadStrU8(IDS_DELETE1), i, line0 + 1, path0);
                }
            }
            else
            {
                // insert; feature 102: "from right file (%s) ... in left file (%s)" - the names
                // were passed the other way round (left name as the right file's)
                if (inserted > 1)
                    buf = SprintfAlloc(LoadStrU8(IDS_ADD2), i, line1 + 1, line1 + inserted, path1, line0, path0);
                else
                    buf = SprintfAlloc(LoadStrU8(IDS_ADD1), i, line1 + 1, path1, line0, path0);
            }

            WCHAR* bufW = buf != NULL ? SplU8ToWAlloc(buf) : NULL;
            free(buf);
            // encoding-check: allow utf8-to-legacy-sink - SendMessageW with the UTF-16 text (SplU8ToWAlloc) - the wide message (255)
            LRESULT ret = bufW != NULL ? SendMessageW(ComboBox->HWindow, CB_ADDSTRING, 0, (LPARAM)bufW) : CB_ERRSPACE;
            free(bufW);
            if (ret == CB_ERR || ret == CB_ERRSPACE)
            {
                TRACE_E("CB_ADDSTRING has failed, i = " << DWORD(i));
                break;
            }

            if ((GetAsyncKeyState(VK_ESCAPE) & 0x8001) && GetForegroundWindow() == HWindow)
            {
                MSG msg; // discard the queued ESC
                while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
                    ;
                if (cancel)
                {
                    *cancel = TRUE;
                    break;
                }
            }
        }
    }
    SendMessage(ComboBox->HWindow, WM_SETREDRAW, TRUE, 0);
}

void CMainWindow::SaveRebarLayout()
{
    CALL_STACK_MESSAGE1("CMainWindow::SaveRebarLayout()");
    // save the band information for the toolbar
    Rebar->GetBandParams(IDC_TOOLBAR, BandsParams + BI_TOOLBAR);
    // save the band information for the combo box
    Rebar->GetBandParams(IDC_DIFFLIST, BandsParams + BI_DIFFLIST);
}

void CMainWindow::RestoreRebarLayout()
{
    CALL_STACK_MESSAGE1("CMainWindow::RestoreRebarLayout()");
    if (BandsParams[0].Width == -1)
    {
        // the dimensions are not stored in the configuration
        // apply the default layout and compute the dimensions
        SIZE size;
        RECT r, r2;
        LRESULT index = SendMessage(Rebar->HWindow, RB_IDTOINDEX, IDC_TOOLBAR, 0);
        SendMessage(HToolbar, TB_GETMAXSIZE, (WPARAM)0, (LPARAM)&size);
        SendMessage(Rebar->HWindow, RB_GETBANDBORDERS, (WPARAM)index, (LPARAM)&r);
        GetClientRect(HWindow, &r2);
        r2.right -= r2.left;
        // Petr: tweaked so that in the default configuration the Differences band uses as much of the rebar as possible (except for the toolbar and its spacer)
        BandsParams[BI_TOOLBAR].Width = size.cx + r.left + 50 /* spacer */;
        BandsParams[BI_TOOLBAR].Style = 0;
        BandsParams[BI_TOOLBAR].Index = 0;
        if (r2.right > (LONG)BandsParams[BI_TOOLBAR].Width &&
            r2.right - BandsParams[BI_TOOLBAR].Width > 2 * BandsParams[BI_TOOLBAR].Width)
        {
            BandsParams[BI_DIFFLIST].Width = r2.right - BandsParams[BI_TOOLBAR].Width;
        }
        else
        {
            BandsParams[BI_DIFFLIST].Width = 2 * BandsParams[BI_TOOLBAR].Width;
        }
        BandsParams[BI_DIFFLIST].Style = 0;
        BandsParams[BI_DIFFLIST].Index = 1;
    }
    // band with the toolbar
    Rebar->SetBandParams(IDC_TOOLBAR, BandsParams + BI_TOOLBAR);
    // band with the combo box
    Rebar->SetBandParams(IDC_DIFFLIST, BandsParams + BI_DIFFLIST);
}

void CMainWindow::SpawnWorker(const char* path1, const char* path2,
                              BOOL recompare, const CCompareOptions& options)
{
    CALL_STACK_MESSAGE3("CMainWindow::SpawnWorker(%s, %s, )", path1, path2);

    Recompare = recompare;

    // if a worker is still running, terminate it
    CancelWorker = CW_SILENT;
    TRACE_I("SpawnWorker: waiting 'til worker finished");
    while (1)
    {
        if (MsgWaitForMultipleObjects(1, &WorkerEvent, FALSE, INFINITE, QS_ALLEVENTS | QS_SENDMESSAGE) == WAIT_OBJECT_0)
            break;
        TRACE_I("HaveMessage");
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) // feature 102: wide, as the thread's main loop
        {
            if (!TranslateAcceleratorW(HWindow, HAccels, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
    TRACE_I("SpawnWorker: worker has finished");

    CalculatingDetailedDifferences = FALSE;
    CancelWorker = CW_CONTINUE;
    CCompareOptions opt = options;
    opt.DetailedDifferences = DetailedDifferences ? 1 : 0;
    CFilecompWorker* worker = new CFilecompWorker(HWindow, HWindow, path1,
                                                  path2, opt, CancelWorker, WorkerEvent);
    if (!worker)
        Error(HWindow, IDS_LOWMEM);
    else
    {
        ResetEvent(WorkerEvent);
        if (!worker->Create(ThreadQueue))
        {
            delete worker;
            SetEvent(WorkerEvent); // so we do not wait for it unnecessarily
            TRACE_I("Nepovedlo se spustit diff worker thread.");
        }
        else
        {
            EnableInput(FALSE);
            // feature 102: a UTF-8 template with the UTF-8 names (068 F-P5-09 had to fall back
            // to the code-page call because the template was code-page text: the names were
            // garbled in cs/de/fr/hu/sk), in a buffer of the exact size
            char* buf = SprintfAlloc(LoadStrU8(IDS_MAINWNDHEADERCOMPUTING), SG->SalPathFindFileName(path1),
                                     SG->SalPathFindFileName(path2));
            if (buf != NULL)
            {
                SetWindowTitleU8(HWindow, buf);
                free(buf);
            }
            SetWait(TRUE);
        }
    }
}

void CMainWindow::SetWait(BOOL wait)
{
    CALL_STACK_MESSAGE2("CMainWindow::SetWait(%d)", wait);
    if (Wait != wait)
    {
        Wait = wait;
        POINT pt;
        GetCursorPos(&pt);

        // ensure the cursor is redrawn correctly
        if (Wait)
            SetCursor(HWaitCursor);
        else
            SetCursorPos(pt.x, pt.y);
    }
}

template <class CChar>
bool CMainWindow::TextFilesDiffer(CTextCompareResults<CChar>* res, char* message, UINT& type, const char* (&encoding)[2])
{
    DataValid = FALSE;

    // store the results
    LinesToChanges.clear();
    ChangesToLines[0].clear();
    ChangesToLines[1].clear();
    res->ChangesToLines.swap(ChangesToLines[0]);
    res->ChangesLengths.swap(ChangesLengths);
    res->Changes.swap(TextChanges);

    // ensure the file view control uses the correct type
    if (FileView[fviLeft])
    {
        FileView[fviLeft]->DetachWindow();
        delete FileView[fviLeft];
    }
    FileView[fviLeft] = new TTextFileViewWindow<CChar>(fviLeft, ShowWhiteSpace, this);
    if (!FileView[fviLeft])
    {
        strcpy(message, LoadStrU8(IDS_LOWMEM)); // feature 102: UTF-8 (the message may carry a name)
        return FALSE; // do not deallocate buffers provided by CTextCompareResults
    }
    FileView[fviLeft]->AttachToWindowKeepKind(LeftFileViewHWnd);
    // ensure the window gets initialized
    SendMessage(LeftFileViewHWnd, WM_USER_CREATE, 0, 0);

    if (FileView[fviRight])
    {
        FileView[fviRight]->DetachWindow();
        delete FileView[fviRight];
    }
    FileView[fviRight] = new TTextFileViewWindow<CChar>(fviRight, ShowWhiteSpace, this);
    if (!FileView[fviRight])
    {
        strcpy(message, LoadStrU8(IDS_LOWMEM));
        return FALSE; // do not deallocate buffers provided by CTextCompareResults
    }
    FileView[fviRight]->AttachToWindowKeepKind(RightFileViewHWnd);
    // ensure the window gets initialized
    SendMessage(RightFileViewHWnd, WM_USER_CREATE, 0, 0);

    FileView[fviLeft]->SetSiblink(FileView[fviRight]);
    FileView[fviRight]->SetSiblink(FileView[fviLeft]);

    TTextFileViewWindow<CChar>* leftFileView = (TTextFileViewWindow<CChar>*)FileView[fviLeft];
    TTextFileViewWindow<CChar>* rightFileView = (TTextFileViewWindow<CChar>*)FileView[fviRight];

    // take ownership of the data; from now on it must be deallocated here
    // when passed in CTextCompareResults
    leftFileView->SetData(res->Files[0].Text, res->Files[0].Lines, res->Files[0].LineScript);
    rightFileView->SetData(res->Files[1].Text, res->Files[1].Lines, res->Files[1].LineScript);

    BOOL success = FALSE;
    BOOL cancel;
    if (!Recompare)
        SelectedDifference = -1;
    Options = res->Options;
    if (RebuildFileViewScripts(cancel))
    {
        DifferencesCount = int(ChangesToLines[ViewMode].size());

        strcpy(Path1, res->Files[0].Name);
        strcpy(Path2, res->Files[1].Name);
        LeftHeader->SetText(Path1);
        RightHeader->SetText(Path2);

        ResetComboBox(&cancel);
        if (!cancel)
        {
            SetFocus(FileView[Active]->HWindow);

            SelectDifference(max(SelectedDifference, 0));

            success = TRUE;
        }
    }

    if (cancel)
    {
        strcpy(message, LoadStrU8(IDS_CANCELED));
        type = MB_ICONEXCLAMATION;
    }
    if (!success)
    {
        SendMessage(ComboBox->HWindow, CB_RESETCONTENT, 0, 0);
        DataValid = FALSE;
        LeftHeader->SetText("");
        RightHeader->SetText("");
        leftFileView->InvalidateData(); // ensure the windows are repainted
        rightFileView->InvalidateData();
    }

    encoding[0] = res->Files[0].Encoding;
    encoding[1] = res->Files[1].Encoding;

    return TRUE;
}

// ****************************************************************************
//
// Feature 512 (F-03): the menu bar, its popups and the context menus drawn in the Dark palette
// (src/common/themes_darkmenu.h - the look of Code View / MD View); native again in Default, also
// after a live switch (PLUGINEVENT_COLORSCHANGED -> WM_USER_CFGCHNG CC_COLORS)
//

static COLORREF FcDarkMenuColor(int index) { return SG->GetThemeSysColor(index); }
static HBRUSH FcDarkMenuBrush(int index) { return SG->GetThemeSysColorBrush(index); }

BOOL FcDarkMenuSync(HWND hwnd)
{
    HMENU menu = GetMenu(hwnd);
    if (menu == NULL)
        return FALSE;
    ThemeDarkMenuSetPalette(FcDarkMenuColor, FcDarkMenuBrush);
    BOOL applied = ThemeDarkMenuIsApplied(menu);
    if (SG->IsDarkThemeActive())
    {
        ThemeDarkMenuApply(menu); // also the items a ModifyMenu gave the native type back
        return !applied;
    }
    if (applied)
    {
        ThemeDarkMenuRestore(menu, true); // only this window's thread draws its menu
        return TRUE;
    }
    return FALSE;
}

void FcDarkMenuPopup(HMENU popup, BOOL beforeTrack)
{
    if (popup == NULL)
        return;
    if (beforeTrack)
    {
        if (SG->IsDarkThemeActive())
        {
            ThemeDarkMenuSetPalette(FcDarkMenuColor, FcDarkMenuBrush);
            ThemeDarkMenuApplyPopup(popup);
        }
    }
    else
        ThemeDarkMenuRestore(popup, true);
}

BOOL FcDarkMenuMessage(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT& result)
{
    switch (uMsg)
    {
    case WM_MEASUREITEM:
        if (wParam == 0 && ThemeDarkMenuMeasureItem((MEASUREITEMSTRUCT*)lParam, ThemeDarkMenuWindowDpi(hwnd)))
        {
            result = TRUE;
            return TRUE;
        }
        break;

    case WM_DRAWITEM:
        if (wParam == 0 && ThemeDarkMenuDrawItem((const DRAWITEMSTRUCT*)lParam, ThemeDarkMenuWindowDpi(hwnd)))
        {
            result = TRUE;
            return TRUE;
        }
        break;

    case WM_MENUCHAR:
    {
        LRESULT r = ThemeDarkMenuHandleMenuChar(hwnd, (HMENU)lParam, wParam); // owner-drawn items' mnemonics
        if (HIWORD(r) != MNC_IGNORE)
        {
            result = r;
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

LRESULT
CMainWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CMainWindow::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg,
                             wParam, lParam);
    //TRACE_I("CMainWindow::WindowProc(uMsg " << (void *)uMsg << " wParam " << wParam << " lParam " << lParam);
    {
        // feature 512 (F-03): the dark menu
        LRESULT menuResult = 0;
        if (FcDarkMenuMessage(HWindow, uMsg, wParam, lParam, menuResult))
            return menuResult;
        if ((uMsg == WM_NCPAINT || uMsg == WM_NCACTIVATE) && ThemeDarkMenuIsApplied(GetMenu(HWindow)))
        {
            LRESULT r = CWindow::WindowProc(uMsg, wParam, lParam);
            ThemeDarkMenuPaintBarLine(HWindow); // F-02: the light row under the bar
            return r;
        }
        if (uMsg == WM_PRINT && (lParam & PRF_NONCLIENT) != 0 && ThemeDarkMenuIsApplied(GetMenu(HWindow)))
        {
            LRESULT r = CWindow::WindowProc(uMsg, wParam, lParam);
            ThemeDarkMenuPaintBarLine(HWindow, (HDC)wParam); // the same row in a WM_PRINT copy
            return r;
        }
        if (uMsg == WM_DPICHANGED && ThemeDarkMenuIsApplied(GetMenu(HWindow)))
        {
            ThemeDarkMenuRemeasure(GetMenu(HWindow)); // feature 424: the items at the new DPI
            DrawMenuBar(HWindow);
        }
    }
    switch (uMsg)
    {
    case WM_CREATE:
    {
        if (!Init())
            return -1;
        if (FcDarkMenuSync(HWindow)) // feature 512 (F-03)
            DrawMenuBar(HWindow);
        // feature 118 (interface 107): the comparator window holds nothing to lose - it only
        // reads the two files, also while it is comparing - so an installer's close request is not
        // declined because of it; Release() then closes it without a question (CM_EXIT cancels a
        // running comparison silently, see WM_USER_WORKERNOTIFIES). Its own dialogs and message
        // boxes are separate, undeclared windows: while one is open, the program declines.
        SG->SetWindowClosesUnattended(HWindow, TRUE);
        return 0;
    }

    case WM_ERASEBKGND:
    {
        return 1;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);

        RECT r1, r2, r3;
        GetClientRect(HWindow, &r1);
        GetClientRect(LeftHeader->HWindow, &r2);
        // draw the gap between the rebar and the header
        r3.top = RebarHeight - REBAR_BORDER;
        r3.bottom = RebarHeight;
        r3.left = 0;
        r3.right = r1.right;
        // feature 427: the auto-sized rebar is shorter than RebarHeight - nothing painted the rows
        // between its real bottom and the gap. In Dark they get the Dark face colour; in Default
        // white, the colour a window opened in Default shows there (review 3, M4: after a switch
        // Dark -> Default the dark rows stayed)
        RECT rr;
        GetWindowRect(Rebar->HWindow, &rr);
        POINT pt = {0, rr.bottom};
        ScreenToClient(HWindow, &pt);
        if (pt.y >= 0 && pt.y < r3.top)
        {
            RECT below = r3;
            below.top = pt.y;
            below.bottom = r3.top;
            FillRect(dc, &below, SG->IsDarkThemeActive() ? SG->GetThemeSysColorBrush(COLOR_BTNFACE)
                                                         : (HBRUSH)GetStockObject(WHITE_BRUSH));
        }
        FillRect(dc, &r3, SG->GetThemeSysColorBrush(COLOR_BTNFACE)); // feature 427: dark in Dark
        // draw the gap between the header and the text window
        r3.top = RebarHeight + r2.bottom + 2;
        r3.bottom = r3.top + 2;
        FillRect(dc, &r3, SG->GetThemeSysColorBrush(COLOR_BTNFACE)); // feature 427: dark in Dark

        EndPaint(HWindow, &ps);
        return 0;
    }

    case WM_SIZE:
    {
        Height = HIWORD(lParam);
        Width = LOWORD(lParam);
        LayoutChilds();
        return 0;
    }

    case WM_ACTIVATE:
    {
        if (InputEnabled && LOWORD(wParam) != WA_INACTIVE && DataValid)
        {
            SetFocus(FileView[Active]->HWindow);
            return 0;
        }
        break;
    }

    case WM_TIMER:
    {
        if (wParam == 666) // post CM_EXIT; the modal dialog should be gone by now
        {
            KillTimer(HWindow, 666);
            PostMessage(HWindow, WM_COMMAND, CM_EXIT, 0);
            return 0;
        }
        if (wParam == TIMER_FRAMECHANGED)
        {
            KillTimer(HWindow, TIMER_FRAMECHANGED);
            RECT r;
            GetClientRect(HWindow, &r);
            if (!IsIconic(HWindow) && (r.bottom != Height || r.right != Width))
            {
                Height = r.bottom;
                Width = r.right;
                LayoutChilds();
            }
            return 0;
        }
        break;
    }

    case WM_COMMAND:
    {
        if (!InputEnabled)
        {
            if (LOWORD(wParam) == CM_CANCEL)
                CancelWorker = CW_CANCEL;
            if (LOWORD(wParam) == CM_EXIT)
                CancelWorker = CW_EXIT;
            return 0;
        }
        switch (LOWORD(wParam))
        {
        case CM_MAXIMIZE:
        {
            WPARAM wParam2;
            if (IsZoomed(HWindow))
                wParam2 = SC_RESTORE;
            else
                wParam2 = SC_MAXIMIZE;
            SendMessage(HWindow, WM_SYSCOMMAND, wParam2, 0);
            return 0;
        }

        case CM_VIEW_HORIZONTAL:
        {
            bool bHoriz = SplitBar->GetType() != sbHorizontal;
            HMENU hMenu = GetMenu(HWindow);

            SplitBar->SetType(bHoriz ? sbHorizontal : sbVertical);
            CheckMenuItem(hMenu, CM_VIEW_HORIZONTAL, MF_BYCOMMAND | (bHoriz ? MF_CHECKED : MF_UNCHECKED));
            SalModifyMenuU8(hMenu, CM_MAXLEFTVIEW, MF_BYCOMMAND | MF_STRING, CM_MAXLEFTVIEW, LoadStrU8(bHoriz ? IDS_MAXTOPVIEW : IDS_MAXLEFTVIEW));
            SalModifyMenuU8(hMenu, CM_MAXRIGHTVIEW, MF_BYCOMMAND | MF_STRING, CM_MAXRIGHTVIEW, LoadStrU8(bHoriz ? IDS_MAXBOTTOMVIEW : IDS_MAXRIGHTVIEW));
            FcDarkMenuSync(HWindow); // feature 512: ModifyMenu gave the two items the native type back
            LayoutChilds();
            return 0;
        }

        case CM_CANCEL:
        {
            HWND focus = GetFocus();
            if ((focus == ComboBox->HWindow ||
                 focus == GetWindow(ComboBox->HWindow, GW_CHILD)) &&
                DataValid)
            {
                SetFocus(FileView[Active]->HWindow);
                return 0;
            }
        }
            // keep going ...
        case CM_EXIT:
            if (!IsWindowEnabled(HWindow))
            { // close all dialogs above this one (send them WM_CLOSE, then repost CM_EXIT here)
                SG->CloseAllOwnedEnabledDialogs(HWindow);
                SetTimer(HWindow, 666, 100, NULL);
                return 0;
            }

            DestroyWindow(HWindow);
            return 0;

        case CM_COPY:
        {
            if (DataValid)
            {
                FileView[Active]->CopySelection();
            }
            return 0;
        }

        case CM_ALTUP:
        {
            if (!DataValid)
                return 0;
            HWND focus = GetFocus();
            if (focus == ComboBox->HWindow || focus == GetWindow(ComboBox->HWindow, GW_CHILD))
            {
                BOOL state = SendMessage(ComboBox->HWindow, CB_GETDROPPEDSTATE, 0, 0) != 0;
                SendMessage(ComboBox->HWindow, CB_SHOWDROPDOWN, !state, 0);
                return 0;
            }
            UINT state = GetMenuState(GetMenu(HWindow), CM_PREVDIFF, MF_BYCOMMAND);
            if (state & (MF_DISABLED | MF_GRAYED))
            {
                if (DifferencesCount > 0) // Petr: if the view is scrolled elsewhere, Alt+Arrow should focus the difference; with only one difference this did not work at all, otherwise it worked only by switching to next/previous
                    SelectDifference(SelectedDifference, CM_PREVDIFF);
                return 0;
            }
        }
            // keep going

        case CM_PREVDIFF:
            if (DataValid)
                SelectDifference(max(SelectedDifference - 1, 0), CM_PREVDIFF);
            return 0;

        case CM_FIRSTDIFF:
            if (DataValid)
                SelectDifference(0, CM_FIRSTDIFF);
            return 0;

        case CM_ALTDOWN:
        {
            if (!DataValid)
                return 0;
            HWND focus = GetFocus();
            if (focus == ComboBox->HWindow || focus == GetWindow(ComboBox->HWindow, GW_CHILD))
            {
                BOOL state = SendMessage(ComboBox->HWindow, CB_GETDROPPEDSTATE, 0, 0) != 0;
                SendMessage(ComboBox->HWindow, CB_SHOWDROPDOWN, !state, 0);
                return 0;
            }
            UINT state = GetMenuState(GetMenu(HWindow), CM_NEXTDIFF, MF_BYCOMMAND);
            if (state & (MF_DISABLED | MF_GRAYED))
            {
                if (DifferencesCount > 0) // Petr: when the view is scrolled away, Alt+Arrow should focus the difference (finding it manually is a pain); with only one difference, it did not work at all, otherwise it only worked by switching to previous/next
                    SelectDifference(SelectedDifference, CM_NEXTDIFF);
                return 0;
            }
        }
            // keep going

        case CM_NEXTDIFF:
            if (DataValid)
                SelectDifference(SelectedDifference + 1, CM_NEXTDIFF); // guard the DifferencesCount test later
            return 0;

        case CM_LASTDIFF:
            if (DataValid)
                SelectDifference(-1, CM_LASTDIFF);
            return 0;

        case CM_COMPARE:
        {
            // feature 102: the dialog takes FC_NAME_SIZE buffers
            CSalMaxPathBuffer path1Buf;
            CSalMaxPathBuffer path2Buf;
            char* path1 = path1Buf.Get();
            char* path2 = path2Buf.Get();
            if (path1 == NULL || path2 == NULL)
            {
                Error(HWindow, IDS_LOWMEM);
                return 0;
            }
            if (DataValid)
            {
                strcpy(path1, Path1);
                strcpy(path2, Path2);
            }
            else
            {
                *path1 = 0;
                *path2 = 0;
            }
            BOOL succes = FALSE;
            CCompareOptions options = DefCompareOptions;
            CCompareFilesDialog dlg(HWindow, path1, path2, succes, &options);
            dlg.Execute();
            if (succes)
                SpawnWorker(path1, path2, FALSE, options);
            return 0;
        }

        case CM_RECOMPARE:
        {
            if (DataValid || FirstCompare)
            {
                if (OptionsChanged)
                {
                    // ask whether the user wants to apply the new options
                    int ret = SG->SalMessageBox(HWindow, LoadStrU8(IDS_OPTIONSCHANGED), LoadStrU8(IDS_PLUGINNAME),
                                                MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2);
                    switch (ret)
                    {
                    case IDYES:
                    {
                        OptionsChanged = FALSE;
                        Options = DefCompareOptions;
                        break;
                    }
                    case IDNO:
                        OptionsChanged = FALSE;
                        break;
                    default:
                        return 0;
                    }
                }

                // start the worker
                SpawnWorker(Path1, Path2, TRUE, Options);
            }
            return 0;
        }

        case CM_ONLYDIFFERENCES:
        {
            if (DataValid)
            {
                if (ViewMode == fvmStandard)
                    ViewMode = fvmOnlyDifferences;
                else
                    ViewMode = fvmStandard;
                ::Configuration.ViewMode = ViewMode;
                CheckMenuItem(GetMenu(HWindow), CM_ONLYDIFFERENCES, MF_BYCOMMAND | (ViewMode == fvmStandard ? MF_UNCHECKED : MF_CHECKED));

                // rebuild the scripts
                SetWait(TRUE);
                BOOL cancel;
                if (!RebuildFileViewScripts(cancel))
                {
                    if (cancel)
                    {
                        SG->SalMessageBox(HWindow, LoadStrU8(IDS_CANCELED), LoadStrU8(IDS_PLUGINNAME), MB_ICONINFORMATION);
                    }
                    SendMessage(ComboBox->HWindow, CB_RESETCONTENT, 0, 0);
                    SalSetWindowTextU8(HWindow, LoadStrU8(IDS_PLUGINNAME));
                }
                SetWait(FALSE);
            }

            return 0;
        }

        case CM_SHOWWHITESPACE:
        {
            ::Configuration.ShowWhiteSpace = ShowWhiteSpace = !ShowWhiteSpace;
            CheckMenuItem(GetMenu(HWindow), CM_SHOWWHITESPACE, MF_BYCOMMAND | (ShowWhiteSpace ? MF_CHECKED : MF_UNCHECKED));

            if (DataValid && FileView[fviLeft]->Is(fvtText))
            {
                ((CTextFileViewWindowBase*)FileView[fviLeft])->SetShowWhiteSpace(ShowWhiteSpace);
                ((CTextFileViewWindowBase*)FileView[fviRight])->SetShowWhiteSpace(ShowWhiteSpace);
            }

            // redraw the screen
            InvalidateRect(LeftFileViewHWnd, NULL, FALSE);
            UpdateWindow(LeftFileViewHWnd);
            InvalidateRect(RightFileViewHWnd, NULL, FALSE);
            UpdateWindow(RightFileViewHWnd);

            return 0;
        }

        case CM_SHOWCARET:
        {
            if (DataValid && FileView[fviLeft]->Is(fvtText))
            {
                ShowCaret = !ShowCaret;
                CheckMenuItem(GetMenu(HWindow), CM_SHOWCARET, MF_BYCOMMAND | (ShowCaret ? MF_CHECKED : MF_UNCHECKED));
                ((CTextFileViewWindowBase*)FileView[fviLeft])->SetCaret(ShowCaret);
                ((CTextFileViewWindowBase*)FileView[fviRight])->SetCaret(ShowCaret);
            }

            return 0;
        }

        case CM_DETAILDIFF:
        {
            /*::Configuration.DetailedDifferences =*/DetailedDifferences = !DetailedDifferences;
            if (DataValid && FileView[fviLeft]->Is(fvtText))
            {
                if (DetailedDifferences)
                {
                    if (Options.DetailedDifferences)
                    {
                        ((CTextFileViewWindowBase*)FileView[fviLeft])->SetDetailedDifferences(TRUE);
                        ((CTextFileViewWindowBase*)FileView[fviRight])->SetDetailedDifferences(TRUE);
                    }
                    else
                    {
                        // let worker calculate it again with detailed differences
                        PostMessage(HWindow, WM_COMMAND, CM_RECOMPARE, 0);
                    }
                }
                else
                {
                    ((CTextFileViewWindowBase*)FileView[fviLeft])->SetDetailedDifferences(FALSE);
                    ((CTextFileViewWindowBase*)FileView[fviRight])->SetDetailedDifferences(FALSE);
                }

                CheckMenuItem(GetMenu(HWindow), CM_DETAILDIFF, MF_BYCOMMAND | (DetailedDifferences ? MF_CHECKED : MF_UNCHECKED));

                // redraw the screen
                InvalidateRect(LeftFileViewHWnd, NULL, FALSE);
                UpdateWindow(LeftFileViewHWnd);
                InvalidateRect(RightFileViewHWnd, NULL, FALSE);
                UpdateWindow(RightFileViewHWnd);
            }

            return 0;
        }

        case CM_OPTIONS:
        {
            DWORD flag;
            CConfigurationDialog dlg(HWindow, &Configuration, Colors, &DefCompareOptions, &flag);
            dlg.Execute();
            if (flag)
                MainWindowQueue.BroadcastMessage(WM_USER_CFGCHNG, flag, 0);
            return 0;
        }

        case CM_AUTOCOPY:
        {
            Configuration.AutoCopy = !Configuration.AutoCopy;
            MainWindowQueue.BroadcastMessage(WM_USER_AUTOCOPY_CHANGED, 0, 0);
            return 0;
        }

        case CM_CBACTIVATE:
        {
            HWND focus = GetFocus();
            if (focus != ComboBox->HWindow && focus != GetWindow(ComboBox->HWindow, GW_CHILD))
            {
                SetFocus(ComboBox->HWindow);
            }
            return 0;
        }

        case CM_SWITCHWINDOW:
        {
            if (DataValid && InputEnabled && GetFocus() == FileView[Active]->HWindow &&
                FileView[Active]->Is(fvtText))
            {
                CFileViewWindow* siblink = FileView[Active]->GetSiblink();
                if (siblink && ShowCaret)
                {
                    int y;
                    int x = ((CTextFileViewWindowBase*)FileView[Active])->GetCaretPos(y);
                    ((CTextFileViewWindowBase*)siblink)->SetCaretPos(x, y);
                }
                SetFocus(siblink->HWindow);
            }
            return 0;
        }

        case CM_CLOSEFILES:
        {
            DataValid = FALSE;
            DifferencesCount = 0;

            FileView[fviLeft]->InvalidateData();
            FileView[fviRight]->InvalidateData();

            LinesToChanges.clear();
            ChangesToLines[0].clear();
            ChangesToLines[1].clear();
            ChangesLengths.clear();
            TextChanges.clear();

            LeftHeader->SetText("");
            RightHeader->SetText("");

            ResetComboBox();

            SalSetWindowTextU8(HWindow, LoadStrU8(IDS_PLUGINNAME));

            UpdateToolbarButtons(UTB_ALL);

            if (SG->SalMessageBox(HWindow, LoadStrU8(IDS_CLOSEDIFF), LoadStrU8(IDS_PLUGINNAME),
                                  MB_YESNOCANCEL | MB_ICONQUESTION) == IDYES)
            {
                PostMessage(HWindow, WM_COMMAND, CM_EXIT, 0);
            }

            return 0;
        }

        case CM_ABOUT:
        {
            PluginInterface.About(HWindow);
        }

        case IDC_DIFFLIST:
        {
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                LRESULT i = SendMessage(ComboBox->HWindow, CB_GETCURSEL, 0, 0);
                OutOfRange = FALSE;
                if (i != CB_ERR && DataValid)
                    SelectDifference(int(i), 0, FALSE);
                return 0;
            }
            break;
        }

        case CM_MAXLEFTVIEW:
        {
            if (SplitProp == 1)
            {
                SplitProp = PrevSplitProp;
            }
            else
            {
                if (SplitProp > 0)
                    PrevSplitProp = SplitProp;
                SplitProp = 1;
            }
            LayoutChilds();
            break;
        }

        case CM_MAXRIGHTVIEW:
        {
            if (SplitProp == 0)
            {
                SplitProp = PrevSplitProp;
            }
            else
            {
                if (SplitProp < 1)
                    PrevSplitProp = SplitProp;
                SplitProp = 0;
            }
            LayoutChilds();
            break;
        }

        case CM_CYCLEVIEW: // left->right->split->left->...
        {
            if (SplitProp == 1)
            {
                SplitProp = 0;
            }
            else if (SplitProp == 0)
            {
                SplitProp = PrevSplitProp;
            }
            else
            {
                PrevSplitProp = SplitProp;
                SplitProp = 1;
            }
            LayoutChilds();
            break;
        }

        case CM_ANTICYCLEVIEW: // right->left->split->right->...
        {
            if (SplitProp == 0)
            {
                SplitProp = 1;
            }
            else if (SplitProp == 1)
            {
                SplitProp = PrevSplitProp;
            }
            else
            {
                PrevSplitProp = SplitProp;
                SplitProp = 0;
            }
            LayoutChilds();
            break;
        }

        case CM_SAMESIZEVIEW:
        {
            SplitProp = 0.5;
            LayoutChilds();
            break;
        }
        }
        break;
    }

    case WM_DROPFILES:
    {
        HDROP drop = (HDROP)wParam;
        if (InputEnabled)
        {
            POINT pt;
            int count, view = -1;
            // feature 102: FC_NAME_SIZE buffers (the dialog takes them, and a dropped name of any
            // length fits; DragQueryFileW into MAX_PATH units cut a longer name)
            CSalMaxPathBuffer path1Buf;
            CSalMaxPathBuffer path2Buf;
            char* path1 = path1Buf.Get();
            char* path2 = path2Buf.Get();
            CCompareOptions options = DefCompareOptions;
            if (path1 == NULL || path2 == NULL)
            {
                Error(HWindow, IDS_LOWMEM);
                goto LDROPERROR;
            }

            if (DragQueryPoint(drop, &pt))
            {
                HWND child = ChildWindowFromPoint(HWindow, pt);
                if (child == LeftHeader->HWindow || child == LeftFileViewHWnd)
                    view = 0;
                if (child == RightHeader->HWindow || child == RightFileViewHWnd)
                    view = 1;
            }

            // how many files were dropped on us
            count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
            if (count < 1)
                goto LDROPERROR;
            if (count >= 1)
            {
                // shell drop paths arrive as UTF-16; store them as the UTF-8 that the
                // Salamander interface expects (interface 104)
                if (!DropNameToU8(drop, 0, path1, FC_NAME_SIZE))
                    path1[0] = 0;
                if (SG->SalGetFileAttributes(path1) & FILE_ATTRIBUTE_DIRECTORY)
                {
                    ErrorU8(HWindow, IDS_NOTVALIDFILE, path1); // feature 102: UTF-8 template + name
                    goto LDROPERROR;
                }
            }
            if (count >= 2)
            {
                if (!DropNameToU8(drop, 1, path2, FC_NAME_SIZE))
                    path2[0] = 0;
                // feature 102: tests the second name (it tested the first one again, so a folder
                // dropped as the second item was taken for a file)
                if (SG->SalGetFileAttributes(path2) & FILE_ATTRIBUTE_DIRECTORY)
                {
                    ErrorU8(HWindow, IDS_NOTVALIDFILE, path2);
                    goto LDROPERROR;
                }
            }
            else
            {
                if (DataValid && view >= 0)
                {
                    if (view == 0)
                        strcpy(path2, Path2);
                    else
                    {
                        strcpy(path2, path1);
                        strcpy(path1, Path1);
                    }
                    // the operation resembles a recompare, so reuse the current settings
                    // unless the user changed the defaults in the configuration in the meantime;
                    // that would be confusing if we compared using stale values
                    if (!OptionsChanged)
                        options = Options;
                }
                else
                    *path2 = 0;
            }

            BOOL succes = FALSE;
            if (count > 2 || *path2 == 0)
            {
                // let the user confirm it
                CCompareFilesDialog dlg(HWindow, path1, path2, succes, &options);
                dlg.Execute();
            }
            else
                succes = TRUE;

            if (succes)
                SpawnWorker(path1, path2, FALSE, options);
        }

    LDROPERROR:

        DragFinish(drop);
        return 0;
    }

    case WM_HELP:
        return TRUE; // F1 opens nothing (feature 548)

    case WM_NOTIFY:
    {

        LPNMHDR pnmh = (LPNMHDR)lParam;
        switch (wParam)
        {
        case IDC_REBAR:
        {
            switch (pnmh->code)
            {
            case RBN_HEIGHTCHANGE:
            {
                RebarHeight = LONG(SendMessage(Rebar->HWindow, RB_GETBARHEIGHT, 0, 0)) + 4 + REBAR_BORDER;
                if (Initialized)
                    LayoutChilds();
                return 0;
            }
            }
            break;
        }

        case CM_COPY:
        case CM_RECOMPARE:
        case CM_FIRSTDIFF:
        case CM_PREVDIFF:
        case CM_NEXTDIFF:
        case CM_LASTDIFF:
        {
            switch (pnmh->code)
            {
            case TTN_GETDISPINFOW:
            {
                LPNMTTDISPINFOW lpnmtdi = (LPNMTTDISPINFOW)lParam;
                int textID = 0;

                switch (wParam)
                {
                case CM_COPY:
                    textID = IDS_COPYCLIP;
                    break;
                case CM_RECOMPARE:
                    textID = IDS_RECOMPARE;
                    break;
                case CM_FIRSTDIFF:
                    textID = IDS_FIRSTDIFF;
                    break;
                case CM_PREVDIFF:
                    textID = IDS_PREVDIFF;
                    break;
                case CM_NEXTDIFF:
                    textID = IDS_NEXTDIFF;
                    break;
                case CM_LASTDIFF:
                    textID = IDS_LASTDIFF;
                    break;
                }
                if (textID != 0) // (the text is copied: a tool tip reads it after this message)
                {
                    static WCHAR tipW[200]; // the tool tips of the main thread's windows are shown one at a time
                    lstrcpynW(tipW, SG->LoadStrW(HLanguage, textID), _countof(tipW));
                    lpnmtdi->lpszText = tipW;
                }

                return 0;
            }
            }
            break;
        }
        }
        break;
    }

    case WM_SYSCHAR:
    {
        // prevent the system from beeping when switching to the combo box
        if ((wParam == 'd' || wParam == 'D') && InputEnabled)
            return 0;
        break;
    }

    case WM_CLOSE:
    {
        PostMessage(HWindow, WM_COMMAND, CM_EXIT, 0);
        return 0;
    }

    case WM_SYSCOLORCHANGE:
    {
        UpdateDefaultColors(Colors, Palette);
        ComboBox->ChangeColors();
        if (DataValid)
        {
            FileView[fviLeft]->ReloadConfiguration(CC_COLORS, TRUE);
            FileView[fviRight]->ReloadConfiguration(CC_COLORS, TRUE);
        }
        SendMessage(Rebar->HWindow, uMsg, wParam, lParam);
        if (UsePalette)
        {
            PostMessage(HWindow, WM_QUERYNEWPALETTE, 0, 0);
        }
        break;
    }

    case WM_SETTINGCHANGE:
    {
        // the scrollbar size may have changed; ensure the combo box recalculates the button size
        RECT r;
        GetWindowRect(ComboBox->HWindow, &r);
        SetWindowPos(ComboBox->HWindow, 0, 0, 0,
                     r.right - r.left - 1, r.bottom - r.top,
                     SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE |
                         SWP_NOREDRAW);
        SetWindowPos(ComboBox->HWindow, 0, 0, 0,
                     r.right - r.left, r.bottom - r.top,
                     SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE);
        // feature 570: Windows gives the title bar and the menu their new height after its messages, with no WM_SIZE: the
        // views reached below the window and hid their scroll bars
        SetTimer(HWindow, TIMER_FRAMECHANGED, 500, NULL);
        // feature 570: the text size of Windows changed while the window is open. EnvFont belongs to all windows, so this one
        // tells by the font of its own combo box whether it still has to follow (any other setting: the shared font is the same)
        CreateEnvFont();
        if ((HFONT)SendMessage(ComboBox->HWindow, WM_GETFONT, 0, 0) == EnvFont)
            break;
        SendMessage(ComboBox->HWindow, WM_SETFONT, (WPARAM)EnvFont, FALSE);
        HeaderHeight = EnvFontHeight + 4;
        // the band of the combo box: its new height and the new width of its label
        LRESULT band = SendMessage(Rebar->HWindow, RB_IDTOINDEX, IDC_DIFFLIST, 0);
        if (band != -1)
        {
            GetWindowRect(ComboBox->HWindow, &r);
            REBARBANDINFOW rbbi;
            memset(&rbbi, 0, sizeof(rbbi));
            rbbi.cbSize = sizeof(rbbi);
            rbbi.fMask = RBBIM_CHILDSIZE | RBBIM_HEADERSIZE;
            rbbi.cxMinChild = LOWORD(GetDialogBaseUnits()) * 4; // as in Init
            rbbi.cyMinChild = r.bottom - r.top;
            rbbi.cxHeader = CRebar::TextWidth(LoadStrU8(IDS_DIFFERENCES));
            SendMessage(Rebar->HWindow, RB_SETBANDINFOW, band, (LPARAM)&rbbi);
        }
        RebarHeight = LONG(SendMessage(Rebar->HWindow, RB_GETBARHEIGHT, 0, 0)) + 4 + REBAR_BORDER;
        LayoutChilds();
        if (ThemeDarkMenuIsApplied(GetMenu(HWindow)))
        {
            ThemeDarkMenuRemeasure(GetMenu(HWindow));
            DrawMenuBar(HWindow);
        }
        RedrawWindow(HWindow, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
        break;
    }

    case WM_QUERYNEWPALETTE:
    {
        if (UsePalette)
        {
            HDC dc = GetDC(HWindow);
            HPALETTE oldPalette = SelectPalette(dc, Palette, FALSE);
            RealizePalette(dc);
            SelectPalette(dc, oldPalette, FALSE);
            ReleaseDC(HWindow, dc);
            InvalidateRect(LeftFileViewHWnd, NULL, FALSE);
            UpdateWindow(LeftFileViewHWnd);
            InvalidateRect(RightFileViewHWnd, NULL, FALSE);
            UpdateWindow(RightFileViewHWnd);
            return TRUE;
        }
        return FALSE;
    }

    case WM_PALETTECHANGED:
    {
        if (UsePalette && (HWND)wParam != HWindow)
        {
            HDC dc = GetDC(HWindow);
            HPALETTE oldPalette = SelectPalette(dc, Palette, FALSE);
            RealizePalette(dc);
            SelectPalette(dc, oldPalette, FALSE);
            ReleaseDC(HWindow, dc);

            InvalidateRect(LeftFileViewHWnd, NULL, FALSE);
            UpdateWindow(LeftFileViewHWnd);
            InvalidateRect(RightFileViewHWnd, NULL, FALSE);
            UpdateWindow(RightFileViewHWnd);
        }
        return 0;
    }

    case WM_SETCURSOR:
    {
        if (Wait)
        {
            SetCursor(HWaitCursor);
            return TRUE;
        }
        else
        {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(HWindow, &pt);

            HWND child = ChildWindowFromPoint(HWindow, pt);
            if (child)
            {
                if (SendMessage(child, WM_USER_SETCURSOR, wParam, lParam))
                    return TRUE;
            }
        }
        break;
    }

    case WM_USER_WORKERNOTIFIES:
    {
        BOOL ret = TRUE;
        // feature 102: the message is UTF-8 (LoadStrU8 texts; the worker's error text names a
        // file of any length): the fixed buffer for the short texts, a heap one for an error
        TCHAR messageBuf[1024];
        TCHAR* message = messageBuf;
        TCHAR* messageAlloc = NULL;
        size_t messageSize = _countof(messageBuf);
        *message = 0;
        UINT type = MB_ICONERROR;
        LPCTSTR encoding[2] = {_T(""), _T("")};
        switch (wParam)
        {
        case WN_ERROR:
        {
            const char* text = (const char*)lParam;
            size_t need = strlen(text) + strlen(LoadStrU8(IDS_CLOSEDIFF)) + 2; // + "\n" + NUL
            if (need > messageSize)
            {
                messageAlloc = (char*)malloc(need);
                if (messageAlloc != NULL)
                {
                    message = messageAlloc;
                    messageSize = need;
                }
            }
            CopyU8Truncated(message, messageSize, text);
            break;
        }

        case WN_WORKER_CANCELED:
        {
            TRACE_I("WN_WORKER_CANCELED");
            switch (CancelWorker)
            {
            case CW_SILENT:
                return 0;
            case CW_EXIT:
                PostMessage(HWindow, WM_COMMAND, CM_EXIT, 0);
                break;
            default:
            {
                if (DataValid)
                {
                    if (!Options.DetailedDifferences)
                    {
                        DetailedDifferences = FALSE;
                        CheckMenuItem(GetMenu(HWindow), CM_DETAILDIFF, MF_BYCOMMAND | (DetailedDifferences ? MF_CHECKED : MF_UNCHECKED));
                    }
                }

                if ((FirstCompare || !Recompare) && CalculatingDetailedDifferences)
                {
                    if (SG->SalMessageBox(HWindow, LoadStrU8(IDS_DETAILCANCEL),
                                          LoadStrU8(IDS_PLUGINNAME), MB_YESNOCANCEL) == IDYES)
                    {
                        // turn off DetailedDifferences
                        DetailedDifferences = FALSE;
                        CheckMenuItem(GetMenu(HWindow), CM_DETAILDIFF, MF_BYCOMMAND | (DetailedDifferences ? MF_CHECKED : MF_UNCHECKED));
                        // and compare again
                        SpawnWorker(Path1, Path2, FALSE, Options);
                        return 0;
                    }
                }

                _tcscpy(message, LoadStrU8(IDS_CANCELED));
                type = MB_ICONEXCLAMATION;
            }
            }
            break;
        }

        case WN_NO_DIFFERENCE:
            // NOTE: previously sent WN_TEXT_FILES_DIFFER did provide encoding...
            _tcscpy(message, LoadStrU8(IDS_NODIFFERRENCE));
            type = MB_ICONINFORMATION;
            break;

        case WN_NO_ALL_DIFFS_IGNORED:
            // NOTE: previously sent WN_TEXT_FILES_DIFFER did provide encoding...
            _tcscpy(message, LoadStrU8(IDS_ALLDIFFSIGNORED));
            type = MB_ICONINFORMATION;
            break;

        case WN_BINARY_FILES_DIFFER:
        {
            CBinaryCompareResults* res = (CBinaryCompareResults*)lParam;

            DataValid = FALSE;

            // file view data must be released first
            if (FileView[fviLeft])
                FileView[fviLeft]->DestroyData();
            if (FileView[fviRight])
                FileView[fviRight]->DestroyData();

            LinesToChanges.clear();
            ChangesToLines[0].clear();
            ChangesToLines[1].clear();
            ChangesLengths.clear();
            TextChanges.clear();
            Changes.clear();

            // ensure the file view control uses the correct type
            if (FileView[fviLeft] && !FileView[fviLeft]->Is(fvtHex))
            {
                FileView[fviLeft]->DetachWindow();
                delete FileView[fviLeft];
                FileView[fviLeft] = NULL;
            }
            if (!FileView[fviLeft])
            {
                FileView[fviLeft] = new CHexFileViewWindow(fviLeft);
                if (!FileView[fviLeft])
                {
                    ret = FALSE; // do not deallocate buffers provided by CDiffResults
                    _tcscpy(message, LoadStrU8(IDS_LOWMEM));
                    break;
                }
                FileView[fviLeft]->AttachToWindowKeepKind(LeftFileViewHWnd);
                // ensure the window gets initialized
                SendMessage(LeftFileViewHWnd, WM_USER_CREATE, 0, 0);
            }

            if (FileView[fviRight] && !FileView[fviRight]->Is(fvtHex))
            {
                FileView[fviRight]->DetachWindow();
                delete FileView[fviRight];
                FileView[fviRight] = NULL;
            }
            if (!FileView[fviRight])
            {
                FileView[fviRight] = new CHexFileViewWindow(fviRight);
                if (!FileView[fviRight])
                {
                    ret = FALSE; // do not deallocate buffers provided by CDiffResults
                    _tcscpy(message, LoadStrU8(IDS_LOWMEM));
                    break;
                }
                FileView[fviRight]->AttachToWindowKeepKind(RightFileViewHWnd);
                // ensure the window gets initialized
                SendMessage(RightFileViewHWnd, WM_USER_CREATE, 0, 0);
            }

            FileView[fviLeft]->SetSiblink(FileView[fviRight]);
            FileView[fviRight]->SetSiblink(FileView[fviLeft]);

            DifferencesCount = 0;

            if (
                ((CHexFileViewWindow*)FileView[fviLeft])->SetData(res->FirstChange, res->Files[0].Name, res->Files[1].Size) &&
                ((CHexFileViewWindow*)FileView[fviRight])->SetData(res->FirstChange, res->Files[1].Name, res->Files[0].Size))
            {
                Options = res->Options;
                strcpy(Path1, res->Files[0].Name);
                strcpy(Path2, res->Files[1].Name);
                LeftHeader->SetText(Path1);
                RightHeader->SetText(Path2);

                ResetComboBox();

                // ensure all windows get repainted
                InvalidateRect(LeftFileViewHWnd, NULL, FALSE);
                UpdateWindow(LeftFileViewHWnd);
                InvalidateRect(RightFileViewHWnd, NULL, FALSE);
                UpdateWindow(RightFileViewHWnd);
                ShowWindow(HWindow, SW_SHOW);
                SetForegroundWindow(HWindow);
                UpdateWindow(HWindow);

                OutOfRange = FALSE;

                DataValid = TRUE;

                if (res->FirstChange != (QWORD)-1) // select 1st difference if there are any
                    SelectDifference(0, CM_FIRSTDIFF);
            }
            else
            {
                LeftHeader->SetText("");
                RightHeader->SetText("");
                FileView[fviLeft]->InvalidateData(); // ensure the windows are repainted
                FileView[fviRight]->InvalidateData();
                ret = FALSE; // we will not search for the difference
            }

            break;
        }

        case WN_SETCHANGES:
        {
            // intentionally copy here instead of calling swap
            Changes = *(CBinaryChanges*)lParam;
            if (Changes.size() < MaxBinChanges)
                DifferencesCount = int(Changes.size());
            else
                DifferencesCount = MaxBinChanges;
            //ResetComboBox();
            return (LRESULT)ComboBox->HWindow;
        }

        case WN_GET_CHANGESCOMBO:
            DifferencesCount++;
            OutOfRange = FALSE;
            if ((DifferencesCount < 3) || (SelectedDifference >= DifferencesCount - 2))
                UpdateToolbarButtons(UTB_DIFFSSELECTION);
            return (LRESULT)ComboBox->HWindow;

        case WN_ADD_CHANGE:
        {
            CBinaryChange* change = (CBinaryChange*)lParam;
            if (SelectedDifference == -1)
                SelectedDifference++;                         // Hack to select the first (and so far the only) difference
            if ((size_t)SelectedDifference >= Changes.size()) // NOTE: SelectedDifference can be -1, but size_t is unsigned
                UpdateToolbarButtons(UTB_DIFFSSELECTION);
            Changes.push_back(*change);
            return 0;
        }

        case WN_SET_PROGRESS:
        {
            // feature 102: a UTF-8 template (ExpandPluralString works on ASCII markers, so a
            // UTF-8 template passes through intact) with the UTF-8 names, exact-size buffer;
            // the code-page template made the names garbled in cs/fr/hu/sk (068 F-P5-09)
            TCHAR fmt[512];
            if (HIWORD(lParam))
            {
                CQuadWord qLPARAM(LOWORD(lParam), 0);
                SG->ExpandPluralString(fmt, sizeof(fmt), LoadStrU8(IDS_MAINWNDHEADERCOMPUTING_PROGRESS_FOUND), 1, &qLPARAM);
            }
            else
            {
                CopyU8Truncated(fmt, sizeof(fmt), LoadStrU8(IDS_MAINWNDHEADERCOMPUTING_PROGRESS));
            }
            char* buf = SprintfAlloc(fmt, SG->SalPathFindFileName(Path1), SG->SalPathFindFileName(Path2),
                                     LOWORD(lParam), HIWORD(lParam));
            if (buf != NULL)
            {
                SetWindowTitleU8(HWindow, buf);
                free(buf);
            }
            return 0;
        }

        case WN_CBINIT_FINISHED:
        {
            if (DataValid)
            {
                QWORD offs = ((CHexFileViewWindow*)FileView[fviLeft])->GetFocusedDifference(NULL);
                if (offs != -1)
                {
                    int i = FindDifference(offs);
                    if (i != -1)
                    {
                        OutOfRange = FALSE;
                        SelectDifference(i);
                    }
                }
            }
            return 0;
        }

        case WN_TEXT_FILES_DIFFER:
        {
            _CrtCheckMemory();
            // Patera 2009.05.23: Set to 0 to avoid GPF if files become equal after recompare
            DifferencesCount = 0;
            ret = TextFilesDiffer((CTextCompareResults<char>*)lParam, message, type, encoding);
            _CrtCheckMemory();
            break;
        }

        case WN_UNICODE_FILES_DIFFER:
        {
            // Patera 2009.05.23: Set to 0 to avoid GPF if files become equal after recompare
            DifferencesCount = 0;
            ret = TextFilesDiffer((CTextCompareResults<wchar_t>*)lParam, message, type, encoding);
            break;
        }

        case WN_CALCULATING_DETAILS:
        {
            CalculatingDetailedDifferences = TRUE;
            return 0;
        }

        case WN_COMPARE_FINISHED:
        {
            FirstCompare = FALSE;
            return 0;
        }
        }

        // feature 118: the window was asked to close while the worker was running (CM_EXIT set
        // CW_EXIT) and the worker ended with a result before it saw the request - "no difference",
        // "all differences ignored", an error: the close goes on and the result's message box is
        // not shown (an installer's unattended close shows nothing; a person asked to close).
        // A cancelled worker has posted CM_EXIT itself (WN_WORKER_CANCELED above).
        if (CancelWorker == CW_EXIT && wParam != WN_WORKER_CANCELED)
        {
            *message = 0;
            PostMessage(HWindow, WM_COMMAND, CM_EXIT, 0);
        }
        // CW_SILENT: the window is being destroyed (WM_DESTROY waits for the worker and dispatches
        // what it sends meanwhile) or a new comparison replaces this one (SpawnWorker) - a result
        // of the worker that is being dropped shows no message box either
        if (CancelWorker == CW_SILENT)
            *message = 0;

        if (*message)
        {
            if (FirstCompare)
            {
                type |= MB_YESNO | MSGBOXEX_ESCAPEENABLED;
                size_t l = strlen(message);
                if (l < messageSize)
                    _snprintf_s(message + l, messageSize - l, _TRUNCATE, "\n%s", LoadStrU8(IDS_CLOSEDIFF));
            }
            // feature 102: the whole text is UTF-8 (the code-page "close?" question appended to
            // a UTF-8 name made an invalid mix shown through the code page)
            if (SG->SalMessageBox(HWindow, message, LoadStrU8(IDS_PLUGINNAME), type) == IDYES)
                PostMessage(HWindow, WM_COMMAND, CM_EXIT, 0);
        }
        free(messageAlloc);
        messageAlloc = NULL;
        message = messageBuf;

        // feature 102: the title from a UTF-8 template, UTF-8 names and UTF-8 encoding labels, exact-size buffer
        char* buf = NULL;
        if (DataValid)
        {
            //        if (DifferencesCount || (WN_NO_DIFFERENCE == wParam))
            //        { // if it is 0, set the caption later once we find all binary differences
            TCHAR fmt[512];
            if (DifferencesCount)
            {
                CQuadWord qDC(DifferencesCount, 0);
                SG->ExpandPluralString(fmt, SizeOf(fmt), LoadStrU8(IDS_MAINWNDHEADER), 1, &qDC);
            }
            else
                CopyU8Truncated(fmt, sizeof(fmt), LoadStrU8((WN_NO_DIFFERENCE == wParam) ? IDS_MAINWNDHEADER_NODIF : IDS_MAINWNDHEADERCOMPUTING2));
            buf = SprintfAlloc(fmt, SG->SalPathFindFileName(Path1), encoding[0], SG->SalPathFindFileName(Path2), encoding[1], DifferencesCount);
            //        }
            //        else
            //        {
            //          _stprintf(buf, LoadStrU8(IDS_MAINWNDHEADERCOMPUTING2),
            //            SG->SalPathFindFileName(Path1), SG->SalPathFindFileName(Path2));
            //        }
        }
        if (buf != NULL)
        {
            SetWindowTitleU8(HWindow, buf);
            free(buf);
        }
        else
            SalSetWindowTextU8(HWindow, LoadStrU8(IDS_PLUGINNAME));

        if ((wParam != WN_TEXT_FILES_DIFFER) && (wParam != WN_UNICODE_FILES_DIFFER) && (wParam != WN_BINARY_FILES_DIFFER))
        {
            FirstCompare = FALSE;
        }

        if (!DataValid)
        {
            EnableScrollBar(LeftFileViewHWnd, SB_BOTH, ESB_DISABLE_BOTH);
            EnableScrollBar(RightFileViewHWnd, SB_BOTH, ESB_DISABLE_BOTH);
        }

        EnableInput(TRUE);

        SetWait(FALSE);

        return ret;
    }

    case WM_USER_CFGCHNG:
    {
        if (wParam & CC_COLORS)
        {
            if (FcDarkMenuSync(HWindow)) // feature 512 (F-03): the menu follows a live theme switch
            {
                DrawMenuBar(HWindow);
                RedrawWindow(HWindow, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
            }
            if (Initialized)
                RefreshThemeChrome(); // feature 427: the theme may have changed
            UpdateDefaultColors(Colors, Palette);
            if (UsePalette)
            {
                HDC dc = GetDC(HWindow);
                HPALETTE oldPalette = SelectPalette(dc, Palette, FALSE);
                RealizePalette(dc);
                SelectPalette(dc, oldPalette, FALSE);
                ReleaseDC(HWindow, dc);
            }
        }

        if (DataValid)
        {
            BOOL recompare = FALSE;

            if ((wParam & CC_DEFOPTIONS) &&
                ((wParam & CC_HAVEHWND) == 0 || (HWND)lParam != HWindow))
            {
                // Avoid several dlgs when multiple windows are opened and def opts are changed several times
                if (bOptionsChangedBeingHandled)
                    return 0;

                bOptionsChangedBeingHandled = TRUE;
                int ret = SG->SalMessageBox(HWindow, LoadStrU8(IDS_OPTIONSCHANGED), LoadStrU8(IDS_PLUGINNAME),
                                            MB_YESNO | MSGBOXEX_ESCAPEENABLED | MB_ICONQUESTION);
                bOptionsChangedBeingHandled = FALSE;
                if (ret == IDYES)
                {
                    recompare = TRUE;
                    Options = DefCompareOptions;
                    PostMessage(HWindow, WM_COMMAND, CM_RECOMPARE, 0);
                }
                else if (ret <= 0)
                {
                    return 0; // AS is being closed, this has been freed!!!!
                }
                else
                {
                    OptionsChanged = TRUE; // so the next recompare asks to load the new options
                }
            }

            if (!recompare)
            {
                if ((wParam & CC_CONTEXT) | (wParam & CC_TABSIZE))
                {
                    // rebuild the scripts
                    if (FileView[fviLeft]->Is(fvtText))
                    {
                        SetWait(TRUE);
                        BOOL cancel;
                        if (!RebuildFileViewScripts(cancel))
                        {
                            if (cancel)
                            {
                                SG->SalMessageBox(HWindow, LoadStrU8(IDS_CANCELED), LoadStrU8(IDS_PLUGINNAME), MB_ICONINFORMATION);
                            }
                            SendMessage(ComboBox->HWindow, CB_RESETCONTENT, 0, 0);
                            SalSetWindowTextU8(HWindow, LoadStrU8(IDS_PLUGINNAME));
                        }
                        SetWait(FALSE);
                    }
                }
            }

            FileView[fviLeft]->ReloadConfiguration(DWORD(wParam), TRUE);
            FileView[fviRight]->ReloadConfiguration(DWORD(wParam), TRUE);
        }
        return 0;
    }

    case WM_USER_SLITPOSCHANGED:
    {
        SplitProp = *(double*)wParam;
        LayoutChilds();
        return 0;
    }

    case WM_USER_GETREBARHEIGHT:
        return RebarHeight;

    case WM_USER_GETHEADERHEIGHT:
        return HeaderHeight;

    case WM_USER_ACTIVATEWINDOW:
    {
        // if the window is disabled, a message box is likely displayed above it;
        // bringing this window to the front would activate it (this happened in an older SS version
        // when the user compared two identical files: this window appeared first,
        // then a message box reporting the match popped up, and finally this message arrived,
        // stealing focus from the message box and activating the window underneath)
        if (IsWindowEnabled(HWindow))
        {
            ShowWindow(HWindow, ShowCmd /*SW_SHOW*/);
            SetForegroundWindow(HWindow);
        }
        UpdateWindow(HWindow);
        return 0;
    }

    case WM_USER_SETTITLEW:
        // feature 100: the title computed by the combo-box worker (worker2.cpp); set here, on the
        // window's own thread, because SplSetWindowTitleW may act on the window only there
        SplSetWindowTitleW(HWindow, (const WCHAR*)lParam);
        return 0;

    case WM_USER_AUTOCOPY_CHANGED:
        CheckMenuItem(GetMenu(HWindow), CM_AUTOCOPY, Configuration.AutoCopy ? (MF_BYCOMMAND | MF_CHECKED) : (MF_BYCOMMAND | MF_UNCHECKED));
        break;

    case WM_DESTROY:
    {
        ThemeDarkMenuRestore(GetMenu(HWindow), true); // feature 512: the dark menu's paint data
        // feature 266: the close began - the worker wait below dispatches the views' posted
        // messages (a hex view's pending file error), which must not show a box any more
        if (FileView[fviLeft])
            FileView[fviLeft]->BeginClose();
        if (FileView[fviRight])
            FileView[fviRight]->BeginClose();

        DragAcceptFiles(HWindow, FALSE);

        // destroy the array before the window; if the array is large the window may close while the thread keeps running
        // (array element destruction runs inside it), which causes the thread to be killed while releasing the plugin early
        // release the plugin before it shuts down on its own
        if (FileView[fviLeft])
            FileView[fviLeft]->DestroyData();
        if (FileView[fviRight])
            FileView[fviRight]->DestroyData();

        // release the large structures now; see the note above
        LinesToChanges.clear();
        ChangesToLines[0].clear();
        ChangesToLines[1].clear();
        ChangesLengths.clear();
        TextChanges.clear();

        SaveRebarLayout();

        // if a worker is still running, terminate it
        CancelWorker = CW_SILENT;
        TRACE_I("Waiting 'til worker finished");
        while (1)
        {
            if (MsgWaitForMultipleObjects(1, &WorkerEvent, FALSE, INFINITE, QS_ALLEVENTS | QS_SENDMESSAGE) == WAIT_OBJECT_0)
                break;
            TRACE_I("HaveMessage");
            MSG msg;
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) // feature 102: wide, as the thread's main loop
            {
                if (!TranslateAcceleratorW(HWindow, HAccels, &msg))
                {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            }
        }
        TRACE_I("Worker has finished");
        PostQuitMessage(0);
        return 0;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

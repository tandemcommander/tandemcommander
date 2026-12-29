// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// viewer.cpp - the codeview viewer window: thread/lock plumbing, the shared
// WebView2 host, menus, find, go-to-line, schemes, encodings, status bar and
// panel navigation.

#include "precomp.h"
#include "webhost.h"
#include "webkeeper.h"
#include "intake.h"
#include "langmap.h"
#include "schemes.h"
#include "webglue.h"
#include "viewer.h"
#include "darkmenu.h"
#include "../../common/salcodetable.h"  // feature 262: the conversion tables
#include "../../common/salviewerfind.h" // feature 432: the viewer find state shared with the program

#include <algorithm>
#include <vector>

CWindowQueue ViewerWindowQueue("CodeView Viewers");
CThreadQueue ThreadQueue("CodeView Viewers");

extern CTcWebKeeper CvKeeper;
extern const wchar_t* CV_KEEPER_CLASS;

static HACCEL ViewerAccels = NULL;

#define CV_STATUS_HEIGHT 20

// ==========================================================================
// Init / release
// ==========================================================================

BOOL InitViewer()
{
    if (!InitializeWinLib(PluginNameEN, DLLInstance))
        return FALSE;
    SetWinLibStrings(LoadStrU8(IDS_INVALID_NUM), LoadStrU8(IDS_PLUGINNAME));
    SetupWinLibTheme(SalamanderGeneral); // feature 036: dark theme for WinLib dialogs

    // Keys the frame owns. Keys pressed while focus is inside the WebView are
    // routed by the host's accelerator callback (webglue.cpp) to the same
    // commands, so both paths agree (contracts/host-page-interface.md S5).
    ACCEL acc[] = {
        {FVIRTKEY | FCONTROL, 'C', CM_EDIT_COPY},
        {FVIRTKEY | FCONTROL, 'A', CM_EDIT_SELALL},
        {FVIRTKEY | FCONTROL, 'F', CM_EDIT_FIND},
        {FVIRTKEY, VK_F3, CM_EDIT_FINDNEXT},
        {FVIRTKEY | FSHIFT, VK_F3, CM_EDIT_FINDPREV},
        {FVIRTKEY, VK_F6, CM_EDIT_FINDNEXT},
        {FVIRTKEY | FSHIFT, VK_F6, CM_EDIT_FINDPREV},
        {FVIRTKEY | FCONTROL, 'G', CM_EDIT_GOTO},
        {FVIRTKEY, VK_ESCAPE, CM_FILE_CLOSE},
        {FVIRTKEY, VK_F2, CM_VIEW_WRAP},
        {FVIRTKEY | FCONTROL, 'W', CM_VIEW_WRAP},
        {FVIRTKEY, VK_F8, CM_ENCODING_NEXT},
        {FVIRTKEY | FSHIFT, VK_F8, CM_ENCODING_PREV},
        {FVIRTKEY | FCONTROL, VK_OEM_PLUS, CM_VIEW_ZOOMIN},
        {FVIRTKEY | FCONTROL, VK_ADD, CM_VIEW_ZOOMIN},
        {FVIRTKEY | FCONTROL, VK_OEM_MINUS, CM_VIEW_ZOOMOUT},
        {FVIRTKEY | FCONTROL, VK_SUBTRACT, CM_VIEW_ZOOMOUT},
        {FVIRTKEY | FCONTROL, '0', CM_VIEW_ZOOMRESET},
        {FVIRTKEY | FCONTROL, VK_NUMPAD0, CM_VIEW_ZOOMRESET},
        {FVIRTKEY, VK_F9, CM_SCHEME_NEXT},
        {FVIRTKEY | FSHIFT, VK_F9, CM_SCHEME_PREV},
        {FVIRTKEY | FCONTROL, VK_NEXT, CM_NEXTFILE},
        {FVIRTKEY | FCONTROL, VK_PRIOR, CM_PREVFILE},
    };
    ViewerAccels = CreateAcceleratorTable(acc, (int)(sizeof(acc) / sizeof(acc[0])));
    return TRUE;
}

void ReleaseViewer()
{
    if (ViewerAccels != NULL)
    {
        DestroyAcceleratorTable(ViewerAccels);
        ViewerAccels = NULL;
    }
    ReleaseWinLib(DLLInstance);
}

// ==========================================================================
// Viewer thread (the demoview/mdview model: one thread per window)
// ==========================================================================

class CViewerThread : public CThread
{
protected:
    char* Name;
    int Left, Top, Width, Height;
    UINT ShowCmd;
    BOOL AlwaysOnTop, ReturnLock;
    HANDLE Continue;
    HANDLE* Lock;
    BOOL* LockOwner;
    BOOL* Success;
    int EnumFilesSourceUID, EnumFilesCurrentIndex;
    CvFindStart FindStart; // feature 432

public:
    CViewerThread(const char* name, int left, int top, int width, int height, UINT showCmd,
                  BOOL alwaysOnTop, BOOL returnLock, HANDLE* lock, BOOL* lockOwner, HANDLE contEvent,
                  BOOL* success, int enumFilesSourceUID, int enumFilesCurrentIndex, const CvFindStart& findStart)
        : CThread("CodeView Viewer"), FindStart(findStart)
    {
        Name = _strdup(name);
        Left = left;
        Top = top;
        Width = width;
        Height = height;
        ShowCmd = showCmd;
        AlwaysOnTop = alwaysOnTop;
        ReturnLock = returnLock;
        Continue = contEvent;
        Lock = lock;
        LockOwner = lockOwner;
        Success = success;
        EnumFilesSourceUID = enumFilesSourceUID;
        EnumFilesCurrentIndex = enumFilesCurrentIndex;
    }
    virtual ~CViewerThread() { free(Name); }
    virtual unsigned Body();
};

unsigned CViewerThread::Body()
{
    CALL_STACK_MESSAGE1("CViewerThread::Body()");
    // feature 424 (GitHub #29): the window and its WebView2 page in one per-monitor coordinate
    // space, whatever display scaling the program or the browser started at
    TcWebEnterPerMonitorDpiThread();
    CViewerWindow* window = new CViewerWindow(EnumFilesSourceUID, EnumFilesCurrentIndex, FindStart);
    if (window != NULL)
    {
        if (ReturnLock)
        {
            *Lock = window->GetLock();
            *LockOwner = TRUE;
        }
        if (!ReturnLock || *Lock != NULL)
        {
            if (g_savePos && g_wndPlacement.length != 0)
            {
                WINDOWPLACEMENT place = g_wndPlacement;
                RECT monitorRect, workRect;
                SalamanderGeneral->MultiMonGetClipRectByRect(&place.rcNormalPosition, &workRect, &monitorRect);
                OffsetRect(&place.rcNormalPosition, workRect.left - monitorRect.left, workRect.top - monitorRect.top);
                SalamanderGeneral->MultiMonEnsureRectVisible(&place.rcNormalPosition, TRUE);
                Left = place.rcNormalPosition.left;
                Top = place.rcNormalPosition.top;
                Width = place.rcNormalPosition.right - place.rcNormalPosition.left;
                Height = place.rcNormalPosition.bottom - place.rcNormalPosition.top;
                ShowCmd = place.showCmd;
            }
            else if (Left != CW_USEDEFAULT && Width > 0 && Height > 0)
            {
                // the core's rectangle is in its system coordinates (feature 424); a stored
                // placement above was written by this thread and is used as it is
                RECT rc = {Left, Top, Left + Width, Top + Height};
                rc = TcWebSystemRectToPerMonitor(rc);
                Left = rc.left;
                Top = rc.top;
                Width = rc.right - rc.left;
                Height = rc.bottom - rc.top;
            }
            if (window->CreateEx(AlwaysOnTop ? WS_EX_TOPMOST : 0, CWINDOW_CLASSNAME2, "Code Viewer",
                                 WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, Left, Top, Width, Height,
                                 NULL, NULL, DLLInstance, window) != NULL)
            {
                SalamanderGeneral->ThemeApplyToTopLevel(window->HWindow); // feature 036: dark title bar
                ShowWindow(window->HWindow, ShowCmd);
                SetForegroundWindow(window->HWindow);
                UpdateWindow(window->HWindow);
                *Success = TRUE;
            }
            else if (ReturnLock && *Lock != NULL)
            {
                HANDLES(CloseHandle(*Lock));
                // ...and forget it here too: the destructor below signals
                // CViewerWindow::Lock unconditionally, which on this path was
                // a SetEvent on a closed (possibly recycled) handle.
                window->Lock = NULL;
            }
        }
    }

    BOOL openFile = *Success && Name != NULL;
    SetEvent(Continue);
    Continue = NULL;
    Lock = NULL;
    LockOwner = NULL;
    Success = NULL;

    if (openFile)
    {
        window->OpenViewedFile(Name, FALSE);
        MSG msg;
        while (GetMessage(&msg, NULL, 0, 0))
        {
            if (!TranslateAccelerator(window->HWindow, ViewerAccels, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }
    }
    if (window != NULL)
        delete window;
    return 0;
}

// ==========================================================================
// CPluginInterfaceForViewer
// ==========================================================================

BOOL WINAPI CPluginInterfaceForViewer::CanViewFile(const char* name)
{
    // Cheap, dialog-free, first-8-KB decision. FALSE hands the file to the
    // next viewer in the user's list -- by default the built-in one, which
    // has hex mode and no size limit (spec FR-027).
    return CvCanView(name);
}

BOOL WINAPI CPluginInterfaceForViewer::ViewFile(const char* name, int left, int top, int width, int height,
                                                UINT showCmd, BOOL alwaysOnTop, BOOL returnLock, HANDLE* lock,
                                                BOOL* lockOwner, CSalamanderPluginViewerData* viewerData,
                                                int enumFilesSourceUID, int enumFilesCurrentIndex)
{
    // Engine-unavailable fallback: ViewFile runs on the main thread, where the
    // internal text viewer may legally be opened (ViewFileInPluginViewer is
    // main-thread-only). Do this before spawning our own viewer thread.
    if (!CTcWebHost::RuntimeAvailable())
    {
        CSalamanderPluginInternalViewerData data;
        ZeroMemory(&data, sizeof(data));
        data.Size = sizeof(data);
        data.FileName = name;
        data.Mode = 0;
        data.Caption = NULL;
        data.WholeCaption = FALSE;
        int err = 0;
        // Report what actually happened: returning TRUE unconditionally told
        // the core the file had been viewed, so a failure to open the built-in
        // viewer left the user pressing F3 with no window and no diagnostic.
        BOOL opened = SalamanderGeneral->ViewFileInPluginViewer(NULL, &data, FALSE, NULL, NULL, err);
        if (!opened)
            TRACE_E("codeview: fallback to the built-in viewer failed, error " << err);
        if (returnLock)
        {
            // No lock: the built-in viewer opened synchronously above and has
            // taken its own copy, so the (possibly temporary) file may go.
            *lock = NULL;
            *lockOwner = FALSE;
        }
        return opened;
    }

    TRACE_I("codeview: ViewFile (t=" << GetTickCount64() << " ms)");

    // The FIRST actual view of a session is the only trigger for engine work:
    // it arms this plugin's session keeper so every later view attaches to a
    // warm browser tree (065 FR-001 parity -- nothing happens before this).
    if (g_keepReady)
    {
        TcWebKeeperConfig kc;
        kc.ClassName = CV_KEEPER_CLASS;
        kc.Instance = DLLInstance;
        kc.TraceName = "codeview keeper";
        CvKeeper.Arm(kc);
    }

    // feature 432: the new window starts with the program's viewer find state - the Find window's
    // Containing text when it opened this view (it is copied before), else the term searched last
    // in any viewer; a Hex or Regular expression state or a refused read leaves it empty
    CvFindStart findStart;
    {
        WCHAR text[SALVIEWERFIND_TEXTSIZE];
        DWORD flags = 0;
        BOOL ok = SalamanderGeneral->GetViewerFindStateW(text, _countof(text), &flags);
        if (SalViewerFindTakeForView(ok, text, flags))
        {
            findStart.Text = text;
            findStart.Case = (flags & SALVIEWERFIND_CASESENSITIVE) != 0;
            findStart.WholeWord = (flags & SALVIEWERFIND_WHOLEWORDS) != 0;
        }
    }

    HANDLE contEvent = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    if (contEvent == NULL)
        return FALSE;
    BOOL success = FALSE;
    CViewerThread* t = new CViewerThread(name, left, top, width, height, showCmd, alwaysOnTop, returnLock,
                                         lock, lockOwner, contEvent, &success, enumFilesSourceUID,
                                         enumFilesCurrentIndex, findStart);
    if (t != NULL)
    {
        if (t->Create(ThreadQueue) != NULL)
            WaitForSingleObject(contEvent, INFINITE);
        else
            delete t;
    }
    HANDLES(CloseHandle(contEvent));
    return success;
}

// ==========================================================================
// Find / Go-to-line dialogs
// ==========================================================================

struct CvFindDlgData
{
    std::wstring* Text; // feature 432: the whole term, of any length
    BOOL* Case;
    BOOL* WholeWord;
};

static INT_PTR CALLBACK FindDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // feature 552: the theme was switched while the dialog is open (posted by the core, themes.cpp)
    static const UINT themeSwitched = RegisterWindowMessageW(L"TandemCommanderThemeSwitched");
    if (msg == themeSwitched)
    {
        SalamanderGeneral->ThemeApplyToDialog(hDlg);
        return TRUE;
    }
    // feature 049: raw dialog proc - the two-touchpoint theme pattern
    if (msg >= WM_CTLCOLORMSGBOX && msg <= WM_CTLCOLORSTATIC)
    {
        INT_PTR brush;
        if (SalamanderGeneral->ThemeHandleCtlColor(msg, wParam, lParam, &brush))
            return brush;
    }
    CvFindDlgData* d = (CvFindDlgData*)GetWindowLongPtr(hDlg, DWLP_USER);
    switch (msg)
    {
    case WM_INITDIALOG:
        SetWindowLongPtr(hDlg, DWLP_USER, lParam);
        d = (CvFindDlgData*)lParam;
        {
            HWND edit = GetDlgItem(hDlg, IDC_FIND_TEXT);
            SendMessageW(edit, EM_SETLIMITTEXT, 0, 0); // feature 432: no limit - a pasted term is never cut
            SetWindowTextW(edit, d->Text->c_str());
            CheckDlgButton(hDlg, IDC_FIND_CASE, *d->Case ? BST_CHECKED : BST_UNCHECKED);
            CheckDlgButton(hDlg, IDC_FIND_WHOLEWORD, *d->WholeWord ? BST_CHECKED : BST_UNCHECKED);
            SalamanderGeneral->ThemeApplyToDialog(hDlg);
            // feature 432 (GitHub #27): the pre-filled term selected whole, so typing or pasting replaces
            // it - set here rather than left to the dialog manager's first focus, and once more when the
            // dialog's loop runs (Ctrl+F comes through the WebView2 page, which may hold the focus then)
            SetFocus(edit);
            SendMessageW(edit, EM_SETSEL, 0, -1);
            PostMessageW(edit, EM_SETSEL, 0, -1);
            return FALSE; // the focus is set
        }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK && d != NULL)
        {
            // feature 432: the whole text (GetDlgItemTextW into 256 units cut a longer term)
            HWND edit = GetDlgItem(hDlg, IDC_FIND_TEXT);
            int len = GetWindowTextLengthW(edit);
            std::vector<wchar_t> buf((size_t)len + 1, 0);
            int got = GetWindowTextW(edit, buf.data(), len + 1);
            d->Text->assign(buf.data(), got > 0 ? (size_t)got : 0);
            *d->Case = IsDlgButtonChecked(hDlg, IDC_FIND_CASE) == BST_CHECKED;
            *d->WholeWord = IsDlgButtonChecked(hDlg, IDC_FIND_WHOLEWORD) == BST_CHECKED;
            EndDialog(hDlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static INT_PTR CALLBACK GotoDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // feature 552: the theme was switched while the dialog is open (posted by the core, themes.cpp)
    static const UINT themeSwitched = RegisterWindowMessageW(L"TandemCommanderThemeSwitched");
    if (msg == themeSwitched)
    {
        SalamanderGeneral->ThemeApplyToDialog(hDlg);
        return TRUE;
    }
    if (msg >= WM_CTLCOLORMSGBOX && msg <= WM_CTLCOLORSTATIC)
    {
        INT_PTR brush;
        if (SalamanderGeneral->ThemeHandleCtlColor(msg, wParam, lParam, &brush))
            return brush;
    }
    wchar_t* out = (wchar_t*)GetWindowLongPtr(hDlg, DWLP_USER);
    switch (msg)
    {
    case WM_INITDIALOG:
        SetWindowLongPtr(hDlg, DWLP_USER, lParam);
        SalamanderGeneral->ThemeApplyToDialog(hDlg);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK && out != NULL)
        {
            GetDlgItemTextW(hDlg, IDC_GOTO_TEXT, out, 32);
            EndDialog(hDlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

// ==========================================================================
// CViewerWindow
// ==========================================================================

CViewerWindow::CViewerWindow(int enumFilesSourceUID, int enumFilesCurrentIndex, const CvFindStart& findStart)
    : CWindow(ooStatic)
{
    Lock = NULL;
    Name = NULL;
    Web = NULL;
    HStatus = NULL;
    HStatusFont = NULL;
    StatusHeight = CV_STATUS_HEIGHT;
    BgBrush = NULL;
    HSchemeMenu = NULL;
    HEncodingMenu = NULL;
    ForcedEncoding = -1;
    TablesLoaded = FALSE;
    ForcedTable = -1;
    TableUsed = -1;
    DocVersion = 0;
    Zoom = g_zoom;
    FindText = findStart.Text; // feature 432: the shared viewer find state, read in ViewFile
    FindCase = findStart.Case;
    FindWholeWord = findStart.WholeWord;
    FindCurrent = 0;
    FindTotal = 0;
    CaretLine = 1;
    CaretCol = 1;
    PageReady = FALSE;
    DarkMenus = SalamanderGeneral->IsDarkThemeActive();
    EnumFilesSourceUID = enumFilesSourceUID;
    EnumFilesCurrentIndex = enumFilesCurrentIndex;
}

CViewerWindow::~CViewerWindow()
{
    if (Web != NULL) // after the message loop drained -- see WM_DESTROY
    {
        Web->Destroy(); // idempotent; covers the never-shown-window path
        delete Web;
        Web = NULL;
    }
    if (Lock != NULL)
    {
        SetEvent(Lock);
        Lock = NULL;
    }
    if (Name != NULL)
    {
        free(Name);
        Name = NULL;
    }
    if (BgBrush != NULL)
    {
        DeleteObject(BgBrush);
        BgBrush = NULL;
    }
    if (HStatusFont != NULL)
    {
        DeleteObject(HStatusFont);
        HStatusFont = NULL;
    }
}

HANDLE CViewerWindow::GetLock()
{
    if (Lock == NULL)
        Lock = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    return Lock;
}

void CViewerWindow::OpenViewedFile(const char* name, BOOL setLock)
{
    if (Name != NULL)
        free(Name);
    Name = _strdup(name);
    ForcedEncoding = -1;
    ForcedTable = -1;
    FindCurrent = FindTotal = 0;
    CaretLine = CaretCol = 1;

    // feature 262: a single-byte file is read with the remembered conversion
    // table (none remembered = the system code page, as before)
    LoadCodeTables();
    int table = SalCodeTableToUse(ForcedEncoding, ForcedTable, RememberedTable());
    BOOL loaded = CvLoadFile(Name, ForcedEncoding, TableAt(table), -1, Intake);
    TableUsed = Intake.TableApplied ? table : -1;
    if (!loaded)
    {
        // Between CanViewFile and here the file changed, vanished, or turned
        // out binary: say so in the window instead of rendering garbage, and
        // offer the built-in viewer (spec FR-029). The I/O flag is what makes
        // the two messages distinguishable -- the band alone is cvBandDeclined
        // in both cases, so an unreadable file used to be reported as binary.
        ShowBlockedNotice(LoadStrU8(Intake.IoError ? IDS_LOAD_ERROR : IDS_BINARY_NOTICE), Name);
        UpdateTitle();
        UpdateStatus();
        if (setLock && Lock != NULL)
        {
            SetEvent(Lock);
            Lock = NULL;
        }
        return;
    }

    DocVersion++;
    if (Web != NULL && Web->IsReady() && PageReady)
        SendInit(TRUE); // same window, next file: swap content, no navigation
    else if (Web != NULL && Web->IsReady())
        Web->Navigate(DocVersion, CvSchemeFragment(CvEffectiveScheme()));

    UpdateTitle();
    UpdateStatus();
    RefreshChecks();

    // The file has been read into memory; a temporary copy may go now.
    if (setLock && Lock != NULL)
    {
        SetEvent(Lock);
        Lock = NULL;
    }
}

// spec FR-029: a declined file is not a dead end -- the notice offers the
// built-in viewer, which has hex mode and no size limit. Answering it runs on
// the MAIN thread (CvRequestBuiltinViewer), because the viewer API that opens
// it may not be called from this one.
void CViewerWindow::ShowBlockedNotice(const char* text, const char* nameUtf8)
{
    if (nameUtf8 == NULL || *nameUtf8 == 0)
    {
        SalamanderGeneral->SalMessageBox(HWindow, text, LoadStrU8(IDS_PLUGINNAME),
                                         MB_OK | MB_ICONINFORMATION);
        return;
    }
    std::string msg = text;
    msg += "\n\n";
    msg += LoadStrU8(IDS_OPEN_BUILTIN_ASK);
    if (SalamanderGeneral->SalMessageBox(HWindow, msg.c_str(), LoadStrU8(IDS_PLUGINNAME),
                                         MB_YESNO | MB_ICONQUESTION) == IDYES)
        CvRequestBuiltinViewer(nameUtf8);
}

void CViewerWindow::ApplyScheme(BOOL rebuildBrush)
{
    const CvScheme* s = CvEffectiveScheme();
    if (rebuildBrush)
    {
        if (BgBrush != NULL)
            DeleteObject(BgBrush);
        BgBrush = CreateSolidBrush(s->Bg);
        InvalidateRect(HWindow, NULL, TRUE);
    }
    if (Web != NULL)
        Web->SetBackgroundColor(s->Bg);
}

void CViewerWindow::SendInit(BOOL swap)
{
    if (Web == NULL || !Web->IsReady())
        return;
    Web->PostWebMessageJson(CvMsgInit(Intake, CvEffectiveScheme(), swap));
}

void CViewerWindow::BuildMenu()
{
    HMENU menu = CreateMenu();
    HMENU file = CreatePopupMenu();
    // A file opened from an archive or a plugin file system has no enumeration
    // source (spl_view.h: "-1 = zdroj neznamy"), so panel navigation can never
    // work there -- the items say so instead of doing nothing when clicked.
    UINT navFlags = MF_STRING | (EnumFilesSourceUID == -1 ? MF_GRAYED : 0);
    SalAppendMenuU8(file, navFlags, CM_NEXTFILE, LoadStrU8(IDS_MENU_FILE_NEXTFILE));
    SalAppendMenuU8(file, navFlags, CM_PREVFILE, LoadStrU8(IDS_MENU_FILE_PREVFILE));
    SalAppendMenuU8(file, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(file, MF_STRING, CM_FILE_CLOSE, LoadStrU8(IDS_MENU_FILE_CLOSE));
    SalAppendMenuU8(menu, MF_POPUP | MF_STRING, (UINT_PTR)file, LoadStrU8(IDS_MENU_FILE));

    HMENU edit = CreatePopupMenu();
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_COPY, LoadStrU8(IDS_MENU_EDIT_COPY));
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_SELALL, LoadStrU8(IDS_MENU_EDIT_SELALL));
    SalAppendMenuU8(edit, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_FIND, LoadStrU8(IDS_MENU_EDIT_FIND));
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_FINDNEXT, LoadStrU8(IDS_MENU_EDIT_FINDNEXT));
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_FINDPREV, LoadStrU8(IDS_MENU_EDIT_FINDPREV));
    SalAppendMenuU8(edit, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_GOTO, LoadStrU8(IDS_MENU_EDIT_GOTO));
    SalAppendMenuU8(menu, MF_POPUP | MF_STRING, (UINT_PTR)edit, LoadStrU8(IDS_MENU_EDIT));

    HMENU view = CreatePopupMenu();
    HSchemeMenu = CreatePopupMenu();
    for (int i = 0; i < CvSchemeCount; i++)
        SalAppendMenuU8(HSchemeMenu, MF_STRING, CM_SCHEME_FIRST + i, LoadStrU8(IDS_SCHEME_FIRST + i));
    SalAppendMenuU8(HSchemeMenu, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(HSchemeMenu, MF_STRING, CM_VIEW_FOLLOWAPP, LoadStrU8(IDS_MENU_VIEW_FOLLOWAPP));
    SalAppendMenuU8(view, MF_POPUP | MF_STRING, (UINT_PTR)HSchemeMenu, LoadStrU8(IDS_MENU_VIEW_SCHEME));

    // No language picker (removed 2026-08-27, spec FR-007 amendment): the
    // identified language is DISPLAYED (title + status bar) instead of being
    // overridable -- the letter-bucket menu was unusable and identification
    // covers the real cases.

    HEncodingMenu = CreatePopupMenu();
    const char* encNames[] = {"UTF-8", "UTF-8 with BOM", "UTF-16 LE", "UTF-16 BE", LoadStrU8(IDS_ENC_SYSTEM)};
    for (int i = 0; i < SAL_CODETABLE_FIXED; i++)
        SalAppendMenuU8(HEncodingMenu, MF_STRING, CM_ENCODING_FIRST + i, encNames[i]);
    // feature 262: then the built-in viewer's conversion tables, in its order and
    // grouping; a separator is added only between two tables (none leading,
    // doubled or trailing). The names are UTF-8 (feature 527), so the menu gets
    // them as UTF-16.
    LoadCodeTables();
    BOOL separator = TRUE; // ours, before the first table
    int table = 0;
    for (size_t i = 0; i < TableMenuNames.size(); i++)
    {
        if (TableMenuNames[i] == NULL)
        {
            separator = TRUE;
            continue;
        }
        if (separator)
            SalAppendMenuU8(HEncodingMenu, MF_SEPARATOR, 0, NULL);
        separator = FALSE;
        wchar_t* nameW = SplU8ToWAlloc(TableMenuNames[i]); // UTF-8 (feature 527)
        AppendMenuW(HEncodingMenu, MF_STRING, CM_ENCODING_FIRST + SAL_CODETABLE_FIXED + table, nameW != NULL ? nameW : L"");
        free(nameW);
        table++;
    }
    SalAppendMenuU8(view, MF_POPUP | MF_STRING, (UINT_PTR)HEncodingMenu, LoadStrU8(IDS_MENU_VIEW_ENCODING));

    SalAppendMenuU8(view, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_WRAP, LoadStrU8(IDS_MENU_VIEW_WRAP));
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_LINENUMS, LoadStrU8(IDS_MENU_VIEW_LINENUMS));
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_WHITESPACE, LoadStrU8(IDS_MENU_VIEW_WHITESPACE));
    SalAppendMenuU8(view, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_ZOOMIN, LoadStrU8(IDS_MENU_VIEW_ZOOMIN));
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_ZOOMOUT, LoadStrU8(IDS_MENU_VIEW_ZOOMOUT));
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_ZOOMRESET, LoadStrU8(IDS_MENU_VIEW_ZOOMRESET));
    SalAppendMenuU8(menu, MF_POPUP | MF_STRING, (UINT_PTR)view, LoadStrU8(IDS_MENU_VIEW));

    HMENU help = CreatePopupMenu();
    SalAppendMenuU8(help, MF_STRING, CM_HELP_ABOUT, LoadStrU8(IDS_MENU_HELP_ABOUT));
    SalAppendMenuU8(menu, MF_POPUP | MF_STRING, (UINT_PTR)help, LoadStrU8(IDS_MENU_HELP));

    SetMenu(HWindow, menu);
    if (DarkMenus)
        DarkMenuApply(menu); // feature 037: owner-drawn dark menu bar
    RefreshChecks();
}

void CViewerWindow::RefreshChecks()
{
    if (HSchemeMenu != NULL)
    {
        const CvScheme* eff = CvEffectiveScheme();
        for (int i = 0; i < CvSchemeCount; i++)
            CheckMenuItem(HSchemeMenu, CM_SCHEME_FIRST + i,
                          MF_BYCOMMAND | (&CvSchemes[i] == eff ? MF_CHECKED : MF_UNCHECKED));
        CheckMenuItem(HSchemeMenu, CM_VIEW_FOLLOWAPP,
                      MF_BYCOMMAND | (g_followApp ? MF_CHECKED : MF_UNCHECKED));
    }
    HMENU menu = GetMenu(HWindow);
    if (menu != NULL)
    {
        CheckMenuItem(menu, CM_VIEW_WRAP, MF_BYCOMMAND | (g_wrap ? MF_CHECKED : MF_UNCHECKED));
        CheckMenuItem(menu, CM_VIEW_LINENUMS, MF_BYCOMMAND | (g_lineNumbers ? MF_CHECKED : MF_UNCHECKED));
        CheckMenuItem(menu, CM_VIEW_WHITESPACE, MF_BYCOMMAND | (g_whitespace ? MF_CHECKED : MF_UNCHECKED));
    }
    if (HEncodingMenu != NULL)
    {
        // one check: the table that decoded the shown text, else its encoding (feature 262)
        int cur = SalCodeTableListPos((int)Intake.Encoding, TableUsed);
        for (int i = 0; i < SAL_CODETABLE_FIXED + TableCount(); i++)
            CheckMenuItem(HEncodingMenu, CM_ENCODING_FIRST + i,
                          MF_BYCOMMAND | (cur == i ? MF_CHECKED : MF_UNCHECKED));
    }
}

// feature 262: the conversion tables of the active convert\<dir>\convert.cfg -
// exactly the built-in viewer's Convert list. Read once per window (any thread
// may call the service; the pointers stay valid for the program's life).
void CViewerWindow::LoadCodeTables()
{
    if (TablesLoaded)
        return;
    TablesLoaded = TRUE;
    int index = 0;
    const char* name = NULL;
    const char* table = NULL;
    while (SalamanderGeneral->EnumConversionTablesU8(HWindow, &index, &name, &table))
    {
        if (name == NULL || table == NULL) // a separator
        {
            TableMenuNames.push_back(NULL);
            continue;
        }
        TableMenuNames.push_back(name);
        TableNames.push_back(name);
        TableBytes.push_back(table);
    }
}

const char* CViewerWindow::TableAt(int table) const
{
    return table >= 0 && table < TableCount() ? TableBytes[table] : NULL;
}

// The remembered table's index in this window's list, or -1 (none remembered,
// or a name the active conversion directory does not have - the system code page).
int CViewerWindow::RememberedTable() const
{
    char name[CV_DEFAULTCONVERT_SIZE];
    CvGetDefaultConvert(name, sizeof(name));
    // feature 527: the name the program gives the table (a remembered one may be spelled differently)
    if (name[0] == 0 || !SalamanderGeneral->GetConversionTableU8(HWindow, NULL, name, name, sizeof(name)))
        return -1;
    return TableNames.empty() ? -1 : SalCodeTableFindName(TableNames.data(), TableCount(), name);
}

// Real status font + a height derived from it (the previous fixed 20 px with the
// stock raster font clipped on high-DPI monitors), for the window's CURRENT DPI:
// the window is per-monitor aware (feature 424), so after WM_DPICHANGED it is
// called again. The old font is released only after the control took the new one.
void CViewerWindow::CreateStatusFont()
{
    if (HStatus == NULL)
        return;
    UINT dpi = GetDpiForWindow(HWindow);
    NONCLIENTMETRICSW ncm;
    HFONT font = NULL;
    if (dpi != 0 && SalUiGetNonClientMetricsW(&ncm, (int)dpi)) // feature 570: at most 150 % of the text size
        font = CreateFontIndirectW(&ncm.lfStatusFont);
    if (font == NULL)
        return; // keep what the window has
    SendMessage(HStatus, WM_SETFONT, (WPARAM)font, TRUE);
    if (HStatusFont != NULL)
        DeleteObject(HStatusFont);
    HStatusFont = font;
    HDC dc = GetDC(HWindow);
    if (dc != NULL)
    {
        HFONT old = (HFONT)SelectObject(dc, HStatusFont);
        TEXTMETRICW tm;
        if (GetTextMetricsW(dc, &tm))
            StatusHeight = tm.tmHeight + 6;
        SelectObject(dc, old);
        ReleaseDC(HWindow, dc);
    }
}

void CViewerWindow::LayoutChildren()
{
    RECT rc;
    GetClientRect(HWindow, &rc);
    int statusH = (HStatus != NULL) ? StatusHeight : 0;
    if (HStatus != NULL)
        SetWindowPos(HStatus, NULL, 0, rc.bottom - statusH, rc.right, statusH, SWP_NOZORDER);
    if (Web != NULL)
        Web->Resize(rc.right, rc.bottom - statusH);
}

// Display names in CvLanguages are ASCII by construction (langmap.h), so a
// plain widening is exact.
static std::wstring CvAsciiToW(const char* s)
{
    std::wstring w;
    if (s != NULL)
        while (*s != 0)
            w += (wchar_t)(unsigned char)*s++;
    return w;
}

void CViewerWindow::UpdateTitle()
{
    // Wide from end to end. The name is UTF-8 (may be outside the code page);
    // the localized part must come from LoadStrW -- LoadStr returns ANSI, and
    // routing it through the strict UTF-8 decoder made SetWindowTextW never
    // run in a non-English UI (fix-log defect 6).
    std::wstring title;
    if (Name != NULL)
    {
        wchar_t* w = SplU8ToWAlloc(Name);
        if (w != NULL)
        {
            title = w;
            free(w);
        }
    }
    // The identified language is shown here (and in the status bar) instead of
    // offering a View > Language override menu (fix-log defect 8).
    if (Intake.Language >= 0 && Intake.Language < CvLanguageCount)
        title += L" [" + CvAsciiToW(CvLanguages[Intake.Language].Display) + L"]";
    if (!title.empty())
        title += L" - ";
    title += SalamanderGeneral->LoadStrW(HLanguage, IDS_WINDOW_TITLE);
    if (Zoom != 100)
    {
        wchar_t z[16];
        _snwprintf_s(z, _TRUNCATE, L" (%d%%)", Zoom);
        title += z;
    }
    // feature 100: the window is a code-page window (winliblt's class) - SetWindowTextW
    // stored the title through the code page and a CJK or Cyrillic name became '?'
    SplSetWindowTitleW(HWindow, title.c_str());
}

void CViewerWindow::UpdateStatus()
{
    if (HStatus == NULL)
        return;
    // Wide throughout -- see UpdateTitle for why LoadStr must not be used here.
    static const wchar_t* encNames[] = {L"UTF-8", L"UTF-8 BOM", L"UTF-16 LE", L"UTF-16 BE", L"ANSI"};
    const wchar_t* eol = SalamanderGeneral->LoadStrW(
        HLanguage, Intake.Eol == cvEolCRLF    ? IDS_STATUS_EOL_CRLF
                   : Intake.Eol == cvEolLF    ? IDS_STATUS_EOL_LF
                   : Intake.Eol == cvEolCR    ? IDS_STATUS_EOL_CR
                   : Intake.Eol == cvEolMixed ? IDS_STATUS_EOL_MIXED
                                              : IDS_STATUS_EOL_NONE);
    wchar_t lines[64];
    _snwprintf_s(lines, _TRUNCATE, SalamanderGeneral->LoadStrW(HLanguage, IDS_STATUS_LINES), Intake.LineCount);
    wchar_t lncol[64];
    _snwprintf_s(lncol, _TRUNCATE, SalamanderGeneral->LoadStrW(HLanguage, IDS_STATUS_LNCOL), CaretLine, CaretCol);
    std::wstring lang = Intake.Language >= 0 && Intake.Language < CvLanguageCount
                            ? CvAsciiToW(CvLanguages[Intake.Language].Display)
                            : std::wstring(SalamanderGeneral->LoadStrW(HLanguage, IDS_LANG_PLAIN));

    // feature 262: a conversion table is named instead of "ANSI" (its name is UTF-8, feature 527)
    std::wstring enc = encNames[Intake.Encoding <= cvEncAnsi ? Intake.Encoding : 0];
    if (TableUsed >= 0 && TableUsed < TableCount())
    {
        std::string disp = SalCodeTableDisplayName(TableNames[TableUsed]);
        wchar_t* dispW = SplU8ToWAlloc(disp.c_str());
        if (dispW != NULL && *dispW != 0)
            enc = dispW;
        free(dispW);
    }
    wchar_t text[512];
    _snwprintf_s(text, _TRUNCATE, L" %s | %s | %s | %s | %s | %d%%",
                 lines, lncol, enc.c_str(), eol,
                 lang.c_str(), Zoom);
    SetWindowTextW(HStatus, text);
}

void CViewerWindow::SelectScheme(int idx)
{
    if (idx < 0 || idx >= CvSchemeCount)
        return;
    g_followApp = 0;
    lstrcpynA(g_scheme, CvSchemes[idx].Id, 32);
    if (CvSchemes[idx].Dark)
        lstrcpynA(g_schemeDark, CvSchemes[idx].Id, 32);
    else
        lstrcpynA(g_schemeLight, CvSchemes[idx].Id, 32);
    // One scheme for the whole plugin: every open window follows (the setting
    // is a single persisted value, so leaving other windows behind made their
    // menu check marks lie about it).
    ViewerWindowQueue.BroadcastMessage(WM_USER_VIEWERCFGCHNG, 0, 0);
}

void CViewerWindow::CycleScheme(int dir)
{
    const CvScheme* eff = CvEffectiveScheme();
    int cur = 0;
    for (int i = 0; i < CvSchemeCount; i++)
        if (&CvSchemes[i] == eff)
            cur = i;
    SelectScheme((cur + dir + CvSchemeCount) % CvSchemeCount);
}

void CViewerWindow::SelectEncoding(int encoding, int table, BOOL remember)
{
    if (Name == NULL || encoding < 0 || encoding > cvEncAnsi || table >= TableCount())
        return;
    if (encoding != cvEncAnsi)
        table = -1; // a table belongs to the single-byte reading only
    int use = SalCodeTableToUse(encoding, table, -1);
    // CvLoadFile resets its output before doing anything, so a failed re-read
    // would leave the window with an EMPTY intake over content it is still
    // showing (blank status bar, find over nothing). Work on a copy and keep
    // the live one - and the forced encoding, table and remembered table -
    // until the new read has succeeded.
    CvIntake next;
    if (!CvLoadFile(Name, encoding, TableAt(use), -1, next))
        return;
    ForcedEncoding = encoding;
    ForcedTable = table;
    TableUsed = next.TableApplied ? use : -1;
    // feature 262: a single-byte choice from the menu is remembered for later
    // files (as the built-in viewer's default conversion); the UTF-8 / UTF-16
    // choices leave it, and so does F8 / Shift+F8 - stepping through the list to
    // look must not change how every later file opens (the built-in viewer never
    // stores a default from cycling either). Other open windows keep what they show.
    if (remember && encoding == cvEncAnsi)
        CvSetDefaultConvert(table >= 0 ? TableNames[table] : "");
    Intake = std::move(next); // the decoded text can be megabytes
    DocVersion++;
    if (Web != NULL && Web->IsReady())
        SendInit(TRUE);
    UpdateStatus();
    RefreshChecks();
    if (Intake.InvalidBytes > 0)
    {
        char msg[600];
        _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_ENCODING_INVALID), Intake.InvalidBytes);
        SalamanderGeneral->SalMessageBox(HWindow, msg, LoadStrU8(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
    }
}

void CViewerWindow::CycleEncoding(int dir)
{
    // the five encodings, then every conversion table (feature 262)
    int cur = SalCodeTableListPos((int)Intake.Encoding, TableUsed);
    int pos = SalCodeTableCycle(cur, dir, SAL_CODETABLE_FIXED + TableCount());
    int encoding, table;
    if (SalCodeTableFromPos(pos, TableCount(), &encoding, &table))
        SelectEncoding(encoding, table, FALSE);
}

void CViewerWindow::DoFind(BOOL prompt, int dir)
{
    if (prompt)
    {
        CvFindDlgData d = {&FindText, &FindCase, &FindWholeWord};
        CSalUiTemplate dlg(HLanguage, IDD_FIND, HWindow); // feature 570: the text size of Windows
        if (DialogBoxIndirectParamW(HLanguage, dlg.Get(), HWindow, FindDlgProc, (LPARAM)&d) != IDOK)
            return;
        dir = 0; // a new term always searches from the top of the view
    }
    if (FindText.empty())
        return;
    if (Web != NULL && Web->IsReady())
    {
        Web->PostWebMessageJson(CvMsgFind(FindText.c_str(), FindCase, FindWholeWord, dir));
        // feature 432: the term searched becomes the program's viewer find state (the next window
        // of either viewer starts with it, the configuration saves it); a term the state cannot
        // hold (more than 200 UTF-8 bytes) is refused there and the state keeps the previous one
        SalamanderGeneral->SetViewerFindStateW(FindText.c_str(), (FindCase ? SALVIEWERFIND_CASESENSITIVE : 0) |
                                                                     (FindWholeWord ? SALVIEWERFIND_WHOLEWORDS : 0));
    }
}

void CViewerWindow::DoGotoLine()
{
    wchar_t buf[32] = {0};
    CSalUiTemplate dlg(HLanguage, IDD_GOTO, HWindow);
    if (DialogBoxIndirectParamW(HLanguage, dlg.Get(), HWindow, GotoDlgProc, (LPARAM)buf) != IDOK)
        return;
    int line = _wtoi(buf);
    int col = 1;
    const wchar_t* colon = wcschr(buf, L':');
    if (colon != NULL)
        col = _wtoi(colon + 1);
    if (line <= 0)
        return;
    if (Web != NULL && Web->IsReady())
        Web->PostWebMessageJson(CvMsgGotoLine(line, col));
}

void CViewerWindow::SetZoom(int pct)
{
    Zoom = (std::max)(50, (std::min)(300, pct));
    g_zoom = Zoom; // persisted as the starting value for the next window
    if (Web != NULL)
        Web->SetZoomPercent(Zoom);
    UpdateTitle();
    UpdateStatus();
}

void CViewerWindow::NextFile(int dir)
{
    // Panel navigation (spec FR-041). The API documents the buffer as "at
    // least MAX_PATH"; a UTF-8 path can be longer than MAX_PATH characters, so
    // the buffer is sized for the UTF-8 worst case rather than MAX_PATH.
    if (EnumFilesSourceUID == -1)
        return;
    // BUFFER SIZE: the core fills this buffer with up to SAL_MAX_PATH_UTF8 bytes
    // (src/salamdr6.cpp). Until interface 107 (feature 088) spl_gen.h said "at
    // least MAX_PATH" and the constant was core-only; both are corrected now.
    // At ~96 KB the buffer is heap, not stack.
    const size_t kMaxPathUtf8 = SAL_MAX_PATH_UTF8;
    std::vector<char> nameBuf(kMaxPathUtf8, 0);
    char* fileName = &nameBuf[0];
    BOOL noMoreFiles = FALSE;
    BOOL srcBusy = FALSE;
    int index = EnumFilesCurrentIndex;
    // Two separate API calls, one per direction (the built-in viewer's
    // pattern, src/viewer3.cpp CM_PREVFILE/CM_NEXTFILE). The 4th parameter is
    // preferSelected, NOT a direction -- passing TRUE there sent Ctrl+PgUp
    // forward too (fix-log defect 9).
    BOOL ok;
    if (dir > 0)
        ok = SalamanderGeneral->GetNextFileNameForViewer(EnumFilesSourceUID, &index, Name,
                                                         FALSE, TRUE, fileName,
                                                         &noMoreFiles, &srcBusy);
    else
        ok = SalamanderGeneral->GetPreviousFileNameForViewer(EnumFilesSourceUID, &index, Name,
                                                             FALSE, TRUE, fileName,
                                                             &noMoreFiles, &srcBusy);
    if (!ok || fileName[0] == 0)
        return;
    // The next file must pass the same gate as an F3 would. A file that does
    // not is SKIPPED, not refused: the anchor used to stay put, so a binary
    // file carrying a claimed extension (the corpus has an MPEG-TS ".ts")
    // blocked the direction for good -- every further Ctrl+PgDn re-offered the
    // same file. The scan is bounded so a directory of such files cannot spin.
    std::vector<char> lastBuf(kMaxPathUtf8, 0); // separate: the API reads
    char* lastName = &lastBuf[0];               // 'lastFileName' while filling
                                                // 'fileName', so they must not alias
    for (int guard = 0; !CvCanView(fileName); guard++)
    {
        EnumFilesCurrentIndex = index; // step over the declined file
        if (guard >= 512)
            return;
        lstrcpynA(lastName, fileName, (int)kMaxPathUtf8);
        noMoreFiles = FALSE;
        srcBusy = FALSE;
        fileName[0] = 0;
        ok = dir > 0 ? SalamanderGeneral->GetNextFileNameForViewer(EnumFilesSourceUID, &index, lastName,
                                                                   FALSE, TRUE, fileName,
                                                                   &noMoreFiles, &srcBusy)
                     : SalamanderGeneral->GetPreviousFileNameForViewer(EnumFilesSourceUID, &index, lastName,
                                                                       FALSE, TRUE, fileName,
                                                                       &noMoreFiles, &srcBusy);
        if (!ok || fileName[0] == 0)
            return;
    }
    EnumFilesCurrentIndex = index;
    OpenViewedFile(fileName, FALSE);
}

void CViewerWindow::ShowContextMenu(int x, int y, BOOL hasSelection)
{
    HMENU menu = CreatePopupMenu();
    SalAppendMenuU8(menu, MF_STRING | (hasSelection ? 0 : MF_GRAYED), CM_EDIT_COPY, LoadStrU8(IDS_MENU_EDIT_COPY));
    SalAppendMenuU8(menu, MF_STRING, CM_EDIT_SELALL, LoadStrU8(IDS_MENU_EDIT_SELALL));
    SalAppendMenuU8(menu, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(menu, MF_STRING, CM_EDIT_FIND, LoadStrU8(IDS_MENU_EDIT_FIND));
    SalAppendMenuU8(menu, MF_STRING, CM_EDIT_GOTO, LoadStrU8(IDS_MENU_EDIT_GOTO));
    SalAppendMenuU8(menu, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(menu, MF_STRING, CM_VIEW_WRAP, LoadStrU8(IDS_MENU_VIEW_WRAP));
    SalAppendMenuU8(menu, MF_STRING, CM_VIEW_LINENUMS, LoadStrU8(IDS_MENU_VIEW_LINENUMS));
    if (DarkMenus)
        DarkMenuApply(menu);
    POINT pt = {x, y};
    ClientToScreen(HWindow, &pt);
    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, HWindow, NULL);
    if (DarkMenus)
        DarkMenuRelease(menu); // free the owner-draw paint data before the menu goes
    DestroyMenu(menu);
}

// Copy sinks. The clipboard is written HERE, not in the page: a command coming
// from a native menu gives the page no user activation, and the shared host
// denies every permission request, so navigator.clipboard would fail silently
// (contracts/host-page-interface.md S3).
void CViewerWindow::CopyToClipboard(const std::wstring& text)
{
    if (text.empty())
        return;
    // CRLF, always: the intake normalises every line end to LF, and the
    // clipboard convention on Windows is CRLF (spec FR-021). It is also what
    // the engine's own Ctrl+C produces, so the two copy routes agree.
    std::wstring out;
    out.reserve(text.size() + text.size() / 16);
    for (size_t i = 0; i < text.size(); i++)
    {
        if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r'))
            out += L'\r';
        out += text[i];
    }
    // Explicit length: the text may legitimately contain U+0000 (a UTF-16 file
    // whose NUL is past the sniff window), and a NUL-terminated copy would put
    // only the prefix on the clipboard without saying so.
    SalamanderGeneral->CopyTextToClipboardW(out.c_str(), (int)out.size(), FALSE, HWindow);
}

void CViewerWindow::CopyWholeDocument()
{
    // Built from the intake, never from the page: only the materialised rows
    // exist in the DOM, so a document-wide copy assembled there would silently
    // stop at the render window -- and would carry the gutter's line numbers.
    if (Intake.Utf8.empty())
        return;
    // Length-driven, not NUL-terminated: Intake.Utf8 is a std::string that may
    // contain a 0 byte, and the page renders all of it.
    int need = MultiByteToWideChar(CP_UTF8, 0, Intake.Utf8.data(), (int)Intake.Utf8.size(), NULL, 0);
    if (need <= 0)
        return;
    std::wstring w((size_t)need, 0);
    MultiByteToWideChar(CP_UTF8, 0, Intake.Utf8.data(), (int)Intake.Utf8.size(), &w[0], need);
    CopyToClipboard(w);
}

void CViewerWindow::OnPageMessage(const std::wstring& json)
{
    CvPageMessage m;
    if (!CvParsePageMessage(json, m))
        return; // unknown or malformed: ignored by contract
    if (m.Type == L"ready")
    {
        PageReady = TRUE;
        SendInit(FALSE);
    }
    else if (m.Type == L"findResult")
    {
        FindCurrent = m.Current;
        FindTotal = m.Total;
        if (FindTotal == 0)
            SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_NOT_FOUND), LoadStrU8(IDS_PLUGINNAME),
                                             MB_OK | MB_ICONINFORMATION);
        UpdateStatus();
    }
    else if (m.Type == L"caret")
    {
        CaretLine = m.Line;
        CaretCol = m.Col;
        UpdateStatus();
    }
    else if (m.Type == L"contextMenu")
        ShowContextMenu(m.X, m.Y, m.HasSelection);
    else if (m.Type == L"copyText")
    {
        if (m.All)
            CopyWholeDocument();
        else
            CopyToClipboard(m.Text);
    }
    else if (m.Type == L"highlightAborted")
    {
        // TRACE streams into a narrow ostream, so the reason is narrowed here
        // rather than streamed as wide text.
        char reason[128] = {0};
        if (!m.Reason.empty())
            WideCharToMultiByte(CP_ACP, 0, m.Reason.c_str(), -1, reason, sizeof(reason) - 1, NULL, NULL);
        TRACE_I("codeview: highlighting aborted (" << (reason[0] ? reason : "?") << ")");
        // ...and TELL the user: without a notice, a file whose tokenizer failed
        // is indistinguishable from a plain-text file (contract S3).
        if (Web != NULL && Web->IsReady())
            Web->PostWebMessageJson(CvMsgNotice(SalamanderGeneral->LoadStrW(HLanguage, IDS_HIGHLIGHT_ABORTED)));
    }
}

void CViewerWindow::EngineFailed()
{
    SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_ENGINE_UNAVAILABLE), LoadStrU8(IDS_PLUGINNAME),
                                     MB_OK | MB_ICONINFORMATION);
    PostMessage(HWindow, WM_CLOSE, 0, 0);
}

LRESULT CViewerWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_CREATE:
    {
        ViewerWindowQueue.Add(new CWindowQueueItem(HWindow));
        // feature 088 (interface 107): a viewer window holds nothing to lose - it may be closed
        // without a question when an installer closes the program (see Release)
        SalamanderGeneral->SetWindowClosesUnattended(HWindow, TRUE);
        BuildMenu();
        ApplyScheme(TRUE);

        HStatus = SalCreateWindowExU8(0, "STATIC", "",
                                  WS_CHILD | WS_VISIBLE | SS_LEFTNOWORDWRAP | SS_NOPREFIX | SS_CENTERIMAGE,
                                  0, 0, 0, 0, HWindow, NULL, DLLInstance, NULL);
        if (HStatus != NULL)
            CreateStatusFont();

        if (!CTcWebHost::RuntimeAvailable())
        {
            EngineFailed();
            return 0;
        }
        Web = new CTcWebHost();
        TcWebHostConfig cfg;
        // The interceptor reads the decoded text straight from this window's
        // intake; nothing is copied for serving. TextPtr is a member, so the
        // pointer the callback captures stays valid for the window's life.
        TextPtr = &Intake.Utf8;
        CvConfigureHost(cfg, &TextPtr);

        CTcWebHost::Callbacks cb;
        CViewerWindow* self = this;
        cb.OnReady = [self]()
        {
            self->Web->SetZoomPercent(self->Zoom);
            self->Web->Navigate(self->DocVersion, CvSchemeFragment(CvEffectiveScheme()));
        };
        cb.OnInitFailed = [self]() { self->EngineFailed(); };
        cb.OnProcessFailed = [self]() { self->EngineFailed(); };
        // feature 497: the host reloads the page after its renderer failed; the reloaded page posts
        // "ready" again (OnPageMessage re-sends the init) - until then nothing is posted to it. The
        // reloaded page starts at its top with no find run: the status bar says so (review 2)
        cb.OnPageReloading = [self]()
        {
            self->PageReady = FALSE;
            self->FindCurrent = self->FindTotal = 0;
            self->CaretLine = self->CaretCol = 1;
            self->UpdateStatus();
        };
        cb.OnZoomChanged = [self](int pct)
        {
            self->Zoom = pct;
            g_zoom = pct;
            self->UpdateTitle();
            self->UpdateStatus();
        };
        cb.OnWebMessage = [self](const std::wstring& json) { self->OnPageMessage(json); };
        cb.OnActivateLink = [](const std::wstring&) {}; // nothing is linkable in a code view

        Web->Create(HWindow, TcWebUserDataFolder(), cfg, cb);
        // BEFORE the controller exists (mdview's pattern): the shared host
        // caches the colour and applies it before put_IsVisible, so the
        // WebView surface never flashes its white default (spec FR-015).
        Web->SetBackgroundColor(CvEffectiveScheme()->Bg);
        LayoutChildren();

        // The first view after installation explains where the built-in viewer
        // went (spec FR-012). Once only, and never modal-blocking the render.
        if (!g_hintShown)
        {
            g_hintShown = TRUE;
            PostMessage(HWindow, WM_USER_VIEWERCFGCHNG + 1, 0, 0);
        }
        return 0;
    }

    case WM_USER_VIEWERCFGCHNG + 1:
        SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_FIRSTRUN_HINT), LoadStrU8(IDS_PLUGINNAME),
                                         MB_OK | MB_ICONINFORMATION);
        return 0;

    case WM_USER_VIEWERCFGCHNG:
        ApplyScheme(TRUE);
        if (Web != NULL && Web->IsReady())
        {
            Web->PostWebMessageJson(CvMsgSetView());
            Web->PostWebMessageJson(CvMsgSetTheme(CvEffectiveScheme()));
        }
        RefreshChecks();
        UpdateStatus();
        return 0;

    case WM_CTLCOLORSTATIC:
    {
        // feature 049's two-touchpoint pattern: under the dark theme the
        // status bar is painted by the theme instead of the light 3D face.
        INT_PTR brush;
        if (SalamanderGeneral->ThemeHandleCtlColor(uMsg, wParam, lParam, &brush))
            return brush;
        break;
    }

    case WM_ERASEBKGND:
    {
        // Paint the scheme colour, not the class brush's white: this is what
        // keeps a dark scheme dark from the very first frame (spec FR-015).
        if (BgBrush != NULL)
        {
            RECT rc;
            GetClientRect(HWindow, &rc);
            FillRect((HDC)wParam, &rc, BgBrush);
            return TRUE;
        }
        break;
    }

    case WM_SIZE:
        LayoutChildren();
        return 0;

    case WM_SETTINGCHANGE: // feature 570: the text size of Windows changed while the window is open
        CreateStatusFont();
        if (DarkMenus)
        {
            DarkMenuRemeasure(GetMenu(HWindow));
            DrawMenuBar(HWindow);
        }
        LayoutChildren();
        break;

    case WM_DPICHANGED:
        // feature 424: the window is per-monitor aware - the status bar's font and height and the
        // dark menu for the new DPI, then the size Windows suggests (WM_SIZE lays out the page)
        CreateStatusFont();
        if (DarkMenus)
        {
            DarkMenuRemeasure(GetMenu(HWindow)); // the dark menu at the new DPI
            DrawMenuBar(HWindow);
        }
        TcWebApplyDpiChanged(HWindow, lParam);
        LayoutChildren();
        return 0;

    case WM_SETFOCUS:
        if (Web != NULL)
            Web->Focus();
        return 0;

    case WM_COMMAND:
    {
        int cmd = LOWORD(wParam);
        if (cmd >= CM_SCHEME_FIRST && cmd < CM_SCHEME_FIRST + CvSchemeCount)
        {
            SelectScheme(cmd - CM_SCHEME_FIRST);
            return 0;
        }
        int encoding, table;
        if (cmd >= CM_ENCODING_FIRST &&
            SalCodeTableFromPos(cmd - CM_ENCODING_FIRST, TableCount(), &encoding, &table))
        {
            SelectEncoding(encoding, table, TRUE);
            return 0;
        }
        switch (cmd)
        {
        case CM_FILE_CLOSE:
            PostMessage(HWindow, WM_CLOSE, 0, 0);
            return 0;
        case CM_EDIT_COPY:
            // Both menu commands were inert: they were appended to the Edit and
            // context menus but had no handler at all, so clicking them did
            // nothing (only the engine's own Ctrl+C/Ctrl+A appeared to work,
            // and those cover just the materialised rows).
            if (Web != NULL && Web->IsReady())
                Web->PostWebMessageJson(CvMsgCommand(L"copy"));
            return 0;
        case CM_EDIT_SELALL:
            if (Web != NULL && Web->IsReady())
                Web->PostWebMessageJson(CvMsgCommand(L"selectAll"));
            return 0;
        case CM_EDIT_FIND:
            DoFind(TRUE, 0);
            return 0;
        case CM_EDIT_FINDNEXT:
            DoFind(FindText.empty(), +1);
            return 0;
        case CM_EDIT_FINDPREV:
            DoFind(FindText.empty(), -1);
            return 0;
        case CM_EDIT_GOTO:
            DoGotoLine();
            return 0;
        case CM_VIEW_FOLLOWAPP:
            g_followApp = !g_followApp;
            ViewerWindowQueue.BroadcastMessage(WM_USER_VIEWERCFGCHNG, 0, 0); // global setting
            return 0;
        case CM_SCHEME_NEXT:
            CycleScheme(+1);
            return 0;
        case CM_SCHEME_PREV:
            CycleScheme(-1);
            return 0;
        case CM_ENCODING_NEXT:
            CycleEncoding(+1);
            return 0;
        case CM_ENCODING_PREV:
            CycleEncoding(-1);
            return 0;
        case CM_VIEW_WRAP:
            g_wrap = !g_wrap;
            goto viewChanged;
        case CM_VIEW_LINENUMS:
            g_lineNumbers = !g_lineNumbers;
            goto viewChanged;
        case CM_VIEW_WHITESPACE:
            g_whitespace = !g_whitespace;
            goto viewChanged;
        viewChanged:
            // These settings are process-wide (one registry value each), so the
            // change must reach EVERY open window. Applying it only here left a
            // second window rendering the old state with a menu check mark that
            // disagreed with the global -- so its next toggle silently flipped
            // the global back and appeared to do nothing.
            ViewerWindowQueue.BroadcastMessage(WM_USER_VIEWERCFGCHNG, 0, 0);
            return 0;
        case CM_VIEW_ZOOMIN:
            SetZoom(Zoom + 10);
            return 0;
        case CM_VIEW_ZOOMOUT:
            SetZoom(Zoom - 10);
            return 0;
        case CM_VIEW_ZOOMRESET:
            SetZoom(100);
            return 0;
        case CM_NEXTFILE:
            NextFile(+1);
            return 0;
        case CM_PREVFILE:
            NextFile(-1);
            return 0;
        case CM_HELP_ABOUT:
            OnAbout(HWindow);
            return 0;
        }
        break;
    }

    case WM_CLOSE:
        if (g_savePos)
        {
            g_wndPlacement.length = sizeof(g_wndPlacement);
            GetWindowPlacement(HWindow, &g_wndPlacement);
        }
        break;

    case WM_DESTROY:
        if (DarkMenus)
            DarkMenuRelease(GetMenu(HWindow)); // free owner-draw paint data
        // Destroy the surface here, but DELETE the host in the destructor
        // (mdview's ordering, viewer.cpp:401): PostQuitMessage only ends the
        // loop once the queue drains, so messages -- including a WebView2
        // creation completion posted before Destroy -- are still dispatched
        // after this returns. Freeing the host here is a use-after-free when
        // the window is closed during a cold engine start.
        if (Web != NULL)
            Web->Destroy();
        ViewerWindowQueue.Remove(HWindow);
        PostQuitMessage(0);
        return 0;

    case WM_MEASUREITEM:
        if (DarkMenus && wParam == 0 && DarkMenuMeasureItem((MEASUREITEMSTRUCT*)lParam, GetDpiForWindow(HWindow)))
            return TRUE;
        break;

    case WM_DRAWITEM:
        if (DarkMenus && wParam == 0 && DarkMenuDrawItem((const DRAWITEMSTRUCT*)lParam, GetDpiForWindow(HWindow)))
            return TRUE;
        break;

    case WM_NCPAINT:
    case WM_NCACTIVATE:
        if (DarkMenus)
        {
            // feature 512 (F-02): the light 1-px row under the dark menu bar painted in the bar's colour
            LRESULT r = CWindow::WindowProc(uMsg, wParam, lParam);
            DarkMenuPaintBarLine(HWindow);
            return r;
        }
        break;

    case WM_MENUCHAR:
        if (DarkMenus)
        {
            // Owner-drawn items lose automatic '&' mnemonic matching.
            LRESULT r = DarkMenuHandleMenuChar(HWindow, (HMENU)lParam, wParam);
            if (HIWORD(r) != MNC_IGNORE)
                return r;
        }
        break;
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

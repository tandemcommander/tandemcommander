// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// viewer.cpp - the mdview viewer window: WebView2 host, thread/lock plumbing,
// menu, keyboard, search, zoom, color schemes, link security gate. The v1
// RTF/RichEdit path was retired in feature 021 (single HTML backend, FR-038a).

#include "precomp.h"
#include "render.h"
#include "htmlgen.h"
#include "webglue.h" // feature 081: mdview's side of the shared host (COM-free)
#include "viewer.h"
#include "darkmenu.h"
#include "../../common/salrandom.h" // feature 408: the token of the copy addresses
#include "../../common/salnameorder.h" // feature 430: "is it the open file?" (rule 092)
#include <dbt.h>                         // feature 430 (review 1): the watch lets a drive go

CWindowQueue ViewerWindowQueue("MDView Viewers");
CThreadQueue ThreadQueue("MDView Viewers");

static HACCEL ViewerAccels = NULL;

#define SIZE_GATE (20LL * 1024 * 1024)

// ==========================================================================
// small local helpers
// ==========================================================================

static std::string WToUtf8Str(const std::wstring& w)
{
    if (w.empty())
        return std::string();
    // encoding-check: allow lossy-lenient-at-intake - document text for the page (shown), not a name (255)
    int need = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string s;
    s.resize(need > 0 ? need : 0);
    if (need > 0)
        // encoding-check: allow lossy-lenient-at-intake - document text for the page (shown), not a name (255)
        WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], need, NULL, NULL);
    return s;
}

// percent-decode a URI path component into UTF-16
static std::wstring UriDecode(const std::wstring& in)
{
    std::string bytes;
    for (size_t i = 0; i < in.size(); i++)
    {
        wchar_t c = in[i];
        if (c == L'%' && i + 2 < in.size())
        {
            auto hex = [](wchar_t h) -> int
            {
                if (h >= L'0' && h <= L'9')
                    return h - L'0';
                if (h >= L'a' && h <= L'f')
                    return h - L'a' + 10;
                if (h >= L'A' && h <= L'F')
                    return h - L'A' + 10;
                return -1;
            };
            int hi = hex(in[i + 1]), lo = hex(in[i + 2]);
            if (hi >= 0 && lo >= 0)
            {
                bytes += (char)((hi << 4) | lo);
                i += 2;
                continue;
            }
        }
        if (c < 0x80)
            bytes += (char)c;
        else
        {
            char buf[8];
            // encoding-check: allow lossy-lenient-at-intake - a link URI from WebView2 navigation is percent-encoded ASCII; a lone surrogate cannot be written in a URL (255)
            int n = WideCharToMultiByte(CP_UTF8, 0, &c, 1, buf, sizeof(buf), NULL, NULL);
            bytes.append(buf, n > 0 ? n : 0);
        }
    }
    int need = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), (int)bytes.size(), NULL, 0);
    std::wstring w;
    w.resize(need > 0 ? need : 0);
    if (need > 0)
        MultiByteToWideChar(CP_UTF8, 0, bytes.data(), (int)bytes.size(), &w[0], need);
    return w;
}

// ==========================================================================
// Init / release
// ==========================================================================

BOOL InitViewer()
{
    if (!InitializeWinLib(PluginNameEN, DLLInstance))
        return FALSE;
    SetWinLibStrings(LoadStrU8(IDS_INVALID_NUM), LoadStrU8(IDS_PLUGINNAME));
    SetupWinLibTheme(SalamanderGeneral); // feature 036: dark theme for WinLib dialogs

    ACCEL acc[] = {
        {FVIRTKEY | FCONTROL, 'F', CM_EDIT_FIND},
        {FVIRTKEY, VK_F3, CM_EDIT_FINDNEXT},
        {FVIRTKEY | FSHIFT, VK_F3, CM_EDIT_FINDPREV},
        {FVIRTKEY, VK_ESCAPE, CM_FILE_CLOSE},
        {FVIRTKEY | FCONTROL, 'U', CM_FILE_OPENTEXT},
        {FVIRTKEY | FCONTROL, VK_OEM_PLUS, CM_VIEW_ZOOMIN},
        {FVIRTKEY | FCONTROL, VK_ADD, CM_VIEW_ZOOMIN},
        {FVIRTKEY | FCONTROL, VK_OEM_MINUS, CM_VIEW_ZOOMOUT},
        {FVIRTKEY | FCONTROL, VK_SUBTRACT, CM_VIEW_ZOOMOUT},
        {FVIRTKEY | FCONTROL, '0', CM_VIEW_ZOOMRESET},
        {FVIRTKEY | FCONTROL, VK_NUMPAD0, CM_VIEW_ZOOMRESET},
        {FVIRTKEY, VK_F9, CM_SCHEME_NEXT},
        {FVIRTKEY | FSHIFT, VK_F9, CM_SCHEME_PREV},
        {FVIRTKEY, VK_F5, CM_VIEW_REFRESH}, // feature 430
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
// Viewer thread (adapted from demoview)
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

public:
    CViewerThread(const char* name, int left, int top, int width, int height, UINT showCmd,
                  BOOL alwaysOnTop, BOOL returnLock, HANDLE* lock, BOOL* lockOwner, HANDLE contEvent,
                  BOOL* success, int enumFilesSourceUID, int enumFilesCurrentIndex)
        : CThread("MDView Viewer")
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
    CViewerWindow* window = new CViewerWindow(EnumFilesSourceUID, EnumFilesCurrentIndex);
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
            if (window->CreateEx(AlwaysOnTop ? WS_EX_TOPMOST : 0, CWINDOW_CLASSNAME2, "Markdown Viewer",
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
                HANDLES(CloseHandle(*Lock));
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

static void SpawnViewer(const char* utf8, int enumUID, int enumIdx,
                        BOOL returnLock, HANDLE* lock, BOOL* lockOwner)
{
    HANDLE contEvent = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    if (contEvent == NULL)
        return;
    BOOL success = FALSE;
    CViewerThread* t = new CViewerThread(utf8, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                                         SW_SHOWNORMAL, FALSE, returnLock, lock, lockOwner, contEvent,
                                         &success, enumUID, enumIdx);
    if (t != NULL)
    {
        if (t->Create(ThreadQueue) != NULL)
            WaitForSingleObject(contEvent, INFINITE);
        else
            delete t;
    }
    HANDLES(CloseHandle(contEvent));
}

// ==========================================================================
// CPluginInterfaceForViewer
// ==========================================================================

BOOL WINAPI CPluginInterfaceForViewer::CanViewFile(const char* name)
{
    WCHAR* wp = SplU8ToWExtAlloc(name);
    if (wp == NULL)
        return TRUE; // let ViewFile try
    HANDLE h = CreateFileW(wp, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    free(wp);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE; // cascade to the internal text viewer
    BYTE buf[512];
    DWORD rd = 0;
    ReadFile(h, buf, sizeof(buf), &rd, NULL);
    CloseHandle(h);
    bool bom = rd >= 2 && ((buf[0] == 0xFF && buf[1] == 0xFE) || (buf[0] == 0xFE && buf[1] == 0xFF));
    if (!bom)
        for (DWORD i = 0; i < rd; i++)
            if (buf[i] == 0)
                return FALSE; // binary -> let the text/hex viewer handle it
    return TRUE;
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
        SalamanderGeneral->ViewFileInPluginViewer(NULL, &data, FALSE, NULL, NULL, err);
        if (returnLock)
        {
            *lock = NULL;
            *lockOwner = FALSE;
        }
        return TRUE;
    }

    TRACE_I("mdview: ViewFile (t=" << GetTickCount64() << " ms)"); // R8 timing

    // feature 065: the FIRST actual view of a session is the only trigger for
    // engine work - it retires the pre-065 cache folder and (unless the user
    // opted out, FR-008) arms the session keeper that keeps the WebView2
    // browser tree warm so every later view attaches instantly. Both calls
    // are asynchronous, idempotent, and never block F3.
    MdCleanupOldUserDataFolder();
    if (g_keepReady)
        MdKeeperArm();

    HANDLE contEvent = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    if (contEvent == NULL)
        return FALSE;
    BOOL success = FALSE;
    CViewerThread* t = new CViewerThread(name, left, top, width, height, showCmd, alwaysOnTop, returnLock,
                                         lock, lockOwner, contEvent, &success, enumFilesSourceUID,
                                         enumFilesCurrentIndex);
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
// Find dialog
// ==========================================================================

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
    // (WM_INITDIALOG apply + WM_CTLCOLOR* fallback; the SFTP/ZIP precedent)
    if (msg >= WM_CTLCOLORMSGBOX && msg <= WM_CTLCOLORSTATIC)
    {
        INT_PTR brush;
        if (SalamanderGeneral->ThemeHandleCtlColor(msg, wParam, lParam, &brush))
            return brush;
    }

    switch (msg)
    {
    case WM_INITDIALOG:
        SetWindowLongPtr(hDlg, DWLP_USER, (LONG_PTR)lParam);
        if (lParam)
            SetDlgItemTextW(hDlg, IDC_FIND_TEXT, (const WCHAR*)lParam);
        SalamanderGeneral->ThemeApplyToDialog(hDlg);
        SetFocus(GetDlgItem(hDlg, IDC_FIND_TEXT));
        return FALSE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
        {
            WCHAR* buf = (WCHAR*)GetWindowLongPtr(hDlg, DWLP_USER);
            if (buf)
                GetDlgItemTextW(hDlg, IDC_FIND_TEXT, buf, 256);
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

CViewerWindow::CViewerWindow(int enumFilesSourceUID, int enumFilesCurrentIndex) : CWindow(ooStatic)
{
    Lock = NULL;
    Name = NULL;
    Web = NULL;
    HSchemeMenu = NULL;
    HWidthMenu = NULL;
    BgBrush = NULL;
    Theme = MdThemeById(g_scheme);
    if (Theme == NULL)
        Theme = MdThemeDefault(false);
    Encoding = MDENC_UTF8;
    FindText[0] = 0;
    FindIndex = -1;
    DocVersion = 0;
    RemoteAllowed = false;
    RenderPending = false;
    SourceMode = false;
    DarkMenus = false;
    PageWidth = MdPageWidthFromStored((unsigned)g_pageWidth);
    // Feature 408: the copy controls link to an address the document cannot guess
    // (it runs no script and never sees this token), so a link the document writes
    // itself cannot fill the clipboard. No random bytes -> no controls (fail closed).
    CopySerial = 0;
    CopyTip = NULL;
    {
        BYTE rnd[16];
        if (SalGenRandom(rnd, sizeof(rnd)))
        {
            static const wchar_t hex[] = L"0123456789abcdef";
            for (BYTE b : rnd)
            {
                CopyToken += hex[b >> 4];
                CopyToken += hex[b & 15];
            }
        }
        SecureZeroMemory(rnd, sizeof(rnd));
    }
    Watch = NULL; // feature 430
    ErrorBoxOpen = false;
    EnumFilesSourceUID = enumFilesSourceUID;
    EnumFilesCurrentIndex = enumFilesCurrentIndex;
}

CViewerWindow::~CViewerWindow()
{
    StopWatch(); // feature 430 (normally done at WM_DESTROY already)
    if (Web != NULL)
    {
        Web->Destroy();
        delete Web;
        Web = NULL;
    }
    if (BgBrush != NULL)
    {
        DeleteObject(BgBrush);
        BgBrush = NULL;
    }
    free(Name);
}

HANDLE CViewerWindow::GetLock()
{
    if (Lock == NULL)
        Lock = NOHANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    return Lock;
}

const MdTheme* CViewerWindow::EffectiveTheme()
{
    if (g_followSys)
    {
        BOOL light = TRUE;
        if (SalamanderGeneral->IsDarkThemeActive())
        {
            // feature 036: the application's Dark theme (Options > Theme) takes
            // precedence over the OS light/dark setting
            light = FALSE;
        }
        else
        {
            HKEY k;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, // portable: system read (the OS light/dark setting)
                              L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                              0, KEY_READ, &k) == ERROR_SUCCESS)
            {
                DWORD v = 1, sz = sizeof(v), type = 0;
                if (RegQueryValueExW(k, L"AppsUseLightTheme", NULL, &type, (LPBYTE)&v, &sz) == ERROR_SUCCESS)
                    light = (v != 0);
                RegCloseKey(k);
            }
        }
        const MdTheme* t = MdThemeById(light ? g_schemeLight : g_schemeDark);
        if (t)
            return t;
    }
    const MdTheme* t = MdThemeById(g_scheme);
    return t ? t : MdThemeDefault(false);
}

void CViewerWindow::BuildMenu()
{
    HMENU bar = CreateMenu();

    HMENU file = CreatePopupMenu();
    SalAppendMenuU8(file, MF_STRING, CM_FILE_OPENTEXT, LoadStrU8(IDS_MENU_FILE_OPENTEXT));
    SalAppendMenuU8(file, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(file, MF_STRING, CM_FILE_CLOSE, LoadStrU8(IDS_MENU_FILE_CLOSE));
    SalAppendMenuU8(bar, MF_POPUP, (UINT_PTR)file, LoadStrU8(IDS_MENU_FILE));

    HMENU edit = CreatePopupMenu();
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_FIND, LoadStrU8(IDS_MENU_EDIT_FIND));
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_FINDNEXT, LoadStrU8(IDS_MENU_EDIT_FINDNEXT));
    SalAppendMenuU8(edit, MF_STRING, CM_EDIT_FINDPREV, LoadStrU8(IDS_MENU_EDIT_FINDPREV));
    SalAppendMenuU8(bar, MF_POPUP, (UINT_PTR)edit, LoadStrU8(IDS_MENU_EDIT));

    HMENU view = CreatePopupMenu();
    HSchemeMenu = CreatePopupMenu();
    for (int i = 0; i < MdThemeCount; i++)
        SalAppendMenuU8(HSchemeMenu, MF_STRING, CM_SCHEME_FIRST + i, LoadStrU8(MdThemes[i].nameStrId));
    SalAppendMenuU8(HSchemeMenu, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(HSchemeMenu, MF_STRING, CM_VIEW_FOLLOWSYS, LoadStrU8(IDS_MENU_VIEW_FOLLOWSYS));
    SalAppendMenuU8(view, MF_POPUP, (UINT_PTR)HSchemeMenu, LoadStrU8(IDS_MENU_VIEW_SCHEME));
    // feature 314: the width of the text column; item order = MdPageWidth values
    static const int widthStrIds[MDPW_COUNT] = {IDS_MENU_VIEW_WIDTH_NORMAL, IDS_MENU_VIEW_WIDTH_WIDE,
                                                IDS_MENU_VIEW_WIDTH_WIDER, IDS_MENU_VIEW_WIDTH_FULL};
    HWidthMenu = CreatePopupMenu();
    for (int i = 0; i < MDPW_COUNT; i++)
        SalAppendMenuU8(HWidthMenu, MF_STRING, CM_VIEW_WIDTH_FIRST + i, LoadStrU8(widthStrIds[i]));
    SalAppendMenuU8(view, MF_POPUP, (UINT_PTR)HWidthMenu, LoadStrU8(IDS_MENU_VIEW_PAGEWIDTH));
    SalAppendMenuU8(view, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_ZOOMIN, LoadStrU8(IDS_MENU_VIEW_ZOOMIN));
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_ZOOMOUT, LoadStrU8(IDS_MENU_VIEW_ZOOMOUT));
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_ZOOMRESET, LoadStrU8(IDS_MENU_VIEW_ZOOMRESET));
    SalAppendMenuU8(view, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_REMOTEIMG, LoadStrU8(IDS_MENU_VIEW_REMOTEIMG));
    // feature 430: read the file again; the global Automatic refresh (checked)
    SalAppendMenuU8(view, MF_SEPARATOR, 0, NULL);
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_REFRESH, LoadStrU8(IDS_MENU_VIEW_REFRESH));
    SalAppendMenuU8(view, MF_STRING, CM_VIEW_AUTOREFRESH, LoadStrU8(IDS_MENU_VIEW_AUTOREFRESH));
    SalAppendMenuU8(bar, MF_POPUP, (UINT_PTR)view, LoadStrU8(IDS_MENU_VIEW));

    HMENU help = CreatePopupMenu();
    SalAppendMenuU8(help, MF_STRING, CM_HELP_ABOUT, LoadStrU8(IDS_MENU_HELP_ABOUT));
    SalAppendMenuU8(bar, MF_POPUP, (UINT_PTR)help, LoadStrU8(IDS_MENU_HELP));

    SetMenu(HWindow, bar);
    if (DarkMenus)
        DarkMenuApply(bar); // owner-drawn dark rendering (feature 037)
    RefreshSchemeChecks();
}

void CViewerWindow::RefreshSchemeChecks()
{
    if (HSchemeMenu == NULL)
        return;
    const MdTheme* t = MdThemeById(g_scheme);
    int idx = t ? MdThemeIndex(t) : 0;
    CheckMenuRadioItem(HSchemeMenu, CM_SCHEME_FIRST, CM_SCHEME_FIRST + MdThemeCount - 1,
                       CM_SCHEME_FIRST + idx, MF_BYCOMMAND);
    CheckMenuItem(HSchemeMenu, CM_VIEW_FOLLOWSYS, MF_BYCOMMAND | (g_followSys ? MF_CHECKED : MF_UNCHECKED));
    if (HWidthMenu != NULL)
        CheckMenuRadioItem(HWidthMenu, CM_VIEW_WIDTH_FIRST, CM_VIEW_WIDTH_FIRST + MDPW_COUNT - 1,
                           CM_VIEW_WIDTH_FIRST + PageWidth, MF_BYCOMMAND);
    HMENU bar = GetMenu(HWindow);
    if (bar)
    {
        CheckMenuItem(bar, CM_VIEW_REMOTEIMG, MF_BYCOMMAND | (RemoteAllowed ? MF_CHECKED : MF_UNCHECKED));
        CheckMenuItem(bar, CM_FILE_OPENTEXT, MF_BYCOMMAND | (SourceMode ? MF_CHECKED : MF_UNCHECKED));
        CheckMenuItem(bar, CM_VIEW_AUTOREFRESH, MF_BYCOMMAND | (g_autoRefresh ? MF_CHECKED : MF_UNCHECKED));
    }
}

void CViewerWindow::UpdateTitle()
{
    std::wstring title = FilePathW;
    if (!title.empty())
        title += L" - ";
    title += L"Markdown Viewer";
    if (SourceMode)
        title += L" [Source]";
    if (Encoding == MDENC_ANSI)
        title += L" [ANSI]";
    else if (Encoding == MDENC_UTF16LE || Encoding == MDENC_UTF16BE)
        title += L" [UTF-16]";
    wchar_t z[16];
    _snwprintf_s(z, _TRUNCATE, L" (%d%%)", g_zoom);
    title += z;
    // feature 100: a code-page window (winliblt's class) - SetWindowTextW stored the title
    // through the code page ('?' for a name outside it)
    SplSetWindowTitleW(HWindow, title.c_str());
}

// (Re)generate Html from DecodedText with the current theme/find/consent/source
// state, without navigating.
void CViewerWindow::RebuildHtml()
{
    Theme = EffectiveTheme();
    if (BgBrush != NULL)
        DeleteObject(BgBrush);
    BgBrush = CreateSolidBrush(Theme->docBg);
    if (Web != NULL)
        Web->SetBackgroundColor(Theme->docBg);
    std::string srcUtf8 = WToUtf8Str(DecodedText);
    std::wstring findTerm = FindText[0] ? std::wstring(FindText) : std::wstring();
    CopyBase.clear();
    if (SourceMode)
        MdBuildSourceHtml(srcUtf8, *Theme, Html, findTerm, PageWidth);
    else
    {
        // feature 408: every rendered page gets a new serial, so a control of the
        // page being replaced (another file opened in this window) copies nothing
        MdCopyUi copy;
        if (!CopyToken.empty())
        {
            CopyBase = MD_COPY_FAMILY + CopyToken + L"-" + std::to_wstring(++CopySerial) + L"/";
            copy.base = WToUtf8Str(CopyBase);
            // LoadStrW, never LoadStr: the texts go into a UTF-8 page (LoadStr is code page)
            copy.label = WToUtf8Str(SalamanderGeneral->LoadStrW(HLanguage, IDS_CODE_COPY));
            copy.tooltip = WToUtf8Str(SalamanderGeneral->LoadStrW(HLanguage, IDS_CODE_COPY_TIP));
        }
        MdRenderHtml(srcUtf8, *Theme, DocDir, Html, findTerm, RemoteAllowed, PageWidth, &copy);
    }
    UpdateTitle();
}

// Serve the current Html and (if the surface is ready) navigate; otherwise
// defer until OnReady. The interceptor always reads the Html member itself, so
// "serving" is just bumping the version -> the next Navigate is a full reload.
void CViewerWindow::ShowDocument(const std::wstring& fragment)
{
    if (Web != NULL)
    {
        DocVersion++;
        Web->SetZoomPercent(g_zoom);
        if (Web->IsReady())
            NavigateKept(fragment); // feature 430: the new page keeps the offset of the old one
        else
            RenderPending = true;
    }
}

// ==========================================================================
// Feature 430: the scroll offset survives every rebuild of the page
// ==========================================================================
//
// The page runs no script (021); the offset is read and set by a host script of the shared host
// (CTcWebHost::ExecuteScript, specs/430-mdview-reload/contracts/webhost-script.md). The sequence -
// read the old page's offset, navigate, set it on the latest completed page - is the pure rule
// CSalScrollKeep (src/common/salviewrefresh.h). The scripts are constants plus a number this window
// formatted itself; nothing of the document reaches them.

void CViewerWindow::SeamLog(const std::wstring& line)
{
#ifdef _DEBUG
    // probe seam (specs/430-mdview-reload/quickstart.md): one line per step, appended
    wchar_t seam[MAX_PATH];
    DWORD sl = GetEnvironmentVariableW(L"TC_MDVIEW_PROBE_SCROLL_LOG", seam, _countof(seam));
    if (sl == 0 || sl >= _countof(seam))
        return;
    std::string u8 = WToUtf8Str(line + L"\r\n");
    // plain path: the log of a test in a debug build
    HANDLE h = CreateFileW(seam, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        DWORD wr = 0;
        WriteFile(h, u8.data(), (DWORD)u8.size(), &wr, NULL);
        CloseHandle(h);
    }
#else
    (void)line;
#endif
}

void CViewerWindow::NavigateNewest()
{
    SeamLog(L"navigate " + std::to_wstring(DocVersion) + (PendingFragment.empty() ? L"" : L" #" + PendingFragment));
    Web->Navigate(DocVersion, PendingFragment);
}

void CViewerWindow::NavigateKept(const std::wstring& fragment)
{
    if (Web == NULL)
        return;
    PendingFragment = fragment;
    switch (ScrollKeep.Rebuild(!fragment.empty()))
    {
    case SSK_NAVIGATE:
        NavigateNewest();
        break;
    case SSK_READ_THEN_NAVIGATE:
    {
        bool started = Web->ExecuteScript(L"window.scrollY", [this](bool ok, const std::wstring& json)
                                          {
                                              double y = 0;
                                              bool good = ok && SalParseScrollOffset(json.c_str(), &y);
                                              SeamLog(L"read " + (good ? json : std::wstring(L"-")));
                                              if (ScrollKeep.ReadDone(good, y) == SSK_NAVIGATE)
                                                  NavigateNewest();
                                          });
        if (!started) // no read: the page opens at the top, as before feature 430
        {
            SeamLog(L"read -");
            if (ScrollKeep.ReadDone(false, 0) == SSK_NAVIGATE)
                NavigateNewest();
        }
        break;
    }
    default: // a read is running: it navigates the newest page when it ends
        break;
    }
}

void CViewerWindow::OnNavigationCompleted(bool latest, bool success)
{
    double y = 0;
    if (Web == NULL || ScrollKeep.NavigationCompleted(latest, success, &y) != SSK_RESTORE)
        return;
    wchar_t num[32];
    SalFormatScrollOffset(y, num, _countof(num));
    SeamLog(std::wstring(L"restore ") + num);
    // scrollTo clamps to the new page's height itself (the maintainer's decision: the same pixel
    // offset, clamped)
    Web->ExecuteScript(std::wstring(L"window.scrollTo(0,") + num + L")", [this](bool, const std::wstring&)
                       {
#ifdef _DEBUG
                           // the seam reads the offset back: the probe compares it with the one before
                           wchar_t seam[8];
                           if (GetEnvironmentVariableW(L"TC_MDVIEW_PROBE_SCROLL_LOG", seam, _countof(seam)) > 0 && Web != NULL)
                               Web->ExecuteScript(L"window.scrollY", [this](bool ok, const std::wstring& json)
                                                  { SeamLog(L"after " + (ok ? json : std::wstring(L"-"))); });
#endif
                       });
}

// ==========================================================================
// Feature 430: read the file again (View > Refresh, Automatic refresh)
// ==========================================================================

// The read of the first open, shared by every reload: share everything (a writer keeps writing),
// a file above SIZE_GATE is read up to 64 MB and shown as source.
bool CViewerWindow::ReadSource(std::vector<BYTE>& bytes, bool& tooLarge, DWORD& err)
{
    bytes.clear();
    tooLarge = false;
    err = NO_ERROR;
    WCHAR* wext = Name ? SplU8ToWExtAlloc(Name) : NULL;
    if (wext == NULL)
    {
        err = Name ? ERROR_NOT_ENOUGH_MEMORY : ERROR_FILE_NOT_FOUND;
        return false;
    }
    HANDLE h = CreateFileW(wext, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        err = GetLastError();
    free(wext);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    bool ok = false;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz))
        err = GetLastError();
    else
    {
        LONGLONG cap = 64LL * 1024 * 1024;
        tooLarge = sz.QuadPart > SIZE_GATE;
        // Too large to render as Markdown: the raw source instead (reading is cheap - it is the
        // parse/layout that the gate protects against), capped at 64 MB.
        DWORD n = (DWORD)(tooLarge ? (sz.QuadPart < cap ? sz.QuadPart : cap) : sz.QuadPart);
        bytes.resize(n);
        DWORD rd = 0;
        if (ReadFile(h, n ? &bytes[0] : NULL, n, &rd, NULL))
        {
            bytes.resize(rd);
            ok = true;
        }
        else
        {
            err = GetLastError();
            bytes.clear();
        }
    }
    CloseHandle(h);
    return ok;
}

// The "could not be read" box: the file, the system's reason; the page keeps the last content.
// At most one per window (an automatic retry or a second F5 never stacks a box on a box).
void CViewerWindow::ShowReloadError(DWORD err)
{
    if (ErrorBoxOpen)
        return;
    ErrorBoxOpen = true;
    SeamLog(L"box " + std::to_wstring(err));
    // UTF-8 throughout: the template (LoadStrW), the name (UTF-8 since interface 104) and
    // GetErrorText (UTF-8) - the message box takes UTF-8 (feature 130). The template's two %s are
    // replaced by hand, never by printf (a translation cannot make it read anything else).
    std::string tpl = WToUtf8Str(SalamanderGeneral->LoadStrW(HLanguage, IDS_RELOAD_ERROR));
    std::string parts[2] = {Name != NULL ? std::string(Name) : std::string(),
                            std::string(SalamanderGeneral->GetErrorText((int)err))};
    std::string text;
    int used = 0;
    for (size_t i = 0; i < tpl.size(); i++)
    {
        if (tpl[i] == '%' && i + 1 < tpl.size() && tpl[i + 1] == 's' && used < 2)
        {
            text += parts[used++];
            i++;
        }
        else
            text += tpl[i];
    }
    SalamanderGeneral->SalMessageBox(HWindow, text.c_str(), LoadStrU8(IDS_WINDOW_TITLE), MB_OK | MB_ICONWARNING);
    ErrorBoxOpen = false;
    DoReloadWait(ReloadWait.BoxClosed()); // a change while the box was open is read now
}

#define MD_RELOAD_TIMER 4300 // feature 430: the automatic reload's one-shot wait

void CViewerWindow::DoReloadWait(CSalReloadWaitAction action)
{
    switch (action)
    {
    case SRW_START_TIMER:
        SetTimer(HWindow, MD_RELOAD_TIMER, SAL_RELOAD_WAIT_MS, NULL); // restarts a running one
        break;
    case SRW_READ:
        Reload(true);
        break;
    case SRW_REPORT:
        break; // Reload shows the box itself (it knows the error)
    default:
        break;
    }
}

// F5 (automatic == false) or the automatic reload. Every mode of the window stays (scheme, width,
// zoom, View Source, remote images, the find term); the rebuild keeps the scroll offset.
void CViewerWindow::Reload(bool automatic)
{
    std::vector<BYTE> bytes;
    bool tooLarge = false;
    DWORD err = NO_ERROR;
    if (!ReadSource(bytes, tooLarge, err))
    {
        SeamLog(std::wstring(L"reload fail ") + std::to_wstring(err) + (automatic ? L" auto" : L" f5"));
        if (!automatic)
            ShowReloadError(err); // F5: at once, no retries (spec Clarifications)
        else if (ReloadWait.ReadResult(false) == SRW_REPORT)
            ShowReloadError(err);
        else
            DoReloadWait(SRW_START_TIMER); // ReadResult said: try again in 300 ms
        return;
    }
    if (automatic)
        ReloadWait.ReadResult(true);
    std::wstring text;
    MdEncoding enc = MdDetectDecode(bytes.data(), bytes.size(), text);
    if (enc == MDENC_BINARY)
        text = L"# Not a text file\n\nThis file does not appear to be text.";
    // FR-013: an automatic reload of the same content does not rebuild the page (a time stamp, a
    // write of the same text); F5 always does what the user asked
    if (automatic && text == DecodedText && enc == Encoding && (!tooLarge || SourceMode))
    {
        SeamLog(L"reload same");
        return;
    }
    DecodedText.swap(text);
    Encoding = enc;
    if (tooLarge)
        SourceMode = true; // as at the first open of such a file
    else if (enc == MDENC_BINARY)
        SourceMode = false;
    FindIndex = -1; // the term stays marked; the next F3 starts at the first match
    RefreshSchemeChecks();
    Regenerate();
    SeamLog(std::wstring(L"reload ok ") + (automatic ? L"auto " : L"f5 ") + std::to_wstring(DecodedText.size()));
    if (!automatic)
        UpdateWatch(); // a watch the folder's error stopped starts again with the user's F5
}

// ==========================================================================
// Feature 430: the watch of the open file (research R3)
// ==========================================================================
//
// An overlapped ReadDirectoryChangesW on the file's folder, issued on this viewer thread (the I/O
// belongs to it); a thread-pool wait on its event only posts WM_MD_WATCH to the window, which
// reads the records, keeps those that name the open file, and issues the next read. Everything
// stops in StopWatch (window close, option off): the wait is unregistered first (blocking until a
// running callback ended), then a pending read is cancelled and waited for, so the buffer is never
// written after it is freed.

#define WM_MD_WATCH (WM_APP + 2)

struct CMdFileWatch
{
    HANDLE Dir = INVALID_HANDLE_VALUE;
    HANDLE Event = NULL;
    HANDLE Wait = NULL;
    HDEVNOTIFY DevNotify = NULL; // review 1: "safely remove" of the folder's drive releases the watch
    OVERLAPPED Ov = {};
    bool Pending = false;
    std::string NameU8, ShortNameU8; // the file's name and its 8.3 alias (WTF-8; empty if none)
    DWORD Buf[16 * 1024 / sizeof(DWORD)]; // DWORD-aligned, below the 64 KB limit of a network folder
};

static VOID CALLBACK MdWatchSignaled(PVOID ctx, BOOLEAN)
{
    PostMessage((HWND)ctx, WM_MD_WATCH, 0, 0);
}

static bool MdWatchIssue(CMdFileWatch* w)
{
    ZeroMemory(&w->Ov, sizeof(w->Ov));
    w->Ov.hEvent = w->Event;
    w->Pending = ReadDirectoryChangesW(w->Dir, w->Buf, sizeof(w->Buf), FALSE,
                                       FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE |
                                           FILE_NOTIFY_CHANGE_SIZE,
                                       NULL, &w->Ov, NULL) != FALSE;
    return w->Pending;
}

// the name part of a wide path, as WTF-8 ("" when there is none)
static std::string MdNamePartU8(const wchar_t* path)
{
    const wchar_t* slash = wcsrchr(path, L'\\');
    const wchar_t* name = slash != NULL ? slash + 1 : path;
    char* u8 = SplWToU8Alloc(name);
    std::string r = u8 != NULL ? u8 : "";
    free(u8);
    return r;
}

void CViewerWindow::UpdateWatch()
{
    bool want = g_autoRefresh && Name != NULL && HWindow != NULL;
    if (!want)
    {
        StopWatch();
        return;
    }
    if (Watch != NULL)
        return;
    WCHAR* wext = SplU8ToWExtAlloc(Name);
    if (wext == NULL)
        return;
    std::wstring full = wext;
    free(wext);
    size_t slash = full.find_last_of(L'\\');
    if (slash == std::wstring::npos || slash + 1 >= full.size())
        return;
    std::wstring dir = full.substr(0, slash);
    if (!dir.empty() && dir.back() == L':')
        dir += L'\\'; // "C:" is the current folder of drive C; the root is "C:\"
    CMdFileWatch* w = new CMdFileWatch();
    w->NameU8 = MdNamePartU8(full.c_str());
    {
        // a name given in its 8.3 form, or a change reported under the alias: compare both
        DWORD n = GetShortPathNameW(full.c_str(), NULL, 0);
        if (n > 0)
        {
            std::vector<wchar_t> sp(n + 1);
            DWORD m = GetShortPathNameW(full.c_str(), sp.data(), n + 1);
            if (m > 0 && m <= n)
            {
                std::string s = MdNamePartU8(sp.data());
                if (!SalNameOrderEqualCI(s.c_str(), (int)s.size(), w->NameU8.c_str(), (int)w->NameU8.size()))
                    w->ShortNameU8 = s;
            }
        }
    }
    // plain path: the folder part of the exact form above
    w->Dir = CreateFileW(dir.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
    w->Event = CreateEventW(NULL, FALSE, FALSE, NULL); // auto-reset: the wait consumes each signal
    bool ok = w->Dir != INVALID_HANDLE_VALUE && w->Event != NULL && !w->NameU8.empty() && MdWatchIssue(w);
    if (ok && !RegisterWaitForSingleObject(&w->Wait, w->Event, MdWatchSignaled, HWindow, INFINITE, WT_EXECUTEDEFAULT))
    {
        w->Wait = NULL;
        ok = false;
    }
    Watch = w;
    if (!ok)
    {
        // FR-015: a folder that cannot be watched (some network or virtual file systems) - no
        // error, F5 keeps working
        SeamLog(L"watch failed");
        StopWatch();
        return;
    }
    // Review 1: the open folder handle would refuse a "safely remove" of its drive (as the core's
    // panel watch would - snooper.cpp registers the same way); the window hears the query and lets
    // the watch go (WM_DEVICECHANGE). Without the registration the watch only keeps the drive busy.
    DEV_BROADCAST_HANDLE dbh;
    ZeroMemory(&dbh, sizeof(dbh));
    dbh.dbch_size = sizeof(dbh);
    dbh.dbch_devicetype = DBT_DEVTYP_HANDLE;
    dbh.dbch_handle = w->Dir;
    w->DevNotify = RegisterDeviceNotificationW(HWindow, &dbh, DEVICE_NOTIFY_WINDOW_HANDLE);
    SeamLog(L"watch on");
}

void CViewerWindow::StopWatch()
{
    if (HWindow != NULL)
        KillTimer(HWindow, MD_RELOAD_TIMER);
    ReloadWait.Stop();
    CMdFileWatch* w = Watch;
    if (w == NULL)
        return;
    Watch = NULL;
    if (w->DevNotify != NULL)
        UnregisterDeviceNotification(w->DevNotify);
    if (w->Wait != NULL)
        UnregisterWaitEx(w->Wait, INVALID_HANDLE_VALUE); // waits for a running callback
    if (w->Pending && !HasOverlappedIoCompleted(&w->Ov))
    {
        CancelIoEx(w->Dir, &w->Ov);
        DWORD n = 0;
        GetOverlappedResult(w->Dir, &w->Ov, &n, TRUE); // the buffer is free only after this
    }
    if (w->Dir != INVALID_HANDLE_VALUE)
        CloseHandle(w->Dir);
    if (w->Event != NULL)
        CloseHandle(w->Event);
    delete w;
    SeamLog(L"watch off");
}

void CViewerWindow::OnWatchSignaled()
{
    CMdFileWatch* w = Watch;
    if (w == NULL || !w->Pending || !HasOverlappedIoCompleted(&w->Ov))
        return; // a message of a stopped watch, or nothing completed yet
    DWORD n = 0;
    BOOL ok = GetOverlappedResult(w->Dir, &w->Ov, &n, FALSE);
    w->Pending = false;
    bool changed = false;
    bool stop = false;
    if (!ok)
    {
        // the folder went away or the watch broke: the file may be gone too - one read decides
        changed = true;
        stop = true;
    }
    else if (n == 0)
        changed = true; // the records did not fit (overflow): maybe the open file
    else
    {
        const BYTE* p = (const BYTE*)w->Buf;
        const BYTE* end = p + (n < sizeof(w->Buf) ? n : sizeof(w->Buf));
        while (!changed && p + sizeof(FILE_NOTIFY_INFORMATION) <= end)
        {
            const FILE_NOTIFY_INFORMATION* fni = (const FILE_NOTIFY_INFORMATION*)p;
            size_t chars = fni->FileNameLength / sizeof(WCHAR);
            if ((const BYTE*)fni->FileName + chars * sizeof(WCHAR) > end)
                break;
            std::wstring nm(fni->FileName, chars);
            char* u8 = SplWToU8Alloc(nm.c_str());
            if (u8 != NULL)
            {
                int len = (int)strlen(u8);
                // every action counts: written, created, removed, renamed onto (an editor's save
                // by rename) or away - a removed file is reported by the read after the retries
                if (SalNameOrderEqualCI(u8, len, w->NameU8.c_str(), (int)w->NameU8.size()) ||
                    (!w->ShortNameU8.empty() &&
                     SalNameOrderEqualCI(u8, len, w->ShortNameU8.c_str(), (int)w->ShortNameU8.size())))
                    changed = true;
                free(u8);
            }
            if (fni->NextEntryOffset == 0)
                break;
            p += fni->NextEntryOffset;
        }
    }
    if (!stop && !MdWatchIssue(w))
        stop = true;
    if (stop)
    {
        SeamLog(L"watch broke");
        StopWatch();
    }
    if (changed)
    {
        // also after a broken watch: the read and its retries run on the window's timer, not on
        // the watch (the next F5 that succeeds starts a new watch)
        SeamLog(L"change");
        DoReloadWait(ReloadWait.Changed());
    }
}

void CViewerWindow::Regenerate(const std::wstring& fragment)
{
    RebuildHtml();
    ShowDocument(fragment);
}

void CViewerWindow::RenderDocument()
{
    std::vector<BYTE> bytes;
    bool tooLarge = false;
    DWORD err = NO_ERROR;
    // feature 430: the read is ReadSource, shared with View > Refresh and Automatic refresh
    bool loaded = ReadSource(bytes, tooLarge, err);

    if (loaded && tooLarge)
    {
        // too large to render as Markdown: the raw source instead (ReadSource capped it at 64 MB)
        Encoding = MdDetectDecode(bytes.data(), bytes.size(), DecodedText);
        SourceMode = true;
        RefreshSchemeChecks();
        Regenerate();
        return;
    }

    if (!loaded)
    {
        DecodedText = L"# Cannot open\n\nThe file could not be opened.";
        Regenerate();
        return;
    }

    Encoding = MdDetectDecode(bytes.data(), bytes.size(), DecodedText);
    if (Encoding == MDENC_BINARY)
    {
        // CanViewFile already declines binary (cascades to the text viewer); this
        // is a belt-and-suspenders placeholder if we are reached anyway.
        DecodedText = L"# Not a text file\n\nThis file does not appear to be text.";
        SourceMode = false;
    }
    Regenerate();
}

void CViewerWindow::SetZoom(int pct)
{
    if (pct < 50)
        pct = 50;
    if (pct > 300)
        pct = 300;
    g_zoom = pct;
    if (Web != NULL)
        Web->SetZoomPercent(g_zoom);
    UpdateTitle();
}

void CViewerWindow::SelectScheme(int idx)
{
    if (idx < 0 || idx >= MdThemeCount)
        return;
    lstrcpynA(g_scheme, MdThemes[idx].id, sizeof(g_scheme));
    if (MdThemes[idx].dark)
        lstrcpynA(g_schemeDark, MdThemes[idx].id, sizeof(g_schemeDark));
    else
        lstrcpynA(g_schemeLight, MdThemes[idx].id, sizeof(g_schemeLight));
    RefreshSchemeChecks();
    Regenerate();
}

void CViewerWindow::CycleScheme(int dir)
{
    const MdTheme* t = MdThemeById(g_scheme);
    int idx = t ? MdThemeIndex(t) : 0;
    idx = (idx + dir + MdThemeCount) % MdThemeCount;
    SelectScheme(idx);
}

// feature 314: View > Page Width. The page is rebuilt exactly as for a scheme
// change (since feature 430 the rebuild keeps the scroll offset), so choosing the
// level already in use is not rebuilt - but it is still the user's last choice for
// the windows opened next (review 1: another window may have stored a different
// level meanwhile).
void CViewerWindow::SelectPageWidth(int level)
{
    if (level < 0 || level >= MDPW_COUNT)
        return;
    g_pageWidth = level; // stored with the configuration; used by windows opened next
    if (level == PageWidth)
        return;
    PageWidth = level;
    RefreshSchemeChecks();
    Regenerate();
}

void CViewerWindow::DoFind(BOOL forward, BOOL prompt)
{
    bool newPage = false; // feature 430: Html was rebuilt - the next navigation is a new page
    if (prompt || FindText[0] == 0)
    {
        CSalUiTemplate dlg(HLanguage, IDD_FIND, HWindow); // feature 570: the text size of Windows
        if (DialogBoxIndirectParamW(HLanguage, dlg.Get(), HWindow, FindDlgProc,
                                    (LPARAM)FindText) != IDOK)
            return;
        if (FindText[0] == 0)
            return;
        // Regenerate with <mark>s for the (new) term and re-serve it. The
        // version bump makes the single Navigate below a full reload carrying
        // the new marks (fixes the v021 double-navigation race).
        FindIndex = -1;
        RebuildHtml();
        if (Web != NULL)
            DocVersion++;
        newPage = true;
        // reload to clear any previous term's highlights; feature 430: the offset is kept
        if (Html.matchCount <= 0 && Web != NULL && Web->IsReady())
            NavigateKept(std::wstring());
    }
    if (Html.matchCount <= 0)
    {
        SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_NOT_FOUND), LoadStrU8(IDS_WINDOW_TITLE),
                                         MB_OK | MB_ICONINFORMATION);
        return;
    }
    FindIndex += forward ? 1 : -1;
    if (FindIndex < 0)
        FindIndex = Html.matchCount - 1;
    if (FindIndex >= Html.matchCount)
        FindIndex = 0;
    if (Web != NULL && Web->IsReady())
    {
        std::wstring frag = L"mdfind-" + std::to_wstring(FindIndex);
        if (newPage)
            NavigateKept(frag); // a new page that jumps to its match (feature 430: no offset over it)
        else
            Web->Navigate(DocVersion, frag); // the SAME version: a same-document scroll
        Web->Focus();
    }
}

void CViewerWindow::EngineFailed()
{
    // The missing-runtime case is handled up front in ViewFile on the main
    // thread; if we reach here the controller failed to initialize despite the
    // runtime being present. We cannot safely open the internal text viewer from
    // this worker thread (ViewFileInPluginViewer is main-thread-only), so report
    // and close.
    SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_ENGINE_UNAVAILABLE),
                                     LoadStrU8(IDS_WINDOW_TITLE), MB_OK | MB_ICONWARNING);
    DestroyWindow(HWindow);
}

// Handles a cancelled navigation (link click) routed from the WebView2 host.
// Feature 408: the "Copied" notice - a native tracking tooltip at the bottom right of
// the viewer, showing what was copied. Native on purpose (review 1, M1): the page's
// own CSS can restyle or hide anything in the page, including the copy control, so a
// confirmation inside the page could be suppressed and a click on what looks like
// an ordinary link could fill the clipboard silently. No navigation either, so the
// keyboard focus stays on the control (review 1, S1).
#define MD_COPYTIP_TIMER 4080
#define MD_COPYTIP_MS 2500

void CViewerWindow::ShowCopyNotice(const std::wstring& text)
{
    if (CopyTip == NULL)
    {
        CopyTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                                  CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, HWindow, NULL,
                                  DLLInstance, NULL);
        if (CopyTip == NULL)
            return;
        SendMessageW(CopyTip, WM_SETFONT, (WPARAM)SalUiStatusFont((int)GetDpiForWindow(HWindow)), FALSE); // feature 570
        TOOLINFOW ti = {};
        ti.cbSize = TTTOOLINFOW_V2_SIZE; // valid for every common-controls version
        ti.uFlags = TTF_TRACK | TTF_ABSOLUTE;
        ti.hwnd = HWindow;
        ti.uId = 1;
        ti.lpszText = (LPWSTR)L"";
        SendMessageW(CopyTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
        SendMessageW(CopyTip, TTM_SETMAXTIPWIDTH, 0, 480); // multi-line: "Copied" + the line
    }
    TOOLINFOW ti = {};
    ti.cbSize = TTTOOLINFOW_V2_SIZE; // valid for every common-controls version
    ti.hwnd = HWindow;
    ti.uId = 1;
    ti.lpszText = (LPWSTR)text.c_str();
    SendMessageW(CopyTip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
    // bottom right of the client area, inside it
    RECT rc;
    GetClientRect(HWindow, &rc);
    POINT br = {rc.right, rc.bottom};
    ClientToScreen(HWindow, &br);
    int margin = MulDiv(24, GetDpiForWindow(HWindow), 96);
    // the bubble's size is only known once it is shown (TTM_GETBUBBLESIZE gave a stale
    // size on the first copy - measured): show it, read its real size, then place it
    SendMessageW(CopyTip, TTM_TRACKPOSITION, 0, MAKELPARAM(br.x - margin, br.y - margin));
    SendMessageW(CopyTip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti);
    RECT tr;
    if (GetWindowRect(CopyTip, &tr))
    {
        int w = tr.right - tr.left, h = tr.bottom - tr.top;
        int x = br.x - w - margin, y = br.y - h - margin;
        // review 2 (N2): a viewer partly off the screen still shows its notice - keep it
        // inside the work area of the viewer's monitor
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(MonitorFromWindow(HWindow, MONITOR_DEFAULTTONEAREST), &mi))
        {
            x = max((int)mi.rcWork.left, min(x, (int)mi.rcWork.right - w));
            y = max((int)mi.rcWork.top, min(y, (int)mi.rcWork.bottom - h));
        }
        SendMessageW(CopyTip, TTM_TRACKPOSITION, 0, MAKELPARAM((WORD)(short)x, (WORD)(short)y));
    }
    SetTimer(HWindow, MD_COPYTIP_TIMER, MD_COPYTIP_MS, NULL);
}

void CViewerWindow::HideCopyNotice()
{
    KillTimer(HWindow, MD_COPYTIP_TIMER);
    if (CopyTip != NULL)
    {
        TOOLINFOW ti = {};
        ti.cbSize = TTTOOLINFOW_V2_SIZE; // valid for every common-controls version
        ti.hwnd = HWindow;
        ti.uId = 1;
        SendMessageW(CopyTip, TTM_TRACKACTIVATE, FALSE, (LPARAM)&ti);
    }
}

// Feature 408: copies code block 'index' of the page shown (the control the user
// activated) and, when that worked, shows the native "Copied" notice with the first
// line of what was copied.
void CViewerWindow::CopyCodeBlock(size_t index)
{
    if (index >= Html.codeBlocks.size())
        return;
    std::wstring text = MdCodeClipboardText(Html.codeBlocks[index]);
    if (text.size() > (size_t)INT_MAX)
        return; // cannot be passed with an explicit length; never copy a part of it
    BOOL ok = FALSE;
#ifdef _DEBUG
    // Probe seam (specs/408-mdview-code-copy/contracts/probe-seam.md): the hidden
    // desktop shares the user's clipboard, so a probe gets the text in a file instead.
    wchar_t seam[MAX_PATH];
    DWORD sl = GetEnvironmentVariableW(L"TC_MDVIEW_PROBE_COPY_LOG", seam, _countof(seam));
    if (sl > 0 && sl < _countof(seam))
    {
        std::string u8 = WToUtf8Str(text);
        // plain path: the log of a test in a debug build
        HANDLE h = CreateFileW(seam, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE)
        {
            DWORD wr = 0;
            ok = (u8.empty() || WriteFile(h, u8.data(), (DWORD)u8.size(), &wr, NULL)) && wr == (DWORD)u8.size();
            CloseHandle(h);
        }
    }
    else
#endif
        // explicit length: a block may hold characters a NUL-terminated copy would cut
        ok = SalamanderGeneral->CopyTextToClipboardW(text.c_str(), (int)text.size(), FALSE, HWindow);
    if (!ok)
        return; // no notice for a copy that did not happen (FR-005)
    std::wstring notice = MdCopyNoticeText(SalamanderGeneral->LoadStrW(HLanguage, IDS_CODE_COPIED), text, 60, 3);
#ifdef _DEBUG
    if (sl > 0 && sl < _countof(seam))
    {
        // the seam's second file: the notice text (the probe cannot read a tooltip's text)
        std::wstring nf = std::wstring(seam) + L".notice";
        std::string u8 = WToUtf8Str(notice);
        // plain path: the log of a test in a debug build
        HANDLE h = CreateFileW(nf.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE)
        {
            DWORD wr = 0;
            WriteFile(h, u8.data(), (DWORD)u8.size(), &wr, NULL);
            CloseHandle(h);
        }
    }
#endif
    ShowCopyNotice(notice);
}

void CViewerWindow::ActivateLink(const std::wstring& uri)
{
    // Feature 408 first: a copy address is never handled as a link. Only an exact
    // address of the page shown copies; any other address of the family (a link the
    // document wrote itself, a page being replaced) does nothing at all.
    size_t copyIndex = 0;
    switch (MdParseCopyLink(uri, CopyBase, Html.codeBlocks.size(), &copyIndex))
    {
    case MDCOPY_OK:
        CopyCodeBlock(copyIndex);
        return;
    case MDCOPY_REFUSED:
        return;
    default:
        break; // not a copy address: the link rules below
    }

    const std::wstring host = L"https://mdview.invalid/";
    if (uri.compare(0, host.size(), host) == 0)
    {
        // relative link inside the document
        std::wstring rel = uri.substr(host.size());
        size_t hash = rel.find(L'#');
        if (hash != std::wstring::npos)
            rel = rel.substr(0, hash);
        size_t q = rel.find(L'?');
        if (q != std::wstring::npos)
            rel = rel.substr(0, q);
        if (rel.empty() || rel == L"doc.html")
            return; // our own document
        rel = UriDecode(rel);

        std::wstring lower = rel;
        for (wchar_t& ch : lower)
            ch = (wchar_t)towlower(ch);
        bool isMd = (lower.size() > 3 && lower.substr(lower.size() - 3) == L".md") ||
                    (lower.size() > 9 && lower.substr(lower.size() - 9) == L".markdown");
        for (wchar_t& ch : rel)
            if (ch == L'/')
                ch = L'\\';
        if (isMd && !DocDir.empty() && rel.find(L':') == std::wstring::npos && rel.compare(0, 2, L"\\\\") != 0)
        {
            std::wstring full = DocDir;
            if (!full.empty() && full.back() != L'\\')
                full += L'\\';
            full += rel;
            char* u8 = SplWToU8Alloc(full.c_str());
            if (u8 != NULL)
            {
                SpawnViewer(u8, -1, -1, FALSE, NULL, NULL);
                free(u8);
            }
            return;
        }
        // other local target: show the resolved path only (never launched)
        std::wstring full = DocDir;
        if (!full.empty() && full.back() != L'\\')
            full += L'\\';
        full += rel;
        std::wstring msg = full + L"\n\n";
        char* u8 = SplWToU8Alloc(msg.c_str());
        SalamanderGeneral->SalMessageBox(HWindow, u8 ? u8 : LoadStrU8(IDS_LINK_BLOCKED),
                                         LoadStrU8(IDS_WINDOW_TITLE), MB_OK | MB_ICONINFORMATION);
        if (u8)
            free(u8);
        return;
    }

    // absolute scheme: allowlist http/https/mailto only (no ftp; FR-034)
    std::wstring scheme;
    size_t colon = uri.find(L':');
    if (colon != std::wstring::npos && colon > 0)
    {
        scheme = uri.substr(0, colon);
        for (wchar_t& ch : scheme)
            ch = (wchar_t)towlower(ch);
    }
    if (scheme == L"http" || scheme == L"https" || scheme == L"mailto")
    {
#ifdef _DEBUG
        // probe seam (feature 408, review 3): a probe must see that nothing reached the
        // shell - a browser would start in another process, invisible to its window checks
        wchar_t seam[MAX_PATH];
        DWORD sl = GetEnvironmentVariableW(L"TC_MDVIEW_PROBE_COPY_LOG", seam, _countof(seam));
        if (sl > 0 && sl < _countof(seam))
        {
            std::wstring sf = std::wstring(seam) + L".shell";
            std::string u8 = WToUtf8Str(uri);
            // plain path: the log of a test in a debug build
            HANDLE h = CreateFileW(sf.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h != INVALID_HANDLE_VALUE)
            {
                DWORD wr = 0;
                WriteFile(h, u8.data(), (DWORD)u8.size(), &wr, NULL);
                CloseHandle(h);
            }
            return;
        }
#endif
        // plain path: a web or mail address, never a file
        ShellExecuteW(HWindow, L"open", uri.c_str(), NULL, NULL, SW_SHOWNORMAL);
    }
    else
        SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_LINK_BLOCKED),
                                         LoadStrU8(IDS_WINDOW_TITLE), MB_OK | MB_ICONWARNING);
}

void CViewerWindow::OpenViewedFile(const char* name, BOOL setLock)
{
    if (setLock && Lock != NULL)
    {
        SetEvent(Lock);
        Lock = NULL;
    }
    free(Name);
    Name = _strdup(name);

    WCHAR* wp = SplU8ToWAlloc(name);
    if (wp != NULL)
    {
        FilePathW = wp;
        std::wstring d = wp;
        size_t slash = d.find_last_of(L"\\/");
        DocDir = (slash != std::wstring::npos) ? d.substr(0, slash) : L"";
        free(wp);
    }
    StopWatch(); // feature 430: another file - its own watch
    RenderDocument();
    UpdateWatch();
}

LRESULT CViewerWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_CREATE:
    {
        // first-paint background: the shared class brush is white; the brush
        // must exist before ShowWindow so no white frame is ever visible
        Theme = EffectiveTheme();
        BgBrush = CreateSolidBrush(Theme->docBg);

        // app-theme snapshot: menus follow the theme active at creation
        // (reopen adopts, 036 convention)
        DarkMenus = SalamanderGeneral->IsDarkThemeActive() != FALSE;
        BuildMenu();
        ViewerWindowQueue.Add(new CWindowQueueItem(HWindow));
        // feature 088 (interface 107): a viewer window holds nothing to lose - it may be closed
        // without a question when an installer closes the program (see Release)
        SalamanderGeneral->SetWindowClosesUnattended(HWindow, TRUE);

        if (!CTcWebHost::RuntimeAvailable())
        {
            // defer the fatal path until after OpenViewedFile set Name (so OpenAsText works)
            PostMessage(HWindow, WM_APP + 1, 0, 0);
            break;
        }
        Web = new CTcWebHost();
        // The interceptor reads this window's Html member directly; its address
        // is what MdConfigureHost keeps, so regenerating the document needs no
        // further call into the host (feature 081).
        TcWebHostConfig cfg;
        MdConfigureHost(cfg, &Html);

        CTcWebHost::Callbacks cb;
        cb.OnReady = [this]()
        {
            if (RenderPending)
            {
                RenderPending = false;
                DocVersion++;
                Web->SetZoomPercent(g_zoom);
                NavigateKept(std::wstring()); // feature 430: no page yet - navigates at once
            }
        };
        cb.OnNavigationCompleted = [this](bool latest, bool success) // feature 430
        { OnNavigationCompleted(latest, success); };
        cb.OnActivateLink = [this](const std::wstring& uri)
        { ActivateLink(uri); };
        cb.OnInitFailed = [this]()
        { PostMessage(HWindow, WM_APP + 1, 0, 0); };
        cb.OnProcessFailed = [this]()
        { PostMessage(HWindow, WM_APP + 1, 0, 0); };
        // feature 497: the host reloads the page after its renderer failed. A read of the offset
        // the dead renderer never answers must not leave the scroll-keep sequence waiting for it -
        // every later rebuild would wait too; the reloaded page is a newly opened one (no offset).
        cb.OnPageReloading = [this]()
        { ScrollKeep.Reset(); };
        cb.OnZoomChanged = [this](int pct)
        { g_zoom = pct; UpdateTitle(); };
        Web->Create(HWindow, TcWebUserDataFolder(), cfg, cb);
        Web->SetBackgroundColor(Theme->docBg); // applied when the controller is ready
        break;
    }

    case WM_APP + 1: // engine unavailable / failed -> fall back to text viewer
        EngineFailed();
        return 0;

    case WM_ERASEBKGND:
        if (BgBrush != NULL)
        {
            RECT r;
            GetClientRect(HWindow, &r);
            FillRect((HDC)wParam, &r, BgBrush);
            return 1;
        }
        break;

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
            // owner-drawn items lose automatic '&' mnemonic matching
            LRESULT r = DarkMenuHandleMenuChar(HWindow, (HMENU)lParam, wParam);
            if (HIWORD(r) != MNC_IGNORE)
                return r;
        }
        break;

    case WM_SIZE:
    {
        if (Web != NULL)
        {
            RECT r;
            GetClientRect(HWindow, &r);
            Web->Resize(r.right, r.bottom);
        }
        break;
    }

    case WM_SETTINGCHANGE: // feature 570: the text size of Windows changed while the window is open
        if (DarkMenus)
        {
            DarkMenuRemeasure(GetMenu(HWindow));
            DrawMenuBar(HWindow);
        }
        break;

    case WM_DPICHANGED:
        // feature 424: the window is per-monitor aware - take the size Windows suggests for the
        // new DPI (WM_SIZE resizes the page; the copy notice measures its DPI when shown)
        if (DarkMenus)
        {
            DarkMenuRemeasure(GetMenu(HWindow)); // the dark menu at the new DPI
            DrawMenuBar(HWindow);
        }
        TcWebApplyDpiChanged(HWindow, lParam);
        return 0;

    case WM_SETFOCUS:
        // forward frame focus into the WebView2 content so keyboard scrolling
        // (arrows / PgUp / PgDn) works without a mouse click
        if (Web != NULL && Web->IsReady())
            Web->Focus();
        return 0;

    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        if (id >= CM_SCHEME_FIRST && id < CM_SCHEME_FIRST + MdThemeCount)
        {
            SelectScheme(id - CM_SCHEME_FIRST);
            return 0;
        }
        if (id >= CM_VIEW_WIDTH_FIRST && id < CM_VIEW_WIDTH_FIRST + MDPW_COUNT)
        {
            SelectPageWidth(id - CM_VIEW_WIDTH_FIRST);
            return 0;
        }
        switch (id)
        {
        case CM_FILE_CLOSE:
            DestroyWindow(HWindow);
            return 0;
        case CM_FILE_OPENTEXT: // "View Source" toggle (Ctrl+U)
            SourceMode = !SourceMode;
            FindIndex = -1;
            RefreshSchemeChecks();
            Regenerate();
            return 0;
        case CM_EDIT_FIND:
            DoFind(TRUE, TRUE);
            return 0;
        case CM_EDIT_FINDNEXT:
            DoFind(TRUE, FALSE);
            return 0;
        case CM_EDIT_FINDPREV:
            DoFind(FALSE, FALSE);
            return 0;
        case CM_VIEW_FOLLOWSYS:
            g_followSys = !g_followSys;
            RefreshSchemeChecks();
            Regenerate();
            return 0;
        case CM_VIEW_REMOTEIMG:
            RemoteAllowed = !RemoteAllowed;
            RefreshSchemeChecks();
            Regenerate();
            return 0;
        case CM_VIEW_ZOOMIN:
            SetZoom(g_zoom + 10);
            return 0;
        case CM_VIEW_ZOOMOUT:
            SetZoom(g_zoom - 10);
            return 0;
        case CM_VIEW_ZOOMRESET:
            SetZoom(100);
            return 0;
        case CM_SCHEME_NEXT:
            CycleScheme(1);
            return 0;
        case CM_SCHEME_PREV:
            CycleScheme(-1);
            return 0;
        case CM_HELP_ABOUT:
            OnAbout(HWindow);
            return 0;
        case CM_VIEW_REFRESH: // feature 430: F5
            Reload(false);
            return 0;
        case CM_VIEW_AUTOREFRESH: // feature 430: one global setting, every window follows
            SetAutoRefresh(!g_autoRefresh);
            return 0;
        }
        break;
    }

    case WM_USER_VIEWERCFGCHNG:
        RefreshSchemeChecks();
        Regenerate();
        return 0;

    case WM_USER_AUTOREFRESHCHNG: // feature 430: g_autoRefresh changed (this or another window, Configuration)
        RefreshSchemeChecks();
        UpdateWatch();
        return 0;

    case WM_MD_WATCH: // feature 430: the watch's read completed
        OnWatchSignaled();
        return 0;

    case WM_DEVICECHANGE: // feature 430 (review 1): the watched folder's drive is to be removed
        if ((wParam == DBT_DEVICEQUERYREMOVE || wParam == DBT_DEVICEREMOVEPENDING ||
             wParam == DBT_DEVICEREMOVECOMPLETE) &&
            lParam != 0 && Watch != NULL &&
            ((DEV_BROADCAST_HDR*)lParam)->dbch_devicetype == DBT_DEVTYP_HANDLE &&
            ((DEV_BROADCAST_HANDLE*)lParam)->dbch_handle == Watch->Dir)
        {
            SeamLog(L"watch released for a drive removal");
            StopWatch(); // the menu stays checked; F5 or the option starts a new watch
            return TRUE;  // the removal may go on
        }
        break;

    case WM_TIMER:
        if (wParam == MD_COPYTIP_TIMER) // feature 408: the "Copied" notice ends
        {
            HideCopyNotice();
            return 0;
        }
        if (wParam == MD_RELOAD_TIMER) // feature 430: one-shot - 300 ms after the last change
        {
            KillTimer(HWindow, MD_RELOAD_TIMER);
            DoReloadWait(ReloadWait.TimerFired());
            return 0;
        }
        break;

    case WM_DESTROY:
    {
        StopWatch(); // feature 430: before the window goes - nothing of it runs afterwards
        HideCopyNotice(); // feature 408
        if (CopyTip != NULL)
        {
            DestroyWindow(CopyTip);
            CopyTip = NULL;
        }
        if (g_savePos)
        {
            g_wndPlacement.length = sizeof(WINDOWPLACEMENT);
            GetWindowPlacement(HWindow, &g_wndPlacement);
        }
        if (DarkMenus)
            DarkMenuRelease(GetMenu(HWindow)); // free owner-draw paint data
        if (Web != NULL)
            Web->Destroy();
        ViewerWindowQueue.Remove(HWindow);
        PostQuitMessage(0);
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

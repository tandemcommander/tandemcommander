// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "toolbar.h"
#include "svg.h"

//*****************************************************************************
//
// Functions of user32.dll and shcore.dll the core's _WIN32_WINNT does not declare. Windows 10 1703 and
// newer have all of them; without them the program stays system aware as before.
//

typedef HANDLE(WINAPI* FSetThreadDpiAwarenessContext)(HANDLE);
typedef HANDLE(WINAPI* FGetThreadDpiAwarenessContext)();
typedef int(WINAPI* FGetAwarenessFromDpiAwarenessContext)(HANDLE);
typedef UINT(WINAPI* FGetDpiForWindow)(HWND);
typedef UINT(WINAPI* FGetDpiForSystem)();
typedef int(WINAPI* FGetSystemMetricsForDpi)(int, UINT);
typedef BOOL(WINAPI* FSystemParametersInfoForDpi)(UINT, UINT, PVOID, UINT, UINT);
typedef BOOL(WINAPI* FSetDialogDpiChangeBehavior)(HWND, int, int);
typedef HRESULT(WINAPI* FGetDpiForMonitor)(HMONITOR, int, UINT*, UINT*);

#define SALDPI_CONTEXT_SYSTEM ((HANDLE)(INT_PTR)-2)         // DPI_AWARENESS_CONTEXT_SYSTEM_AWARE
#define SALDPI_CONTEXT_PER_MONITOR_V2 ((HANDLE)(INT_PTR)-4) // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define SALDPI_AWARENESS_PER_MONITOR 2                      // DPI_AWARENESS_PER_MONITOR_AWARE
#define SALDPI_DDC_DISABLE_ALL 1                            // DDC_DISABLE_ALL

static struct CSalDpiApi
{
    BOOL Usable; // the program's threads are per-monitor aware
    FSetThreadDpiAwarenessContext SetContext;
    FGetThreadDpiAwarenessContext GetContext;
    FGetAwarenessFromDpiAwarenessContext GetAwareness;
    FGetDpiForWindow DpiForWindow;
    FGetDpiForSystem DpiForSystem;
    FGetSystemMetricsForDpi MetricsForDpi;
    FSystemParametersInfoForDpi ParametersForDpi;
    FSetDialogDpiChangeBehavior DialogBehavior;
} Api = {0};

static int BaseDpi = 0;                 // see SalDpiBase
static thread_local int ThreadDpi = 0;  // see SalDpiSetThreadDpi

static CRITICAL_SECTION SetsLock;       // guards the list of sets and their building
static BOOL SetsLockReady = FALSE;
static CSalDpiGfx* volatile Sets = NULL;

static int DpiFromScreenDC()
{
    HDC dc = GetDC(NULL);
    int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(NULL, dc);
    return dpi > 0 ? dpi : 96;
}

void SalDpiInit()
{
    if (SetsLockReady)
        return;
    InitializeCriticalSection(&SetsLock);
    SetsLockReady = TRUE;

    HMODULE user = GetModuleHandleW(L"user32.dll");
    Api.SetContext = (FSetThreadDpiAwarenessContext)(void*)GetProcAddress(user, "SetThreadDpiAwarenessContext");
    Api.GetContext = (FGetThreadDpiAwarenessContext)(void*)GetProcAddress(user, "GetThreadDpiAwarenessContext");
    Api.GetAwareness = (FGetAwarenessFromDpiAwarenessContext)(void*)GetProcAddress(user, "GetAwarenessFromDpiAwarenessContext");
    Api.DpiForWindow = (FGetDpiForWindow)(void*)GetProcAddress(user, "GetDpiForWindow");
    Api.DpiForSystem = (FGetDpiForSystem)(void*)GetProcAddress(user, "GetDpiForSystem");
    Api.MetricsForDpi = (FGetSystemMetricsForDpi)(void*)GetProcAddress(user, "GetSystemMetricsForDpi");
    Api.ParametersForDpi = (FSystemParametersInfoForDpi)(void*)GetProcAddress(user, "SystemParametersInfoForDpi");
    Api.DialogBehavior = (FSetDialogDpiChangeBehavior)(void*)GetProcAddress(user, "SetDialogDpiChangeBehavior");
    Api.Usable = Api.SetContext != NULL && Api.GetContext != NULL && Api.GetAwareness != NULL &&
                 Api.DpiForWindow != NULL && Api.DpiForSystem != NULL && Api.MetricsForDpi != NULL &&
                 Api.ParametersForDpi != NULL && Api.DialogBehavior != NULL;

    BaseDpi = Api.Usable ? (int)Api.DpiForSystem() : DpiFromScreenDC();
    SystemDPI = BaseDpi;

    SalDpiEnterThread();

    if (Api.Usable)
    {
        // the primary monitor may have another scaling than the system had at the logon (a remote
        // session taken over from another display): the splash and the first dialogs open there
        HMODULE shcore = LoadLibraryExW(L"shcore.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (shcore != NULL)
        {
            FGetDpiForMonitor dpiForMonitor = (FGetDpiForMonitor)(void*)GetProcAddress(shcore, "GetDpiForMonitor");
            POINT origin = {0, 0};
            UINT x = 0, y = 0;
            if (dpiForMonitor != NULL &&
                dpiForMonitor(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), 0 /* MDT_EFFECTIVE_DPI */, &x, &y) == S_OK && x > 0)
            {
                SystemDPI = (int)x;
            }
            FreeLibrary(shcore);
        }
    }

#ifdef _DEBUG
    // probe seam (specs/536-per-monitor-dpi/probe): the program starts as if the primary monitor had this
    // DPI, so its window opens on "another" one
    char seam[10];
    DWORD len = GetEnvironmentVariableA("TC_PROBE_DPI_START", seam, sizeof(seam));
    if (len > 0 && len < sizeof(seam) && atoi(seam) >= 96)
        SystemDPI = atoi(seam);
#endif // _DEBUG
}

void SalDpiEnterThread()
{
    if (Api.Usable && Api.SetContext(SALDPI_CONTEXT_PER_MONITOR_V2) == NULL)
        TRACE_E("SalDpiEnterThread(): the thread stays system DPI aware.");
}

void SalDpiSetThreadDpi(int dpi)
{
    ThreadDpi = dpi;
}

int SalDpiGetThreadDpi()
{
    return ThreadDpi;
}

UINT SalDpiChildScaledMessage()
{
    static const UINT message = RegisterWindowMessageW(L"TandemCommanderDpiChildScaled");
    return message;
}

int SalDpiBase()
{
    return BaseDpi > 0 ? BaseDpi : 96;
}

int GetSystemDPI()
{
    if (ThreadDpi > 0)
        return ThreadDpi;
    if (SystemDPI == 0)
    {
        TRACE_E("GetSystemDPI() SystemDPI == 0!");
        return 96;
    }
    // a system-aware thread (a plug-in's) works in the system's scaling
    if (Api.Usable && Api.GetAwareness(Api.GetContext()) != SALDPI_AWARENESS_PER_MONITOR)
        return SalDpiBase();
    return SystemDPI;
}

int GetScaleForSystemDPI()
{
    return SalDpiIconScale(GetSystemDPI());
}

int SalDpiOfWindow(HWND hWindow)
{
    if (Api.Usable && hWindow != NULL)
    {
        int dpi = (int)Api.DpiForWindow(hWindow);
        if (dpi > 0)
            return dpi;
    }
    return GetSystemDPI();
}

int SalDpiSmallIconOfWindow(HWND hWindow)
{
    return 16 * SalDpiIconScale(SalDpiOfWindow(hWindow)) / 100;
}

int SalDpiMetric(int index)
{
    return Api.Usable ? Api.MetricsForDpi(index, GetSystemDPI()) : GetSystemMetrics(index);
}

// the sizes come from the wide structure of the DPI, everything else (the names) from the A one
static void TakeFontSize(LOGFONT* lf, const LOGFONTW& sized)
{
    lf->lfHeight = sized.lfHeight;
    lf->lfWidth = sized.lfWidth;
}

BOOL SalDpiGetNonClientMetrics(NONCLIENTMETRICS* ncm)
{
    ncm->cbSize = sizeof(NONCLIENTMETRICS);
    if (!SystemParametersInfo(SPI_GETNONCLIENTMETRICS, ncm->cbSize, ncm, 0))
        return FALSE;
    int dpi = GetSystemDPI();
    if (Api.Usable && dpi != SalDpiBase())
    {
        NONCLIENTMETRICSW sized;
        sized.cbSize = sizeof(sized);
        if (Api.ParametersForDpi(SPI_GETNONCLIENTMETRICS, sized.cbSize, &sized, 0, dpi))
        {
            TakeFontSize(&ncm->lfCaptionFont, sized.lfCaptionFont);
            TakeFontSize(&ncm->lfSmCaptionFont, sized.lfSmCaptionFont);
            TakeFontSize(&ncm->lfMenuFont, sized.lfMenuFont);
            TakeFontSize(&ncm->lfStatusFont, sized.lfStatusFont);
            TakeFontSize(&ncm->lfMessageFont, sized.lfMessageFont);
        }
    }
    SalUiLimitMetrics(ncm, dpi); // feature 570: the text size of Windows up to 150 %
    return TRUE;
}

BOOL SalDpiGetIconTitleFont(LOGFONT* lf)
{
    if (!SystemParametersInfo(SPI_GETICONTITLELOGFONT, sizeof(LOGFONT), lf, 0))
        return FALSE;
    int dpi = GetSystemDPI();
    LOGFONTW sized;
    if (Api.Usable && dpi != SalDpiBase() &&
        Api.ParametersForDpi(SPI_GETICONTITLELOGFONT, sizeof(sized), &sized, 0, dpi))
    {
        TakeFontSize(lf, sized);
    }
    lf->lfHeight = SalUiHeight(lf->lfHeight, dpi); // feature 570
    return TRUE;
}

void SalDpiScaleStoredFont(LOGFONT* lf)
{
    int dpi = GetSystemDPI();
    lf->lfHeight = SalDpiScaleFontHeight(lf->lfHeight, SalDpiBase(), dpi);
    lf->lfWidth = SalDpiScaleLength(lf->lfWidth, SalDpiBase(), dpi);
}

RECT SalDpiRectToSystem(const RECT& r)
{
    if (!Api.Usable || Api.GetAwareness(Api.GetContext()) != SALDPI_AWARENESS_PER_MONITOR)
        return r;
    HMONITOR monitor = MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST);
    MONITORINFO here, system;
    here.cbSize = system.cbSize = sizeof(MONITORINFO);
    if (!GetMonitorInfo(monitor, &here))
        return r;
    HANDLE old = Api.SetContext(SALDPI_CONTEXT_SYSTEM);
    BOOL ok = GetMonitorInfo(monitor, &system);
    if (old != NULL)
        Api.SetContext(old);
    return ok ? SalDpiMapRect(r, here.rcMonitor, system.rcMonitor) : r;
}

void SalDpiSetWindowPlacement(HWND hWindow, const WINDOWPLACEMENT* wp)
{
    int before = SalDpiOfWindow(hWindow);
    SetWindowPlacement(hWindow, wp);
    if (SalDpiOfWindow(hWindow) != before)
        SetWindowPlacement(hWindow, wp);
}

//*****************************************************************************
//
// Dialogs with their own layout
//

void SalDpiOwnDialogScaling(HWND hDlg)
{
    if (Api.Usable)
        Api.DialogBehavior(hDlg, SALDPI_DDC_DISABLE_ALL, SALDPI_DDC_DISABLE_ALL);
}

CSalDpiFonts::~CSalDpiFonts()
{
    if (Font != NULL)
        HANDLES(DeleteObject(Font));
}

void SalDpiScaleDialog(HWND hDlg, int from, int to, CSalDpiFonts* fonts)
{
    if (from <= 0 || to <= 0 || from == to)
        return;

    // a dialog keeps answering WM_GETFONT with the font of its template, so the last one made here counts
    HFONT oldFont = fonts->Font != NULL ? fonts->Font : (HFONT)SendMessage(hDlg, WM_GETFONT, 0, 0);
    HFONT newFont = NULL;
    LOGFONTW lf;
    if (oldFont != NULL && GetObjectW(oldFont, sizeof(lf), &lf) != 0)
    {
        lf.lfHeight = SalDpiScaleFontHeight(lf.lfHeight, from, to);
        lf.lfWidth = SalDpiScaleLength(lf.lfWidth, from, to);
        newFont = HANDLES(CreateFontIndirectW(&lf));
    }
    if (newFont != NULL)
        SendMessage(hDlg, WM_SETFONT, (WPARAM)newFont, FALSE);

    HWND child = GetWindow(hDlg, GW_CHILD);
    while (child != NULL)
    {
        RECT r;
        GetWindowRect(child, &r);
        // the closed combo box answers with its field only; its list keeps the height it has
        char className[50];
        if (GetClassNameA(child, className, _countof(className)) == 0)
            className[0] = 0;
        if (_stricmp(className, WC_COMBOBOXA) == 0)
        {
            RECT dropped;
            if (SendMessage(child, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&dropped) != 0 &&
                dropped.bottom - dropped.top > r.bottom - r.top)
            {
                r.bottom = r.top + (dropped.bottom - dropped.top);
            }
        }
        MapWindowPoints(NULL, hDlg, (POINT*)&r, 2);
        RECT n = SalDpiScaleRect(r, from, to);
        if (newFont != NULL && (HFONT)SendMessage(child, WM_GETFONT, 0, 0) == oldFont)
            SendMessage(child, WM_SETFONT, (WPARAM)newFont, FALSE);
        SetWindowPos(child, NULL, n.left, n.top, n.right - n.left, n.bottom - n.top,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
        if (_stricmp(className, WC_LISTVIEWA) == 0)
            SalDpiScaleListColumns(child, from, to);
        if (SalDpiChildScaledMessage() != 0)
            SendMessage(child, SalDpiChildScaledMessage(), to, 0);
        child = GetWindow(child, GW_HWNDNEXT);
    }

    if (newFont != NULL)
    {
        if (fonts->Font != NULL)
            HANDLES(DeleteObject(fonts->Font));
        fonts->Font = newFont;
    }
}

void SalDpiScaleLengths(int from, int to, std::initializer_list<int*> lengths)
{
    for (int* length : lengths)
        *length = SalDpiScaleLength(*length, from, to);
}

void SalDpiScaleListColumns(HWND hListView, int from, int to)
{
    if (hListView == NULL || from == to)
        return;
    HWND header = ListView_GetHeader(hListView);
    int count = header != NULL ? Header_GetItemCount(header) : 0;
    for (int i = 0; i < count; i++)
        ListView_SetColumnWidth(hListView, i, SalDpiScaleLength(ListView_GetColumnWidth(hListView, i), from, to));
}

//*****************************************************************************
//
// Graphics sets
//

static void ReleaseSetFonts(CSalDpiGfx* set)
{
    HFONT* fonts[] = {&set->EnvFont_, &set->EnvFontUL_, &set->TooltipFont_};
    for (int i = 0; i < _countof(fonts); i++)
    {
        if (*fonts[i] != NULL)
        {
            HANDLES(DeleteObject(*fonts[i]));
            *fonts[i] = NULL;
        }
    }
}

// the calling thread's DPI is the set's
static BOOL BuildSetFonts(CSalDpiGfx* set)
{
    ReleaseSetFonts(set);

    LOGFONT lf;
    GetSystemGUIFont(&lf);
    set->EnvFont_ = HANDLES(CreateFontIndirect(&lf));
    lf.lfUnderline = TRUE; // the underlined variant
    set->EnvFontUL_ = HANDLES(CreateFontIndirect(&lf));

    NONCLIENTMETRICS ncm;
    SalDpiGetNonClientMetrics(&ncm);
    set->TooltipFont_ = HANDLES(CreateFontIndirect(&ncm.lfStatusFont));

    if (set->EnvFont_ == NULL || set->EnvFontUL_ == NULL || set->TooltipFont_ == NULL)
    {
        TRACE_E("Unable to create font.");
        return FALSE;
    }

    HDC dc = HANDLES(GetDC(NULL));
    HFONT oldFont = (HFONT)SelectObject(dc, set->EnvFont_);
    TEXTMETRIC tm;
    GetTextMetrics(dc, &tm);
    set->EnvFontCharHeight_ = tm.tmHeight;
    SIZE sz;
    GetTextExtentPoint32W(dc, L"...", 3, &sz); // feature 464: the panels draw L"..."
    set->TextEllipsisWidthEnv_ = sz.cx;
    SelectObject(dc, oldFont);
    HANDLES(ReleaseDC(NULL, dc));
    return TRUE;
}

static void ReleaseSetImages(CSalDpiGfx* set)
{
    HIMAGELIST* lists[] = {&set->HFindSymbolsImageList_, &set->HMenuMarkImageList_,
                           &set->HGrayToolBarImageList_, &set->HHotToolBarImageList_};
    for (int i = 0; i < _countof(lists); i++)
    {
        if (*lists[i] != NULL)
        {
            ImageList_Destroy(*lists[i]);
            *lists[i] = NULL;
        }
    }
}

static void SetSetBkColor(CSalDpiGfx* set)
{
    COLORREF face = ThemeSysColor(COLOR_BTNFACE);
    if (set->HHotToolBarImageList_ != NULL)
        ImageList_SetBkColor(set->HHotToolBarImageList_, face);
    if (set->HGrayToolBarImageList_ != NULL)
        ImageList_SetBkColor(set->HGrayToolBarImageList_, face);
}

// the calling thread's DPI is the set's
static BOOL BuildSetImages(CSalDpiGfx* set)
{
    ReleaseSetImages(set);

    int iconSize = GetIconSizeForSystemDPI(ICONSIZE_16);

    set->HFindSymbolsImageList_ = ImageList_Create(iconSize, iconSize, ILC_MASK | GetImageListColorFlags(), 2, 0);
    if (set->HFindSymbolsImageList_ == NULL)
    {
        TRACE_E("Unable to create image list.");
        return FALSE;
    }
    ImageList_SetImageCount(set->HFindSymbolsImageList_, 2);
    HICON hIcon = SalLoadImage(4, 4, iconSize, iconSize, IconLRFlags); // symbolsDirectory
    if (hIcon != NULL)
    {
        ImageList_ReplaceIcon(set->HFindSymbolsImageList_, 0, hIcon);
        HANDLES(DestroyIcon(hIcon));
    }
    hIcon = SalLoadImage(2, 1, iconSize, iconSize, IconLRFlags); // symbolsNonAssociated
    if (hIcon != NULL)
    {
        ImageList_ReplaceIcon(set->HFindSymbolsImageList_, 1, hIcon);
        HANDLES(DestroyIcon(hIcon));
    }

    HBITMAP hMask, hGray, hColor;
    if (!CreateToolbarBitmaps(HInstance, IDB_MENU, RGB(255, 0, 255), ThemeSysColor(COLOR_BTNFACE),
                              hMask, hGray, hColor, FALSE, NULL, 0))
        return FALSE;
    set->HMenuMarkImageList_ = ImageList_Create(iconSize, iconSize, ILC_MASK | ILC_COLORDDB, 2, 1);
    ImageList_Add(set->HMenuMarkImageList_, hColor, hMask);
    HANDLES(DeleteObject(hMask));
    HANDLES(DeleteObject(hGray));
    HANDLES(DeleteObject(hColor));

    CSVGIcon* svgIcons;
    int svgIconsCount;
    GetSVGIconsMainToolbar(&svgIcons, &svgIconsCount);
    if (!CreateToolbarBitmaps(HInstance, Use256ColorsBitmap() ? IDB_TOOLBAR_256 : IDB_TOOLBAR_16,
                              RGB(255, 0, 255), ThemeSysColor(COLOR_BTNFACE),
                              hMask, hGray, hColor, TRUE, svgIcons, svgIconsCount))
        return FALSE;
    set->HHotToolBarImageList_ = ImageList_Create(iconSize, iconSize, ILC_MASK | ILC_COLORDDB, IDX_TB_COUNT, 1);
    set->HGrayToolBarImageList_ = ImageList_Create(iconSize, iconSize, ILC_MASK | ILC_COLORDDB, IDX_TB_COUNT, 1);
    ImageList_Add(set->HHotToolBarImageList_, hColor, hMask);
    ImageList_Add(set->HGrayToolBarImageList_, hGray, hMask);
    HANDLES(DeleteObject(hMask));
    HANDLES(DeleteObject(hGray));
    HANDLES(DeleteObject(hColor));
    if (set->HMenuMarkImageList_ == NULL || set->HHotToolBarImageList_ == NULL || set->HGrayToolBarImageList_ == NULL)
    {
        TRACE_E("Unable to create image list.");
        return FALSE;
    }
    SetSetBkColor(set);

    CSVGSprite* s = set->Sprites;
    s[sdsArrowRight].Load(IDV_ARROW_RIGHT, -1, -1, SVGSTATE_ENABLED | SVGSTATE_DISABLED);
    s[sdsArrowRightSmall].Load(IDV_ARROW_RIGHT, -1, (int)((double)iconSize / 2.5), SVGSTATE_ENABLED | SVGSTATE_DISABLED);
    s[sdsArrowMore].Load(IDV_ARROW_MORE, -1, -1, SVGSTATE_ENABLED | SVGSTATE_DISABLED);
    s[sdsArrowLess].Load(IDV_ARROW_LESS, -1, -1, SVGSTATE_ENABLED | SVGSTATE_DISABLED);
    // feature 416: Fluent 2's chevron, its disabled state in COLOR_GRAYTEXT (COLOR_BTNSHADOW was
    // invisible on the dark toolbar); Classic keeps today's triangle and colours
    if (GetActiveIconSet() == SAL_ICONSET_FLUENT)
        s[sdsArrowDropDown].Load(IDV_ARROW_DOWN_FLUENT, -1, -1, SVGSTATE_ENABLED | SVGSTATE_DISABLED, COLOR_GRAYTEXT);
    else
        s[sdsArrowDropDown].Load(IDV_ARROW_DOWN, -1, -1, SVGSTATE_ENABLED | SVGSTATE_DISABLED);
    return TRUE;
}

// the code inside runs with the DPI of a set
class CSetDpiScope
{
public:
    CSetDpiScope(int dpi)
    {
        Old = ThreadDpi;
        ThreadDpi = dpi;
    }
    ~CSetDpiScope() { ThreadDpi = Old; }

protected:
    int Old;
};

static CSalDpiGfx* FindSet(int dpi)
{
    CSalDpiGfx* set = Sets;
    while (set != NULL && set->Dpi != dpi)
        set = set->Next;
    return set;
}

CSalDpiGfx* SalDpiGfx()
{
    int dpi = GetSystemDPI();
    CSalDpiGfx* set = FindSet(dpi); // a set is linked complete and never leaves the list while the program runs
    if (set != NULL)
        return set;

    EnterCriticalSection(&SetsLock);
    set = FindSet(dpi);
    if (set == NULL)
    {
        set = new CSalDpiGfx;
        memset(set, 0, sizeof(*set));
        set->Dpi = dpi;
        set->Sprites = new CSVGSprite[sdsCount];
        CSetDpiScope scope(dpi);
        // the first set is made by InitializeConstGraphics, before colours and icon set are known: its
        // images come with InitializeGraphics
        BuildSetFonts(set);
        if (Sets != NULL)
            BuildSetImages(set);
        set->Next = Sets;
        MemoryBarrier();
        Sets = set;
    }
    LeaveCriticalSection(&SetsLock);
    return set;
}

BOOL SalDpiRebuildFonts()
{
    CSalDpiGfx* mine = SalDpiGfx();
    BOOL ret = TRUE;
    EnterCriticalSection(&SetsLock);
    for (CSalDpiGfx* set = Sets; set != NULL; set = set->Next)
    {
        CSetDpiScope scope(set->Dpi);
        if (!BuildSetFonts(set) && set == mine)
            ret = FALSE;
    }
    LeaveCriticalSection(&SetsLock);
    return ret;
}

BOOL SalDpiRebuildImages()
{
    CSalDpiGfx* mine = SalDpiGfx();
    BOOL ret = TRUE;
    EnterCriticalSection(&SetsLock);
    for (CSalDpiGfx* set = Sets; set != NULL; set = set->Next)
    {
        CSetDpiScope scope(set->Dpi);
        if (!BuildSetImages(set) && set == mine)
            ret = FALSE;
    }
    LeaveCriticalSection(&SetsLock);
    return ret;
}

void SalDpiUpdateImagesBkColor()
{
    EnterCriticalSection(&SetsLock);
    for (CSalDpiGfx* set = Sets; set != NULL; set = set->Next)
        SetSetBkColor(set);
    LeaveCriticalSection(&SetsLock);
}

void SalDpiReleaseGraphics()
{
    if (!SetsLockReady)
        return;
    EnterCriticalSection(&SetsLock);
    CSalDpiGfx* set = Sets;
    Sets = NULL;
    while (set != NULL)
    {
        CSalDpiGfx* next = set->Next;
        ReleaseSetFonts(set);
        ReleaseSetImages(set);
        delete[] set->Sprites;
        delete set;
        set = next;
    }
    LeaveCriticalSection(&SetsLock);
}

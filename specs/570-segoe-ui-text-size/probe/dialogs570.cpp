// Feature 570 probe: Windows itself creates every dialog template of the built program in every language, from the
// template the program would use (src/common/saluifont.h), and the result is measured: the font of every control, whether
// its text has room, whether the window fits the screen. The self-extractors go through saluistub.h.
//
//   dialogs570.exe <folder with .slg files, or a .exe / .slg file> [...]
//   environment: TC_PROBE_TEXT_SIZE = text size of Windows in percent (built with _DEBUG)
//
// Prints one line per finding and a summary; exit code 0 = no finding. Nothing is shown (the windows stay hidden), but run
// it on the hidden desktop as every probe. Build: see dialogs570.py.
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <map>
#include "../../../src/common/saluifont.h"
// The stubs ask Windows itself (they have no seam, a shipped file carries nothing for tests): here they ask this function.
static BOOL WINAPI StubParameters(UINT action, UINT param, PVOID data, UINT flags)
{
    BOOL ok = SystemParametersInfoA(action, param, data, flags);
    int percent = _wtoi(_wgetenv(L"TC_PROBE_TEXT_SIZE") != NULL ? _wgetenv(L"TC_PROBE_TEXT_SIZE") : L"100");
    if (ok && action == SPI_GETNONCLIENTMETRICS && percent >= 100)
        ((NONCLIENTMETRICSA*)data)->lfMessageFont.lfHeight = MulDiv(((NONCLIENTMETRICSA*)data)->lfMessageFont.lfHeight, percent, 100);
    return ok;
}
#define SystemParametersInfoA StubParameters
#include "../../../src/common/saluistub.h"
#undef SystemParametersInfoA
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static int Findings, Dialogs, Controls, Texts;
static std::map<int, int> Points;
static HWND Host;
struct CScreen { const char* Name; int W, H, Dpi; std::map<int, int> Points; int TooLarge; };
static CScreen Screens[] = {{"1366x768 100%", 1366, 728, 96}, {"1366x768 125%", 1366, 708, 120}, {"1920x1080 125%", 1920, 1020, 120}, {"1920x1080 150%", 1920, 1008, 144},
                            {"2560x1600 200%", 2560, 1504, 192}, {"3840x2160 300%", 3840, 2016, 288}, {"3840x2160 350%", 3840, 1992, 336}};

static void Finding(const std::wstring& where, const wchar_t* what)
{
    Findings++;
    char u[4000];
    WideCharToMultiByte(CP_UTF8, 0, (where + L": " + what).c_str(), -1, u, sizeof(u), NULL, NULL);
    puts(u);
}

static INT_PTR CALLBACK Proc(HWND, UINT, WPARAM, LPARAM) { return FALSE; }

struct CCheck { std::wstring Where; int Pixels; };

static BOOL CALLBACK Child(HWND h, LPARAM p)
{
    const CCheck* c = (const CCheck*)p;
    wchar_t cls[100], text[2000], what[2600];
    GetClassNameW(h, cls, 100);
    Controls++;
    HFONT font = (HFONT)SendMessageW(h, WM_GETFONT, 0, 0);
    LOGFONTW lf;
    if (font != NULL && GetObjectW(font, sizeof(lf), &lf) != 0 && (_wcsicmp(lf.lfFaceName, L"Segoe UI") != 0 || lf.lfHeight != -c->Pixels))
    {
        swprintf_s(what, L"control %d %s: font %s %d, expected Segoe UI %d", GetDlgCtrlID(h), cls, lf.lfFaceName, (int)lf.lfHeight, -c->Pixels);
        Finding(c->Where, what);
    }
    if (GetWindowTextW(h, text, 2000) == 0 || wcscmp(text, L"dummy") == 0 || font == NULL)
        return TRUE;
    DWORD style = GetWindowLongW(h, GWL_STYLE);
    RECT r, dlg;
    GetClientRect(GetParent(h), &dlg);
    GetWindowRect(h, &r);
    MapWindowPoints(NULL, GetParent(h), (POINT*)&r, 2);
    if (r.left >= dlg.right || r.top >= dlg.bottom)
        return TRUE; // parked outside the window: a control the program never shows
    GetClientRect(h, &r);
    int need = 0, extra = 0;
    UINT flags = DT_CALCRECT | DT_EXPANDTABS;
    bool wraps = false;
    if (_wcsicmp(cls, L"Static") == 0)
    {
        DWORD type = style & SS_TYPEMASK;
        if (type != SS_LEFT && type != SS_CENTER && type != SS_RIGHT && type != SS_SIMPLE && type != SS_LEFTNOWORDWRAP || (style & SS_ELLIPSISMASK))
            return TRUE;
        wraps = type == SS_LEFT || type == SS_CENTER || type == SS_RIGHT;
        if (style & SS_NOPREFIX)
            flags |= DT_NOPREFIX;
    }
    else if (_wcsicmp(cls, L"Button") == 0)
    {
        DWORD type = style & BS_TYPEMASK;
        if (type == BS_OWNERDRAW)
            return TRUE;
        wraps = (style & BS_MULTILINE) != 0;
        if (type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON || (style & BS_PUSHLIKE))
            extra = MulDiv(6, GetDpiForSystem(), 96);
        else if (type == BS_GROUPBOX)
            extra = MulDiv(16, GetDpiForSystem(), 96);
        else
            extra = MulDiv(16, GetDpiForSystem(), 96); // the mark (13) and the gap behind it
    }
    else
        return TRUE;
    Texts++;
    RECT t = {0, 0, wraps ? r.right - extra : 32000, 0};
    HDC dc = CreateCompatibleDC(NULL);
    HGDIOBJ old = SelectObject(dc, font);
    DrawTextW(dc, text, -1, &t, flags | (wraps ? DT_WORDBREAK : 0));
    SelectObject(dc, old);
    DeleteDC(dc);
    need = t.right + extra;
    if (need > r.right || t.bottom > r.bottom + 1)
    {
        swprintf_s(what, L"control %d %s: the text needs %d x %d, has %d x %d | %.120s", GetDlgCtrlID(h), cls, need, (int)t.bottom, (int)r.right, (int)r.bottom, text);
        Finding(c->Where, what);
    }
    return TRUE;
}

static BOOL CALLBACK Dialog(HMODULE module, LPCWSTR, LPWSTR name, LONG_PTR param)
{
    const wchar_t* file = (const wchar_t*)param;
    if (!IS_INTRESOURCE(name))
        return TRUE;
    std::wstring where = std::wstring(file) + L" " + std::to_wstring((int)(INT_PTR)name);
    DWORD size = SizeofResource(module, FindResourceW(module, name, RT_DIALOG));
    bool stub = wcsstr(file, L"sfx") != NULL;
    CSalUiTemplate t(module, (int)(INT_PTR)name, NULL);
    const void* tpl = stub ? (const void*)SalUiStubTemplate(module, (int)(INT_PTR)name) : (const void*)t.Get();
    CSalUiTemplateInfo info;
    if (tpl == NULL || !SalUiReadTemplate(tpl, size, &info) || !SalUiTemplateIsOurs(tpl, &info) || !info.Extended)
    {
        Finding(where, L"the template is not in the interface font");
        return TRUE;
    }
    std::vector<WORD> w((const WORD*)tpl, (const WORD*)tpl + size / 2);
    int points = w[info.PointsPos], dpi = GetDpiForSystem();
    DWORD style = (info.Style | DS_NOFAILCREATE) & ~WS_VISIBLE;
    memcpy(&w[6], &style, 4);
    Points[points]++;
    Dialogs++;
    HWND h = CreateDialogIndirectParamW(module, (LPCDLGTEMPLATEW)w.data(), Host, Proc, 0);
    if (h == NULL)
    {
        Finding(where, L"the dialog was not created");
        return TRUE;
    }
    RECT r, work;
    GetWindowRect(h, &r);
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    if ((info.Style & WS_CHILD) == 0 && (r.right - r.left > work.right - work.left || r.bottom - r.top > work.bottom - work.top))
        Finding(where, (L"does not fit the screen: " + std::to_wstring(r.right - r.left) + L" x " + std::to_wstring(r.bottom - r.top)).c_str());
    CCheck c = {where + L" (" + std::to_wstring(points) + L" pt)", SalUiPointsToPixels(points, dpi)};
    EnumChildWindows(h, Child, (LPARAM)&c);
    DestroyWindow(h);
    if ((info.Style & WS_CHILD) == 0) // the same rule as SalUiFitPoints for screens this computer does not have, largest text
        for (CScreen& s : Screens)
        {
            RECT f = {0};
            AdjustWindowRectExForDpi(&f, info.Style, FALSE, info.ExStyle, s.Dpi);
            for (int p = SAL_UI_POINTS_MAX;; p = SalUiNextPoints(p, s.Dpi))
            {
                static std::map<int, SIZE> bases;
                SIZE& b = bases[p * 1000 + s.Dpi];
                if (b.cx == 0)
                    b = SalUiBaseUnits(p, s.Dpi);
                bool fits = MulDiv(info.Cx, b.cx, 4) + f.right - f.left <= s.W && MulDiv(info.Cy, b.cy, 8) + f.bottom - f.top <= s.H;
                if (fits || p == SAL_UI_POINTS_MIN)
                {
                    s.Points[p]++;
                    if (!fits)
                    {
                        s.TooLarge++;
                        char u[600];
                        sprintf_s(u, "NOTE %ls: larger than %s even at 7 points (%d x %d)", where.c_str(), s.Name, MulDiv(info.Cx, b.cx, 4) + f.right - f.left, MulDiv(info.Cy, b.cy, 8) + f.bottom - f.top);
                        puts(u);
                    }
                    break;
                }
            }
        }
    return TRUE;
}

static void Module(const std::wstring& path)
{
    HMODULE m = LoadLibraryExW(path.c_str(), NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    std::wstring name = path;
    size_t cut = path.find(L"plugins\\");
    name = cut != std::wstring::npos ? path.substr(cut + 8) : path.substr(path.rfind(L'\\') + 1);
    if (m == NULL)
        return Finding(name, L"not loaded");
    EnumResourceNamesW(m, RT_DIALOG, Dialog, (LONG_PTR)name.c_str());
    FreeLibrary(m);
}

static void Walk(const std::wstring& dir)
{
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE)
        return Module(dir);
    do
    {
        std::wstring n = f.cFileName;
        if (n == L"." || n == L"..")
            continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            Walk(dir + L"\\" + n);
        else if (n.size() > 4 && _wcsicmp(n.c_str() + n.size() - 4, L".slg") == 0)
            Module(dir + L"\\" + n);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}

int wmain(int argc, wchar_t** argv)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    INITCOMMONCONTROLSEX icc = {sizeof(icc), 0xFFFF};
    InitCommonControlsEx(&icc);
    Host = CreateWindowExW(0, L"Static", L"", WS_POPUP, 0, 0, 100, 100, NULL, NULL, NULL, NULL);
    for (int i = 1; i < argc; i++)
        GetFileAttributesW(argv[i]) & FILE_ATTRIBUTE_DIRECTORY ? Walk(argv[i]) : Module(argv[i]);
    printf("dialogs %d, controls %d, texts measured %d, scaling %d DPI, points:", Dialogs, Controls, Texts, GetDpiForSystem());
    for (auto& p : Points)
        printf(" %d pt x %d", p.first, p.second);
    printf("\n");
    for (CScreen& s : Screens)
    {
        printf("  largest text on %s:", s.Name);
        for (auto& p : s.Points)
            printf(" %d pt x %d", p.first, p.second);
        printf(", too large at 7 pt: %d\n", s.TooLarge);
    }
    printf("FINDINGS %d\n", Findings);
    return Findings ? 1 : 0;
}

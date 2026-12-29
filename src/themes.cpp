// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <dwmapi.h>
#include <uxtheme.h>
#include <vssym32.h> // HP_HEADERITEM/HIS_* for the header label repaint (049)

#include "cfgdlg.h"
#include "usermenu.h"
#include "execute.h"
#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "themes.h"
#include "themes_palette.h"
#include "themes_bitmap.h" // feature 427: ThemeDarkAdaptBitmap
#include "salsortarrow.h" // feature 407: the sort arrow of a dark header
#include "themes_menu.h"  // feature 511: ThemeDisabledEtchRemap
#include "themes_controls.h" // feature 512: the Dark control rules (glyphs, lines, remaps)

// theme-aware checkbox state glyphs for listviews (declared in gui.h, which
// carries heavy include-order dependencies - forward-declare instead)
HIMAGELIST CreateCheckboxImagelist(int itemSize);
HIMAGELIST CreateCheckboxImagelistEx(int cx, int cy, int glyph);

#pragma comment(lib, "Dwmapi.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

// window property marking windows we have dark-themed; lets the Default
// theme stay a pure no-op for windows that were never touched
static const char* THEME_DARKENED_PROP = "SalThemeDark";
// feature 552: the windows that take part in the theming, marked in both themes (ThemeSyncOpenWindows)
static const char* THEME_TITLE_PROP = "SalThemeTitle";
static const char* THEME_DIALOG_PROP = "SalThemeDialog";

// window property marking listviews whose LVS_EX_CHECKBOXES state image
// list was replaced with the theme-aware generated pair (feature 049)
static const char* THEME_DARKCHK_PROP = "SalThemeDarkChk";

//
// ****************************************************************************
// High Contrast state
//

static BOOL ThemeHighContrast = FALSE;
static BOOL ThemeHighContrastValid = FALSE;

static void InitThemeDarkSysColors();

void RefreshThemeHighContrastState()
{
    HIGHCONTRAST hc;
    memset(&hc, 0, sizeof(hc));
    hc.cbSize = sizeof(hc);
    ThemeHighContrast = SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) &&
                        (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    ThemeHighContrastValid = TRUE;
    InitThemeDarkSysColors(); // eager init: the viewer thread reads the LUT
}

BOOL IsThemeHighContrast()
{
    if (!ThemeHighContrastValid)
        RefreshThemeHighContrastState();
    return ThemeHighContrast;
}

BOOL IsDarkThemeActive()
{
    if (Configuration.ThemeMode != THEME_MODE_DARK)
        return FALSE;
    if (!ThemeHighContrastValid)
        RefreshThemeHighContrastState();
    return !ThemeHighContrast; // High Contrast wins over the application theme
}

//
// ****************************************************************************
// Dark chrome palette (specs/028-visual-themes/data-model.md, section 5)
//

#define THEME_SYSCOLOR_COUNT 31 // COLOR_3DDKSHADOW(21)..COLOR_MENUBAR(30) fit below 31

static COLORREF ThemeDarkSysColors[THEME_SYSCOLOR_COUNT];
static BOOL ThemeDarkSysColorsValid = FALSE;

static void InitThemeDarkSysColors()
{
    int i;
    for (i = 0; i < THEME_SYSCOLOR_COUNT; i++)
        ThemeDarkSysColors[i] = CLR_INVALID; // unmapped -> GetSysColor fallback

#define THEME_SET_ENTRY(idx, r, g, b) ThemeDarkSysColors[idx] = RGB(r, g, b);
    THEME_DARK_SYSCOLORS(THEME_SET_ENTRY)
#undef THEME_SET_ENTRY

    ThemeDarkSysColorsValid = TRUE;
}

COLORREF ThemeSysColor(int index)
{
    if (!IsDarkThemeActive())
        return GetSysColor(index);
    if (!ThemeDarkSysColorsValid)
        InitThemeDarkSysColors();
    if (index >= 0 && index < THEME_SYSCOLOR_COUNT && ThemeDarkSysColors[index] != CLR_INVALID)
        return ThemeDarkSysColors[index];
    return GetSysColor(index);
}

COLORREF ThemePanelChromeText()
{
    return IsDarkThemeActive() ? THEME_DARK_PANEL_CHROME : GetSysColor(COLOR_BTNTEXT);
}

//
// ****************************************************************************
// Brush cache (engine-owned solid brushes for the dark palette)
//

static HBRUSH ThemeDarkBrushes[THEME_SYSCOLOR_COUNT] = {0};

HBRUSH ThemeSysColorBrush(int index)
{
    if (!IsDarkThemeActive())
        return GetSysColorBrush(index);
    if (index < 0 || index >= THEME_SYSCOLOR_COUNT)
        return GetSysColorBrush(index);
    if (ThemeDarkBrushes[index] == NULL)
        ThemeDarkBrushes[index] = HANDLES(CreateSolidBrush(ThemeSysColor(index)));
    if (ThemeDarkBrushes[index] == NULL) // out of GDI resources: never return NULL
        return GetSysColorBrush(index);
    return ThemeDarkBrushes[index];
}

void ReleaseThemeGraphics()
{
    int i;
    for (i = 0; i < THEME_SYSCOLOR_COUNT; i++)
    {
        if (ThemeDarkBrushes[i] != NULL)
        {
            HANDLES(DeleteObject(ThemeDarkBrushes[i]));
            ThemeDarkBrushes[i] = NULL;
        }
    }
}

//
// ****************************************************************************
// ThemeDrawEdge
//

BOOL ThemeDrawEdge(HDC hDC, RECT* rc, UINT edge, UINT flags)
{
    if (!IsDarkThemeActive())
        return DrawEdge(hDC, rc, edge, flags);

    // flat single-pixel bevel in the dark theme; raised edges get the light
    // color top/left, sunken edges get it bottom/right
    BOOL sunken = (edge & (BDR_SUNKENOUTER | BDR_SUNKENINNER)) != 0;
    COLORREF tl = sunken ? ThemeSysColor(COLOR_3DDKSHADOW) : ThemeSysColor(COLOR_3DLIGHT);
    COLORREF br = sunken ? ThemeSysColor(COLOR_3DLIGHT) : ThemeSysColor(COLOR_3DDKSHADOW);

    if (flags & BF_MIDDLE)
        FillRect(hDC, rc, ThemeSysColorBrush(COLOR_BTNFACE));

    RECT r = *rc;
    COLORREF oldBk = SetBkColor(hDC, tl);
    RECT line;
    if (flags & BF_TOP)
    {
        line = r;
        line.bottom = line.top + 1;
        ExtTextOutW(hDC, 0, 0, ETO_OPAQUE, &line, NULL, 0, NULL);
    }
    if (flags & BF_LEFT)
    {
        line = r;
        line.right = line.left + 1;
        ExtTextOutW(hDC, 0, 0, ETO_OPAQUE, &line, NULL, 0, NULL);
    }
    SetBkColor(hDC, br);
    if (flags & BF_BOTTOM)
    {
        line = r;
        line.top = line.bottom - 1;
        ExtTextOutW(hDC, 0, 0, ETO_OPAQUE, &line, NULL, 0, NULL);
    }
    if (flags & BF_RIGHT)
    {
        line = r;
        line.left = line.right - 1;
        ExtTextOutW(hDC, 0, 0, ETO_OPAQUE, &line, NULL, 0, NULL);
    }
    SetBkColor(hDC, oldBk);

    if (flags & BF_ADJUST)
    {
        if (flags & BF_LEFT)
            rc->left++;
        if (flags & BF_TOP)
            rc->top++;
        if (flags & BF_RIGHT)
            rc->right--;
        if (flags & BF_BOTTOM)
            rc->bottom--;
    }
    return TRUE;
}

//
// ****************************************************************************
// Palette repointing + theme switch
//

void UpdateCurrentColorsForTheme()
{
    if (IsDarkThemeActive())
    {
        CurrentColors = DarkColors;
        CurrentViewerColors = DarkViewerColors;
        // pre-create every mapped brush on the main thread: other threads
        // (viewer) may ask for arbitrary indices and the lazy
        // CreateSolidBrush in ThemeSysColorBrush must never race (049, G3)
        if (!ThemeDarkSysColorsValid)
            InitThemeDarkSysColors();
        int i;
        for (i = 0; i < THEME_SYSCOLOR_COUNT; i++)
            if (ThemeDarkSysColors[i] != CLR_INVALID)
                ThemeSysColorBrush(i);
    }
    else
    {
        CurrentColors = SchemeColors;
        CurrentViewerColors = ViewerColors;
    }
}

static void ThemeSetDarkTitle(HWND hWindow, BOOL dark)
{
    BOOL value = dark;
    DwmSetWindowAttribute(hWindow, DWMWA_USE_IMMERSIVE_DARK_MODE, &value, sizeof(value));
}

static void ThemeApplyTitle(HWND hWindow)
{
    BOOL dark = IsDarkThemeActive();
    if (!dark && GetPropA(hWindow, THEME_DARKENED_PROP) == NULL)
        return; // never touched by us: keep the Default theme a pure no-op

    ThemeSetDarkTitle(hWindow, dark);
    if (dark)
        SetPropA(hWindow, THEME_DARKENED_PROP, (HANDLE)1);
    else
        RemovePropA(hWindow, THEME_DARKENED_PROP);
}

void ThemeApplyToTopLevel(HWND hWindow)
{
    if (hWindow == NULL)
        return;
    SetPropA(hWindow, THEME_TITLE_PROP, (HANDLE)1); // feature 552: follows a switch
    ThemeApplyTitle(hWindow);
}

void ThemePaintPopupFrame(HWND hWindow)
{
    RECT w;
    RECT c;
    if (!GetWindowRect(hWindow, &w) || !GetClientRect(hWindow, &c))
        return;
    MapWindowPoints(hWindow, NULL, (POINT*)&c, 2);
    OffsetRect(&c, -w.left, -w.top);
    OffsetRect(&w, -w.left, -w.top);
    HDC dc = GetWindowDC(hWindow);
    if (dc == NULL)
        return;
    ExcludeClipRect(dc, c.left, c.top, c.right, c.bottom);
    FillRect(dc, &w, ThemeSysColorBrush(COLOR_BTNFACE));
    FrameRect(dc, &w, ThemeSysColorBrush(ThemeStructureLineIndex(true)));
    ReleaseDC(hWindow, dc);
}

UINT ThemeSwitchedMessage()
{
    static const UINT msg = RegisterWindowMessageW(L"TandemCommanderThemeSwitched");
    return msg;
}

static BOOL CALLBACK ThemeSyncEnumProc(HWND hWindow, LPARAM lParam)
{
    DWORD pid;
    GetWindowThreadProcessId(hWindow, &pid);
    if (pid != GetCurrentProcessId())
        return TRUE;
    BOOL dialog = GetPropA(hWindow, THEME_DIALOG_PROP) != NULL;
    // the title alone; the mark THEME_DARKENED_PROP stays as it is - the window's own later call
    // of ThemeApplyToDialog needs it to give its controls the default look back
    if (dialog || GetPropA(hWindow, THEME_TITLE_PROP) != NULL)
        ThemeSetDarkTitle(hWindow, (BOOL)lParam);
    if (dialog && (MainWindow == NULL || hWindow != MainWindow->HWindow)) // SetThemeMode does the main window itself
    {
        PostMessageW(hWindow, ThemeSwitchedMessage(), 0, 0);
        // the frame of a property sheet belongs to comctl32 and does not know the message: its pages do, and
        // theme the frame with themselves (CCommonPropSheetPage, CPropSheetPage of winliblt)
        for (HWND page = NULL; (page = FindWindowExW(hWindow, page, L"#32770", NULL)) != NULL;)
        {
            // Windows keeps the background of a tab page once it was painted and a check box is drawn on it, whatever
            // colour the page answers now (light text on a light bar in Dark, measured); this makes it forget it
            PostMessageW(page, WM_THEMECHANGED, 0, 0);
            PostMessageW(page, ThemeSwitchedMessage(), 0, 0);
        }
        // WM_CTLCOLOR* gives the new colours also in a dialog that does not know the message
        RedrawWindow(hWindow, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }
    return TRUE;
}

void ThemeSyncOpenWindows()
{
    EnumWindows(ThemeSyncEnumProc, (LPARAM)IsDarkThemeActive());
}

void ThemeUpdateWindowClassBackground(HWND hWindow, int lightSysColor)
{
    if (hWindow == NULL)
        return;
    if (IsDarkThemeActive())
        SetClassLongPtr(hWindow, GCLP_HBRBACKGROUND, (LONG_PTR)ThemeSysColorBrush(lightSysColor));
    else
        SetClassLongPtr(hWindow, GCLP_HBRBACKGROUND, (LONG_PTR)(HBRUSH)(UINT_PTR)(lightSysColor + 1));
}

void ThemeUpdateRebarStyle(HWND hRebar)
{
    if (hRebar == NULL)
        return;
    // feature 418: the etched border and the band borders stay in both themes, so the toolbar area -
    // and the panel tab strip below it - has the same rows in Dark as in the default theme (without
    // them the Dark rebar was 8 px shorter and the strip lost its frame: "the tabs look lower").
    // Feature 028 removed them in Dark only because the rebar drew them in the light system colours;
    // its colour scheme makes it draw them in the Dark palette's shadow / highlight instead (the
    // default theme keeps CLR_DEFAULT, i.e. the system colours - pixel-identical to before).
    DWORD style = (DWORD)GetWindowLongPtr(hRebar, GWL_STYLE);
    DWORD newStyle = style | WS_BORDER | RBS_BANDBORDERS;
    BOOL dark = IsDarkThemeActive();
    COLORSCHEME cs;
    cs.dwSize = sizeof(cs);
    cs.clrBtnHighlight = dark ? ThemeSysColor(COLOR_BTNHIGHLIGHT) : CLR_DEFAULT;
    cs.clrBtnShadow = dark ? ThemeSysColor(COLOR_BTNSHADOW) : CLR_DEFAULT;
    COLORSCHEME old;
    old.dwSize = sizeof(old);
    BOOL schemeChanged = !SendMessage(hRebar, RB_GETCOLORSCHEME, 0, (LPARAM)&old) ||
                         old.clrBtnHighlight != cs.clrBtnHighlight || old.clrBtnShadow != cs.clrBtnShadow;
    if (schemeChanged)
        SendMessage(hRebar, RB_SETCOLORSCHEME, 0, (LPARAM)&cs);
    if (newStyle != style)
    {
        SetWindowLongPtr(hRebar, GWL_STYLE, newStyle);
        SetWindowPos(hRebar, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        InvalidateRect(hRebar, NULL, TRUE);
    }
    else if (schemeChanged) // a theme switch: the same layout, other colours - repaint the frame and the bands
        RedrawWindow(hRebar, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME);
}

LRESULT ThemeRebarCustomDraw(HWND hRebar, LPNMCUSTOMDRAW cd)
{
    // feature 418: the classic rebar draws a band's grip with the colour scheme's highlight /
    // shadow (dark in Dark, ThemeUpdateRebarStyle) but fills its middle with the system face
    // brush - a light stripe on the dark rebar (why feature 028 hid the grips in Dark, which
    // also moved the bands' contents and made them impossible to drag). After a band is drawn,
    // the light face pixels of its header (the grip's area, left of the band's child) become the
    // band's background. The default theme is left alone.
    if (!IsDarkThemeActive() || cd == NULL)
        return CDRF_DODEFAULT;
    if (cd->dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
    if (cd->dwDrawStage == CDDS_ITEMPREPAINT)
        return CDRF_NOTIFYPOSTPAINT;
    if (cd->dwDrawStage != CDDS_ITEMPOSTPAINT || cd->hdc == NULL)
        return CDRF_DODEFAULT;

    // the band drawn: dwItemSpec is its id (rc its header); never matched by the rectangle alone - a
    // hidden band (the drive bars while a band is dragged) keeps its old rectangle (review 3)
    int index = (int)SendMessage(hRebar, RB_IDTOINDEX, (WPARAM)cd->dwItemSpec, 0);
    RECT bandRect;
    if (index < 0 || !SendMessage(hRebar, RB_GETRECT, (WPARAM)index, (LPARAM)&bandRect) ||
        bandRect.left != cd->rc.left || bandRect.top != cd->rc.top)
        return CDRF_DODEFAULT;
    REBARBANDINFOW rbbi;
    ZeroMemory(&rbbi, sizeof(rbbi));
    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_STYLE;
    if (!SendMessage(hRebar, RB_GETBANDINFOW, (WPARAM)index, (LPARAM)&rbbi) ||
        (rbbi.fStyle & RBBS_GRIPPERALWAYS) == 0 || (rbbi.fStyle & RBBS_HIDDEN) != 0)
        return CDRF_DODEFAULT;
    RECT borders; // left: the header (grip) plus the gap before the child
    ZeroMemory(&borders, sizeof(borders));
    SendMessage(hRebar, RB_GETBANDBORDERS, (WPARAM)index, (LPARAM)&borders); // returns no value
    if (borders.left <= 0)
        return CDRF_DODEFAULT;
    int w = (int)borders.left;
    if (w > cd->rc.right - cd->rc.left)
        w = cd->rc.right - cd->rc.left;
    int h = cd->rc.bottom - cd->rc.top;
    if (w <= 0 || h <= 0 || w > 200 || h > 400)
        return CDRF_DODEFAULT;

    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = NULL;
    HDC mem = CreateCompatibleDC(cd->hdc);
    HBITMAP dib = mem != NULL ? CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, NULL, 0) : NULL;
    if (dib != NULL && bits != NULL)
    {
        HGDIOBJ oldBmp = SelectObject(mem, dib);
        if (BitBlt(mem, 0, 0, w, h, cd->hdc, cd->rc.left, cd->rc.top, SRCCOPY))
        {
            GdiFlush();
            COLORREF light = GetSysColor(COLOR_BTNFACE);
            COLORREF face = (COLORREF)SendMessage(hRebar, RB_GETBKCOLOR, 0, 0);
            if (face == CLR_DEFAULT || face == CLR_NONE)
                face = ThemeSysColor(COLOR_BTNFACE);
            DWORD lightPx = ((DWORD)GetRValue(light) << 16) | ((DWORD)GetGValue(light) << 8) | GetBValue(light);
            DWORD facePx = ((DWORD)GetRValue(face) << 16) | ((DWORD)GetGValue(face) << 8) | GetBValue(face);
            DWORD* px = (DWORD*)bits;
            int changed = 0;
            for (int i = 0; i < w * h; i++)
            {
                if ((px[i] & 0x00FFFFFF) == lightPx)
                {
                    px[i] = facePx;
                    changed++;
                }
            }
            if (changed > 0 && lightPx != facePx)
                BitBlt(cd->hdc, cd->rc.left, cd->rc.top, w, h, mem, 0, 0, SRCCOPY);
        }
        SelectObject(mem, oldBmp);
    }
    if (dib != NULL)
        DeleteObject(dib);
    if (mem != NULL)
        DeleteDC(mem);
    return CDRF_DODEFAULT;
}

//
// ****************************************************************************
// Dialog theming
//

// Classic (unthemed) text controls render a DISABLED label with a two-pass
// etched emboss: COLOR_3DHILIGHT offset by 1px under COLOR_GRAYTEXT. On a
// dark background the near-white highlight makes the text look corroded.
// This subclass repaints the disabled label flat (theme gray on theme
// background); enabled controls and the Default theme pass through.
static LRESULT CALLBACK ThemeFlatDisabledTextSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                          LPARAM lParam, UINT_PTR uIdSubclass,
                                                          DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_PAINT:
    {
        if (!IsDarkThemeActive() || IsWindowEnabled(hWnd))
            break; // normal drawing

        DWORD style = (DWORD)GetWindowLongPtr(hWnd, GWL_STYLE);
        DWORD type = style & SS_TYPEMASK;
        if (type != SS_LEFT && type != SS_CENTER && type != SS_RIGHT &&
            type != SS_SIMPLE && type != SS_LEFTNOWORDWRAP)
            break; // icons/bitmaps/frames/owner-draw keep their own drawing

        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        RECT r;
        GetClientRect(hWnd, &r);
        FillRect(hDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));
        WCHAR text[512];
        int len = GetWindowTextW(hWnd, text, _countof(text));
        if (len > 0)
        {
            HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
            HFONT hOldFont = hFont != NULL ? (HFONT)SelectObject(hDC, hFont) : NULL;
            int oldBkMode = SetBkMode(hDC, TRANSPARENT);
            COLORREF oldClr = SetTextColor(hDC, ThemeSysColor(COLOR_GRAYTEXT));
            UINT dt = DT_EXPANDTABS;
            if (type == SS_CENTER)
                dt |= DT_CENTER;
            else if (type == SS_RIGHT)
                dt |= DT_RIGHT;
            if (type == SS_SIMPLE || type == SS_LEFTNOWORDWRAP)
                dt |= DT_SINGLELINE;
            else
                dt |= DT_WORDBREAK;
            if (style & SS_NOPREFIX)
                dt |= DT_NOPREFIX;
            if (style & SS_CENTERIMAGE)
                dt |= DT_VCENTER | DT_SINGLELINE;
            DrawTextW(hDC, text, len, &r, dt);
            SetTextColor(hDC, oldClr);
            SetBkMode(hDC, oldBkMode);
            if (hOldFont != NULL)
                SelectObject(hDC, hOldFont);
        }
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeFlatDisabledTextSubclassProc, 2);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// SS_ETCHED* separators are drawn by the native Static control with real
// GetSysColor(COLOR_3DSHADOW/3DHILIGHT) - the etched edge never routes
// through WM_CTLCOLORSTATIC, so the lines stay light in the dark theme
// (feature 044). Repaint them with the dark bevel pair; the Default theme
// passes through to the native drawing.
static LRESULT CALLBACK ThemeEtchedLineSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                    LPARAM lParam, UINT_PTR uIdSubclass,
                                                    DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_PAINT:
    {
        if (!IsDarkThemeActive())
            break; // normal drawing

        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        RECT r;
        GetClientRect(hWnd, &r);
        if (r.right <= r.left || r.bottom <= r.top)
        {
            // feature 511: no client area (a 2-px separator with WS_EX_STATICEDGE) - the line is
            // the non-client edge (WM_NCPAINT below); a 2-px line drawn here would land on the
            // edge's bottom row and one row below the window (the static class is CS_PARENTDC)
            EndPaint(hWnd, &ps);
            return 0;
        }
        FillRect(hDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));
        // feature 512 (F-16): one 1-px structure line L1 instead of the etched pair (1.38:1, nearly
        // invisible) - at the top / left of the client area as the native line, a rectangle for
        // SS_ETCHEDFRAME; the group boxes draw the same line
        DWORD type = (DWORD)GetWindowLongPtr(hWnd, GWL_STYLE) & SS_TYPEMASK;
        if (type == SS_ETCHEDHORZ)
            r.bottom = r.top + 1;
        else if (type == SS_ETCHEDVERT)
            r.right = r.left + 1;
        FrameRect(hDC, &r, ThemeSysColorBrush(ThemeStructureLineIndex(true)));
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCPAINT:
    {
        // feature 511: the system gives an etched static WS_EX_STATICEDGE; a separator one or two
        // pixels high has no client area at all, so its whole line is that non-client edge, drawn
        // with the light theme's shadow / highlight (#A0A0A0 / #FFFFFF in Dark). Repaint the edge
        // with the dark etched pair (top / left dark shadow, bottom / right light - as the client
        // repaint above); the Default theme keeps the native edge
        if (!IsDarkThemeActive() || (GetWindowLongPtr(hWnd, GWL_EXSTYLE) & (WS_EX_STATICEDGE | WS_EX_CLIENTEDGE)) == 0)
            break;
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        RECT w;
        GetWindowRect(hWnd, &w);
        OffsetRect(&w, -w.left, -w.top);
        HDC dc = GetWindowDC(hWnd);
        if (dc != NULL)
        {
            // feature 512 (F-16): the separator's edge is one 1-px L1 line at the top (a line wider
            // than high) or at the left, its second row the face; a larger window gets an L1
            // rectangle with a face ring inside (the client area is painted above)
            HBRUSH line = ThemeSysColorBrush(ThemeStructureLineIndex(true));
            RECT cl;
            GetClientRect(hWnd, &cl);
            if (cl.right > cl.left && cl.bottom > cl.top)
            {
                // the client area (painted by WM_PAINT) stays out of the non-client repaint
                RECT wr;
                GetWindowRect(hWnd, &wr);
                MapWindowPoints(hWnd, NULL, (POINT*)&cl, 2);
                OffsetRect(&cl, -wr.left, -wr.top);
                ExcludeClipRect(dc, cl.left, cl.top, cl.right, cl.bottom);
            }
            FillRect(dc, &w, ThemeSysColorBrush(COLOR_BTNFACE));
            GetClientRect(hWnd, &cl);
            if (cl.right <= cl.left || cl.bottom <= cl.top)
            {
                RECT l = w;
                if (w.right - w.left >= w.bottom - w.top)
                    l.bottom = l.top + 1;
                else
                    l.right = l.left + 1;
                FillRect(dc, &l, line);
            }
            else
            {
                FrameRect(dc, &w, line);
            }
            ReleaseDC(hWnd, dc);
        }
        return ret;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeEtchedLineSubclassProc, 3);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// A DISABLED Edit control paints its text with the visual style's
// ETS_DISABLED color (a light-theme gray), ignoring the WM_CTLCOLOR*
// colors entirely - unreadable on the dark face (feature 044). Repaint
// single-line disabled edits flat, like the static subclass above;
// enabled edits and the Default theme pass through.
static LRESULT CALLBACK ThemeFlatDisabledEditSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                          LPARAM lParam, UINT_PTR uIdSubclass,
                                                          DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_PAINT:
    {
        if (!IsDarkThemeActive() || IsWindowEnabled(hWnd))
            break; // normal drawing

        DWORD style = (DWORD)GetWindowLongPtr(hWnd, GWL_STYLE);

        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        RECT r;
        GetClientRect(hWnd, &r);
        FillRect(hDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));
        WCHAR stackBuf[512];
        WCHAR* text = stackBuf;
        int textLen = GetWindowTextLengthW(hWnd);
        if (textLen + 1 > _countof(stackBuf))
            text = (WCHAR*)malloc(((size_t)textLen + 1) * sizeof(WCHAR));
        int len = text != NULL ? GetWindowTextW(hWnd, text, textLen + 1) : 0;
        if (len > 0 && (style & ES_PASSWORD))
        {
            // checker iteration 2: never the password itself - the edit's own mask characters
            // (themes_controls.h ThemeMaskPasswordText)
            ThemeMaskPasswordText(text, len, (WCHAR)SendMessage(hWnd, EM_GETPASSWORDCHAR, 0, 0));
        }
        if (len > 0)
        {
            RECT fr;
            SendMessage(hWnd, EM_GETRECT, 0, (LPARAM)&fr); // the exact text rectangle
            if (fr.right <= fr.left || fr.bottom <= fr.top)
                fr = r;
            HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
            HFONT hOldFont = hFont != NULL ? (HFONT)SelectObject(hDC, hFont) : NULL;
            int oldBkMode = SetBkMode(hDC, TRANSPARENT);
            COLORREF oldClr = SetTextColor(hDC, ThemeSysColor(COLOR_GRAYTEXT));
            // multiline disabled edits in this app are short informational
            // texts without scrolling; DrawText wrapping inside the edit's
            // own formatting rectangle matches their layout (feature 049)
            UINT dt = (style & ES_MULTILINE)
                          ? DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL | DT_EXPANDTABS
                          : DT_SINGLELINE | DT_NOPREFIX;
            if (style & ES_CENTER)
                dt |= DT_CENTER;
            else if (style & ES_RIGHT)
                dt |= DT_RIGHT;
            DrawTextW(hDC, text, len, &fr, dt);
            SetTextColor(hDC, oldClr);
            SetBkMode(hDC, oldBkMode);
            if (hOldFont != NULL)
                SelectObject(hDC, hOldFont);
        }
        if (text != NULL)
            SecureZeroMemory(text, ((size_t)textLen + 1) * sizeof(WCHAR)); // a password's copy is not left behind
        if (text != NULL && text != stackBuf)
            free(text);
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeFlatDisabledEditSubclassProc, 4);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// comctl32 has no dark visual style for msctls_statusbar32 and ignores
// SB_SETBKCOLOR while visual styles are active, so the dark theme paints
// the whole control here: background, part borders and texts, forwarded
// owner-draw parts and the size grip (feature 044). The Default theme
// passes every message to the native control.
static LRESULT CALLBACK ThemeStatusBarSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                   LPARAM lParam, UINT_PTR uIdSubclass,
                                                   DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case SB_SETICON:
#pragma warning(suppress : 4995) // code-page call: the message is only repainted, its text is not read
    case SB_SETTEXTA:
    case SB_SETTEXTW:
    case SB_SETPARTS:
    {
        // feature 427 (review 5, S8): the native control updates a part without a WM_PAINT this
        // repaint sees (a part icon set after the last paint stayed missing in Dark) - repaint it
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        if (IsDarkThemeActive())
        {
            RECT r;
            if (uMsg != SB_SETPARTS && SendMessage(hWnd, SB_GETRECT, (WPARAM)(wParam & 0xFF), (LPARAM)&r))
                InvalidateRect(hWnd, &r, TRUE);
            else
                InvalidateRect(hWnd, NULL, TRUE);
        }
        return ret;
    }

    case WM_ERASEBKGND:
    {
        if (!IsDarkThemeActive())
            break;
        RECT r;
        GetClientRect(hWnd, &r);
        FillRect((HDC)wParam, &r, ThemeSysColorBrush(COLOR_BTNFACE));
        return TRUE;
    }

    case WM_PAINT:
    {
        if (!IsDarkThemeActive())
            break;

        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        RECT client;
        GetClientRect(hWnd, &client);
        FillRect(hDC, &client, ThemeSysColorBrush(COLOR_BTNFACE));

        HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
        HFONT hOldFont = hFont != NULL ? (HFONT)SelectObject(hDC, hFont) : NULL;
        int oldBkMode = SetBkMode(hDC, TRANSPARENT);
        COLORREF oldClr = SetTextColor(hDC, ThemeSysColor(COLOR_BTNTEXT));

        int parts = (int)SendMessage(hWnd, SB_GETPARTS, 0, 0);
        int i;
        for (i = 0; i < parts; i++)
        {
            RECT r;
            if (!SendMessage(hWnd, SB_GETRECT, i, (LPARAM)&r))
                continue;
            LRESULT lenType = SendMessage(hWnd, SB_GETTEXTLENGTHW, i, 0);
            WORD flags = HIWORD(lenType);
            if (flags & SBT_OWNERDRAW)
            {
                // native contract: the parent draws owner-draw parts
                DRAWITEMSTRUCT dis;
                memset(&dis, 0, sizeof(dis));
                dis.CtlID = (UINT)GetDlgCtrlID(hWnd);
                dis.itemID = i;
                dis.itemAction = ODA_DRAWENTIRE;
                dis.hwndItem = hWnd;
                dis.hDC = hDC;
                dis.rcItem = r;
                dis.itemData = (ULONG_PTR)SendMessage(hWnd, SB_GETTEXTW, i, 0);
                SendMessage(GetParent(hWnd), WM_DRAWITEM, (WPARAM)dis.CtlID, (LPARAM)&dis);
                continue;
            }
            if ((flags & SBT_NOBORDERS) == 0)
            {
                RECT br = r;
                ThemeDrawEdge(hDC, &br, BDR_SUNKENOUTER, BF_RECT);
            }
            // feature 427: a part's icon (SB_SETICON - PictView's pipette / anchor parts) was not
            // drawn by this repaint; drawn at the left as the native status bar does, the text after it
            int textLeft = 3;
            HICON partIcon = (HICON)SendMessage(hWnd, SB_GETICON, i, 0);
            if (partIcon != NULL)
            {
                // at the icon's own size (review 4, S7: SM_CXSMICON stretched PictView's 16 px icons
                // above 100 %)
                int cx = SalDpiMetric(SM_CXSMICON), cy = SalDpiMetric(SM_CYSMICON);
                ICONINFO ii;
                if (GetIconInfo(partIcon, &ii))
                {
                    BITMAP bm;
                    if (GetObject(ii.hbmColor != NULL ? ii.hbmColor : ii.hbmMask, sizeof(bm), &bm) != 0)
                    {
                        cx = bm.bmWidth;
                        cy = ii.hbmColor != NULL ? bm.bmHeight : bm.bmHeight / 2;
                    }
                    if (ii.hbmColor != NULL)
                        DeleteObject(ii.hbmColor);
                    if (ii.hbmMask != NULL)
                        DeleteObject(ii.hbmMask);
                }
                DrawIconEx(hDC, r.left + 2, r.top + (r.bottom - r.top - cy) / 2, partIcon, cx, cy, 0, NULL, DI_NORMAL);
                textLeft = 2 + cx + 2;
            }
            int len = LOWORD(lenType);
            if (len > 0)
            {
                WCHAR stackBuf[512];
                WCHAR* buf = stackBuf;
                if (len + 1 > _countof(stackBuf))
                    buf = (WCHAR*)malloc(((size_t)len + 1) * sizeof(WCHAR));
                if (buf != NULL)
                {
                    buf[0] = 0;
                    SendMessage(hWnd, SB_GETTEXTW, i, (LPARAM)buf);
                    RECT tr = r;
                    tr.left += textLeft;
                    tr.right -= 3;
                    DrawTextW(hDC, buf, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
                    if (buf != stackBuf)
                        free(buf);
                }
            }
        }

        // size grip: three diagonal light/dark line pairs in the corner
        DWORD style = (DWORD)GetWindowLongPtr(hWnd, GWL_STYLE);
        if (style & SBARS_SIZEGRIP)
        {
            HPEN penLight = CreatePen(PS_SOLID, 1, ThemeSysColor(COLOR_3DLIGHT));
            HPEN penDark = CreatePen(PS_SOLID, 1, ThemeSysColor(COLOR_BTNSHADOW));
            if (penLight != NULL && penDark != NULL)
            {
                HPEN hOldPen = (HPEN)SelectObject(hDC, penLight);
                int x = client.right - 1;
                int y = client.bottom - 1;
                int o;
                for (o = 4; o <= 12; o += 4)
                {
                    SelectObject(hDC, penLight);
                    MoveToEx(hDC, x - o - 1, y, NULL);
                    LineTo(hDC, x + 1, y - o - 2);
                    SelectObject(hDC, penDark);
                    MoveToEx(hDC, x - o, y, NULL);
                    LineTo(hDC, x + 1, y - o - 1);
                }
                SelectObject(hDC, hOldPen);
            }
            if (penLight != NULL)
                DeleteObject(penLight);
            if (penDark != NULL)
                DeleteObject(penDark);
        }

        SetTextColor(hDC, oldClr);
        SetBkMode(hDC, oldBkMode);
        if (hOldFont != NULL)
            SelectObject(hDC, hOldFont);
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeStatusBarSubclassProc, 5);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Classic group boxes paint their etched frame with real
// GetSysColor(COLOR_3DHILIGHT/3DSHADOW) - the frame never routes through
// WM_CTLCOLORSTATIC, so it stays light in the dark theme (feature 049; the
// group-box sibling of the 044 SS_ETCHED* defect). Repaint frame + label
// with the dark bevel pair; the Default theme passes through.
static LRESULT CALLBACK ThemeGroupBoxSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                  LPARAM lParam, UINT_PTR uIdSubclass,
                                                  DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_PAINT:
    {
        if (!IsDarkThemeActive())
            break; // normal drawing

        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        RECT r;
        GetClientRect(hWnd, &r);
        HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
        HFONT hOldFont = hFont != NULL ? (HFONT)SelectObject(hDC, hFont) : NULL;
        WCHAR text[512];
        int len = GetWindowTextW(hWnd, text, _countof(text));
        TEXTMETRIC tm;
        GetTextMetrics(hDC, &tm);
        // classic geometry: the frame's top edge runs through the label middle
        RECT frame = r;
        frame.top += tm.tmHeight / 2 - 1;
        // feature 512 (F-16): one 1-px L1 rectangle instead of the etched pair (#101010, 1.38:1)
        FrameRect(hDC, &frame, ThemeSysColorBrush(ThemeStructureLineIndex(true)));
        if (len > 0)
        {
            SIZE textSize;
            GetTextExtentPoint32W(hDC, text, len, &textSize);
            RECT tr;
            tr.left = r.left + 9;
            tr.top = r.top;
            tr.right = tr.left + textSize.cx + 2;
            if (tr.right > r.right - 9)
                tr.right = r.right - 9;
            tr.bottom = tr.top + tm.tmHeight;
            // opaque face background covers the frame line behind the label
            FillRect(hDC, &tr, ThemeSysColorBrush(COLOR_BTNFACE));
            int oldBkMode = SetBkMode(hDC, TRANSPARENT);
            COLORREF oldClr = SetTextColor(hDC, ThemeSysColor(IsWindowEnabled(hWnd) ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
            UINT dt = DT_SINGLELINE | DT_LEFT;
            if (SendMessage(hWnd, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL)
                dt |= DT_HIDEPREFIX;
            RECT dr = tr;
            dr.left += 1;
            DrawTextW(hDC, text, len, &dr, dt);
            SetTextColor(hDC, oldClr);
            SetBkMode(hDC, oldBkMode);
        }
        if (hOldFont != NULL)
            SelectObject(hDC, hOldFont);
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeGroupBoxSubclassProc, 6);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Classic radio buttons take their label color from WM_CTLCOLORSTATIC (that
// is why 036 stripped their visual style), but the glyph itself is drawn by
// DrawFrameControl with real system colors - a white circle on the dark
// face (feature 049). Render the classic paint into a memory DC and overlay
// just the glyph square with a dark-drawn radio; label, focus rectangle and
// prefix rendering stay pixel-native. The Default theme passes through.
// Feature 512 (F-09, F-10): checkboxes keep their native DarkMode_Explorer drawing (label, focus
// rectangle) and get a square glyph instead of the accent-filled one: inside COLOR_WINDOW, a 1-px
// COLOR_GRAYTEXT border, the check mark / the indeterminate bar in COLOR_BTNTEXT; disabled: inside
// the face, mark COLOR_GRAYTEXT and the native label scaled to the grey text. Every radio and
// checkbox is rendered into the thread's reused DIB and copied with one BitBlt. The geometry and
// the inks are the pure rules of themes_controls.h.
// Feature 512 (checker round 1, S-1 / S-2): a Dark control rendered offscreen needs a 32-bit
// top-down DIB; creating and deleting a memory DC and a DIB section on every paint of every push
// button / disabled checkbox / radio made the Dark pages 10-20 % slower. One DIB per thread is kept;
// it only grows (checker iteration 2: a DIB of the exact size was recreated whenever the next
// checkbox had another width - a page has a dozen widths) and a control uses its top-left w x h
// part (rows of 'Stride' pixels). A nested paint (a control painting inside another's paint) gets
// its own temporary DIB. Measured (probe/remapbench/chkbench.cpp, 14 Dark checkboxes): native paint
// 200-225 us per checkbox, WM_PRINTCLIENT straight into the window DC with the glyph clipped out
// (round 2) 270-290 us, into the reused DIB + one BitBlt 156-165 us.
struct CThemeScratchDib
{
    HDC Dc = NULL;
    HBITMAP Bmp = NULL;
    HBITMAP OldBmp = NULL;
    DWORD* Bits = NULL;
    int W = 0;
    int H = 0;
    BOOL InUse = FALSE;

    void Release()
    {
        if (Dc != NULL)
        {
            if (OldBmp != NULL)
                SelectObject(Dc, OldBmp);
            DeleteDC(Dc);
        }
        if (Bmp != NULL)
            DeleteObject(Bmp);
        Dc = NULL;
        Bmp = OldBmp = NULL;
        Bits = NULL;
        W = H = 0;
    }
    ~CThemeScratchDib() { Release(); }
};

static thread_local CThemeScratchDib ThemeScratchDib;

static HBITMAP ThemeCreateDib32(HDC ref, int w, int h, DWORD** bits)
{
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    *bits = NULL;
    return CreateDIBSection(ref, &bi, DIB_RGB_COLORS, (void**)bits, NULL, 0);
}

// a memory DC holding a 32-bit top-down DIB of at least w x h, rows of 'Stride' pixels;
// ThemeScratchEnd hands it back
struct CThemeScratch
{
    HDC Dc;
    DWORD* Bits;
    int Stride;
    BOOL Shared; // ThemeScratchDib, else a temporary DC + DIB of this paint
    HBITMAP TempBmp;
    HBITMAP TempOld;
    int Saved; // SaveDC of the kept DC, restored by ThemeScratchEnd
};

static BOOL ThemeScratchBegin(HDC ref, int w, int h, CThemeScratch* s)
{
    ZeroMemory(s, sizeof(*s));
    CThemeScratchDib& d = ThemeScratchDib;
    // a control larger than 2048 x 512 (none of the users is) does not grow the kept DIB
    if (!d.InUse && w <= 2048 && h <= 512)
    {
        if (d.Dc == NULL || d.W < w || d.H < h || d.Bits == NULL)
        {
            int nw = d.W > w ? d.W : ((w + 63) / 64) * 64; // grow in steps: fewer re-creations
            int nh = d.H > h ? d.H : ((h + 15) / 16) * 16;
            d.Release();
            d.Dc = CreateCompatibleDC(ref);
            d.Bmp = d.Dc != NULL ? ThemeCreateDib32(ref, nw, nh, &d.Bits) : NULL;
            if (d.Dc == NULL || d.Bmp == NULL || d.Bits == NULL)
            {
                d.Release();
                return FALSE;
            }
            d.OldBmp = (HBITMAP)SelectObject(d.Dc, d.Bmp);
            d.W = nw;
            d.H = nh;
        }
        // the kept DC is handed over clean and given back clean: a control's WM_PRINTCLIENT may leave
        // a clip region, a viewport origin or its font in the DC (checker iteration 2 preparation: the
        // next checkbox's label was cut at the previous control's clip, push buttons drawn shifted)
        SelectClipRgn(d.Dc, NULL);
        SetViewportOrgEx(d.Dc, 0, 0, NULL);
        SetWindowOrgEx(d.Dc, 0, 0, NULL);
        s->Saved = SaveDC(d.Dc);
        IntersectClipRect(d.Dc, 0, 0, w, h);
        d.InUse = TRUE;
        s->Dc = d.Dc;
        s->Bits = d.Bits;
        s->Stride = d.W;
        s->Shared = TRUE;
        return TRUE;
    }
    s->Stride = w;
    s->Dc = CreateCompatibleDC(ref);
    s->TempBmp = s->Dc != NULL ? ThemeCreateDib32(ref, w, h, &s->Bits) : NULL;
    if (s->Dc == NULL || s->TempBmp == NULL || s->Bits == NULL)
    {
        if (s->TempBmp != NULL)
            DeleteObject(s->TempBmp);
        if (s->Dc != NULL)
            DeleteDC(s->Dc);
        ZeroMemory(s, sizeof(*s));
        return FALSE;
    }
    s->TempOld = (HBITMAP)SelectObject(s->Dc, s->TempBmp);
    return TRUE;
}

static void ThemeScratchEnd(CThemeScratch* s)
{
    if (s->Shared)
    {
        if (s->Saved != 0)
            RestoreDC(s->Dc, s->Saved);
        ThemeScratchDib.InUse = FALSE;
    }
    else if (s->Dc != NULL)
    {
        SelectObject(s->Dc, s->TempOld);
        DeleteObject(s->TempBmp);
        DeleteDC(s->Dc);
    }
    ZeroMemory(s, sizeof(*s));
}

// the dark radio / checkbox glyph into 'gr' (ThemeCheckGlyphRect) of 'dc'; 'check' = BM_GETCHECK
static void ThemeDrawOptionGlyph(HDC dc, const RECT& gr, int g, BOOL isCheckbox, BOOL enabled, LRESULT check)
{
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(DC_PEN));
    COLORREF oldPenColor = GetDCPenColor(dc);
    FillRect(dc, &gr, ThemeSysColorBrush(COLOR_BTNFACE));
    if (isCheckbox)
    {
        CThemeCheckInk ink = ThemeCheckGlyphInk(enabled != FALSE);
        FillRect(dc, &gr, ThemeSysColorBrush(ink.Fill));
        FrameRect(dc, &gr, ThemeSysColorBrush(ink.Border));
        int mark = ThemeCheckMarkOf(check);
        if (mark == tcmCheck)
        {
            POINT pts[3];
            ThemeCheckMarkPoints(gr, pts);
            int stroke = ThemeCheckStroke(g);
            COLORREF mc = ThemeSysColor(ink.Mark);
            SetDCPenColor(dc, mc);
            for (int i = 0; i < stroke; i++)
            {
                Polyline(dc, pts, 3);
                SetPixel(dc, pts[2].x, pts[2].y, mc); // Polyline leaves out the last point
                for (int k = 0; k < 3; k++)
                    pts[k].y++;
            }
        }
        else if (mark == tcmBar)
        {
            RECT bar = ThemeCheckBarRect(gr);
            FillRect(dc, &bar, ThemeSysColorBrush(ink.Mark));
        }
    }
    else
    {
        BOOL checked = (check & BST_CHECKED) != 0;
        HGDIOBJ oldBrush = SelectObject(dc, ThemeSysColorBrush(enabled ? COLOR_WINDOW : COLOR_BTNFACE));
        SetDCPenColor(dc, ThemeSysColor(COLOR_GRAYTEXT));
        Ellipse(dc, gr.left + 1, gr.top + 1, gr.right - 1, gr.bottom - 1);
        if (checked)
        {
            int dotIdx = enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT;
            RECT dr = gr;
            InflateRect(&dr, -(g / 3), -(g / 3));
            SelectObject(dc, ThemeSysColorBrush(dotIdx));
            SetDCPenColor(dc, ThemeSysColor(dotIdx));
            Ellipse(dc, dr.left, dr.top, dr.right, dr.bottom);
        }
        SelectObject(dc, oldBrush);
    }
    SetDCPenColor(dc, oldPenColor);
    SelectObject(dc, oldPen);
}

static void ThemePaintOptionButton(HWND hWnd, HDC hDC)
{
    RECT r;
    GetClientRect(hWnd, &r);
    int w = r.right;
    int h = r.bottom;
    if (w <= 0 || h <= 0)
        return;
    DWORD style = (DWORD)GetWindowLongPtr(hWnd, GWL_STYLE);
    BOOL isCheckbox = ThemeDarkButtonKind(true, style) == tbkCheckbox;
    BOOL enabled = IsWindowEnabled(hWnd);
    int g = ThemeCheckGlyphSize(SalDpiOfWindow(hWnd), h);
    RECT gr = ThemeCheckGlyphRect(w, h, g, (style & BS_LEFTTEXT) != 0);
    LRESULT check = SendMessage(hWnd, BM_GETCHECK, 0, 0);

    // rendered into the thread's 32-bit DIB (a disabled label's pixels can be remapped there), the
    // glyph square overlaid, then one BitBlt - faster than the native paint (see above)
    CThemeScratch s;
    if (!ThemeScratchBegin(hDC, w, h, &s))
        return;
    HDC memDC = s.Dc;
    DWORD* bits = s.Bits;
    int stride = s.Stride;
    // classic button paint does not erase: fill the face first;
    // the label colors then come from the parent's
    // WM_CTLCOLORSTATIC (already dark) during WM_PRINTCLIENT
    FillRect(memDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));
    DefSubclassProc(hWnd, WM_PRINTCLIENT, (WPARAM)memDC, PRF_CLIENT);

    // feature 512 (F-10): a checkbox keeps its native (DarkMode_Explorer) label, drawn #CCCCCC
    // when disabled - scaled to the grey text; only a disabled checkbox pays for it
    if (isCheckbox && !enabled)
    {
        GdiFlush();
        COLORREF face = ThemeSysColor(COLOR_BTNFACE);
        COLORREF ink = ThemeSysColor(COLOR_GRAYTEXT);
        ThemeRemapDisabledLabel(bits, w, h, gr, (GetRValue(face) + GetGValue(face) + GetBValue(face)) / 3,
                                (GetRValue(ink) + GetGValue(ink) + GetBValue(ink)) / 3, stride);
    }
    // feature 511: classic drawing etches a disabled label with the real 3D
    // highlight / shadow colours (white + #A0A0A0, brighter than the enabled
    // labels) - remap it to the flat dark grey of a disabled menu item
    else if (!enabled)
    {
        GdiFlush();
        COLORREF hil = GetSysColor(COLOR_3DHILIGHT);
        COLORREF sha = GetSysColor(COLOR_3DSHADOW);
        COLORREF face = ThemeSysColor(COLOR_BTNFACE);
        COLORREF ink = ThemeSysColor(COLOR_GRAYTEXT);
        for (int y = 0; y < h; y++)
        {
            DWORD* row = bits + (size_t)y * stride;
            for (int x = 0; x < w; x++)
            {
                DWORD p = row[x]; // 0x00RRGGBB
                COLORREF px = RGB((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF);
                COLORREF m = ThemeDisabledEtchRemap(px, hil, sha, face, ink);
                if (m != px)
                    row[x] = ((DWORD)GetRValue(m) << 16) | ((DWORD)GetGValue(m) << 8) | GetBValue(m);
            }
        }
    }

    // overlay the glyph square with a dark-drawn radio / checkbox
    ThemeDrawOptionGlyph(memDC, gr, g, isCheckbox, enabled, check);
    BitBlt(hDC, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    ThemeScratchEnd(&s);
}

static LRESULT CALLBACK ThemeRadioGlyphSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                    LPARAM lParam, UINT_PTR uIdSubclass,
                                                    DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_ERASEBKGND:
    {
        if (!IsDarkThemeActive())
            break;
        return TRUE; // WM_PAINT covers the whole client area
    }

    case BM_SETCHECK:
    case BM_SETSTATE:
    case WM_ENABLE:
    {
        // feature 512: a state change the button may draw at once with its classic glyph (the
        // light one) - repaint it through the overlay below
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        if (IsDarkThemeActive())
            InvalidateRect(hWnd, NULL, FALSE);
        return ret;
    }

    case WM_PRINTCLIENT:
    {
        // feature 512: a capture (PrintWindow, WM_PRINT) gets the overlaid look as well
        if (!IsDarkThemeActive() || (GetWindowLongPtr(hWnd, GWL_STYLE) & BS_PUSHLIKE))
            break;
        ThemePaintOptionButton(hWnd, (HDC)wParam);
        return 0;
    }

    case WM_PAINT:
    {
        if (!IsDarkThemeActive())
            break; // normal drawing

        DWORD fullStyle = (DWORD)GetWindowLongPtr(hWnd, GWL_STYLE);
        if (fullStyle & BS_PUSHLIKE)
            break; // push-like radios render as buttons - no glyph to overlay

        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        ThemePaintOptionButton(hWnd, hDC);
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeRadioGlyphSubclassProc, 7);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Feature 512 (F-12, F-13, F-15): the border of a field or a list in Dark, painted over the native
// non-client edge in window coordinates: the outer 1-px ring in 'borderIdx', the second ring of a
// 2-px client edge in 'innerIdx' (the field's own fill - no white line). The edge width follows the
// styles: WS_EX_CLIENTEDGE 2 px, WS_BORDER / WS_EX_STATICEDGE 1 px; no edge - nothing drawn.
static void ThemePaintFieldFrameDC(HWND hWnd, HDC dc, int borderIdx, int innerIdx)
{
    if (borderIdx < 0)
        return;
    LONG_PTR exStyle = GetWindowLongPtr(hWnd, GWL_EXSTYLE);
    LONG_PTR style = GetWindowLongPtr(hWnd, GWL_STYLE);
    BOOL client = (exStyle & WS_EX_CLIENTEDGE) != 0;
    if (!client && (style & WS_BORDER) == 0 && (exStyle & WS_EX_STATICEDGE) == 0)
        return;
    RECT w;
    GetWindowRect(hWnd, &w);
    OffsetRect(&w, -w.left, -w.top);
    FrameRect(dc, &w, ThemeSysColorBrush(borderIdx));
    if (client && innerIdx >= 0)
    {
        InflateRect(&w, -1, -1);
        FrameRect(dc, &w, ThemeSysColorBrush(innerIdx));
    }
}

static void ThemePaintFieldFrame(HWND hWnd, int borderIdx, int innerIdx)
{
    if (borderIdx < 0)
        return;
    HDC dc = GetWindowDC(hWnd);
    if (dc != NULL)
    {
        ThemePaintFieldFrameDC(hWnd, dc, borderIdx, innerIdx);
        ReleaseDC(hWnd, dc);
    }
}

// whether ThemePaintFieldFrameDC's rings cover the field's whole non-client area (no scrollbar, the
// client area inset by exactly the rings on every side) - themes_controls.h ThemeFieldRingsCoverEdge
static BOOL ThemeFieldBorderCoversEdge(HWND hWnd)
{
    LONG_PTR exStyle = GetWindowLongPtr(hWnd, GWL_EXSTYLE);
    LONG_PTR style = GetWindowLongPtr(hWnd, GWL_STYLE);
    int rings = (exStyle & WS_EX_CLIENTEDGE) ? 2 : (((style & WS_BORDER) || (exStyle & WS_EX_STATICEDGE)) ? 1 : 0);
    if (rings == 0 || (style & (WS_VSCROLL | WS_HSCROLL)))
        return FALSE;
    RECT w, c;
    GetWindowRect(hWnd, &w);
    GetClientRect(hWnd, &c);
    POINT o = {0, 0};
    ClientToScreen(hWnd, &o);
    return ThemeFieldRingsCoverEdge(rings, o.x - w.left, o.y - w.top, w.right - (o.x + c.right),
                                    w.bottom - (o.y + c.bottom), false);
}

// the focus of a field: the window itself or one of its children (a combo's edit, a picker's spin)
static BOOL ThemeHasFocusWithin(HWND hWnd)
{
    HWND f = GetFocus();
    return f != NULL && (f == hWnd || IsChild(hWnd, f));
}

// the remap of a native light rendering: grayscale pixels from white (the field) to black (the
// text) become the Dark field .. text range; strongly chromatic pixels stay when 'keepChromatic'
// (the date picker's segment selection) - the hot key control has no colour of its own, so there
// every pixel is remapped by its brightness, also its ClearType fringes (511 verification round 3:
// kept as on white they drew yellow / navy / cyan columns through the light text)
static void ThemeRemapGrayscaleField(DWORD* px, int count, BOOL keepChromatic)
{
    COLORREF fieldC = ThemeSysColor(COLOR_WINDOW);
    COLORREF textC = ThemeSysColor(COLOR_WINDOWTEXT);
    int field = GetRValue(fieldC); // both palette entries are gray
    int text = GetRValue(textC);
    int i;
    for (i = 0; i < count; i++)
    {
        DWORD p = px[i];
        int pr = (int)((p >> 16) & 0xFF);
        int pg = (int)((p >> 8) & 0xFF);
        int pb = (int)(p & 0xFF);
        int maxc = pr > pg ? (pr > pb ? pr : pb) : (pg > pb ? pg : pb);
        int minc = pr < pg ? (pr < pb ? pr : pb) : (pg < pb ? pg : pb);
        // keep strongly chromatic pixels (segment selection);
        // weakly tinted ClearType fringes are remapped smoothly
        if (keepChromatic && maxc - minc > 64)
            continue;
        int v = (pr + pg + pb) / 3;
        int nv = text + MulDiv(v, field - text, 255);
        px[i] = ((DWORD)nv << 16) | ((DWORD)nv << 8) | (DWORD)nv;
    }
}

static BOOL ThemeIsHotKeyControl(HWND hWnd)
{
    WCHAR cls[32];
    return GetClassNameW(hWnd, cls, _countof(cls)) > 0 && _wcsicmp(cls, HOTKEY_CLASSW) == 0;
}

// feature 511: msctls_hotkey32 paints nothing for WM_PRINTCLIENT (the Screen Capture dialog's
// hot key field was blank in Dark), and given a memory DC as WM_PAINT's wParam it still drew
// its text on the screen (review round 2: black text on a white box). So it paints itself as
// usual (its own BeginPaint / EndPaint), then its client area is read back from the window
// DC, remapped and put back; the caret is hidden meanwhile so that its XOR pixels are neither
// remapped nor left inverted
static void ThemePaintDarkHotKey(HWND hWnd)
{
    BOOL caretHidden = HideCaret(hWnd); // FALSE when the caret is not this window's
    RECT r;
    GetClientRect(hWnd, &r);
    int w = r.right;
    int h = r.bottom;
    // the whole field is painted anew on white: what is read back is then always the native
    // light rendering, never pixels this function already remapped (which would invert back)
    HDC hDC = (w > 0 && h > 0) ? GetDC(hWnd) : NULL;
    if (hDC != NULL)
        FillRect(hDC, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    InvalidateRect(hWnd, NULL, FALSE);
    DefSubclassProc(hWnd, WM_PAINT, 0, 0);
    if (hDC != NULL)
    {
        BITMAPINFO bi;
        memset(&bi, 0, sizeof(bi));
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h; // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* bits = NULL;
        HDC memDC = HANDLES(CreateCompatibleDC(hDC));
        HBITMAP hDib = HANDLES(CreateDIBSection(hDC, &bi, DIB_RGB_COLORS, &bits, NULL, 0));
        if (memDC != NULL && hDib != NULL && bits != NULL)
        {
            HBITMAP hOldBmp = (HBITMAP)SelectObject(memDC, hDib);
            BitBlt(memDC, 0, 0, w, h, hDC, 0, 0, SRCCOPY);
            GdiFlush();
            ThemeRemapGrayscaleField((DWORD*)bits, w * h, FALSE);
            BitBlt(hDC, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, hOldBmp);
        }
        if (hDib != NULL)
            HANDLES(DeleteObject(hDib));
        if (memDC != NULL)
            HANDLES(DeleteDC(memDC));
        ReleaseDC(hWnd, hDC);
    }
    if (caretHidden)
        ShowCaret(hWnd);
}

// SysDateTimePick32 and msctls_hotkey32 have no dark visual-style class and
// their classic fallback still paints with real system colors. A full owner
// redraw would lose the date picker's per-segment edit highlight (a
// functional cue), so instead the native rendering is captured into a DIB
// and its grayscale pixels are remapped (white -> dark field, black ->
// light text); strongly chromatic pixels - the blue segment selection - are
// preserved (feature 049). The Default theme passes through.
static LRESULT CALLBACK ThemeGrayscaleRemapSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                        LPARAM lParam, UINT_PTR uIdSubclass,
                                                        DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_ERASEBKGND:
    {
        if (!IsDarkThemeActive())
            break;
        return TRUE; // WM_PAINT covers the whole client area
    }

    case WM_NCPAINT:
    {
        // the WS_EX_CLIENTEDGE border is non-client - the client remap below
        // never touches it and it stays light (hotkey control in the Plugin
        // Keyboard Shortcuts dialog); redraw it with the dark bevel pair
        // (the 044 Find WM_NCPAINT precedent)
        if (!IsDarkThemeActive())
            break;
        DWORD exStyle = (DWORD)GetWindowLongPtr(hWnd, GWL_EXSTYLE);
        if ((exStyle & WS_EX_CLIENTEDGE) == 0)
            break;
        if (ThemeIsHotKeyControl(hWnd))
        {
            HDC hDC = GetWindowDC(hWnd);
            if (hDC != NULL)
            {
                RECT r;
                GetWindowRect(hWnd, &r);
                OffsetRect(&r, -r.left, -r.top);
                ThemeDrawEdge(hDC, &r, EDGE_SUNKEN, BF_RECT);
                ReleaseDC(hWnd, hDC);
            }
            return 0;
        }
        // feature 512 (F-15): the date / time picker takes the field border rule
        BOOL enabled = IsWindowEnabled(hWnd);
        ThemePaintFieldFrame(hWnd, ThemeFieldBorderIndex(true, enabled != FALSE, ThemeHasFocusWithin(hWnd) != FALSE),
                             ThemeFieldInnerIndex(true, enabled != FALSE));
        return 0;
    }

    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_ENABLE:
    case HKM_SETHOTKEY:
    {
        // feature 511 review round 2: the hot key control may draw its text straight on the
        // screen when its state changes; a repaint lets the remapped WM_PAINT below cover it
        if (!IsDarkThemeActive())
            break;
        if (!ThemeIsHotKeyControl(hWnd))
        {
            // feature 512 (F-15): the date picker's border follows its focus
            if (uMsg != WM_SETFOCUS && uMsg != WM_KILLFOCUS && uMsg != WM_ENABLE)
                break;
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            RedrawWindow(hWnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_NOCHILDREN);
            return res;
        }
        LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        InvalidateRect(hWnd, NULL, FALSE);
        return res;
    }

    case WM_PAINT:
    {
        if (!IsDarkThemeActive())
            break; // normal drawing

        if (ThemeIsHotKeyControl(hWnd))
        {
            ThemePaintDarkHotKey(hWnd);
            return 0;
        }

        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        RECT r;
        GetClientRect(hWnd, &r);
        int w = r.right;
        int h = r.bottom;
        if (w > 0 && h > 0)
        {
            BITMAPINFO bi;
            memset(&bi, 0, sizeof(bi));
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h; // top-down
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            void* bits = NULL;
            HDC memDC = HANDLES(CreateCompatibleDC(hDC));
            HBITMAP hDib = HANDLES(CreateDIBSection(hDC, &bi, DIB_RGB_COLORS, &bits, NULL, 0));
            if (memDC != NULL && hDib != NULL && bits != NULL)
            {
                HBITMAP hOldBmp = (HBITMAP)SelectObject(memDC, hDib);
                // the native painter assumes the light window background
                FillRect(memDC, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
                DefSubclassProc(hWnd, WM_PRINTCLIENT, (WPARAM)memDC, PRF_CLIENT);
                GdiFlush();
                // feature 512 (F-15): only the real highlight block (the edited segment) keeps a
                // colour - the Dark selection; every other pixel, the ClearType fringes too, is
                // remapped by its brightness; the grey text of a disabled picker (or of an empty
                // DTS_SHOWNONE one) becomes the flat disabled grey, drawn once
                BOOL enabled = IsWindowEnabled(hWnd);
                BOOL none = FALSE;
                if (enabled && (GetWindowLongPtr(hWnd, GWL_STYLE) & DTS_SHOWNONE))
                {
                    SYSTEMTIME st;
                    none = SendMessage(hWnd, DTM_GETSYSTEMTIME, 0, (LPARAM)&st) == GDT_NONE;
                }
                CThemeDatePickerColors dc;
                dc.RealHighlight = GetSysColor(COLOR_HIGHLIGHT);
                dc.RealGrayText = GetSysColor(COLOR_GRAYTEXT);
                dc.Field = ThemeSysColor(enabled ? COLOR_WINDOW : COLOR_BTNFACE);
                dc.Text = ThemeSysColor(COLOR_WINDOWTEXT);
                dc.Ink = ThemeSysColor(COLOR_GRAYTEXT);
                dc.Highlight = ThemeSysColor(COLOR_HIGHLIGHT);
                dc.HighlightText = ThemeSysColor(COLOR_HIGHLIGHTTEXT);
                ThemeRemapDatePicker((DWORD*)bits, w, h, dc, !enabled || none);
                // the themed picker draws its border inside the client area (a picker with a
                // non-client edge gets it in WM_NCPAINT above): the field border rule
                LONG_PTR exStyle = GetWindowLongPtr(hWnd, GWL_EXSTYLE);
                if ((exStyle & (WS_EX_CLIENTEDGE | WS_EX_STATICEDGE)) == 0 && (GetWindowLongPtr(hWnd, GWL_STYLE) & WS_BORDER) == 0)
                    FrameRect(memDC, &r, ThemeSysColorBrush(ThemeFieldBorderIndex(true, enabled != FALSE, ThemeHasFocusWithin(hWnd) != FALSE)));
                BitBlt(hDC, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
                SelectObject(memDC, hOldBmp);
            }
            if (hDib != NULL)
                HANDLES(DeleteObject(hDib));
            if (memDC != NULL)
                HANDLES(DeleteDC(memDC));
        }
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeGrayscaleRemapSubclassProc, 8);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

LRESULT ThemePaintDarkHeaderItem(HWND hHeader, LPNMCUSTOMDRAW cd)
{
    HDC hDC = cd->hdc;
    RECT r = cd->rc;

    // background: the header's own (dark) theme part, so hover and
    // pressed states match the default-painted area past the last column
    int state = HIS_NORMAL;
    if (cd->uItemState & CDIS_SELECTED)
        state = HIS_PRESSED;
    else if (cd->uItemState & CDIS_HOT)
        state = HIS_HOT;
    HTHEME hTheme = OpenThemeData(hHeader, L"Header");
    if (hTheme != NULL)
    {
        DrawThemeBackground(hTheme, hDC, HP_HEADERITEM, state, &r, NULL);
        CloseThemeData(hTheme);
    }
    else
        FillRect(hDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));

    WCHAR text[260];
    text[0] = 0;
    HDITEMW hdi;
    memset(&hdi, 0, sizeof(hdi));
    hdi.mask = HDI_TEXT | HDI_FORMAT;
    hdi.pszText = text;
    hdi.cchTextMax = _countof(text);
    SendMessage(hHeader, HDM_GETITEMW, cd->dwItemSpec, (LPARAM)&hdi);

    HFONT hFont = (HFONT)SendMessage(hHeader, WM_GETFONT, 0, 0);
    HFONT hOldFont = hFont != NULL ? (HFONT)SelectObject(hDC, hFont) : NULL;
    int oldBkMode = SetBkMode(hDC, TRANSPARENT);
    COLORREF textClr = ThemeSysColor(COLOR_BTNTEXT);
    COLORREF oldClr = SetTextColor(hDC, textClr);
    RECT tr = r;
    tr.left += 6;
    tr.right -= 6;
    UINT dt = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
    if ((hdi.fmt & HDF_JUSTIFYMASK) == HDF_RIGHT)
        dt |= DT_RIGHT;
    else if ((hdi.fmt & HDF_JUSTIFYMASK) == HDF_CENTER)
        dt |= DT_CENTER;
    DrawTextW(hDC, text, -1, &tr, dt);

    // feature 407: the sort arrow the default painting drew - a chevron at the
    // top centre, as Windows draws it in the light theme, in the label colour
    if (hdi.fmt & (HDF_SORTUP | HDF_SORTDOWN))
    {
        TEXTMETRICW tm;
        int fontHeight = GetTextMetricsW(hDC, &tm) ? tm.tmHeight : 16;
        CSalArrowPoints ap;
        if (SalSortArrowChevron(r.left, r.top, r.right, r.bottom, fontHeight, (hdi.fmt & HDF_SORTUP) != 0, &ap))
        {
            POINT pts[3];
            for (int i = 0; i < 3; i++)
            {
                pts[i].x = ap.X[i];
                pts[i].y = ap.Y[i];
            }
            HPEN pen = CreatePen(PS_SOLID, 1, textClr);
            if (pen != NULL)
            {
                HPEN oldPen = (HPEN)SelectObject(hDC, pen);
                Polyline(hDC, pts, 3);
                SetPixel(hDC, pts[2].x, pts[2].y, textClr); // Polyline leaves out the last point
                SelectObject(hDC, oldPen);
                DeleteObject(pen);
            }
        }
    }

    SetTextColor(hDC, oldClr);
    SetBkMode(hDC, oldBkMode);
    if (hOldFont != NULL)
        SelectObject(hDC, hOldFont);
    return CDRF_SKIPDEFAULT;
}

// The DarkMode_ItemsView header paints a dark background but keeps the light
// theme's BLACK label text (the app deliberately avoids the undocumented
// SetPreferredAppMode), so every listview header rendered "Name"/"Hot Key"
// etc. unreadably dark-on-dark. 044 fixed this for the Find window only, via
// its parent's NM_CUSTOMDRAW; feature 049 centralizes the same recipe: the
// listview (the header's parent) is subclassed and answers the header's
// NM_CUSTOMDRAW with a light-text repaint. The Default theme passes through.
static LRESULT CALLBACK ThemeListViewHeaderSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                        LPARAM lParam, UINT_PTR uIdSubclass,
                                                        DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_NOTIFY:
    {
        if (!IsDarkThemeActive())
            break;
        LPNMHDR nmh = (LPNMHDR)lParam;
        HWND hHeader = ListView_GetHeader(hWnd);
        if (hHeader == NULL || nmh->hwndFrom != hHeader || nmh->code != NM_CUSTOMDRAW)
            break;
        LPNMCUSTOMDRAW cd = (LPNMCUSTOMDRAW)lParam;
        if (cd->dwDrawStage == CDDS_PREPAINT)
            return CDRF_NOTIFYITEMDRAW;
        if (cd->dwDrawStage == CDDS_ITEMPREPAINT)
            return ThemePaintDarkHeaderItem(nmh->hwndFrom, cd);
        return CDRF_DODEFAULT;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeListViewHeaderSubclassProc, 9);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// ****************************************************************************
// Feature 512: fields, lists, push buttons, spins and list-view checkboxes in Dark
// (specs/512-dark-program-wide/review/consolidated.md, palette 1.3 - 1.6)

// the kinds of ThemeFieldFrameSubclassProc (its dwRefData)
#define THEME_FRAME_EDIT 1  // text box: border by state (L1 rest, L2 focused, disabled)
#define THEME_FRAME_LIST 2  // list box / list view / tree in a dialog: L1 + inner field fill
#define THEME_FRAME_COMBO 3 // combo box: the 1-px outline in the client area by state

// a disabled combo box (F-17): the face, the disabled border, the flat grey text and chevron - the
// look of a disabled text box (049); owner-drawn and simple combos keep the native paint
static BOOL ThemeComboOwnPaintDisabled(HWND hWnd)
{
    if (IsWindowEnabled(hWnd))
        return FALSE;
    DWORD style = (DWORD)GetWindowLongPtr(hWnd, GWL_STYLE);
    if (style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE))
        return FALSE;
    return (style & 3) != CBS_SIMPLE;
}

static void ThemePaintDisabledCombo(HWND hWnd, HDC hDC)
{
    RECT r;
    GetClientRect(hWnd, &r);
    FillRect(hDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));
    COMBOBOXINFO cbi;
    memset(&cbi, 0, sizeof(cbi));
    cbi.cbSize = sizeof(cbi);
    BOOL haveInfo = GetComboBoxInfo(hWnd, &cbi);
    int dpi = SalDpiOfWindow(hWnd);
    DWORD style = (DWORD)GetWindowLongPtr(hWnd, GWL_STYLE);
    if ((style & 3) == CBS_DROPDOWNLIST)
    {
        // the selected item's text (an editable combo's edit child paints its own text, 049)
        int sel = (int)SendMessageW(hWnd, CB_GETCURSEL, 0, 0);
        if (sel >= 0)
        {
            int len = (int)SendMessageW(hWnd, CB_GETLBTEXTLEN, sel, 0);
            if (len > 0)
            {
                WCHAR stackBuf[256];
                WCHAR* text = len + 1 <= _countof(stackBuf) ? stackBuf : (WCHAR*)malloc(((size_t)len + 1) * sizeof(WCHAR));
                if (text != NULL)
                {
                    text[0] = 0;
                    SendMessageW(hWnd, CB_GETLBTEXT, sel, (LPARAM)text);
                    RECT tr = haveInfo ? cbi.rcItem : r;
                    tr.left += ThemeScaleInset(2, dpi);
                    HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
                    HFONT hOldFont = hFont != NULL ? (HFONT)SelectObject(hDC, hFont) : NULL;
                    int oldBkMode = SetBkMode(hDC, TRANSPARENT);
                    COLORREF oldClr = SetTextColor(hDC, ThemeSysColor(COLOR_GRAYTEXT));
                    DrawTextW(hDC, text, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
                    SetTextColor(hDC, oldClr);
                    SetBkMode(hDC, oldBkMode);
                    if (hOldFont != NULL)
                        SelectObject(hDC, hOldFont);
                    if (text != stackBuf)
                        free(text);
                }
            }
        }
    }
    if (haveInfo && cbi.rcButton.right > cbi.rcButton.left)
    {
        POINT pts[3];
        ThemeChevronPoints(cbi.rcButton, dpi, pts);
        HPEN pen = HANDLES(CreatePen(PS_SOLID, 1, ThemeSysColor(COLOR_GRAYTEXT)));
        if (pen != NULL)
        {
            HPEN hOldPen = (HPEN)SelectObject(hDC, pen);
            Polyline(hDC, pts, 3);
            SetPixel(hDC, pts[2].x, pts[2].y, ThemeSysColor(COLOR_GRAYTEXT));
            SelectObject(hDC, hOldPen);
            HANDLES(DeleteObject(pen));
        }
    }
    FrameRect(hDC, &r, ThemeSysColorBrush(ThemeFieldBorderIndex(true, false, false)));
}

static int ThemeComboBorderIndex(HWND hWnd)
{
    BOOL focused = ThemeHasFocusWithin(hWnd) || SendMessage(hWnd, CB_GETDROPPEDSTATE, 0, 0) != 0;
    return ThemeFieldBorderIndex(true, IsWindowEnabled(hWnd) != FALSE, focused != FALSE);
}

static LRESULT CALLBACK ThemeFieldFrameSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                    LPARAM lParam, UINT_PTR uIdSubclass,
                                                    DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_NCPAINT:
    {
        if (!IsDarkThemeActive() || dwRefData == THEME_FRAME_COMBO)
            break;
        BOOL enabled = IsWindowEnabled(hWnd);
        if (dwRefData == THEME_FRAME_EDIT && ThemeFieldBorderCoversEdge(hWnd))
        {
            // checker iteration 2 (speed): the border's rings are the whole non-client area - the
            // native edge under them would be painted over at once (an edit 0.26 -> 0.34 ms per
            // repaint with both, probe/diagcmp512.py dp3h1,dp3h2 dp3f1,dp3f2)
            ThemePaintFieldFrame(hWnd, ThemeFieldBorderIndex(true, enabled != FALSE, GetFocus() == hWnd),
                                 ThemeFieldInnerIndex(true, enabled != FALSE));
            return 0;
        }
        // the native edge first (it may also draw the scrollbars), then the border over it
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        if (dwRefData == THEME_FRAME_EDIT)
            ThemePaintFieldFrame(hWnd, ThemeFieldBorderIndex(true, enabled != FALSE, GetFocus() == hWnd),
                                 ThemeFieldInnerIndex(true, enabled != FALSE));
        else
            ThemePaintFieldFrame(hWnd, ThemeListBorderIndex(true), COLOR_WINDOW);
        return ret;
    }

    case WM_PRINT:
    {
        // a capture of the whole window (WM_PRINT with PRF_NONCLIENT) gets the same border
        if (!IsDarkThemeActive() || dwRefData == THEME_FRAME_COMBO || (lParam & PRF_NONCLIENT) == 0)
            break;
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        BOOL enabled = IsWindowEnabled(hWnd);
        if (dwRefData == THEME_FRAME_EDIT)
            ThemePaintFieldFrameDC(hWnd, (HDC)wParam, ThemeFieldBorderIndex(true, enabled != FALSE, GetFocus() == hWnd),
                                   ThemeFieldInnerIndex(true, enabled != FALSE));
        else
            ThemePaintFieldFrameDC(hWnd, (HDC)wParam, ThemeListBorderIndex(true), COLOR_WINDOW);
        return ret;
    }

    case WM_PAINT:
    {
        if (!IsDarkThemeActive() || dwRefData != THEME_FRAME_COMBO ||
            (GetWindowLongPtr(hWnd, GWL_STYLE) & 3) == CBS_SIMPLE) // a simple combo: no outline of its own
            break;
        if (ThemeComboOwnPaintDisabled(hWnd))
        {
            PAINTSTRUCT ps;
            HDC hDC = BeginPaint(hWnd, &ps);
            ThemePaintDisabledCombo(hWnd, hDC);
            EndPaint(hWnd, &ps);
            return 0;
        }
        // the native paint, then its 1-px outline in the state's line (a post-paint on the
        // validated window - nothing is invalidated here)
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        HDC hDC = GetDC(hWnd);
        if (hDC != NULL)
        {
            RECT r;
            GetClientRect(hWnd, &r);
            FrameRect(hDC, &r, ThemeSysColorBrush(ThemeComboBorderIndex(hWnd)));
            ReleaseDC(hWnd, hDC);
        }
        return ret;
    }

    case WM_PRINTCLIENT:
    {
        if (!IsDarkThemeActive() || dwRefData != THEME_FRAME_COMBO ||
            (GetWindowLongPtr(hWnd, GWL_STYLE) & 3) == CBS_SIMPLE) // a simple combo: no outline of its own
            break;
        HDC hDC = (HDC)wParam;
        if (ThemeComboOwnPaintDisabled(hWnd))
        {
            ThemePaintDisabledCombo(hWnd, hDC);
            return 0;
        }
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        RECT r;
        GetClientRect(hWnd, &r);
        FrameRect(hDC, &r, ThemeSysColorBrush(ThemeComboBorderIndex(hWnd)));
        return ret;
    }

    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
    case WM_COMMAND:
    case CB_SHOWDROPDOWN:
    {
        if (!IsDarkThemeActive() || dwRefData == THEME_FRAME_LIST)
            break;
        if (uMsg == WM_COMMAND && (dwRefData != THEME_FRAME_COMBO ||
                                   (HIWORD(wParam) != EN_SETFOCUS && HIWORD(wParam) != EN_KILLFOCUS)))
            break;
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        // the border follows the focus: a combo repaints (its outline is client), an edit gets its
        // non-client border drawn at once (the native edge may already be on the screen)
        if (dwRefData == THEME_FRAME_COMBO)
            InvalidateRect(hWnd, NULL, FALSE);
        else
        {
            BOOL enabled = IsWindowEnabled(hWnd);
            ThemePaintFieldFrame(hWnd, ThemeFieldBorderIndex(true, enabled != FALSE, GetFocus() == hWnd),
                                 ThemeFieldInnerIndex(true, enabled != FALSE));
        }
        return ret;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeFieldFrameSubclassProc, 10);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Native push buttons (F-18): DarkMode_Explorer draws a #9B9B9B ring at rest and a white one for
// the default or focused button. The button is rendered natively into a memory DIB and the
// neutral pixels of its outer band lighter than the face are remapped by brightness to the
// state's line: rest L1, default or focused L2, disabled COLOR_BTNHIGHLIGHT. The core's own
// owner-drawn CButton (attached as a CWindow, F-19) paints itself and is left alone.
static LRESULT CALLBACK ThemePushRingSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                  LPARAM lParam, UINT_PTR uIdSubclass,
                                                  DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_ERASEBKGND:
    {
        if (!IsDarkThemeActive() || WindowsManager.GetWindowPtr(hWnd) != NULL)
            break;
        return TRUE; // WM_PAINT covers the whole client area
    }

    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
    case BM_SETSTATE:
    case BM_SETSTYLE:
    case WM_CAPTURECHANGED:
    case WM_MOUSELEAVE:
    {
        // the button may draw a state change at once - repaint it through the remap below
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        if (IsDarkThemeActive() && WindowsManager.GetWindowPtr(hWnd) == NULL)
            InvalidateRect(hWnd, NULL, FALSE);
        return ret;
    }

    case WM_PAINT:
    {
        if (!IsDarkThemeActive() || WindowsManager.GetWindowPtr(hWnd) != NULL)
            break;
        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        RECT r;
        GetClientRect(hWnd, &r);
        int w = r.right;
        int h = r.bottom;
        CThemeScratch s; // the thread's reused DIB (checker round 1, S-1 / S-2)
        if (w > 0 && h > 0 && ThemeScratchBegin(hDC, w, h, &s))
        {
            HDC memDC = s.Dc;
            DWORD* bits = s.Bits;
            {
                FillRect(memDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));
                DefSubclassProc(hWnd, WM_PRINTCLIENT, (WPARAM)memDC, PRF_CLIENT | PRF_ERASEBKGND);
                GdiFlush();
                BOOL emphasized = GetFocus() == hWnd ||
                                  (GetWindowLongPtr(hWnd, GWL_STYLE) & BS_TYPEMASK) == BS_DEFPUSHBUTTON;
                int target = ThemePushRingIndex(true, IsWindowEnabled(hWnd) != FALSE, emphasized != FALSE);
                COLORREF tc = ThemeSysColor(target);
                COLORREF fc = ThemeSysColor(COLOR_BTNFACE);
                ThemeRemapPushRing((DWORD*)bits, w, h, THEME_PUSH_RING_BAND, // the same at every scaling (550)
                                   (GetRValue(fc) + GetGValue(fc) + GetBValue(fc)) / 3,
                                   (GetRValue(tc) + GetGValue(tc) + GetBValue(tc)) / 3, s.Stride);
                BitBlt(hDC, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
            }
            ThemeScratchEnd(&s);
        }
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemePushRingSubclassProc, 11);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// List-view checkboxes (F-11): the Dark state images are installed for every list view with
// LVS_EX_CHECKBOXES - also when a dialog sets the style in its WM_INITDIALOG, after the dialog was
// themed (NotifDlgJustCreated runs first), and again when the list view replaced our list with a
// native one (turning the style off and on). The property holds our image list.
static void ThemeInstallDarkCheckboxes(HWND hList)
{
    if (!(ListView_GetExtendedListViewStyle(hList) & LVS_EX_CHECKBOXES))
        return;
    HIMAGELIST ours = (HIMAGELIST)GetPropA(hList, THEME_DARKCHK_PROP);
    HIMAGELIST current = ListView_GetImageList(hList, LVSIL_STATE);
    if (ours != NULL && current == ours)
        return; // installed and still in place
    // checker round 1: the cells keep the size of the list it replaces (the native list's 13 x 13 at
    // 96 DPI, filled by its glyph) - a 16-px cell moved every row's text and icon 3 px to the right and
    // cut one more character of a shortened column
    int cx = 0, cy = 0;
    HIMAGELIST hIL = NULL;
    if (current != NULL && ImageList_GetIconSize(current, &cx, &cy) && cx > 0 && cy > 0)
        hIL = CreateCheckboxImagelistEx(cx, cy, cx < cy ? cx : cy);
    else
        hIL = CreateCheckboxImagelist(GetIconSizeForSystemDPI(ICONSIZE_16));
    if (hIL != NULL)
    {
        HIMAGELIST hOld = ListView_SetImageList(hList, hIL, LVSIL_STATE);
        if (hOld != NULL && hOld != hIL)
            ImageList_Destroy(hOld); // detached native list
        SetPropA(hList, THEME_DARKCHK_PROP, (HANDLE)hIL);
    }
}

static LRESULT CALLBACK ThemeListViewCheckSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                       LPARAM lParam, UINT_PTR uIdSubclass,
                                                       DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case LVM_SETEXTENDEDLISTVIEWSTYLE:
    {
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        if (IsDarkThemeActive())
            ThemeInstallDarkCheckboxes(hWnd);
        return ret;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeListViewCheckSubclassProc, 12);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// The spin / up-down control (F-14): Windows draws its buttons light (no dark class renders it in
// the palette), so Dark paints it: both buttons in the field's fill (hot or pressed:
// COLOR_BTNHIGHLIGHT), the outline and the divider L1, the arrows in the text colour (disabled:
// COLOR_GRAYTEXT); geometry and inks from themes_controls.h
static void ThemePaintSpin(HWND hWnd, HDC hDC)
{
    RECT r;
    GetClientRect(hWnd, &r);
    if (r.right <= 0 || r.bottom <= 0)
        return;
    BOOL horz = (GetWindowLongPtr(hWnd, GWL_STYLE) & UDS_HORZ) != 0;
    BOOL enabled = IsWindowEnabled(hWnd);
    // hot: the half under the mouse (the window under the cursor is this one, or it holds the
    // capture while a button is pressed)
    POINT screen;
    GetCursorPos(&screen);
    POINT cur = screen;
    ScreenToClient(hWnd, &cur);
    BOOL inside = PtInRect(&r, cur) && (WindowFromPoint(screen) == hWnd || GetCapture() == hWnd);
    RECT part[2];
    part[0] = r; // up / left
    part[1] = r; // down / right
    if (horz)
    {
        part[0].right = r.right / 2;
        part[1].left = part[0].right;
    }
    else
    {
        part[0].bottom = r.bottom / 2;
        part[1].top = part[0].bottom;
    }
    int dpi = SalDpiOfWindow(hWnd);
    for (int i = 0; i < 2; i++)
    {
        BOOL hot = inside && PtInRect(&part[i], cur);
        CThemeSpinInk ink = ThemeSpinInk(enabled != FALSE, hot != FALSE);
        FillRect(hDC, &part[i], ThemeSysColorBrush(ink.Fill));
        POINT pts[3];
        int dir = horz ? (i == 0 ? tadLeft : tadRight) : (i == 0 ? tadUp : tadDown);
        ThemeSpinArrowPoints(part[i], dir, dpi, pts);
        HBRUSH arrow = ThemeSysColorBrush(ink.Arrow);
        HPEN pen = HANDLES(CreatePen(PS_SOLID, 1, ThemeSysColor(ink.Arrow)));
        if (pen != NULL)
        {
            HPEN hOldPen = (HPEN)SelectObject(hDC, pen);
            HBRUSH hOldBrush = (HBRUSH)SelectObject(hDC, arrow);
            Polygon(hDC, pts, 3);
            SelectObject(hDC, hOldBrush);
            SelectObject(hDC, hOldPen);
            HANDLES(DeleteObject(pen));
        }
    }
    HBRUSH line = ThemeSysColorBrush(ThemeSpinInk(true, false).Line);
    FrameRect(hDC, &r, line);
    RECT div = r;
    if (horz)
    {
        div.left = part[0].right;
        div.right = div.left + 1;
    }
    else
    {
        div.top = part[0].bottom;
        div.bottom = div.top + 1;
    }
    FillRect(hDC, &div, line);
}

static LRESULT CALLBACK ThemeSpinSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                              LPARAM lParam, UINT_PTR uIdSubclass,
                                              DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_ERASEBKGND:
    {
        if (!IsDarkThemeActive())
            break;
        return TRUE;
    }

    case WM_PAINT:
    {
        if (!IsDarkThemeActive())
            break;
        PAINTSTRUCT ps;
        HDC hDC = BeginPaint(hWnd, &ps);
        ThemePaintSpin(hWnd, hDC);
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_PRINTCLIENT:
    {
        if (!IsDarkThemeActive())
            break;
        ThemePaintSpin(hWnd, (HDC)wParam);
        return 0;
    }

    case WM_MOUSEMOVE:
    case WM_MOUSELEAVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
    case WM_ENABLE:
    {
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        if (IsDarkThemeActive())
        {
            if (uMsg == WM_MOUSEMOVE)
            {
                TRACKMOUSEEVENT tme;
                memset(&tme, 0, sizeof(tme));
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hWnd;
                TrackMouseEvent(&tme);
            }
            InvalidateRect(hWnd, NULL, FALSE);
        }
        return ret;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeSpinSubclassProc, 13);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// whether a control lies in a dialog (its top-level window is of the dialog class): the field and
// list border rules are dialog rules; the main window's chrome (044 / 418) is not touched
static BOOL ThemeIsInDialog(HWND hWnd)
{
    HWND root = GetAncestor(hWnd, GA_ROOT);
    char cls[16];
    return root != NULL && GetClassNameA(root, cls, _countof(cls)) > 0 && strcmp(cls, "#32770") == 0;
}

// installs (Dark, in a dialog) or removes a ThemeFieldFrameSubclassProc of the given kind and has
// the non-client border repainted
static void ThemeSetFieldFrame(HWND hChild, BOOL dark, int kind)
{
    BOOL changed;
    if (dark && ThemeIsInDialog(hChild))
        changed = SetWindowSubclass(hChild, ThemeFieldFrameSubclassProc, 10, (DWORD_PTR)kind);
    else
        changed = RemoveWindowSubclass(hChild, ThemeFieldFrameSubclassProc, 10);
    if (changed && kind != THEME_FRAME_COMBO)
        SetWindowPos(hChild, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static BOOL CALLBACK ThemeApplyChildEnumProc(HWND hChild, LPARAM lParam)
{
    BOOL dark = (BOOL)lParam;
    char className[64];
    if (GetClassNameA(hChild, className, _countof(className)) == 0)
        return TRUE;

    if (_stricmp(className, "Button") == 0)
    {
        // the DarkMode_Explorer Button theme renders push buttons and
        // checkboxes with light label text, but radio buttons and group
        // boxes keep the theme's black text (unreadable on the dark
        // background) - strip those to classic drawing, which honors the
        // WM_CTLCOLORSTATIC text color from ThemeHandleCtlColor
        // feature 512 (F-09): checkboxes (not push-like) get the radios' glyph overlay
        // (DarkMode_Explorer filled a checked box with the accent colour) but keep DarkMode_Explorer
        // for the rest: classic drawing put the label 2 px further right and cut the end of a
        // label that fills the control (round 1 regression); push buttons keep DarkMode_Explorer
        // with their ring remapped (F-18)
        int kind = ThemeDarkButtonKind(true, (DWORD)GetWindowLongPtr(hChild, GWL_STYLE));
        if (kind == tbkCheckbox)
        {
            SetWindowTheme(hChild, dark ? L"DarkMode_Explorer" : NULL, NULL);
            if (dark)
                SetWindowSubclass(hChild, ThemeRadioGlyphSubclassProc, 7, 0);
            else
                RemoveWindowSubclass(hChild, ThemeRadioGlyphSubclassProc, 7);
        }
        else if (kind == tbkRadio || kind == tbkGroupBox)
        {
            SetWindowTheme(hChild, dark ? L"" : NULL, dark ? L"" : NULL);
            // classic drawing gets the label color right but paints its
            // chrome (etched frame / radio glyph) with real system colors -
            // repaint those parts dark (see the subclasses above)
            if (kind == tbkGroupBox)
            {
                if (dark)
                    SetWindowSubclass(hChild, ThemeGroupBoxSubclassProc, 6, 0);
                else
                    RemoveWindowSubclass(hChild, ThemeGroupBoxSubclassProc, 6);
            }
            else
            {
                if (dark)
                    SetWindowSubclass(hChild, ThemeRadioGlyphSubclassProc, 7, 0);
                else
                    RemoveWindowSubclass(hChild, ThemeRadioGlyphSubclassProc, 7);
            }
        }
        else
        {
            SetWindowTheme(hChild, dark ? L"DarkMode_Explorer" : NULL, NULL);
            if (kind == tbkPushButton)
            {
                if (dark)
                    SetWindowSubclass(hChild, ThemePushRingSubclassProc, 11, 0);
                else
                    RemoveWindowSubclass(hChild, ThemePushRingSubclassProc, 11);
            }
        }
    }
    else if (_stricmp(className, "Edit") == 0)
    {
        // DarkMode_CFD keeps the edit border dark - DarkMode_Explorer has no
        // dark Edit border part and falls back to the light frame (feature
        // 044; same class the command line and the combo boxes already use).
        // Edits with their own scrollbars keep DarkMode_Explorer, which is
        // the class that darkens scrollbars.
        DWORD editStyle = (DWORD)GetWindowLongPtr(hChild, GWL_STYLE);
        if (editStyle & (WS_VSCROLL | WS_HSCROLL))
            SetWindowTheme(hChild, dark ? L"DarkMode_Explorer" : NULL, NULL);
        else
            SetWindowTheme(hChild, dark ? L"DarkMode_CFD" : NULL, NULL);
        // flat repaint of disabled edits (see the subclass above); inert
        // while the control is enabled or Default is active
        if (dark)
            SetWindowSubclass(hChild, ThemeFlatDisabledEditSubclassProc, 4, 0);
        else
            RemoveWindowSubclass(hChild, ThemeFlatDisabledEditSubclassProc, 4);
        // feature 512 (F-12): the border by state - rest L1, focused L2, disabled
        ThemeSetFieldFrame(hChild, dark, THEME_FRAME_EDIT);
    }
    else if (_stricmp(className, "ListBox") == 0)
    {
        SetWindowTheme(hChild, dark ? L"DarkMode_Explorer" : NULL, NULL);
        ThemeSetFieldFrame(hChild, dark, THEME_FRAME_LIST); // feature 512 (F-13)
    }
    else if (_stricmp(className, "ScrollBar") == 0)
    {
        SetWindowTheme(hChild, dark ? L"DarkMode_Explorer" : NULL, NULL);
    }
    else if (_stricmp(className, UPDOWN_CLASSA) == 0)
    {
        // feature 512 (F-14): the spin buttons painted in the palette (see the subclass above)
        if (dark)
            SetWindowSubclass(hChild, ThemeSpinSubclassProc, 13, 0);
        else
            RemoveWindowSubclass(hChild, ThemeSpinSubclassProc, 13);
    }
    else if (_stricmp(className, "Static") == 0)
    {
        DWORD type = (DWORD)GetWindowLongPtr(hChild, GWL_STYLE) & SS_TYPEMASK;
        if (type == SS_ETCHEDHORZ || type == SS_ETCHEDVERT || type == SS_ETCHEDFRAME)
        {
            // etched separator lines self-draw with real 3D system colors;
            // repaint them with the dark bevel pair (see the subclass above)
            if (dark)
                SetWindowSubclass(hChild, ThemeEtchedLineSubclassProc, 3, 0);
            else
                RemoveWindowSubclass(hChild, ThemeEtchedLineSubclassProc, 3);
        }
        else
        {
            // flat repaint of disabled labels (see the subclass above); the
            // subclass is inert while the control is enabled or Default is active
            if (dark)
                SetWindowSubclass(hChild, ThemeFlatDisabledTextSubclassProc, 2, 0);
            else
                RemoveWindowSubclass(hChild, ThemeFlatDisabledTextSubclassProc, 2);
        }
    }
    else if (_stricmp(className, "msctls_statusbar32") == 0)
    {
        // dark repaint of the whole status bar (see the subclass above);
        // pure passthrough while Default is active
        if (dark)
            SetWindowSubclass(hChild, ThemeStatusBarSubclassProc, 5, 0);
        else
            RemoveWindowSubclass(hChild, ThemeStatusBarSubclassProc, 5);
    }
    else if (_stricmp(className, "ComboBox") == 0 ||
             _stricmp(className, "ComboBoxEx32") == 0)
    {
        SetWindowTheme(hChild, dark ? L"DarkMode_CFD" : NULL, NULL);
        // feature 512 (F-12, F-17): the outline by state, a disabled combo drawn flat
        if (_stricmp(className, "ComboBox") == 0)
            ThemeSetFieldFrame(hChild, dark, THEME_FRAME_COMBO);
    }
    else if (_stricmp(className, "SysDateTimePick32") == 0 ||
             _stricmp(className, "msctls_hotkey32") == 0)
    {
        // no dark visual-style class exists for these controls; repaint by
        // grayscale remap of the native rendering (see the subclass above)
        if (dark)
            SetWindowSubclass(hChild, ThemeGrayscaleRemapSubclassProc, 8, 0);
        else
            RemoveWindowSubclass(hChild, ThemeGrayscaleRemapSubclassProc, 8);
    }
    else if (_stricmp(className, "msctls_progress32") == 0)
    {
        // the themed progress bar ignores PBM_SETBKCOLOR/PBM_SETBARCOLOR;
        // strip its visual style in the dark theme so the classic renderer
        // honors the dark track/bar colors (the 044 Find recipe, central
        // since 049); the Default theme restores the native themed look
        if (dark)
        {
            SetWindowTheme(hChild, L"", L"");
            SendMessage(hChild, PBM_SETBKCOLOR, 0, (LPARAM)ThemeSysColor(COLOR_BTNSHADOW));
            SendMessage(hChild, PBM_SETBARCOLOR, 0, (LPARAM)ThemeSysColor(COLOR_HIGHLIGHT));
        }
        else
        {
            SetWindowTheme(hChild, NULL, NULL);
            SendMessage(hChild, PBM_SETBKCOLOR, 0, (LPARAM)CLR_DEFAULT);
            SendMessage(hChild, PBM_SETBARCOLOR, 0, (LPARAM)CLR_DEFAULT);
        }
    }
    else if (_stricmp(className, WC_LISTVIEWA) == 0)
    {
        SetWindowTheme(hChild, dark ? L"DarkMode_Explorer" : NULL, NULL);
        COLORREF bk = dark ? ThemeSysColor(COLOR_WINDOW) : GetSysColor(COLOR_WINDOW);
        COLORREF tx = dark ? ThemeSysColor(COLOR_WINDOWTEXT) : GetSysColor(COLOR_WINDOWTEXT);
        ListView_SetBkColor(hChild, bk);
        ListView_SetTextBkColor(hChild, bk);
        ListView_SetTextColor(hChild, tx);
        HWND hHeader = ListView_GetHeader(hChild);
        if (hHeader != NULL)
        {
            SetWindowTheme(hHeader, dark ? L"DarkMode_ItemsView" : NULL, NULL);
            // the DarkMode_ItemsView header keeps black label text; repaint
            // the labels via the header's NM_CUSTOMDRAW answered at the
            // listview level (see the subclass above)
            if (dark)
                SetWindowSubclass(hChild, ThemeListViewHeaderSubclassProc, 9, 0);
            else
                RemoveWindowSubclass(hChild, ThemeListViewHeaderSubclassProc, 9);
            InvalidateRect(hHeader, NULL, TRUE);
        }
        // the native LVS_EX_CHECKBOXES state glyphs are light-theme bitmaps;
        // swap in the theme-aware generated pair (feature 049). Only dark
        // installs it and only a previously darkened listview is restored,
        // so a light-theme run never touches native state (passthrough).
        // The listview owns and destroys the current state image list at
        // window destruction (no LVS_SHAREIMAGELISTS anywhere).
        // Feature 512 (F-11): also when the style is set after the theming (the dialogs set it in
        // their WM_INITDIALOG, after NotifDlgJustCreated themed them) - the subclass watches it
        if (dark)
            SetWindowSubclass(hChild, ThemeListViewCheckSubclassProc, 12, 0);
        else
            RemoveWindowSubclass(hChild, ThemeListViewCheckSubclassProc, 12);
        ThemeSetFieldFrame(hChild, dark, THEME_FRAME_LIST); // feature 512 (F-13)
        if (ListView_GetExtendedListViewStyle(hChild) & LVS_EX_CHECKBOXES)
        {
            if (dark)
                ThemeInstallDarkCheckboxes(hChild);
            else if (GetPropA(hChild, THEME_DARKCHK_PROP) != NULL)
            {
                // regenerate light glyphs without re-toggling the extended
                // style (a style toggle would reset the item check states); feature 512: in the
                // cell size of the list it replaces (the row layout stays)
                int cx = 0, cy = 0;
                HIMAGELIST cur = ListView_GetImageList(hChild, LVSIL_STATE);
                HIMAGELIST hIL = (cur != NULL && ImageList_GetIconSize(cur, &cx, &cy) && cx > 0 && cy > 0)
                                     ? CreateCheckboxImagelistEx(cx, cy, 0)
                                     : CreateCheckboxImagelist(GetIconSizeForSystemDPI(ICONSIZE_16));
                if (hIL != NULL)
                {
                    HIMAGELIST hOld = ListView_SetImageList(hChild, hIL, LVSIL_STATE);
                    if (hOld != NULL)
                        ImageList_Destroy(hOld); // our dark list
                    RemovePropA(hChild, THEME_DARKCHK_PROP);
                }
            }
        }
    }
    else if (_stricmp(className, WC_TREEVIEWA) == 0)
    {
        SetWindowTheme(hChild, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
        TreeView_SetBkColor(hChild, dark ? ThemeSysColor(COLOR_WINDOW) : (COLORREF)-1);
        TreeView_SetTextColor(hChild, dark ? ThemeSysColor(COLOR_WINDOWTEXT) : (COLORREF)-1);
        ThemeSetFieldFrame(hChild, dark, THEME_FRAME_LIST); // feature 512 (F-13)
    }
    else if (_stricmp(className, WC_HEADERA) == 0)
    {
        SetWindowTheme(hChild, dark ? L"DarkMode_ItemsView" : NULL, NULL);
    }
    else
    {
        // custom windows with standard (non-client) scrollbars - panels,
        // viewers, edit-list boxes: the DarkMode_Explorer theme darkens the
        // scrollbars without touching the self-painted client area
        DWORD style = (DWORD)GetWindowLongPtr(hChild, GWL_STYLE);
        if (style & (WS_VSCROLL | WS_HSCROLL))
            SetWindowTheme(hChild, dark ? L"DarkMode_Explorer" : NULL, NULL);
    }
    InvalidateRect(hChild, NULL, TRUE);
    return TRUE;
}

void ThemeApplyToDialog(HWND hDialog)
{
    if (hDialog == NULL)
        return;
    if ((GetWindowLongPtrW(hDialog, GWL_STYLE) & WS_CHILD) == 0)
        SetPropA(hDialog, THEME_DIALOG_PROP, (HANDLE)1); // feature 552: follows a switch
    BOOL dark = IsDarkThemeActive();
    if (!dark && GetPropA(hDialog, THEME_DARKENED_PROP) == NULL)
        return; // Default theme + never darkened: strict no-op (passthrough)

    ThemeApplyTitle(hDialog);
    EnumChildWindows(hDialog, ThemeApplyChildEnumProc, (LPARAM)dark);
    if (dark)
        SetPropA(hDialog, THEME_DARKENED_PROP, (HANDLE)1);
    else
        RemovePropA(hDialog, THEME_DARKENED_PROP);
    InvalidateRect(hDialog, NULL, TRUE);
}

void ThemeApplyToWindowTree(HWND hWnd)
{
    if (hWnd == NULL || !IsDarkThemeActive())
        return; // freshly created controls are native in the Default theme;
                // live switches restore through ThemeApplyToDialog (which
                // tracks THEME_DARKENED_PROP), so light stays a pure no-op

    ThemeApplyChildEnumProc(hWnd, (LPARAM)TRUE);
    EnumChildWindows(hWnd, ThemeApplyChildEnumProc, (LPARAM)TRUE);
}

void ThemeApplyToTooltip(HWND hTooltip)
{
    if (hTooltip == NULL)
        return;
    if (IsDarkThemeActive())
    {
        // the themed tooltip ignores TTM_SETTIP*COLOR; strip its visual
        // style so the classic renderer honors the dark info colors
        SetWindowTheme(hTooltip, L"", L"");
        SendMessage(hTooltip, TTM_SETTIPBKCOLOR, (WPARAM)ThemeSysColor(COLOR_INFOBK), 0);
        SendMessage(hTooltip, TTM_SETTIPTEXTCOLOR, (WPARAM)ThemeSysColor(COLOR_INFOTEXT), 0);
    }
    else
    {
        SetWindowTheme(hTooltip, NULL, NULL);
        SendMessage(hTooltip, TTM_SETTIPBKCOLOR, (WPARAM)GetSysColor(COLOR_INFOBK), 0);
        SendMessage(hTooltip, TTM_SETTIPTEXTCOLOR, (WPARAM)GetSysColor(COLOR_INFOTEXT), 0);
    }
}

BOOL ThemeHandleCtlColor(UINT uMsg, WPARAM wParam, LPARAM lParam, INT_PTR* result)
{
    if (!IsDarkThemeActive())
        return FALSE;

    HDC hDC = (HDC)wParam;
    switch (uMsg)
    {
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    {
        SetTextColor(hDC, ThemeSysColor(COLOR_BTNTEXT));
        SetBkColor(hDC, ThemeSysColor(COLOR_BTNFACE));
        *result = (INT_PTR)ThemeSysColorBrush(COLOR_BTNFACE);
        return TRUE;
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    {
        SetTextColor(hDC, ThemeSysColor(COLOR_WINDOWTEXT));
        SetBkColor(hDC, ThemeSysColor(COLOR_WINDOW));
        *result = (INT_PTR)ThemeSysColorBrush(COLOR_WINDOW);
        return TRUE;
    }

    case WM_CTLCOLORSCROLLBAR:
    {
        *result = (INT_PTR)ThemeSysColorBrush(COLOR_BTNFACE);
        return TRUE;
    }
    }
    return FALSE;
}

//
// ****************************************************************************
// ThemeAdjustBitmapForDarkMode
//

void ThemeAdjustBitmapForDarkMode(HBITMAP hBitmap, COLORREF transparent)
{
    if (!IsDarkThemeActive() || hBitmap == NULL)
        return;
    // feature 427: the bitmap walk is header-only (src/common/themes_bitmap.h) so that the
    // plug-ins' legacy toolbars get the same Dark adaptation without an interface change
    ThemeDarkAdaptBitmap(hBitmap, transparent);
}

//
// ****************************************************************************
// Property-sheet frame subclass
//

static LRESULT CALLBACK ThemePropSheetFrameSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                        LPARAM lParam, UINT_PTR uIdSubclass,
                                                        DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSCROLLBAR:
    {
        INT_PTR result;
        if (ThemeHandleCtlColor(uMsg, wParam, lParam, &result))
            return result;
        break;
    }

    case WM_ERASEBKGND:
    {
        if (IsDarkThemeActive())
        {
            RECT r;
            GetClientRect(hWnd, &r);
            FillRect((HDC)wParam, &r, ThemeSysColorBrush(COLOR_BTNFACE));
            return TRUE;
        }
        break;
    }

    case WM_THEMECHANGED:
    {
        // feature 566: a visual-style refresh resets what SetWindowTheme gave the frame's own controls (tree,
        // buttons), and the pages created later do not theme a dark frame again
        LRESULT ret = DefSubclassProc(hWnd, uMsg, wParam, lParam);
        ThemeApplyToDialog(hWnd);
        return ret;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemePropSheetFrameSubclassProc, 1);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Feature 511: the tab strip of a property sheet. The system draws the tabs with the light visual
// style whatever the window theme (DarkMode_Explorer has no dark tab part): light headers and body
// border around the dark pages of every plug-in's settings sheet. In Dark the strip is painted
// here: the selected tab in the page colour, merging with the page; the others darker; a 1-px
// outline in the Dark 3D highlight; the label in the text colour (others: the inactive-caption
// grey); the focus rectangle with keyboard cues. The Default theme passes through untouched.
static void ThemePaintSheetTabs(HWND hTab, HDC dc)
{
    RECT c;
    GetClientRect(hTab, &c);
    FillRect(dc, &c, ThemeSysColorBrush(COLOR_BTNFACE));
    int n = TabCtrl_GetItemCount(hTab);
    int sel = TabCtrl_GetCurSel(hTab);
    LRESULT ui = SendMessage(hTab, WM_QUERYUISTATE, 0, 0);
    HFONT font = (HFONT)SendMessage(hTab, WM_GETFONT, 0, 0);
    HFONT oldFont = font != NULL ? (HFONT)SelectObject(dc, font) : NULL;
    int oldMode = SetBkMode(dc, TRANSPARENT);
    HIMAGELIST images = TabCtrl_GetImageList(hTab);
    HBRUSH outline = ThemeSysColorBrush(COLOR_BTNHIGHLIGHT);
    // feature 512 (F-20): the fixed insets (defined at 96 DPI) scale with the tab control's DPI
    int dpi = SalDpiOfWindow(hTab);
    int grow = ThemeScaleInset(2, dpi);
    int growBottom = ThemeScaleInset(1, dpi);
    int iconInset = ThemeScaleInset(6, dpi);
    int focusInset = ThemeScaleInset(3, dpi);

    // the body: from the bottom of the tab rows to the bottom of the control (the page covers its inside)
    int rowsBottom = c.top;
    for (int i = 0; i < n; i++)
    {
        RECT r;
        if (TabCtrl_GetItemRect(hTab, i, &r) && r.bottom > rowsBottom)
            rowsBottom = r.bottom;
    }
    if (n > 0)
    {
        RECT body = {c.left, rowsBottom, c.right, c.bottom};
        FrameRect(dc, &body, outline);
    }

    // the other tabs first, the selected one last (it is larger and covers the body's top line)
    for (int pass = 0; pass < 2; pass++)
    {
        for (int i = 0; i < n; i++)
        {
            BOOL isSel = (i == sel);
            if ((pass == 0) == isSel)
                continue;
            RECT r;
            if (!TabCtrl_GetItemRect(hTab, i, &r))
                continue;
            if (isSel)
            {
                r.left -= grow;
                r.top -= grow;
                r.right += grow;
                r.bottom += growBottom;
            }
            FillRect(dc, &r, ThemeSysColorBrush(isSel ? COLOR_BTNFACE : COLOR_APPWORKSPACE));
            RECT line = {r.left, r.top, r.right, r.top + 1};
            FillRect(dc, &line, outline);
            line = {r.left, r.top, r.left + 1, r.bottom};
            FillRect(dc, &line, outline);
            line = {r.right - 1, r.top, r.right, r.bottom};
            FillRect(dc, &line, outline);

            WCHAR text[256] = {};
            TCITEMW ti = {};
            ti.mask = TCIF_TEXT | TCIF_IMAGE;
            ti.pszText = text;
            ti.cchTextMax = _countof(text) - 1;
            ti.iImage = -1;
            SendMessageW(hTab, TCM_GETITEMW, i, (LPARAM)&ti);
            RECT tr = r;
            if (images != NULL && ti.iImage >= 0)
            {
                int cx = 0, cy = 0;
                ImageList_GetIconSize(images, &cx, &cy);
                ImageList_Draw(images, ti.iImage, dc, tr.left + iconInset, tr.top + (tr.bottom - tr.top - cy) / 2, ILD_TRANSPARENT);
                tr.left += iconInset + cx;
            }
            SetTextColor(dc, ThemeSysColor(isSel ? COLOR_BTNTEXT : COLOR_INACTIVECAPTIONTEXT));
            UINT dt = DT_CENTER | DT_VCENTER | DT_SINGLELINE;
            if (ui & UISF_HIDEACCEL)
                dt |= DT_HIDEPREFIX;
            DrawTextW(dc, text, -1, &tr, dt);
            if (isSel && GetFocus() == hTab && (ui & UISF_HIDEFOCUS) == 0)
            {
                RECT fr = r;
                InflateRect(&fr, -focusInset, -focusInset);
                SetTextColor(dc, ThemeSysColor(COLOR_BTNTEXT));
                SetBkColor(dc, ThemeSysColor(COLOR_BTNFACE));
                DrawFocusRect(dc, &fr);
            }
        }
    }
    SetBkMode(dc, oldMode);
    if (oldFont != NULL)
        SelectObject(dc, oldFont);
}

static LRESULT CALLBACK ThemeSheetTabSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
                                                  UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
    switch (uMsg)
    {
    case WM_ERASEBKGND:
    {
        if (IsDarkThemeActive())
            return TRUE; // WM_PAINT fills everything
        break;
    }

    case WM_PRINTCLIENT:
    {
        if (IsDarkThemeActive())
        {
            ThemePaintSheetTabs(hWnd, (HDC)wParam);
            return 0;
        }
        break;
    }

    case WM_PAINT:
    {
        if (!IsDarkThemeActive())
            break;
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hWnd, &ps);
        RECT c;
        GetClientRect(hWnd, &c);
        // the page lies over the body's inside (the display area): never paint there. Only that
        // rectangle is left out - excluding every visible sibling's rectangle (511 first try) left
        // the whole strip unpainted on the sheet's first paint, while the page was not in place yet
        RECT inside = c;
        TabCtrl_AdjustRect(hWnd, FALSE, &inside);
        if (inside.right > inside.left && inside.bottom > inside.top)
            ExcludeClipRect(dc, inside.left, inside.top, inside.right, inside.bottom);
        // painted off screen first: no flicker when the selection moves
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = mem != NULL ? CreateCompatibleBitmap(dc, c.right - c.left, c.bottom - c.top) : NULL;
        if (bmp != NULL)
        {
            HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);
            ThemePaintSheetTabs(hWnd, mem);
            BitBlt(dc, 0, 0, c.right - c.left, c.bottom - c.top, mem, 0, 0, SRCCOPY);
            SelectObject(mem, oldBmp);
            DeleteObject(bmp);
        }
        else
            ThemePaintSheetTabs(hWnd, dc);
        if (mem != NULL)
            DeleteDC(mem);
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_NCDESTROY:
    {
        RemoveWindowSubclass(hWnd, ThemeSheetTabSubclassProc, uIdSubclass);
        break;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

void ThemeSubclassPropSheetFrame(HWND hFrame)
{
    if (hFrame == NULL)
        return;
    SetPropA(hFrame, THEME_DIALOG_PROP, (HANDLE)1); // feature 552: follows a switch
    if (!IsDarkThemeActive() && GetPropA(hFrame, THEME_DARKENED_PROP) == NULL)
        return; // strict Default-theme passthrough
    // feature 566: every page calls this when it is created, which is when the user shows it for the first time. A
    // frame that is dark already stays as it is: theming it again repainted the whole window, the tree, the
    // buttons and all older pages with it - a flash at the first visit of each page. The mark is taken
    // away when the frame gets its light look back, so a switch of the theme passes here.
    DWORD_PTR refData;
    if (IsDarkThemeActive() && GetPropA(hFrame, THEME_DARKENED_PROP) != NULL &&
        GetWindowSubclass(hFrame, ThemePropSheetFrameSubclassProc, 1, &refData))
        return;
    SetWindowSubclass(hFrame, ThemePropSheetFrameSubclassProc, 1, 0); // idempotent
    // feature 511: the tab strip - a direct child of the class SysTabControl32 (looked up, never
    // asked by PSM_GETTABCONTROL: the core's tree sheets are no comctl sheets and have none)
    HWND hTab = FindWindowExW(hFrame, NULL, WC_TABCONTROLW, NULL);
    if (hTab != NULL)
    {
        SetWindowSubclass(hTab, ThemeSheetTabSubclassProc, 1, 0); // idempotent; inert in Default
        InvalidateRect(hTab, NULL, TRUE);
    }
    ThemeApplyToDialog(hFrame); // DWM title bar + tree/buttons/tab children
}

//
// ****************************************************************************
// SetThemeMode
//

void SetThemeMode(DWORD mode)
{
    CALL_STACK_MESSAGE2("SetThemeMode(%u)", mode);
    if (mode != THEME_MODE_DARK)
        mode = THEME_MODE_DEFAULT; // forward compatibility: unknown -> Default
    if ((DWORD)Configuration.ThemeMode == mode)
        return;

    Configuration.ThemeMode = mode;
    RefreshThemeHighContrastState();
    UpdateCurrentColorsForTheme();

    if (MainWindow != NULL && MainWindow->HWindow != NULL)
        ThemeUpdateWindowClassBackground(MainWindow->HWindow, COLOR_WINDOW);

    // the standard color-change pipeline: rebuilds brushes/pens/toolbar
    // bitmaps and notifies panels, Find windows, viewers and plugins
    ColorsChanged(TRUE, FALSE, TRUE);

    if (MainWindow != NULL && MainWindow->HWindow != NULL)
    {
        // re-insert the rebar bands (since feature 418 their grips are the same
        // in both themes - Dark repaints their light middle, ThemeRebarCustomDraw -
        // but a fresh insertion keeps the layout equal to a start in this theme)
        if (MainWindow->HTopRebar != NULL)
            MainWindow->RebuildRebarBands();
        // DWM title bar + per-child theming (scrollbars, combos, ...)
        ThemeApplyToDialog(MainWindow->HWindow);
        // let DWM redraw the frame with the new caption color
        SetWindowPos(MainWindow->HWindow, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        RedrawWindow(MainWindow->HWindow, NULL, NULL,
                     RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    ThemeSyncOpenWindows(); // feature 552: the title bars and dialogs of the other open windows
}

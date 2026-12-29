// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saluifont.h (feature 570)
//
// The interface font in a running program: the fonts of Windows with the maximum of 150 %, and dialog templates with
// the text size of the user. The rule is saluitext.h, the contract specs/570-segoe-ui-text-size/contracts/ui-font.md.
// Header-only: core, plug-ins, self-extractors.
//
//*****************************************************************************

#include <windows.h>
#include <commctrl.h>
#include <stddef.h>
#include <stdlib.h>
#include "saluitext.h"

#ifdef INSIDE_SALAMANDER
int GetSystemDPI(); // the DPI of the calling thread (saldpi.cpp)
#endif

// ---------------------------------------------------------------- the scaling

struct CSalUiApi // functions the _WIN32_WINNT of some projects does not declare; every Windows the program supports has them
{
    UINT(WINAPI* DpiForWindow)(HWND);
    UINT(WINAPI* DpiForSystem)();
    HANDLE(WINAPI* ThreadContext)();
    int(WINAPI* Awareness)(HANDLE);
    BOOL(WINAPI* ParametersForDpi)(UINT, UINT, PVOID, UINT, UINT);
    BOOL(WINAPI* AdjustForDpi)(RECT*, DWORD, BOOL, DWORD, UINT);
};

inline const CSalUiApi& SalUiApi()
{
    static const CSalUiApi api = []
    {
        CSalUiApi a;
        HMODULE user = GetModuleHandleW(L"user32.dll");
        *(FARPROC*)&a.DpiForWindow = GetProcAddress(user, "GetDpiForWindow");
        *(FARPROC*)&a.DpiForSystem = GetProcAddress(user, "GetDpiForSystem");
        *(FARPROC*)&a.ThreadContext = GetProcAddress(user, "GetThreadDpiAwarenessContext");
        *(FARPROC*)&a.Awareness = GetProcAddress(user, "GetAwarenessFromDpiAwarenessContext");
        *(FARPROC*)&a.ParametersForDpi = GetProcAddress(user, "SystemParametersInfoForDpi");
        *(FARPROC*)&a.AdjustForDpi = GetProcAddress(user, "AdjustWindowRectExForDpi");
        return a;
    }();
    return api;
}

// the scaling a window made by the calling thread over 'parent' (may be NULL) gets
inline int SalUiDpi(HWND parent)
{
    const CSalUiApi& api = SalUiApi();
    int dpi = 0;
    if (parent != NULL && api.DpiForWindow != NULL && api.ThreadContext != NULL && api.Awareness != NULL &&
        api.Awareness(api.ThreadContext()) == 2 /* DPI_AWARENESS_PER_MONITOR_AWARE */)
    {
        dpi = (int)api.DpiForWindow(parent);
    }
#ifdef INSIDE_SALAMANDER
    if (dpi <= 0)
        dpi = GetSystemDPI();
#endif
    if (dpi <= 0 && api.DpiForSystem != NULL)
        dpi = (int)api.DpiForSystem();
    return dpi > 0 ? dpi : 96;
}

// ---------------------------------------------------------------- the fonts of Windows

// a height Windows reports -> the height the interface uses
inline LONG SalUiHeight(LONG height, int dpi)
{
#ifdef _DEBUG
    // probe seam (specs/570-segoe-ui-text-size/probe): the text size of Windows in percent, or an .ini file with it
    // (it can change while the program runs)
    WCHAR seam[200];
    DWORD len = GetEnvironmentVariableW(L"TC_PROBE_TEXT_SIZE", seam, 200);
    int percent = 0;
    if (len > 0 && len < 200)
    {
        percent = _wtoi(seam);
        if (percent == 0)
            percent = (int)GetPrivateProfileIntW(L"probe", L"textsize", 0, seam); // plain path: probe seam of a debug build, a file of the probe
    }
    if (percent >= 100 && percent <= 225)
        height = height < 0 ? -SalUiScale(-height, percent, 100) : SalUiScale(height, percent, 100);
#endif // _DEBUG
    return SalUiLimitHeight(height, dpi);
}

template <class NCM>
void SalUiLimitMetrics(NCM* ncm, int dpi)
{
    ncm->lfCaptionFont.lfHeight = SalUiHeight(ncm->lfCaptionFont.lfHeight, dpi);
    ncm->lfSmCaptionFont.lfHeight = SalUiHeight(ncm->lfSmCaptionFont.lfHeight, dpi);
    ncm->lfMenuFont.lfHeight = SalUiHeight(ncm->lfMenuFont.lfHeight, dpi);
    ncm->lfStatusFont.lfHeight = SalUiHeight(ncm->lfStatusFont.lfHeight, dpi);
    ncm->lfMessageFont.lfHeight = SalUiHeight(ncm->lfMessageFont.lfHeight, dpi);
}

// SPI_GETNONCLIENTMETRICS for 'dpi' (0 = of the calling thread)
inline BOOL SalUiGetNonClientMetricsW(NONCLIENTMETRICSW* ncm, int dpi = 0)
{
    if (dpi <= 0)
        dpi = SalUiDpi(NULL);
    memset(ncm, 0, sizeof(*ncm));
    ncm->cbSize = sizeof(*ncm);
    if ((SalUiApi().ParametersForDpi == NULL ||
         !SalUiApi().ParametersForDpi(SPI_GETNONCLIENTMETRICS, sizeof(*ncm), ncm, 0, (UINT)dpi)) &&
        !SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(*ncm), ncm, 0))
    {
        return FALSE;
    }
    SalUiLimitMetrics(ncm, dpi);
    return TRUE;
}

// the same for the code-page structures of older code: the scaling of the system, names of fonts only
inline BOOL SalUiGetNonClientMetricsA(NONCLIENTMETRICSA* ncm)
{
    memset(ncm, 0, sizeof(*ncm));
    ncm->cbSize = sizeof(*ncm);
    if (!SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof(*ncm), ncm, 0))
        return FALSE;
    SalUiLimitMetrics(ncm, SalUiApi().DpiForSystem != NULL ? (int)SalUiApi().DpiForSystem() : 96);
    return TRUE;
}

// SPI_GETICONTITLELOGFONT, the font of the panels
inline BOOL SalUiGetIconTitleFontA(LOGFONTA* lf)
{
    if (!SystemParametersInfoA(SPI_GETICONTITLELOGFONT, sizeof(*lf), lf, 0))
        return FALSE;
    lf->lfHeight = SalUiHeight(lf->lfHeight, SalUiApi().DpiForSystem != NULL ? (int)SalUiApi().DpiForSystem() : 96);
    return TRUE;
}

inline BOOL SalUiGetIconTitleFontW(LOGFONTW* lf)
{
    if (!SystemParametersInfoW(SPI_GETICONTITLELOGFONT, sizeof(*lf), lf, 0))
        return FALSE;
    lf->lfHeight = SalUiHeight(lf->lfHeight, SalUiApi().DpiForSystem != NULL ? (int)SalUiApi().DpiForSystem() : 96);
    return TRUE;
}

// ---------------------------------------------------------------- the text of dialogs

inline LOGFONTW SalUiLogFont(int points, int dpi)
{
    LOGFONTW lf;
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = -SalUiPointsToPixels(points, dpi);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lstrcpynW(lf.lfFaceName, SAL_UI_FACE, LF_FACESIZE);
    return lf;
}

// the points a dialog should have by the text size of Windows
inline int SalUiDialogPoints(int dpi)
{
    NONCLIENTMETRICSW ncm;
    return SalUiGetNonClientMetricsW(&ncm, dpi) ? SalUiDialogPointsOf(ncm.lfMessageFont.lfHeight, dpi) : SAL_UI_POINTS_NORMAL;
}

// the base units of a dialog in 'points' points: the pixels of 4 horizontal and 8 vertical dialog units
inline SIZE SalUiBaseUnits(int points, int dpi)
{
    SIZE base = {SalUiScale(7, dpi, 96), SalUiScale(15, dpi, 96)};
    HDC dc = CreateCompatibleDC(NULL);
    LOGFONTW lf = SalUiLogFont(points, dpi);
    HFONT font = dc != NULL ? CreateFontIndirectW(&lf) : NULL;
    if (font != NULL)
    {
        HGDIOBJ old = SelectObject(dc, font);
        TEXTMETRICW tm;
        SIZE sz;
        if (GetTextMetricsW(dc, &tm) && // as Windows computes them
            GetTextExtentPoint32W(dc, L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52, &sz))
        {
            base.cx = (sz.cx / 26 + 1) / 2;
            base.cy = tm.tmHeight;
        }
        SelectObject(dc, old);
        DeleteObject(font);
    }
    if (dc != NULL)
        DeleteDC(dc);
    return base;
}

// Gives a status bar its font and the height the font needs: the control takes its height from the font of Windows it was
// made with and never from WM_SETFONT, a larger text was cut at the bottom. A small font keeps the usual height.
// Call it again when the font is scaled for another monitor. Returns the height of the bar.
inline int SalUiStatusBarFont(HWND bar, HFONT font)
{
    TEXTMETRICW tm;
    BOOL ok = FALSE;
    HDC dc = GetDC(bar);
    if (dc != NULL)
    {
        HGDIOBJ old = SelectObject(dc, font);
        ok = GetTextMetricsW(dc, &tm);
        SelectObject(dc, old);
        ReleaseDC(bar, dc);
    }
    SendMessageW(bar, WM_SETFONT, (WPARAM)font, TRUE);
    if (ok)
        SendMessageW(bar, SB_SETMINHEIGHT, tm.tmHeight + 4, 0);
    SendMessageW(bar, WM_SIZE, 0, 0); // now it takes the height
    RECT r;
    return GetWindowRect(bar, &r) ? r.bottom - r.top : 0;
}

// the part of the monitor of 'parent' (NULL = the primary one) a window may take
inline BOOL SalUiWorkArea(HWND parent, RECT* area)
{
    POINT origin = {0, 0};
    HMONITOR monitor = parent != NULL ? MonitorFromWindow(parent, MONITOR_DEFAULTTONEAREST)
                                      : MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(monitor, &mi))
        return FALSE;
    *area = mi.rcWork;
#ifdef _DEBUG
    // probe seam: a smaller screen, "1366x728"
    WCHAR seam[40];
    DWORD len = GetEnvironmentVariableW(L"TC_PROBE_WORK_AREA", seam, 40);
    WCHAR* x = len > 0 && len < 40 ? wcschr(seam, L'x') : NULL;
    if (x != NULL && _wtoi(seam) >= 320 && _wtoi(x + 1) >= 200)
    {
        area->right = area->left + _wtoi(seam);
        area->bottom = area->top + _wtoi(x + 1);
    }
#endif // _DEBUG
    return TRUE;
}

// the largest text, at most that of Windows, at which a window with a client area of 'cx' x 'cy' dialog units lies
// whole on the monitor of 'parent' (NULL = the primary one)
inline int SalUiFitPoints(HWND parent, int cx, int cy, DWORD style, DWORD exStyle)
{
    int dpi = SalUiDpi(parent);
    int points = SalUiDialogPoints(dpi);
    RECT work;
    if (!SalUiWorkArea(parent, &work))
        return points;
    RECT frame = {0, 0, 0, 0};
    if ((style & WS_CHILD) == 0 &&
        (SalUiApi().AdjustForDpi == NULL || !SalUiApi().AdjustForDpi(&frame, style, FALSE, exStyle, (UINT)dpi)))
    {
        AdjustWindowRectEx(&frame, style, FALSE, exStyle);
    }
    for (; points > SAL_UI_POINTS_MIN; points = SalUiNextPoints(points, dpi))
    {
        SIZE base = SalUiBaseUnits(points, dpi);
        if (MulDiv(cx, base.cx, 4) + frame.right - frame.left <= work.right - work.left &&
            MulDiv(cy, base.cy, 8) + frame.bottom - frame.top <= work.bottom - work.top)
        {
            break;
        }
    }
    return points;
}

// Fonts shared by the windows of a module. One is never deleted while the module runs - a window of another thread may
// be drawing with it - so a change of the text size only adds one; when the table is full the last one serves.
struct CSalUiFonts
{
    SRWLOCK Lock;
    int Count;
    struct
    {
        LOGFONTW Key;
        HFONT Font;
    } Items[64];

    CSalUiFonts() { InitializeSRWLock(&Lock), Count = 0; }
    ~CSalUiFonts()
    {
        while (Count > 0)
            DeleteObject(Items[--Count].Font);
    }

    HFONT Get(const LOGFONTW& lf)
    {
        LOGFONTW key; // without what follows the name in 'lf'
        memset(&key, 0, sizeof(key));
        memcpy(&key, &lf, offsetof(LOGFONTW, lfFaceName));
        lstrcpynW(key.lfFaceName, lf.lfFaceName, LF_FACESIZE);
        HFONT font = NULL;
        AcquireSRWLockExclusive(&Lock);
        for (int i = 0; i < Count && font == NULL; i++)
            if (memcmp(&Items[i].Key, &key, sizeof(key)) == 0)
                font = Items[i].Font;
        if (font == NULL && Count < (int)(sizeof(Items) / sizeof(Items[0])) && (font = CreateFontIndirectW(&key)) != NULL)
        {
            Items[Count].Key = key;
            Items[Count++].Font = font;
        }
        if (font == NULL && Count > 0)
            font = Items[Count - 1].Font;
        ReleaseSRWLockExclusive(&Lock);
        return font;
    }
};

inline HFONT SalUiSharedFont(const LOGFONTW& lf)
{
    static CSalUiFonts fonts;
    return fonts.Get(lf);
}

// the font for a control or a window that has none
inline HFONT SalUiFallbackFont(int dpi = 0)
{
    if (dpi <= 0)
        dpi = SalUiDpi(NULL);
    return SalUiSharedFont(SalUiLogFont(SalUiDialogPoints(dpi), dpi));
}

// the font of the menus the program draws
inline HFONT SalUiMenuFont(int dpi, bool bold = false)
{
    NONCLIENTMETRICSW ncm;
    if (!SalUiGetNonClientMetricsW(&ncm, dpi))
        return SalUiFallbackFont(dpi);
    if (bold)
        ncm.lfMenuFont.lfWeight = FW_BOLD;
    return SalUiSharedFont(ncm.lfMenuFont);
}

// the dialog 'name' of 'module'; NULL = there is none; 'info' is filled and 'ours' TRUE for one written in the interface font
inline const void* SalUiFindTemplate(HINSTANCE module, const WCHAR* name, CSalUiTemplateInfo* info, size_t* size, BOOL* ours)
{
    HRSRC res = FindResourceW(module, name, (LPCWSTR)RT_DIALOG);
    HGLOBAL data = res != NULL ? LoadResource(module, res) : NULL;
    const void* ptr = data != NULL ? LockResource(data) : NULL;
    *size = ptr != NULL ? SizeofResource(module, res) : 0;
    *ours = ptr != NULL && SalUiReadTemplate(ptr, *size, info) && SalUiTemplateIsOurs(ptr, info);
    return ptr;
}

// the font of a tooltip or a status bar: one made by Windows takes its own, larger than 150 %
inline HFONT SalUiStatusFont(int dpi)
{
    NONCLIENTMETRICSW ncm;
    return SalUiGetNonClientMetricsW(&ncm, dpi) ? SalUiSharedFont(ncm.lfStatusFont) : SalUiFallbackFont(dpi);
}

// The template to make a dialog from, with DialogBoxIndirectParam or CreateDialogIndirectParam: the resource itself, or
// a copy with another size of the text. Must live until the dialog is made (a page of a property sheet: until the sheet
// ends). 'points' 0 = by the text size of Windows and the monitor of 'parent'
class CSalUiTemplate
{
public:
    CSalUiTemplate(HINSTANCE module, int resID, HWND parent, int points = 0) : CSalUiTemplate() { Load(module, MAKEINTRESOURCEW(resID), parent, points); }
    CSalUiTemplate() { Copy = NULL, Resource = NULL; }
    ~CSalUiTemplate() { free(Copy); }

    void Load(HINSTANCE module, const WCHAR* name, HWND parent, int points = 0)
    {
        free(Copy);
        Copy = NULL;
        size_t size;
        BOOL ours;
        Resource = SalUiFindTemplate(module, name, &Info, &size, &ours);
        if (!ours)
            return;
        if (points == 0)
            points = SalUiFitPoints(parent, Info.Cx, Info.Cy, Info.Style, Info.ExStyle);
        Copy = malloc(size); // also with the points of the resource: Windows wants a page of a property sheet in writable memory
        if (Copy == NULL)
            return; // the size of the resource
        memcpy(Copy, Resource, size);
        ((WORD*)Copy)[Info.PointsPos] = (WORD)points;
    }

    // NULL = there is no such dialog
    LPCDLGTEMPLATEW Get() const { return (LPCDLGTEMPLATEW)(Copy != NULL ? Copy : Resource); }

private:
    CSalUiTemplate(const CSalUiTemplate&);
    CSalUiTemplate& operator=(const CSalUiTemplate&);
    const void* Resource;
    void* Copy;
    CSalUiTemplateInfo Info;
};

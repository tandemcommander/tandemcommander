// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Feature 512 (F-03): the owner-drawn Dark look of a NATIVE menu (a menu bar given to CreateWindow /
// SetMenu, its popups and context menus shown with TrackPopupMenu) - header-only, for the windows
// that have no menu of their own kind: the core's internal viewer ("Salamander's Viewer Window", also
// PE Viewer's window), File Comparator and Disk Map. The technique and the look are those of Code
// View / MD View (codeview/darkmenu.cpp, feature 037; Git Client 449): every item MFT_OWNERDRAW with
// paint data in dwItemData, the menu surfaces painted through MENUINFO.hbrBack, the labels read,
// measured and drawn wide (464), one menu font per DPI (424), mnemonics through WM_MENUCHAR; the
// submenu arrow in the row's ink with the system's black arrow clipped (F-01), the core's etched
// separator pair (F-04), and the light 1-px row under the bar painted in the bar's colour (F-02).
//
// Unlike the viewers' copies it can be switched off again: ThemeDarkMenuRestore() gives every item
// its native type back and clears the surfaces, so a live switch to Default leaves the menu exactly
// as Windows draws it (guard G1). Items the code did not convert (an owner-drawn item of somebody
// else, an item carrying its own dwItemData) are left alone. Calling ThemeDarkMenuApply() again is
// cheap and idempotent: it converts only what is new (a submenu filled later) or was reset by a
// ModifyMenu / SetMenuItemInfo of the type (the label is read again then).
//
// Colours: the module registers its palette once (ThemeDarkMenuSetPalette) - the core passes
// ThemeSysColor / ThemeSysColorBrush, a plug-in thin wrappers of SalamanderGeneral->GetThemeSysColor
// (Brush). The brushes belong to the theme engine and are never deleted here.
//
// Everything is per module (function-local statics of inline functions): the core and each plug-in
// keep their own registry of paint data and their own fonts.

#pragma once

#include <windows.h>
#include <string>
#include <unordered_set>
#include <vector>
#include "themes_menu.h"

typedef COLORREF (*ThemeDarkMenuColorFn)(int index);
typedef HBRUSH (*ThemeDarkMenuBrushFn)(int index);

struct ThemeDarkMenuItemData
{
    std::wstring Text; // label incl. '&' mnemonic and an optional "\tCtrl+X" accelerator
    bool Separator;
    bool BarItem;
    bool HasSubmenu; // recorded at apply time; read live as a fallback (F-01)
};

struct ThemeDarkMenuState
{
    ThemeDarkMenuColorFn Color = NULL;
    ThemeDarkMenuBrushFn Brush = NULL;
    SRWLOCK Lock = SRWLOCK_INIT;
    std::unordered_set<ThemeDarkMenuItemData*> Live; // paint data attached to an item now
    std::vector<ThemeDarkMenuItemData*> Retired;     // detached while another thread might still draw it
    struct FontEntry
    {
        UINT Dpi;
        bool Bold;
        HFONT Font;
    };
    std::vector<FontEntry> Fonts; // one menu font per DPI and weight; never deleted while the module runs
};

inline ThemeDarkMenuState& ThemeDarkMenuGlobal()
{
    static ThemeDarkMenuState state;
    return state;
}

// the module's palette (call once before the first apply)
inline void ThemeDarkMenuSetPalette(ThemeDarkMenuColorFn color, ThemeDarkMenuBrushFn brush)
{
    ThemeDarkMenuState& g = ThemeDarkMenuGlobal();
    g.Color = color;
    g.Brush = brush;
}

inline COLORREF ThemeDarkMenuColor(int index)
{
    ThemeDarkMenuState& g = ThemeDarkMenuGlobal();
    return g.Color != NULL ? g.Color(index) : GetSysColor(index);
}

inline HBRUSH ThemeDarkMenuBrush(int index)
{
    ThemeDarkMenuState& g = ThemeDarkMenuGlobal();
    return g.Brush != NULL ? g.Brush(index) : GetSysColorBrush(index);
}

inline bool ThemeDarkMenuIsOurs(ULONG_PTR data)
{
    if (data == 0)
        return false;
    ThemeDarkMenuState& g = ThemeDarkMenuGlobal();
    AcquireSRWLockShared(&g.Lock);
    bool ours = g.Live.find((ThemeDarkMenuItemData*)data) != g.Live.end();
    ReleaseSRWLockShared(&g.Lock);
    return ours;
}

// The per-monitor DPI functions of Windows 10 1607+, resolved at run time: the core and some plug-ins
// are compiled for an older _WIN32_WINNT, which does not declare them (Windows 11 has them all; the
// fallbacks keep the system-DPI behaviour).
inline UINT ThemeDarkMenuWindowDpi(HWND hwnd)
{
    typedef UINT(WINAPI * FDpiForWindow)(HWND);
    static FDpiForWindow fn = (FDpiForWindow)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    UINT dpi = fn != NULL && hwnd != NULL ? fn(hwnd) : 0;
    return dpi;
}

inline UINT ThemeDarkMenuDpi(UINT dpi)
{
    if (dpi != 0)
        return dpi;
    typedef UINT(WINAPI * FDpiForSystem)();
    static FDpiForSystem fn = (FDpiForSystem)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem");
    dpi = fn != NULL ? fn() : 0;
    if (dpi == 0)
    {
        HDC dc = GetDC(NULL);
        dpi = dc != NULL ? (UINT)GetDeviceCaps(dc, LOGPIXELSY) : 96;
        if (dc != NULL)
            ReleaseDC(NULL, dc);
    }
    return dpi != 0 ? dpi : 96;
}

inline int ThemeDarkMenuMetric(int index, UINT dpi)
{
    typedef int(WINAPI * FMetricsForDpi)(int, UINT);
    static FMetricsForDpi fn = (FMetricsForDpi)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetSystemMetricsForDpi");
    return fn != NULL ? fn(index, ThemeDarkMenuDpi(dpi)) : GetSystemMetrics(index);
}

inline BOOL ThemeDarkMenuNonClientMetrics(NONCLIENTMETRICSW* ncm, UINT dpi)
{
    typedef BOOL(WINAPI * FSpiForDpi)(UINT, UINT, PVOID, UINT, UINT);
    static FSpiForDpi fn = (FSpiForDpi)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SystemParametersInfoForDpi");
    if (fn != NULL)
        return fn(SPI_GETNONCLIENTMETRICS, ncm->cbSize, ncm, 0, ThemeDarkMenuDpi(dpi));
    return SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, ncm->cbSize, ncm, 0);
}

inline HFONT ThemeDarkMenuFont(UINT dpi, bool bold)
{
    dpi = ThemeDarkMenuDpi(dpi);
    ThemeDarkMenuState& g = ThemeDarkMenuGlobal();
    HFONT font = NULL;
    AcquireSRWLockExclusive(&g.Lock);
    for (size_t i = 0; i < g.Fonts.size() && font == NULL; i++)
        if (g.Fonts[i].Dpi == dpi && g.Fonts[i].Bold == bold)
            font = g.Fonts[i].Font;
    if (font == NULL && g.Fonts.size() < 16)
    {
        NONCLIENTMETRICSW ncm;
        memset(&ncm, 0, sizeof(ncm));
        ncm.cbSize = sizeof(ncm);
        if (ThemeDarkMenuNonClientMetrics(&ncm, dpi))
        {
            if (bold)
                ncm.lfMenuFont.lfWeight = FW_BOLD;
            font = CreateFontIndirectW(&ncm.lfMenuFont);
        }
        if (font != NULL)
            g.Fonts.push_back({dpi, bold, font});
    }
    if (font == NULL && !g.Fonts.empty())
        font = g.Fonts[0].Font;
    ReleaseSRWLockExclusive(&g.Lock);
    return font != NULL ? font : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

// module cleanup (the module's unload / the program's end): the fonts and the retired paint data
inline void ThemeDarkMenuReleaseResources()
{
    ThemeDarkMenuState& g = ThemeDarkMenuGlobal();
    AcquireSRWLockExclusive(&g.Lock);
    for (size_t i = 0; i < g.Fonts.size(); i++)
        DeleteObject(g.Fonts[i].Font);
    g.Fonts.clear();
    for (size_t i = 0; i < g.Retired.size(); i++)
        delete g.Retired[i];
    g.Retired.clear();
    ReleaseSRWLockExclusive(&g.Lock);
}

inline void ThemeDarkMenuSplitLabel(const std::wstring& text, std::wstring& label, std::wstring& accel)
{
    size_t tab = text.find(L'\t');
    if (tab == std::wstring::npos)
    {
        label = text;
        accel.clear();
    }
    else
    {
        label = text.substr(0, tab);
        accel = text.substr(tab + 1);
    }
}

// an item's text read whole, wide (464)
inline std::wstring ThemeDarkMenuItemText(HMENU menu, int pos)
{
    MENUITEMINFOW q;
    memset(&q, 0, sizeof(q));
    q.cbSize = sizeof(q);
    q.fMask = MIIM_STRING;
    if (!GetMenuItemInfoW(menu, pos, TRUE, &q) || q.cch == 0)
        return std::wstring();
    std::wstring t(q.cch + 1, L'\0');
    q.dwTypeData = &t[0];
    q.cch = (UINT)t.size();
    if (!GetMenuItemInfoW(menu, pos, TRUE, &q))
        return std::wstring();
    t.resize(wcsnlen(t.c_str(), t.size()));
    return t;
}

inline void ThemeDarkMenuApplyLevel(HMENU menu, bool barLevel, int depth)
{
    if (menu == NULL || depth > 16)
        return;
    ThemeDarkMenuState& g = ThemeDarkMenuGlobal();
    int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; i++)
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_DATA | MIIM_BITMAP;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
            continue;
        bool ours = ThemeDarkMenuIsOurs(mii.dwItemData);
        if ((mii.fType & MFT_OWNERDRAW) != 0)
        {
            if (ours)
                ((ThemeDarkMenuItemData*)mii.dwItemData)->HasSubmenu = mii.hSubMenu != NULL;
            if (ours && mii.hSubMenu != NULL)
                ThemeDarkMenuApplyLevel(mii.hSubMenu, false, depth + 1);
            continue; // converted before, or somebody else's owner-drawn item: left alone
        }
        if (mii.dwItemData != 0 && !ours)
            continue; // the item carries the application's own data - never replaced
        if ((mii.fType & MFT_BITMAP) != 0 || mii.hbmpItem != NULL)
            continue; // an item with a bitmap keeps the system's drawing

        ThemeDarkMenuItemData* d = ours ? (ThemeDarkMenuItemData*)mii.dwItemData : new ThemeDarkMenuItemData;
        // an item reset by ModifyMenu keeps its data (ours): the label is read again
        d->Text = ThemeDarkMenuItemText(menu, i);
        d->Separator = (mii.fType & MFT_SEPARATOR) != 0;
        d->BarItem = barLevel;
        d->HasSubmenu = mii.hSubMenu != NULL;
        if (!ours)
        {
            AcquireSRWLockExclusive(&g.Lock);
            g.Live.insert(d);
            ReleaseSRWLockExclusive(&g.Lock);
        }

        MENUITEMINFOW set;
        memset(&set, 0, sizeof(set));
        set.cbSize = sizeof(set);
        set.fMask = MIIM_FTYPE | MIIM_DATA;
        set.fType = mii.fType | MFT_OWNERDRAW;
        set.dwItemData = (ULONG_PTR)d;
        if (!SetMenuItemInfoW(menu, i, TRUE, &set) && !ours)
        {
            AcquireSRWLockExclusive(&g.Lock);
            g.Live.erase(d);
            ReleaseSRWLockExclusive(&g.Lock);
            delete d;
            continue;
        }
        if (mii.hSubMenu != NULL)
            ThemeDarkMenuApplyLevel(mii.hSubMenu, false, depth + 1);
    }

    // the menu surface itself (gutter, margins, the bar strip)
    MENUINFO mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    mi.fMask = MIM_BACKGROUND;
    mi.hbrBack = ThemeDarkMenuBrush(barLevel ? COLOR_MENUBAR : COLOR_MENU);
    SetMenuInfo(menu, &mi);
}

// a window's menu bar and every popup under it
inline void ThemeDarkMenuApply(HMENU bar) { ThemeDarkMenuApplyLevel(bar, true, 0); }

// a popup on its own (a context menu before TrackPopupMenu, a submenu filled when it opens)
inline void ThemeDarkMenuApplyPopup(HMENU popup) { ThemeDarkMenuApplyLevel(popup, false, 0); }

// Gives every converted item of 'menu' (and its submenus) its native type back and clears the
// surfaces. freeNow: the paint data are deleted at once (the menu is about to be destroyed, or only
// this thread ever draws it); otherwise they are kept until ThemeDarkMenuReleaseResources (a menu
// shared by windows of several threads - one of them might be drawing an item right now).
inline void ThemeDarkMenuRestoreLevel(HMENU menu, bool freeNow, int depth)
{
    if (menu == NULL || depth > 16)
        return;
    ThemeDarkMenuState& g = ThemeDarkMenuGlobal();
    int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; i++)
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_DATA | MIIM_BITMAP;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
            continue;
        if (ThemeDarkMenuIsOurs(mii.dwItemData))
        {
            ThemeDarkMenuItemData* d = (ThemeDarkMenuItemData*)mii.dwItemData;
            MENUITEMINFOW set;
            memset(&set, 0, sizeof(set));
            set.cbSize = sizeof(set);
            // the bitmap set again (its own value) makes Windows measure the item anew - without it
            // the native item kept the owner-drawn size: a menu bar 1 px taller after Dark -> Default
            // (measured on the build, File Comparator and Disk Map)
            set.fMask = MIIM_FTYPE | MIIM_DATA | MIIM_BITMAP;
            set.fType = mii.fType & ~MFT_OWNERDRAW;
            set.dwItemData = 0;
            set.hbmpItem = mii.hbmpItem;
            SetMenuItemInfoW(menu, i, TRUE, &set);
            AcquireSRWLockExclusive(&g.Lock);
            g.Live.erase(d);
            if (freeNow)
                delete d;
            else
                g.Retired.push_back(d);
            ReleaseSRWLockExclusive(&g.Lock);
        }
        if (mii.hSubMenu != NULL)
            ThemeDarkMenuRestoreLevel(mii.hSubMenu, freeNow, depth + 1);
    }
    MENUINFO mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    mi.fMask = MIM_BACKGROUND;
    mi.hbrBack = NULL;
    SetMenuInfo(menu, &mi);
}

inline void ThemeDarkMenuRestore(HMENU menu, bool freeNow) { ThemeDarkMenuRestoreLevel(menu, freeNow, 0); }

// WM_DPICHANGED (424): every owner-drawn item is measured again at the next show (re-setting the
// item's bitmap is what makes Windows send WM_MEASUREITEM again - see codeview/darkmenu.cpp)
inline void ThemeDarkMenuRemeasure(HMENU menu, int depth = 0)
{
    if (menu == NULL || depth > 16)
        return;
    int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; i++)
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_BITMAP | MIIM_DATA;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
            continue;
        if ((mii.fType & MFT_OWNERDRAW) != 0 && ThemeDarkMenuIsOurs(mii.dwItemData))
        {
            MENUITEMINFOW set;
            memset(&set, 0, sizeof(set));
            set.cbSize = sizeof(set);
            set.fMask = MIIM_BITMAP;
            set.hbmpItem = mii.hbmpItem;
            SetMenuItemInfoW(menu, i, TRUE, &set);
        }
        if (mii.hSubMenu != NULL)
            ThemeDarkMenuRemeasure(mii.hSubMenu, depth + 1);
    }
}

// WM_MEASUREITEM (wParam 0); FALSE = not an item of this code
inline BOOL ThemeDarkMenuMeasureItem(MEASUREITEMSTRUCT* mis, UINT dpi)
{
    if (mis == NULL || mis->CtlType != ODT_MENU || !ThemeDarkMenuIsOurs(mis->itemData))
        return FALSE;
    const ThemeDarkMenuItemData* d = (const ThemeDarkMenuItemData*)mis->itemData;
    dpi = ThemeDarkMenuDpi(dpi);
    if (d->Separator)
    {
        mis->itemWidth = MulDiv(40, (int)dpi, 96);
        mis->itemHeight = MulDiv(5, (int)dpi, 96);
        return TRUE;
    }
    std::wstring label, accel;
    ThemeDarkMenuSplitLabel(d->Text, label, accel);
    HDC dc = GetDC(NULL);
    // the bold (default) item is measured bold - the widest the item can be drawn
    HFONT old = (HFONT)SelectObject(dc, ThemeDarkMenuFont(dpi, true));
    SIZE szLabel = {0, 0};
    SIZE szAccel = {0, 0};
    GetTextExtentPoint32W(dc, label.c_str(), (int)label.size(), &szLabel);
    if (!accel.empty())
        GetTextExtentPoint32W(dc, accel.c_str(), (int)accel.size(), &szAccel);
    SelectObject(dc, old);
    ReleaseDC(NULL, dc);
    if (d->BarItem)
    {
        // the system adds the check-mark column's width to an owner-drawn bar item (measured by
        // Git Client, 449); the text keeps 3 px each side
        int extra = ThemeDarkMenuMetric(SM_CXMENUCHECK, dpi) - 1;
        int pad = MulDiv(3, (int)dpi, 96);
        mis->itemWidth = szLabel.cx + 2 * pad > extra ? szLabel.cx + 2 * pad - extra : 1;
        mis->itemHeight = ThemeDarkMenuMetric(SM_CYMENU, dpi);
    }
    else
    {
        int gutter = ThemeDarkMenuMetric(SM_CXMENUCHECK, dpi) + MulDiv(6, (int)dpi, 96);
        mis->itemWidth = gutter + szLabel.cx + (accel.empty() ? 0 : MulDiv(24, (int)dpi, 96) + szAccel.cx) +
                         MulDiv(14, (int)dpi, 96);
        int h = szLabel.cy + MulDiv(8, (int)dpi, 96);
        int minH = ThemeDarkMenuMetric(SM_CYMENU, dpi);
        mis->itemHeight = h > minH ? h : minH;
    }
    return TRUE;
}

// a check / radio / arrow glyph: DrawFrameControl renders black on white into a mono bitmap; the
// mono -> colour BitBlt maps black to the text colour and white to the background colour
inline void ThemeDarkMenuGlyph(HDC dc, int x, int y, int cx, int cy, UINT dfcs, COLORREF fg, COLORREF bk)
{
    HDC mem = CreateCompatibleDC(dc);
    if (mem == NULL)
        return;
    HBITMAP bmp = CreateBitmap(cx, cy, 1, 1, NULL);
    if (bmp != NULL)
    {
        HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);
        RECT r = {0, 0, cx, cy};
        DrawFrameControl(mem, &r, DFC_MENU, dfcs);
        COLORREF oldTxt = SetTextColor(dc, fg);
        COLORREF oldBk = SetBkColor(dc, bk);
        BitBlt(dc, x, y, cx, cy, mem, 0, 0, SRCCOPY);
        SetTextColor(dc, oldTxt);
        SetBkColor(dc, oldBk);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
}

// WM_DRAWITEM (wParam 0); FALSE = not an item of this code
inline BOOL ThemeDarkMenuDrawItem(const DRAWITEMSTRUCT* dis, UINT dpi)
{
    if (dis == NULL || dis->CtlType != ODT_MENU || !ThemeDarkMenuIsOurs(dis->itemData))
        return FALSE;
    const ThemeDarkMenuItemData* d = (const ThemeDarkMenuItemData*)dis->itemData;
    dpi = ThemeDarkMenuDpi(dpi);
    HDC dc = dis->hDC;
    RECT rc = dis->rcItem;
    bool disabled = (dis->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0;
    bool selected = (dis->itemState & (ODS_SELECTED | ODS_HOTLIGHT)) != 0 && !disabled;

    int bkIndex;
    if (selected)
        bkIndex = d->BarItem ? COLOR_MENUHILIGHT : COLOR_HIGHLIGHT;
    else
        bkIndex = d->BarItem ? COLOR_MENUBAR : COLOR_MENU;
    COLORREF bkColor = ThemeDarkMenuColor(bkIndex);
    FillRect(dc, &rc, ThemeDarkMenuBrush(bkIndex));

    if (d->Separator)
    {
        // F-04: the core's etched pair
        int y = ThemeMenuSeparatorTop(rc.top, rc.bottom);
        int inset = MulDiv(8, (int)dpi, 96);
        for (int row = 0; row < 2; row++)
        {
            RECT line = {rc.left + inset, y + row, rc.right - inset, y + row + 1};
            FillRect(dc, &line, ThemeDarkMenuBrush(ThemeMenuSeparatorInkIndex(row)));
        }
        return TRUE;
    }

    COLORREF txtColor;
    if (disabled)
        txtColor = ThemeDarkMenuColor(ThemeMenuDisabledInkIndex(false));
    else if (selected)
        txtColor = ThemeDarkMenuColor(COLOR_HIGHLIGHTTEXT);
    else
        txtColor = ThemeDarkMenuColor(COLOR_MENUTEXT);

    std::wstring label, accel;
    ThemeDarkMenuSplitLabel(d->Text, label, accel);
    int oldBkMode = SetBkMode(dc, TRANSPARENT);
    COLORREF oldText = SetTextColor(dc, txtColor);
    HFONT oldFont = (HFONT)SelectObject(dc, ThemeDarkMenuFont(dpi, (dis->itemState & ODS_DEFAULT) != 0));
    UINT dt = DT_SINGLELINE | DT_VCENTER | DT_NOCLIP;
    if ((dis->itemState & ODS_NOACCEL) != 0)
        dt |= DT_HIDEPREFIX;

    bool clipArrow = false;
    if (d->BarItem)
        DrawTextW(dc, label.c_str(), (int)label.size(), &rc, dt | DT_CENTER);
    else
    {
        int check = ThemeDarkMenuMetric(SM_CXMENUCHECK, dpi);
        int gutter = check + MulDiv(6, (int)dpi, 96);
        RECT tr = rc;
        tr.left += gutter + MulDiv(2, (int)dpi, 96);
        DrawTextW(dc, label.c_str(), (int)label.size(), &tr, dt | DT_LEFT);
        if (!accel.empty())
        {
            RECT ar = rc;
            ar.right -= MulDiv(10, (int)dpi, 96);
            DrawTextW(dc, accel.c_str(), (int)accel.size(), &ar, dt | DT_RIGHT);
        }
        // radio vs check and the submenu read live as well (CheckMenuRadioItem sets MFT_RADIOCHECK
        // after the conversion; a submenu may be attached later)
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_SUBMENU;
        bool live = GetMenuItemInfoW((HMENU)dis->hwndItem, dis->itemID, FALSE, &mii) != FALSE;
        if ((dis->itemState & ODS_CHECKED) != 0)
        {
            UINT dfcs = live && (mii.fType & MFT_RADIOCHECK) != 0 ? DFCS_MENUBULLET : DFCS_MENUCHECK;
            int cy = ThemeDarkMenuMetric(SM_CYMENUCHECK, dpi);
            int gy = rc.top + ((rc.bottom - rc.top) - cy) / 2;
            ThemeDarkMenuGlyph(dc, rc.left + MulDiv(3, (int)dpi, 96), gy, check, cy, dfcs, txtColor, bkColor);
        }
        if (d->HasSubmenu || (live && mii.hSubMenu != NULL))
        {
            // F-01: the arrow in the row's ink
            COLORREF ink = ThemeDarkMenuColor(ThemeMenuArrowInkIndex(disabled, selected));
            RECT box = ThemeMenuArrowBox(rc, check, MulDiv(2, (int)dpi, 96));
            ThemeDarkMenuGlyph(dc, box.left, box.top, check, check, DFCS_MENUARROW, ink, bkColor);
            clipArrow = true;
        }
    }
    SelectObject(dc, oldFont);
    SetTextColor(dc, oldText);
    SetBkMode(dc, oldBkMode);
    if (clipArrow) // the system draws its own (black) arrow into this DC after WM_DRAWITEM
        ExcludeClipRect(dc, rc.left, rc.top, rc.right, rc.bottom);
    return TRUE;
}

// WM_MENUCHAR: owner-drawn items lose the automatic '&' mnemonic matching. 'hwnd' is the window that
// got the message (the typed character is in its encoding, 464). MNC_IGNORE = let the default run.
inline LRESULT ThemeDarkMenuHandleMenuChar(HWND hwnd, HMENU menu, WPARAM wParam)
{
    if (menu == NULL)
        return MAKELRESULT(0, MNC_IGNORE);
    WCHAR typed = (WCHAR)LOWORD(wParam);
    if (hwnd == NULL || !IsWindowUnicode(hwnd))
    {
        char mb[2];
        int mbLen = 0;
        if (HIBYTE(LOWORD(wParam)) != 0)
            mb[mbLen++] = (char)HIBYTE(LOWORD(wParam));
        mb[mbLen++] = (char)LOBYTE(LOWORD(wParam));
        WCHAR w[2];
        if (MultiByteToWideChar(CP_ACP, 0, mb, mbLen, w, 2) != 1)
            return MAKELRESULT(0, MNC_IGNORE);
        typed = w[0];
    }
    WCHAR ch = (WCHAR)(ULONG_PTR)CharLowerW((LPWSTR)(ULONG_PTR)typed);
    int count = GetMenuItemCount(menu);
    int first = -1;
    int matches = 0;
    for (int i = 0; i < count; i++)
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_DATA | MIIM_STATE;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
            continue;
        if ((mii.fType & MFT_OWNERDRAW) == 0 || !ThemeDarkMenuIsOurs(mii.dwItemData))
            continue;
        if ((mii.fState & (MFS_GRAYED | MFS_DISABLED)) != 0)
            continue;
        const std::wstring& text = ((const ThemeDarkMenuItemData*)mii.dwItemData)->Text;
        size_t amp = text.find(L'&');
        while (amp != std::wstring::npos && amp + 1 < text.size() && text[amp + 1] == L'&')
            amp = text.find(L'&', amp + 2); // a literal "&&"
        if (amp == std::wstring::npos || amp + 1 >= text.size())
            continue;
        if ((WCHAR)(ULONG_PTR)CharLowerW((LPWSTR)(ULONG_PTR)text[amp + 1]) == ch)
        {
            if (first < 0)
                first = i;
            matches++;
        }
    }
    if (matches == 1)
        return MAKELRESULT(first, MNC_EXECUTE);
    if (matches > 1)
        return MAKELRESULT(first, MNC_SELECT);
    return MAKELRESULT(0, MNC_IGNORE);
}

// F-02: the system draws a 1-px row of the light theme between a menu bar with owner-drawn items and
// the client area; painted over in the bar's colour after WM_NCPAINT / WM_NCACTIVATE (Git Client's
// CGcFrame::PaintMenuBarLine). Call only while the window's bar is dark.
// 'printDC' (WM_PRINT with PRF_NONCLIENT): the row is painted into that DC (window coordinates) - the
// non-client part DefWindowProc prints there does not pass WM_NCPAINT. Not a cure for every copy:
// PrintWindow with PW_RENDERFULLCONTENT does not send WM_PRINT here - measured, the internal viewer's
// such copy still shows the light row while its screen surface (window DC) is dark
inline void ThemeDarkMenuPaintBarLine(HWND hwnd, HDC printDC = NULL)
{
    if (hwnd == NULL || GetMenu(hwnd) == NULL || IsIconic(hwnd))
        return;
    RECT client, window;
    GetClientRect(hwnd, &client);
    MapWindowPoints(hwnd, NULL, (POINT*)&client, 2);
    GetWindowRect(hwnd, &window);
    OffsetRect(&client, -window.left, -window.top);
    RECT line = {client.left, client.top - 1, client.right, client.top};
    line.right = ThemeMenuBarLineRight(client.left, client.right, window.right - window.left); // F-03: over the scrollbar column too
    if (printDC != NULL)
    {
        FillRect(printDC, &line, ThemeDarkMenuBrush(COLOR_MENUBAR));
        return;
    }
    HDC dc = GetWindowDC(hwnd);
    if (dc != NULL)
    {
        FillRect(dc, &line, ThemeDarkMenuBrush(COLOR_MENUBAR));
        ReleaseDC(hwnd, dc);
    }
}

// whether the window's menu bar is converted now (its first item carries this code's paint data)
inline bool ThemeDarkMenuIsApplied(HMENU bar)
{
    if (bar == NULL || GetMenuItemCount(bar) <= 0)
        return false;
    MENUITEMINFOW mii;
    memset(&mii, 0, sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_FTYPE | MIIM_DATA;
    return GetMenuItemInfoW(bar, 0, TRUE, &mii) && (mii.fType & MFT_OWNERDRAW) != 0 &&
           ThemeDarkMenuIsOurs(mii.dwItemData);
}

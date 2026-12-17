// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Feature 512 (F-03): Disk Map's menu bar and its popups drawn in the Dark palette - the look of
// Code View / MD View, from the shared src/common/themes_darkmenu.h; native again in Default, also
// after a live theme switch (PLUGINEVENT_COLORSCHANGED -> WM_APP_THEMECHANGED, DiskMapPlugin.cpp).
// The shell's context menus (GUI.ShellMenu.h) stay the system's: their items belong to the shell
// and its extensions.

#pragma once

#ifdef SALAMANDER

#include "../../../common/themes_darkmenu.h"

#define WM_APP_THEMECHANGED (WM_APP + 5) // feature 512: the program's theme changed (DiskMapPlugin.cpp)

extern CSalamanderGeneralAbstract* SalamanderGeneral; // defined in DiskMapPlugin.cpp

inline COLORREF DiskMapDarkMenuColor(int index) { return SalamanderGeneral->GetThemeSysColor(index); }
inline HBRUSH DiskMapDarkMenuBrush(int index) { return SalamanderGeneral->GetThemeSysColorBrush(index); }

// the window's menu bar in the current theme; TRUE = it changed (draw the bar again)
inline BOOL DiskMapDarkMenuSync(HWND hwnd)
{
    HMENU menu = GetMenu(hwnd);
    if (menu == NULL)
        return FALSE;
    ThemeDarkMenuSetPalette(DiskMapDarkMenuColor, DiskMapDarkMenuBrush);
    BOOL applied = ThemeDarkMenuIsApplied(menu);
    if (SalamanderGeneral->IsDarkThemeActive())
    {
        ThemeDarkMenuApply(menu);
        return !applied;
    }
    if (applied)
    {
        ThemeDarkMenuRestore(menu, true); // only this window's thread draws its menu
        return TRUE;
    }
    return FALSE;
}

// the window's messages for the dark menu; TRUE = handled, 'result' is the answer
inline BOOL DiskMapDarkMenuMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
{
    switch (message)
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

    case WM_NCPAINT:
    case WM_NCACTIVATE:
        if (ThemeDarkMenuIsApplied(GetMenu(hwnd)))
        {
            result = DefWindowProc(hwnd, message, wParam, lParam);
            ThemeDarkMenuPaintBarLine(hwnd); // F-02: the light row under the bar
            return TRUE;
        }
        break;

    case WM_PRINT:
        if ((lParam & PRF_NONCLIENT) != 0 && ThemeDarkMenuIsApplied(GetMenu(hwnd)))
        {
            result = DefWindowProc(hwnd, message, wParam, lParam);
            ThemeDarkMenuPaintBarLine(hwnd, (HDC)wParam); // the same row in a printed copy (PrintWindow)
            return TRUE;
        }
        break;

    case WM_DPICHANGED:
        if (ThemeDarkMenuIsApplied(GetMenu(hwnd)))
        {
            ThemeDarkMenuRemeasure(GetMenu(hwnd)); // feature 424: the items at the new DPI
            DrawMenuBar(hwnd);
        }
        break; // the window's own handling runs as before

    case WM_APP_THEMECHANGED:
        if (DiskMapDarkMenuSync(hwnd))
            DrawMenuBar(hwnd);
        RedrawWindow(hwnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
        result = 0;
        return TRUE;

    case WM_DESTROY:
        ThemeDarkMenuRestore(GetMenu(hwnd), true); // the paint data, before the menu goes with the window
        break;                                     // the window's own handling runs as before
    }
    return FALSE;
}

#endif // SALAMANDER

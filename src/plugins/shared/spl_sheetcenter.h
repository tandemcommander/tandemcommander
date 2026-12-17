// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Feature 511: centres a plug-in's property sheet (its configuration dialog) over the parent when it
// is first shown - header-only, for the plug-ins' PropertySheet callbacks (PSCB_INITIALIZED).
//
// The plug-ins used to attach a winliblt CWindow to the sheet (a SetWindowLongPtr subclass) and
// detach it by a posted message. In between, the first page's WM_INITDIALOG installs the core's Dark
// frame subclass (ThemeSubclassPropSheetFrame, comctl SetWindowSubclass); the detach then restored
// the saved window procedure - the sheet's original one - and so unhooked comctl's whole subclass
// chain: the frame, the tab strip and the button row stayed light in Dark (measured in PictView,
// GitHub #25). A comctl subclass is removed in the chain, whatever was added after it.
//
// The caller's centring function gets the sheet's window; the subclass removes itself after the
// first centring or when the window is destroyed.

#include <windows.h>
#include <commctrl.h>

typedef void (*FSplSheetCenter)(HWND hSheet);

#define SPL_SHEETCENTER_SUBCLASS_ID 0x511C

static LRESULT CALLBACK SplSheetCenterSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
                                                   UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
    if (uMsg == WM_WINDOWPOSCHANGING && (((WINDOWPOS*)lParam)->flags & SWP_SHOWWINDOW) != 0)
    {
        FSplSheetCenter center = (FSplSheetCenter)dwRefData;
        if (center != NULL)
            center(hWnd);
        RemoveWindowSubclass(hWnd, SplSheetCenterSubclassProc, uIdSubclass); // centred once
    }
    else if (uMsg == WM_NCDESTROY)
        RemoveWindowSubclass(hWnd, SplSheetCenterSubclassProc, uIdSubclass);
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// call from the sheet's callback at PSCB_INITIALIZED
static inline void SplAttachSheetCentering(HWND hSheet, FSplSheetCenter center)
{
    if (hSheet != NULL)
        SetWindowSubclass(hSheet, SplSheetCenterSubclassProc, SPL_SHEETCENTER_SUBCLASS_ID, (DWORD_PTR)center);
}

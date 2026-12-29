// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salrebar.h (feature 570)
//
// When the text size of Windows changes, Windows posts every window with a frame the size it had before (SetWindowPos with
// SWP_ASYNCWINDOWPOS). The bars are higher by then: a rebar with RBS_AUTOSIZE moved them into fewer rows to fit the old
// height, and the drive bar ended behind the last button of the toolbar. A rebar sizes itself and is sized by its window,
// always directly, so a posted size is left out.
//
//*****************************************************************************

#include <windows.h>
#include <commctrl.h>

inline LRESULT CALLBACK SalRebarOwnSizeProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR)
{
    if (uMsg == WM_WINDOWPOSCHANGING && (((WINDOWPOS*)lParam)->flags & SWP_ASYNCWINDOWPOS))
        ((WINDOWPOS*)lParam)->flags |= SWP_NOSIZE;
    if (uMsg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, SalRebarOwnSizeProc, id);
    return DefSubclassProc(hwnd, uMsg, wParam, lParam);
}

// call it once, right after the rebar is made
inline void SalRebarOwnSize(HWND rebar)
{
    if (rebar != NULL)
        SetWindowSubclass(rebar, SalRebarOwnSizeProc, 570, 0);
}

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
// always directly, so a posted size is left out; the same for the bars in it.
//
//*****************************************************************************

#include <windows.h>
#include <commctrl.h>

// A posted size is left out. A window of winliblt attached over the procedure of a control (AttachToWindow, or CWindow::Create
// of a class of Windows) calls it from its own WindowProc: with a subclass on top of it winliblt could not give the control its
// procedure back at WM_DESTROY and the control never freed what it holds (one GDI object of every closed File Comparator).
inline void SalRefusePostedSize(UINT uMsg, LPARAM lParam)
{
    if (uMsg == WM_WINDOWPOSCHANGING && (((WINDOWPOS*)lParam)->flags & SWP_ASYNCWINDOWPOS))
        ((WINDOWPOS*)lParam)->flags |= SWP_NOSIZE;
}

inline LRESULT CALLBACK SalRebarOwnSizeProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR isRebar)
{
    SalRefusePostedSize(uMsg, lParam);
    // the bars in the rebar get their old size as well (now and then: the text of the main menu was cut at the bottom)
    if (isRebar && uMsg == RB_INSERTBANDW && lParam != 0 && // (another window may mean something else by the number)
        (((const REBARBANDINFOW*)lParam)->fMask & RBBIM_CHILD) && ((const REBARBANDINFOW*)lParam)->hwndChild != NULL)
    {
        SetWindowSubclass(((const REBARBANDINFOW*)lParam)->hwndChild, SalRebarOwnSizeProc, id, 0);
    }
    if (uMsg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, SalRebarOwnSizeProc, id);
    return DefSubclassProc(hwnd, uMsg, wParam, lParam);
}

// call it once, right after the rebar is made, before it gets its bands (not for a winliblt window, see SalRefusePostedSize)
inline void SalRebarOwnSize(HWND rebar)
{
    if (rebar != NULL)
        SetWindowSubclass(rebar, SalRebarOwnSizeProc, 570, TRUE);
}

// the same for another child that only its own window sizes (File Comparator: its headers and views got the size from before
// the change, seen with the real setting only)
inline void SalChildOwnSize(HWND child)
{
    if (child != NULL)
        SetWindowSubclass(child, SalRebarOwnSizeProc, 570, FALSE);
}

// The font of a bar in the rebar changed while its window is open: the band 'id' gets the size the bar needs now, wider or
// narrower, as if it had just been inserted ('cx' and 'cy' = the needed size of the bar). The rebar lays itself out and
// tells its window (RBN_AUTOSIZE, RBN_HEIGHTCHANGE).
inline void SalRebarBandNeeds(HWND rebar, UINT id, int cx, int cy)
{
    LRESULT index = SendMessageW(rebar, RB_IDTOINDEX, id, 0);
    if (index == -1)
        return;
    REBARBANDINFOW band;
    ZeroMemory(&band, sizeof(band));
    band.cbSize = sizeof(band);
    band.fMask = RBBIM_CHILDSIZE;
    band.cxMinChild = cx;
    band.cyMinChild = cy;
    SendMessageW(rebar, RB_SETBANDINFOW, index, (LPARAM)&band);
}

// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include <crtdbg.h>
#include <ostream>
#include <commctrl.h>
//#include <stdio.h>

#include "spl_com.h"
#include "spl_base.h"
#include "spl_gen.h"
#include "spl_arc.h"
#include "spl_menu.h"
#include "dbg.h"

#include "array2.h"

#include "selfextr\\comdefs.h"
#include "selfextr\\resource.h"
#include "config.h"
#include "typecons.h"
#include "chicon.h"
#include "common.h"
#include "prevsfx.h"

// feature 036: dark-theme touchpoints, defined in dialogs.cpp (dialogs.h is not
// includable here - it needs types this translation unit does not know)
BOOL ZIPThemeDlgMsg(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam, INT_PTR* result);

WNDPROC OrigLinkControlProc;

#define PGC_FONT RGB(0, 0, 192)

LRESULT CALLBACK LinkControlProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("LinkControlProc(, 0x%X, 0x%IX, 0x%IX)", uMsg, wParam,
                        lParam);
    static HCURSOR hand;

    switch (uMsg)
    {
    case WM_PAINT:
    {
        RECT r;
        PAINTSTRUCT ps;
        WCHAR txt[MAX_PATH];
        DWORD c;
        UINT format = DT_SINGLELINE | DT_BOTTOM | DT_NOPREFIX;

        GetClientRect(hWnd, &r);
        BeginPaint(hWnd, &ps);
        HBRUSH DialogBrush = CreateSolidBrush(SalamanderGeneral->GetThemeSysColor(COLOR_BTNFACE));
        if (DialogBrush)
        {
            FillRect(ps.hdc, &r, DialogBrush);
            DeleteObject(DialogBrush);
        }
        HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
        LOGFONT lf;
        GetObject(hFont, sizeof(lf), &lf);
        lf.lfUnderline = TRUE;
        hFont = CreateFontIndirect(&lf);
        // feature 550: the dark blue of the link cannot be read on the dark dialog
        c = SalamanderGeneral->IsDarkThemeActive() ? SalamanderGeneral->GetThemeSysColor(COLOR_HOTLIGHT) : PGC_FONT;
        format |= DT_RIGHT;

        HFONT hOldFont = (HFONT)SelectObject(ps.hdc, hFont);
        SetTextColor(ps.hdc, c);
        int prevBkMode = SetBkMode(ps.hdc, TRANSPARENT);
        int len = GetWindowTextW(hWnd, txt, MAX_PATH);
        DrawTextW(ps.hdc, txt, len, &r, format);
        SetBkMode(ps.hdc, prevBkMode);
        SelectObject(ps.hdc, hOldFont);
        DeleteObject(hFont);
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_SETCURSOR:
        SetCursor(hand);
        return TRUE;

    case WM_LBUTTONDOWN:
    {
        // feature 465: only a whole address is opened (a cut one would open another page);
        // feature 521: the window's own UTF-16 text, opened with the wide call
        int units = 0;
        WCHAR* link = SalWindowTextWAlloc(hWnd, &units);
        if (link != NULL)
        {
            // plain path: the web address of the self-extractor text
            ShellExecuteW(hWnd, L"open", link, NULL, NULL, SW_SHOWNORMAL);
            SalWindowTextWFree(link, units);
        }
        break;
    }

    case WM_USER_SETHCURSOR:
    {
        hand = (HCURSOR)wParam;
        return TRUE;
    }
    }
    return CallWindowProc(OrigLinkControlProc, hWnd, uMsg, wParam, lParam);
}

INT_PTR WINAPI SfxPreviewDlgProc(HWND dlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("SfxPreviewDlgProc(, 0x%X, 0x%IX, 0x%IX)", uMsg, wParam,
                        lParam);

    INT_PTR themeResult; // feature 036: dark-theme touchpoints
    if (ZIPThemeDlgMsg(dlg, uMsg, wParam, lParam, &themeResult))
        return themeResult;
    static bool processingCommand = false;
    static bool aboutShowed = false;
    static int dlgWinWidth;
    static int dlgWinAboutHeigth;
    static int dlgWinHeigth;
    static CPreviewInitData* data;

    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        SalamanderGUI->ArrangeHorizontalLines(dlg);
        data = (CPreviewInitData*)lParam;
        LinkControlProc(GetDlgItem(dlg, IDC_WEBLINK), WM_USER_SETHCURSOR,
                        (WPARAM)LoadCursor(data->SfxHInstance, MAKEINTRESOURCE(IDCURSOR_HAND)), 0);
        // code-page text: the settings of the self-extractor, kept in the code page
        OrigLinkControlProc = (WNDPROC)SetWindowLongPtr(GetDlgItem(dlg, IDC_WEBLINK), GWLP_WNDPROC, (LONG_PTR)LinkControlProc);
        if (data->SmallIcon)
            SendMessage(dlg, WM_SETICON, ICON_BIG, (LPARAM)data->SmallIcon);
        if (data->LargeIcon)
            SendMessage(GetDlgItem(dlg, IDC_ANIMATION), STM_SETICON, (WPARAM)data->LargeIcon, 0);
        // code-page text: the settings of the self-extractor, kept in the code page
        SalSetWindowTextCp(dlg, data->Settings->Title); // the settings are kept in the code page
        // feature 521: the current folder as UTF-16 (only shown, never used as a name); empty when
        // it cannot be read or does not fit (never cut)
        WCHAR path[MAX_PATH];
        DWORD pathLen = GetCurrentDirectoryW(MAX_PATH, path);
        if (pathLen == 0 || pathLen >= MAX_PATH)
            path[0] = 0;
        SetDlgItemTextW(dlg, IDC_PATH, path);
        // code-page text: the settings of the self-extractor, kept in the code page
        SalSendDlgItemTextCp(dlg, IDOK, WM_SETTEXT, 0, data->Settings->ExtractBtnText);
        SalSetDlgItemTextU8(dlg, IDC_ABOUT, data->AboutButton1);
        // code-page text: the settings of the self-extractor, kept in the code page
        SalSendDlgItemTextCp(dlg, IDC_VENDOR, WM_SETTEXT, 0, data->Settings->Vendor);
        // code-page text: the settings of the self-extractor, kept in the code page
        SalSendDlgItemTextCp(dlg, IDC_WEBLINK, WM_SETTEXT, 0, data->Settings->WWW);
        ShowWindow(GetDlgItem(dlg, IDC_FILE), SW_HIDE);
        ShowWindow(GetDlgItem(dlg, IDC_PROGRESS), SW_HIDE);
        ShowWindow(GetDlgItem(dlg, IDC_FILENAME), SW_HIDE);
        // code-page text: the settings of the self-extractor, kept in the code page
        SalSendDlgItemTextCp(dlg, IDC_TEXT, WM_SETTEXT, 0, data->Settings->Text);
        LONG style = GetWindowLong(GetDlgItem(dlg, IDC_WEBLINK), GWL_STYLE);
        if (style)
        {
            style = style | SS_NOTIFY;
            SetWindowLong(GetDlgItem(dlg, IDC_WEBLINK), GWL_STYLE, style);
        }
        // code-page text: the settings of the self-extractor, kept in the code page
        SalSendDlgItemTextCp(dlg, IDC_ABOUTTEXT, WM_SETTEXT, 0, data->About);
        SalamanderGeneral->MultiMonCenterWindow(dlg, NULL, FALSE); // center it relative to the desktop
        SetFocus(GetDlgItem(dlg, IDOK));

        RECT r;
        GetWindowRect(dlg, &r);
        dlgWinWidth = r.right - r.left;
        dlgWinAboutHeigth = r.bottom - r.top;
        RECT r2;
        GetWindowRect(GetDlgItem(dlg, IDC_SEPARATOR), &r2);
        // an application built with a newer platform toolset handles dialog sizes differently; see
        // https://social.msdn.microsoft.com/Forums/vstudio/en-US/7ca548b5-8931-41dc-ac1d-ed9aed223d7a/different-dialog-box-position-and-size-with-visual-c-2012
        // https://connect.microsoft.com/VisualStudio/feedback/details/768135/different-dialog-box-size-and-position-when-compiled-in-visual-c-2012-vs-2010-2008
        // therefore the original logic no longer works (in VC2012+ the window is shorter than in VC2010-): dlgWinHeigth = r2.top - r.top + 1;
        // fix: dlgWinHeigth = full window height minus the difference between the client area height and the separator position
        //         within the dialog's client area
        POINT p;
        p.x = r2.left;
        p.y = r2.top;
        ScreenToClient(dlg, &p);
        GetClientRect(dlg, &r2);
        dlgWinHeigth = dlgWinAboutHeigth - (r2.bottom - p.y) - 2; // subtract 2 to match the original VC2010- height

        SetWindowPos(dlg, 0, 0, 0, dlgWinWidth, dlgWinHeigth, SWP_NOMOVE | SWP_NOZORDER);
        return TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return FALSE;

        case IDC_ABOUT:
            if (!processingCommand)
            {
                processingCommand = true;
                if (aboutShowed)
                {
                    SetWindowPos(dlg, 0, 0, 0, dlgWinWidth, dlgWinHeigth, SWP_NOMOVE | SWP_NOZORDER);
                    SalSetDlgItemTextU8(dlg, IDC_ABOUT, data->AboutButton1);
                    aboutShowed = false;
                }
                else
                {
                    SetWindowPos(dlg, 0, 0, 0, dlgWinWidth, dlgWinAboutHeigth, SWP_NOMOVE | SWP_NOZORDER);
                    SalSetDlgItemTextU8(dlg, IDC_ABOUT, data->AboutButton2);
                    aboutShowed = true;
                }
                processingCommand = false;
            }
            return TRUE;
        }
        break;

    case WM_DESTROY:
        // code-page text: the settings of the self-extractor, kept in the code page
        SetWindowLongPtr(GetDlgItem(dlg, IDC_WEBLINK), GWLP_WNDPROC, (LONG_PTR)OrigLinkControlProc);
        return TRUE;
    }
    return FALSE;
}

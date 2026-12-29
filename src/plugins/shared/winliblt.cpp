// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

//****************************************************************************
//
// Copyright (c) 2023 Open Salamander Authors
//
// This is a part of the Open Salamander SDK library.
//
//****************************************************************************

#include "precomp.h"
//#include <windows.h>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif // _MSC_VER
#include <limits.h>
#include <stdio.h>
//#include <commctrl.h>  // potrebuju HIMAGELIST
#include <ostream>
#ifdef __BORLANDC__
#include <stdlib.h>
#endif // __BORLANDC__
#include "../../common/salwintext.h" // feature 465: window text read whole into a code-page buffer

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#include "spl_base.h"
#include "spl_com.h" // feature 036: types required by spl_gen.h
#include "spl_gen.h" // feature 036: theme provider interface
#include "dbg.h"

#ifdef ENABLE_PROPERTYDIALOG
#include "arraylt.h"
#endif // ENABLE_PROPERTYDIALOG

#include "winliblt.h"
#include "splunicode.h" // feature 104: WTF-8 conversions in CTransferInfo::EditLine
#include "../../common/saltextu8.h" // feature 546: texts shown with the wide functions

#ifdef _MSC_VER
#ifndef itoa
#define itoa _itoa
#endif // itoa
#endif // _MSC_VER

char CWINDOW_CLASSNAME[100] = "";
char CWINDOW_CLASSNAME2[100] = ""; // nema CS_VREDRAW | CS_HREDRAW

ATOM AtomObject = 0; // "property" okna s ukazatelem na objekt (pouzivane ve WindowsManageru)
CWindowsManager WindowsManager;

char WinLibStrings[WLS_COUNT][512] = { // UTF-8 (feature 546)
    "Invalid number!",
    "Error"};

FWinLibLTHelpCallback WinLibLTHelpCallback = NULL; // callbacku pro pripojeni na HTML help

// feature 036: theme provider for dark-mode dialog support; NULL = theming off
static CSalamanderGeneralAbstract* WinLibThemeProvider = NULL;
// feature 552: posted by the core (themes.cpp, ThemeSyncOpenWindows) to the open dialogs after a theme switch
static const UINT ThemeSwitchedMsg = RegisterWindowMessageW(L"TandemCommanderThemeSwitched");

//
// ****************************************************************************

void SetWinLibStrings(const char* invalidNumber, const char* error)
{
    lstrcpyn(WinLibStrings[WLS_INVALID_NUMBER], invalidNumber, _countof(WinLibStrings[0]));
    lstrcpyn(WinLibStrings[WLS_ERROR], error, _countof(WinLibStrings[0]));
}

void SetupWinLibHelp(FWinLibLTHelpCallback helpCallback)
{
    WinLibLTHelpCallback = helpCallback;
}

// feature 049: WinLib validation boxes routed through the themed message box
static int WinLibLTThemeMessageBox(HWND hParent, LPCTSTR lpText, LPCTSTR lpCaption, UINT uType)
{
    if (WinLibThemeProvider != NULL)
        return WinLibThemeProvider->SalMessageBox(hParent, lpText, lpCaption, uType);
    return SalWinMessageBoxU8(hParent, lpText, lpCaption, uType);
}

void SetupWinLibTheme(CSalamanderGeneralAbstract* salamander)
{
    WinLibThemeProvider = salamander;
}

BOOL InitializeWinLib(const char* pluginName, HINSTANCE dllInstance)
{
    lstrcpyn(CWINDOW_CLASSNAME, pluginName, 50);
    strcat(CWINDOW_CLASSNAME, " - WinLib Universal Window");
    lstrcpyn(CWINDOW_CLASSNAME2, pluginName, 50);
    strcat(CWINDOW_CLASSNAME2, " - WinLib Universal Window2");

    AtomObject = GlobalAddAtom("object handle"); // vsechny pluginy budou pouzivat stejny atom, zadna kolize
    if (AtomObject == 0)
    {
        TRACE_E("GlobalAddAtom has failed");
        return FALSE;
    }

    INITCOMMONCONTROLSEX initCtrls;
    initCtrls.dwSize = sizeof(INITCOMMONCONTROLSEX);
    initCtrls.dwICC = ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES |
                      ICC_TAB_CLASSES | ICC_COOL_CLASSES;
    if (!InitCommonControlsEx(&initCtrls))
    {
        TRACE_E("InitCommonControlsEx failed");
        return FALSE;
    }

    if (!CWindow::RegisterUniversalClass(dllInstance))
    {
        DWORD err = GetLastError();
        TRACE_C("Registration of the universal window has failed. Error=" << err);
        return FALSE;
    }
    return TRUE;
}

void ReleaseWinLib(HINSTANCE dllInstance)
{
    if (WindowsManager.WindowsCount != 0)
    {
        // pruser - po unloadu pluginu muze spadnout soft, protoze se zavola window-procedura
        //          v unloadnutem DLL (jde-li o okna zabita v ramci zabitych threadu, je to OK)
        TRACE_E("Unable to release WinLibLT - some window or dialog (count = " << WindowsManager.WindowsCount << ") is still attached to WinLibLT!");
        // return;  // pokud slo o okno v killnutem threadu, pujde WinLibLT uvolnit, jinak unregister-funkce vrati error
    }

    // provedeme odregistrovani trid, aby pri dalsim loadu pluginu mohly byt znovu zaregistrovany
    if (CWINDOW_CLASSNAME2[0] != 0 && CWINDOW_CLASSNAME[0] != 0)
    {
        if (!UnregisterClass(CWINDOW_CLASSNAME2, dllInstance))
            TRACE_E("UnregisterClass(CWINDOW_CLASSNAME2) failed!");
        if (!UnregisterClass(CWINDOW_CLASSNAME, dllInstance))
            TRACE_E("UnregisterClass(CWINDOW_CLASSNAME) failed!");
    }

    if (AtomObject != 0)
        GlobalDeleteAtom(AtomObject);
}

//
// ****************************************************************************
// CWindow
//
// lpvParam - v pripade, ze se pri CreateWindow zavola CWindow::CWindowProc
//            (je v tride okna), musi obsahovat adresu objektu vytvareneho okna

HWND CWindow::CreateEx(DWORD dwExStyle,        // extended window style
                       LPCTSTR lpszClassName,  // address of registered class name
                       LPCTSTR lpszWindowName, // address of window name
                       DWORD dwStyle,          // window style
                       int x,                  // horizontal position of window
                       int y,                  // vertical position of window
                       int nWidth,             // window width
                       int nHeight,            // window height
                       HWND hwndParent,        // handle of parent or owner window
                       HMENU hmenu,            // handle of menu or child-window identifier
                       HINSTANCE hinst,        // handle of application instance
                       LPVOID lpvParam)        // ukazatel na objekt vytvareneho okna
{
    HWND hWnd = SalCreateWindowExU8(dwExStyle, // feature 546: the title is UTF-8
                               lpszClassName,
                               lpszWindowName,
                               dwStyle,
                               x,
                               y,
                               nWidth,
                               nHeight,
                               hwndParent,
                               hmenu,
                               hinst,
                               lpvParam);
    if (hWnd != 0)
    {
        if (WindowsManager.GetWindowPtr(hWnd) == NULL) // pokud se jeste neni ve WindowsManageru
            AttachToWindowKeepKind(hWnd);              // tak ho pridame -> subclassing (feature 546: a system control stays UTF-16)
    }
    return hWnd;
}

HWND CWindow::Create(LPCTSTR lpszClassName,  // address of registered class name
                     LPCTSTR lpszWindowName, // address of window name
                     DWORD dwStyle,          // window style
                     int x,                  // horizontal position of window
                     int y,                  // vertical position of window
                     int nWidth,             // window width
                     int nHeight,            // window height
                     HWND hwndParent,        // handle of parent or owner window
                     HMENU hmenu,            // handle of menu or child-window identifier
                     HINSTANCE hinst,        // handle of application instance
                     LPVOID lpvParam)        // ukazatel na objekt vytvareneho okna
{
    return CreateEx(0,
                    lpszClassName,
                    lpszWindowName,
                    dwStyle,
                    x,
                    y,
                    nWidth,
                    nHeight,
                    hwndParent,
                    hmenu,
                    hinst,
                    lpvParam);
}

void CWindow::AttachToWindow(HWND hWnd)
{
    UnicodeWnd = FALSE;
    DefWndProc = (WNDPROC)GetWindowLongPtr(hWnd, GWLP_WNDPROC);
    if (DefWndProc == NULL)
    {
        TRACE_E("Bad window handle. hWnd = " << hWnd);
        DefWndProc = DefWindowProc;
        return;
    }
    if (!WindowsManager.AddWindow(hWnd, this))
    {
        TRACE_E("Error during attaching object to window.");
        DefWndProc = DefWindowProc;
        return;
    }
    HWindow = hWnd;
    SetWindowLongPtr(HWindow, GWLP_WNDPROC, (LONG_PTR)CWindowProc);

    if (DefWndProc == CWindow::CWindowProc) // to by byla rekurze
    {
        TRACE_C("This should never happen.");
        DefWndProc = DefWindowProc;
    }
}

void CWindow::AttachToWindowKeepKind(HWND hWnd)
{
    if (hWnd == NULL || !IsWindowUnicode(hWnd))
    {
        AttachToWindow(hWnd); // a code-page window: nothing to keep
        return;
    }
    // feature 102: read and install the window procedure through the W entry points, so the
    // window stays Unicode and DefWndProc is the real UTF-16 procedure (not a code-page thunk)
    UnicodeWnd = FALSE;
    DefWndProc = (WNDPROC)GetWindowLongPtrW(hWnd, GWLP_WNDPROC);
    if (DefWndProc == NULL)
    {
        TRACE_E("Bad window handle. hWnd = " << hWnd);
        DefWndProc = DefWindowProcW;
        return;
    }
    if (!WindowsManager.AddWindow(hWnd, this))
    {
        TRACE_E("Error during attaching object to window.");
        DefWndProc = DefWindowProc;
        return;
    }
    HWindow = hWnd;
    UnicodeWnd = TRUE;
    SetWindowLongPtrW(HWindow, GWLP_WNDPROC, (LONG_PTR)CWindowProc);

    if (DefWndProc == CWindow::CWindowProc) // that would be a recursion
    {
        TRACE_C("This should never happen.");
        DefWndProc = DefWindowProcW;
    }
}

void CWindow::AttachToControl(HWND dlg, int ctrlID)
{
    if (dlg == NULL)
    {
        TRACE_E("Incorrect call to CWindow::AttachToControl.");
        return;
    }
    HWND hwnd = GetDlgItem(dlg, ctrlID);
    if (hwnd == NULL)
        TRACE_E("Control with ctrlID = " << ctrlID << " is not in dialog.");
    else
        AttachToWindowKeepKind(hwnd); // feature 546
}

void CWindow::DetachWindow()
{
    if (HWindow != NULL)
    {
        WindowsManager.DetachWindow(HWindow);
        if (UnicodeWnd) // feature 102: give the Unicode procedure back through the W entry point
            SetWindowLongPtrW(HWindow, GWLP_WNDPROC, (LONG_PTR)DefWndProc);
        else
            SetWindowLongPtr(HWindow, GWLP_WNDPROC, (LONG_PTR)DefWndProc);
        UnicodeWnd = FALSE;
        HWindow = NULL;
    }
}

LRESULT
CWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg >= 0xC000 && uMsg == SalSetTextWMessage() && !UnicodeWnd) // feature 546: a text for a code-page subclass
        return SalOnSetTextW(DefWndProc, HWindow, wParam, lParam);
    switch (uMsg)
    {
    case WM_HELP:
    {
        if (WinLibLTHelpCallback != NULL && HelpID != -1 &&
            (GetKeyState(VK_CONTROL) & 0x8000) == 0 && (GetKeyState(VK_SHIFT) & 0x8000) == 0)
        {
            WinLibLTHelpCallback(HWindow, HelpID);
            return TRUE;
        }
        if (GetWindowLong(HWindow, GWL_STYLE) & WS_CHILD)
            break;   // pokud F1 nezpracujeme a pokud je to child okno, nechame F1 propadnout do parenta
        return TRUE; // pokud to neni child, ukoncime zpracovani F1
    }
    }
    if (UnicodeWnd) // feature 102: the messages arrived as UTF-16, forward them as such
        return CallWindowProcW((WNDPROC)DefWndProc, HWindow, uMsg, wParam, lParam);
    return CallWindowProc((WNDPROC)DefWndProc, HWindow, uMsg, wParam, lParam);
}

LRESULT CALLBACK
CWindow::CWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CWindow* wnd;
    switch (uMsg)
    {
    case WM_CREATE: // prvni zprava - pripojeni objektu k oknu
    {
        // osetrim MDI_CHILD_WINDOW
        if (((CREATESTRUCT*)lParam)->dwExStyle & WS_EX_MDICHILD)
            wnd = (CWindow*)((MDICREATESTRUCT*)((CREATESTRUCT*)lParam)->lpCreateParams)->lParam;
        else
            wnd = (CWindow*)((CREATESTRUCT*)lParam)->lpCreateParams;
        if (wnd == NULL)
        {
            TRACE_E("Error during creating of window.");
            return FALSE;
        }
        else
        {
            wnd->HWindow = hwnd;
            //--- zarazeni okna podle hwnd do seznamu oken
            if (!WindowsManager.AddWindow(hwnd, wnd)) // chyba
            {
                TRACE_E("Error during creating of window.");
                return FALSE;
            }
        }
        break;
    }

    case WM_DESTROY: // posledni zprava - odpojeni objektu od okna
    {
        wnd = (CWindow*)WindowsManager.GetWindowPtr(hwnd);
        if (wnd != NULL && wnd->Is(otWindow))
        {
            // Petr: posunul jsem dolu pod wnd->WindowProc(), aby behem WM_DESTROY
            //       jeste dochazely zpravy (potreboval Lukas)
            // WindowsManager.DetachWindow(hwnd);

            LRESULT res = wnd->WindowProc(uMsg, wParam, lParam);

            // ted uz zase do stare procedury (kvuli subclassingu)
            WindowsManager.DetachWindow(hwnd);

            // pokud aktualni WndProc je jina nez nase, nebudeme ji menit,
            // protoze nekdo v rade subclasseni uz vratil puvodni WndProc
            if (wnd->UnicodeWnd) // feature 102: read and restore through the W entry points
            {
                WNDPROC currentWndProcW = (WNDPROC)GetWindowLongPtrW(wnd->HWindow, GWLP_WNDPROC);
                if (currentWndProcW == CWindow::CWindowProc)
                    SetWindowLongPtrW(wnd->HWindow, GWLP_WNDPROC, (LONG_PTR)wnd->DefWndProc);
                wnd->UnicodeWnd = FALSE;
            }
            else
            {
                WNDPROC currentWndProc = (WNDPROC)GetWindowLongPtr(wnd->HWindow, GWLP_WNDPROC);
                if (currentWndProc == CWindow::CWindowProc)
                    SetWindowLongPtr(wnd->HWindow, GWLP_WNDPROC, (LONG_PTR)wnd->DefWndProc);
            }

            if (wnd->IsAllocated())
                delete wnd;
            else
                wnd->HWindow = NULL; // uz neni pripojeny
            if (res == 0)
                return 0; // aplikace ji zpracovala
            wnd = NULL;
        }
        break;
    }

    default:
    {
        wnd = (CWindow*)WindowsManager.GetWindowPtr(hwnd);
#if defined(_DEBUG) || defined(__DEBUG_WINLIB)
        if (wnd != NULL && !wnd->Is(otWindow))
        {
            TRACE_C("This should never happen.");
            wnd = NULL;
        }
#endif
    }
    }
    //--- zavolani metody WindowProc(...) prislusneho objektu okna
    if (wnd != NULL)
        return wnd->WindowProc(uMsg, wParam, lParam);
    else
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    // chyba nebo message prisla pred WM_CREATE
}

BOOL CWindow::RegisterUniversalClass(HINSTANCE dllInstance)
{
    WNDCLASS CWindowClass;
    CWindowClass.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    CWindowClass.lpfnWndProc = CWindow::CWindowProc;
    CWindowClass.cbClsExtra = 0;
    CWindowClass.cbWndExtra = 0;
    CWindowClass.hInstance = dllInstance;
    CWindowClass.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    CWindowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    CWindowClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    CWindowClass.lpszMenuName = NULL;
    CWindowClass.lpszClassName = CWINDOW_CLASSNAME;

    BOOL ret = RegisterClass(&CWindowClass) != 0;
    if (ret)
    {
        CWindowClass.style = CS_DBLCLKS;
        CWindowClass.lpszClassName = CWINDOW_CLASSNAME2;
        ret = RegisterClass(&CWindowClass) != 0;
    }

    return ret;
}

BOOL CWindow::RegisterUniversalClass(UINT style, int cbClsExtra, int cbWndExtra, HINSTANCE dllInstance,
                                     HICON hIcon, HCURSOR hCursor, HBRUSH hbrBackground,
                                     LPCTSTR lpszMenuName, LPCTSTR lpszClassName,
                                     HICON hIconSm)
{
    WNDCLASSEX windowClass;
    windowClass.cbSize = sizeof(WNDCLASSEX);
    windowClass.style = style;
    windowClass.lpfnWndProc = CWindow::CWindowProc;
    windowClass.cbClsExtra = cbClsExtra;
    windowClass.cbWndExtra = cbWndExtra;
    windowClass.hInstance = dllInstance;
    windowClass.hIcon = hIcon;
    windowClass.hCursor = hCursor;
    windowClass.hbrBackground = hbrBackground;
    windowClass.lpszMenuName = lpszMenuName;
    windowClass.lpszClassName = lpszClassName;
    windowClass.hIconSm = hIconSm;

    return RegisterClassEx(&windowClass) != 0;
}

//
// ****************************************************************************
// CDialog
//

// feature 104: see WinLibSetTextLimit in winliblt.h; the size is a window property under an
// integer atom (no reference count on a string atom per call; freed with the window)
static ATOM WinLibTextLimitAtom()
{
    static ATOM atom = 0;
    if (atom == 0)
        atom = GlobalAddAtomA("TandemWinLibTextLimit");
    return atom;
}

void WinLibSetTextLimit(HWND ctrl, DWORD bytes)
{
    ATOM atom = WinLibTextLimitAtom();
    if (ctrl != NULL && atom != 0)
        SetPropA(ctrl, MAKEINTATOM(atom), (HANDLE)(ULONG_PTR)bytes);
}

BOOL WinLibTextFits(HWND ctrl)
{
    ATOM atom = WinLibTextLimitAtom();
    if (ctrl == NULL || atom == 0)
        return TRUE;
    DWORD bytes = (DWORD)(ULONG_PTR)GetPropA(ctrl, MAKEINTATOM(atom));
    if (bytes == 0)
        return TRUE; // not a field filled by EditLine
    int units = GetWindowTextLengthW(ctrl);
    if ((DWORD)units * 3 + 1 <= bytes) // fits whatever the characters
        return TRUE;
    WCHAR* w = (WCHAR*)malloc((units + 1) * sizeof(WCHAR));
    if (w == NULL)
        return TRUE; // cannot tell: EditLine decides
    w[0] = 0;
    GetWindowTextW(ctrl, w, units + 1);
    char* u8 = SplWToU8Alloc(w);
    BOOL fits = u8 == NULL || strlen(u8) < bytes;
    free(u8);
    free(w);
    return fits;
}

struct CWinLibTooLongSearch
{
    HWND Found;
};

static BOOL CALLBACK WinLibFindTooLongProc(HWND hwnd, LPARAM lParam)
{
    CWinLibTooLongSearch* s = (CWinLibTooLongSearch*)lParam;
    // only a field the user can edit is refused: a read-only, disabled or hidden field shows a
    // value the dialog filled (e.g. a path cut to 259 bytes, possibly inside a character, and
    // shown through the code page - its UTF-8 form can then exceed the recorded size); such a
    // field is not read back, and refusing it would block every button but Cancel (review S1)
    if (!IsWindowVisible(hwnd) || !IsWindowEnabled(hwnd))
        return TRUE;
    char cls[16];
    if (GetClassNameA(hwnd, cls, sizeof(cls)) > 0 && lstrcmpiA(cls, "Edit") == 0 &&
        (GetWindowLongPtr(hwnd, GWL_STYLE) & ES_READONLY) != 0)
    {
        return TRUE;
    }
    if (!WinLibTextFits(hwnd))
    {
        s->Found = hwnd;
        return FALSE;
    }
    return TRUE;
}

HWND WinLibFindTooLongText(HWND dlg)
{
    CWinLibTooLongSearch s;
    s.Found = NULL;
    if (dlg != NULL)
        EnumChildWindows(dlg, WinLibFindTooLongProc, (LPARAM)&s);
    return s.Found;
}

void WinLibRefuseTooLongText(HWND dlg, HWND ctrl)
{
    WCHAR text[512];
    if (FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                       ERROR_FILENAME_EXCED_RANGE, 0, text, 512, NULL) == 0)
        lstrcpynW(text, L"The filename or extension is too long.", 512);
    char caption[SAL_SHORTTEXT_U8];
    SplGetWindowTextU8(dlg, caption, _countof(caption)); // feature 546: the whole letters of a code-page dialog
    MessageBoxW(dlg, text, CSalShownText(caption).Text, MB_OK | MB_ICONEXCLAMATION);
    if (ctrl != NULL && IsWindowEnabled(ctrl) && IsWindowVisible(ctrl))
    {
        SendMessage(dlg, WM_NEXTDLGCTL, (WPARAM)ctrl, TRUE);
        SendMessage(ctrl, EM_SETSEL, 0, -1); // an edit selects all; a combo box ignores it
    }
}

BOOL CDialog::ValidateData()
{
    // feature 104: a field whose text does not fit its buffer is refused before anything is
    // validated or transferred (see WinLibSetTextLimit) - one message, nothing stored
    HWND tooLong = WinLibFindTooLongText(HWindow);
    if (tooLong != NULL)
    {
        WinLibRefuseTooLongText(HWindow, tooLong);
        return FALSE;
    }
    CTransferInfo ti(HWindow, ttDataFromWindow);
    Validate(ti);
    if (!ti.IsGood())
    {
        ti.EnsureControlIsFocused(ti.FailCtrlID);
        return FALSE;
    }
    else
        return TRUE;
}

BOOL CDialog::TransferData(CTransferType type)
{
    CTransferInfo ti(HWindow, type);
    Transfer(ti);
    if (!ti.IsGood())
    {
        TRACE_E("CDialog::TransferData(): This error should be detected in Validate() and not in Transfer() because already transferred data cannot be changed to their original values! It means that user cannot leave dialog box without changes using Cancel button now!");
        ti.EnsureControlIsFocused(ti.FailCtrlID);
        return FALSE;
    }
    else
        return TRUE;
}

INT_PTR
CDialog::Execute()
{
    Modal = TRUE;
    CSalUiTemplate dlg(Modul, ResID, Parent); // feature 570: the text size of Windows
    if (dlg.Get() == NULL)
        return -1;
    return DialogBoxIndirectParam(Modul, dlg.Get(), Parent,
                                  (DLGPROC)CDialog::CDialogProc, (LPARAM)this);
}

HWND CDialog::Create()
{
    Modal = FALSE;
    CSalUiTemplate dlg(Modul, ResID, Parent);
    if (dlg.Get() == NULL)
        return NULL;
    return CreateDialogIndirectParam(Modul, dlg.Get(), Parent,
                                     (DLGPROC)CDialog::CDialogProc, (LPARAM)this);
}

INT_PTR
CDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        TransferData(ttDataToWindow);
        return TRUE; // chci focus od DefDlgProc
    }

    case WM_HELP:
    {
        if (WinLibLTHelpCallback != NULL && HelpID != -1 &&
            (GetKeyState(VK_CONTROL) & 0x8000) == 0 && (GetKeyState(VK_SHIFT) & 0x8000) == 0)
        {
            WinLibLTHelpCallback(HWindow, HelpID);
        }
        return TRUE; // F1 nenechame propadnout do parenta ani pokud nevolame WinLibLTHelpCallback()
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDHELP:
        {
            if (WinLibLTHelpCallback != NULL && HelpID != -1 &&
                (GetKeyState(VK_CONTROL) & 0x8000) == 0 && (GetKeyState(VK_SHIFT) & 0x8000) == 0)
            {
                WinLibLTHelpCallback(HWindow, HelpID);
            }
            else
                TRACE_E("CDialog::DialogProc(): ignoring IDHELP: SetupWinLibHelp() was not called or HelpID is -1!");
            return TRUE;
        }

        case IDOK:
            if (!ValidateData() ||
                !TransferData(ttDataFromWindow))
                return TRUE;
        case IDCANCEL:
        {
            if (Modal)
                EndDialog(HWindow, wParam);
            else
                DestroyWindow(HWindow);
            return TRUE;
        }
        }
        break;
    }
    }
    return FALSE;
}

INT_PTR CALLBACK
CDialog::CDialogProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CDialog* dlg;
    switch (uMsg)
    {
    case WM_INITDIALOG: // prvni zprava - pripojeni objektu k dialogu
    {
        dlg = (CDialog*)lParam;
        if (dlg == NULL)
        {
            TRACE_E("Error during creating of dialog.");
            return TRUE;
        }
        else
        {
            dlg->HWindow = hwndDlg;
            //--- zarazeni okna podle hwndDlg do seznamu oken
            if (!WindowsManager.AddWindow(hwndDlg, dlg)) // chyba
            {
                TRACE_E("Error during creating of dialog.");
                return TRUE;
            }
            SalDialogTitleFromTemplate(hwndDlg, dlg->Modul, dlg->ResID); // feature 546
            dlg->NotifDlgJustCreated();      // zavedeno jako misto pro upravu layoutu dialogu
            if (WinLibThemeProvider != NULL) // feature 036: dark title bar + control theming
                WinLibThemeProvider->ThemeApplyToDialog(hwndDlg);
        }
        break;
    }

    case WM_DESTROY: // posledni zprava - odpojeni objektu od dialogu
    {
        dlg = (CDialog*)WindowsManager.GetWindowPtr(hwndDlg);
        INT_PTR ret = FALSE; // pro pripad, ze ji nezpracuje
        if (dlg != NULL && dlg->Is(otDialog))
        {
            // Petr: posunul jsem dolu pod wnd->WindowProc(), aby behem WM_DESTROY
            //       jeste dochazely zpravy (potreboval Lukas)
            // WindowsManager.DetachWindow(hwndDlg);

            ret = dlg->DialogProc(uMsg, wParam, lParam);

            WindowsManager.DetachWindow(hwndDlg);
            if (dlg->IsAllocated())
                delete dlg;
            else
                dlg->HWindow = NULL; // informace o odpojeni
        }
        return ret;
    }

    default:
    {
        dlg = (CDialog*)WindowsManager.GetWindowPtr(hwndDlg);
#if defined(_DEBUG) || defined(__DEBUG_WINLIB)
        if (dlg != NULL && !dlg->Is(otDialog))
        {
            TRACE_C("This should never happen.");
            dlg = NULL;
        }
#endif
    }
    }
    //--- zavolani metody DialogProc(...) prislusneho objektu dialogu
    if (dlg != NULL)
    {
        INT_PTR ret = dlg->DialogProc(uMsg, wParam, lParam);
        // feature 552: the theme was switched while the dialog is open (sent by the core to every
        // dialog that ThemeApplyToDialog was called for); the dialog object sees the message first
        if (uMsg == ThemeSwitchedMsg && WinLibThemeProvider != NULL)
            WinLibThemeProvider->ThemeApplyToDialog(hwndDlg);
        // feature 036: dark WM_CTLCOLOR* fallback when the dialog object left
        // the message unhandled (object handlers keep precedence, as in the core)
        if (ret == FALSE && WinLibThemeProvider != NULL &&
            WinLibThemeProvider->ThemeHandleCtlColor(uMsg, wParam, lParam, &ret))
            return ret;
        return ret;
    }
    else
        return FALSE; // chyba nebo message neprisla mezi WM_INITDIALOG a WM_DESTROY
}

//
// ****************************************************************************
// CPropSheetPage
//

#ifdef ENABLE_PROPERTYDIALOG

CPropSheetPage::CPropSheetPage(char* title, HINSTANCE modul, int resID,
                               DWORD flags, HICON icon, CObjectOrigin origin)
    : CDialog(modul, resID, NULL, origin)
{
    Init(title, modul, resID, icon, flags, origin);
}

CPropSheetPage::CPropSheetPage(char* title, HINSTANCE modul, int resID, int helpID,
                               DWORD flags, HICON icon, CObjectOrigin origin)
    : CDialog(modul, resID, helpID, NULL, origin)
{
    Init(title, modul, resID, icon, flags, origin);
}

void CPropSheetPage::Init(char* title, HINSTANCE modul, int resID,
                          HICON icon, DWORD flags, CObjectOrigin origin)
{
    Title = NULL;
    if (title != NULL)
    {
        int len = (int)strlen(title);
        Title = new char[len + 1];
        if (Title != NULL)
            strcpy(Title, title);
        else
            TRACE_E("Low memory!");
    }
    Flags = flags;
    Icon = icon;

    ParentDialog = NULL; // nastavuje se z CPropertyDialog::Execute()
}

CPropSheetPage::~CPropSheetPage()
{
    if (Title != NULL)
        delete[] Title;
}

BOOL CPropSheetPage::ValidateData()
{
    HWND tooLong = WinLibFindTooLongText(HWindow); // feature 104: see CDialog::ValidateData
    if (tooLong != NULL)
    {
        if (PropSheet_GetCurrentPageHwnd(Parent) != HWindow)
            PropSheet_SetCurSel(Parent, HWindow, 0);
        WinLibRefuseTooLongText(HWindow, tooLong);
        return FALSE;
    }
    CTransferInfo ti(HWindow, ttDataFromWindow);
    Validate(ti);
    if (!ti.IsGood())
    {
        if (PropSheet_GetCurrentPageHwnd(Parent) != HWindow)
            PropSheet_SetCurSel(Parent, HWindow, 0);

        ti.EnsureControlIsFocused(ti.FailCtrlID);
        return FALSE;
    }
    else
        return TRUE;
}

BOOL CPropSheetPage::TransferData(CTransferType type)
{
    CTransferInfo ti(HWindow, type);
    Transfer(ti);
    if (!ti.IsGood())
    {
        if (ti.Type == ttDataFromWindow &&
            PropSheet_GetCurrentPageHwnd(Parent) != HWindow)
            PropSheet_SetCurSel(Parent, HWindow, 0);

        ti.EnsureControlIsFocused(ti.FailCtrlID);
        return FALSE;
    }
    else
        return TRUE;
}

HPROPSHEETPAGE
CPropSheetPage::CreatePropSheetPage(LPCDLGTEMPLATEW page)
{
    PROPSHEETPAGE psp;
    psp.dwSize = sizeof(PROPSHEETPAGE);
    psp.dwFlags = Flags;
    psp.hInstance = Modul;
    if (page != NULL)
    {
        // ui font: the caller made it by CSalUiTemplate (CPropertyDialog::Execute)
        psp.dwFlags |= PSP_DLGINDIRECT;
        psp.pResource = page;
    }
    else
        psp.pszTemplate = MAKEINTRESOURCE(ResID);
    psp.hIcon = Icon;
    psp.pszTitle = Title;
    psp.pfnDlgProc = CPropSheetPage::CPropSheetPageProc;
    psp.lParam = (LPARAM)this;
    psp.pfnCallback = NULL;
    psp.pcRefParent = NULL;
#pragma warning(suppress : 4995) // code-page call: no shipped plug-in gives a title here
    return CreatePropertySheetPage(&psp);
}

INT_PTR
CPropSheetPage::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        ParentDialog->HWindow = Parent;
        TransferData(ttDataToWindow);
        return TRUE; // chci focus od DefDlgProc
    }

    case WM_HELP:
    {
        if (WinLibLTHelpCallback != NULL && HelpID != -1 &&
            (GetKeyState(VK_CONTROL) & 0x8000) == 0 && (GetKeyState(VK_SHIFT) & 0x8000) == 0)
        {
            WinLibLTHelpCallback(HWindow, HelpID);
            return TRUE;
        }
        break; // F1 nechame propadnout do parenta
    }

    case WM_NOTIFY:
    {
        if (((NMHDR*)lParam)->code == PSN_KILLACTIVE) // deaktivace stranky
        {
            if (ValidateData())
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);
            else // nepovolime deaktivaci stranky
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
            return TRUE;
        }

        if (((NMHDR*)lParam)->code == PSN_HELP)
        { // stisknuto tlacitko Help
            if (WinLibLTHelpCallback != NULL && HelpID != -1)
                WinLibLTHelpCallback(HWindow, HelpID);
            return TRUE;
        }

        if (((NMHDR*)lParam)->code == PSN_SETACTIVE) // aktivace stranky
        {
            if (ParentDialog != NULL && ParentDialog->LastPage != NULL)
            { // zapamatovani posledni stranky
                *ParentDialog->LastPage = ParentDialog->GetCurSel();
            }
            break;
        }

        if (((NMHDR*)lParam)->code == PSN_APPLY)
        { // stisknuto tlacitko ApplyNow nebo OK
            if (TransferData(ttDataFromWindow))
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, PSNRET_NOERROR);
            else
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, PSNRET_INVALID_NOCHANGEPAGE);
            return TRUE;
        }

        if (((NMHDR*)lParam)->code == PSN_WIZFINISH)
        { // stisknuto tlacitko Finish
            // neprislo PSN_KILLACTIVE - provedu validaci
            if (!ValidateData())
            {
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                return TRUE;
            }

            // obehnu vsechny stranky pro transfer
            for (int i = 0; i < ParentDialog->Count; i++)
            {
                if (ParentDialog->At(i)->HWindow != NULL)
                {
                    if (!ParentDialog->At(i)->TransferData(ttDataFromWindow))
                    {
                        SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                        return TRUE;
                    }
                }
            }
            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

INT_PTR CALLBACK
CPropSheetPage::CPropSheetPageProc(HWND hwndDlg, UINT uMsg, WPARAM wParam,
                                   LPARAM lParam)
{
    CPropSheetPage* dlg;
    switch (uMsg)
    {
    case WM_INITDIALOG: // prvni zprava - pripojeni objektu k dialogu
    {
        dlg = (CPropSheetPage*)((PROPSHEETPAGE*)lParam)->lParam;
        if (dlg == NULL)
        {
            TRACE_E("Error during creating of dialog.");
            return TRUE;
        }
        else
        {
            dlg->HWindow = hwndDlg;
            dlg->Parent = ::GetParent(hwndDlg);
            //--- zarazeni okna podle hwndDlg do seznamu oken
            if (!WindowsManager.AddWindow(hwndDlg, dlg)) // chyba
            {
                TRACE_E("Error during creating of dialog.");
                return TRUE;
            }
            SalDialogTitleFromTemplate(hwndDlg, dlg->Modul, dlg->ResID); // feature 546
            dlg->NotifDlgJustCreated();      // zavedeno jako misto pro upravu layoutu dialogu
            if (WinLibThemeProvider != NULL) // feature 036: dark title bar + control theming
            {
                WinLibThemeProvider->ThemeApplyToDialog(hwndDlg);
                // feature 049 (interface version 106): darken the comctl-owned
                // sheet FRAME around the pages (tab strip, buttons row,
                // background); idempotent, safe to call from every page
                WinLibThemeProvider->ThemeSubclassPropSheetFrame(::GetParent(hwndDlg));
            }
        }
        break;
    }

    case WM_DESTROY: // posledni zprava - odpojeni objektu od dialogu
    {
        dlg = (CPropSheetPage*)WindowsManager.GetWindowPtr(hwndDlg);
        INT_PTR ret = FALSE; // pro pripad, ze ji nezpracuje
        if (dlg != NULL && dlg->Is(otDialog))
        {
            // Petr: posunul jsem dolu pod wnd->WindowProc(), aby behem WM_DESTROY
            //       jeste dochazely zpravy (potreboval Lukas)
            // WindowsManager.DetachWindow(hwndDlg);

            ret = dlg->DialogProc(uMsg, wParam, lParam);

            WindowsManager.DetachWindow(hwndDlg);
            if (dlg->IsAllocated())
                delete dlg;
            else
                dlg->HWindow = NULL; // informace o odpojeni
        }
        return ret;
    }

    default:
    {
        dlg = (CPropSheetPage*)WindowsManager.GetWindowPtr(hwndDlg);
#if defined(_DEBUG) || defined(__DEBUG_WINLIB)
        if (dlg != NULL && !dlg->Is(otPropSheetPage))
        {
            TRACE_C("This should never happen.");
            dlg = NULL;
        }
#endif
    }
    }
    //--- zavolani metody DialogProc(...) prislusneho objektu dialogu
    if (dlg != NULL)
    {
        INT_PTR ret = dlg->DialogProc(uMsg, wParam, lParam);
        // feature 552: the theme was switched while the sheet is open; the frame around the pages is
        // comctl's and is themed from here, as in WM_INITDIALOG
        if (uMsg == ThemeSwitchedMsg && WinLibThemeProvider != NULL)
        {
            WinLibThemeProvider->ThemeApplyToDialog(hwndDlg);
            WinLibThemeProvider->ThemeSubclassPropSheetFrame(::GetParent(hwndDlg));
        }
        // feature 036: dark WM_CTLCOLOR* fallback when the page object left
        // the message unhandled (object handlers keep precedence, as in the core)
        if (ret == FALSE && WinLibThemeProvider != NULL &&
            WinLibThemeProvider->ThemeHandleCtlColor(uMsg, wParam, lParam, &ret))
            return ret;
        return ret;
    }
    else
        return FALSE; // chyba nebo message neprisla mezi WM_INITDIALOG a WM_DESTROY
}

//
// ****************************************************************************
// CPropertyDialog
//

// feature 570: the text of the sheet being made and the callback of its owner
static thread_local int SheetFontPoints = 0;
static thread_local PFNPROPSHEETCALLBACK SheetCallback = NULL;

static int CALLBACK SheetFontCallback(HWND hWindow, UINT uMsg, LPARAM lParam)
{
    // the frame is a dialog of comctl32 in the old font; its template is in memory here, to be changed by the program
    if (uMsg == PSCB_PRECREATE && SheetFontPoints != 0)
        SalUiTemplateSetFont((void*)lParam, 0x10000, SheetFontPoints);
    return SheetCallback != NULL ? SheetCallback(hWindow, uMsg, lParam) : 0;
}

INT_PTR
CPropertyDialog::Execute()
{
    if (Count > 0)
    {
        CSalShownText caption(Caption); // feature 546: UTF-8
        PROPSHEETHEADERW psh;
        psh.dwSize = sizeof(psh);
        psh.dwFlags = Flags;
        psh.hwndParent = Parent;
        psh.hInstance = Modul;
        psh.hIcon = Icon;
        psh.pszCaption = caption.Text;
        psh.nPages = Count;
        if (StartPage < 0 || StartPage >= Count)
            StartPage = 0;
        psh.nStartPage = StartPage;
        HPROPSHEETPAGE* pages = new HPROPSHEETPAGE[Count];
        if (pages == NULL)
        {
            TRACE_E("Low memory!");
            return -1;
        }
        psh.phpage = pages;

        // feature 570: one size of the text for all pages and the frame around them (16 x 52 units), so that the largest
        // page fits the screen; pages in another font (a plug-in built with this library) stay as they are
        int cx = 0, cy = 0, ourPages = 0;
        for (int i = 0; i < Count; i++)
        {
            CSalUiTemplateInfo info;
            size_t size;
            BOOL ours;
            SalUiFindTemplate(At(i)->Modul, MAKEINTRESOURCEW(At(i)->ResID), &info, &size, &ours);
            if (ours)
            {
                ourPages++;
                if (info.Cx > cx)
                    cx = info.Cx;
                if (info.Cy > cy)
                    cy = info.Cy;
            }
        }
        int points = ourPages == Count ? SalUiFitPoints(Parent, cx + 16, cy + 52, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME, 0) : 0;
        CSalUiTemplate* templates = points != 0 ? new CSalUiTemplate[Count] : NULL; // must live as long as the sheet

        for (int i = 0; i < Count; i++)
        {
            if (templates != NULL)
                templates[i].Load(At(i)->Modul, MAKEINTRESOURCEW(At(i)->ResID), Parent, points);
            psh.phpage[i] = At(i)->CreatePropSheetPage(templates != NULL ? templates[i].Get() : NULL);
            At(i)->ParentDialog = this;
        }

        PFNPROPSHEETCALLBACK outerCallback = SheetCallback; // a sheet opened from a page of another one
        int outerPoints = SheetFontPoints;
        SheetCallback = (Flags & PSH_USECALLBACK) != 0 ? Callback : NULL;
        SheetFontPoints = templates != NULL ? points : 0;
        psh.dwFlags |= PSH_USECALLBACK;
        psh.pfnCallback = SheetFontCallback;
        INT_PTR ret = PropertySheetW(&psh);
        SheetCallback = outerCallback;
        SheetFontPoints = outerPoints;
        delete[] templates;
        delete[] pages;
        return ret;
    }
    else
    {
        TRACE_E("Incorrect call to CPropertyDialog::Execute.");
        return -1;
    }
}

int CPropertyDialog::GetCurSel()
{
    HWND tabCtrl = PropSheet_GetTabControl(HWindow);
    return TabCtrl_GetCurSel(tabCtrl);
}

#endif // ENABLE_PROPERTYDIALOG

//
// ****************************************************************************
// CWindowsManager
//

BOOL CWindowsManager::AddWindow(HWND hWnd, CWindowsObject* wnd)
{
    if (AtomObject == 0)
    {
        TRACE_E("Uninitialized AtomObject - you should call InitializeWinLib() before first use of WinLib.");
        return FALSE;
    }
    if (!SetProp(hWnd, (LPCTSTR)AtomObject, (HANDLE)wnd))
    {
        DWORD err = GetLastError();
        TRACE_E("SetProp has failed (err=" << err << ")");
        return FALSE;
    }
    WindowsCount++;
    return TRUE;
}

void CWindowsManager::DetachWindow(HWND hWnd)
{
    if (RemoveProp(hWnd, (LPCTSTR)AtomObject))
    {
        WindowsCount--;
    }
    else
    {
        TRACE_E("RemoveProp has failed. hwnd = " << hWnd);
    }
}

CWindowsObject*
CWindowsManager::GetWindowPtr(HWND hWnd)
{
    return (CWindowsObject*)GetProp(hWnd, (LPCTSTR)AtomObject);
}

//
// ****************************************************************************
// CWindowQueue
//

CWindowQueue::~CWindowQueue()
{
    if (!Empty())
        TRACE_E("Some window is still opened in " << QueueName << " queue!"); // nemelo by nastat...
    // tady uz multi-threadovost nehrozi (konci plugin, thready jsou/byly ukonceny)
    // dealokujeme aspon nejakou pamet
    CWindowQueueItem* last;
    CWindowQueueItem* item = Head;
    while (item != NULL)
    {
        last = item;
        item = item->Next;
        delete last;
    }
}

BOOL CWindowQueue::Add(CWindowQueueItem* item)
{
    CS.Enter();
    if (item != NULL)
    {
        item->Next = Head;
        Head = item;
        CS.Leave();
        return TRUE;
    }
    CS.Leave();
    return FALSE;
}

void CWindowQueue::Remove(HWND hWindow)
{
    CS.Enter();
    CWindowQueueItem* last = NULL;
    CWindowQueueItem* item = Head;
    while (item != NULL)
    {
        if (item->HWindow == hWindow) // nalezeno, odstranime
        {
            if (last != NULL)
                last->Next = item->Next;
            else
                Head = item->Next;
            delete item;
            CS.Leave();
            return;
        }
        last = item;
        item = item->Next;
    }
    CS.Leave();
}

BOOL CWindowQueue::Empty()
{
    BOOL e;
    CS.Enter();
    e = Head == NULL;
    CS.Leave();
    return e;
}

void CWindowQueue::BroadcastMessage(DWORD uMsg, WPARAM wParam, LPARAM lParam)
{
    CS.Enter();
    CWindowQueueItem* item = Head;
    while (item != NULL)
    {
        PostMessage(item->HWindow, uMsg, wParam, lParam);
        item = item->Next;
    }
    CS.Leave();
}

BOOL CWindowQueue::CloseAllWindows(BOOL force, int waitTime, int forceWaitTime)
{
    // posleme zadost o zavreni vsech oken
    BroadcastMessage(WM_CLOSE, 0, 0);

    // pockame az/jestli se zavrou
    DWORD ti = GetTickCount();
    DWORD w = force ? forceWaitTime : waitTime;
    while ((w == INFINITE || w > 0) && !Empty())
    {
        DWORD t = GetTickCount() - ti;
        if (w == INFINITE || t < w) // mame jeste cekat
        {
            if (w == INFINITE || 50 < w - t)
                Sleep(50);
            else
            {
                Sleep(w - t);
                break;
            }
        }
        else
            break;
    }
    return force || Empty();
}

//
// ****************************************************************************
// CTransferInfo
//

BOOL CTransferInfo::GetControl(HWND& ctrlHWnd, int ctrlID, BOOL ignoreIsGood)
{
    if (!ignoreIsGood && !IsGood())
        return FALSE; // dalsi nema cenu zpracovavat
    ctrlHWnd = GetDlgItem(HDialog, ctrlID);
    if (ctrlHWnd == NULL)
    {
        TRACE_E("Control with ctrlID = " << ctrlID << " is not in dialog.");
        FailCtrlID = ctrlID;
        return FALSE;
    }
    else
        return TRUE;
}

void CTransferInfo::EnsureControlIsFocused(int ctrlID)
{
    HWND ctrl = GetDlgItem(HDialog, ctrlID);
    if (ctrl != NULL)
    {
        HWND wnd = GetFocus();
        while (wnd != NULL && wnd != ctrl)
            wnd = ::GetParent(wnd);
        if (wnd == NULL) // fokusime jen pokud neni ctrl predek GetFocusu
        {                // jako napr. edit-line v combo-boxu
            SendMessage(HDialog, WM_NEXTDLGCTL, (WPARAM)ctrl, TRUE);
        }
    }
    else
        TRACE_E("Control with ctrlID = " << ctrlID << " is not in dialog.");
}

void CTransferInfo::EditLine(int ctrlID, char* buffer, DWORD bufferSize, BOOL select)
{
    HWND HWindow;
    if (GetControl(HWindow, ctrlID, Type == ttDataFromWindow && TooLongRefused)) // feature 104: see TooLongRefused
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            // feature 005: plugin narrow buffers carry UTF-8 (interface 104);
            // standard controls are Unicode windows, so cross as UTF-16.
            // Invalid UTF-8 is read in the code page (SalSendTextU8).
            // feature 104: WTF-8 (SplU8ToWAlloc), so a name with an unpaired
            // surrogate is shown as itself instead of as code-page mojibake
            WCHAR* w = SplU8ToWAlloc(buffer);
            // feature 104: the buffer's size is recorded (refused before the transfer when the text
            // does not fit) only for UTF-8 text; text that is not UTF-8 (a legacy code-page value,
            // a path cut inside a character) may show longer as UTF-8 than it was - no limit, so an
            // unchanged value never blocks the dialog (review S1); EditLine still refuses it when
            // it is read back and does not fit
            WinLibSetTextLimit(HWindow, w != NULL ? bufferSize : 0);
            free(w);
            SendMessageW(HWindow, EM_LIMITTEXT, bufferSize - 1, 0);
            SalSendTextU8(HWindow, WM_SETTEXT, 0, buffer);
            if (select)
                SendMessage(HWindow, EM_SETSEL, 0, -1);
            break;
        }

        case ttDataFromWindow:
        {
            // read wide and store UTF-8 (WTF-8). feature 104: when the UTF-8 form
            // does not fit the caller's buffer, the field is REFUSED - the system's
            // "too long" message, the field focused (ErrorOn), the buffer empty.
            // The former code-page re-read (WM_GETTEXT A) converted with BEST FIT -
            // "voila<U+00E0>" came back as "voila", a different existing name - and
            // handed code-page bytes to a UTF-8 buffer. (The core cuts at a whole
            // character, 093 contract D4; plug-in buffers are mostly MAX_PATH bytes
            // for names and paths, where a cut names another file or folder.)
            // ASCII text always fits (EM_LIMITTEXT is bufferSize - 1 units), so
            // nothing changes for it. Without memory the field is refused (feature 465).
            int wchars = GetWindowTextLengthW(HWindow) + 1;
            WCHAR* w = (WCHAR*)malloc(wchars * sizeof(WCHAR));
            if (w != NULL && bufferSize > 0)
            {
                w[0] = 0;
                GetWindowTextW(HWindow, w, wchars);
                if (SplWToU8(w, buffer, (int)bufferSize) == 0) // does not fit (SplWToU8 left it empty)
                {
                    buffer[0] = 0;
                    if (IsGood())
                        ErrorOn(ctrlID); // the first failure keeps the focus
                    TooLongRefused = TRUE;
                    SecureZeroMemory(w, wchars * sizeof(WCHAR)); // feature 116: the field may hold a password
                    free(w);
                    if (Quiet)
                        break;
                    WCHAR text[512];
                    if (FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                                       ERROR_FILENAME_EXCED_RANGE, 0, text, 512, NULL) == 0)
                        lstrcpynW(text, L"The filename or extension is too long.", 512);
                    WCHAR caption[256];
                    caption[0] = 0;
                    GetWindowTextW(HDialog, caption, 256);
                    MessageBoxW(HDialog, text, caption, MB_OK | MB_ICONEXCLAMATION);
                    break;
                }
                SecureZeroMemory(w, wchars * sizeof(WCHAR)); // feature 116: the field may hold a password
                free(w);
                break;
            }
            free(w);
            // feature 465: no memory for the wide copy (or no buffer) - refused, never a code-page read
            // into the buffer (under the UTF-8 code page that read leaves it unterminated)
            if (bufferSize > 0)
                buffer[0] = 0;
            if (IsGood())
                ErrorOn(ctrlID);
            break;
        }
        }
    }
}

void CTransferInfo::EditLine(int ctrlID, double& value, char* format, BOOL select)
{
    HWND HWindow;
    char buff[128]; // feature 465: the whole text of the 30-unit field in any code page (3 bytes a unit)
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessage(HWindow, EM_LIMITTEXT, 30, 0);
            _snprintf_s(buff, _TRUNCATE, format, value);
            SendMessage(HWindow, WM_SETTEXT, 0, (LPARAM)buff); // code-page text: the digits of a number
            if (select)
                SendMessage(HWindow, EM_SETSEL, 0, -1);
            break;
        }

        case ttDataFromWindow:
        {
            // feature 465: read whole and terminated (the A read left the buffer unterminated under the
            // UTF-8 code page); a text that does not fit is no number - the check below reports it
            BOOL whole;
            SalGetWindowTextCp(HWindow, buff, (int)sizeof(buff), &whole); // code-page text: the digits of a number
            if (!whole)
                lstrcpyA(buff, "?");
            char* s = buff;
            BOOL decPoints = FALSE;
            BOOL expPart = FALSE;
            if (*s == '-' || *s == '+')
                s++;        // preskok znamenka
            while (*s != 0) // prevod carky na tecku
            {
                if (!expPart && !decPoints && (*s == ',' || *s == '.'))
                {
                    decPoints = TRUE;
                    *s = '.';
                }
                else
                {
                    if (!expPart && (*s == 'e' || *s == 'E'))
                    {
                        expPart = TRUE;
                        if (*(s + 1) == '+' || *(s + 1) == '-')
                            s++; // preskok +- za E
                    }
                    else
                    {
                        if (*s < '0' || *s > '9')
                        {
                            WinLibLTThemeMessageBox(HWindow, WinLibStrings[WLS_INVALID_NUMBER], WinLibStrings[WLS_ERROR],
                                                    MB_OK | MB_ICONEXCLAMATION);
                            ErrorOn(ctrlID);
                            break;
                        }
                    }
                }
                s++;
            }
            if (*s == 0)
                value = atof(buff); // jen pokud je cislo
            else
                value = 0; // pri chybe dame nulu
            break;
        }
        }
    }
}

void CTransferInfo::EditLine(int ctrlID, int& value, BOOL select)
{
    HWND HWindow;
    char buff[64]; // feature 465: the whole text of the 15-unit field in any code page (3 bytes a unit)
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessage(HWindow, EM_LIMITTEXT, 15, 0);
            SendMessage(HWindow, WM_SETTEXT, 0, (LPARAM)itoa(value, buff, 10)); // code-page text: the digits of a number
            if (select)
                SendMessage(HWindow, EM_SETSEL, 0, -1);
            break;
        }

        case ttDataFromWindow:
        {
            // feature 465: read whole and terminated; a text that does not fit is no number
            BOOL whole;
            SalGetWindowTextCp(HWindow, buff, (int)sizeof(buff), &whole); // code-page text: the digits of a number
            if (!whole)
                lstrcpyA(buff, "?");

            char* s = buff;
            if (*s == '-' || *s == '+')
                s++;        // preskok znamenka
            while (*s != 0) // kontrola cisla
            {
                if (*s < '0' || *s > '9')
                {
                    WinLibLTThemeMessageBox(HWindow, WinLibStrings[WLS_INVALID_NUMBER], WinLibStrings[WLS_ERROR],
                                            MB_OK | MB_ICONEXCLAMATION);
                    ErrorOn(ctrlID);
                    break;
                }
                s++;
            }

            char* endptr;
            value = strtoul(buff, &endptr, 10); // nahrada za atoi / _ttoi, ktere misto 4000000000 vraci 2147483647 (protoze je to SIGNED INT)
            break;
        }
        }
    }
}

void CTransferInfo::RadioButton(int ctrlID, int ctrlValue, int& value)
{
    HWND HWindow;
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessage(HWindow, BM_SETCHECK, ctrlValue == value, 0);
            break;
        }

        case ttDataFromWindow:
        {
            if (SendMessage(HWindow, BM_GETCHECK, 0, 0) == 1)
                value = ctrlValue;
            break;
        }
        }
    }
}

void CTransferInfo::CheckBox(int ctrlID, int& value)
{
    HWND HWindow;
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessage(HWindow, BM_SETCHECK, value, 0);
            break;
        }

        case ttDataFromWindow:
        {
            value = (int)SendMessage(HWindow, BM_GETCHECK, 0, 0);
            break;
        }
        }
    }
}

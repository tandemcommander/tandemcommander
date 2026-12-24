// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <windows.h>
#include <crtdbg.h>
#include <ostream>
#include <stdio.h>
#include <limits.h>
#include <commctrl.h> // potrebuju LPCOLORMAP
#include <tchar.h>

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#pragma warning(3 : 4706) // warning C4706: assignment within conditional expression

#include "trace.h"
#include "messages.h"
#include "handles.h"

#include "array.h"

#include "winlib.h"
#include "salwintext.h" // feature 465: number fields read whole and terminated
#if defined(INSIDE_SALAMANDER) && !defined(_UNICODE)
#include "saltextu8.h" // feature 546
#endif

// opatreni proti runtime check failure v debug verzi: puvodni verze makra pretypovava rgb na WORD,
// takze hlasi ztratu dat (RED slozky)
#undef GetGValue
#define GetGValue(rgb) ((BYTE)(((rgb) >> 8) & 0xFF))

const TCHAR* CWINDOW_CLASSNAME = _T("WinLib Universal Window");
const TCHAR* CWINDOW_CLASSNAME2 = _T("WinLib Universal Window2"); // nema CS_VREDRAW | CS_HREDRAW

#ifndef _UNICODE
const WCHAR* CWINDOW_CLASSNAMEW = L"WinLib Universal Window Unicode";
const WCHAR* CWINDOW_CLASSNAME2W = L"WinLib Universal Window Unicode2"; // nema CS_VREDRAW | CS_HREDRAW
#endif                                                                  // _UNICODE

CWinLibHelp* WinLibHelp = NULL;
CWindowsManager WindowsManager;
HINSTANCE HInstance = NULL;
BOOL WinLibReleased = FALSE; // TRUE = uz se volalo ReleaseWinLib()

// feature 468: 256 - a translated text in the UTF-8 code page takes more bytes than letters
TCHAR WinLibStrings[WLS_COUNT][256] = {
    _T("Invalid number!"),
    _T("Error"),
    _T("The text is too long. Please shorten it.")};

// see winlib.h: optional themed message-box hook (feature 049)
int (*WinLibMessageBoxHook)(HWND hParent, LPCTSTR lpText, LPCTSTR lpCaption, UINT uType) = NULL;

static int WinLibShowMessageBox(HWND hParent, LPCTSTR lpText, LPCTSTR lpCaption, UINT uType)
{
    return WinLibMessageBoxHook != NULL ? WinLibMessageBoxHook(hParent, lpText, lpCaption, uType)
#if defined(INSIDE_SALAMANDER) && !defined(_UNICODE)
                                        : SalWinMessageBoxU8(hParent, lpText, lpCaption, uType);
#else
                                        : MessageBox(hParent, lpText, lpCaption, uType);
#endif
}

//
// ****************************************************************************

void SetWinLibStrings(const TCHAR* invalidNumber, const TCHAR* error, const TCHAR* textTooLong)
{
    lstrcpyn(WinLibStrings[WLS_INVALID_NUMBER], invalidNumber, _countof(WinLibStrings[WLS_INVALID_NUMBER]));
    lstrcpyn(WinLibStrings[WLS_ERROR], error, _countof(WinLibStrings[WLS_ERROR]));
    if (textTooLong != NULL) // feature 468; NULL keeps the English default
        lstrcpyn(WinLibStrings[WLS_TEXT_TOO_LONG], textTooLong, _countof(WinLibStrings[WLS_TEXT_TOO_LONG]));
}

BOOL InitializeWinLib()
{
    InitCommonControls();

    if (!CWindow::RegisterUniversalClass())
    {
        TRACE_CT(_T("Unable to register universal window class."));
        return FALSE;
    }
    WinLibReleased = FALSE;
    return TRUE;
}

void ReleaseWinLib()
{
    // musime odpojit otevrena okna od WinLibu, protoze WinLib konci ...
    int c = WindowsManager.GetCount();
    if (c > 0)
        TRACE_ET(_T("ReleaseWinLib(): WindowsManager still contains opened windows: ") << c);
    WinLibReleased = TRUE;
}

BOOL SetupWinLibHelp(CWinLibHelp* winLibHelp)
{
    WinLibHelp = winLibHelp;
    return TRUE;
}

// ****************************************************************************
// WinLibIsWindowsVersionOrGreater (kopie SalIsWindowsVersionOrGreater)
//
// Based on SDK 8.1 VersionHelpers.h
// Indicates if the current OS version matches, or is greater than, the provided
// version information. This function is useful in confirming a version of Windows
// Server that doesn't share a version number with a client release.
// http://msdn.microsoft.com/en-us/library/windows/desktop/dn424964%28v=vs.85%29.aspx
//

BOOL WinLibIsWindowsVersionOrGreater(WORD wMajorVersion, WORD wMinorVersion, WORD wServicePackMajor)
{
    OSVERSIONINFOEXW osvi;
    DWORDLONG const dwlConditionMask = VerSetConditionMask(VerSetConditionMask(VerSetConditionMask(0,
                                                                                                   VER_MAJORVERSION, VER_GREATER_EQUAL),
                                                                               VER_MINORVERSION, VER_GREATER_EQUAL),
                                                           VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL);

    SecureZeroMemory(&osvi, sizeof(osvi)); // nahrada za memset (nevyzaduje RTLko)
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    osvi.dwMajorVersion = wMajorVersion;
    osvi.dwMinorVersion = wMinorVersion;
    osvi.wServicePackMajor = wServicePackMajor;
    return VerifyVersionInfoW(&osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, dwlConditionMask) != FALSE;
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
#if defined(INSIDE_SALAMANDER) && !defined(_UNICODE)
    HWND hWnd = SalCreateWindowExU8(dwExStyle, // feature 546: the title may be UTF-8 or code-page text
#else
    HWND hWnd = CreateWindowEx(dwExStyle,
#endif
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

#ifndef _UNICODE

HWND CWindow::CreateExW(DWORD dwExStyle,        // extended window style
                        LPCWSTR lpszClassName,  // address of registered class name
                        LPCWSTR lpszWindowName, // address of window name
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
    HWND hWnd = CreateWindowExW(dwExStyle,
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
            AttachToWindow(hWnd);                      // tak ho pridame -> subclassing
    }
    return hWnd;
}

HWND CWindow::CreateW(LPCWSTR lpszClassName,  // address of registered class name
                      LPCWSTR lpszWindowName, // address of window name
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
    return CreateExW(0,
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

#endif // _UNICODE

void CWindow::AttachToWindow(HWND hWnd)
{
#ifdef _UNICODE
    DefWndProc = (WNDPROC)GetWindowLongPtr(hWnd, GWLP_WNDPROC);
#else  // _UNICODE
    if (UnicodeWnd)
        DefWndProc = (WNDPROC)GetWindowLongPtrW(hWnd, GWLP_WNDPROC);
    else
        DefWndProc = (WNDPROC)GetWindowLongPtr(hWnd, GWLP_WNDPROC);
#endif // _UNICODE
    if (DefWndProc == NULL)
    {
        TRACE_ET(_T("Invalid handle of window. hWnd = ") << hWnd);
        DefWndProc = GetDefWindowProc();
        return;
    }
    if (!WindowsManager.AddWindow(hWnd, this))
    {
        TRACE_ET(_T("Error in connecting object to window."));
        DefWndProc = GetDefWindowProc();
        return;
    }
    HWindow = hWnd;
#ifdef _UNICODE
    SetWindowLongPtr(HWindow, GWLP_WNDPROC, (LONG_PTR)CWindowProc);
#else  // _UNICODE
    if (UnicodeWnd)
        SetWindowLongPtrW(HWindow, GWLP_WNDPROC, (LONG_PTR)CWindowProcW);
    else
        SetWindowLongPtr(HWindow, GWLP_WNDPROC, (LONG_PTR)CWindowProc);
#endif // _UNICODE

    if (DefWndProc == CWindow::CWindowProc
#ifndef _UNICODE
        || DefWndProc == CWindow::CWindowProcW
#endif    // _UNICODE
        ) // to by byla rekurze
    {
        TRACE_CT(_T("This should never happen."));
        DefWndProc = GetDefWindowProc();
    }
}

void CWindow::AttachToWindowKeepKind(HWND hWnd)
{
#ifndef _UNICODE
    UnicodeWnd = IsWindowUnicode(hWnd);
#endif // _UNICODE
    AttachToWindow(hWnd);
}

void CWindow::AttachToControl(HWND dlg, int ctrlID)
{
    if (dlg == NULL)
    {
        TRACE_ET(_T("Incorrect call to CWindow::AttachToControl."));
        return;
    }
    HWND hwnd = GetDlgItem(dlg, ctrlID);
    if (hwnd == NULL)
        TRACE_ET(_T("Control with ctrlID = ") << ctrlID << _T(" is not in dialog."));
    else
        AttachToWindowKeepKind(hwnd);
}

#ifndef _UNICODE
void CWindow::AttachToControlAs(HWND dlg, int ctrlID, BOOL unicodeWnd)
{
    HWND hwnd = dlg != NULL ? GetDlgItem(dlg, ctrlID) : NULL;
    if (hwnd == NULL)
        TRACE_ET(_T("Control with ctrlID = ") << ctrlID << _T(" is not in dialog."));
    else
    {
        UnicodeWnd = unicodeWnd;
        AttachToWindow(hwnd);
    }
}
#endif // _UNICODE

void CWindow::DetachWindow()
{
    if (HWindow != NULL)
    {
        WindowsManager.DetachWindow(HWindow);
#ifdef _UNICODE
        SetWindowLongPtr(HWindow, GWLP_WNDPROC, (LONG_PTR)DefWndProc);
#else  // _UNICODE
        if (UnicodeWnd)
            SetWindowLongPtrW(HWindow, GWLP_WNDPROC, (LONG_PTR)DefWndProc);
        else
            SetWindowLongPtr(HWindow, GWLP_WNDPROC, (LONG_PTR)DefWndProc);
#endif // _UNICODE
        HWindow = NULL;
    }
}

LRESULT
CWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
#if defined(INSIDE_SALAMANDER) && !defined(_UNICODE)
    if (uMsg >= 0xC000 && uMsg == SalSetTextWMessage() && !UnicodeWnd) // feature 546: a text for a code-page subclass
        return SalOnSetTextW(DefWndProc, HWindow, wParam, lParam);
#endif
    switch (uMsg)
    {
    case WM_HELP:
    {
        if (WinLibHelp != NULL && HelpID != -1)
        {
            WinLibHelp->OnHelp(HWindow, HelpID, (HELPINFO*)lParam,
                               (GetKeyState(VK_CONTROL) & 0x8000) != 0,
                               (GetKeyState(VK_SHIFT) & 0x8000) != 0);
            return TRUE;
        }
        if (GetWindowLongPtr(HWindow, GWL_STYLE) & WS_CHILD)
            break;   // pokud F1 nezpracujeme a pokud je to child okno, nechame F1 propadnout do parenta
        return TRUE; // pokud to neni child, ukoncime zpracovani F1
    }
    }
#ifndef _UNICODE
    if (UnicodeWnd)
        return CallWindowProcW((WNDPROC)DefWndProc, HWindow, uMsg, wParam, lParam);
#endif // _UNICODE
    return CallWindowProc((WNDPROC)DefWndProc, HWindow, uMsg, wParam, lParam);
}

#ifndef _UNICODE
LRESULT CALLBACK
CWindow::CWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    return CWindowProcInt(hwnd, uMsg, wParam, lParam, FALSE /*unicode*/);
}

LRESULT CALLBACK
CWindow::CWindowProcW(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    return CWindowProcInt(hwnd, uMsg, wParam, lParam, TRUE /*unicode*/);
}
#endif // _UNICODE

LRESULT CALLBACK
#ifdef _UNICODE
CWindow::CWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
#else  // _UNICODE
CWindow::CWindowProcInt(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL unicode)
#endif // _UNICODE
{
    CWindow* wnd;
    switch (uMsg)
    {
    case WM_CREATE: // prvni zprava - pripojeni objektu k oknu
    {
        // osetrim MDI_CHILD_WINDOW
        if (((CREATESTRUCT*)lParam)->dwExStyle & WS_EX_MDICHILD)                                 // CREATESTRUCTA a CREATESTRUCTW se pro dwExStyle ani lpCreateParams nelisi
            wnd = (CWindow*)((MDICREATESTRUCT*)((CREATESTRUCT*)lParam)->lpCreateParams)->lParam; // MDICREATESTRUCTA a MDICREATESTRUCTW se pro lParam nelisi
        else
            wnd = (CWindow*)((CREATESTRUCT*)lParam)->lpCreateParams;
        if (wnd == NULL)
        {
            TRACE_ET(_T("Unable to create window."));
            return FALSE;
        }
        else
        {
            wnd->HWindow = hwnd;
#ifndef _UNICODE
            if (wnd->UnicodeWnd != unicode)
                TRACE_C("Incompatible windows procedure.");
#endif                                                // _UNICODE
                                                      //--- zarazeni okna podle hwnd do seznamu oken
            if (!WindowsManager.AddWindow(hwnd, wnd)) // chyba
            {
                TRACE_ET(_T("Unable to create window."));
                return FALSE;
            }
        }
        break;
    }

    case WM_DESTROY: // posledni zprava - odpojeni objektu od okna
    {
        wnd = (CWindow*)WindowsManager.GetWindowPtr(hwnd);
#ifndef _UNICODE
        if (wnd != NULL && wnd->UnicodeWnd != unicode)
            TRACE_C("Incompatible windows procedure.");
#endif // _UNICODE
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
#ifdef _UNICODE
            WNDPROC currentWndProc = (WNDPROC)GetWindowLongPtr(wnd->HWindow, GWLP_WNDPROC);
            if (currentWndProc == CWindow::CWindowProc)
                SetWindowLongPtr(wnd->HWindow, GWLP_WNDPROC, (LONG_PTR)wnd->DefWndProc);
#else  // _UNICODE
            if (wnd->UnicodeWnd) // je-li nase window procedura unicodova, musime pouzit "W" varianty API funkci
            {
                WNDPROC currentWndProc = (WNDPROC)GetWindowLongPtrW(wnd->HWindow, GWLP_WNDPROC);
                if (currentWndProc == CWindow::CWindowProcW || currentWndProc == CWindow::CWindowProc)
                    SetWindowLongPtrW(wnd->HWindow, GWLP_WNDPROC, (LONG_PTR)wnd->DefWndProc);
            }
            else
            {
                WNDPROC currentWndProc = (WNDPROC)GetWindowLongPtr(wnd->HWindow, GWLP_WNDPROC);
                if (currentWndProc == CWindow::CWindowProc || currentWndProc == CWindow::CWindowProcW)
                    SetWindowLongPtr(wnd->HWindow, GWLP_WNDPROC, (LONG_PTR)wnd->DefWndProc);
            }
#endif // _UNICODE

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
#ifdef __DEBUG_WINLIB
        if (wnd != NULL && !wnd->Is(otWindow))
        {
            TRACE_CT(_T("This should never happen."));
            wnd = NULL;
        }
#endif
#ifndef _UNICODE
        if (wnd != NULL && wnd->UnicodeWnd != unicode)
            TRACE_C("Incompatible windows procedure.");
#endif // _UNICODE
    }
    }
    //--- zavolani metody WindowProc(...) prislusneho objektu okna
    LRESULT lResult;
    if (wnd != NULL)
        lResult = wnd->WindowProc(uMsg, wParam, lParam);
    else // chyba nebo message prisla pred WM_CREATE
    {
#ifndef _UNICODE
        lResult = unicode ? DefWindowProcW(hwnd, uMsg, wParam, lParam) : DefWindowProcA(hwnd, uMsg, wParam, lParam);
#else  // _UNICODE
        lResult = DefWindowProc(hwnd, uMsg, wParam, lParam);
#endif // _UNICODE
    }

    return lResult;
}

BOOL CWindow::RegisterUniversalClass()
{
    WNDCLASS CWindowClass;
    CWindowClass.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    CWindowClass.lpfnWndProc = CWindow::CWindowProc;
    CWindowClass.cbClsExtra = 0;
    CWindowClass.cbWndExtra = 0;
    CWindowClass.hInstance = HInstance;
    CWindowClass.hIcon = HANDLES(LoadIcon(NULL, IDI_APPLICATION));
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

#ifndef _UNICODE
    if (ret)
    {
        WNDCLASSW CWindowClassW;
        CWindowClassW.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
        CWindowClassW.lpfnWndProc = CWindow::CWindowProcW;
        CWindowClassW.cbClsExtra = 0;
        CWindowClassW.cbWndExtra = 0;
        CWindowClassW.hInstance = HInstance;
        CWindowClassW.hIcon = CWindowClass.hIcon;
        CWindowClassW.hCursor = CWindowClass.hCursor;
        CWindowClassW.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        CWindowClassW.lpszMenuName = NULL;
        CWindowClassW.lpszClassName = CWINDOW_CLASSNAMEW;

        BOOL ret = RegisterClassW(&CWindowClassW) != 0;
        if (ret)
        {
            CWindowClassW.style = CS_DBLCLKS;
            CWindowClassW.lpszClassName = CWINDOW_CLASSNAME2W;
            ret = RegisterClassW(&CWindowClassW) != 0;
        }
    }
#endif // _UNICODE

    return ret;
}

BOOL CWindow::RegisterUniversalClass(UINT style, int cbClsExtra, int cbWndExtra,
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
    windowClass.hInstance = HInstance;
    windowClass.hIcon = hIcon;
    windowClass.hCursor = hCursor;
    windowClass.hbrBackground = hbrBackground;
    windowClass.lpszMenuName = lpszMenuName;
    windowClass.lpszClassName = lpszClassName;
    windowClass.hIconSm = hIconSm;

    return RegisterClassEx(&windowClass) != 0;
}

#ifndef _UNICODE
BOOL CWindow::RegisterUniversalClassW(UINT style, int cbClsExtra, int cbWndExtra,
                                      HICON hIcon, HCURSOR hCursor, HBRUSH hbrBackground,
                                      LPCWSTR lpszMenuName, LPCWSTR lpszClassName,
                                      HICON hIconSm)
{
    WNDCLASSEXW windowClass;
    windowClass.cbSize = sizeof(WNDCLASSEXW);
    windowClass.style = style;
    windowClass.lpfnWndProc = CWindow::CWindowProcW;
    windowClass.cbClsExtra = cbClsExtra;
    windowClass.cbWndExtra = cbWndExtra;
    windowClass.hInstance = HInstance;
    windowClass.hIcon = hIcon;
    windowClass.hCursor = hCursor;
    windowClass.hbrBackground = hbrBackground;
    windowClass.lpszMenuName = lpszMenuName;
    windowClass.lpszClassName = lpszClassName;
    windowClass.hIconSm = hIconSm;

    return RegisterClassExW(&windowClass) != 0;
}
#endif // _UNICODE

//
// ****************************************************************************
// CDialog
//

BOOL CDialog::ValidateData()
{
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
        TRACE_ET(_T("CDialog::TransferData(): This error should be detected in Validate() and not in Transfer() because already transferred data cannot be changed to their original values! It means that user cannot leave dialog box without changes using Cancel button now!"));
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
#ifndef _UNICODE
    if (UnicodeWnd)
    {
        return DialogBoxParamW(Modul, MAKEINTRESOURCEW(ResID), Parent,
                               (DLGPROC)CDialog::CDialogProc, (LPARAM)this);
    }
#endif // _UNICODE
    return DialogBoxParam(Modul, MAKEINTRESOURCE(ResID), Parent,
                          (DLGPROC)CDialog::CDialogProc, (LPARAM)this);
}

HWND CDialog::Create()
{
    Modal = FALSE;
#ifndef _UNICODE
    if (UnicodeWnd)
    {
        return CreateDialogParamW(Modul, MAKEINTRESOURCEW(ResID), Parent,
                                  (DLGPROC)CDialog::CDialogProc, (LPARAM)this);
    }
#endif // _UNICODE
    return CreateDialogParam(Modul, MAKEINTRESOURCE(ResID), Parent,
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
        if (WinLibHelp != NULL && HelpID != -1)
        {
            WinLibHelp->OnHelp(HWindow, HelpID, (HELPINFO*)lParam,
                               (GetKeyState(VK_CONTROL) & 0x8000) != 0,
                               (GetKeyState(VK_SHIFT) & 0x8000) != 0);
        }
        return TRUE; // F1 nenechame propadnout do parenta ani pokud nevolame WinLibHelp->OnHelp()
    }

    case WM_CONTEXTMENU:
    {
        if (WinLibHelp != NULL)
            WinLibHelp->OnContextMenu((HWND)wParam, LOWORD(lParam), HIWORD(lParam));
        return TRUE;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDHELP:
        {
            if (WinLibHelp != NULL && HelpID != -1)
            {
                HELPINFO hi;
                memset(&hi, 0, sizeof(hi));
                hi.cbSize = sizeof(hi);
                hi.iContextType = HELPINFO_WINDOW;
                hi.dwContextId = ResID; // ve WM_HELP taky chodi ResID a ne HelpID, tak at je to konzistentni
                GetCursorPos(&hi.MousePos);
                WinLibHelp->OnHelp(HWindow, HelpID, &hi, FALSE, FALSE);
            }
            else
                TRACE_ET(_T("CDialog::DialogProc(): ignoring IDHELP: SetupWinLibHelp() was not called or HelpID is -1!"));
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
            TRACE_ET(_T("Unable to create dialog."));
            return TRUE;
        }
        else
        {
            dlg->HWindow = hwndDlg;
            //--- zarazeni okna podle hwndDlg do seznamu oken
            if (!WindowsManager.AddWindow(hwndDlg, dlg)) // chyba
            {
                TRACE_ET(_T("Unable to create dialog."));
                return TRUE;
            }
            SalDialogTitleFromTemplate(hwndDlg, dlg->Modul, dlg->ResID); // feature 546: Windows took the title through the code page
            dlg->NotifDlgJustCreated(); // zavedeno jako misto pro upravu layoutu dialogu
        }
        break;
    }

    case WM_DESTROY: // posledni zprava - odpojeni objektu od dialogu
    {
        dlg = (CDialog*)WindowsManager.GetWindowPtr(hwndDlg);
        INT_PTR ret = FALSE; // pro pripad, ze ji nezpracuje
        if (dlg != NULL && dlg->Is(otDialog))
        {
            // Petr: posunul jsem dolu pod dlg->DialogProc(), aby behem WM_DESTROY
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
#ifdef __DEBUG_WINLIB
        if (dlg != NULL && !dlg->Is(otDialog))
        {
            TRACE_CT(_T("This should never happen."));
            dlg = NULL;
        }
#endif
    }
    }
    //--- zavolani metody DialogProc(...) prislusneho objektu dialogu
    INT_PTR dlgRes;
    if (dlg != NULL)
        dlgRes = dlg->DialogProc(uMsg, wParam, lParam);
    else
        dlgRes = FALSE; // chyba nebo message neprisla mezi WM_INITDIALOG a WM_DESTROY

    return dlgRes;
}

//
// ****************************************************************************
// CWindowsManager
//

CWindowsManager::CWindowsManager() : TDirectArray<CWindowData>(50, 50)
{
    memset(LastHWnd, 0, WNDMGR_CACHE_SIZE * sizeof(HWND));
    memset(LastWnd, 0, WNDMGR_CACHE_SIZE * sizeof(CWindowsObject*));
#ifdef __DEBUG_WINLIB
    search = 0;
    cache = 0;
    maxWndCount = 0;
#endif
}

BOOL CWindowsManager::AddWindow(HWND hWnd, CWindowsObject* wnd)
{
    if (WinLibReleased)
        return FALSE;

    CS.Enter();

    int i;
    if (GetIndex(hWnd, i))
    {
        CS.Leave();

        TRACE_ET(_T("Attempt to add window which is already contained in WindowsManager. hwnd = ") << hWnd);
        return FALSE;
    }
    else
    {
        CWindowData WindowData;
        WindowData.HWnd = hWnd;
        WindowData.Wnd = wnd;
        Insert(i, WindowData);
        if (!IsGood())
        {
            ResetState();
            TRACE_ET(_T("Unable to add window to WindowsManager. hwnd = ") << hWnd);
            CS.Leave();
            return FALSE;
        }
        else
        {
            LastHWnd[GetCacheIndex(hWnd)] = hWnd;
            LastWnd[GetCacheIndex(hWnd)] = wnd;
#ifdef __DEBUG_WINLIB
            if (maxWndCount < Count)
                maxWndCount = Count;
#endif
            CS.Leave();
            return TRUE;
        }
    }
}

void CWindowsManager::DetachWindow(HWND hWnd)
{
    if (WinLibReleased)
        return;

    CS.Enter();
    if (LastHWnd[GetCacheIndex(hWnd)] == hWnd) // musime vycistit cache
    {
        LastHWnd[GetCacheIndex(hWnd)] = NULL;
        LastWnd[GetCacheIndex(hWnd)] = NULL;
    }

    int i;
    if (GetIndex(hWnd, i))
    {
        Delete(i);
        if (!IsGood())
        {
            ResetState();
            TRACE_ET(_T("Unable to detach window from WindowsManager. hwnd = ") << hWnd);
            At(i).Wnd = NULL; // alespon takhle ...
        }
    }
    else
        TRACE_ET(_T("Attempt to detach window which is not present in WindowsManager. hwnd = ") << hWnd);
    CS.Leave();
}

CWindowsObject*
CWindowsManager::GetWindowPtr(HWND hWnd)
{
    if (WinLibReleased)
        return NULL;

    CS.Enter();
    if (LastHWnd[GetCacheIndex(hWnd)] == hWnd)
    {
#ifdef __DEBUG_WINLIB
        cache++;
#endif
        CWindowsObject* ret = LastWnd[GetCacheIndex(hWnd)];
        CS.Leave();
        return ret;
    }
#ifdef __DEBUG_WINLIB
    search++;
#endif
    int i;
    if (GetIndex(hWnd, i)) // nalezeno
    {
        LastHWnd[GetCacheIndex(hWnd)] = hWnd;
        LastWnd[GetCacheIndex(hWnd)] = At(i).Wnd;
        CWindowsObject* ret = At(i).Wnd;
        CS.Leave();
        return ret;
    }
    else
    {
        CS.Leave();
        return NULL; // nenalezeno
    }
}

int CWindowsManager::GetCount()
{
    if (WinLibReleased)
        return 0;

    CS.Enter();
    int c = Count;
    CS.Leave();
    return c;
}

//
// ****************************************************************************
// CWindowQueue
//

CWindowQueue::~CWindowQueue()
{
    if (!Empty())
        TRACE_ET(_T("Some window is still opened in ") << QueueName << _T(" queue!")); // nemelo by nastat...
    // tady uz multi-threadovost nehrozi (konci soft, thready jsou/byly ukonceny)
    // dealokujeme aspon nejakou pamet
    CWindowQueueItem* last;
    CWindowQueueItem* item = Head;
    while (item != NULL)
    {
        last = item;
        item = item->Next;
        delete last;
    }
    Head = NULL;
    Count = 0;
}

BOOL CWindowQueue::Add(CWindowQueueItem* item)
{
    CS.Enter();
    if (item != NULL)
    {
        item->Next = Head;
        Head = item;
        Count++;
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
            Count--;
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
    CS.Enter();
    BOOL e = Head == NULL;
    CS.Leave();
    return e;
}

int CWindowQueue::GetWindowCount()
{
    CS.Enter();
    int c = Count;
    CS.Leave();
    return c;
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
        TRACE_ET(_T("Control with ctrlID = ") << ctrlID << _T(" is not in dialog."));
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
        TRACE_ET(_T("Control with ctrlID = ") << ctrlID << _T(" is not in dialog."));
}

void CTransferInfo::EditLine(int ctrlID, TCHAR* buffer, DWORD bufferSizeInChars, BOOL select)
{
    HWND HWindow;
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
#if defined(INSIDE_SALAMANDER) && !defined(_UNICODE)
            // feature 004: narrow buffers carry UTF-8 - set the control as wide
            // text so accented/Unicode names survive; a text that is not UTF-8 is read in the code page
            SendMessageW(HWindow, EM_LIMITTEXT, bufferSizeInChars - 1, 0);
            SalSendTextU8(HWindow, WM_SETTEXT, 0, buffer);
#else  // INSIDE_SALAMANDER && !_UNICODE
            SendMessage(HWindow, EM_LIMITTEXT, bufferSizeInChars - 1, 0);
            SendMessage(HWindow, WM_SETTEXT, 0, (LPARAM)buffer); // code-page text: the Translator, a code-page program
#endif // INSIDE_SALAMANDER && !_UNICODE
            if (select)
                SendMessage(HWindow, EM_SETSEL, 0, -1);
            break;
        }

        case ttDataFromWindow:
        {
#if defined(INSIDE_SALAMANDER) && !defined(_UNICODE)
            // read as wide and store UTF-8 (feature 093; the former code-page re-read handed
            // code-page bytes and '?' to a UTF-8 buffer). Feature 468: a text whose UTF-8 form
            // does not fit the caller's buffer is refused - a message, the field marked, the
            // buffer left as it was; it used to be cut at a whole character (093 contract D4).
            // Dialogs measure their fields in Validate first (DlgItemTextFitsU8): a refusal here,
            // in Transfer, comes after earlier fields were written back. Feature 465: without
            // memory for the wide copy the field is refused - the code-page read it fell back to
            // left the buffer unterminated under the UTF-8 code page.
            int wchars = GetWindowTextLengthW(HWindow) + 1;
            WCHAR* w = (WCHAR*)malloc(wchars * sizeof(WCHAR));
            if (w != NULL)
            {
                w[0] = 0;
                GetWindowTextW(HWindow, w, wchars);
                if (!SalWTextFitsU8(w, bufferSizeInChars > INT_MAX ? INT_MAX : (int)bufferSizeInChars))
                {
                    free(w);
                    if (IsGood())
                    {
                        WinLibShowMessageBox(HDialog, WinLibStrings[WLS_TEXT_TOO_LONG], WinLibStrings[WLS_ERROR],
                                             MB_OK | MB_ICONEXCLAMATION);
                        ErrorOn(ctrlID);
                    }
                    break;
                }
                int res = SalWToU8Truncate(w, buffer, bufferSizeInChars); // fits: the whole text
                free(w);
                if (res != 0)
                    break;
            }
            if (bufferSizeInChars > 0)
                buffer[0] = 0;
            if (IsGood())
                ErrorOn(ctrlID);
            break;
#else  // INSIDE_SALAMANDER && !_UNICODE
            // code-page text: the Translator, a code-page program
            SendMessage(HWindow, WM_GETTEXT, bufferSizeInChars, (LPARAM)buffer);
            if (bufferSizeInChars > 0)
                buffer[bufferSizeInChars - 1] = 0; // feature 465: terminated whatever the code page
            break;
#endif // INSIDE_SALAMANDER && !_UNICODE
        }
        }
    }
}

#if defined(INSIDE_SALAMANDER) && !defined(_UNICODE)

// feature 005: UTF-8 <-> Unicode-window text helpers, see winlib.h

BOOL SalSetWindowTextU8(HWND hWnd, const char* u8Text)
{
    // feature 546: text that is not UTF-8 (older plug-ins) is read in the code page (feature 464: under
    // the UTF-8 code page in the legacy one); a child window with a code-page procedure gets the text
    // by SalSetTextWMessage
    CSalShownText w(u8Text);
    return SalSetChildTextW(hWnd, w.Text) || SalSetWindowTitleW(hWnd, w.Text);
}

// feature 100: see winlib.h; the plug-ins' copy is SplSetWindowTitleW in splunicode.h
BOOL SalSetWindowTitleW(HWND hWnd, const WCHAR* text)
{
    if (text == NULL)
        text = L"";
    // the usual call first: every window procedure (and subclass) sees WM_SETTEXT as before
    BOOL ret = SetWindowTextW(hWnd, text);
    if (!ret || hWnd == NULL)
        return ret;
    // only a top-level window: a child window or control is left to its own window procedure
    // (no WS_CAPTION test: PictView's full screen is a popup without a title bar and still
    // keeps the title the taskbar shows; where the stored title is exact the check below is a
    // no-op, e.g. for a tooltip or a drop-down list)
    if ((GetWindowLongPtr(hWnd, GWL_STYLE) & WS_CHILD) != 0)
        return ret;
    // DefWindowProc acts on the window directly: only on the thread that owns it
    if (GetWindowThreadProcessId(hWnd, NULL) != GetCurrentThreadId())
        return ret;
    // the stored title (what the caption, the taskbar and Alt+Tab show) - when the text crossed a
    // code-page window procedure on its way (the window's own, or the last one of a chain:
    // IsWindowUnicode is not enough, the internal viewer reports a Unicode window and still
    // stored '?'), it holds '?' instead of every character outside the code page
    size_t len = wcslen(text);
    if (len > 0x7FFFFFF0)
        return ret;
    WCHAR stackBuf[512];
    WCHAR* stored = len + 2 <= _countof(stackBuf) ? stackBuf : (WCHAR*)malloc((len + 2) * sizeof(WCHAR));
    if (stored == NULL)
        return ret;
    stored[0] = 0;
    int got = InternalGetWindowText(hWnd, stored, (int)len + 2); // a longer stored title reads len + 1
    BOOL same = got == (int)len && wmemcmp(stored, text, len) == 0;
    if (stored != stackBuf)
        free(stored);
    if (!same) // store the UTF-16 text itself (the window procedures have already seen the message)
        DefWindowProcW(hWnd, WM_SETTEXT, 0, (LPARAM)text);
    return ret;
}

// feature 546: the title of a code-page window (a dialog) as Windows stores it - GetWindowTextW asks the procedure of
// a window of the same process, and a code-page one answers through the code page ("(C:) Driv? Inf?rmati?n"). free()
// the result; NULL = another kind of window or no memory: read the text the usual way. The plug-ins' copy is
// SplStoredTitleWAlloc
static WCHAR* SalStoredTitleWAlloc(HWND hWnd)
{
    if (hWnd == NULL || IsWindowUnicode(hWnd))
        return NULL;
    LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
    if ((style & WS_CHILD) != 0 || (style & WS_CAPTION) != WS_CAPTION)
        return NULL;
    for (int size = 256; size <= 0x10000; size *= 4)
    {
        WCHAR* w = (WCHAR*)malloc(size * sizeof(WCHAR));
        if (w == NULL)
            return NULL;
        w[0] = 0;
        if (InternalGetWindowText(hWnd, w, size) < size - 1)
            return w; // the whole title
        free(w);
    }
    return NULL;
}

// the window's whole text as a malloc'd wide string; NULL without memory
static WCHAR* SalGetWindowTextWAlloc(HWND hWnd)
{
    WCHAR* w = SalStoredTitleWAlloc(hWnd);
    if (w != NULL)
        return w;
    int wchars = GetWindowTextLengthW(hWnd) + 1;
    w = (WCHAR*)malloc(wchars * sizeof(WCHAR));
    if (w != NULL)
    {
        w[0] = 0;
        GetWindowTextW(hWnd, w, wchars);
    }
    return w;
}

int SalGetWindowTextU8(HWND hWnd, char* u8Buf, int u8BufSize)
{
    if (u8Buf == NULL || u8BufSize <= 0)
        return 0;
    u8Buf[0] = 0;
    WCHAR* w = SalGetWindowTextWAlloc(hWnd);
    if (w != NULL)
    {
        // feature 093 (contract D4): text that does not fit is cut at a whole
        // character (it used to be re-read through the code page)
        int len = SalWToU8Truncate(w, u8Buf, u8BufSize);
        free(w);
        if (len != 0)
            return len - 1; // bytes written excluding the terminator
        u8Buf[0] = 0;
    }
    // feature 465: no memory for the wide copy - an empty text (the former code-page read left
    // the buffer unterminated under the UTF-8 code page and returned more than its size)
    return 0;
}

// feature 251: see winlib.h
BOOL SalWindowTextFitsU8(HWND hWnd, int u8BufSize)
{
    WCHAR* w = SalGetWindowTextWAlloc(hWnd);
    if (w == NULL)
        return FALSE;
    BOOL fits = SalWTextFitsU8(w, u8BufSize);
    free(w);
    return fits;
}

// feature 251: see winlib.h
char* SalGetWindowTextU8Alloc(HWND hWnd)
{
    WCHAR* w = SalGetWindowTextWAlloc(hWnd);
    if (w == NULL)
        return NULL;
    char* u8 = SalWToU8Alloc(w); // WTF-8 for a lone surrogate
    free(w);
    return u8;
}

BOOL SalSetDlgItemTextU8(HWND hDlg, int ctrlID, const char* u8Text)
{
    HWND ctrl = GetDlgItem(hDlg, ctrlID);
    if (ctrl == NULL)
        return FALSE;
    return SalSetWindowTextU8(ctrl, u8Text);
}

int SalGetDlgItemTextU8(HWND hDlg, int ctrlID, char* u8Buf, int u8BufSize)
{
    HWND ctrl = GetDlgItem(hDlg, ctrlID);
    if (ctrl == NULL)
    {
        if (u8Buf != NULL && u8BufSize > 0)
            u8Buf[0] = 0;
        return 0;
    }
    return SalGetWindowTextU8(ctrl, u8Buf, u8BufSize);
}

LRESULT SalComboAddStringU8(HWND combo, const char* u8Text)
{
    return SalSendTextU8(combo, CB_ADDSTRING, 0, u8Text);
}

BOOL SalInsertMenuItemU8(HMENU menu, UINT item, BOOL byPosition, const MENUITEMINFOA* mi, const char* u8Text)
{
    MENUITEMINFOA m = *mi;
    m.dwTypeData = (char*)(u8Text != NULL ? u8Text : "");
    return SalInsertMenuItemInfoU8(menu, item, byPosition, &m);
}

LRESULT SalListBoxAddStringU8(HWND listbox, const char* u8Text)
{
    return SalSendTextU8(listbox, LB_ADDSTRING, 0, u8Text);
}

void SalListViewSetItemTextU8(HWND lv, int item, int subItem, const char* u8Text)
{
    LVITEMW lvi = {0};
    lvi.iSubItem = subItem;
    CSalShownItemText w(u8Text != NULL ? u8Text : ""); // LPSTR_TEXTCALLBACK stays
    lvi.pszText = w.Item;
    SendMessageW(lv, LVM_SETITEMTEXTW, (WPARAM)item, (LPARAM)&lvi);
}

void SalStatusSetTextU8(HWND statusBar, int part, const char* u8Text)
{
    SalStatusSetPartU8(statusBar, (WPARAM)part, u8Text);
}

#endif // INSIDE_SALAMANDER && !_UNICODE

#ifndef _UNICODE
void CTransferInfo::EditLineW(int ctrlID, WCHAR* buffer, DWORD bufferSizeInChars, BOOL select)
{
    HWND HWindow;
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessageW(HWindow, EM_LIMITTEXT, bufferSizeInChars - 1, 0);
            SendMessageW(HWindow, WM_SETTEXT, 0, (LPARAM)buffer);
            if (select)
                SendMessageW(HWindow, EM_SETSEL, 0, -1);
            break;
        }

        case ttDataFromWindow:
        {
            SendMessageW(HWindow, WM_GETTEXT, bufferSizeInChars, (LPARAM)buffer);
            break;
        }
        }
    }
}
#endif // _UNICODE

// feature 465: a number field's whole text, terminated - the A read (WM_GETTEXT) left the buffer
// unterminated under the UTF-8 code page when the field held letters of more than one byte; a text
// that does not fit is no number ("?" makes the caller's check report it)
static void WinLibReadNumberText(HWND hWnd, TCHAR* buff, int buffChars)
{
#ifdef _UNICODE
    if (GetWindowTextLengthW(hWnd) >= buffChars)
        lstrcpyn(buff, _T("?"), buffChars);
    else
        GetWindowTextW(hWnd, buff, buffChars);
#else
    BOOL whole;
    SalGetWindowTextCp(hWnd, buff, buffChars, &whole); // code-page text: the digits of a number
    if (!whole)
        lstrcpyn(buff, "?", buffChars);
#endif
}

void CTransferInfo::EditLine(int ctrlID, double& value, TCHAR* format, BOOL select)
{
    HWND HWindow;
    TCHAR buff[128]; // feature 465: the whole text of the 30-unit field in any code page
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessage(HWindow, EM_LIMITTEXT, 30, 0);
            _stprintf_s(buff, format, value);
            SendMessage(HWindow, WM_SETTEXT, 0, (LPARAM)buff); // code-page text: the digits of a number
            if (select)
                SendMessage(HWindow, EM_SETSEL, 0, -1);
            break;
        }

        case ttDataFromWindow:
        {
            WinLibReadNumberText(HWindow, buff, _countof(buff));
            TCHAR* s = buff;
            BOOL decPoints = FALSE;
            BOOL expPart = FALSE;
            if (*s == _T('-') || *s == _T('+'))
                s++;        // preskok znamenka
            while (*s != 0) // prevod carky na tecku
            {
                if (!expPart && !decPoints && (*s == _T(',') || *s == _T('.')))
                {
                    decPoints = TRUE;
                    *s = _T('.');
                }
                else
                {
                    if (!expPart && (*s == _T('e') || *s == _T('E') || *s == _T('d') || *s == _T('D')))
                    {
                        expPart = TRUE;
                        if (*(s + 1) == _T('+') || *(s + 1) == _T('-'))
                            s++; // preskok +- za E
                    }
                    else
                    {
                        if (*s < _T('0') || *s > _T('9'))
                        {
                            WinLibShowMessageBox(HWindow, WinLibStrings[WLS_INVALID_NUMBER], WinLibStrings[WLS_ERROR],
                                                 MB_OK | MB_ICONEXCLAMATION);
                            ErrorOn(ctrlID);
                            break;
                        }
                    }
                }
                s++;
            }
            if (*s == 0)
            {
                TCHAR* stopString;                  // dummy
                value = _tcstod(buff, &stopString); // jen pokud je cislo
            }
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
    TCHAR buff[64]; // feature 465: the whole text of the 15-unit field in any code page
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessage(HWindow, EM_LIMITTEXT, 15, 0);
            _itot_s(value, buff, 10);
            SendMessage(HWindow, WM_SETTEXT, 0, (LPARAM)buff); // code-page text: the digits of a number
            if (select)
                SendMessage(HWindow, EM_SETSEL, 0, -1);
            break;
        }

        case ttDataFromWindow:
        {
            WinLibReadNumberText(HWindow, buff, _countof(buff));

            TCHAR* s = buff;
            if (*s == _T('-') || *s == _T('+'))
                s++;        // preskok znamenka
            while (*s != 0) // kontrola cisla
            {
                if (*s < _T('0') || *s > _T('9'))
                {
                    WinLibShowMessageBox(HWindow, WinLibStrings[WLS_INVALID_NUMBER], WinLibStrings[WLS_ERROR],
                                         MB_OK | MB_ICONEXCLAMATION);
                    ErrorOn(ctrlID);
                    break;
                }
                s++;
            }

            TCHAR* endptr;
            value = _tcstoul(buff, &endptr, 10); // nahrada za atoi / _ttoi, ktere misto 4000000000 vraci 2147483647 (protoze je to SIGNED INT)
            break;
        }
        }
    }
}

void CTransferInfo::EditLine(int ctrlID, __int64& value, BOOL select, BOOL unsignedNum, BOOL hexMode,
                             BOOL ignoreOverflow, BOOL quiet)
{
    if (!unsignedNum && hexMode)
        TRACE_CT(_T("CTransferInfo::EditLine(): unexpected combination of parameters (signed number and hex mode)."));
    HWND HWindow;
    TCHAR buff[96]; // feature 465: the whole text of the 25-unit field in any code page
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessage(HWindow, EM_LIMITTEXT, 25, 0);
            if (unsignedNum)
                _ui64tot_s(value, buff, _countof(buff), hexMode ? 16 : 10);
            else
                _i64tot_s(value, buff, _countof(buff), hexMode ? 16 : 10);
            CharUpper(buff);
            SendMessage(HWindow, WM_SETTEXT, 0, (LPARAM)buff); // code-page text: the digits of a number
            if (select)
                SendMessage(HWindow, EM_SETSEL, 0, -1);
            break;
        }

        case ttDataFromWindow:
        {
            WinLibReadNumberText(HWindow, buff, _countof(buff)); // terminated before CharUpper
            CharUpper(buff);

            TCHAR* s = buff;
            BOOL minus = !unsignedNum && *s == _T('-');
            if (!unsignedNum && *s == _T('-') || *s == _T('+'))
                s++; // preskok znamenka
            unsigned __int64 num = 0;
            BOOL overflow = FALSE;
            while (*s != 0) // kontrola cisla
            {
                if ((*s < _T('0') || *s > _T('9')) && (!hexMode || *s < _T('A') || *s > _T('F')))
                {
                    if (!quiet)
                    {
                        WinLibShowMessageBox(HWindow, WinLibStrings[WLS_INVALID_NUMBER], WinLibStrings[WLS_ERROR],
                                             MB_OK | MB_ICONEXCLAMATION);
                    }
                    ErrorOn(ctrlID);
                    break;
                }
                else
                {
                    if (hexMode && num > 0x0fffffffffffffffui64 ||
                        !hexMode && num > 1844674407370955161ui64 || // max. je 18446744073709551615ui64
                        !hexMode && num == 1844674407370955161ui64 && *s > _T('5'))
                    {
                        overflow = TRUE; // unsigned overflow
                    }
                    else
                        num = num * (hexMode ? 16 : 10) + (*s >= _T('0') && *s <= _T('9') ? *s - _T('0') : 10 + *s - _T('A'));
                }
                s++;
            }
            if (*s != 0)
            {
                value = 0; // pri chybe dame nulu
                break;
            }

            // pri preteceni davame mezni hodnoty (inspirace: value = _ttoi64(buff))
            if (unsignedNum)
            {
                if (overflow)
                    value = 0xffffffffffffffffui64 /* _UI64_MAX */;
                else
                    value = num;
            }
            else
            {
                if (minus)
                {
                    if (overflow || num > (unsigned __int64)(-(-9223372036854775807i64 - 1) /* -_I64_MIN */))
                    {
                        value = (-9223372036854775807i64 - 1) /* _I64_MIN */;
                        overflow = TRUE; // signed overflow
                    }
                    else
                        value = -(__int64)num;
                }
                else
                {
                    if (overflow || num > (unsigned __int64)9223372036854775807i64 /* _I64_MAX */)
                    {
                        value = 9223372036854775807i64 /* _I64_MAX */;
                        overflow = TRUE; // signed overflow
                    }
                    else
                        value = num;
                }
            }
            if (overflow)
            {
                if (ignoreOverflow) // ohlasime overflow jen pres TRACE_E
                {
                    TRACE_ET(_T("CTransferInfo::EditLine(") << ctrlID << _T("): ") << (unsignedNum ? _T("unsigned ") : _T("")) << _T("int64 overflow has occured!"));
                }
                else
                {
                    if (!quiet)
                    {
                        WinLibShowMessageBox(HWindow, WinLibStrings[WLS_INVALID_NUMBER], WinLibStrings[WLS_ERROR],
                                             MB_OK | MB_ICONEXCLAMATION);
                    }
                    ErrorOn(ctrlID);
                }
            }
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

void CTransferInfo::TrackBar(int ctrlID, int& value)
{
    HWND HWindow;
    if (GetControl(HWindow, ctrlID))
    {
        switch (Type)
        {
        case ttDataToWindow:
        {
            SendMessage(HWindow, TBM_SETPOS, TRUE, value);
            break;
        }
        case ttDataFromWindow:
        {
            value = (int)SendMessage(HWindow, TBM_GETPOS, 0, 0);
            break;
        }
        }
    }
}

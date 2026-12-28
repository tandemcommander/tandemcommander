// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"
#include "salaltername.h" // feature 169
#include "salheapstr.h"   // feature 172
#include "salpathfits.h"  // feature 525
#include "salsafereplace.h" // feature 174
#include "salfmtinserts.h"  // feature 180
#include "salreparse.h"     // feature 197
#include "salbatchtext.h"   // feature 229
#include "salsubst.h"       // feature 301
#include "salloadstr.h"     // feature 464
#include "sallangname.h"    // feature 551
#include "salanswer.h"      // feature 559
#include "salwaitpress.h"   // feature 563
#include "viewnext.h"       // feature 563

#include "cfgdlg.h"
#include "mainwnd.h"
#include "dialogs.h"
#include "tasklist.h"
#include "versinfo.h"
#include "logo.h"
#include "reglib\src\regparse.h"

// ****************************************************************************

class C__StrCriticalSection
{
public:
    CRITICAL_SECTION cs;

    C__StrCriticalSection() { HANDLES(InitializeCriticalSection(&cs)); }
    ~C__StrCriticalSection() { HANDLES(DeleteCriticalSection(&cs)); }
};

// ensure timely construction of the critical section
#pragma warning(disable : 4073)
#pragma init_seg(lib)
C__StrCriticalSection __StrCriticalSection;
C__StrCriticalSection __StrCriticalSection2;

// ****************************************************************************

// the code-page text of a string: only for the services of plug-ins built for older versions, which
// promise it (feature 546); everything the program shows itself is LoadStrU8 / LoadStrW
char* LoadStrCodePage(int resID, HINSTANCE hInstance)
{
    static char buffer[10000]; // buffer for many strings
    static char* act = buffer;

    HANDLES(EnterCriticalSection(&__StrCriticalSection.cs));

    if (10000 - (act - buffer) < 200)
        act = buffer;

    if (hInstance == NULL)
        hInstance = HLanguage;
#ifdef _DEBUG
    // better make sure no one calls us before the resource handle is initialized
    if (hInstance == NULL)
        TRACE_E("LoadStrCodePage: hInstance == NULL");
#endif // _DEBUG

RELOAD:
#pragma warning(suppress : 4995) // code-page call: the services of older plug-ins promise code-page text
    int size = LoadStringA(hInstance, resID, act, 10000 - (int)(act - buffer));
    // size contains the number of copied characters without the terminator
    //  DWORD error = GetLastError();
    char* ret;
    if (size != 0 /* || error == NO_ERROR*/) // error is NO_ERROR even if the string does not exist - useless
    {
        // feature 464: under UTF-8 / DBCS a multi-byte character that did not fit leaves bytes unused
        if (SalLoadStrMayBeCut(10000 - (int)(act - buffer), size, act > buffer))
        {
            // if the string was exactly at the end of the buffer, it may
            // have been truncated -- if we can move the window
            // to the beginning of the buffer, load the string once more
            act = buffer;
            goto RELOAD;
        }
        else
        {
            ret = act;
            act += size + 1;
        }
    }
    else
    {
        TRACE_E("Error in LoadStrCodePage(" << resID << ")." /*"): " << GetErrorText(error)*/);
        static char bufferError[] = "ERROR LOADING STRING";
        ret = bufferError;
    }

    HANDLES(LeaveCriticalSection(&__StrCriticalSection.cs));

    return ret;
}

// a text of the language module as UTF-8: every text of the program is loaded here or by LoadStrW()
// (feature 041, the only ones since 546); LoadStrCodePage() is for the services of older plug-ins
char* LoadStrU8(int resID, HINSTANCE hInstance)
{
    static char buffer[30000]; // buffer for many strings (feature 546: all the program's texts)
    static char* act = buffer;

    HANDLES(EnterCriticalSection(&__StrCriticalSection.cs));

    if ((int)(_countof(buffer) - (act - buffer)) < 200)
        act = buffer;

    if (hInstance == NULL)
        hInstance = HLanguage;

    char* ret;
    WCHAR wide[2048];
    int wideLen = LoadStringW(hInstance, resID, wide, _countof(wide));
    int size = 0;
    if (wideLen > 0)
    {
        size = SalWToU8(wide, wideLen, act, (int)(_countof(buffer) - (act - buffer)));
        if (size == 0 && act > buffer)
        { // feature 127: the text did not fit the rest of the rotating buffer (LoadStr()
            // reloads in that case, this function gave up): once more from the beginning
            act = buffer;
            size = SalWToU8(wide, wideLen, act, _countof(buffer));
        }
        if (size > 0)
            size--; // SalWToU8 counts the terminator, LoadString does not
    }
    if (size != 0)
    {
        ret = act;
        act += size + 1;
    }
    else
    {
        TRACE_E("Error in LoadStrU8(" << resID << ").");
        static char bufferError[] = "ERROR LOADING STRING";
        ret = bufferError;
    }

    HANDLES(LeaveCriticalSection(&__StrCriticalSection.cs));

    return ret;
}

WCHAR* LoadStrW(int resID, HINSTANCE hInstance)
{
    static WCHAR buffer[10000]; // buffer for many strings
    static WCHAR* act = buffer;

    HANDLES(EnterCriticalSection(&__StrCriticalSection.cs));

    if (10000 - (act - buffer) < 200)
        act = buffer;

    if (hInstance == NULL)
        hInstance = HLanguage;
#ifdef _DEBUG
    // better make sure no one calls us before the resource handle is initialized
    if (hInstance == NULL)
        TRACE_E("LoadStrW: hInstance == NULL");
#endif // _DEBUG

RELOAD:
    int size = LoadStringW(hInstance, resID, act, 10000 - (int)(act - buffer));
    // size contains the number of copied characters without the terminator
    //  DWORD error = GetLastError();
    WCHAR* ret;
    if (size != 0 /* || error == NO_ERROR*/) // error is NO_ERROR even if the string does not exist - useless
    {
        if ((10000 - (act - buffer) == size + 1) && (act > buffer))
        {
            // if the string was exactly at the end of the buffer, it may
            // have been truncated -- if we can move the window
            // to the beginning of the buffer, load the string once more
            act = buffer;
            goto RELOAD;
        }
        else
        {
            ret = act;
            act += size + 1;
        }
    }
    else
    {
        TRACE_E("Error in LoadStrW(" << resID << ")." /*"): " << GetErrorText(error)*/);
        static wchar_t bufferError[] = L"ERROR LOADING WIDE STRING";
        ret = bufferError;
    }

    HANDLES(LeaveCriticalSection(&__StrCriticalSection.cs));

    return ret;
}

//*****************************************************************************
//
// GetErrorText
//
// with at least 10 concurrently reported errors at once this should certainly work,
// we do not expect more than 10 threads at the same time ;-)

char* GetErrorText(DWORD error)
{
    static char buffer[10 * MAX_PATH]; // buffer for many strings
    static char* act = buffer;

    HANDLES(EnterCriticalSection(&__StrCriticalSection2.cs));

    if (10 * MAX_PATH - (act - buffer) < MAX_PATH + 20)
        act = buffer;

    char* ret = act;
    // NOTE: sprintf_s fills the entire buffer in the debug build, so we cannot pass it the whole buffer (it contains
    // other strings as well); either handle it via _CrtSetDebugFillThreshold or provide a smaller size)
    int l = sprintf(act, ((int)error < 0 ? "(%08X) " : "(%d) "), error);

    // feature 010: emit UTF-8 - FormatMessageA yields ACP bytes, and a single
    // ACP byte in a composed message ("Path: %s Error: %s") makes the whole
    // string invalid UTF-8, dropping CMessageBox to its ANSI fallback where
    // the UTF-8 path renders as mojibake; the documented result size stays
    // <= MAX_PATH+20 incl. null (spl_gen.h contract), truncation happens only
    // at a UTF-8 character boundary
    // feature 180: a Windows text with inserts (193, 216, 34 ...) made FormatMessage fail without
    // arguments - "System error 193, text description is not available." (salfmtinserts.h)
    BOOL haveU8 = FALSE;
    WCHAR wmsg[MAX_PATH + 20];
    if (FormatMessageW(SAL_FM_SYSTEM_FLAGS,
                       NULL,
                       error,
                       MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                       wmsg,
                       _countof(wmsg),
                       SalFmInsertsW()) != 0 &&
        wmsg[0] != 0)
    {
        char u8msg[3 * (MAX_PATH + 20)];
        if (SalWToU8(wmsg, -1, u8msg, sizeof(u8msg)) != 0)
        {
            int cap = MAX_PATH + 20 - l - 1;
            int n = (int)strlen(u8msg);
            if (n > cap)
            {
                n = cap;
                while (n > 0 && (u8msg[n] & 0xC0) == 0x80) // cut only at a UTF-8 character boundary
                    n--;
            }
            memcpy(act + l, u8msg, n);
            act[l + n] = 0;
            act += l + n + 1;
            haveU8 = TRUE;
        }
    }
    if (!haveU8)
    {
        if ((int)error < 0)
            act += sprintf(act, "System error %08X, text description is not available.", error) + 1;
        else
            act += sprintf(act, "System error %u, text description is not available.", error) + 1;
    }

    HANDLES(LeaveCriticalSection(&__StrCriticalSection2.cs));

    return ret;
}

WCHAR* GetErrorTextW(DWORD error)
{
    static WCHAR buffer[10 * MAX_PATH]; // buffer for many strings
    static WCHAR* act = buffer;

    HANDLES(EnterCriticalSection(&__StrCriticalSection2.cs));

    if (10 * MAX_PATH - (act - buffer) < MAX_PATH + 20)
        act = buffer;

    WCHAR* ret = act;
    // NOTE: swprintf_s fills the entire buffer in the debug build, so we cannot pass it the whole buffer (it contains
    // other strings as well); either handle it via _CrtSetDebugFillThreshold or provide a smaller size)
    int l = swprintf(act, _countof(buffer) - (act - buffer), ((int)error < 0 ? L"(%08X) " : L"(%d) "), error);
    int fl;
    if ((fl = FormatMessageW(SAL_FM_SYSTEM_FLAGS, // feature 180: texts with inserts too
                             NULL,
                             error,
                             MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                             act + l,
                             MAX_PATH + 20 - l,
                             SalFmInsertsW())) == 0 ||
        *(act + l) == 0)
    {
        if ((int)error < 0)
            act += swprintf(act, _countof(buffer) - (act - buffer), L"System error %08X, text description is not available.", error) + 1;
        else
            act += swprintf(act, _countof(buffer) - (act - buffer), L"System error %u, text description is not available.", error) + 1;
    }
    else
        act += l + fl + 1;

    HANDLES(LeaveCriticalSection(&__StrCriticalSection2.cs));

    return ret;
}

// ****************************************************************************

void ClearComboboxListbox(HWND hCombo)
{
    // keep the current text; clear the listbox
    // feature 010: round-trip through the U8 helpers so a Unicode path in the
    // edit part survives the reset (ANSI read would mangle it)
    char buff[3000];
    SalGetWindowTextU8(hCombo, buff, 3000);
    SendMessage(hCombo, CB_RESETCONTENT, 0, 0);
    SalSetWindowTextU8(hCombo, buff);
}

// ****************************************************************************

BOOL SalamanderActive()
{
    HWND foreground = GetForegroundWindow();
    if (foreground == NULL)
        return TRUE; // during the Salamander activation blocked by the wait window, GetForegroundWindow() returns NULL
    DWORD pid;
    GetWindowThreadProcessId(foreground, &pid);
    return pid == GetCurrentProcessId();
    //  return MainWindow != NULL && foreground == MainWindow->HWindow;
}

// ****************************************************************************

BOOL SafeWaitMessageThreadStarted = FALSE;
DWORD SafeWaitMessageThreadID = 0;
char* SafeWaitMessageText = NULL;
char* SafeWaitMessageCaption = NULL;
CRITICAL_SECTION SafeWaitMessageTextSection; // for synchronizing access to SafeWaitMessageText
BOOL SafeWaitMessageCallerSet = FALSE;
unsigned SafeWaitMessageCallerID = 0;
CSalWaitPress SafeWaitWindowPress; // feature 563: of the Close button
static volatile BOOL SafeWaitWindowShown = FALSE; // feature 559
BOOL SafeWaitShowCloseButton = TRUE; // of the window to be shown, guarded by SafeWaitMessageTextSection

class C__SafeWaitMessageCallerSetSection
{
public:
    CRITICAL_SECTION cs;

    C__SafeWaitMessageCallerSetSection() { HANDLES(InitializeCriticalSection(&cs)); }
    ~C__SafeWaitMessageCallerSetSection() { HANDLES(DeleteCriticalSection(&cs)); }
};

C__SafeWaitMessageCallerSetSection SafeWaitMessageCallerSetSection;

void ThreadSafeWaitWindowFBody(BOOL showCloseButton)
{
    CALL_STACK_MESSAGE1("ThreadSafeWaitWindowFBody()");
    SetThreadNameInVCAndTrace("SafeWaitWindow");
    SalDpiEnterThread(); // feature 536
    TRACE_I("Begin");

    CWaitWindow waitWnd(NULL, 0, showCloseButton, ooStatic);
    MSG msg;
    UINT_PTR timer = 0;
    BOOL run = TRUE;
    HWND hForegroundWnd = NULL;
    while (run && GetMessage(&msg, NULL, 0, 0))
    {
        switch (msg.message)
        {
        case WM_USER_CREATEWAITWND:
        {
            hForegroundWnd = (HWND)msg.wParam; // if it is not NULL, open the window only if hForegroundWnd is active
            if ((int)msg.lParam > 0)           // if the delay > 0
            {
                if (timer != 0)
                {
                    // kill the timer
                    KillTimer(NULL, timer);
                    // clear the message queue of any WM_TIMER messages
                    MSG msg2;
                    while (PeekMessage(&msg2, NULL, WM_TIMER, WM_TIMER, PM_REMOVE))
                        ;
                    timer = 0;
                }
                timer = SetTimer(NULL, 0, (UINT)msg.lParam, NULL);
                if (timer != 0)
                    break;
            }
        }
        case WM_TIMER: // when delay == 0, WM_USER_CREATEWAITWND arrives here as well
        {
            if (msg.message == WM_USER_CREATEWAITWND || msg.wParam == timer)
            {
                if (timer != 0)
                {
                    // kill the timer
                    KillTimer(NULL, timer);
                    // clear the message queue of any WM_TIMER messages
                    MSG msg2;
                    while (PeekMessage(&msg2, NULL, WM_TIMER, WM_TIMER, PM_REMOVE))
                        ;
                    timer = 0;
                }

                if (waitWnd.HWindow == NULL)
                {
                    HANDLES(EnterCriticalSection(&SafeWaitMessageTextSection));
                    if (SafeWaitMessageText != NULL)
                        waitWnd.SetText(SafeWaitMessageText);
                    waitWnd.SetCaption(SafeWaitMessageCaption);
                    waitWnd.SetShowCloseButton(SafeWaitShowCloseButton);
                    HANDLES(LeaveCriticalSection(&SafeWaitMessageTextSection));
                    waitWnd.Create(hForegroundWnd);
                }

                BOOL showWindow;
                if (hForegroundWnd != NULL)
                {
                    // show the window only when hForegroundWnd is active; NULL = it is being activated and its thread is what waits, see
                    // SalamanderActive() (feature 559: the only way to cancel would stay hidden)
                    const HWND foreground = GetForegroundWindow();
                    showWindow = foreground == hForegroundWnd || foreground == NULL;
                    if (!showWindow && ViewNextViewer() != NULL) // feature 563: the user can go between the viewer and the main window
                        showWindow = SalamanderActive();
                }
                else
                {
                    // check whether any window of the process is active; otherwise do not show the window
                    HWND foreground = GetForegroundWindow();
                    DWORD pid;
                    GetWindowThreadProcessId(foreground, &pid);
                    showWindow = pid == GetCurrentProcessId();
                }

                // seemingly redundant call to SetWindowPos twice, but otherwise the window unfortunately stays
                // all the way at the bottom (above the desktop but below all other windows)
                SetWindowPos(waitWnd.HWindow, HWND_TOPMOST, 0, 0, 0, 0,
                             SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
                // feature 563: a full-screen picture or a window that is always on top would cover the only way to cancel
                const HWND over = hForegroundWnd != NULL ? GetTopVisibleParent(hForegroundWnd) : NULL;
                const BOOL topmost = over != NULL && (GetWindowLongPtr(over, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
                SetWindowPos(waitWnd.HWindow, topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                             (showWindow ? SWP_SHOWWINDOW : 0) | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
                SafeWaitWindowShown = showWindow;
            }
            break;
        }

        case WM_USER_SHOWWAITWND:
        {
            if (waitWnd.HWindow == NULL) // if the window does not exist yet, there is nothing to do
                break;
            BOOL show = (BOOL)msg.wParam;
            if (show)
            {
                // postpone the display for a brief moment; the reason is the case where the display
                // happens because hForegroundWnd is activated after closing a MessageBox;
                // if the user interrupted the operation there, an immediate display would
                // cause a brief flash of the wait window and its immediate destruction;
                // the delay prevents that
                if (timer == 0)
                    timer = SetTimer(NULL, 0, 100, NULL); // show the window again after 100ms
            }
            else
            {
                SafeWaitWindowShown = FALSE;
                ShowWindow(waitWnd.HWindow, SW_HIDE);
            }
            break;
        }

        case WM_USER_SETWAITMSG:
        {
            HANDLES(EnterCriticalSection(&SafeWaitMessageTextSection));
            if (SafeWaitMessageText != NULL)
                waitWnd.SetText(SafeWaitMessageText);
            HANDLES(LeaveCriticalSection(&SafeWaitMessageTextSection));
            break;
        }
            /*
      case WM_USER_ACTIVATEWAITMSG:
      {
        if (waitWnd.HWindow != NULL)   // only if the window is open
        {
          // seemingly redundant call to SetWindowPos twice, but otherwise the window unfortunately stays
          // all the way at the bottom (above the desktop but below all other windows)

          // It is necessary to show the window only in the second operation,
          // because changing the Z-order while the window is shown means the window loses
          // its cached bitmap (it has CS_SAVEBITS set) and after it closes
          // it triggers a repaint of the windows beneath it.

          BOOL visible = IsWindowVisible(waitWnd.HWindow);
          SetWindowPos(waitWnd.HWindow, HWND_TOPMOST, 0, 0, 0, 0,
                       SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
          SetWindowPos(waitWnd.HWindow, HWND_NOTOPMOST, 0, 0, 0, 0,
                       visible ? SWP_SHOWWINDOW : 0 | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
        }
        break;
      }
*/
        case WM_USER_DESTROYWAITWND:
        {
            if (timer != 0)
            {
                // kill the timer
                KillTimer(NULL, timer);
                // clear the message queue of any WM_TIMER messages
                MSG msg2;
                while (PeekMessage(&msg2, NULL, WM_TIMER, WM_TIMER, PM_REMOVE))
                    ;
                timer = 0;
            }
            if (waitWnd.HWindow != NULL) // only if the window is open
            {
                DestroyWindow(waitWnd.HWindow);
                waitWnd.HWindow = NULL;
            }
            SafeWaitWindowShown = FALSE;
            if (msg.wParam)
                run = FALSE; // terminate the thread
            hForegroundWnd = NULL;
            break;
        }

        default:
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            break;
        }
        }
    }

    HANDLES(DeleteCriticalSection(&SafeWaitMessageTextSection));
    SafeWaitMessageThreadStarted = FALSE; // we have finished
    if (SafeWaitMessageText != NULL)
    {
        free(SafeWaitMessageText);
        SafeWaitMessageText = NULL;
    }
    if (SafeWaitMessageCaption != NULL)
    {
        free(SafeWaitMessageCaption);
        SafeWaitMessageCaption = NULL;
    }
    TRACE_I("End");
}

void ThreadSafeWaitWindowFEH(BOOL showCloseButton)
{
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        ThreadSafeWaitWindowFBody(showCloseButton);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread SafeWaitWindow: calling ExitProcess(1).");
        //    ExitProcess(1);
        TerminateProcess(GetCurrentProcess(), 1); // more forceful exit (this one still invokes something)
    }
#endif // CALLSTK_DISABLE
}

DWORD WINAPI ThreadSafeWaitWindowF(void* param)
{
#ifndef CALLSTK_DISABLE
    CCallStack stack;
#endif // CALLSTK_DISABLE
    ThreadSafeWaitWindowFEH((BOOL)(UINT_PTR)param);
    return 0;
}

void CreateSafeWaitWindow(const char* message, const char* caption,
                          int delay, BOOL showCloseButton, HWND hForegroundWnd)
{
    HANDLES(EnterCriticalSection(&SafeWaitMessageCallerSetSection.cs));
    if (!SafeWaitMessageCallerSet) // only one message (check for availability)
    {
        SafeWaitMessageCallerSet = TRUE;
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
        SafeWaitWindowPress.Reset();
        SafeWaitWindowShown = FALSE;
        SafeWaitMessageCallerID = GetCurrentThreadId();
        if (!SafeWaitMessageThreadStarted) // the thread is not running
        {
            HANDLE thread = HANDLES(CreateThread(NULL, 0, ThreadSafeWaitWindowF,
                                                 (void*)(UINT_PTR)showCloseButton, 0, &SafeWaitMessageThreadID));
            if (thread == NULL)
            {
                TRACE_E("Unable to start ThreadSafeWaitWindow thread.");
                return;
            }
            SetThreadPriority(thread, THREAD_PRIORITY_ABOVE_NORMAL); // so it actually wins against the main thread
            AddAuxThread(thread);
            HANDLES(InitializeCriticalSection(&SafeWaitMessageTextSection));
            SafeWaitMessageThreadStarted = TRUE;
        }

        HANDLES(EnterCriticalSection(&SafeWaitMessageTextSection));
        if (SafeWaitMessageText != NULL)
            free(SafeWaitMessageText);
        SafeWaitMessageText = DupStr(message);
        if (SafeWaitMessageCaption != NULL)
            free(SafeWaitMessageCaption);
        SafeWaitMessageCaption = DupStr(caption);
        SafeWaitShowCloseButton = showCloseButton;
        HANDLES(LeaveCriticalSection(&SafeWaitMessageTextSection));

        while (PostThreadMessage(SafeWaitMessageThreadID, WM_USER_CREATEWAITWND, (WPARAM)hForegroundWnd, delay) == 0)
        {
            if (GetLastError() == ERROR_INVALID_THREAD_ID)
                Sleep(100); // not started yet, wait
            else
                break; // different error
        }
    }
    else
    { // can happen - if the internal viewer searches and switches to the main window, it tries to bring up another safe-wait window and the message appears
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
        TRACE_I("Incorrect call to CreateSafeWaitWindow() from " << (SafeWaitMessageCallerID == GetCurrentThreadId() ? "owner" : "strange") << " thread");
    }
}

void DestroySafeWaitWindow(BOOL killThread)
{
    HANDLES(EnterCriticalSection(&SafeWaitMessageCallerSetSection.cs));
    if (killThread ||                                        // kill applies to everyone
        SafeWaitMessageCallerSet &&                          // the window is created
            SafeWaitMessageCallerID == GetCurrentThreadId()) // this is the thread that opened it
    {
        SafeWaitMessageCallerSet = FALSE;
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
        SafeWaitMessageCallerID = 0;

        if (SafeWaitMessageThreadStarted) // the thread is running; hide the window and possibly destroy it
        {
            PostThreadMessage(SafeWaitMessageThreadID, WM_USER_DESTROYWAITWND, killThread, 0);
        }
    }
    else
    { // can happen - if the internal viewer searches and switches to the main window, it tries to bring up another safe-wait window and the message appears
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
        TRACE_I("Incorrect call to DestroySafeWaitWindow()");
    }
}

BOOL SafeWaitWindowOwnedByThisThread()
{
    HANDLES(EnterCriticalSection(&SafeWaitMessageCallerSetSection.cs));
    BOOL own = SafeWaitMessageCallerSet && SafeWaitMessageCallerID == GetCurrentThreadId();
    HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
    return own;
}

BOOL IsSafeWaitWindowShown()
{
    return SafeWaitWindowShown && SafeWaitWindowOwnedByThisThread();
}

BOOL GetSafeWaitWindowClosePressed()
{
    HANDLES(EnterCriticalSection(&SafeWaitMessageCallerSetSection.cs));
    if (SafeWaitMessageCallerSet &&                      // the window is created
        SafeWaitMessageCallerID == GetCurrentThreadId()) // this is the thread that opened it
    {
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
        if (SafeWaitMessageThreadStarted) // the thread is running
        {
            return SafeWaitWindowPress.Read();
        }
    }
    else
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
    // for example, if the wait window is open for the internal viewer and the panel
    // (Ctrl+Shift+F10) requests another wait window, the new window does not appear;
    // at the same time, we must not return TRUE to the main Salamander thread when Close
    // button is clicked in the viewer's wait window
    return FALSE;
}

BOOL UserWantsToCancelSafeWaitWindow()
{
    return (GetAsyncKeyState(VK_ESCAPE) & 0x8001) && SalamanderActive() || GetSafeWaitWindowClosePressed();
}

void ShowSafeWaitWindow(BOOL show)
{
    HANDLES(EnterCriticalSection(&SafeWaitMessageCallerSetSection.cs));
    if (SafeWaitMessageCallerSet &&                      // the window is created
        SafeWaitMessageCallerID == GetCurrentThreadId()) // this is the thread that opened it
    {
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
        if (SafeWaitMessageThreadStarted) // the thread is running; send a command to show or hide
        {
            // the pressed button must be reset and this is a good opportunity (the operation asked whether to
            // end and goes on) - but not a press nobody has read yet: this is called by every activation of the
            // main window, and it took away the press that caused it (feature 563)
            if (SafeWaitWindowPress.ShowOrHide() || !show)
                PostThreadMessage(SafeWaitMessageThreadID, WM_USER_SHOWWAITWND, show, 0);
        }
    }
    else
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
}

void SetSafeWaitWindowText(const char* message)
{
    HANDLES(EnterCriticalSection(&SafeWaitMessageCallerSetSection.cs));
    if (SafeWaitMessageCallerSet &&                      // the window is created
        SafeWaitMessageCallerID == GetCurrentThreadId()) // this is the thread that opened it
    {
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
        if (SafeWaitMessageThreadStarted) // the thread is running; send a command to show or hide
        {
            HANDLES(EnterCriticalSection(&SafeWaitMessageTextSection));
            if (SafeWaitMessageText != NULL)
                free(SafeWaitMessageText);
            SafeWaitMessageText = DupStr(message);
            HANDLES(LeaveCriticalSection(&SafeWaitMessageTextSection));
            PostThreadMessage(SafeWaitMessageThreadID, WM_USER_SETWAITMSG, 0, 0);
        }
    }
    else
        HANDLES(LeaveCriticalSection(&SafeWaitMessageCallerSetSection.cs));
}

// ****************************************************************************

BOOL FileExists(const char* fileName)
{
    /*
  // beware of GENERIC_READ: it would return FALSE for files that have all permissions removed
  // j.r. note: without GENERIC_READ (with value 0) NT4 always returns TRUE for files on UNC paths
  // the solution would probably be to set GENERIC_READ and check what error occurred via GetLastError()
  HANDLE hFile = HANDLES_Q(CreateFile(fileName, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                      NULL, OPEN_EXISTING, 0, NULL));
  if (hFile == INVALID_HANDLE_VALUE)
  {
    return FALSE;
  }
  else
  {
    HANDLES(CloseHandle(hFile));
    return TRUE;
  }
  */
    // forget that; we will do it via attributes
    //
    // j.r. FIXME: discuss with Petr; I tried removing the file's right to read
    // attributes, but SalGetFileAttributes() still does not report an error. How is that possible?
    DWORD attr = SalGetFileAttributes(fileName);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

BOOL DirExists(const char* dirName)
{
    // j.r. FIXME: discuss with Petr; I tried removing the file's right to read
    // attributes, but SalGetFileAttributes() still does not report an error. How is that possible?
    DWORD attr = SalGetFileAttributes(dirName);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

// ****************************************************************************

BOOL DoExpandVarString(HWND msgParent, const char* varText, BOOL validateOnly, int& errorPos1,
                       int& errorPos2, char* buffer, int bufferLen, const CSalamanderVarStrEntry* variables,
                       void* param, DWORD* varPlacements, int* varPlacementsCount,
                       BOOL detectMaxVarWidths, int* maxVarWidths, int maxVarWidthsCount,
                       BOOL ignoreEnvVarNotFoundOrTooLong, int batchPercentRepeat = 0, BOOL* batchRefused = NULL)
{
    CSalHeapString envValue; // feature 525: the value of $[ENV] whole (a path may be of any length)
    const char* s = varText;
    char* out = buffer;
    char* outEnd = buffer + bufferLen;
    int varPlacementIndex = 0;
    int varPlacementIndexCount = (varPlacementsCount != NULL) ? *varPlacementsCount : 0;
    int currentMaxVarIndex = 0;

    if (varPlacementIndexCount > 0 && varPlacements == NULL)
    {
        TRACE_E("DoExpandVarString(): *varPlacementsCount is greater than 0 and varPlacements is NULL!");
        return FALSE;
    }
    if (maxVarWidthsCount > 0 && maxVarWidths == NULL)
    {
        TRACE_E("DoExpandVarString(): maxVarWidthsCount is greater than 0 and maxVarWidths is NULL!");
        return FALSE;
    }

    while (*s != 0)
    {
        if (*s == '$')
        {
            if (*++s != 0)
            {
                const char* value;
                DWORD valueOutLen = 0; // output width of the variable (0 = normal width)
                BOOL detectMax = FALSE;
                switch (*s)
                {
                case '$':
                {
                    value = "$";
                    s++;
                    break;
                }

                case '(':
                {
                    const char* var = s + 1;
                    while (*s != ')' && *s != 0)
                        s++;
                    if (*s == 0)
                    {
                        const char* text = LoadStrU8(IDS_EXP_UNMATCHEDPAR);
                        if (msgParent == NULL)
                            TRACE_I(text);
                        else
                        {
                            SalMessageBox(msgParent, text,
                                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                        }
                        errorPos1 = (int)(var - varText - 2);
                        errorPos2 = (int)(s - varText);
                        return FALSE;
                    }
                    else
                    {
                        int varLen = (int)(s - var);
                        // check the variable width
                        const char* s2 = var;
                        int varWidth = 0;
                        while (s2 < s)
                        {
                            if (*s2 == ':')
                            {
                                if (*++s2 != ':')
                                {
                                    int tmpLen = (int)(s - s2);
                                    BOOL validMax = tmpLen == 3 && (StrNICmp(s2, "max", 3) == 0);
                                    detectMax = (validMax && detectMaxVarWidths);
                                    BOOL validNum = FALSE;
                                    if (!validMax)
                                    {
                                        if (tmpLen > 0 && tmpLen <= 4)
                                        {
                                            const char* s3 = s2;
                                            while (s3 < s && *s3 >= '0' && *s3 <= '9')
                                                s3++;
                                            if (s3 == s) // only digits
                                            {
                                                char widthBuff[5];
                                                lstrcpyn(widthBuff, s2, tmpLen + 1);
                                                varWidth = atoi(widthBuff);
                                                validNum = (varWidth >= 1);
                                            }
                                        }
                                    }
                                    if (!validMax && !validNum)
                                    {
                                        const char* text = LoadStrU8(IDS_EXP_INVALIDVARWIDTH);
                                        if (msgParent == NULL)
                                            TRACE_I(text);
                                        else
                                        {
                                            SalMessageBox(msgParent, text,
                                                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                                        }
                                        errorPos1 = (int)(s2 - varText);
                                        errorPos2 = (int)(s - varText);
                                        return FALSE;
                                    }
                                    else
                                    {
                                        if (!validateOnly && validMax && !detectMax) // phase of using precomputed values
                                        {
                                            if (currentMaxVarIndex < maxVarWidthsCount)
                                            {
                                                valueOutLen = maxVarWidths[currentMaxVarIndex];
                                                currentMaxVarIndex++;
                                            }
                                            else
                                                TRACE_E("Buffer maxVarWidths is small");
                                        }
                                        if (validNum)
                                            valueOutLen = varWidth;
                                        varLen -= (int)(s - s2) + 1; // the colon and the variable width
                                    }
                                    break;
                                }
                            }
                            s2++;
                        }

                        const CSalamanderVarStrEntry* entry = variables;
                        while (entry->Name != NULL)
                        {
                            if (StrICmpEx(var, varLen, entry->Name, (int)strlen(entry->Name)) == 0)
                            {
                                if (!validateOnly)
                                {
                                    value = entry->Execute(msgParent, param);
                                    if (value == NULL)
                                    {
                                        const char* text = LoadStrU8(IDS_EXP_INTERNALERR);
                                        if (msgParent == NULL)
                                            TRACE_I(text);
                                        else
                                        {
                                            SalMessageBox(msgParent, text,
                                                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                                        }
                                        errorPos1 = (int)(var - varText - 2);
                                        errorPos2 = (int)(s - varText + 1);
                                        return FALSE;
                                    }
                                }
                                else
                                    value = "";
                                break;
                            }
                            entry++;
                        }
                        if (entry->Name == NULL)
                        {
                            char buf[MAX_PATH]; // only shown
                            if (varLen >= MAX_PATH)
                                varLen = MAX_PATH - 1;
                            memcpy(buf, var, varLen);
                            buf[varLen] = 0;
                            SalU8TrimIncompleteTail(buf); // the typed name cut at a whole letter (feature 185)
                            char text[MAX_PATH + 200];
                            _snprintf_s(text, _TRUNCATE, LoadStrU8(IDS_EXP_VARNOTFOUND), buf); // the typed name is UTF-8 (feature 127)
                            SalU8TrimIncompleteTail(text);
                            if (msgParent == NULL)
                                TRACE_I(text);
                            else
                            {
                                SalMessageBox(msgParent, text,
                                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                            }
                            errorPos1 = (int)(var - varText - 2);
                            errorPos2 = (int)(s - varText + 1);
                            return FALSE;
                        }
                        s++;
                        break;
                    }
                }

                case '[':
                {
                    const char* var = s + 1;
                    while (*s != ']' && *s != 0)
                        s++;
                    if (*s == 0)
                    {
                        const char* text = LoadStrU8(IDS_EXP_UNMATCHEDBRACKET);
                        if (msgParent == NULL)
                            TRACE_I(text);
                        else
                        {
                            SalMessageBox(msgParent, text,
                                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                        }
                        errorPos1 = (int)(var - varText - 2);
                        errorPos2 = (int)(s - varText);
                        return FALSE;
                    }
                    else
                    {
                        if (!validateOnly)
                        {
                            int varLen = (int)(s - var);
                            char envVar[MAX_PATH];
                            // feature 185: a name that long is not looked up cut (another variable) -
                            // it is not found; the message shows it cut at a whole letter
                            char envVarShown[MAX_PATH];
                            int shownLen = varLen >= MAX_PATH ? MAX_PATH - 1 : varLen;
                            memcpy(envVarShown, var, shownLen);
                            envVarShown[shownLen] = 0;
                            SalU8TrimIncompleteTail(envVarShown);
                            if (varLen >= MAX_PATH)
                                varLen = 0;
                            memcpy(envVar, var, varLen);
                            envVar[varLen] = 0;
                            // feature 071: wide read, so a value outside the ANSI code
                            // page survives ($[ENV] is documented for the User Menu and
                            // the Command Shell arguments); same return contract
                            DWORD res = SalGetEnvVarU8(envVar, NULL, 0); // the size with the terminator
                            if (res != 0)
                            {
                                if (!envValue.Copy("", (size_t)res))
                                {
                                    TRACE_E(LOW_MEMORY);
                                    errorPos1 = (int)(var - varText);
                                    errorPos2 = (int)(s - varText);
                                    return FALSE;
                                }
                                DWORD len = SalGetEnvVarU8(envVar, envValue.Get(), (DWORD)envValue.Size());
                                if (len == 0 || len >= (DWORD)envValue.Size()) // empty or removed; grown meanwhile: nothing was stored
                                    res = 0;
                            }
                            if (res == 0)
                            {
                                char text[MAX_PATH + 100];
                                // the typed name is UTF-8, so is the template (feature 127)
                                _snprintf_s(text, _TRUNCATE, LoadStrU8(IDS_EXP_ENVVARNOTFOUND), envVarShown);
                                SalU8TrimIncompleteTail(text);
                                if (msgParent == NULL)
                                    TRACE_I(text);
                                else
                                {
                                    if (!ignoreEnvVarNotFoundOrTooLong)
                                    {
                                        MSGBOXEX_PARAMS params;
                                        memset(&params, 0, sizeof(params));
                                        params.HParent = msgParent;
                                        params.Flags = MSGBOXEX_OKCANCEL | MB_ICONEXCLAMATION | MSGBOXEX_SILENT;
                                        params.Caption = LoadStrU8(IDS_ERRORTITLE);
                                        params.Text = text;
                                        char aliasBtnNames[100];
                                        /* serves the export_mnu.py script that generates salmenu.mnu for Translator
   let the message box buttons handle hotkey collisions by pretending it is a menu
MENU_TEMPLATE_ITEM MsgBoxButtons[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_BUTTON_IGNORE
  {MNTT_PE, 0
};
*/
                                        sprintf(aliasBtnNames, "%d\t%s", DIALOG_OK, LoadStrU8(IDS_BUTTON_IGNORE));
                                        params.AliasBtnNames = aliasBtnNames;
                                        if (SalMessageBoxEx(&params) == DIALOG_CANCEL)
                                        {
                                            errorPos1 = (int)(var - varText);
                                            errorPos2 = (int)(s - varText);
                                            return FALSE;
                                        }
                                    }
                                }
                                envValue.Free();
                            }
                            value = envValue.Text();
                        }
                        s++;
                        break;
                    }
                }

                default:
                {
                    const char* text = LoadStrU8(IDS_EXP_UNEXPECTEDCHAR);
                    if (msgParent == NULL)
                        TRACE_I(text);
                    else
                    {
                        SalMessageBox(msgParent, text,
                                      LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    }
                    errorPos1 = (int)(s - varText);
                    errorPos2 = (int)(s - varText + 1);
                    return FALSE;
                }
                }

                if (!validateOnly)
                {
                    int len = (int)strlen(value);
                    // ':N'/':max' widths are displayed characters, not bytes: values are
                    // UTF-8 (feature 063, contract C4); ASCII keeps width == len so
                    // ASCII-only output stays byte-identical
                    int width = SalIsASCII(value, len) ? len : SalU8CharCount(value, len);
                    if (detectMax)
                    {
                        if (currentMaxVarIndex < maxVarWidthsCount)
                        {
                            if (maxVarWidths[currentMaxVarIndex] < width)
                                maxVarWidths[currentMaxVarIndex] = width;
                            currentMaxVarIndex++;
                        }
                        else
                            TRACE_E("Buffer maxVarWidths is small");
                    }
                    if (buffer != NULL)
                    {
                        int copyBytes = len;
                        int padSpaces = 0;
                        if (valueOutLen > 0)
                        {
                            if (valueOutLen >= width)
                                padSpaces = valueOutLen - width;
                            else
                            {
                                // truncate after 'valueOutLen' characters, never inside a
                                // multi-byte sequence
                                const char* cut = value;
                                int chars = 0;
                                while (chars < valueOutLen)
                                {
                                    cut = SalU8Next(cut);
                                    chars++;
                                }
                                copyBytes = (int)(cut - value);
                            }
                        }
                        // varPlacements stays in BYTES - its consumers (info line
                        // sub-texts) index this byte buffer directly
                        // feature 229: a value inserted into the User Menu's batch file - '%' escaped,
                        // a value it cannot hold unchanged reported (salbatchtext.h)
                        int valueBytes = batchPercentRepeat > 1 ? SalBatchEscapedLen(value, copyBytes, batchPercentRepeat) : copyBytes;
                        if (batchRefused != NULL &&
                            SalBatchValueRefused(value, copyBytes, SalBatchInsideQuotes(buffer, (int)(out - buffer))))
                        {
                            *batchRefused = TRUE;
                        }
                        int totalLen = valueBytes + padSpaces;
                        if (out + totalLen + 1 <= outEnd) // it must still be possible to null-terminate it
                        {
                            if (varPlacementIndex < varPlacementIndexCount)
                            {
                                varPlacements[varPlacementIndex] = MAKELPARAM(out - buffer, totalLen);
                                varPlacementIndex++;
                            }
                            else
                            {
                                if (varPlacements != NULL)
                                    TRACE_E("Buffer varPlacements is small");
                            }
                            if (batchPercentRepeat > 1)
                                SalBatchCopyEscaped(out, value, copyBytes, batchPercentRepeat);
                            else
                                memcpy(out, value, copyBytes);
                            if (padSpaces > 0)
                                memset(out + valueBytes, ' ', padSpaces);
                            out += totalLen;
                        }
                        else
                        {
                            const char* text = LoadStrU8(IDS_EXP_SMALLBUFFER);
                            if (msgParent == NULL)
                                TRACE_I(text);
                            else
                            {
                                SalMessageBox(msgParent, text,
                                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                            }
                            errorPos1 = (int)(s - varText);
                            errorPos2 = (int)(s - varText);
                            return FALSE;
                        }
                    }
                }
            }
            else
            {
                const char* text = LoadStrU8(IDS_EXP_TRAILINGDOLLAR);
                if (msgParent == NULL)
                    TRACE_I(text);
                else
                {
                    SalMessageBox(msgParent, text,
                                  LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                }
                errorPos1 = (int)(s - varText - 1);
                errorPos2 = (int)(s - varText);
                return FALSE;
            }
        }
        else
        {
            if (!validateOnly && buffer != NULL)
            {
                if (out + 2 <= outEnd)
                    *out++ = *s; // it must still be possible to null-terminate it
                else
                {
                    const char* text = LoadStrU8(IDS_EXP_SMALLBUFFER);
                    if (msgParent == NULL)
                        TRACE_I(text);
                    else
                    {
                        SalMessageBox(msgParent, text,
                                      LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    }
                    errorPos1 = (int)(s - varText);
                    errorPos2 = (int)(s - varText + 1);
                    return FALSE;
                }
            }
            s++;
        }
    }
    if (!validateOnly && buffer != NULL)
    {
        if (out < outEnd)
            *out = 0;
        else
        {
            const char* text = LoadStrU8(IDS_EXP_SMALLBUFFER);
            if (msgParent == NULL)
                TRACE_I(text);
            else
            {
                SalMessageBox(msgParent, text,
                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
            errorPos1 = (int)(s - varText);
            errorPos2 = (int)(s - varText);
            return FALSE;
        }
    }
    if (varPlacementsCount != NULL)
        *varPlacementsCount = varPlacementIndex;
    return TRUE;
}

BOOL ValidateVarString(HWND msgParent, const char* varText, int& errorPos1, int& errorPos2,
                       const CSalamanderVarStrEntry* variables)
{
    return DoExpandVarString(msgParent, varText, TRUE, errorPos1, errorPos2, NULL, 0, variables, NULL,
                             NULL, NULL, FALSE, NULL, 0, TRUE);
}

BOOL ExpandVarString(HWND msgParent, const char* varText, char* buffer, int bufferLen,
                     const CSalamanderVarStrEntry* variables, void* param,
                     BOOL ignoreEnvVarNotFoundOrTooLong, DWORD* varPlacements,
                     int* varPlacementsCount, BOOL detectMaxVarWidths, int* maxVarWidths,
                     int maxVarWidthsCount, int batchPercentRepeat, BOOL* batchRefused)
{
    int errorPos1, errorPos2;
    return DoExpandVarString(msgParent, varText, FALSE, errorPos1, errorPos2, buffer,
                             bufferLen, variables, param,
                             varPlacements, varPlacementsCount,
                             detectMaxVarWidths, maxVarWidths, maxVarWidthsCount,
                             ignoreEnvVarNotFoundOrTooLong, batchPercentRepeat, batchRefused);
}

// ****************************************************************************

CQuadWord MyGetDiskFreeSpace(const char* path, CQuadWord* total)
{
    CALL_STACK_MESSAGE2("MyGetDiskFreeSpace(%s, )", path);
    CQuadWord ret = CQuadWord(-1, -1);
    if (total != NULL)
        *total = CQuadWord(-1, -1);
    ULARGE_INTEGER availBytes, totalBytes, freeBytes;
    CSalHeapString ourPathBuf; // feature 525: the whole path
    if (!ourPathBuf.Copy(path, 1))
    {
        TRACE_E(LOW_MEMORY);
        return ret;
    }
    char* ourPath = ourPathBuf.Get();
    SalPathAddBackslash(ourPath, ourPathBuf.Size());
    BOOL gotFree = SalGetDiskFreeSpaceExU8(ourPath, &availBytes, &totalBytes, &freeBytes);
    if (!gotFree && SalU8ToW(ourPath, -1, NULL, 0) == 0)
    { // feature 520 (review 1): not UTF-8 - an older plug-in's code-page path (the service
      // GetDiskFreeSpace), read as before so that its per-user quota value is kept
#pragma warning(suppress : 4995) // code-page call: the plug-in service GetDiskFreeSpace may get code-page text from an older plug-in; plugin-ansi-services-interface-decision
        gotFree = GetDiskFreeSpaceExA(ourPath, &availBytes, &totalBytes, &freeBytes);
    }
    if (gotFree)
    {
        ret.Value = (unsigned __int64)availBytes /*freeBytes*/.QuadPart; // I used availBytes instead of freeBytes because a user Jan Kobr <jan.kobr@pvk.cz> reported that we were showing 35GB instead of 2GB of free space (it was a Novell network disk with quotas under XP)
        if (total != NULL)
            total->Value = (unsigned __int64)totalBytes.QuadPart;
    }
    if (ret == CQuadWord(-1, -1))
    {
        DWORD a, b, c, d;
        if (MyGetDiskFreeSpace(path, &a, &b, &c, &d))
        {
            ret = CQuadWord(a, 0) * CQuadWord(b, 0) * CQuadWord(c, 0);
            if (total != NULL)
                *total = CQuadWord(a, 0) * CQuadWord(b, 0) * CQuadWord(d, 0);
        }
        else
            ret = CQuadWord(-1, -1); // error, do not display it
    }
    return ret;
}

UINT GetDriveTypeForDriveLetterPath(const char* path)
{
    char root[4] = " :\\";
    root[0] = path[0];
    return SalGetDriveTypeU8(root);
}

BOOL IsUNCPath(const char* path)
{
    const char* server = NULL;
    if (path[0] == '\\' && path[1] == '\\' && path[2] != '?')
        server = path + 2;
    else if (_strnicmp(path, "\\\\?\\UNC\\", 8) == 0)
        server = path + 8;
    if (server != NULL)
    {
        const char* share = strchr(server, '\\');
        if (share != NULL && *(share + 1) != 0)
        {
            const char* end = strchr(share + 1, '\\');
            if (end == NULL)
                end = share + strlen(share);
            if (SalUNCRootFitsU8(path, end))
                return TRUE; // above this limit it would no longer be a UNC root path (+1 for the trailing backslash)
        }
    }
    return FALSE;
}

BOOL IsUNCRootPath(const char* path)
{
    if (path[0] == '\\' && path[1] == '\\' && path[2] != '?' &&
        (path[2] != '.' || path[3] != '\\' || path[4] == 0 || path[5] != ':')) // not paths like "\\.\C:\"
    {
        const char* s = path + 2;
        while (*s != 0 && *s != '\\')
            s++;
        if (*s == '\\')
            s++;
        while (*s != 0 && *s != '\\')
            s++;
        if (*s == '\\')
            s++;
        return *s == 0;
    }
    return FALSE;
}

BOOL ResolveSubsts(char* resPath, int resPathSize)
{
    BOOL ret = TRUE;
    int cycle = 0;
    while ((resPath[0] >= 'a' && resPath[0] <= 'z' || resPath[0] >= 'A' && resPath[0] <= 'Z') &&
           resPath[1] == ':')
    {
        if (cycle++ == 50)
        {
            TRACE_E("ResolveSubsts(): infinite loop found!");
            ret = FALSE;
            break;
        }
        CSalMaxPathBuffer tgt; // feature 525: any path the caller's buffer holds
        if (tgt == NULL)
        {
            TRACE_E(LOW_MEMORY);
            ret = FALSE; // the path stays as it is (Windows resolves the subst itself)
            break;
        }
        BOOL tgtTooLong = FALSE;
        if (GetSubstInformation(LowerCase[resPath[0]] - 'a', tgt, min(resPathSize, tgt.Size()), &tgtTooLong) && tgt[0] != '\\' /* mapped network disks handled elsewhere */)
        {
            if (!SalPathAppend(tgt, resPath + 2, min(resPathSize, tgt.Size())))
            {
                TRACE_E("ResolveSubsts(): too long path!");
                ret = FALSE;
                break;
            }
            if (tgt[0] != 0 && tgt[1] == ':' && tgt[2] == 0) // "C:" -> "C:\\"
            {
                tgt[2] = '\\';
                tgt[3] = 0;
            }
            lstrcpyn(resPath, tgt, resPathSize);
        }
        else
        {
            if (tgtTooLong) // feature 301: the subst target does not fit the buffer - the path
            {               // stays as it is (Windows resolves the subst itself), never a cut or '?' path
                TRACE_E("ResolveSubsts(): too long subst target!");
                ret = FALSE;
            }
            break;
        }
    }
    return ret;
}

void ResolveLocalPathWithReparsePoints(char* resPath, const char* path, BOOL* cutResPathIsPossible,
                                       BOOL* rootOrCurReparsePointSet, char* rootOrCurReparsePoint,
                                       char* junctionOrSymlinkTgt, int* linkType, char* netPath,
                                       int resPathSize, int linkInfoSize)
{
    // feature 525: the walk works on the whole path - 'path' was cut at MAX_PATH bytes here, a mount
    // point beyond the cut was not seen and the volume of an ancestor was the answer; only a result
    // that does not fit the caller's buffer is replaced (see the end), never cut
    CSalMaxPathBuffer curPath;
    CSalMaxPathBuffer repPointPath;
    CSalMaxPathBuffer repPointShown;
    if (curPath == NULL || repPointPath == NULL || repPointShown == NULL || (int)strlen(path) >= curPath.Size() - 1)
    {
        TRACE_E("ResolveLocalPathWithReparsePoints(): low memory or too long path");
        resPath[0] = 0; // no volume call succeeds for it: the caller cannot tell the volume
        *cutResPathIsPossible = FALSE;
        return;
    }
    BOOL cutPossible = TRUE;
    strcpy(curPath, path);
    ResolveSubsts(curPath, curPath.Size());
    if (!SalPathAddBackslash(curPath, curPath.Size()))
        TRACE_E("ResolveLocalPathWithReparsePoints(): too long path");
    else
    {
        if (strlen(curPath) > 3)
        {
            int allowedDepth = 50;
            BOOL firstRepPoint = TRUE;
            while (GetCurrentLocalReparsePoint(curPath, repPointPath, NULL, repPointPath.Size()))
            {
                if (rootOrCurReparsePointSet != NULL && !*rootOrCurReparsePointSet && rootOrCurReparsePoint != NULL)
                {
                    GetRootPath(curPath, path, curPath.Size());
                    ResolveSubsts(curPath, curPath.Size());
                    GetRootPath(repPointShown, path, repPointShown.Size());
                    if (strlen(curPath) < strlen(repPointPath)) // if the path to the current reparse point is longer than the path obtained by resolving the subst, we must append this part of the path after the subst root
                    {
                        if (_strnicmp(curPath, repPointPath, strlen(curPath)) == 0) // always true
                        {
                            if (!SalPathAppend(repPointShown, repPointPath + strlen(curPath), repPointShown.Size()))
                            {
                                TRACE_E("ResolveLocalPathWithReparsePoints(): unexpected situation: too long path for substed path");
                                strcpy(repPointShown, repPointPath);
                            }
                            else
                                SalPathAddBackslash(repPointShown, repPointShown.Size());
                        }
                        else
                        {
                            TRACE_E("ResolveLocalPathWithReparsePoints(): unexpected prefix of resolved path");
                            strcpy(repPointShown, repPointPath);
                        }
                    }
                    if ((int)strlen(repPointShown) < linkInfoSize)
                        strcpy(rootOrCurReparsePoint, repPointShown);
                    else
                    {
                        TRACE_E("ResolveLocalPathWithReparsePoints(): the reparse point does not fit the buffer, its root is returned");
                        GetRootPath(rootOrCurReparsePoint, path, linkInfoSize);
                    }
                    *rootOrCurReparsePointSet = TRUE;
                }
                strcpy(curPath, repPointPath);
                if (!SalPathAddBackslash(curPath, curPath.Size()))
                    TRACE_E("ResolveLocalPathWithReparsePoints(): too long path");
                int repPointType;
                BOOL getRepPointDestRes = GetReparsePointDestination(repPointPath, repPointPath, repPointPath.Size(), &repPointType, TRUE);
                if (getRepPointDestRes && (repPointType == 2 /* JUNCTION POINT */ || repPointType == 3 /* SYMBOLIC LINK */))
                {
                    if (firstRepPoint)
                    {
                        BOOL tgtFits = junctionOrSymlinkTgt == NULL || (int)strlen(repPointPath) < linkInfoSize;
                        if (junctionOrSymlinkTgt != NULL)
                            strcpy(junctionOrSymlinkTgt, tgtFits ? repPointPath.Get() : ""); // never a cut target
                        if (linkType != NULL)
                            *linkType = tgtFits ? repPointType : 0 /* UNKNOWN */;
                    }
                    ResolveSubsts(repPointPath, repPointPath.Size());
                }
                firstRepPoint = FALSE;
                UINT drvType = getRepPointDestRes && repPointPath[0] != 0 && repPointPath[1] == ':' ? GetDriveTypeForDriveLetterPath(repPointPath) : DRIVE_UNKNOWN;
                if (getRepPointDestRes && (IsUNCPath(repPointPath) || drvType == DRIVE_REMOTE)) // symlink to a UNC or mapped network path (available since Vista)
                {                                                                               // it only makes sense to look for reparse points on fixed disks, so stop here (network paths are a problem because their reparse points will return "local paths" (C:\...), which, if used on this machine (instead of the remote one they come from), it will lead to nonsensical results)
                    if (netPath != NULL)
                    {
                        if ((int)strlen(repPointPath) < resPathSize)
                            strcpy(netPath, repPointPath);
                        else
                            GetRootPath(netPath, repPointPath, resPathSize); // still the same share
                    }
                    GetRootPath(curPath, repPointPath, curPath.Size());
                    break;
                }
                if (!getRepPointDestRes || repPointPath[0] == 0 || repPointPath[1] != ':')
                { // unknown reparse point or volume mount point; in any case do not traverse it, let the system try + the path must not be shortened or it may refer to another volume
                    *cutResPathIsPossible = FALSE;
                    cutPossible = FALSE;
                    break;
                }
                if (allowedDepth-- == 0) // looks like an endless loop
                {
                    strcpy(curPath, path); // let the system handle it on its own
                    ResolveSubsts(curPath, curPath.Size());
                    if (!SalPathAddBackslash(curPath, curPath.Size()))
                        TRACE_E("ResolveLocalPathWithReparsePoints(): too long path");
                    if (rootOrCurReparsePointSet != NULL)
                        *rootOrCurReparsePointSet = FALSE;
                    if (junctionOrSymlinkTgt != NULL)
                        *junctionOrSymlinkTgt = 0;
                    if (linkType != NULL)
                        *linkType = 0 /* UNKNOWN */;
                    break;
                }
                strcpy(curPath, repPointPath);
                if (!SalPathAddBackslash(curPath, curPath.Size()))
                {
                    TRACE_E("ResolveLocalPathWithReparsePoints(): too long path");
                    break;
                }
                if (drvType != DRIVE_FIXED)
                    break; // reparse points only make sense to look for on fixed disks
            }
        }
    }
    if ((int)strlen(curPath) < resPathSize)
        strcpy(resPath, curPath);
    else
    {
        if (cutPossible)
            GetRootPath(resPath, curPath, resPathSize); // no mount point on the resolved path: its root is on the same volume
        else
        {
            TRACE_E("ResolveLocalPathWithReparsePoints(): the mount point does not fit the buffer");
            resPath[0] = 0; // the volume cannot be told (its ancestor is on another one)
        }
    }
}

// feature 069 (F-P1-12): the free-space twin of GetVolumeInformationU8 - the
// ANSI call cannot address a volume mounted into a directory whose path is not
// ASCII, and the shortening walk below calls this once per candidate path.
static BOOL GetDiskFreeSpaceU8(const char* u8Root, LPDWORD sectorsPerCluster,
                               LPDWORD bytesPerSector, LPDWORD freeClusters,
                               LPDWORD totalClusters)
{
    if (CSalAnswering::Get() != NULL)
        return SalGetDiskFreeSpaceU8(u8Root, sectorsPerCluster, bytesPerSector, freeClusters, totalClusters);
    WCHAR* rootW = SalFolderToWAlloc(u8Root); // feature 525: any length
    if (rootW != NULL)
    {
        BOOL ret = GetDiskFreeSpaceW(rootW, sectorsPerCluster, bytesPerSector,
                                     freeClusters, totalClusters);
        DWORD err = GetLastError();
        free(rootW);
        SetLastError(err);
        return ret;
    }
    // not convertible (transitional): keep the legacy call
#pragma warning(suppress : 4995) // code-page call: the plug-in service SalGetDiskFreeSpace may get code-page text from an older plug-in; plugin-ansi-services-interface-decision
    return GetDiskFreeSpace(u8Root, sectorsPerCluster, bytesPerSector,
                            freeClusters, totalClusters);
}

BOOL MyGetDiskFreeSpace(const char* path, LPDWORD lpSectorsPerCluster,
                        LPDWORD lpBytesPerSector, LPDWORD lpNumberOfFreeClusters,
                        LPDWORD lpTotalNumberOfClusters)
{
    CALL_STACK_MESSAGE2("MyGetDiskFreeSpace(%s, , , , )", path);
    CSalMaxPathBuffer ourPath;
    CSalMaxPathBuffer resPath;
    if (ourPath == NULL || resPath == NULL || (int)strlen(path) >= resPath.Size())
    {
        TRACE_E("MyGetDiskFreeSpace(): low memory or too long path");
        return FALSE;
    }
    strcpy(resPath, path);
    ResolveSubsts(resPath, resPath.Size());
    GetRootPath(ourPath, resPath, ourPath.Size());
    if (!IsUNCPath(ourPath) && SalGetDriveTypeU8(ourPath) == DRIVE_FIXED) // reparse points only make sense to look for on fixed disks
    {                                                                // gradually try shortening the path; on a mounted directory it can return the mounted disk parameters
        // if it is not a root path, try traversing the reparse points as well
        BOOL cutPathIsPossible = TRUE;
        ResolveLocalPathWithReparsePoints(ourPath, path, &cutPathIsPossible, NULL, NULL, NULL, NULL, NULL, ourPath.Size());

        while (!GetDiskFreeSpaceU8(ourPath, lpSectorsPerCluster, lpBytesPerSector,
                                   lpNumberOfFreeClusters, lpTotalNumberOfClusters))
        {
            if (!cutPathIsPossible || !CutDirectory(ourPath))
                return FALSE; // we must not cut it or even the root did not succeed; abort with error
            SalPathAddBackslash(ourPath, ourPath.Size());
        }
        return TRUE;
    }
    else
    {
        return GetDiskFreeSpaceU8(ourPath, lpSectorsPerCluster, lpBytesPerSector,
                                  lpNumberOfFreeClusters, lpTotalNumberOfClusters);
    }
}

// feature 069 (F-P1-12): the ANSI GetVolumeInformation fails outright on a UNC
// path whose share name is outside the code page, and on a volume mounted into
// a directory whose path is not ASCII - the caller then has no file-system
// name, no label, no flags and no maximum component length at all.  The wide
// call takes the UTF-8 path; the strings come back as UTF-8, which is what the
// consumers already expect (dialogs3.cpp draws them through SalSetWindowTextU8,
// menu3.cpp through SalU8ToWAlloc).
static BOOL GetVolumeInformationU8(const char* u8Root,
                                   char* volName, DWORD volNameSize,
                                   LPDWORD serial, LPDWORD maxComponent, LPDWORD fsFlags,
                                   char* fsName, DWORD fsNameSize)
{
    if (CSalAnswering::Get() != NULL)
        return SalGetVolumeInformationU8(u8Root, volName, volNameSize, serial, maxComponent, fsFlags, fsName, fsNameSize);
    WCHAR* rootW = SalFolderToWAlloc(u8Root); // feature 525: any length
    if (rootW == NULL)
    { // not convertible (transitional): keep the legacy call
#pragma warning(suppress : 4995) // code-page call: the plug-in service SalGetVolumeInformation may get code-page text from an older plug-in; plugin-ansi-services-interface-decision
        return GetVolumeInformation(u8Root, volName, volNameSize, serial,
                                    maxComponent, fsFlags, fsName, fsNameSize);
    }
    WCHAR volW[MAX_PATH];
    WCHAR fsW[MAX_PATH];
    BOOL ret = GetVolumeInformationW(rootW,
                                     volName != NULL ? volW : NULL,
                                     volName != NULL ? _countof(volW) : 0,
                                     serial, maxComponent, fsFlags,
                                     fsName != NULL ? fsW : NULL,
                                     fsName != NULL ? _countof(fsW) : 0);
    DWORD err = GetLastError();
    free(rootW);
    if (!ret)
    {
        SetLastError(err);
        return FALSE;
    }
    // an unconvertible label is emptied rather than left indeterminate
    if (volName != NULL && volNameSize > 0 && SalWToU8(volW, -1, volName, volNameSize) == 0)
        volName[0] = 0;
    if (fsName != NULL && fsNameSize > 0 && SalWToU8(fsW, -1, fsName, fsNameSize) == 0)
        fsName[0] = 0;
    return TRUE;
}

BOOL MyGetVolumeInformation(const char* path, char* rootOrCurReparsePoint, char* junctionOrSymlinkTgt, int* linkType,
                            LPTSTR lpVolumeNameBuffer, DWORD nVolumeNameSize, LPDWORD lpVolumeSerialNumber,
                            LPDWORD lpMaximumComponentLength, LPDWORD lpFileSystemFlags,
                            LPTSTR lpFileSystemNameBuffer, DWORD nFileSystemNameSize, int linkInfoSize)
{
    CSalMaxPathBuffer ourPath;
    BOOL ret = TRUE;
    if (junctionOrSymlinkTgt != NULL)
        *junctionOrSymlinkTgt = 0;
    if (linkType != NULL)
        *linkType = 0;
    CSalMaxPathBuffer resPath;
    if (ourPath == NULL || resPath == NULL || (int)strlen(path) >= resPath.Size())
    {
        TRACE_E("MyGetVolumeInformation(): low memory or too long path");
        if (rootOrCurReparsePoint != NULL)
            GetRootPath(rootOrCurReparsePoint, path, linkInfoSize);
        return FALSE;
    }
    strcpy(resPath, path);
    ResolveSubsts(resPath, resPath.Size());
    GetRootPath(ourPath, resPath, ourPath.Size());
    if (!IsUNCPath(ourPath) && SalGetDriveTypeU8(ourPath) == DRIVE_FIXED) // reparse points only make sense to look for on fixed disks
    {                                                                // gradually try shortening the path; on a mounted directory it can return the mounted disk parameters
        // if it is not a root path, try traversing the reparse points as well
        BOOL rootOrCurReparsePointSet = FALSE;
        BOOL cutPathIsPossible = TRUE;
        ResolveLocalPathWithReparsePoints(ourPath, path, &cutPathIsPossible, &rootOrCurReparsePointSet,
                                          rootOrCurReparsePoint, junctionOrSymlinkTgt, linkType, NULL,
                                          ourPath.Size(), linkInfoSize);

        while (!GetVolumeInformationU8(ourPath, lpVolumeNameBuffer, nVolumeNameSize,
                                      lpVolumeSerialNumber, lpMaximumComponentLength,
                                      lpFileSystemFlags, lpFileSystemNameBuffer,
                                      nFileSystemNameSize))
        {
            if (!cutPathIsPossible || !CutDirectory(ourPath))
            {
                ret = FALSE; // we must not cut it or even the root did not succeed; abort with error
                break;
            }
            SalPathAddBackslash(ourPath, ourPath.Size());
        }
        if (!rootOrCurReparsePointSet && rootOrCurReparsePoint != NULL)
        { // ourPath is ResolveSubsts(path) or a shortened version of ResolveSubsts(path)
            GetRootPath(resPath, path, resPath.Size());
            ResolveSubsts(resPath, resPath.Size());
            GetRootPath(rootOrCurReparsePoint, path, linkInfoSize);
            if (strlen(resPath) < strlen(ourPath)) // if the path we return volume info for is longer than the path obtained by resolving the subst, we must append this part of the path after the subst root
            {
                if (_strnicmp(resPath, ourPath, strlen(resPath)) == 0) // always true
                {
                    // a path that does not fit the caller's buffer: the root stays there (feature 525:
                    // never a cut path)
                    if (!SalPathAppend(rootOrCurReparsePoint, ourPath + strlen(resPath), linkInfoSize))
                        TRACE_E("MyGetVolumeInformation(): too long path for the caller's buffer");
                    else
                        SalPathAddBackslash(rootOrCurReparsePoint, linkInfoSize);
                }
                else
                {
                    TRACE_E("MyGetVolumeInformation(): unexpected prefix of resolved path");
                    if ((int)strlen(ourPath) < linkInfoSize)
                        strcpy(rootOrCurReparsePoint, ourPath);
                }
            }
            int l = (int)strlen(rootOrCurReparsePoint);
            if (l > 3 && rootOrCurReparsePoint[l - 1] == '\\')
                rootOrCurReparsePoint[l - 1] = 0; // remove the trailing backslash except for "c:\"
        }
    }
    else
    {
        ret = GetVolumeInformationU8(ourPath, lpVolumeNameBuffer, nVolumeNameSize,
                                     lpVolumeSerialNumber, lpMaximumComponentLength,
                                     lpFileSystemFlags, lpFileSystemNameBuffer,
                                     nFileSystemNameSize);
        if (rootOrCurReparsePoint != NULL)
        {
            GetRootPath(rootOrCurReparsePoint, path, linkInfoSize);
            int l = (int)strlen(rootOrCurReparsePoint);
            if (l > 3 && rootOrCurReparsePoint[l - 1] == '\\')
                rootOrCurReparsePoint[l - 1] = 0; // remove the trailing backslash except for "c:\"
        }
    }
    return ret;
}

// Structure for FSCTL_SET_REPARSE_POINT, FSCTL_GET_REPARSE_POINT, and
// FSCTL_DELETE_REPARSE_POINT.
// This version of the reparse data buffer is only for Microsoft tags.

struct TMN_REPARSE_DATA_BUFFER
{
    DWORD ReparseTag;
    WORD ReparseDataLength;
    WORD Reserved;
    WORD SubstituteNameOffset;
    WORD SubstituteNameLength;
    WORD PrintNameOffset;
    WORD PrintNameLength;
    WCHAR PathBuffer[1];
};

#define FSCTL_GET_REPARSE_POINT CTL_CODE(FILE_DEVICE_FILE_SYSTEM, 42, METHOD_BUFFERED, FILE_ANY_ACCESS) // REPARSE_DATA_BUFFER
#define IO_REPARSE_TAG_SYMLINK (0xA000000CL)

BOOL GetReparsePointDestination(const char* repPointDir, char* repPointDstBuf, DWORD repPointDstBufSize,
                                int* repPointType, BOOL makeRelPathAbs)
{
    if (CSalAnswering::Get() != NULL) // feature 559
    {
        struct CDestination
        {
            BOOL Ok;
            int Type;
            std::string Text;
        };
        CDestination found = {};
        const int size = repPointDstBuf != NULL ? repPointDstBufSize : 0;
        const BOOL onlyType = makeRelPathAbs;
        if (CSalAnswering::Path<CDestination>({}, &found, repPointDir, [size, onlyType](const char* path)
                                              {
                CDestination r = {};
                std::vector<char> text((size_t)max(size, 0) + 1);
                r.Ok = GetReparsePointDestination(path, size > 0 ? text.data() : NULL, size, &r.Type, onlyType);
                r.Text = text.data();
                return r; }))
        {
            if (repPointType != NULL)
                *repPointType = found.Type;
            if (found.Ok && size > 0)
                strcpy_s(repPointDstBuf, size, found.Text.c_str());
            return found.Ok;
        }
    }
    if (repPointType != NULL)
        *repPointType = 0 /* UNKNOWN */;

    // if the path ends with a space/dot we must append '\\', otherwise GetFileAttributes
    // and CreateFile will trim spaces/dots and operate on a different path
    const char* repPointDirCrFile = repPointDir;
    CSalHeapString repPointDirCrFileCopy;
    MakeCopyWithBackslashIfNeeded(repPointDirCrFile, repPointDirCrFileCopy);

    // feature 062 (contract C1): the path is UTF-8 (feature 004) - convert once and
    // call the wide APIs; the ANSI variants reinterpreted non-ASCII paths through the
    // code page, so reparse points on such paths were never detected
    // feature 197: any length - a path past the former 3 * MAX_PATH units failed here, and the
    // delete took the link for a plain directory (the files of its target were deleted); from
    // MAX_PATH units on in the \\?\ form (which keeps a trailing space or dot)
    // feature 526: code-page text only for a path that is not UTF-8, never on low memory
    WCHAR* repPointDirW = SalLegacyToWAlloc(repPointDirCrFile);
    if (repPointDirW != NULL && wcslen(repPointDirW) >= MAX_PATH)
    {
        free(repPointDirW);
        repPointDirW = SalPathToWExtAlloc(repPointDir);
    }
    if (repPointDirW == NULL)
        return FALSE;
    struct CFreeW
    {
        WCHAR* P;
        ~CFreeW() { free(P); }
    } repPointDirWFree = {repPointDirW};

    DWORD attrs = GetFileAttributesW(repPointDirW);
    if (attrs == 0xffffffff || (attrs & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
    {
        //    TRACE_I("GetReparsePointDestination(): Reparse point not found: " << repPointDir);
        return FALSE;
    }

    HANDLE file = HANDLES_Q(CreateFileW(repPointDirW, 0 /*GENERIC_READ*/, 0, 0, OPEN_EXISTING,
                                        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL));
    if (file == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        TRACE_E("GetReparsePointDestination(): Unable to open reparse point: " << repPointDir << ", error: " << err);
        return FALSE;
    }
    DWORD dummy;
    char buf[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
    TMN_REPARSE_DATA_BUFFER* juncData = (TMN_REPARSE_DATA_BUFFER*)buf;
    if (DeviceIoControl(file, FSCTL_GET_REPARSE_POINT, NULL, 0, juncData,
                        MAXIMUM_REPARSE_DATA_BUFFER_SIZE, &dummy, NULL) == 0 ||
        juncData->ReparseTag != IO_REPARSE_TAG_MOUNT_POINT &&
            juncData->ReparseTag != IO_REPARSE_TAG_SYMLINK)
    {
        HANDLES(CloseHandle(file));
        TRACE_E("GetReparsePointDestination(): Unable to get data of reparse point: " << repPointDir);
        return FALSE;
    }
    HANDLES(CloseHandle(file));

    // feature 197 (review): the names whole - they were cut at 999 units (a link to a deeper target
    // opened a cut path); the reparse data holds at most MAXIMUM_REPARSE_DATA_BUFFER_SIZE bytes
    const int nameUnits = MAXIMUM_REPARSE_DATA_BUFFER_SIZE / sizeof(WCHAR) + 1;
    WCHAR* names = (WCHAR*)malloc(3 * nameUnits * sizeof(WCHAR));
    if (names == NULL)
        return FALSE;
    struct CFreeNames
    {
        WCHAR* P;
        ~CFreeNames() { free(P); }
    } namesFree = {names};
    WCHAR* substName = names;
    WCHAR* printName = names + nameUnits;
    int myType = 0;
    if (juncData->ReparseTag == IO_REPARSE_TAG_MOUNT_POINT)
    {
        lstrcpynW(substName, (WCHAR*)((char*)juncData->PathBuffer + juncData->SubstituteNameOffset),
                  min(juncData->SubstituteNameLength / sizeof(WCHAR) + 1, nameUnits));
        lstrcpynW(printName, (WCHAR*)((char*)juncData->PathBuffer + juncData->PrintNameOffset),
                  min(juncData->PrintNameLength / sizeof(WCHAR) + 1, nameUnits));
        myType = _wcsnicmp(substName, L"\\??\\Volume", 10) == 0 ? 1 /* MOUNT POINT */ : 2 /* JUNCTION POINT */;
    }
    else
    {
        if (juncData->ReparseTag == IO_REPARSE_TAG_SYMLINK)
        {
            lstrcpynW(substName, (WCHAR*)((char*)juncData->PathBuffer + 4 /* ULONG Flags */ + juncData->SubstituteNameOffset),
                      min(juncData->SubstituteNameLength / sizeof(WCHAR) + 1, nameUnits));
            lstrcpynW(printName, (WCHAR*)((char*)juncData->PathBuffer + 4 /* ULONG Flags */ + juncData->PrintNameOffset),
                      min(juncData->PrintNameLength / sizeof(WCHAR) + 1, nameUnits));
            myType = 3 /* SYMBOLIC LINK */;
        }
        else
        {
            TRACE_E("GetReparsePointDestination(): Unknown type of reparse point: " << repPointDir);
            return FALSE;
        }
    }
    if (repPointType != NULL)
        *repPointType = myType;
    if (repPointDstBuf != NULL)
    {
        // feature 219: a name in the Win32 long form ("\\?\C:\x", "\\?\UNC\srv\share") or the NT
        // form ("\??\C:\x", "\??\UNC\...") is the path it names (salreparse.h) - the panel refused
        // "\\?\C:\x" (a symbolic link made with such a target: Go to Shortcut Target said "The path
        // specified is invalid")
        WCHAR* s = SalReparseNameAsPath(printName);
        if (*s == 0)
        {
            s = SalReparseNameAsPath(substName);
            if (s == substName && _wcsnicmp(s, L"\\??\\", 4) == 0)
                s = substName + 4; // skip "\\??\\" in substName (another form - as before)
        }
        if (myType == 2 /* JUNCTION POINT */ && (*s == 0 || *(s + 1) != L':' || *(s + 2) != L'\\'))
        {
            TRACE_E("GetReparsePointDestination(): Unexpected format of junction point (relative path): " << repPointDir);
            return FALSE;
        }
        WCHAR* symlinkAbsPath = names + 2 * nameUnits; // feature 197: whole, as the names (was WCHAR[1000])
        if (makeRelPathAbs && myType == 3 /* SYMBOLIC LINK */ &&
            !(*s != 0 && *(s + 1) == L':' && *(s + 2) == L'\\' || *s == L'\\' && *(s + 1) == L'\\'))
        { // the symlink is relative; try converting it to an absolute path
            if (repPointDir[0] == 0 || repPointDir[1] != ':')
            {
                TRACE_E("GetReparsePointDestination(): Unexpected format of symbolic link name (it is not a local path): " << repPointDir);
                return FALSE;
            }
            symlinkAbsPath[0] = (WCHAR)(unsigned char)repPointDir[0]; // a bit of a hack (we rely on a fact that 'a-zA-Z' convert to Unicode 1:1)
            symlinkAbsPath[1] = L':';
            if (*s == L'\\')
                lstrcpynW(symlinkAbsPath + 2, s, nameUnits - 2);
            else
            {
                // feature 062 (contract C1): the base path is UTF-8 (feature 526: SalLegacyToW)
                if (SalLegacyToW(repPointDir + 2, -1, symlinkAbsPath + 2, nameUnits - 2) == 0)
                {
                    TRACE_E("GetReparsePointDestination(): unable to convert the path: " << repPointDir);
                    return FALSE;
                }
                symlinkAbsPath[nameUnits - 1] = 0;
                int len = lstrlenW(symlinkAbsPath);
                if (symlinkAbsPath[len - 1] == L'\\')
                    symlinkAbsPath[len - 1] = 0;
                WCHAR* lastComp = wcsrchr(symlinkAbsPath, L'\\');
                if (lastComp == NULL)
                {
                    TRACE_E("GetReparsePointDestination(): Unexpected format of symbolic link name (it does not contain backslash): " << repPointDir);
                    return FALSE;
                }
                lstrcpynW(lastComp + 1, s, (int)(nameUnits - ((lastComp + 1) - symlinkAbsPath)));
            }
            s = symlinkAbsPath;
        }
        if (myType == 3 /* SYMBOLIC LINK */ && *s != 0 && *(s + 1) == L':' && *(s + 2) == L'\\')
            SalRemovePointsFromPath(s + 3);
        // feature 062 (contract C1): the destination continues into UTF-8 consumers
        // (panel paths, path comparisons) - the former CP_ACP conversion produced
        // bytes those consumers could never match
        // feature 197 (review): the UTF-8 form or nothing - the code-page fallback for a destination
        // that did not fit handed code-page bytes to UTF-8 consumers (WTF-8 converts any string)
        if (SalWToU8(s, -1, repPointDstBuf, repPointDstBufSize) == 0)
        {
            TRACE_I("GetReparsePointDestination(): the destination does not fit the buffer: " << repPointDir);
            if (repPointDstBufSize > 0)
                repPointDstBuf[0] = 0;
            return FALSE;
        }
        if (repPointDstBufSize > 0)
            repPointDstBuf[repPointDstBufSize - 1] = 0;
    }
    return TRUE;
}

BOOL GetReparsePointTag(const char* path, DWORD* tag)
{
    if (tag != NULL)
        *tag = 0;
    if (CSalAnswering::Get() != NULL) // feature 559
    {
        const DWORD failed = INVALID_FILE_ATTRIBUTES;
        DWORD found;
        if (CSalAnswering::Path<DWORD>(failed, &found, path, [](const char* path)
                                       { DWORD r; return GetReparsePointTag(path, &r) ? r : INVALID_FILE_ATTRIBUTES; }))
        {
            if (found != failed && tag != NULL)
                *tag = found;
            return found != failed;
        }
    }
    WCHAR* w = SalPathToWExtAlloc(path); // any length; the \\?\ form keeps a trailing space or dot
    if (w == NULL)
        return FALSE;
    size_t len = wcslen(w);
    while (len > 7 && w[len - 1] == L'\\') // "\\?\C:\" stays; "x\" would open what the link points at
        w[--len] = 0;
    HANDLE h = HANDLES_Q(CreateFileW(w, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                     NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL));
    free(w);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    FILE_ATTRIBUTE_TAG_INFO info;
    BOOL ok = GetFileInformationByHandleEx(h, FileAttributeTagInfo, &info, sizeof(info));
    HANDLES(CloseHandle(h));
    if (!ok)
        return FALSE;
    if (tag != NULL)
        *tag = (info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? info.ReparseTag : 0;
    return TRUE;
}

BOOL DeleteAsDirLink(const char* path)
{
    int repPointType;
    if (GetReparsePointDestination(path, NULL, 0, &repPointType, TRUE))
        return TRUE; // a volume mount point, a junction, a symbolic link
    DWORD tag = 0;
    BOOL tagRead = GetReparsePointTag(path, &tag);
    return SalDeleteAsDirLinkDecision(FALSE, tagRead, tag); // salreparse.h: fail closed
}

BOOL GetCurrentLocalReparsePoint(const char* path, char* currentReparsePoint, BOOL* error, int currentReparsePointSize)
{
    BOOL ret = TRUE;
    // feature 525: the walk works on the whole path (it was cut at MAX_PATH bytes)
    CSalMaxPathBuffer curPath;
    CSalMaxPathBuffer repPointPath;
    if (curPath == NULL || repPointPath == NULL || (int)strlen(path) >= curPath.Size() - 1)
    {
        TRACE_E("GetCurrentLocalReparsePoint(): too long path");
        if (error != NULL)
            *error = TRUE;
        ret = FALSE;
    }
    else
    {
        strcpy(curPath, path);
        SalPathAddBackslash(curPath, curPath.Size());
        // walk through reparse points from the beginning of the path to the end or to the first symlink leading to a network path
        char* end = (char*)SkipRoot(curPath) + 1; // curPath always ends with a backslash
        char* lastRepPointEnd = NULL;
        while (1)
        {
            end = strchr(end, '\\');
            if (end == NULL)
                break; // that was the last component of the path, stop here
            end++;
            char backup = *end;
            *end = 0;
            if (GetReparsePointDestination(curPath, repPointPath, repPointPath.Size(), NULL, TRUE))
            {
                lastRepPointEnd = end;
                if (IsUNCPath(repPointPath) ||
                    repPointPath[0] != 0 && repPointPath[1] == ':' &&
                        GetDriveTypeForDriveLetterPath(repPointPath) == DRIVE_REMOTE) // symlink to a UNC or mapped network path (available since Vista)
                {
                    break;
                }
            }
            *end = backup;
        }
        if (lastRepPointEnd != NULL)
        {
            *lastRepPointEnd = 0;
            if ((int)strlen(curPath) < currentReparsePointSize)
                strcpy(currentReparsePoint, curPath);
            else
            {
                TRACE_E("GetCurrentLocalReparsePoint(): the reparse point does not fit the buffer");
                if (error != NULL)
                    *error = TRUE;
                ret = FALSE;
            }
        }
        else
            ret = FALSE; // no reparse point found
    }
    if (!ret)
        GetRootPath(currentReparsePoint, path, currentReparsePointSize);
    return ret;
}

// feature 062 (contract C1): GetDriveType for a UTF-8 path (feature 004); the ANSI
// variant reinterpreted UTF-8 through the code page, so every non-ASCII path came
// back DRIVE_NO_ROOT_DIR and the Recycle Bin was silently lost for it (DEL showed
// the direct-delete confirmation and deleted permanently, like SHIFT+DEL)
static UINT DriveTypeU8OrCodePage(const char* u8Path)
{
    UINT found;
    if (CSalAnswering::Path<UINT>(DRIVE_UNKNOWN, &found, u8Path, DriveTypeU8OrCodePage)) // feature 559
        return found;
    WCHAR* wPath = SalFolderToWAlloc(u8Path); // feature 525: any length
    if (wPath == NULL && SalU8ToW(u8Path, -1, NULL, 0) == 0)
        wPath = SalLegacyToWAlloc(u8Path); // not UTF-8: code-page text (feature 526: never on low memory)
    if (wPath == NULL)
        return DRIVE_UNKNOWN;
    UINT type = GetDriveTypeW(wPath);
    free(wPath);
    return type;
}

UINT MyGetDriveType(const char* path)
{
    CSalMaxPathBuffer ourPath;
    CSalMaxPathBuffer resPath;
    if (ourPath == NULL || resPath == NULL || (int)strlen(path) >= resPath.Size())
    { // classified by the root (as feature 062 did for every path of MAX_PATH bytes or more; feature
        // 525: those are walked whole now)
        char root[SAL_ROOT_PATH_SIZE];
        GetRootPath(root, path, _countof(root));
        return DriveTypeU8OrCodePage(root);
    }
    strcpy(resPath, path);
    ResolveSubsts(resPath, resPath.Size());
    GetRootPath(ourPath, resPath, ourPath.Size());
    UINT ret = DRIVE_UNKNOWN;
    if (!IsUNCPath(ourPath))
    {
        UINT drvType = DriveTypeU8OrCodePage(ourPath);
        if (drvType == DRIVE_FIXED) // reparse points only make sense to look for on fixed disks
        {                           // gradually try shortening the path; on a mounted directory it can return the mounted disk parameters
            // if it is not a root path, try traversing the reparse points as well
            BOOL cutPathIsPossible = TRUE;
            ResolveLocalPathWithReparsePoints(ourPath, path, &cutPathIsPossible, NULL, NULL, NULL, NULL, NULL, ourPath.Size());
            if (ourPath[0] == 0) // low memory in the resolver: classified by the root
                GetRootPath(ourPath, resPath, ourPath.Size());

            while ((ret = DriveTypeU8OrCodePage(ourPath)) == DRIVE_UNKNOWN)
            { // NOTE: differs from MyGetVolumeInformation because GetDriveType returns success for any path (not just root + mounted volume)
                if (!cutPathIsPossible || !CutDirectory(ourPath))
                    break; // we must not cut it or even the root did not succeed; end with error
                SalPathAddBackslash(ourPath, ourPath.Size());
            }
        }
        else
            ret = drvType;
    }
    else
        ret = DriveTypeU8OrCodePage(ourPath);
    return ret;
}

//****************************************************************************
//
// GetSubstInformation
//

// feature 301: the device text of 'driveNum' read whole (the first string of the answer); in
// 'stackBuf' (MAX_PATH units) when it fits, else in a heap buffer - the caller frees a result
// other than 'stackBuf' (QueryDosDeviceFree); NULL when the letter has no device or memory ran
// out.  A subst target may pass MAX_PATH units (DefineDosDeviceW takes it, measured 359), so the
// heap buffer grows on ERROR_INSUFFICIENT_BUFFER; the common answer needs no allocation (it is
// also read by the bug report).
static WCHAR* QueryDosDeviceWholeW(BYTE driveNum, WCHAR* stackBuf)
{
    WCHAR deviceNameW[3] = {(WCHAR)(driveNum + 'A'), L':', 0};
    if (QueryDosDeviceW(deviceNameW, stackBuf, MAX_PATH) != 0)
    {
        stackBuf[MAX_PATH - 1] = 0; // (the answer is double-terminated; the first string is used)
        return stackBuf;
    }
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
        return NULL;
    DWORD size = 2 * MAX_PATH;
    while (size <= 0x10000)
    {
        WCHAR* buf = (WCHAR*)malloc(size * sizeof(WCHAR));
        if (buf == NULL)
            return NULL;
        if (QueryDosDeviceW(deviceNameW, buf, size) != 0)
        {
            buf[size - 1] = 0;
            return buf;
        }
        DWORD err = GetLastError();
        free(buf);
        if (err != ERROR_INSUFFICIENT_BUFFER)
            return NULL;
        size *= 2;
    }
    return NULL;
}

static void QueryDosDeviceFree(WCHAR* target, WCHAR* stackBuf)
{
    if (target != stackBuf)
        free(target);
}

BOOL MyQueryDosDevice(BYTE driveNum, char* target, int maxTarget)
{
    // feature 069 (F-P1-13): the ANSI QueryDosDevice returned the subst target
    // in the code page, and ResolveSubsts splices it in front of the UTF-8
    // remainder of the path - a path in neither encoding.  The delete
    // confirmation for a reparse point on such a drive then could not tell it
    // was a link at all (GetFileAttributesW found nothing), so it offered to
    // delete a "directory" and left deleteLink FALSE.
    // feature 301: 069 kept the ANSI call as the fallback for a text over MAX_PATH bytes of
    // UTF-8 - the same '?' target for a long folder; now the wide text is read whole and a text
    // that does not fit 'maxTarget' is refused, never cut and never asked in the code page
    if (target != NULL && maxTarget > 0)
        target[0] = 0;
    if (target == NULL || maxTarget <= 0)
        return FALSE;
    WCHAR stackBuf[MAX_PATH];
    WCHAR* targetW = QueryDosDeviceWholeW(driveNum, stackBuf);
    if (targetW == NULL)
        return FALSE;
    int need = SalWToU8(targetW, -1, NULL, 0);
    BOOL ok = need > 0 && need <= maxTarget && SalWToU8(targetW, -1, target, maxTarget) == need;
    if (!ok)
        target[0] = 0;
    QueryDosDeviceFree(targetW, stackBuf);
    return ok;
}

BOOL GetSubstInformation(BYTE driveNum, char* path, int pathMax, BOOL* tooLong)
{
    if (tooLong != NULL)
        *tooLong = FALSE;
    //  A (floppy)                          \Device\Floppy0
    //  C (fixed disk)                      \Device\HarddiskVolume1
    //  D (fixed disk)                      \Device\HarddiskVolume2
    //  U -> V:                             \??\V:
    //  V (mapped \\drak\share)           \Device\LanmanRedirector\;V:00000000000fdf1\drak\share
    //  W -> \\drak\share:                  \??\UNC\drak\share
    //  X -> D:                             \??\D:
    //  Y -> C:\Windows                     \??\C:\Windows
    // feature 301: the device text read whole and parsed by SalSubstTargetToPathU8 (was a
    // MAX_PATH copy of a possibly code-page text, then lstrcpyn at 'pathMax' - a cut path)
    WCHAR stackBuf[MAX_PATH];
    WCHAR* targetW = QueryDosDeviceWholeW(driveNum, stackBuf);
    if (targetW == NULL)
        return FALSE;
    int res;
    if (path != NULL)
        res = SalSubstTargetToPathU8(targetW, path, pathMax);
    else
    { // only "is it a subst drive?": a buffer that holds any answer
        int size = SalWToU8(targetW, -1, NULL, 0) + 2;
        char* scratch = size > 2 ? (char*)malloc(size) : NULL;
        res = scratch != NULL ? SalSubstTargetToPathU8(targetW, scratch, size) : SAL_SUBST_NONE;
        free(scratch);
    }
    QueryDosDeviceFree(targetW, stackBuf);
    if (res == SAL_SUBST_TOO_LONG && tooLong != NULL)
        *tooLong = TRUE;
    return res == SAL_SUBST_OK;
}

BOOL GetSubstPathVolume(const char* path, char* mountPoint, int mountPointMax,
                        char* volumeName, int volumeNameMax)
{
    if (path == NULL || !((path[0] >= 'a' && path[0] <= 'z') || (path[0] >= 'A' && path[0] <= 'Z')) ||
        path[1] != ':')
    {
        return FALSE;
    }
    WCHAR stackBuf[MAX_PATH];
    WCHAR* targetW = QueryDosDeviceWholeW((BYTE)(LowerCase[path[0]] - 'a'), stackBuf);
    if (targetW == NULL)
        return FALSE;
    BOOL ret = FALSE;
    // only the "\??\X:..." form: a subst to UNC has no volume name, a subst onto another subst
    // drive would need the walk again (both left to the caller's existing "cannot tell")
    WCHAR* restW = SalU8ToWAlloc(path + 2);
    if (wcsncmp(targetW, L"\\??\\", 4) == 0 &&
        ((targetW[4] >= L'a' && targetW[4] <= L'z') || (targetW[4] >= L'A' && targetW[4] <= L'Z')) &&
        targetW[5] == L':' && restW != NULL)
    {
        // the whole wide path: "\\?\" (a long one needs it) + the subst target + '\' + the rest of
        // 'path' + '\' - on the heap, sized from the parts (never cut)
        const WCHAR* tgt = targetW + 4;
        size_t tgtLen = wcslen(tgt);
        const WCHAR* rest = restW;
        if (tgtLen > 0 && tgt[tgtLen - 1] == L'\\' && rest[0] == L'\\')
            rest++; // "\??\D:\" (DefineDosDeviceW keeps the backslash) + "\a": one '\'
        size_t restLen = wcslen(rest);
        // review 2 of 301 (S1): only a path ResolveSubsts cannot resolve (its UTF-8 form, as
        // ResolveSubsts would build it, does not fit SAL_MAX_PATH_UTF8, feature 525) - a resolvable one is the caller's
        // own walk, whose answer stands (e.g. a symbolic link to a share is not this volume)
        int tgtU8 = SalWToU8(tgt, -1, NULL, 0);
        int restU8 = SalWToU8(rest, -1, NULL, 0);
        BOOL resolvable = tgtU8 > 0 && restU8 > 0 && (tgtU8 - 1) + 1 + (restU8 - 1) < SAL_MAX_PATH_UTF8;
        size_t size = 4 + tgtLen + 1 + restLen + 1 + 1;
        WCHAR* full = !resolvable ? (WCHAR*)malloc(size * sizeof(WCHAR)) : NULL;
        WCHAR* volPath = !resolvable ? (WCHAR*)malloc(size * sizeof(WCHAR)) : NULL;
        WCHAR volNameW[MAX_PATH];
        if (full != NULL && volPath != NULL)
        {
            WCHAR* s = full + 4; // the prefix slot, used below when the path is long
            wcscpy(s, tgt);
            size_t l = tgtLen;
            if (l > 0 && s[l - 1] != L'\\' && rest[0] != L'\\')
                s[l++] = L'\\';
            wcscpy(s + l, rest);
            l += restLen;
            if (l > 0 && s[l - 1] != L'\\')
                s[l++] = L'\\';
            s[l] = 0;
            if (l >= MAX_PATH)
            {
                memcpy(full, L"\\\\?\\", 4 * sizeof(WCHAR));
                s = full;
            }
            ret = GetVolumePathNameW(s, volPath, (DWORD)size) &&
                  GetVolumeNameForVolumeMountPointW(volPath, volNameW, _countof(volNameW));
        }
        if (ret)
        {
            ret = FALSE;
            const WCHAR* mp = volPath;
            if (wcsncmp(mp, L"\\\\?\\", 4) == 0 && mp[4] != 0 && mp[5] == L':') // "\\?\C:\" -> "C:\" (the core's mount point form)
                mp += 4;
            int needMp = SalWToU8(mp, -1, NULL, 0);
            int needVol = SalWToU8(volNameW, -1, NULL, 0);
            ret = needMp > 0 && needVol > 0 &&
                  (mountPoint == NULL || needMp <= mountPointMax) &&
                  (volumeName == NULL || needVol <= volumeNameMax);
            if (ret && mountPoint != NULL)
                SalWToU8(mp, -1, mountPoint, mountPointMax);
            if (ret && volumeName != NULL)
                SalWToU8(volNameW, -1, volumeName, volumeNameMax);
        }
        free(volPath);
        free(full);
    }
    free(restW);
    QueryDosDeviceFree(targetW, stackBuf);
    return ret;
}

//****************************************************************************
//
// GetMessagePos
//

void GetMessagePos(POINT& p)
{
    DWORD w = GetMessagePos();
    p.x = ((int)(short)LOWORD(w));
    p.y = ((int)(short)HIWORD(w));
}

//
// ****************************************************************************
// AlterFileName
//  - changes the format of the file name (letter casing)
//
//   tgtName - buffer for the result (at least as large as filename)
//
//   filename - input file name
//   filenameLen - length of the filename string; if it is -1, the function determines it itself
//                 optimization for CFilesWindow::RefreshListBox(), which
//                 calls this function extensively; in random cases -1 is sufficient
//
//   format - 1 - capitalized words
//            2 - all lowercase letters
//            3 - all uppercase letters
//            4 - unchanged
//            5 - if it is a DOS name (8.3) -> capitalized words
//            6 - file lowercase, directory uppercase
//            7 - capitalized name and lowercase extension
//
//   change - 0 - change both the name and the extension
//            1 - change only the name (possible only with format == 1, 2, 3, 4)
//            2 - change only the extension (possible only with format == 1, 2, 3, 4)
//
//   dir    - is it a directory?

void AlterFileName(char* tgtName, char* filename, int filenameLen, int format, int change, BOOL dir)
{
    // j.r. I disabled the macro because AlterFileName is called heavily from RefreshListBox()
    CALL_STACK_MESSAGE_NONE
    // feature 169: whole UTF-8 characters, the name keeps its byte length (salaltername.h) - the
    // code page's byte tables folded the bytes of a UTF-8 letter one by one (Change Case renamed
    // to an invalid or a different name)
    SalAlterFileNameU8(tgtName, filename, filenameLen, format, change, dir);
}

// ****************************************************************************

void RestoreApp(HWND mainWnd, HWND dlgWnd)
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    EnableWindow(mainWnd, FALSE); // because of the task list (Alt+TAB)
    if (Configuration.StatusArea)
        ShowWindow(mainWnd, SW_SHOW);
    ShowWindow(mainWnd, SW_RESTORE); // activate minimized wnd
    SetActiveWindow(dlgWnd);
    PostMessage(mainWnd, WM_NCACTIVATE, FALSE, 0);
}

// ****************************************************************************

void MinimizeApp(HWND mainWnd)
{
    ShowWindow(mainWnd, SW_MINIMIZE);
    if (Configuration.StatusArea)
        ShowWindow(mainWnd, SW_HIDE);
    EnableWindow(mainWnd, TRUE); // because of the task list (Alt+TAB)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
}

// ****************************************************************************
BOOL CheckOnlyOneInstance(const CCommandLineParams* cmdLineParams, const CCommandLinePanelPaths* paths)
{
    // :-) a small gift for the transition to the text config :-))))
    // load even if ForceOnlyOneInstance == TRUE
    LoadSaveToRegistryMutex.Enter();
    HKEY salamander;
    if (SALAMANDER_ROOT_REG != NULL &&
        OpenKey(SalCfgBaseKey(), SALAMANDER_ROOT_REG, salamander))
    {
        HKEY actKey;
        if (OpenKey(salamander, SALAMANDER_CONFIG_REG, actKey))
        {
            GetValue(actKey, CONFIG_ONLYONEINSTANCE_REG, REG_DWORD,
                     &Configuration.OnlyOneInstance, sizeof(DWORD));
            CloseKey(actKey);
        }
        CloseKey(salamander);
    }
    LoadSaveToRegistryMutex.Leave();

    if (Configuration.ForceOnlyOneInstance || Configuration.OnlyOneInstance)
    {
        // feature 524: a running copy that cannot take a long -L/-R/-A path is not asked; this start
        // tells the user and ends (opening another folder instead would be wrong)
        BOOL refused = FALSE;
        if (TaskList.ActivateRunningInstance(cmdLineParams, paths, &refused))
            return TRUE;
        if (refused)
        {
            SalMessageBox(NULL, LoadStrU8(IDS_TOOLONGPATH), SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONEXCLAMATION);
            return TRUE;
        }
    }
    return FALSE;
}
/*
BOOL CheckOnlyOneInstance(const char *leftPath, const char *rightPath, const char *activePath, BYTE activatePanel)
{
  // :-) a small gift for the transition to the text config :-))))
  // load even if ForceOnlyOneInstance == TRUE
  LoadSaveToRegistryMutex.Enter();
  HKEY salamander;
  if (SALAMANDER_ROOT_REG != NULL &&
      OpenKey(SalCfgBaseKey(), SALAMANDER_ROOT_REG, salamander))
  {
    HKEY actKey;
    if (OpenKey(salamander, SALAMANDER_CONFIG_REG, actKey))
    {
      GetValue(actKey, CONFIG_ONLYONEINSTANCE_REG, REG_DWORD,
               &Configuration.OnlyOneInstance, sizeof(DWORD));
      CloseKey(actKey);
    }
    CloseKey(salamander);
  }
  LoadSaveToRegistryMutex.Leave();

  if (Configuration.ForceOnlyOneInstance || Configuration.OnlyOneInstance)
  {
    HWND wnd;
    int c = 100;   // wait up to five seconds to find the predecessor (it may not have opened the main window yet)
    while (c--)
    {
      wnd = FindWindow(CMAINWINDOW_CLASSNAME, NULL);
      if (wnd == NULL && !FirstLocalInstance_252b1_or_later) 
        Sleep(50);
      else 
        break; // professional optimization since 2.52 -- why loop 100 times ;-)
    }
    if (wnd != NULL)  // we have a predecessor
    {
      // allow the use of SetForegroundWindow, otherwise Salamander will not be able to bring itself to the front
      DWORD otherSalPID;
      GetWindowThreadProcessId(wnd, &otherSalPID);
      AllowSetForegroundWindow(otherSalPID);

      PostMessage(wnd, WM_USER_SHOWWINDOW, 0, 0);

      // allocate shared space in pagefile.sys
      HANDLE fm = HANDLES(CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, // FIXME_X64 are we passing x86/x64 incompatible data?
                                            sizeof(CSetPathsParams), NULL));
      if (fm != NULL)
      {
        int c = -1;
        CSetPathsParams *params = (CSetPathsParams*)HANDLES(MapViewOfFile(fm, FILE_MAP_WRITE, 0, 0, 0)); // FIXME_X64 are we passing x86/x64 incompatible data?
        if (params != NULL)
        {
          ZeroMemory(params, sizeof(CSetPathsParams));
          lstrcpyn(params->LeftPath, leftPath, MAX_PATH);
          lstrcpyn(params->RightPath, rightPath, MAX_PATH - 1); // Salamander older than 2.52 could crash on a path of length MAX_PATH - 1

          // unfortunately when receiving mapped memory we cannot determine its size to the byte (only with page-size granularity)
          // so we use a "trick" -- append a signature after the structure; if it is there, it is very likely our data
          // and the receiver can keep reading
          params->MagicSignature1 = 0x07f2ab13;
          params->MagicSignature2 = 0x471e0901;
          params->StructVersion = 1;
          lstrcpyn(params->ActivePath, activePath, MAX_PATH);
          params->ActivatePanel = activatePanel;

          // let the old process read the memory and change directories
          c = 51;  // give it 5 seconds
          while (--c)
          {
            PostMessage(wnd, WM_USER_SETPATHS, (WPARAM)GetCurrentProcessId(), (LPARAM)fm);
            Sleep(100);
            if (params->Received)
            {
              c = -1;
              break;
            }
          }

          // then we wrap it up
          HANDLES(UnmapViewOfFile(params));
        }
        HANDLES(CloseHandle(fm));
        if (c == 0)
        {
          TRACE_I("Target process is not responding.");
          return SalMessageBox(NULL, LoadStr(IDS_SALAMANDBUSY), LoadStr(IDS_QUESTION),
                               MB_YESNOCANCEL | MB_ICONQUESTION) != IDYES;
        }
      }
      return TRUE;
    }
  }
  return FALSE;
}
*/
// ****************************************************************************

void DrawSplitLine(HWND HWindow, int newDragSplitX, int oldDragSplitX, RECT client)
{
    if (DragFullWindows)
        return;

    RECT wr;
    POINT p;
    p.x = 0;
    p.y = 0;
    ClientToScreen(HWindow, &p);
    GetWindowRect(HWindow, &wr);
    int xOffset = wr.left - p.x;
    int yOffset = wr.top - p.y;

    HDC dc = HANDLES(GetWindowDC(HWindow));
    SetViewportOrgEx(dc, -xOffset, -yOffset, &p);

    HBRUSH oldBrush = (HBRUSH)SelectObject(dc, HDitherBrush);
    HPEN oldPen = (HPEN)SelectObject(dc, GetStockObject(NULL_PEN));
    int oldROP = SetROP2(dc, R2_XORPEN); // we will AND

    int splitThick = MainWindow->GetSplitBarWidth() + 1;
    client.bottom++;
    int l0 = client.left + newDragSplitX;
    int r0 = client.left + newDragSplitX + splitThick;
    if (newDragSplitX == -1)
        r0 = l0 = -1;
    if (oldDragSplitX != -1) // compute the stripe for invalidation
    {
        int l1 = client.left + oldDragSplitX;
        int r1 = client.left + oldDragSplitX + splitThick;
        if (l1 >= l0 && l1 < r0)
        {
            int tmp = l1;
            l1 = r0 - 1;
            r0 = tmp + 1;
        }
        if (r1 > l0 && r1 <= r0)
        {
            int tmp = r1;
            r1 = l0 + 1;
            l0 = tmp - 1;
        }
        if (l1 <= r1)
        {
            Rectangle(dc, l1, client.top, r1, client.bottom);
        }
    }
    if (l0 != -1 || r0 != -1)
        Rectangle(dc, l0, client.top, r0, client.bottom);

    SetROP2(dc, oldROP);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    HANDLES(ReleaseDC(HWindow, dc));
}

// ****************************************************************************

BOOL CreateKey(HKEY hKey, const char* name, HKEY& createdKey)
{
    return RegistryWorkerThread.CreateKey(hKey, name, createdKey);
}

// ****************************************************************************

BOOL SetValue(HKEY hKey, const char* name, DWORD type, const void* data, DWORD dataSize)
{
    return RegistryWorkerThread.SetValue(hKey, name, type, data, dataSize);
}

// ****************************************************************************

BOOL OpenKey(HKEY hKey, const char* name, HKEY& openedKey)
{
    return RegistryWorkerThread.OpenKey(hKey, name, openedKey);
}

// ****************************************************************************

void CloseKey(HKEY hKey)
{
    RegistryWorkerThread.CloseKey(hKey);
}

// ****************************************************************************

BOOL DeleteKey(HKEY hKey, const char* name)
{
    return RegistryWorkerThread.DeleteKey(hKey, name);
}

// ****************************************************************************

BOOL DeleteValue(HKEY hKey, const char* name)
{
    return RegistryWorkerThread.DeleteValue(hKey, name);
}

// ****************************************************************************

BOOL GetValue(HKEY hKey, const char* name, DWORD type, void* buffer, DWORD bufferSize)
{
    return RegistryWorkerThread.GetValue(hKey, name, type, buffer, bufferSize);
}

BOOL GetValue2(HKEY hKey, const char* name, DWORD type1, DWORD type2, DWORD* returnedType, void* buffer, DWORD bufferSize)
{
    return RegistryWorkerThread.GetValue2(hKey, name, type1, type2, returnedType, buffer, bufferSize);
}

// ****************************************************************************

BOOL GetSize(HKEY hKey, const char* name, DWORD type, DWORD& bufferSize)
{
    return RegistryWorkerThread.GetSize(hKey, name, type, bufferSize);
}

// ****************************************************************************

BOOL ClearKey(HKEY key)
{
    return RegistryWorkerThread.ClearKey(key);
}

// ****************************************************************************

BOOL LoadRGB(HKEY hKey, const char* name, COLORREF& color)
{
    char buf[50];
    DWORD returnedType;
    // for backward compatibility (up to reg:\HKEY_CURRENT_USER\Software\Altap\Altap Salamander 2.53 beta 1 (DB 33) inclusive) we can load both
    // the representation as a string and the more efficient binary one
    if (GetValue2(hKey, name, REG_SZ, REG_DWORD, &returnedType, buf, 50))
    {
        if (returnedType == REG_SZ)
        {
            BOOL end;
            char *s, *st;
            BYTE c[3];
            c[0] = c[1] = c[2] = 0;
            s = st = buf;
            int i;
            for (i = 0; i < 3; i++)
            {
                while (*s != 0 && *s != ',')
                    s++;
                end = (*s == 0);
                *s = 0;
                c[i] = (BYTE)(DWORD)atoi(st);
                if (end)
                    break;
                st = ++s;
            }
            color = RGB(c[0], c[1], c[2]);
        }
        else
        {
            color = (*(DWORD*)buf) & 0x00ffffff;
        }
        return TRUE;
    }
    return FALSE;
}

// ****************************************************************************

BOOL SaveRGB(HKEY hKey, const char* name, COLORREF color)
{
    //  char buf[50];
    //  sprintf(buf, "%d, %d, %d", GetRValue(color), GetGValue(color), GetBValue(color));
    //  return SetValue(hKey, name, REG_SZ, buf, strlen(buf) + 1);
    DWORD clr = color & 0x00ffffff; // discard the "alpha" channel
    return SetValue(hKey, name, REG_DWORD, &clr, 4);
}

// ****************************************************************************

BOOL LoadRGBF(HKEY hKey, const char* name, SALCOLOR& color)
{
    char buf[50];
    DWORD returnedType;
    // for backward compatibility (up to reg:\HKEY_CURRENT_USER\Software\Altap\Altap Salamander 2.53 beta 1 (DB 33) inclusive) we can load both
    // the representation as a string and the more efficient binary one
    if (GetValue2(hKey, name, REG_SZ, REG_DWORD, &returnedType, buf, 50))
    {
        if (returnedType == REG_SZ)
        {
            BOOL end;
            char *s, *st;
            BYTE c[4];
            c[0] = c[1] = c[2] = c[3] = 0;
            s = st = buf;
            int i;
            for (i = 0; i < 4; i++)
            {
                while (*s != 0 && *s != ',')
                    s++;
                end = (*s == 0);
                *s = 0;
                c[i] = (BYTE)(DWORD)atoi(st);
                if (end)
                    break;
                st = ++s;
            }
            color = RGBF(c[0], c[1], c[2], c[3]);
        }
        else
        {
            color = *(DWORD*)buf;
        }
        return TRUE;
    }
    return FALSE;
}

// ****************************************************************************

BOOL SaveRGBF(HKEY hKey, const char* name, SALCOLOR color)
{
    //  char buf[50];
    //  sprintf(buf, "%d, %d, %d, %d", GetRValue(color), GetGValue(color), GetBValue(color), GetFValue(color));
    //  return SetValue(hKey, name, REG_SZ, buf, strlen(buf) + 1);
    return SetValue(hKey, name, REG_DWORD, &color, 4);
}

// ****************************************************************************

BOOL LoadLogFont(HKEY hKey, const char* name, LOGFONT* logFont)
{
    char buf[200];
    if (logFont != NULL && GetValue(hKey, name, REG_SZ, buf, 200))
    {
        logFont->lfHeight = -10;
        logFont->lfWidth = 0;
        logFont->lfEscapement = 0;
        logFont->lfOrientation = 0;
        logFont->lfWeight = FW_NORMAL;
        logFont->lfItalic = 0;
        logFont->lfUnderline = 0;
        logFont->lfStrikeOut = 0;
        logFont->lfCharSet = UserCharset;
        logFont->lfOutPrecision = OUT_DEFAULT_PRECIS;
        logFont->lfClipPrecision = CLIP_DEFAULT_PRECIS;
        logFont->lfQuality = DEFAULT_QUALITY;
        logFont->lfPitchAndFamily = VARIABLE_PITCH | FF_SWISS;
        strcpy(logFont->lfFaceName, "MS Shell Dlg 2");

        char *s, *st;
        BOOL end;
        st = buf;
        s = buf;
        int i;
        for (i = 0; i < 9; i++)
        {
            while (*s != 0 && *s != ',')
                s++;
            end = (*s == 0);
            *s = 0;

            switch (i)
            {
            case 0: // lfFaceName
            {
                int l = (int)(s - st);
                if (l >= LF_FACESIZE)
                    l = LF_FACESIZE - 1;
                if (l > 0)
                {
                    memmove(logFont->lfFaceName, st, l);
                    logFont->lfFaceName[l] = 0;
                }
                break;
            }
            case 1:
                logFont->lfHeight = atoi(st);
                break;
            case 2:
                logFont->lfWeight = atoi(st);
                break;
            case 3:
                logFont->lfItalic = (BYTE)atoi(st);
                break;
            case 4:
                logFont->lfCharSet = (BYTE)atoi(st);
                break;
            case 5:
                logFont->lfOutPrecision = (BYTE)atoi(st);
                break;
            case 6:
                logFont->lfClipPrecision = (BYTE)atoi(st);
                break;
            case 7:
                logFont->lfQuality = (BYTE)atoi(st);
                break;
            case 8:
                logFont->lfPitchAndFamily = (BYTE)atoi(st);
                break;
            }

            if (end)
                break;
            s++;
            st = s;
        }
        return TRUE;
    }
    else
        return FALSE;
}

// ****************************************************************************

BOOL SaveLogFont(HKEY hKey, const char* name, LOGFONT* logFont)
{
    char buf[200];
    if (logFont != NULL)
    {
        char* s = buf;
        int i;
        for (i = 0; i < 9; i++)
        {
            switch (i)
            {
            case 0:
                strcpy(s, logFont->lfFaceName);
                break;
            case 1:
                itoa(logFont->lfHeight, s, 10);
                break;
            case 2:
                itoa(logFont->lfWeight, s, 10);
                break;
            case 3:
                itoa(logFont->lfItalic, s, 10);
                break;
            case 4:
                itoa(logFont->lfCharSet, s, 10);
                break;
            case 5:
                itoa(logFont->lfOutPrecision, s, 10);
                break;
            case 6:
                itoa(logFont->lfClipPrecision, s, 10);
                break;
            case 7:
                itoa(logFont->lfQuality, s, 10);
                break;
            case 8:
                itoa(logFont->lfPitchAndFamily, s, 10);
                break;
            }
            if (i < 8)
            {
                s += strlen(s);
                *s++ = ',';
                *s = 0;
            }
        }
        return SetValue(hKey, name, REG_SZ, buf, (int)(strlen(buf) + 1));
    }
    else
        return FALSE;
}

// ****************************************************************************

BOOL LoadHistory(HKEY hKey, const char* name, char* history[], int maxCount)
{
    HKEY historyKey;
    int i;
    for (i = 0; i < maxCount; i++)
        if (history[i] != NULL)
        {
            free(history[i]);
            history[i] = NULL;
        }
    if (OpenKey(hKey, name, historyKey))
    {
        char buf[10];
        for (i = 0; i < maxCount; i++)
        {
            itoa(i + 1, buf, 10);
            DWORD bufferSize;
            if (GetSize(historyKey, buf, REG_SZ, bufferSize))
            {
                history[i] = (char*)malloc(bufferSize);
                if (history[i] == NULL)
                {
                    TRACE_E(LOW_MEMORY);
                    break;
                }
                if (!GetValue(historyKey, buf, REG_SZ, history[i], bufferSize))
                { // feature 085: never leave an uninitialised entry behind (every reader strlen()s it)
                    free(history[i]);
                    history[i] = NULL;
                    break;
                }
                // feature 005: entries must be valid UTF-8 (feature 004 contract);
                // drop entries corrupted by older builds that read dialog text
                // back through ANSI APIs (no reliable re-encoding exists)
                if (SalU8ToW(history[i], -1, NULL, 0) == 0)
                {
                    free(history[i]);
                    history[i] = NULL;
                }
            }
        }
        CloseKey(historyKey);
    }
    return TRUE;
}

// ****************************************************************************

BOOL SaveHistory(HKEY hKey, const char* name, char* history[], int maxCount, BOOL onlyClear)
{
    HKEY historyKey;
    if (CreateKey(hKey, name, historyKey))
    {
        ClearKey(historyKey);

        if (!onlyClear) // if the key should not only be cleared, store the values from history
        {
            char buf[10];
            int i;
            for (i = 0; i < maxCount; i++)
            {
                if (history[i] != NULL)
                {
                    itoa(i + 1, buf, 10);
                    SetValue(historyKey, buf, REG_SZ, history[i], (int)strlen(history[i]) + 1);
                }
                else
                    break;
            }
        }
        CloseKey(historyKey);
    }
    return TRUE;
}

// ****************************************************************************

BOOL LoadViewers(HKEY hKey, const char* name, CViewerMasks* viewerMasks)
{
    HKEY viewersKey;
    if (OpenKey(hKey, name, viewersKey))
    {
        HKEY subKey;
        char buf[30];
        strcpy(buf, "1");
        char masks[MAX_PATH];
        // feature 525: whole (a longer program or folder was loaded as empty and saved so); static, not on the
        // heap: main thread, and a list left out for a failed allocation would be saved over the stored one
        static char command[SAL_MAX_PATH_UTF8];
        static char arguments[SAL_MAX_PATH_UTF8];
        static char initDir[SAL_MAX_PATH_UTF8];
        int type;
        int i = 1;
        viewerMasks->DestroyMembers();

        while (OpenKey(viewersKey, buf, subKey))
        {
            // feature 268: an entry without readable masks (or with '|' in them) or type is skipped and
            // the entries after it are loaded - it used to end the list, and the save on exit erased the
            // rest; every path closes the entry's key
            if (GetValue(subKey, VIEWERS_MASKS_REG, REG_SZ, masks, MAX_PATH) &&
                strchr(masks, '|') == NULL &&
                GetValue(subKey, VIEWERS_TYPE_REG, REG_DWORD, &type, sizeof(DWORD)))
            {
                if (!GetValue(subKey, VIEWERS_COMMAND_REG, REG_SZ, command, _countof(command)))
                    *command = 0;
                if (!GetValue(subKey, VIEWERS_ARGUMENTS_REG, REG_SZ, arguments, _countof(arguments)))
                    *arguments = 0;
                if (!GetValue(subKey, VIEWERS_INITDIR_REG, REG_SZ, initDir, _countof(initDir)))
                    *initDir = 0;

                if (Configuration.ConfigVersion < 44) // convert extensions to lowercase
                {
                    char masksAux[MAX_PATH];
                    lstrcpyn(masksAux, masks, MAX_PATH);
                    StrICpy(masks, masksAux);
                }
                CViewerMasksItem* item = new CViewerMasksItem(masks, command, arguments,
                                                              initDir, type, Configuration.ConfigVersion < 6);
                if (item != NULL && item->IsGood())
                {
                    viewerMasks->Add(item);
                    if (!viewerMasks->IsGood())
                    {
                        delete item;
                        viewerMasks->ResetState();
                        CloseKey(subKey);
                        break;
                    }
                }
                else
                {
                    if (item != NULL)
                        delete item;
                    TRACE_E(LOW_MEMORY);
                    CloseKey(subKey);
                    break;
                }
            }
            itoa(++i, buf, 10);
            CloseKey(subKey);
        }
        CloseKey(viewersKey);
    }
    return TRUE;
}

// ****************************************************************************

BOOL SaveViewers(HKEY hKey, const char* name, CViewerMasks* viewerMasks)
{
    HKEY viewersKey;
    if (CreateKey(hKey, name, viewersKey))
    {
        ClearKey(viewersKey);
        HKEY subKey;
        char buf[30];
        int i;
        for (i = 0; i < viewerMasks->Count; i++)
        {
            itoa(i + 1, buf, 10);
            if (CreateKey(viewersKey, buf, subKey))
            {
                SetValue(subKey, VIEWERS_MASKS_REG, REG_SZ, viewerMasks->At(i)->Masks->GetMasksString(), -1);
                if (viewerMasks->At(i)->Command[0] != 0)
                    SetValue(subKey, VIEWERS_COMMAND_REG, REG_SZ, viewerMasks->At(i)->Command, -1);
                if (viewerMasks->At(i)->Arguments[0] != 0)
                    SetValue(subKey, VIEWERS_ARGUMENTS_REG, REG_SZ, viewerMasks->At(i)->Arguments, -1);
                if (viewerMasks->At(i)->InitDir[0] != 0)
                    SetValue(subKey, VIEWERS_INITDIR_REG, REG_SZ, viewerMasks->At(i)->InitDir, -1);
                SetValue(subKey, VIEWERS_TYPE_REG, REG_DWORD,
                         &viewerMasks->At(i)->ViewerType, sizeof(DWORD));
                CloseKey(subKey);
            }
            else
                break;
        }
        CloseKey(viewersKey);
    }
    return TRUE;
}

// ****************************************************************************

BOOL LoadEditors(HKEY hKey, const char* name, CEditorMasks* editorMasks)
{
    HKEY editorKey;
    if (OpenKey(hKey, name, editorKey))
    {
        HKEY subKey;
        char buf[30];
        strcpy(buf, "1");
        char masks[MAX_PATH];
        // feature 525: whole (a longer program or folder was loaded as empty and saved so); static, not on the
        // heap: main thread, and a list left out for a failed allocation would be saved over the stored one
        static char command[SAL_MAX_PATH_UTF8];
        static char arguments[SAL_MAX_PATH_UTF8];
        static char initDir[SAL_MAX_PATH_UTF8];
        int i = 1;
        editorMasks->DestroyMembers();

        while (OpenKey(editorKey, buf, subKey))
        {
            // feature 268: an entry without readable masks is skipped and the entries after it are loaded
            // (it used to end the list); every path closes the entry's key
            if (GetValue(subKey, EDITORS_MASKS_REG, REG_SZ, masks, MAX_PATH))
            {
                if (!GetValue(subKey, EDITORS_COMMAND_REG, REG_SZ, command, _countof(command)))
                    *command = 0;
                if (!GetValue(subKey, EDITORS_ARGUMENTS_REG, REG_SZ, arguments, _countof(arguments)))
                    *arguments = 0;
                if (!GetValue(subKey, EDITORS_INITDIR_REG, REG_SZ, initDir, _countof(initDir)))
                    *initDir = 0;

                if (Configuration.ConfigVersion < 44) // convert extensions to lowercase
                {
                    char masksAux[MAX_PATH];
                    lstrcpyn(masksAux, masks, MAX_PATH);
                    StrICpy(masks, masksAux);
                }
                CEditorMasksItem* item = new CEditorMasksItem(masks, command, arguments, initDir);
                if (item != NULL && item->IsGood())
                {
                    editorMasks->Add(item);
                    if (!editorMasks->IsGood())
                    {
                        delete item;
                        editorMasks->ResetState();
                        CloseKey(subKey);
                        break;
                    }
                }
                else
                {
                    if (item != NULL)
                        delete item;
                    TRACE_E(LOW_MEMORY);
                    CloseKey(subKey);
                    break;
                }
            }
            itoa(++i, buf, 10);
            CloseKey(subKey);
        }
        CloseKey(editorKey);
    }
    return TRUE;
}

// ****************************************************************************

BOOL SaveEditors(HKEY hKey, const char* name, CEditorMasks* editorMasks)
{
    HKEY editorKey;
    if (CreateKey(hKey, name, editorKey))
    {
        ClearKey(editorKey);
        HKEY subKey;
        char buf[30];
        int i;
        for (i = 0; i < editorMasks->Count; i++)
        {
            itoa(i + 1, buf, 10);
            if (CreateKey(editorKey, buf, subKey))
            {
                SetValue(subKey, EDITORS_MASKS_REG, REG_SZ, editorMasks->At(i)->Masks->GetMasksString(), -1);
                SetValue(subKey, EDITORS_COMMAND_REG, REG_SZ, editorMasks->At(i)->Command, -1);
                SetValue(subKey, EDITORS_ARGUMENTS_REG, REG_SZ, editorMasks->At(i)->Arguments, -1);
                SetValue(subKey, EDITORS_INITDIR_REG, REG_SZ, editorMasks->At(i)->InitDir, -1);
                CloseKey(subKey);
            }
            else
                break;
        }
        CloseKey(editorKey);
    }
    return TRUE;
}

// ****************************************************************************

void ShowFileError(HWND hParent, int errTextID, const char* fileName, DWORD err)
{
    // feature 172: the whole UTF-8 name on the heap (MAX_PATH + 300 bytes could cut it)
    CSalHeapString text;
    text.Printf(LoadStrU8(errTextID), fileName, GetErrorText(err));
    SalMessageBox(hParent, text.Size() > 0 ? text.Get() : fileName, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
}

// feature 174: the exported file is written next to the target as a temporary file and takes its
// place only when it is complete (rule 105) - the export wrote the target directly (CREATE_ALWAYS
// truncated an existing backup first) and deleted it after any failure, also a backup it had not
// touched. 'fileName' is UTF-8.
static BOOL WriteExportedConfiguration(HWND hParent, const char* fileName, const BYTE* data, DWORD dataSize)
{
    WCHAR* target = SalPathToWExtAlloc(fileName);
    if (target == NULL)
    {
        ShowFileError(hParent, IDS_EXPORTCFG_FILEERR, fileName, 0 /* not used */);
        return FALSE;
    }
    BOOL targetExisted = GetFileAttributesW(target) != INVALID_FILE_ATTRIBUTES;
    WCHAR* temp = NULL;
    HANDLE h = INVALID_HANDLE_VALUE;
    DWORD err = 0;
    BOOL ret = FALSE;
    if (SalCreateTempNextToW(target, L"cfg", &temp, &h, &err))
    {
        DWORD written = 0;
        BOOL complete = WriteFile(h, data, dataSize, &written, NULL) && written == dataSize &&
                        FlushFileBuffers(h);
        if (!complete)
            err = GetLastError();
        if (!CloseHandle(h) && complete)
        {
            err = GetLastError();
            complete = FALSE;
        }
        if (complete)
        {
            switch (SalReplaceWithTempW(target, temp, targetExisted, FALSE, &err))
            {
            case srrDone:
                ret = TRUE;
                break;

            case srrLeftAtTemp: // the old file is gone, the temporary file holds the only copy
            {
                char* tempU8 = SalWToU8Alloc(temp);
                CSalHeapString text;
                text.Printf(LoadStrU8(IDS_VIEWERCOPYKEPTTEMP), fileName, GetErrorText(err), tempU8 != NULL ? tempU8 : "?");
                SalMessageBox(hParent, text.Size() > 0 ? text.Get() : fileName, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                free(tempU8);
                free(temp);
                free(target);
                return FALSE;
            }

            default: // the target is as it was (or a third party removed both)
                break;
            }
        }
        if (!ret)
            DeleteFileW(temp);
        free(temp);
    }
    if (!ret)
        ShowFileError(hParent, IDS_EXPORTCFG_FILEERR, fileName, err);
    free(target);
    return ret;
}

BOOL ExportConfiguration(HWND hParent, const char* fileName, BOOL clearKeyBeforeImport)
{
    if (SALAMANDER_ROOT_REG == NULL)
    {
        TRACE_E("ExportConfiguration(): SALAMANDER_ROOT_REG == NULL");
        return FALSE;
    }

    BOOL ret = FALSE;
    char keyName[MAX_PATH];
    _snprintf_s(keyName, _TRUNCATE, "HKEY_CURRENT_USER\\%s", SALAMANDER_ROOT_REG); // portable: reglib name (the system registry maps it to SalCfgBaseKey())
    CSalamanderRegistryExAbstract* sysReg = REG_SysRegistryFactory();
    CSalamanderRegistryExAbstract* memReg = REG_MemRegistryFactory();
    if (sysReg != NULL && memReg != NULL)
    {
        LoadSaveToRegistryMutex.Enter();
        eRPE_ERROR regerr = CopyBranch(keyName, sysReg, memReg);
        LoadSaveToRegistryMutex.Leave();
        if (RPE_OK == regerr)
        {
            memReg->RemoveHiddenKeysAndValues(); // cut out keys and values that should not be exported
            LPBYTE data = NULL;
            DWORD dataSize = 0;
            if (!memReg->DumpToBuffer(clearKeyBeforeImport ? keyName : NULL, &data, &dataSize))
                ShowFileError(hParent, IDS_EXPORTCFG_FILEERR, fileName, 0 /* not used */);
            else
            {
                ret = WriteExportedConfiguration(hParent, fileName, data, dataSize);
                free(data);
            }
        }
        else
            ShowFileError(hParent, IDS_EXPORTCFG_REGERR, fileName, 0 /* not used */);
    }
    if (sysReg != NULL)
        sysReg->Release();
    if (memReg != NULL)
        memReg->Release();

    return ret;
}

// ****************************************************************************

BOOL ImportConfiguration(HWND hParent, const char* fileName, BOOL ignoreIfNotExists,
                         BOOL autoImportConfig, BOOL* importCfgFromFileWasSkipped, BOOL checkOnly)
{
    TRACE_I("ImportConfiguration(): begin");
    DWORD err = 0;
    // feature 069 (F-P1-10): 'fileName' is ConfigurationName, i.e. UTF-8 - both
    // from the -C command line (feature 004) and now from the install directory
    HANDLE file = SalCreateFile(fileName, GENERIC_READ, FILE_SHARE_READ, NULL,
                                OPEN_EXISTING, 0, 0);
    if (file == INVALID_HANDLE_VALUE)
    {
        err = GetLastError();
        // feature 069 (F-P1-10): SalCreateFile reports ERROR_INVALID_NAME when the
        // path cannot be converted, which for "the file is simply not there" must
        // stay as quiet as the two not-found codes - otherwise a startup that
        // used to be silent grows an error box
        if (!ignoreIfNotExists || err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND &&
                                      err != ERROR_INVALID_NAME)
            ShowFileError(hParent, IDS_IMPORTCFG_OPENERR, fileName, err);
        TRACE_I("ImportConfiguration(): end");
        return FALSE;
    }

    if (autoImportConfig)
    {
        HANDLES(CloseHandle(file));
        *importCfgFromFileWasSkipped = TRUE;
        TRACE_I("ImportConfiguration(): end");
        return FALSE;
    }

    IfExistSetSplashScreenText(LoadStrU8(IDS_STARTUP_IMPORT_CONFIG));

    BOOL ret = FALSE;
    LPTSTR buf = NULL;
    CQuadWord size;
    if (SalGetFileSize(file, size, err))
    {
        if (size <= CQuadWord(10000000, 0)) // above 10MB it is 100% nonsense...
        {
            buf = (LPTSTR)malloc((DWORD)size.Value + sizeof(WCHAR));
            if (buf != NULL) // "always true" (in case of an error we just don’t crash; the user dismissed the out-of-memory message)
            {
                DWORD bytesRead;
                if (!ReadFile(file, buf, (DWORD)size.Value, &bytesRead, NULL))
                {
                    ShowFileError(hParent, IDS_IMPORTCFG_OPENERR, fileName, GetLastError());
                    free(buf);
                    buf = NULL;
                }
                else
                {
                    if ((DWORD)size.Value > bytesRead)
                    {
                        size.Set(bytesRead, 0);
                        TRACE_E("ImportConfiguration(): reading only " << bytesRead << " bytes from configuration file (" << fileName << ")");
                    }
                }
            }
        }
        else
            ShowFileError(hParent, IDS_IMPORTCFG_TOOBIG, fileName, 0 /* not used */);
    }
    else
        ShowFileError(hParent, IDS_IMPORTCFG_OPENERR, fileName, GetLastError());

    HANDLES(CloseHandle(file));

    if (buf != NULL && (DWORD)size.Value > 0)
    {
        *(WCHAR*)((LPBYTE)buf + (DWORD)size.Value) = 0; // safety net for too short file
        if (ConvertIfNeeded(&buf, (DWORD)size.Value) == 0)
        { // "always false" (in case of an error we just don’t crash; the user dismissed the out-of-memory message)
            free(buf);
            buf = NULL;
        }
    }

    if (buf != NULL)
    {
        // feature 343: a file exported by 0.1.x names the old root; its keys go to the current root
        // (not when this session itself runs on the old root after a failed migration)
        const char* legacyRoot = SalamanderConfigurationRoots[0] != SALCFG_LEGACY_ROOT ? SALCFG_LEGACY_ROOT : NULL;
        // first try to parse it into memory; if it contains format errors we will not shove it into the registry at all
        CSalamanderRegistryExAbstract* memReg = REG_MemRegistryFactory();
        LPTSTR bufMem = _tcsdup(buf); // the Parse call changes the buffer, so we must keep the original for the next Parse
        TRACE_I("ImportConfiguration(): Parse to memory: begin");
        // feature 263: only keys (and delete lines) inside our own root - a key of another program,
        // HKEY_CLASSES_ROOT etc. refuses the whole file before anything reaches the registry
        eRPE_ERROR regerr = bufMem != NULL ? Parse(bufMem, memReg, TRUE, SalamanderConfigurationRoots[0], legacyRoot) : RPE_OUT_OF_MEMORY; // dirty hack: when deleting the configuration key, we do not remove .hidden keys and values (because of the trial version + checkver)
        TRACE_I("ImportConfiguration(): Parse to memory: end");
        free(bufMem);
        BOOL verIsOK = RPE_OK == regerr; // verify whether the file even contains our configuration version
        if (verIsOK)
        {
            HKEY key;
            if (memReg->OpenKey(HKEY_CURRENT_USER, SalamanderConfigurationRoots[0], key)) // portable: memory registry (a name, not the user's registry)
                memReg->CloseKey(key);
            else
            {
                // feature 263: no key of our configuration - refused without the old question
                // (IDS_IMPORTCFG_NOTOURVER); "import it anyway" could only write keys of others
                verIsOK = FALSE;
                regerr = RPE_NOT_REG_FILE;
            }
        }
        if (RPE_KEY_OUTSIDE_ROOT == regerr || RPE_NOT_REG_FILE == regerr)
            TRACE_E("ImportConfiguration(): refused, not our configuration only: " << fileName);
        memReg->Release();
        if (checkOnly && verIsOK && RPE_OK == regerr) // feature 428: the file would import - nothing written
            ret = TRUE;
        else if (verIsOK && RPE_OK == regerr) // both the config version and the file itself look OK; import it into the registry
        {
            CSalamanderRegistryExAbstract* sysReg = REG_SysRegistryFactory();

            LoadSaveToRegistryMutex.Enter();
            TRACE_I("ImportConfiguration(): Parse to registry: begin");
            regerr = Parse(buf, sysReg, TRUE, SalamanderConfigurationRoots[0], legacyRoot); // dirty hack: when deleting the configuration key, we do not remove .hidden keys and values (because of the trial version + checkver)
            TRACE_I("ImportConfiguration(): Parse to registry: end");
            if (RPE_OK == regerr)
                ret = TRUE; // success
            LoadSaveToRegistryMutex.Leave();

            Configuration.ConfigWasImported = TRUE;
            sysReg->Release();
        }
        if (RPE_OK != regerr)
        {
            int errTextID = IDS_IMPORTCFG_REGERR;
            switch (regerr)
            {
            case RPE_NOT_REG_FILE:
            case RPE_KEY_OUTSIDE_ROOT: // feature 263
                errTextID = IDS_IMPORTCFG_NOTREG;
                break; // not a reg4 or reg5 file, or not only our configuration

            case RPE_ROOT_INVALID_KEY:
            case RPE_INVALID_KEY:
            case RPE_VALUE_MISSING_QUOTE:
            case RPE_VALUE_MISSING_ASSIG:
            case RPE_VALUE_INVALID_TYPE:
            case RPE_VALUE_DWORD:
            case RPE_VALUE_STRING:
            case RPE_VALUE_HEX:
            case RPE_INVALID_MBCS:
            case RPE_INVALID_FORMAT:
                errTextID = IDS_IMPORTCFG_INVALIDFORMAT;
                break; // format error

                // case RPE_OUT_OF_MEMORY:
                // case RPE_KEY_OPEN:
                // case RPE_KEY_CREATE:
                // case RPE_VALUE_GET_SIZE:
                // case RPE_VALUE_GET:
                // case RPE_VALUE_SET: errTextID = IDS_IMPORTCFG_REGERR; break;   // other error (memory + registry write failure)
            }
            ShowFileError(hParent, errTextID, fileName, 0 /* not used */);
        }

        free(buf);
    }
    TRACE_I("ImportConfiguration(): end");
    return ret;
}

//****************************************************************************
//
// CLanguage
//

const char* RT_SLGSIGN = "SLGSIGN";

typedef DWORD(WINAPI* FSalamanderLanguageEntry)();

CLanguage::CLanguage()
{
    FileName = NULL;
    LanguageID = 0;
    AuthorW = NULL;
    Web = NULL;
    CommentW = NULL;
    HelpDir = NULL;
}

void CLanguage::Free()
{
    if (FileName != NULL)
    {
        free(FileName);
        FileName = NULL;
    }
    if (AuthorW != NULL)
    {
        free(AuthorW);
        AuthorW = NULL;
    }
    if (Web != NULL)
    {
        free(Web);
        Web = NULL;
    }
    if (CommentW != NULL)
    {
        free(CommentW);
        CommentW = NULL;
    }
    if (HelpDir != NULL)
    {
        free(HelpDir);
        HelpDir = NULL;
    }
}

BOOL CLanguage::Init(const char* fileName, WORD languageID, const WCHAR* authorW,
                     const char* web, const WCHAR* commentW, const char* helpdir)
{
    LanguageID = languageID;
    FileName = DupStr(fileName);
    AuthorW = DupStr(authorW);
    Web = DupStr(web);
    CommentW = DupStr(commentW);
    HelpDir = DupStr(helpdir);
    if (FileName == NULL || AuthorW == NULL || Web == NULL || CommentW == NULL || HelpDir == NULL)
    {
        TRACE_E(LOW_MEMORY);
        Free();
        return FALSE;
    }
    return TRUE;
}

/*
// a copy of this routine also exists in the Translator program
BOOL LoadSLGData(HINSTANCE hModule, const char *resName, LPVOID buff, int buffSize, BOOL string)
{
  HRSRC hrsrc = FindResource(hModule, resName, RT_SLGSIGN);
  if (hrsrc != NULL)
  {
    int size = SizeofResource(hModule, hrsrc);
    if (size > 0)
    {
      HGLOBAL hglb = LoadResource(hModule, hrsrc);
      if (hglb != NULL)
      {
        LPVOID data = LockResource(hglb);
        if (data != NULL)
        {
          ZeroMemory(buff, buffSize);
          if (string)
          {
            int sz = min(buffSize - 1, size);
            strncpy_s((char*)buff, buffSize, (char*)data, sz);
          }
          else
          {
            int sz = min(buffSize, size);
            memcpy(buff, data, sz);
          }
          return TRUE;
        }
      }
    }
  }
  ZeroMemory(buff, buffSize);
  return FALSE;
}
*/

BOOL IsSLGFileValid(HINSTANCE hModule, HINSTANCE hSLG, WORD& slgLangID, char* isIncomplete)
{
    // compare the SLG VERSIONINFO version against Salamander's and return TRUE if they match,
    // otherwise FALSE; in case of a match also extract \\VarFileInfo\\Translation and set 'langID'
    CVersionInfo slgVer;
    CVersionInfo moduleVer;

    char path[MAX_PATH];
    BYTE *slgBuf, *moduleBuf;
    DWORD slgSize, moduleSize;

    if (!slgVer.ReadResource(hSLG, VS_VERSION_INFO))
    {
        SalGetModuleFileNameU8(hSLG, path, MAX_PATH); // feature 520: UTF-8, "" when it does not fit
        TRACE_E("Unable to load VERSIONINFO resource from SLG module: " << path);
        return FALSE;
    }
    if (!moduleVer.ReadResource(hModule, VS_VERSION_INFO))
    {
        SalGetModuleFileNameU8(hModule, path, MAX_PATH); // feature 520: UTF-8, "" when it does not fit
        TRACE_E("Unable to load VERSIONINFO resource from plugin: " << path);
        return FALSE;
    }

    // retrieve pointers to the VS_FIXEDFILEINFO structures
    if (!slgVer.QueryValue("\\", &slgBuf, &slgSize))
        return FALSE;
    if (!moduleVer.QueryValue("\\", &moduleBuf, &moduleSize))
        return FALSE;

    // the SLG version must be identical to our version
    if (((VS_FIXEDFILEINFO*)slgBuf)->dwFileVersionMS != ((VS_FIXEDFILEINFO*)moduleBuf)->dwFileVersionMS ||
        ((VS_FIXEDFILEINFO*)slgBuf)->dwFileVersionLS != ((VS_FIXEDFILEINFO*)moduleBuf)->dwFileVersionLS)
    {
        char ver1[20];
        sprintf(ver1, "%08X%08X", ((VS_FIXEDFILEINFO*)moduleBuf)->dwFileVersionMS,
                ((VS_FIXEDFILEINFO*)moduleBuf)->dwFileVersionLS);
        char ver2[20];
        sprintf(ver2, "%08X%08X", ((VS_FIXEDFILEINFO*)slgBuf)->dwFileVersionMS,
                ((VS_FIXEDFILEINFO*)slgBuf)->dwFileVersionLS);
        SalGetModuleFileNameU8(hModule, path, MAX_PATH); // feature 520: UTF-8, "" when it does not fit
        TRACE_E("Plugin and SLG module are not of the same version (0x" << ver1 << " != 0x" << ver2 << "). Plugin: " << path);
        SalGetModuleFileNameU8(hSLG, path, MAX_PATH); // feature 520: UTF-8, "" when it does not fit
        TRACE_E("... SLG module: " << path);
        return FALSE;
    }

    if (isIncomplete != NULL)
    {
        isIncomplete[0] = 0;
        if (!slgVer.QueryString("\\StringFileInfo\\040904b0\\SLGIncomplete", isIncomplete, ISSLGINCOMPLETE_SIZE))
        {
            SalGetModuleFileNameU8(hSLG, path, MAX_PATH); // feature 520: UTF-8, "" when it does not fit
            TRACE_E("Missing SLGIncomplete value in VERSIONINFO resource in SLG module: " << path);
            return FALSE;
        }
    }

    // extract the language in which the SLG is written
    if (!slgVer.QueryValue("\\VarFileInfo\\Translation", &slgBuf, &slgSize))
    {
        SalGetModuleFileNameU8(hSLG, path, MAX_PATH); // feature 520: UTF-8, "" when it does not fit
        TRACE_E("Missing Translation value in VERSIONINFO resource in SLG module: " << path);
        return FALSE;
    }

    slgLangID = *((WORD*)slgBuf);

    return TRUE;
}

BOOL CLanguage::Init(const char* fileName, HINSTANCE modul)
{
    BOOL ret = FALSE;
    char path[SAL_MODULE_PATH_U8]; // feature 170: UTF-8, loaded wide (install folder outside the code page)
    if (modul == NULL)
        modul = HInstance;
    if (!SalGetModuleDirU8(modul, path, MAX_PATH * 3) ||
        _snprintf_s(path + strlen(path), _countof(path) - strlen(path), _TRUNCATE, "lang\\%s", fileName) < 0)
        return FALSE; // a path that would be cut is refused (review of 170)

    HINSTANCE hLib = SalLoadLibrary(path);
    if (hLib != NULL)
    {
        WORD langID;
        if (IsSLGFileValid(modul, hLib, langID, NULL))
        {
            CVersionInfo ver;
            WCHAR slg_athorW[500] = {0};
            char slg_web[500] = {0};
            WCHAR slg_commentW[500] = {0};
            char slg_helpdir[100] = {0};
            char slg_incomplete[200] = {0};

            BOOL ok = TRUE;
            if (ok)
            {
                ok &= ver.ReadResource(hLib, VS_VERSION_INFO);
                if (!ok)
                    TRACE_E("Missing VERSIONINFO resource in language file " << path);
            }
            if (ok)
            {
                ok &= ver.QueryString("\\StringFileInfo\\040904b0\\SLGAuthor", NULL, 0, slg_athorW, _countof(slg_athorW));
                if (!ok)
                    TRACE_E("Missing SLGAuthor in VERSIONINFO resource in language file " << path);
            }
            if (ok)
            {
                ok &= ver.QueryString("\\StringFileInfo\\040904b0\\SLGWeb", slg_web, _countof(slg_web));
                if (!ok)
                    TRACE_E("Missing SLGWeb in VERSIONINFO resource in language file " << path);
            }
            if (ok)
            {
                ok &= ver.QueryString("\\StringFileInfo\\040904b0\\SLGComment", NULL, 0, slg_commentW, _countof(slg_commentW));
                if (!ok)
                    TRACE_E("Missing SLGComment in VERSIONINFO resource in language file " << path);
            }
            if (ok)
            {
                if (!ver.QueryString("\\StringFileInfo\\040904b0\\SLGHelpDir", slg_helpdir, _countof(slg_helpdir)))
                {
                    slg_helpdir[0] = 0; // plugins do not have SLGHelpDir defined (used only in Salamander's .slg)
                    if (modul == HInstance)
                        ok = FALSE; // however this variable cannot be missing in Salamander
                }
                // read only to test that the item exists
                if (!ver.QueryString("\\StringFileInfo\\040904b0\\SLGIncomplete", slg_incomplete, _countof(slg_incomplete)))
                {
                    slg_incomplete[0] = 0; // plugins do not have SLGIncomplete defined (used only in Salamander's .slg)
                    if (modul == HInstance)
                        ok = FALSE; // however this variable cannot be missing in Salamander
                }
            }
            if (ok)
                ok &= Init(fileName, langID, slg_athorW, slg_web, slg_commentW, slg_helpdir);
            if (ok)
                ret = TRUE;
        }
        else
            TRACE_E("SLG is not valid (or plugin's VERSIONINFO resource is not set properly): " << path);

        HANDLES(FreeLibrary(hLib));
    }
    else
        TRACE_E("Cannot load SLG module " << path);
    return ret;
}

BOOL CLanguage::GetLanguageName(char* buffer, int bufferSize)
{
    // feature 551: the name the language uses for itself, the same on every Windows and in every
    // language of the program (LOCALE_SLANGUAGE is in the display language of Windows)
    WCHAR name[256];
    if (!SalGetNativeLanguageNameW(LanguageID, name, _countof(name)) || SalWToU8(name, -1, buffer, bufferSize) == 0)
    {
        lstrcpyn(buffer, "?", bufferSize);
    }
    return TRUE;
}

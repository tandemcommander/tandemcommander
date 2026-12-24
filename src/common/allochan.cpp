// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <windows.h>
#include <ostream>
#include <tchar.h>
#include <new.h>

#pragma warning(3 : 4706) // warning C4706: assignment within conditional expression

#include "trace.h"

#ifndef ALLOCHAN_DISABLE

#ifndef SAFE_ALLOC
#pragma message(__FILE__ "(" __TRACE_STR(__LINE__) "): Maybe Error: Macro SAFE_ALLOC is not defined! You should define this macro when using allochan.* module to optimize other modules.")
#endif // SAFE_ALLOC

// The order here is important.
// Section names must be 8 characters or less.
// The sections with the same name before the $
// are merged into one section. The order that
// they are merged is determined by sorting
// the characters after the $.
// i_allochan and i_allochan_end are used to set
// boundaries so we can find the real functions
// that we need to call for initialization.

#pragma warning(disable : 4075) // chceme definovat poradi inicializace modulu

typedef void(__cdecl* _PVFV)(void);

#pragma section(".i_alc$a", read)
__declspec(allocate(".i_alc$a")) const _PVFV i_allochan = (_PVFV)1; // na zacatek sekce .i_alc si dame promennou i_allochan

#pragma section(".i_alc$z", read)
__declspec(allocate(".i_alc$z")) const _PVFV i_allochan_end = (_PVFV)1; // a na konec sekce .i_alc si dame promennou i_allochan_end

void Initialize__Allochan()
{
    const _PVFV* x = &i_allochan;
    for (++x; x < &i_allochan_end; ++x)
        if (*x != NULL)
            (*x)();
}

#pragma init_seg(".i_alc$m")

class C__AllocHandlerInit
{
public:
    static int AltapNewHandler(size_t size);

    C__AllocHandlerInit()
    {
        InitializeCriticalSection(&CriticalSection);
        OldNewHandler = _set_new_handler(AltapNewHandler); // operator new ma volat pri nedostatku pameti nas new-handler
        OldNewMode = _set_new_mode(1);                     // malloc ma volat pri nedostatku pameti nas new-handler
    }
    ~C__AllocHandlerInit()
    {
        _set_new_mode(OldNewMode);
        _set_new_handler(OldNewHandler);
        DeleteCriticalSection(&CriticalSection);
    }

private:
    CRITICAL_SECTION CriticalSection;
    _PNH OldNewHandler;
    int OldNewMode;
} __AllocHandlerInit;

// feature 546: the texts are UTF-16 and need no conversion (and no memory) when the box opens
WCHAR __AllocHandlerMessage[500] = L"Insufficient memory to allocate %Iu bytes. Try to release some memory (e.g. "
                                   L"close some running application) and click Retry. If it does not help, you can "
                                   L"click Ignore to pass memory allocation error to this application or click Abort "
                                   L"to terminate this application.";
WCHAR __AllocHandlerTitle[200] = L"Error";
WCHAR __AllocHandlerWarningIgnore[500] = L"Do you really want to pass memory allocation error to this application?\n\n"
                                         L"WARNING: Application may crash and then all unsaved data will be lost!\n"
                                         L"HINT: We recommend to risk this action only if the application is trying to "
                                         L"allocate extra large block of memory (i.e. more than 500 MB).";
WCHAR __AllocHandlerWarningAbort[200] = L"Do you really want to terminate this application?\n\nWARNING: All unsaved data will be lost!";

void SetAllocHandlerMessage(const WCHAR* message, const WCHAR* title, const WCHAR* warningIgnore, const WCHAR* warningAbort)
{
    if (message != NULL)
        lstrcpynW(__AllocHandlerMessage, message, 500);
    if (title != NULL)
        lstrcpynW(__AllocHandlerTitle, title, 200);
    if (warningIgnore != NULL)
        lstrcpynW(__AllocHandlerWarningIgnore, warningIgnore, 500);
    if (warningAbort != NULL)
        lstrcpynW(__AllocHandlerWarningAbort, warningAbort, 200);
}

int C__AllocHandlerInit::AltapNewHandler(size_t size)
{
    TRACE_ET(_T("AltapNewHandler: not enough memory to allocate ") << size << _T(" bytes!"));
    int ret = 1;
    int ti = GetTickCount();
    EnterCriticalSection(&__AllocHandlerInit.CriticalSection);
    if (GetTickCount() - ti <= 500) // message-box budeme ukazovat jen pokud jsme pred momentem usera nenutili resit stejny problem v jinem threadu
    {
        WCHAR buf[550];
        _snwprintf_s(buf, _countof(buf) - 1, __AllocHandlerMessage, size);
        int res;
        do
        {
            res = MessageBoxW(NULL, buf, __AllocHandlerTitle, MB_ICONERROR | MB_TASKMODAL | MB_ABORTRETRYIGNORE | MB_DEFBUTTON2);
            if (res == 0)
            {
                TRACE_ET(_T("AltapNewHandler: unable to open message-box!"));
                Sleep(1000); // nechame masinu oddechnout a zkusime ukazat msgbox znovu
            }
        } while (res == 0);
        if (res == IDABORT) // terminate
        {
            do
            {
                res = MessageBoxW(NULL, __AllocHandlerWarningAbort, __AllocHandlerTitle, MB_ICONQUESTION | MB_TASKMODAL | MB_YESNO | MB_DEFBUTTON2);
                if (res == 0)
                {
                    TRACE_ET(_T("AltapNewHandler: unable to open message-box with abort-warning!"));
                    Sleep(1000); // nechame masinu oddechnout a zkusime ukazat msgbox znovu
                }
            } while (res == 0);
            if (res == IDYES)
                TerminateProcess(GetCurrentProcess(), 777); // tvrdsi exit (ExitProcess jeste neco vola)
        }
        else
        {
            if (res == IDIGNORE) // uzivatel chce poslat problem alokace do aplikace (return NULL), mista, kde se alokuji velke bloky by mely byt osetrene (jinak to spadne pri pristupu na NULL)
            {
                do
                {
                    res = MessageBoxW(NULL, __AllocHandlerWarningIgnore, __AllocHandlerTitle, MB_ICONQUESTION | MB_TASKMODAL | MB_YESNO | MB_DEFBUTTON2);
                    if (res == 0)
                    {
                        TRACE_ET(_T("AltapNewHandler: unable to open message-box with ignore-warning!"));
                        Sleep(1000); // nechame masinu oddechnout a zkusime ukazat msgbox znovu
                    }
                } while (res == 0);
                if (res == IDYES)
                    ret = 0; // vracime NULL do aplikace
            }
        }
    }
    LeaveCriticalSection(&__AllocHandlerInit.CriticalSection);
    return ret; // retry nebo NULL
}

#endif // ALLOCHAN_DISABLE

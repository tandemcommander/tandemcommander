// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "cfgdlg.h"
#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "pack.h"
#include "codetbl.h"
#include "salmaskname.h" // feature 222
#include "salanswer.h"   // feature 559
#include "dialogs.h"

CSystemPolicies SystemPolicies;

const int ctsNotRunning = 0x00;   // can be started
const int ctsActive = 0x01;       // this thread is active/just finishing
const int ctsCanTerminate = 0x02; // can be terminated - already initialized from global data

HANDLE ThreadCheckPath[NUM_OF_CHECKTHREADS];
int ThreadCheckState[NUM_OF_CHECKTHREADS]; // state of individual threads
char ThreadPath[SAL_MAX_PATH_UTF8];        // input of the active thread; long-path capable (feature 010) — single writer serialized by CheckPathCS
BOOL ThreadValid;                          // result of the active thread
DWORD ThreadLastError;                     // result of the active thread

CRITICAL_SECTION CheckPathCS; // check-path critical section, necessary because it is called from multiple threads (not just the main one)

// optimization: the first check-path thread is not terminated - it is used repeatedly
BOOL CPFirstFree = FALSE;      // is it possible to use the first check-path thread?
BOOL CPFirstTerminate = FALSE; // should the first check-path thread be terminated?
HANDLE CPFirstStart = NULL;    // event for starting the first check-path thread
HANDLE CPFirstEnd = NULL;      // event for testing the termination of the first check-path thread
DWORD CPFirstExit;             // replacement for theexit code of the first check-path thread (it is not terminated)

char CheckPathRootWithRetryMsgBox[SAL_MAX_PATH_UTF8] = ""; // root of the drive (including UNC) for which the "drive not ready" message box with Retry+Cancel buttons is displayed (used for automatic Retry after inserting media into the drive)
HWND LastDriveSelectErrDlgHWnd = NULL;            // "drive not ready" dialog with Retry+Cancel buttons (used for automatic Retry after inserting media into the drive)

DWORD WINAPI ThreadCheckPathF(void* param);

CRITICAL_SECTION OpenHtmlHelpCS; // critical section of OpenPluginHelpFile()

// non-blocking reading of the volume name of CD drives:
CRITICAL_SECTION ReadCDVolNameCS;        // critical section for accessing the data
UINT_PTR ReadCDVolNameReqUID = 0;        // request UID (to recognize whether someone is still waiting for the result)
char ReadCDVolNameBuffer[3 * MAX_PATH + 1] = ""; // IN/OUT (root/UTF-8 label), 289

struct CInitOpenHtmlHelpCS
{
    CInitOpenHtmlHelpCS() { HANDLES(InitializeCriticalSection(&OpenHtmlHelpCS)); }
    ~CInitOpenHtmlHelpCS() { HANDLES(DeleteCriticalSection(&OpenHtmlHelpCS)); }
} __InitOpenHtmlHelpCS;

BOOL InitializeCheckThread()
{
    CALL_STACK_MESSAGE_NONE
    HANDLES(InitializeCriticalSection(&CheckPathCS));
    HANDLES(InitializeCriticalSection(&ReadCDVolNameCS));

    int i;
    for (i = 0; i < NUM_OF_CHECKTHREADS; i++)
    {
        ThreadCheckPath[i] = NULL;
        ThreadCheckState[i] = ctsNotRunning;
    }

    CPFirstStart = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    CPFirstEnd = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    if (CPFirstStart == NULL || CPFirstEnd == NULL)
    {
        TRACE_E("Unable to create events for CheckPath.");
        return FALSE;
    }

    // try to start the first check-path thread
    DWORD ThreadID;
    ThreadCheckPath[0] = HANDLES(CreateThread(NULL, 0, ThreadCheckPathF, (void*)0, 0, &ThreadID));
    if (ThreadCheckPath[0] == NULL) // it failed, but that is fine ...
    {
        TRACE_E("Unable to start the first CheckPath thread.");
    }

    return TRUE;
}

void ReleaseCheckThreads()
{
    CALL_STACK_MESSAGE_NONE
    HANDLES(DeleteCriticalSection(&ReadCDVolNameCS));
    HANDLES(DeleteCriticalSection(&CheckPathCS));

    if (CPFirstStart != NULL)
    {
        CPFirstTerminate = TRUE; // let the first check-path thread terminate
        SetEvent(CPFirstStart);
        Sleep(100); // give it a chance to react
    }
    int i;
    for (i = 0; i < NUM_OF_CHECKTHREADS; i++)
    {
        if (ThreadCheckPath[i] != NULL)
        {
            DWORD code;
            if (GetExitCodeThread(ThreadCheckPath[i], &code) && code == STILL_ACTIVE)
            { // it has nothing left to run, terminate it
                CallStk_TerminateThread(ThreadCheckPath[i], 666);  // feature 218
                WaitForSingleObject(ThreadCheckPath[i], INFINITE); // wait until the thread actually finishes; sometimes it takes quite a while
            }
            ThreadCheckState[i] = ctsNotRunning;
            HANDLES(CloseHandle(ThreadCheckPath[i]));
            ThreadCheckPath[i] = NULL;
        }
    }
    if (CPFirstStart != NULL)
    {
        HANDLES(CloseHandle(CPFirstStart));
        CPFirstStart = NULL;
    }
    if (CPFirstEnd != NULL)
    {
        HANDLES(CloseHandle(CPFirstEnd));
        CPFirstEnd = NULL;
    }
}

// feature 372: the directory accessibility test of the check-path thread, shared with the
// background path check of a panel (StartBkgndPathCheck) so that both decide alike; unchanged
// from the thread body it was taken from. It may hang on a network path.
BOOL SalTestPathAccessible(const char* path, DWORD* error)
{
    BOOL valid = (SalGetFileAttributes(path) != 0xFFFFFFFF);
    DWORD err = valid ? ERROR_SUCCESS : GetLastError();
    if (!valid && err == ERROR_INVALID_PARAMETER) // reports on the root of removable media (CD/DVD, ZIP)
        err = ERROR_NOT_READY;                    // bit of a hack,but basically it is about the "not ready" issue and not "invalid parameter" ;-)

    // We are bypassing an error when reading attributes (since W2K, reading attributes can be disabled in Properties/Security), at least on fixed disks.
    if (!valid && err == ERROR_ACCESS_DENIED &&
        (path[0] >= 'a' && path[0] <= 'z' ||
         path[0] >= 'A' && path[0] <= 'Z') &&
        path[1] == ':')
    {
        char root[20];
        root[0] = path[0];
        strcpy(root + 1, ":\\");
        if (SalGetDriveTypeU8(root) == DRIVE_FIXED)
        {
            // heap buffer: the path may be long (feature 004) - never cut it
            size_t len = strlen(path);
            char* mask = (char*)malloc(len + 3);
            if (mask != NULL)
            {
                memcpy(mask, path, len + 1);
                SalPathAppend(mask, "*", (int)(len + 3));
                WIN32_FIND_DATAW dataW; // long-path + Unicode capable find (feature 010)
                HANDLE find = SalFindFirstFile(mask, &dataW);
                if (find != INVALID_HANDLE_VALUE)
                {
                    // the path is probably OK after all (cannot be used without the fixed-disk test, unfortunately FindFirstFile
                    // most likely runs from the cache because a disconnected network disk happily starts listing, so
                    // for check-path it is unusable (we already had it and had to replace it))
                    valid = TRUE;
                    HANDLES(FindClose(find));
                }
                free(mask);
            }
        }
    }
    *error = err;
    return valid;
}

//
// feature 372: the background path check of a panel - a worker thread runs SalTestPathAccessible
// on a copy of the panel's path and posts the result to the panel (WM_USER_BKGNDCHECK_DONE); the
// UI thread never waits for it
//

unsigned BkgndPathCheckBody(void* param)
{
    CALL_STACK_MESSAGE1("BkgndPathCheckBody()");
    SetThreadNameInVCAndTrace("BkgndPathCheck");
    CBkgndPathCheckData* data = (CBkgndPathCheckData*)param;
    data->Valid = SalTestPathAccessible(data->Path, &data->Error); // may hang on a network path
    if (!PostMessage(data->Panel, WM_USER_BKGNDCHECK_DONE, 0, (LPARAM)data))
        delete data; // the panel is gone (closing): nobody takes the data
    return 0;
}

unsigned BkgndPathCheckEH(void* param)
{
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        return BkgndPathCheckBody(param);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread BkgndPathCheck: calling ExitProcess(1).");
        TerminateProcess(GetCurrentProcess(), 1); // harder exit (this one still calls something)
        return 1;
    }
#endif // CALLSTK_DISABLE
}

DWORD WINAPI BkgndPathCheckThread(void* param)
{
#ifndef CALLSTK_DISABLE
    CCallStack stack;
#endif // CALLSTK_DISABLE
    return BkgndPathCheckEH(param);
}

BOOL StartBkgndPathCheck(HWND panel, const char* path, int panelType, int gen)
{
    CALL_STACK_MESSAGE3("StartBkgndPathCheck(, %s, , %d)", path, gen);
    CBkgndPathCheckData* data = new CBkgndPathCheckData;
    if (data == NULL)
        return FALSE;
    data->Panel = panel;
    data->PanelType = panelType;
    data->Gen = gen;
    data->Path = _strdup(path); // the whole path (long paths, feature 004), never cut
    if (data->Path == NULL)
    {
        delete data;
        return FALSE;
    }
    DWORD threadID;
    HANDLE thread = HANDLES(CreateThread(NULL, 0, BkgndPathCheckThread, data, 0, &threadID));
    if (thread == NULL)
    {
        TRACE_E("Unable to start the background path check thread.");
        delete data;
        return FALSE;
    }
    AddAuxThread(thread, TRUE); // a network call may hang: the thread is terminated at the program's end
    return TRUE;
}

unsigned ThreadCheckPathFBody(void* param) // directory accessibility test
{
    CALL_STACK_MESSAGE1("ThreadCheckPathFBody()");
    int i = (int)(INT_PTR)param;
    CSalHeapString threadPath; // feature 525: this thread's own copy, of any length (98 KB were on its stack)

    SetThreadNameInVCAndTrace("CheckPath");
    //  if (i == 0) TRACE_I("First check-path thread: Begin");
    //  else TRACE_I("Begin");

CPF_AGAIN:

    if (i == 0) // first check-path thread (optimization: runs continuously)
    {
        CPFirstFree = TRUE;                          // for entering the thread, otherwise a redundant safeguard ;-)
                                                     //    TRACE_I("First check-path thread: Wait for start");
        WaitForSingleObject(CPFirstStart, INFINITE); // wait for startup or termination
                                                     //    TRACE_I("First check-path thread: Wait satisfied");
        CPFirstFree = FALSE;
        if (CPFirstTerminate) // termination
        {
            //      TRACE_I("First check-path thread: End");
            return 0;
        }
    }
    //  TRACE_I("Testing path " << ThreadPath);

    BOOL threadPathOK = threadPath.Copy(ThreadPath);
    ThreadCheckState[i] |= ctsCanTerminate; // the main thread can now terminate

    // it can hang here, which is why we do all this circus around it
    DWORD error = ERROR_NOT_ENOUGH_MEMORY; // low memory: reported as the result, the main thread waits for one
    BOOL threadValid = threadPathOK && SalTestPathAccessible(threadPath.Get(), &error);

    if (i == 0) // first check-path thread (optimization: runs continuously)
    {
        CPFirstFree = TRUE; // now, everything should run smoothly until WaitForSingleObject(CPFirstStart, INFINITE)
    }

    if (!threadValid && error != ERROR_SUCCESS)
    {
        //    SetThreadNameInVCAndTrace("CheckPath");
        //    TRACE_I("Error: " << GetErrorText(error));
    }

    int ret;
    if (ThreadCheckState[i] & ctsActive) // does the main thread care about the results?
    {
        ThreadValid = threadValid;
        if (!ThreadValid)
            ThreadLastError = error;
        else
            ThreadLastError = ERROR_SUCCESS;
        ret = 0;
    }
    else
        ret = 1;

    if (i == 0) // first check-path thread (optimization: runs continuously)
    {
        CPFirstExit = ret;
        SetEvent(CPFirstEnd); // WARNING, immediately switches to the main thread (it has higher priority)

        goto CPF_AGAIN; // go wait for the next request
    }

    //  TRACE_I("End");
    return ret;
}

unsigned ThreadCheckPathFEH(void* param)
{
    CALL_STACK_MESSAGE_NONE
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        return ThreadCheckPathFBody(param);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread CheckPath: calling ExitProcess(1).");
        //    ExitProcess(1);
        TerminateProcess(GetCurrentProcess(), 1); // harder exit (this one still calls something)
        return 1;
    }
#endif // CALLSTK_DISABLE
}

DWORD WINAPI ThreadCheckPathF(void* param)
{
    CALL_STACK_MESSAGE_NONE
#ifndef CALLSTK_DISABLE
    CCallStack stack;
#endif // CALLSTK_DISABLE
    return ThreadCheckPathFEH(param);
}

// feature 559: Windows can take the attributes of a folder on a server from its cache, although the server does not answer any more. The folder is
// usually read next, where the program cannot answer: it is asked for the same here (then that comes from the cache)
static void AskServerForListing(const char* path)
{
    CSalPathBuf mask;
    WIN32_FIND_DATAW data;
    if (!IsPathOnServer(path) || !mask.Set(path) || !mask.AppendComponent("*"))
        return;
    const HANDLE find = SalFindFirstFile(mask.Get(), &data);
    if (find != INVALID_HANDLE_VALUE)
        SalFindClose(find);
}

DWORD SalCheckPath(BOOL echo, const char* path, DWORD err, BOOL postRefresh, HWND parent)
{
    CALL_STACK_MESSAGE5("SalCheckPath(%d, %s, 0x%X, %d, )", echo, path, err, postRefresh);
    // feature 559: the main thread waits by a window with Cancel and its windows answer; not again inside of that waiting
    static BOOL answers = FALSE; // main thread only
    if (err == ERROR_SUCCESS && strlen(path) < SAL_MAX_PATH_UTF8 && (CSalAnswering::Get() != NULL || GetCurrentThreadId() == MainThreadID && !answers))
    {
        const BOOL inScope = CSalAnswering::Get() != NULL;
        const DWORD givenUp = ERROR_USER_TERMINATED;
        DWORD res = ERROR_SUCCESS;
        BOOL done;
        if (!inScope && IsPathOnServer(path) && CReadingServer::JustGivenUp(path))
            return givenUp; // one Cancel is enough
        if (!inScope)
        {
            answers = TRUE;
            BeginStopRefresh(); // no refresh meanwhile
        }
        {
            CPackAnsweringHere here(path);
            done = CSalAnswering::Path<DWORD>(givenUp, &res, path, [](const char* p)
                                              {
                    DWORD e = ERROR_SUCCESS;
                    if (!SalTestPathAccessible(p, &e))
                        return e;
                    AskServerForListing(p);
                    return (DWORD)ERROR_SUCCESS; });
            if (CSalAnswering::IsGivenUp()) // whatever the call has ended with
            {
                res = givenUp;
                if (!inScope && IsPathOnServer(path))
                    CReadingServer::SetGivenUp(path);
            }
        }
        if (!inScope)
        {
            EndStopRefresh(postRefresh);
            answers = FALSE;
        }
        if (done)
        {
            if (res == ERROR_SUCCESS || !echo || res == givenUp)
                return res;
            err = res; // it is told below
        }
    }
    // protection against multiple calls from multiple threads
    HANDLES(EnterCriticalSection(&CheckPathCS));

    // protection against multiple calls from a single thread
    static BOOL called = FALSE;
    if (called)
    {
        // so far only the deactivation/activation case after ESC in CheckPath() is known; are there others?
        HANDLES(LeaveCriticalSection(&CheckPathCS));
        TRACE_I("SalCheckPath: recursive call (in one thread) is not allowed!");
        return 666;
    }
    called = TRUE;

    BeginStopRefresh(); // prevent refresh from being called - recursion

    BOOL valid;
    DWORD lastError;

    if (err == ERROR_SUCCESS && strlen(path) >= SAL_MAX_PATH_UTF8)
        err = ERROR_FILENAME_EXCED_RANGE; // feature 525: no path Windows opens; never test a cut one

RETRY:

    if (err == ERROR_SUCCESS)
    {
        lstrcpyn(ThreadPath, path, SAL_MAX_PATH_UTF8); // long-path capable (feature 010)

    TEST_AGAIN:

        BOOL runThread = FALSE;
        int freeThreadIndex = 0;
        if (!CPFirstFree)
        {
            freeThreadIndex = 1;
            for (; freeThreadIndex < NUM_OF_CHECKTHREADS; freeThreadIndex++)
            {
                if (ThreadCheckState[freeThreadIndex] == ctsNotRunning)
                {
                    runThread = TRUE;
                    break;
                }
                else
                {
                    if (ThreadCheckState[freeThreadIndex] & ctsActive)
                        continue;
                    else if (ThreadCheckPath[freeThreadIndex] != NULL)
                    {
                        DWORD exit;
                        if (!GetExitCodeThread(ThreadCheckPath[freeThreadIndex], &exit) ||
                            exit != STILL_ACTIVE) // already finished
                        {
                            ThreadCheckState[freeThreadIndex] = ctsNotRunning;
                            HANDLES(CloseHandle(ThreadCheckPath[freeThreadIndex]));
                            ThreadCheckPath[freeThreadIndex] = NULL;
                            runThread = TRUE;
                            break;
                        }
                    }
                    else
                    {
                        ThreadCheckState[freeThreadIndex] = ctsNotRunning; // error
                        TRACE_E("This should never happen!");
                    }
                }
            }
        }
        else
            runThread = TRUE;

        if (!runThread)
        {
            BOOL runAsMainThread = FALSE;
            if (path[0] != '\\' && path[1] == ':')
            {
                char drive[4] = " :\\";
                drive[0] = path[0];
                runAsMainThread = (SalGetDriveTypeU8(drive) != DRIVE_REMOTE);
            }
            if (runAsMainThread) // not a network path -> run in the main thread
            {
                valid = (SalGetFileAttributes(path) != 0xFFFFFFFF); // directory accessibility test
                if (!valid)
                    lastError = GetLastError();
                else
                    lastError = ERROR_SUCCESS;
            }
            else // network path -> go to one of the secondary threads
            {
                Sleep(100); // take a short break and test again
                goto TEST_AGAIN;
            }
        }
        else
        {
            DWORD ThreadID;
            BOOL success = TRUE;
            ThreadCheckState[freeThreadIndex] = ctsActive;
            if (freeThreadIndex == 0) // start the first check-path thread
            {
                ResetEvent(CPFirstEnd); // cancel any potential previous termination
                SetEvent(CPFirstStart); // start the thread
            }
            else // start the others
            {
                ThreadCheckPath[freeThreadIndex] = HANDLES(CreateThread(NULL, 0, ThreadCheckPathF,
                                                                        (void*)(INT_PTR)freeThreadIndex,
                                                                        0, &ThreadID));
                if (ThreadCheckPath[freeThreadIndex] == NULL)
                {
                    TRACE_E("Unable to start CheckPath thread.");
                    ThreadCheckState[freeThreadIndex] = ctsNotRunning;
                    valid = (SalGetFileAttributes(path) != 0xFFFFFFFF); // directory accessibility test
                    if (!valid)
                        lastError = GetLastError();
                    else
                        lastError = ERROR_SUCCESS;
                    success = FALSE;
                }
            }

            if (success)
            {
                DWORD exit;
                GetAsyncKeyState(VK_ESCAPE); // init GetAsyncKeyState - see help
                if (freeThreadIndex == 0)    // first check-path thread, completion check
                {
                    if (WaitForSingleObject(CPFirstEnd, 200) != WAIT_TIMEOUT) // 200 ms - grace period
                    {
                        exit = CPFirstExit; // return value replacement
                    }
                    else
                        exit = STILL_ACTIVE; // still running
                }
                else
                {
                    WaitForSingleObject(ThreadCheckPath[freeThreadIndex], 200); // 200 ms - grace period
                    if (!GetExitCodeThread(ThreadCheckPath[freeThreadIndex], &exit))
                        exit = STILL_ACTIVE;
                }
                if (exit == STILL_ACTIVE) // handle termination via ESC
                {
                    // after 3 seconds display the "ESC to cancel" window
                    CSalHeapString waitText; // feature 525: the whole path
                    // feature 069 (F-P2-04): UTF-8 path in the message, so the
                    // template must be UTF-8 as well (see fileswn3.cpp)
                    waitText.Printf(LoadStrU8(IDS_CHECKINGPATHESC), path);
                    CreateSafeWaitWindow(waitText.Text(), NULL, 4800 + 200, TRUE, NULL);

                    while (1)
                    {
                        if (ThreadCheckState[freeThreadIndex] & ctsCanTerminate)
                        {
                            if (UserWantsToCancelSafeWaitWindow())
                            {
                                exit = 1;
                                ThreadCheckState[freeThreadIndex] &= ~ctsActive;
                                // the thread cannot be terminated immediately; the system usually waits for
                                // the last system call to finish - if it is a network call, it takes even a few seconds
                                // therefore it is pointless to call TerminateThread at all; the thread will finish just as quickly on its own
                                //                TerminateThread(ThreadCheckPath[freeThreadIndex], exit);
                                //                WaitForSingleObject(ThreadCheckPath[freeThreadIndex], INFINITE);  // wait until the thread actually finishes; sometimes it takes quite a while
                                break;
                            }
                        }

                        if (freeThreadIndex == 0) // first check-path thread, completion check
                        {
                            if (WaitForSingleObject(CPFirstEnd, 200) != WAIT_TIMEOUT) // 200 ms before the next test
                            {
                                exit = CPFirstExit; // return value replacement
                            }
                            else
                                exit = STILL_ACTIVE; // still running
                        }
                        else
                        {
                            WaitForSingleObject(ThreadCheckPath[freeThreadIndex], 200); // 200 ms before the next test
                            if (!GetExitCodeThread(ThreadCheckPath[freeThreadIndex], &exit))
                                exit = STILL_ACTIVE;
                        }
                        if (exit != STILL_ACTIVE)
                            break;
                    }
                    DestroySafeWaitWindow();
                }
                if (exit == 0) // it was completed successfully
                {
                    valid = ThreadValid;
                    lastError = ThreadLastError;
                    ThreadCheckState[freeThreadIndex] = ctsNotRunning;
                    if (freeThreadIndex != 0)
                    {
                        HANDLES(CloseHandle(ThreadCheckPath[freeThreadIndex]));
                        ThreadCheckPath[freeThreadIndex] = NULL;
                    }
                }
                else // it was terminated; let it finish
                {
                    valid = FALSE;
                    lastError = ERROR_USER_TERMINATED; // my error code

                    MSG msg; // discard buffered ESC
                    while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
                        ;

                    // feature 425 (review 3, NOTE 1): the whole path in the message (a heap buffer as long
                    // as it needs) - the MAX_PATH + 200 byte buffer cut a long path, even inside a character
                    const char* format = LoadStrU8(IDS_TERMINATEDBYUSER);
                    size_t size = strlen(format) + strlen(path) + 1;
                    char* buf = (char*)malloc(size);
                    if (buf != NULL)
                        _snprintf_s(buf, size, _TRUNCATE, format, path);
                    SalMessageBox(parent, buf != NULL ? buf : GetErrorText(ERROR_CANCELLED), LoadStrU8(IDS_INFOTITLE),
                                  MB_OK | MB_ICONINFORMATION);
                    free(buf);
                }
            }
        }
    }
    else
    {
        lastError = err;
        err = ERROR_SUCCESS;
        valid = FALSE;
    }

    if ((err == ERROR_USER_TERMINATED || echo) && !valid)
    {
        switch (lastError)
        {
        case ERROR_USER_TERMINATED:
            break;

        case ERROR_NOT_READY:
        {
            char drive[SAL_ROOT_PATH_SIZE]; // a drive letter or a share's root
            const char* shownDrive = drive;
            CSalHeapString mountPoint; // feature 525: a mount point is shown whole
            UINT drvType;
            if (path[0] == '\\' && path[1] == '\\')
            {
                drvType = DRIVE_REMOTE;
                GetRootPath(drive, path, _countof(drive));
                drive[strlen(drive) - 1] = 0; // we do not want the last '\\'
            }
            else
            {
                drive[0] = path[0];
                drive[1] = 0;
                drvType = MyGetDriveType(path);
            }
            if (drvType != DRIVE_REMOTE)
            {
                GetCurrentLocalReparsePoint(path, CheckPathRootWithRetryMsgBox, NULL, _countof(CheckPathRootWithRetryMsgBox));
                if (strlen(CheckPathRootWithRetryMsgBox) > 3 && mountPoint.Copy(CheckPathRootWithRetryMsgBox))
                {
                    SalPathRemoveBackslash(mountPoint.Get());
                    shownDrive = mountPoint.Get();
                }
            }
            else
                GetRootPath(CheckPathRootWithRetryMsgBox, path, _countof(CheckPathRootWithRetryMsgBox));
            CSalHeapString driveText;
            driveText.Printf(LoadStrU8(IDS_NODISKINDRIVE), shownDrive); // the dialog shows UTF-8
            int msgboxRes = (int)CDriveSelectErrDlg(parent, driveText.Text(), path).Execute();
            CheckPathRootWithRetryMsgBox[0] = 0;
            UpdateWindow(MainWindow->HWindow);
            if (msgboxRes == IDRETRY)
                goto RETRY;
            break;
        }

        case ERROR_DIRECTORY:
        case ERROR_FILE_NOT_FOUND:
        case ERROR_PATH_NOT_FOUND:
        case ERROR_BAD_PATHNAME:
        {
            // feature 425 (review 2, NOTE 4): the whole path in the message (a heap buffer as long as it
            // needs) - the MAX_PATH + 100 byte buffer cut a long path, even inside a character
            const char* format = LoadStrU8(IDS_DIRNAMEINVALID);
            size_t size = strlen(format) + strlen(path) + 1;
            char* text = (char*)malloc(size);
            if (text != NULL)
                _snprintf_s(text, size, _TRUNCATE, format, path);
            SalMessageBox(parent, text != NULL ? text : GetErrorText(lastError), LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
            free(text);
            break;
        }

        default:
        {
            SalMessageBox(parent, GetErrorText(lastError), LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
            break;
        }
        }
    }

    EndStopRefresh(postRefresh);
    called = FALSE;

    HANDLES(LeaveCriticalSection(&CheckPathCS));
    return lastError;
}

BOOL SalCheckAndRestorePath(HWND parent, const char* path, BOOL tryNet)
{
    CALL_STACK_MESSAGE3("SalCheckAndRestorePath(, %s, %d)", path, tryNet);
    DWORD err;
    if ((err = SalCheckPath(FALSE, path, ERROR_SUCCESS, TRUE, parent)) != ERROR_SUCCESS)
    {
        BOOL ok = FALSE;
        BOOL pathInvalid = FALSE;
        if (tryNet && err != ERROR_USER_TERMINATED)
        {
            tryNet = FALSE;
            if (LowerCase[path[0]] >= 'a' && LowerCase[path[0]] <= 'z' &&
                path[1] == ':') // regular path (not UNC)
            {
                if (CheckAndRestoreNetworkConnection(parent, path[0], pathInvalid))
                {
                    if ((err = SalCheckPath(FALSE, path, ERROR_SUCCESS, TRUE, parent)) == ERROR_SUCCESS)
                        ok = TRUE;
                }
            }
            else // if the user does not have an account on the requested machine at all
            {
                // test the accessibility of the UNC path and let the user log in if necessary
                if (CheckAndConnectUNCNetworkPath(parent, path, pathInvalid, FALSE))
                {
                    if ((err = SalCheckPath(FALSE, path, ERROR_SUCCESS, TRUE, parent)) == ERROR_SUCCESS)
                        ok = TRUE;
                }
            }
        }
        if (!ok)
        {
            if (pathInvalid ||                                                // interrupted reconnection or an unsuccessful attempt to reconnect
                err == ERROR_USER_TERMINATED ||                               // CheckPath interrupted by pressing the ESC key
                SalCheckPath(TRUE, path, err, TRUE, parent) != ERROR_SUCCESS) // display the remaining errors
            {
                return FALSE;
            }
        }
    }

    if (tryNet) // if we have not yet tried to reconnect to the network
    {
        // we test the accessibility of the UNC path and let the user log in if necessary
        BOOL pathInvalid;
        if (CheckAndConnectUNCNetworkPath(parent, path, pathInvalid, FALSE))
        {
            if (SalCheckPath(TRUE, path, ERROR_SUCCESS, TRUE, parent) != ERROR_SUCCESS)
                return FALSE;
        }
        else
        {
            if (pathInvalid)
                return FALSE;
        }
    }

    return TRUE;
}

BOOL SalCheckAndRestorePathWithCut(HWND parent, char* path, BOOL& tryNet, DWORD& err, DWORD& lastErr,
                                   BOOL& pathInvalid, BOOL& cut, BOOL donotReconnect)
{
    CALL_STACK_MESSAGE4("SalCheckAndRestorePathWithCut(, %s, %d, , , , , %d)", path, tryNet,
                        donotReconnect);

    pathInvalid = FALSE;
    cut = FALSE;
    lastErr = ERROR_SUCCESS;
    BOOL semTimeoutOccured = FALSE;

_CHECK_AGAIN:

    while ((err = SalCheckPath(FALSE, path, ERROR_SUCCESS, TRUE, parent)) != ERROR_SUCCESS)
    {
        if (err == ERROR_SEM_TIMEOUT && !semTimeoutOccured)
        { // Vista: when the physical connection changes (e.g. Wi-Fi and then LAN), it inexplicably reports this error, but on the second attempt it succeeds, so we handle this nuisance for the user
            semTimeoutOccured = TRUE;
            Sleep(300);
            continue;
        }
        if (err == ERROR_USER_TERMINATED)
            break;
        if (tryNet) // we have not tried it yet
        {
            tryNet = FALSE;
            if (LowerCase[path[0]] >= 'a' && LowerCase[path[0]] <= 'z' &&
                path[1] == ':') // this is a regular path (not UNC)
            {
                if (!donotReconnect && CheckAndRestoreNetworkConnection(parent, path[0], pathInvalid))
                    continue;
            }
            else // if the user does not have an account on the requested machine at all
            {
                // we test the accessibility of the UNC path and let the user log in if necessary
                if (CheckAndConnectUNCNetworkPath(parent, path, pathInvalid, donotReconnect))
                    continue;
            }
            if (pathInvalid)
                break; // CutDirectory will not help with this ...
        }
        lastErr = err;
        if (!IsDirError(err))
            break; // CutDirectory will not help with this ...
        if (!CutDirectory(path))
            break;
        cut = TRUE;
    }
    // we test the accessibility of the UNC path and let the user log in if necessary
    if (tryNet && err != ERROR_USER_TERMINATED)
    {
        tryNet = FALSE;
        if (CheckAndConnectUNCNetworkPath(parent, path, pathInvalid, donotReconnect))
            goto _CHECK_AGAIN;
    }

    return !pathInvalid && err == ERROR_SUCCESS;
}

BOOL SalParsePath(HWND parent, char* path, int& type, BOOL& isDir, char*& secondPart,
                  const char* errorTitle, char* nextFocus, BOOL curPathIsDiskOrArchive,
                  const char* curPath, const char* curArchivePath, int* error,
                  int pathBufSize, int nextFocusSize)
{
    CALL_STACK_MESSAGE7("SalParsePath(%s, , , , %s, , %d, %s, %s, , %d)", path, errorTitle,
                        curPathIsDiskOrArchive, curPath, curArchivePath, pathBufSize);

    CSalHeapString errBuf; // feature 525: the whole path and the reason behind it (the reason was cut away)
    type = -1;
    secondPart = NULL;
    isDir = FALSE;
    if (nextFocus != NULL)
        nextFocus[0] = 0;
    if (error != NULL)
        *error = 0;

PARSE_AGAIN:

    char fsName[MAX_PATH];
    char* fsUserPart;
    if (IsPluginFSPath(path, fsName, &fsUserPart)) // FS path
    {
        int index;
        int fsNameIndex;
        if (!Plugins.IsPluginFS(fsName, index, fsNameIndex))
        {
            errBuf.Printf(LoadStrU8(IDS_PATHERRORFORMAT), path, LoadStrU8(IDS_NOTPLUGINFS));
            SalMessageBox(parent, errBuf.Get() != NULL ? errBuf.Get() : LoadStrU8(IDS_NOTPLUGINFS), errorTitle, MB_OK | MB_ICONEXCLAMATION);
            if (error != NULL)
                *error = SPP_NOTPLUGINFS;
            return FALSE;
        }

        type = PATH_TYPE_FS;
        secondPart = fsUserPart;
        return TRUE;
    }
    else // Windows/archive paths
    {
        int len = (int)strlen(path);
        BOOL backslashAtEnd = (len > 0 && path[len - 1] == '\\'); // the path ends with a backslash -> must be a directory/archive (and not a regular file name)
        BOOL mustBePath = (len == 2 && LowerCase[path[0]] >= 'a' && LowerCase[path[0]] <= 'z' &&
                           path[1] == ':'); // a path of the form "c:" must remain a path (not a file) even after expansion

        if (nextFocus != NULL && !mustBePath) // choose the next focus - only "name" or "name with a trailing backslash"
        {
            char* s = strchr(path, '\\');
            if (s == NULL || *(s + 1) == 0)
            {
                int l;
                if (s != NULL)
                    l = (int)(s - path);
                else
                    l = (int)strlen(path);
                if (l < nextFocusSize)
                {
                    memcpy(nextFocus, path, l);
                    nextFocus[l] = 0;
                }
            }
        }

        int errTextID;
        const char* text = NULL;
        if (!SalGetFullName(path, &errTextID, curPathIsDiskOrArchive ? curPath : NULL, NULL, NULL,
                            pathBufSize, curPathIsDiskOrArchive))
        {
            if (errTextID == IDS_EMPTYNAMENOTALLOWED)
            {
                if (curPath == NULL) // there is nothing to substitute for an empty path (interpreted as the current directory)
                {
                    if (error != NULL)
                        *error = SPP_EMPTYPATHNOTALLOWED;
                }
                else
                {
                    lstrcpyn(path, curPath, pathBufSize);
                    goto PARSE_AGAIN;
                }
            }
            else
            {
                if (errTextID == IDS_INCOMLETEFILENAME)
                {
                    if (error != NULL)
                        *error = SPP_INCOMLETEPATH;
                    if (!curPathIsDiskOrArchive)
                    {
                        // we return FALSE without informing the user - an exception that allows further processing of
                        // relative paths on the FS
                        return FALSE;
                    }
                }
                else
                {
                    if (error != NULL)
                        *error = SPP_WINDOWSPATHERROR;
                }
            }
            text = LoadStrU8(errTextID);
        }
        if (text == NULL)
        {
            if (curArchivePath != NULL && StrICmp(path, curArchivePath) == 0)
            { // helper for users: an operation from an archive to the archive root must end with '\\', otherwise it will only
                // overwrite the existing file
                SalPathAddBackslash(path, pathBufSize);
                backslashAtEnd = TRUE;
            }

            char root[SAL_ROOT_PATH_SIZE];
            GetRootPath(root, path, _countof(root));

            // we do not test network paths if they were recently accessed
            BOOL tryNet = !curPathIsDiskOrArchive || curPath == NULL || !HasTheSameRootPath(root, curPath);

            // we check/reconnect the root path; if the root path works, the rest of the path should work as well
            if (!SalCheckAndRestorePath(parent, root, tryNet))
            {
                if (backslashAtEnd || mustBePath)
                    SalPathAddBackslash(path, pathBufSize);
                if (error != NULL)
                    *error = SPP_WINDOWSPATHERROR;
                return FALSE;
            }

        FIND_AGAIN:
            char* end = path + strlen(path);
            char* afterRoot = path + strlen(root) - 1;
            if (*afterRoot == '\\')
                afterRoot++;
            char lastChar = 0;

            // if the path contains a mask, cut it off without calling SalGetFileAttributes
            BOOL hasMask = FALSE;
            if (end > afterRoot) // not just the root yet
            {
                char* end2 = end;
                while (*--end2 != '\\') // it is certain that there is at least one '\\' after the root path
                {
                    if (*end2 == '*' || *end2 == '?')
                        hasMask = TRUE;
                }
                if (hasMask) // the name contains a mask -> trim it
                {
                    CutSpacesFromBothSides(end2 + 1); // spaces at the beginning and end of the mask must be removed at all costs; they only cause trouble (e.g. "*.* " + "a" = "a. ")
                    end = end2;
                    lastChar = *end;
                    *end = 0;
                }
            }

            HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

            isDir = TRUE;

            while (end > afterRoot) // not just the root yet
            {
                int len2 = (int)strlen(path);
                if (path[len2 - 1] != '\\') // paths ending with a backslash behave differently (classic and UNC): UNC returns success, while regular paths return ERROR_INVALID_NAME; unpacking from an archive located on a UNC path to the path "" used to report an unknown archive (because PackerFormatConfig.PackIsArchive received "...test.zip\\" instead of "...test.zip")
                {
                    // feature 014: SalGetFileAttributes is long-path capable; the old
                    // `len2 < MAX_PATH` gate declared every >=260 prefix non-existent,
                    // so an EXISTING long target dir produced "Target path doesn't
                    // exist. Do you want to create it?"
                    DWORD attrs = SalGetFileAttributes(path);
                    if (attrs != 0xFFFFFFFF) // this part of the path exists
                    {
                        if ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) // it is a file
                        {
                            if (lastChar != 0 || backslashAtEnd || mustBePath) // is there a backslash after the archive name?
                            {
                                if (PackerFormatConfig.PackIsArchive(path)) // je to archiv
                                {
                                    *end = lastChar; // fix 'path'
                                    secondPart = end;
                                    type = PATH_TYPE_ARCHIVE;
                                    isDir = FALSE;

                                    SetCursor(oldCur);

                                    return TRUE;
                                }
                                else // it was supposed to be an archive (a path inside the file is provided), report it loudly
                                {
                                    text = LoadStrU8(IDS_NOTARCHIVEPATH);
                                    if (error != NULL)
                                        *error = SPP_NOTARCHIVEFILE;
                                    break; // report the error
                                }
                            }
                            else // no trimming yet + no '\\' at the end -> this is a file overwrite
                            {
                                // the existing path must not contain the file name, trim it...
                                isDir = FALSE;
                                while (*--end != '\\')
                                    ;            // it is certain that there is at least one '\\' after the root path
                                lastChar = *end; // so the path is not destroyed
                                break;           // ordinary Windows path - but to a file
                            }
                        }
                        else
                            break; // ordinary Windows path
                    }
                    else
                    {
                        DWORD err = GetLastError(); // feature 014: real error from the long-path-capable SalGetFileAttributes
                        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_INVALID_NAME &&
                            err != ERROR_PATH_NOT_FOUND && err != ERROR_BAD_PATHNAME &&
                            err != ERROR_DIRECTORY) // strange error - just report it
                        {
                            text = GetErrorText(err);
                            if (error != NULL)
                                *error = SPP_WINDOWSPATHERROR;
                            break; // report the error
                        }
                    }
                }
                *end = lastChar; // restore 'path'
                while (*--end != '\\')
                    ; // it is certain that there is at least one '\\' after the root path
                lastChar = *end;
                *end = 0;
            }
            *end = lastChar; // fix 'path'

            SetCursor(oldCur);

            if (text == NULL)
            {
                // Windows path
                if (*end == '\\')
                    end++;
                if (isDir && *end != 0 && !hasMask && strchr(end, '\\') == NULL)
                { // the path ends with a non-existent directory (not a mask); clean the name of unwanted characters at the beginning and end
                    BOOL changeNextFocus = nextFocus != NULL && strcmp(nextFocus, end) == 0;
                    if (MakeValidFileName(end))
                    {
                        if (changeNextFocus)
                            strcpy(nextFocus, end);
                        goto FIND_AGAIN;
                    }
                }
                secondPart = end;
                type = PATH_TYPE_WINDOWS;
                return TRUE;
            }
        }

        errBuf.Printf(LoadStrU8(IDS_PATHERRORFORMAT), path, text);
        SalMessageBox(parent, errBuf.Get() != NULL ? errBuf.Get() : text, errorTitle, MB_OK | MB_ICONEXCLAMATION);
        if (backslashAtEnd || mustBePath)
            SalPathAddBackslash(path, pathBufSize);
        return FALSE;
    }
}

BOOL SalSplitWindowsPath(HWND parent, const char* title, const char* errorTitle, int selCount,
                         char* path, char* secondPart, BOOL pathIsDir, BOOL backslashAtEnd,
                         const char* dirName, const char* curDiskPath, char*& mask)
{
    char root[SAL_ROOT_PATH_SIZE];
    GetRootPath(root, path, _countof(root));
    char* afterRoot = path + strlen(root) - 1;
    if (*afterRoot == '\\')
        afterRoot++;

    CSalMaxPathBuffer newDirs; // feature 525: on the heap (98 KB each on the stack before)
    CSalMaxPathBuffer changesRoot;
    if (newDirs == NULL || changesRoot == NULL)
    {
        TRACE_E(LOW_MEMORY);
        SalMessageBox(parent, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), errorTitle, MB_OK | MB_ICONEXCLAMATION);
        if (backslashAtEnd)
            SalPathAddBackslash(path, SAL_MAX_PATH_UTF8); // as the other errors: back to the dialog with its path
        return FALSE;
    }

    if (SalSplitGeneralPath(parent, title, errorTitle, selCount, path, afterRoot, secondPart,
                            pathIsDir, backslashAtEnd, dirName, curDiskPath, mask, newDirs, NULL))
    {
        if (mask - 1 > path && *(mask - 2) == '\\' &&
            (mask - 1 > afterRoot || *path == '\\'))           // not a root or it is a UNC root
        {                                                      // it is necessary to remove the redundant backslash from the end of the string
            memmove(mask - 2, mask - 1, 1 + strlen(mask) + 1); // '\0' + mask + '\0'
            mask--;
        }

        if (newDirs[0] != 0) // create new directories on the target path
        {
            memmove(newDirs + (secondPart - path), newDirs, strlen(newDirs) + 1);
            memmove(newDirs, path, secondPart - path);
            SalPathRemoveBackslash(newDirs);

            BOOL ok = TRUE;
            char* st = newDirs + (secondPart - path);
            while (1)
            {
                BOOL invalidPath = *st != 0 && *st <= ' ';
                char* slash = strchr(st, '\\');
                if (slash != NULL)
                {
                    if (slash > st && (*(slash - 1) <= ' ' || *(slash - 1) == '.'))
                        invalidPath = TRUE;
                    *slash = 0;
                }
                else
                {
                    if (*st != 0)
                    {
                        char* end = st + strlen(st) - 1;
                        if (*end <= ' ' || *end == '.')
                            invalidPath = TRUE;
                    }
                }
                if (invalidPath || !SalCreateDirectory(newDirs, NULL)) // W-backed, long-path capable (feature 027; was ANSI CreateDirectory)
                {
                    CSalHeapString textBuf; // the whole path
                    textBuf.Printf(LoadStrU8(IDS_CREATEDIRFAILED), newDirs.Get());
                    SalMessageBox(parent, textBuf.Get() != NULL ? textBuf.Get() : GetErrorText(ERROR_NOT_ENOUGH_MEMORY), errorTitle, MB_OK | MB_ICONEXCLAMATION);
                    ok = FALSE;
                    break;
                }
                if (slash != NULL)
                    *slash = '\\';
                else
                    break; // that was the last '\\'
                st = slash + 1;
            }

            // --- refresh non-automatically refreshed directories (takes place after stop-refresh
            // ends, so only after the operation is finished)
            memmove(changesRoot, path, secondPart - path);
            changesRoot[secondPart - path] = 0;
            // path change - creation of new subdirectories along the path (required even if
            // the new directories could not be created) - change without subdirectories (only subdirectories were being created)
            MainWindow->PostChangeOnPathNotification(changesRoot, FALSE);

            if (!ok)
            {
                char* e = path + strlen(path); // fix 'path' (joining 'path' and 'mask')
                if (e > path && *(e - 1) != '\\')
                    *e++ = '\\';
                if (e != mask)
                    memmove(e, mask, strlen(mask) + 1); // move the mask if needed
                return FALSE;                           // go back to the copy/move dialog
            }
        }
        return TRUE;
    }
    else
        return FALSE;
}

BOOL SalSplitGeneralPath(HWND parent, const char* title, const char* errorTitle, int selCount,
                         char* path, char* afterRoot, char* secondPart, BOOL pathIsDir, BOOL backslashAtEnd,
                         const char* dirName, const char* curPath, char*& mask, char* newDirs,
                         SGP_IsTheSamePathF isTheSamePathF)
{
    mask = NULL;
    CSalMaxPathBuffer tmpNewDirs; // feature 525: on the heap
    if (tmpNewDirs == NULL)
    {
        TRACE_E(LOW_MEMORY);
        if (newDirs != NULL)
            newDirs[0] = 0;
        SalMessageBox(parent, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), errorTitle, MB_OK | MB_ICONEXCLAMATION);
        if (backslashAtEnd)
            SalPathAddBackslash(path, SAL_MAX_PATH_UTF8); // as the other errors: back to the dialog with its path
        return FALSE;
    }
    tmpNewDirs[0] = 0;
    if (newDirs != NULL)
        newDirs[0] = 0;

    if (pathIsDir) // the existing part of the path is a directory
    {
        if (*secondPart != 0) // there is also a non-existent part of the path here
        {
            // analyze the non-existent part of the path - file/directory + mask?
            char* s = secondPart;
            BOOL hasMask = FALSE;
            char* maskFrom = secondPart;
            while (1)
            {
                while (*s != 0 && *s != '?' && *s != '*' && *s != '\\')
                    s++;
                if (*s == '\\')
                    maskFrom = ++s;
                else
                {
                    hasMask = (*s != 0);
                    break;
                }
            }

            if (maskFrom != secondPart) // there is some path before the mask
            {
                memcpy(tmpNewDirs, secondPart, maskFrom - secondPart);
                tmpNewDirs[maskFrom - secondPart] = 0;
            }

            if (hasMask)
            {
                // ensure the split into a path (ending with a backslash) and a mask
                memmove(maskFrom + 1, maskFrom, strlen(maskFrom) + 1);
                *maskFrom++ = 0;

                mask = maskFrom;
            }
            else
            {
                if (!backslashAtEnd) // name only (mask without '*' and '?')
                {
                    if (selCount > 1 &&
                        SalMessageBox(parent, LoadStrU8(IDS_MOVECOPY_NONSENSE), title,
                                      MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
                    {
                        return FALSE; // go back to the copy/move dialog
                    }

                    // ensure the split into a path (ending with a backslash) and a mask
                    memmove(maskFrom + 1, maskFrom, strlen(maskFrom) + 1);
                    *maskFrom++ = 0;

                    mask = maskFrom;
                }
                else // name with a trailing slash -> directory
                {
                    SalPathAppend(tmpNewDirs, maskFrom, SAL_MAX_PATH_UTF8);
                    SalPathAddBackslash(path, SAL_MAX_PATH_UTF8); // the path must always end with a backslash; make sure it does...
                    mask = path + strlen(path) + 1;
                    strcpy(mask, "*.*");
                }
            }
            CutSpacesFromBothSides(mask); // spaces at the beginning and end of the mask must be removed at all costs; they only cause trouble

            if (tmpNewDirs[0] != 0) // there are still new directories to create
            {
                if (newDirs != NULL) // creation is supported
                {
                    strcpy(newDirs, tmpNewDirs);
                    memmove(tmpNewDirs, path, secondPart - path);
                    strcpy(tmpNewDirs + (secondPart - path), newDirs);
                    SalPathRemoveBackslash(tmpNewDirs);

                    if (Configuration.CnfrmCreatePath) // ask whether the path should be created
                    {
                        BOOL dontShow = FALSE;
                        CSalHeapString textBuf; // the whole path
                        BOOL textOK = textBuf.Printf(LoadStrU8(IDS_MOVECOPY_CREATEPATH), tmpNewDirs.Get());

                        MSGBOXEX_PARAMS params;
                        memset(&params, 0, sizeof(params));
                        params.HParent = parent;
                        params.Flags = MSGBOXEX_YESNO | MSGBOXEX_ICONQUESTION | MSGBOXEX_SILENT | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_HINT;
                        params.Caption = title;
                        params.Text = textBuf.Text();
                        params.CheckBoxText = LoadStrU8(IDS_MOVECOPY_CREATEPATH_CNFRM);
                        params.CheckBoxValue = &dontShow;
                        BOOL cont = !textOK || SalMessageBoxEx(&params) != IDYES; // low memory: nothing is created unasked
                        if (textOK)
                            Configuration.CnfrmCreatePath = !dontShow;
                        if (cont)
                        {
                            char* e = path + strlen(path); // fix 'path' (combination of 'path' and 'mask')
                            if (e > path && *(e - 1) != '\\')
                                *e++ = '\\';
                            if (e != mask)
                                memmove(e, mask, strlen(mask) + 1); // move the mask if necessary
                            return FALSE;                           // go back to the copy/move dialog
                        }
                    }
                }
                else
                {
                    SalMessageBox(parent, LoadStrU8(IDS_TARGETPATHMUSTEXIST), errorTitle, MB_OK | MB_ICONEXCLAMATION);
                    char* e = path + strlen(path); // fix 'path' (combination of 'path' and 'mask')
                    if (e > path && *(e - 1) != '\\')
                        *e++ = '\\';
                    if (e != mask)
                        memmove(e, mask, strlen(mask) + 1); // move the mask if necessary
                    return FALSE;                           // go back to the copy/move dialog
                }
            }
            return TRUE; // leave the Copy/Move dialog loop and perform the operation
        }
        else // there is no non-existent part of the path (the specified path exists completely)
        {
            if (dirName != NULL && curPath != NULL &&
                !backslashAtEnd && selCount <= 1) // without '\\' at the end of the path (force directory) + one source
            {
                char* name = path + strlen(path);
                while (name >= afterRoot && *(name - 1) != '\\')
                    name--;
                if (name >= afterRoot && *name != 0)
                {
                    *(name - 1) = 0;
                    // feature 092: "the same name except for letter case" by the file system's rule -
                    // with the code-page byte fold, renaming a directory "Č" to "č" was not seen as a rename
                    if (SalNameEqualOrdinalCI(dirName, -1, name, -1) &&
                        (isTheSamePathF != NULL && isTheSamePathF(path, curPath) ||
                         isTheSamePathF == NULL && IsTheSamePath(path, curPath)))
                    { // renaming a directory to the same name (except for letter case, identity is possible)
                        // ensure the split into a path (ending with a backslash) and a mask
                        memmove(name + 1, name, strlen(name) + 1);
                        *(name - 1) = '\\';
                        *name++ = 0;

                        mask = name;
                        // CutSpacesFromBothSides(mask); // cannot do that here: a directory with exactly this name exists; removing the spaces would point to a different directory (not a problem: the "invalid" directory already existed before the operation, nothing new "invalid" will be created)
                        return TRUE; // leave the Copy/Move dialog loop and perform the operation
                    }
                    *(name - 1) = '\\';
                }
            }

            // simple target path with a universal mask
            SalPathAddBackslash(path, SAL_MAX_PATH_UTF8); // the path must always end with a backslash; make sure it does... (feature 014: long-path capable)
            mask = path + strlen(path) + 1;
            strcpy(mask, "*.*");
            return TRUE; // leave the Copy/Move dialog loop and perform the operation
        }
    }
    else // file overwrite - 'secondPart' points to the file name in the 'path'
    {
        char* nameEnd = secondPart;
        while (*nameEnd != 0 && *nameEnd != '\\')
            nameEnd++;
        if (*nameEnd == 0 && !backslashAtEnd) // renaming/overwriting an existing file
        {
            if (selCount > 1 &&
                SalMessageBox(parent, LoadStrU8(IDS_MOVECOPY_NONSENSE), title,
                              MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
            {
                return FALSE; // go back to the copy/move dialog
            }

            // ensure the split into a path (ending with a backslash) and a mask
            memmove(secondPart + 1, secondPart, strlen(secondPart) + 1);
            *secondPart++ = 0;

            mask = secondPart;
            // CutSpacesFromBothSides(mask); // cannot do that here: a file with exactly this name exists; removing the spaces would point to a different file (not a problem: the "invalid" file already existed before the operation, nothing new "invalid" will be created)
            return TRUE; // leave the Copy/Move dialog loop and perform the operation
        }
        else // path into the archive? not possible here...
        {
            SalMessageBox(parent, LoadStrU8(IDS_ARCPATHNOTSUPPORTED), errorTitle, MB_OK | MB_ICONEXCLAMATION);
            if (backslashAtEnd)
                SalPathAddBackslash(path, SAL_MAX_PATH_UTF8); // if the '\\' was trimmed, add it back (feature 014: long-path capable)
            return FALSE;                                     // go back to the copy/move dialog
        }
    }
}

void MakeCopyWithBackslashIfNeeded(const char*& name, CSalHeapString& nameCopy)
{
    int nameLen = (int)strlen(name);
    if (nameLen > 0 && (name[nameLen - 1] <= ' ' || name[nameLen - 1] == '.'))
    {
        // feature 525: a path of any length (one of 780 or more bytes was left without the backslash)
        if (!nameCopy.Copy(name, 1))
        {
            name = ""; // low memory: the caller's file operation fails; the name as it is could mean another item
            return;
        }
        nameCopy.Get()[nameLen] = '\\';
        nameCopy.Get()[nameLen + 1] = 0;
        name = nameCopy.Get();
    }
}

BOOL NameEndsWithBackslash(const char* name)
{
    int nameLen = (int)strlen(name);
    return nameLen > 0 && name[nameLen - 1] == '\\';
}

BOOL FileNameIsInvalid(const char* name, BOOL isFullName, BOOL ignInvalidName)
{
    const char* s = name;
    if (isFullName && (*s >= 'a' && *s <= 'z' || *s >= 'A' && *s <= 'Z') && *(s + 1) == ':')
        s += 2;
    while (*s != 0 && *s != ':')
        s++;
    if (*s == ':')
        return TRUE;
    if (ignInvalidName)
        return FALSE; // periods and spaces at the end do not concern us now (a directory of that name can exist on the disk)
    int nameLen = (int)(s - name);
    return nameLen > 0 && (name[nameLen - 1] <= ' ' || name[nameLen - 1] == '.');
}

// SalMoveFile: since feature 004 implemented in src/common/salfileio.cpp on the
// W-API layer (long paths + Unicode names + the Novell read-only retry)

void RecognizeFileType(HWND parent, const char* pattern, int patternLen, BOOL forceText,
                       BOOL* isText, char* codePage)
{
    CodeTables.Init(parent);
    CodeTables.RecognizeFileType(pattern, patternLen, forceText, isText, codePage);
}

//*****************************************************************************
//
// CSystemPolicies
//

CSystemPolicies::CSystemPolicies()
    : RestrictRunList(10, 50), DisallowRunList(10, 50)
{
    // enable everything
    EnableAll();
}

CSystemPolicies::~CSystemPolicies()
{
    // release the lists
    EnableAll();
}

void CSystemPolicies::EnableAll()
{
    NoRun = 0;
    NoDrives = 0;
    //NoViewOnDrive = 0;
    NoFind = 0;
    NoShellSearchButton = 0;
    NoNetHood = 0;
    //NoEntireNetwork = 0;
    //NoComputersNearMe = 0;
    NoNetConnectDisconnect = 0;
    RestrictRun = 0;
    DisallowRun = 0;
    NoDotBreakInLogicalCompare = 0;

    // release the lists of allocated strings

    int i;
    for (i = 0; i < RestrictRunList.Count; i++)
        if (RestrictRunList[i] != NULL)
            free(RestrictRunList[i]);
    RestrictRunList.DetachMembers();

    for (i = 0; i < DisallowRunList.Count; i++)
        if (DisallowRunList[i] != NULL)
            free(DisallowRunList[i]);
    DisallowRunList.DetachMembers();
}

BOOL CSystemPolicies::LoadList(TDirectArray<char*>* list, HKEY hRootKey, const char* keyName)
{
    HKEY hKey;
    if (OpenKeyAux(NULL, hRootKey, keyName, hKey))
    {
        DWORD values;
        DWORD res = RegQueryInfoKey(hKey, NULL, 0, 0, NULL, NULL, NULL, &values, NULL,
                                    NULL, NULL, NULL);
        if (res == ERROR_SUCCESS)
        {
            int i;
            for (i = 0; i < (int)values; i++)
            {
                // feature 445: read wide and kept in UTF-8 - GetMyCanRun gets UTF-8 names (the command
                // line, the Command Shell, the associations); the code-page read never matched a program
                // name outside ASCII. The value-name buffer held one character, so the entries named
                // "10" and up (ERROR_MORE_DATA) were skipped.
                WCHAR valueName[256];
                DWORD valueNameLen = _countof(valueName);
                DWORD type;
                WCHAR data[2 * MAX_PATH + 1];
                DWORD dataLen = 2 * MAX_PATH * sizeof(WCHAR);
                res = RegEnumValueW(hKey, i, valueName, &valueNameLen, NULL, &type, (BYTE*)data, &dataLen);
                if (res == ERROR_SUCCESS && type == REG_SZ)
                {
                    data[dataLen / sizeof(WCHAR)] = 0; // a value stored without its terminator
                    char* appName = SalWToU8Alloc(data);
                    if (appName == NULL)
                    {
                        CloseKeyAux(hKey);
                        return FALSE;
                    }
                    list->Add(appName);
                    if (!list->IsGood())
                    {
                        list->ResetState();
                        free(appName);
                        CloseKeyAux(hKey);
                        return FALSE;
                    }
                }
            }
        }
        CloseKeyAux(hKey);
    }
    return TRUE;
}

BOOL CSystemPolicies::FindNameInList(TDirectArray<char*>* list, const char* name, int nameLen)
{
    int i;
    for (i = 0; i < list->Count; i++)
        if (SalNameEqualOrdinalCI(list->At(i), -1, name, nameLen)) // feature 445: UTF-8 names, the file system's rule
            return TRUE;
    return FALSE;
}

BOOL CSystemPolicies::GetMyCanRun(const char* fileName)
{
    const char* p = strrchr(fileName, '\\');
    if (p == NULL)
        p = fileName;
    else
        p++;
    // skip spaces from the left
    while (*p != 0 && *p == ' ')
        p++;
    // trim spaces from the right
    size_t len = strlen(p);
    while (len > 0 && p[len - 1] == ' ')
        len--;
    // feature 445 (review 3): the name is compared whole, however long - a name of MAX_PATH bytes or more
    // (about 87 CJK letters in UTF-8) skipped the DisallowRun list before (RestrictRun refused it, as it
    // still does when the name is not listed)
    if (len > INT_MAX)
        return RestrictRun == 0 && DisallowRun == 0;
    if (DisallowRun != 0)
    {
        if (FindNameInList(&DisallowRunList, p, (int)len))
            return FALSE;
    }
    if (RestrictRun != 0)
    {
        if (!FindNameInList(&RestrictRunList, p, (int)len))
            return FALSE;
    }
    return TRUE;
}

void CSystemPolicies::LoadFromRegistry()
{
    // enable everything
    EnableAll();

    // retrieve the restrictions
    const char* explorerKey = "Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer";
#ifdef _DEBUG
    // probe seam, Debug builds only (feature 445): TC_PROBE_POLICIES_KEY=<a key under HKCU> is read
    // instead of the Explorer policy key - a standard user cannot write the real one, and the probe
    // drives the list loader and GetMyCanRun (specs/445-env-vars-wide/probe/env445_probe.ps1)
    char seamKey[200];
    DWORD seamLen = GetEnvironmentVariableA("TC_PROBE_POLICIES_KEY", seamKey, sizeof(seamKey));
    if (seamLen > 0 && seamLen < sizeof(seamKey))
        explorerKey = seamKey;
#endif
    char listKey[260];
    HKEY hKey;
    if (OpenKeyAux(NULL, HKEY_CURRENT_USER, explorerKey, hKey)) // portable: system read
    {
        // according to MSDN the values can be of type DWORD or BINARY:
        // It is a REG_DWORD or 4-byte REG_BINARY data value, found under the same key.
        GetValueDontCheckTypeAux(hKey, "NoRun", /*REG_DWORD,*/ &NoRun, sizeof(DWORD));
        GetValueDontCheckTypeAux(hKey, "NoDrives", /*REG_DWORD,*/ &NoDrives, sizeof(DWORD));
        //GetValueDontCheckTypeAux(hKey, "NoViewOnDrive", /*REG_DWORD,*/ &NoViewOnDrive, sizeof(DWORD));
        GetValueDontCheckTypeAux(hKey, "NoFind", /*REG_DWORD,*/ &NoFind, sizeof(DWORD));
        GetValueDontCheckTypeAux(hKey, "NoShellSearchButton", /*REG_DWORD,*/ &NoShellSearchButton, sizeof(DWORD));
        GetValueDontCheckTypeAux(hKey, "NoNetHood", /*REG_DWORD,*/ &NoNetHood, sizeof(DWORD));
        //GetValueDontCheckTypeAux(hKey, "NoComputersNearMe", /*REG_DWORD,*/ &NoComputersNearMe, sizeof(DWORD));
        GetValueDontCheckTypeAux(hKey, "NoNetConnectDisconnect", /*REG_DWORD,*/ &NoNetConnectDisconnect, sizeof(DWORD));
        GetValueDontCheckTypeAux(hKey, "RestrictRun", /*REG_DWORD,*/ &RestrictRun, sizeof(DWORD));
        sprintf(listKey, "%s\\RestrictRun", explorerKey);
        if (RestrictRun && !LoadList(&RestrictRunList, HKEY_CURRENT_USER, listKey)) // portable: system read
            RestrictRun = 0; // low memory; disable this option
        GetValueDontCheckTypeAux(hKey, "DisallowRun", /*REG_DWORD,*/ &DisallowRun, sizeof(DWORD));
        sprintf(listKey, "%s\\DisallowRun", explorerKey);
        if (DisallowRun && !LoadList(&DisallowRunList, HKEY_CURRENT_USER, listKey)) // portable: system read
            DisallowRun = 0; // low memory; disable this option
        CloseKeyAux(hKey);
    }

    //  if (OpenKeyAux(NULL, HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Network", hKey))
    //  {
    //GetValueDontCheckTypeAux(hKey, "NoEntireNetwork", /*REG_DWORD,*/ &NoEntireNetwork, sizeof(DWORD));
    //    CloseKeyAux(hKey);
    //  }

    if (OpenKeyAux(NULL, HKEY_CURRENT_USER, "SOFTWARE\\Policies\\Microsoft\\Windows\\Explorer", hKey)) // portable: system read
    {
        GetValueDontCheckTypeAux(hKey, "NoDotBreakInLogicalCompare", /*REG_DWORD,*/ &NoDotBreakInLogicalCompare, sizeof(DWORD));
        CloseKeyAux(hKey);
    }
    if (OpenKeyAux(NULL, HKEY_LOCAL_MACHINE, "SOFTWARE\\Policies\\Microsoft\\Windows\\Explorer", hKey))
    {
        GetValueDontCheckTypeAux(hKey, "NoDotBreakInLogicalCompare", /*REG_DWORD,*/ &NoDotBreakInLogicalCompare, sizeof(DWORD));
        CloseKeyAux(hKey);
    }
}

BOOL SalGetFileSize(HANDLE file, CQuadWord& size, DWORD& err)
{
    CALL_STACK_MESSAGE1("SalGetFileSize(, ,)");
    if (file == NULL || file == INVALID_HANDLE_VALUE)
    {
        TRACE_E("SalGetFileSize(): file handle is invalid!");
        err = ERROR_INVALID_HANDLE;
        size.Set(0, 0);
        return FALSE;
    }

    BOOL ret = FALSE;
    size.LoDWord = GetFileSize(file, &size.HiDWord);
    if ((size.LoDWord != INVALID_FILE_SIZE || (err = GetLastError()) == NO_ERROR))
    {
        ret = TRUE;
        err = NO_ERROR;
    }
    else
        size.Set(0, 0);
    return ret;
}

BOOL SalGetFileSize2(const char* fileName, CQuadWord& size, DWORD* err)
{
    HANDLE hFile = SalCreateFile(fileName, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 NULL, OPEN_EXISTING, 0, NULL); // W-backed, long-path capable (feature 027)
    if (hFile != INVALID_HANDLE_VALUE)
    {
        DWORD dummyErr;
        BOOL ret = SalGetFileSize(hFile, size, err != NULL ? *err : dummyErr);
        HANDLES(CloseHandle(hFile));
        return ret;
    }
    if (err != NULL)
        *err = GetLastError();
    size.Set(0, 0);
    return FALSE;
}

// SalGetFileAttributes: since feature 004 implemented in src/common/salfileio.cpp
// on the W-API layer (extended-length paths make the old trailing space/period
// workaround unnecessary)

BOOL ClearReadOnlyAttr(const char* name, DWORD attr)
{
    if (attr == -1)
        attr = SalGetFileAttributes(name);
    if (attr != INVALID_FILE_ATTRIBUTES)
    {
        // clear only the RO flag (for hard links it changes the attributes of the other hard links to the same file, so keep it to the minimum)
        if ((attr & FILE_ATTRIBUTE_READONLY) != 0)
        {
            if (!SalSetFileAttributes(name, attr & ~FILE_ATTRIBUTE_READONLY))
                TRACE_E("ClearReadOnlyAttr(): error setting attrs (0x" << std::hex << (attr & ~FILE_ATTRIBUTE_READONLY) << std::dec << "): " << name);
            return TRUE;
        }
    }
    else
    {
        TRACE_E("ClearReadOnlyAttr(): error getting attrs: " << name);
        if (!SalSetFileAttributes(name, FILE_ATTRIBUTE_ARCHIVE)) // cannot read attributes; try at least to write them (we no longer care whether it is needed)
            TRACE_E("ClearReadOnlyAttr(): error setting attrs (FILE_ATTRIBUTE_ARCHIVE): " << name);
        return TRUE;
    }
    return FALSE;
}

BOOL IsNetworkProviderDrive(const char* path, DWORD providerType)
{
    // feature 520: the wide enumeration (SalEnumNetDisksU8) - the code-page one gave the remote
    // name of a share outside the code page as '?', so a UTF-8 UNC path never matched it
    struct CProviderCtx
    {
        const char* Path;
        char* Provider; // malloc'd provider name of the matching connection
    } ctx;
    ctx.Path = path;
    ctx.Provider = NULL;
    DWORD err = SalEnumNetDisksU8(RESOURCE_CONNECTED, RESOURCEUSAGE_CONNECTABLE,
                                  [](const char* local, const char* remote, const char* provider, void* param) -> BOOL
                                  {
        CProviderCtx* c = (CProviderCtx*)param;
        BOOL match;
        if (c->Path[0] == '\\')
            match = remote != NULL && HasTheSameRootPath(c->Path, remote);
        else
        {
            match = local != NULL &&
                    // encoding-check: allow acp-byte-table-on-name - two drive letters ("X:" of a mapped network drive)
                    LowerCase[(BYTE)c->Path[0]] == LowerCase[(BYTE)local[0]];
        }
        if (match && provider != NULL)
        {
            c->Provider = _strdup(provider);
            return FALSE; // found: the enumeration ends
        }
        return !match; },
                                  &ctx);
    if (err == NO_ERROR && ctx.Provider != NULL)
    {
        WCHAR* providerW = SalU8ToWAlloc(ctx.Provider, -1);
        free(ctx.Provider);
        if (providerW != NULL)
        {
            NETINFOSTRUCT ni;
            memset(&ni, 0, sizeof(ni));
            ni.cbStructure = sizeof(ni);
            DWORD infoErr = WNetGetNetworkInformationW(providerW, &ni);
            free(providerW);
            if (infoErr == NO_ERROR)
                return ni.wNetType == HIWORD(providerType);
        }
    }
    else
        free(ctx.Provider);
    return FALSE;
}

BOOL IsNOVELLDrive(const char* path)
{
    return IsNetworkProviderDrive(path, WNNC_NET_NETWARE);
}

BOOL IsLantasticDrive(const char* path, char* lastLantasticCheckRoot, BOOL& lastIsLantasticPath)
{
    if (lastLantasticCheckRoot[0] != 0 &&
        HasTheSameRootPath(lastLantasticCheckRoot, path))
    {
        return lastIsLantasticPath;
    }

    GetRootPath(lastLantasticCheckRoot, path);
    lastIsLantasticPath = FALSE;
    if (path[0] != '\\') // not UNC - it may not be a network path (it cannot be LANTASTIC)
    {
        if (SalGetDriveTypeU8(lastLantasticCheckRoot) != DRIVE_REMOTE)
            return FALSE; // not a network path
    }

    return lastIsLantasticPath = IsNetworkProviderDrive(lastLantasticCheckRoot, WNNC_NET_LANTASTIC);
}

BOOL IsNetworkPath(const char* path)
{
    if (path[0] != '\\' || path[1] != '\\')
    {
        char root[SAL_ROOT_PATH_SIZE];
        GetRootPath(root, path, _countof(root));
        return SalGetDriveTypeU8(root) == DRIVE_REMOTE;
    }
    else
        return TRUE; // a UNC path is always a network path
}

HCURSOR SetHandCursor()
{
    // use the system cursor -- avoid unnecessary
    // flickering when changing the cursor
    return SetCursor(LoadCursor(NULL, IDC_HAND));
}

void WaitForESCRelease()
{
    int c = 20; // wait up to 1/5 second for ESC to be released (so ESC in the dialog does not immediately interrupt reading the directory)
    while (c--)
    {
        if ((GetAsyncKeyState(VK_ESCAPE) & 0x8001) == 0)
            break;
        Sleep(10);
    }
}

void GetListViewContextMenuPos(HWND hListView, POINT* p)
{
    if (ListView_GetItemCount(hListView) == 0)
    {
        p->x = 0;
        p->y = 0;
        ClientToScreen(hListView, p);
        return;
    }
    int focIndex = ListView_GetNextItem(hListView, -1, LVNI_FOCUSED);
    if (focIndex != -1)
    {
        if ((ListView_GetItemState(hListView, focIndex, LVNI_SELECTED) & LVNI_SELECTED) == 0)
            focIndex = ListView_GetNextItem(hListView, -1, LVNI_SELECTED);
    }
    RECT cr;
    GetClientRect(hListView, &cr);
    RECT r;
    ListView_GetItemRect(hListView, 0, &r, LVIR_LABEL);
    p->x = r.left;
    if (p->x < 0)
        p->x = 0;
    if (focIndex != -1)
        ListView_GetItemRect(hListView, focIndex, &r, LVIR_BOUNDS);
    if (focIndex == -1 || r.bottom < 0 || r.bottom > cr.bottom)
        r.bottom = 0;
    p->y = r.bottom;
    ClientToScreen(hListView, p);
}

BOOL IsDeviceNameAux(const char* s, const char* end)
{
    while (end > s && *(end - 1) <= ' ')
        end--;
    // check whether it is a reserved name
    static const char* dev1_arr[] = {"CON", "PRN", "AUX", "NUL", NULL};
    if (end - s == 3)
    {
        const char** dev1 = dev1_arr;
        while (*dev1 != NULL)
            if (strnicmp(s, *dev1++, 3) == 0)
                return TRUE;
    }
    // check whether it is a reserved name followed by the digit '1'..'9'
    static const char* dev2_arr[] = {"COM", "LPT", NULL};
    if (end - s == 4 && *(end - 1) >= '1' && *(end - 1) <= '9')
    {
        const char** dev2 = dev2_arr;
        while (*dev2 != NULL)
            if (strnicmp(s, *dev2++, 3) == 0)
                return TRUE;
    }
    return FALSE;
}

BOOL SalIsValidFileNameComponent(const char* fileNameComponent)
{
    const char* start = fileNameComponent;
    // test white-spaces at the beginning (Petr: commented out because spaces at the beginning of file and directory names are simply allowed)
    // if (*start != 0 && *start <= ' ') return FALSE;

    // feature 222: the length a Windows file system takes - 255 UTF-16 units (it was 256 BYTES: a
    // name of 86 CJK letters or 128 Cyrillic ones was "invalid")
    const char* s = fileNameComponent + strlen(fileNameComponent);
    if (SalNameTooLongForFileSystemU8(fileNameComponent))
        return FALSE;
    // test white-spaces and '.' at the end of the name (the file system would trim them)
    s--;
    if (s >= start && (*s <= ' ' || *s == '.'))
        return FALSE;

    BOOL testSimple = TRUE;
    BOOL simple = TRUE; // TRUE = risk of "lpt1", "prn" and other critical names, better append '_'
    BOOL wasSpace = FALSE;

    while (*fileNameComponent != 0)
    {
        if (testSimple && *fileNameComponent > ' ' &&
            (*fileNameComponent < 'a' || *fileNameComponent > 'z') &&
            (*fileNameComponent < 'A' || *fileNameComponent > 'Z') &&
            (*fileNameComponent < '0' || *fileNameComponent > '9'))
        {
            simple = FALSE; // both "prn.txt" and "prn  .txt" are reserved names
            testSimple = FALSE;
            if (*fileNameComponent == '.' && fileNameComponent > start &&
                IsDeviceNameAux(start, fileNameComponent))
            {
                return FALSE;
            }
        }
        if (*fileNameComponent <= ' ')
        {
            wasSpace = TRUE;
            if (*fileNameComponent != ' ')
                return FALSE; // disallowed white-space
        }
        else
        {
            if (testSimple && wasSpace)
            {
                simple = FALSE; // "prn bla.txt" is not a reserved name
                testSimple = FALSE;
            }
        }
        switch (*fileNameComponent)
        {
        case '*':
        case '?':
        case '\\':
        case '/':
        case '<':
        case '>':
        case '|':
        case '"':
        case ':':
            return FALSE; // invalid character
        }
        fileNameComponent++;
    }
    if (simple && IsDeviceNameAux(start, fileNameComponent))
        return FALSE; // simple name + device
    return TRUE;
}

void SalMakeValidFileNameComponent(char* fileNameComponent)
{
    char* start = fileNameComponent;
    BOOL testSimple = TRUE;
    BOOL simple = TRUE; // TRUE = risk of "lpt1", "prn" and other critical names, better append '_'
    BOOL wasSpace = FALSE;
    // removal of leading white-spaces (Petr: commented out because spaces at the beginning of file and directory names are simply allowed)
    /*
  while (*start != 0 && *start <= ' ') start++;
  if (start > fileNameComponent)
  {
    memmove(fileNameComponent, start, strlen(start) + 1);
    start = fileNameComponent;
  }
*/
    // trim to 255 UTF-16 units and to MAX_PATH-4 bytes (the callers' buffers - the plug-in
    // contract says at most MAX_PATH bytes are used; a reserved name grows by one byte below);
    // feature 222: at a whole character (it cut a letter in two)
    int keep = SalNamePrefixBytesU8(fileNameComponent, SAL_NAME_MAX_UTF16_UNITS, MAX_PATH - 4);
    char* s = fileNameComponent + strlen(fileNameComponent);
    if (fileNameComponent + keep < s)
    {
        s = fileNameComponent + keep;
        *s = 0;
    }
    // trim white-spaces and '.' at the end of the name (the file system would do it anyway, so it will be clear immediately)
    s--;
    while (s >= start && (*s <= ' ' || *s == '.'))
        s--;
    if (s >= start)
        *(s + 1) = 0;
    else // empty string or a sequence of '.' characters and white-spaces -> replace with the name "_" (the system trims all of this as well)
    {
        strcpy(start, "_");
        simple = FALSE;
        testSimple = FALSE;
    }

    while (*fileNameComponent != 0)
    {
        if (testSimple && *fileNameComponent > ' ' &&
            (*fileNameComponent < 'a' || *fileNameComponent > 'z') &&
            (*fileNameComponent < 'A' || *fileNameComponent > 'Z') &&
            (*fileNameComponent < '0' || *fileNameComponent > '9'))
        {
            simple = FALSE; // both "prn.txt" and "prn  .txt" are reserved names
            testSimple = FALSE;
            if (*fileNameComponent == '.' && fileNameComponent > start &&
                IsDeviceNameAux(start, fileNameComponent))
            {
                *fileNameComponent++ = '_';
                int len = (int)strlen(fileNameComponent);
                if ((fileNameComponent - start) + len + 1 > MAX_PATH - 4)
                    len = (int)(MAX_PATH - 4 - ((fileNameComponent - start) + 1));
                if (len > 0)
                {
                    memmove(fileNameComponent + 1, fileNameComponent, len);
                    *(fileNameComponent + len + 1) = 0;
                    *fileNameComponent = '.';
                }
                else
                {
                    *fileNameComponent = 0; // for names like "prn          .txt" (with multiple spaces)
                    break;
                }
            }
        }
        if (*fileNameComponent <= ' ')
        {
            wasSpace = TRUE;
            *fileNameComponent = ' '; // replace all white-spaces with ' '
        }
        else
        {
            if (testSimple && wasSpace)
            {
                simple = FALSE; // "prn bla.txt" is not a reserved name
                testSimple = FALSE;
            }
        }
        switch (*fileNameComponent)
        {
        case '*':
        case '?':
        case '\\':
        case '/':
        case '<':
        case '>':
        case '|':
        case '"':
        case ':':
            *fileNameComponent = '_';
            break;
        }
        fileNameComponent++;
    }
    if (simple && IsDeviceNameAux(start, fileNameComponent)) // append '_' to simple names
    {
        *fileNameComponent++ = '_';
        *fileNameComponent = 0;
    }
}

typedef struct tagTHREADNAME_INFO
{
    DWORD dwType;     // must be 0x1000
    LPCSTR szName;    // pointer to name (in user addr space)
    DWORD dwThreadID; // thread ID (-1=caller thread)
    DWORD dwFlags;    // reserved for future use, must be zero
} THREADNAME_INFO;

void SetThreadNameInVC(LPCSTR szThreadName)
{
    THREADNAME_INFO info;
    info.dwType = 0x1000;
    info.szName = szThreadName;
    info.dwThreadID = -1 /* caller thread */;
    info.dwFlags = 0;

    __try
    {
        RaiseException(0x406D1388, 0, sizeof(info) / sizeof(DWORD), (ULONG_PTR*)&info);
    }
    __except (EXCEPTION_CONTINUE_EXECUTION)
    {
    }
}

void SetThreadNameInVCAndTrace(const char* name)
{
    SetTraceThreadName(name);
    SetThreadNameInVC(name);
}

// feature 188: the same for the other users of SHGetFolderPath A (the Dropbox and Google Drive
// detection): the code-page path failed the UTF-8 facade for an account name with diacritics
BOOL SalGetFolderPathU8(int csidl, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    WCHAR pathW[MAX_PATH];
    if (SHGetFolderPathW(NULL, csidl, NULL, 0 /* SHGFP_TYPE_CURRENT */, pathW) != S_OK)
        return FALSE;
    if (SalWToU8(pathW, -1, buf, bufSize) == 0)
    {
        buf[0] = 0;
        return FALSE;
    }
    return TRUE;
}

// feature 069 (F-P1-08): the ANSI SHGetFolderPath returns %APPDATA% through the
// code page, and this value is then handed to the strict UTF-8 facade
// (FileExists / SalGetFileAttributes) - so on an account whose name is not
// ASCII (Jiri, Sarka, Kovacs with diacritics) nothing under that folder was
// ever found: an auto-import config.reg placed there was ignored.  The write
// side converts with it, because the ANSI pair could create a directory it
// could then never read back.
BOOL GetOurPathInRoamingAPPDATA(char* buf, int bufSize)
{
#ifdef TC_PORTABLE
    // feature 428: the portable edition's own folder is settings\ next to the program (the default
    // folder of Export Configuration); a path that does not fit is refused, never cut
    const char* settings = PortableStore_SettingsDirU8();
    if (settings == NULL || settings[0] == 0 || strlen(settings) >= (size_t)bufSize)
        return FALSE;
    memcpy(buf, settings, strlen(settings) + 1);
    return TRUE;
#endif
    WCHAR pathW[MAX_PATH];
    if (SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0 /* SHGFP_TYPE_CURRENT */, pathW) == S_OK &&
        SalWToU8(pathW, -1, buf, bufSize) != 0)
    {
        // feature 524: the folder in as many bytes as the caller holds (a profile folder of
        // CJK letters has more than MAX_PATH bytes long before it reaches 259 units)
        return SalPathAppend(buf, "Tandem Commander", bufSize);
    }
    // feature 520: no code-page retry - a folder the UTF-8 facade could never read back
    buf[0] = 0;
    return FALSE;
}

BOOL CreateOurPathInRoamingAPPDATA(char* buf, int bufSize)
{
    if (buf != NULL)
        buf[0] = 0;
    // feature 525: the folder of any length (in MAX_PATH bytes a profile of 87+ CJK letters did not
    // fit); feature 428: in the portable edition it is settings\ next to the program
    CSalMaxPathBuffer path;
    if (path == NULL || !GetOurPathInRoamingAPPDATA(path, path.Size()))
        return FALSE;
    if (buf != NULL && (int)strlen(path) >= bufSize)
        return FALSE; // refused, never cut
    // feature 069 (F-P1-08): the same facade the read side uses, so what is created here can be
    // found again (feature 520: without the code-page retry)
    SalCreateDirectory(path, NULL); // if it fails (e.g. already exists), we do not care...
    if (buf != NULL)
        strcpy(buf, path);
    return TRUE;
}

void SlashesToBackslashesAndRemoveDups(char* path)
{
    char* s = path - 1; // convert '/' to '\\' and remove duplicate backslashes (except at the beginning, where they mean an UNC path or \\.\C:)
    while (*++s != 0)
    {
        if (*s == '/')
            *s = '\\';
        if (*s == '\\' && s > path + 1 && *(s - 1) == '\\')
        {
            memmove(s, s + 1, strlen(s + 1) + 1);
            s--;
        }
    }
}

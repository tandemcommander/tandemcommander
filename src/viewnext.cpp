// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 563: see viewnext.h. The copy is not made in the panel's answer to the viewer: that is given under
// FileNamesEnumDataSect, within one second and also inside a modal loop, and a copy from a phone takes seconds. A request is
// put into a queue and the main loop runs it where the program is idle (rule 421, as plugreq111.cpp).
// specs/563-phone-close-next-picture/research.md

#include "precomp.h"

#include <deque>
#include <memory>

#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "saliconset.h"
#include "salviewnext.h"
#include "viewnext.h"

// how long a request waits for the program to be idle
#define VIEWNEXT_BUSY_TIMEOUT 1500
// how many copies are kept for one viewer
#define VIEWNEXT_HELD 8

struct CViewNextRequest
{
    int SrcUID = -1;
    int Index = -1;
    std::string Item;
    HWND Viewer = NULL;
    CSalViewNextTicket Ticket;
    HANDLE Done = NULL;
    // result, valid once Done is set
    std::string Copy; // empty = none
    HANDLE Lock = NULL;

    ~CViewNextRequest()
    {
        if (Done != NULL)
            NOHANDLES(CloseHandle(Done));
        if (Lock != NULL) // nobody took it
        {
            SetEvent(Lock);
            NOHANDLES(CloseHandle(Lock));
        }
    }
};

typedef std::shared_ptr<CViewNextRequest> CViewNextRequestPtr;

static SRWLOCK ViewNextLock = SRWLOCK_INIT;
static std::deque<CViewNextRequestPtr> ViewNextQueue; // guarded by ViewNextLock
static volatile LONG ViewNextCount = 0;
static HWND volatile ViewNextWindow = NULL;
static CSalViewNextCopies ViewNextCopies; // main thread only

// The copy a viewer shows must stay in the disk cache: the cache deletes a file over its limit as soon as nobody holds it.
// The viewers give away the lock they were opened with when they go to another file. A viewer that finds out from the
// content whether it shows a file can ask for several before it shows one: not only the last copy is kept, the one on the
// screen must stay when the next is cancelled.
// No container: every thread of the program would allocate one when it starts, also those that end after the leak check.
struct CViewNextHeld
{
    HANDLE Locks[VIEWNEXT_HELD] = {}; // the oldest first
    int Count = 0;

    void Hold(HANDLE lock)
    {
        if (lock == NULL)
            return; // the file system keeps its file itself
        if (Count == VIEWNEXT_HELD)
            ReleaseOldest();
        Locks[Count++] = lock;
    }
    void ReleaseOldest()
    {
        SetEvent(Locks[0]); // the cache closes its own handle
        NOHANDLES(CloseHandle(Locks[0]));
        Count--;
        memmove(Locks, Locks + 1, Count * sizeof(Locks[0]));
    }
    ~CViewNextHeld() // the thread of the viewer ends
    {
        while (Count > 0)
            ReleaseOldest();
    }
};

static thread_local CViewNextHeld ViewNextHeld;

// hands the copy over instead of opening a viewer
class CSalamanderForViewNext : public CSalamanderForViewFileOnFS
{
public:
    CSalamanderForViewNext(CViewNextRequest* request) : CSalamanderForViewFileOnFS(FALSE, 0xFFFFFFFF), Request(request) {}

    virtual BOOL WINAPI OpenViewer(HWND parent, const char* fileName, HANDLE* fileLock, BOOL* fileLockOwner)
    {
        CALL_STACK_MESSAGE2("CSalamanderForViewNext::OpenViewer(, %s, ,)", fileName);
        if (fileLock != NULL)
            *fileLock = NULL;
        if (fileLockOwner != NULL)
            *fileLockOwner = FALSE;
        if (strlen(fileName) >= SAL_MAX_PATH_UTF8 || Request->Lock != NULL)
            return FALSE;
        if (fileLock != NULL && fileLockOwner != NULL)
        {
            HANDLE lock = NOHANDLES(CreateEvent(NULL, TRUE, FALSE, NULL));
            if (lock == NULL)
                return FALSE;
            HANDLE cacheLock = NULL;
            if (!HANDLES(DuplicateHandle(GetCurrentProcess(), lock, GetCurrentProcess(), &cacheLock, 0, FALSE, DUPLICATE_SAME_ACCESS)))
            {
                NOHANDLES(CloseHandle(lock));
                return FALSE;
            }
            Request->Lock = lock;
            *fileLock = cacheLock;
            *fileLockOwner = TRUE;
        }
        ViewNextAddCopy(Request->SrcUID, fileName, Request->Item.c_str());
        Request->Copy = fileName;
        return TRUE;
    }

private:
    CViewNextRequest* Request;
};

BOOL ViewNextFromPanel(CFilesWindow* panel)
{
    return panel != NULL && panel->Is(ptPluginFS) && panel->GetPluginFS()->NotEmpty() &&
           SalViewNextFS(SalIconSetPluginId(panel->GetPluginFS()->GetDLLName()));
}

void ViewNextAddCopy(int srcUID, const char* copy, const char* item)
{
    ViewNextCopies.Add(srcUID, copy, item);
}

const char* ViewNextItemOfCopy(int srcUID, const char* copy)
{
    return ViewNextCopies.Find(srcUID, copy);
}

BOOL ViewNextPending()
{
    return ViewNextCount > 0;
}

HWND ViewNextViewer()
{
    return ViewNextWindow;
}

void ViewNextRunOne()
{
    CALL_STACK_MESSAGE1("ViewNextRunOne()");
    CViewNextRequestPtr request;
    AcquireSRWLockExclusive(&ViewNextLock);
    if (!ViewNextQueue.empty())
    {
        request = ViewNextQueue.front();
        ViewNextQueue.pop_front();
        InterlockedDecrement(&ViewNextCount);
    }
    ReleaseSRWLockExclusive(&ViewNextLock);
    if (request == NULL || !request->Ticket.Take())
        return; // the viewer did not wait for it

    CFilesWindow* panel = NULL;
    if (MainWindow != NULL)
    {
        if (MainWindow->LeftPanel != NULL && MainWindow->LeftPanel->EnumFileNamesSourceUID == request->SrcUID)
            panel = MainWindow->LeftPanel;
        else if (MainWindow->RightPanel != NULL && MainWindow->RightPanel->EnumFileNamesSourceUID == request->SrcUID)
            panel = MainWindow->RightPanel;
    }
    if (ViewNextFromPanel(panel) && panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_VIEWFILE))
    {
        // the panel can have been refreshed since it answered
        CFileData* f = NULL;
        const char* item = request->Item.c_str();
        if (request->Index >= 0 && request->Index < panel->Files->Count && strcmp(panel->Files->At(request->Index).Name, item) == 0)
            f = &panel->Files->At(request->Index);
        for (int i = 0; f == NULL && i < panel->Files->Count; i++)
            if (strcmp(panel->Files->At(i).Name, item) == 0)
                f = &panel->Files->At(i);
        if (f != NULL)
        {
            HWND parent = request->Viewer != NULL && IsWindow(request->Viewer) ? request->Viewer : panel->HWindow;
            ViewNextWindow = parent;
            // a message of the file system belongs to the viewer and disables only that; the main window must not be used
            // meanwhile (its folder could be left and the plug-in unloaded while its code waits for the answer)
            const BOOL disable = MainWindow->HWindow != NULL && IsWindowEnabled(MainWindow->HWindow);
            if (disable)
                EnableWindow(MainWindow->HWindow, FALSE);
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL); // as CFilesWindow::ViewFile
            {
                CSalamanderForViewNext sal(request.get());
                panel->GetPluginFS()->ViewFile(panel->GetPluginFS()->GetPluginFSName(), parent, &sal, *f);
            }
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
            if (disable)
                EnableWindow(MainWindow->HWindow, TRUE);
            ViewNextWindow = NULL;
        }
    }
    SetEvent(request->Done);
}

// the thread's windows are drawn, no input is taken (as the phone panel waits, wpdsession.cpp)
static void ViewNextPaint()
{
    MSG msg;
    // Windows calls a window "not responding" when its thread asked for nothing in 5 seconds; asking for one kind of
    // messages does not count (562)
    PeekMessageW(&msg, NULL, 0, 0, PM_NOREMOVE);
    for (int i = 0; i < 30 && PeekMessageW(&msg, NULL, WM_PAINT, WM_PAINT, PM_REMOVE); i++)
    {
        if (msg.message == WM_QUIT) // (comes through every filter)
        {
            PostQuitMessage((int)msg.wParam);
            return;
        }
        DispatchMessageW(&msg);
    }
}

static BOOL CALLBACK ViewNextFindWindow(HWND wnd, LPARAM lParam)
{
    if (!IsWindowVisible(wnd) || !IsWindowEnabled(wnd) || GetWindow(wnd, GW_OWNER) != NULL)
        return TRUE;
    *(HWND*)lParam = wnd;
    return FALSE;
}

// the viewer is to be closed (the end of the program, its plug-in is being unloaded): the main thread waits for that and
// takes no request, and several commands typed ahead would each wait for the time limit
BOOL ViewNextClosing()
{
    MSG msg; // (also WM_QUIT is seen)
    if (GetCurrentThreadId() == MainThreadID)
        return FALSE;
    // twice: when a sent message waits too, the first call handles that one and can say that there is nothing (review 2)
    return PeekMessageW(&msg, NULL, WM_CLOSE, WM_CLOSE, PM_NOREMOVE | PM_QS_POSTMESSAGE) ||
           PeekMessageW(&msg, NULL, WM_CLOSE, WM_CLOSE, PM_NOREMOVE | PM_QS_POSTMESSAGE);
}

BOOL ViewNextGetCopy(int srcUID, int index, const char* item, char* copy)
{
    CALL_STACK_MESSAGE4("ViewNextGetCopy(%d, %d, %s,)", srcUID, index, item);
    copy[0] = 0;
    if (MainWindow == NULL || GetCurrentThreadId() == MainThreadID || ViewNextClosing())
        return FALSE; // (the main thread would wait for itself)

    CViewNextRequestPtr request = std::make_shared<CViewNextRequest>();
    request->SrcUID = srcUID;
    request->Index = index;
    request->Item = item;
    request->Viewer = GetActiveWindow();
    if (request->Viewer == NULL)
        EnumThreadWindows(GetCurrentThreadId(), ViewNextFindWindow, (LPARAM)&request->Viewer);
    request->Done = NOHANDLES(CreateEvent(NULL, TRUE, FALSE, NULL));
    if (request->Done == NULL)
        return FALSE;
    const BOOL inFront = request->Viewer != NULL && GetForegroundWindow() == request->Viewer;

    AcquireSRWLockExclusive(&ViewNextLock);
    ViewNextQueue.push_back(request);
    InterlockedIncrement(&ViewNextCount);
    ReleaseSRWLockExclusive(&ViewNextLock);
    PostMessage(MainWindow->HWindow, WM_USER_WAKEUP_FROM_IDLE, 0, 0); // the idle part runs the queue

    const ULONGLONG start = GetTickCount64();
    while (WaitForSingleObject(request->Done, 0) != WAIT_OBJECT_0)
    {
        MsgWaitForMultipleObjectsEx(1, &request->Done, 50, QS_PAINT | QS_SENDMESSAGE, 0);
        ViewNextPaint();
        const BOOL gone = request->Viewer != NULL && !IsWindow(request->Viewer); // (a viewer can take messages while it draws)
        if ((GetTickCount64() - start >= VIEWNEXT_BUSY_TIMEOUT || gone || ViewNextClosing()) && request->Ticket.Withdraw())
            return FALSE; // a dialog of the main window, another copy, ...
    }

    if (inFront) // the wait window or a message can have taken the front
    {
        HWND now = GetForegroundWindow();
        DWORD pid = 0;
        if (now != NULL && now != request->Viewer)
            GetWindowThreadProcessId(now, &pid);
        if (pid == GetCurrentProcessId())
            SetForegroundWindow(request->Viewer);
    }
    if (request->Copy.empty())
    {
        // the Esc that cancelled the copy would close the viewer, the other keys were meant for a file that did not come
        MSG msg;
        while (PeekMessageW(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
            {
                PostQuitMessage((int)msg.wParam);
                break;
            }
        }
        return FALSE;
    }
    ViewNextHeld.Hold(request->Lock);
    request->Lock = NULL;
    strcpy(copy, request->Copy.c_str()); // (its length was checked)
    return TRUE;
}

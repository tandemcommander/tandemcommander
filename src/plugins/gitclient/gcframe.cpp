// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcframe.cpp - the Git window: its thread, layout, tabs, opening a repository (discovery,
// ownership, trust), loading refs / status / history on workers, menus and the command dispatch.

#include "precomp.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcdarkmenu.h"
#include "gcdialogs.h"
#include "gcops.h"
#include "gcwatch.h"
#include "gcdiffwnd.h"
#include "gcsignin.h"
#include "gcform.h"

#include <uxtheme.h>
#include <dwmapi.h>

// ---------------------------------------------------------------------------
// workers

static CThreadQueue GcWorkerQueue("Git Client Workers");
static std::atomic<int> GcWorkerCount{0};

static std::mutex GcPendingLock;
static std::set<std::function<void()>*> GcPending; // posted, not yet run or freed

std::function<void()>* GcTakeAsync(LPARAM lParam)
{
    auto* fn = (std::function<void()>*)lParam;
    std::lock_guard<std::mutex> g(GcPendingLock);
    return GcPending.erase(fn) != 0 ? fn : nullptr;
}

bool GcPostAsync(HWND hwnd, std::function<void()> fn)
{
    if (hwnd == NULL)
        return false;
    auto* p = new std::function<void()>(std::move(fn));
    {
        std::lock_guard<std::mutex> g(GcPendingLock);
        GcPending.insert(p);
    }
    if (PostMessageW(hwnd, WM_GC_ASYNC, 0, (LPARAM)p))
        return true;
    delete GcTakeAsync((LPARAM)p);
    return false;
}

void GcDropQueuedAsync(HWND hwnd)
{
    MSG msg;
    while (PeekMessageW(&msg, hwnd, WM_GC_ASYNC, WM_GC_ASYNC, PM_REMOVE))
        delete GcTakeAsync(msg.lParam);
}

// the Git window is destroyed (WM_DESTROY): what is still queued for it is freed - its callbacks,
// and the questions still waiting are answered "no" (457). 458 (R7-3): DestroyWindow removes the
// messages posted to the window from the thread's queue (evidence/R7/purge.cpp: they never reach the
// loop's GcFreeDeadWindowMessage) - a question posted meanwhile kept its reference for ever, a path
// its string: they are taken out here. Once GcSignInWindowDestroyed has cleared the sessions' owner no
// question is posted to it any more (gccred.cpp posts under the session's lock). The count freed
int GcFrameDestroyDrain(HWND hwnd)
{
    GcDropQueuedAsync(hwnd);
    GcSignInWindowDestroyed(hwnd);
    int n = 0;
    MSG msg;
    while (PeekMessageW(&msg, hwnd, WM_GC_SIGNIN, WM_GC_SIGNIN, PM_REMOVE))
    {
        GcSignInFreeMessage(msg.lParam); // (answered "no")
        n++;
    }
    while (PeekMessageW(&msg, hwnd, WM_GC_OPENPATH, WM_GC_OPENPATH, PM_REMOVE))
    {
        delete (std::wstring*)msg.lParam;
        n++;
    }
    return n;
}

void GcFreePendingAsync()
{
    std::set<std::function<void()>*> left;
    {
        std::lock_guard<std::mutex> g(GcPendingLock);
        left.swap(GcPending);
    }
    for (auto* fn : left)
        delete fn;
}

class CGcWorker : public CThread
{
public:
    CGcWorker(HWND target, std::function<void()> work, std::function<void()> done)
        : CThread("Git Client Worker"), Target(target), Work(std::move(work)), Done(std::move(done)) {}
    virtual unsigned Body() override
    {
        CALL_STACK_MESSAGE1("CGcWorker::Body()");
        if (Work)
            Work();
        if (Done)
        {
            if (Target != NULL && IsWindow(Target))
                GcPostAsync(Target, std::move(Done));
        }
        GcWorkerCount--;
        return 0;
    }

private:
    HWND Target;
    std::function<void()> Work, Done;
};

#ifdef _DEBUG
// 458 review round 1 (V1-4): the Debug fault seam - the next GcAsync's thread cannot be made (the test
// export GcTest458Async; GC458_FAILASYNC=<n>: the next n of the running program, a GUI probe row)
static std::atomic<int> GcTestFailAsync{0};
static bool GcTestAsyncFault()
{
    if (GcTestFailAsync > 0)
    {
        GcTestFailAsync--;
        return true;
    }
    WCHAR v[16];
    if (GetEnvironmentVariableW(L"GC458_FAILASYNC", v, 16) > 0 && _wtoi(v) > 0)
    {
        SetEnvironmentVariableW(L"GC458_FAILASYNC", std::to_wstring(_wtoi(v) - 1).c_str());
        return true;
    }
    // 458 review round 3 (the GUI rows R1-V1-4 / R2-ASYNC): GC458_FAILASYNCFILE=<file> - the count in
    // that file (written by the probe once the window shows its repository), one less with every call
    WCHAR f[MAX_PATH];
    DWORD fn = GetEnvironmentVariableW(L"GC458_FAILASYNCFILE", f, MAX_PATH);
    if (fn == 0 || fn >= MAX_PATH)
        return false;
    HANDLE h = CreateFileW(GcExact(f).c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    char buf[16] = {0};
    DWORD got = 0;
    bool fault = false;
    if (ReadFile(h, buf, sizeof(buf) - 1, &got, NULL) && atoi(buf) > 0)
    {
        std::string left = std::to_string(atoi(buf) - 1);
        DWORD put = 0;
        SetFilePointer(h, 0, NULL, FILE_BEGIN);
        WriteFile(h, left.data(), (DWORD)left.size(), &put, NULL);
        SetEndOfFile(h);
        fault = true;
    }
    CloseHandle(h);
    return fault;
}
#endif

DWORD GcAsync(HWND target, std::function<void()> work, std::function<void()> done)
{
    GcWorkerCount++;
    CGcWorker* w = new CGcWorker(target, std::move(work), std::move(done));
    bool fault = false;
#ifdef _DEBUG
    fault = GcTestAsyncFault();
#endif
    if (fault || w->Create(GcWorkerQueue) == NULL)
    {
        DWORD e = fault ? ERROR_NOT_ENOUGH_MEMORY : GetLastError();
        GcWorkerCount--;
        delete w;
        return e != 0 ? e : ERROR_NOT_ENOUGH_MEMORY;
    }
    return 0;
}

std::wstring GcAsyncFailText(DWORD error)
{
    CGcResult r; // (not started: Message() is the system's text of StartError)
    r.StartError = error;
    return r.Message();
}

DWORD GcAsyncSay(HWND target, std::function<void()> work, std::function<void()> done, const std::function<void(const std::wstring&)>& say)
{
    DWORD e = GcAsync(target, std::move(work), std::move(done));
    if (e != 0 && say)
        say(GcAsyncFailText(e)); // (458 review round 2: these callers dropped the request in silence)
    return e;
}

CGcResult GcRunPumped(const CGcRun& run)
{
    auto res = std::make_shared<CGcResult>();
    GcPumped([res, run]()
             { *res = GcRun(run); });
    return std::move(*res);
}

void GcPumped(std::function<void()> work)
{
    struct CShared
    {
        HANDLE Done = CreateEventW(NULL, TRUE, FALSE, NULL);
        ~CShared()
        {
            if (Done != NULL)
                CloseHandle(Done);
        }
    };
    auto sh = std::make_shared<CShared>();
    if (sh->Done == NULL)
    {
        work();
        return;
    }
    GcWorkerCount++;
    CGcWorker* w = new CGcWorker(
        NULL, [sh, work]()
        {
            work();
            SetEvent(sh->Done); },
        nullptr);
    if (w->Create(GcWorkerQueue) == NULL)
    {
        GcWorkerCount--;
        delete w;
        work();
        return;
    }
    CGcModalScope modal;
    bool quit = false;
    int quitCode = 0;
    for (;;)
    {
        DWORD mask = quit ? QS_SENDMESSAGE : (QS_SENDMESSAGE | QS_PAINT | QS_POSTMESSAGE | QS_TIMER);
        DWORD r = MsgWaitForMultipleObjectsEx(1, &sh->Done, INFINITE, mask, 0);
        if (r != WAIT_OBJECT_0 + 1)
            break; // done (or the wait failed: the worker still ends, its result is waited for below)
        MSG m;
        UINT filter = quit ? PM_QS_SENDMESSAGE : (PM_QS_SENDMESSAGE | PM_QS_PAINT | PM_QS_POSTMESSAGE);
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE | filter))
        {
            if (m.message == WM_QUIT)
            {
                quit = true; // given back to the loop that owns it, after the wait
                quitCode = (int)m.wParam;
                break;
            }
            DispatchMessageW(&m);
        }
    }
    WaitForSingleObject(sh->Done, INFINITE);
    if (quit)
        PostQuitMessage(quitCode);
}

// 458 (R7-1): waits for 'h' on a window's thread as GcPumped does (sent messages, paint, posted messages
// and timers - never user input); 1 = signalled, 0 = 'ms' passed, -1 = WM_QUIT met (posted again)
static int GcPumpWait(HANDLE h, DWORD ms)
{
    CGcModalScope modal;
    DWORD t0 = GetTickCount();
    for (;;)
    {
        DWORD spent = GetTickCount() - t0;
        DWORD left = ms == INFINITE ? INFINITE : spent >= ms ? 0
                                                             : ms - spent;
        DWORD r = MsgWaitForMultipleObjectsEx(1, &h, left, QS_SENDMESSAGE | QS_PAINT | QS_POSTMESSAGE | QS_TIMER, 0);
        if (r == WAIT_OBJECT_0)
            return 1;
        if (r != WAIT_OBJECT_0 + 1)
            return WaitForSingleObject(h, 0) == WAIT_OBJECT_0 ? 1 : 0;
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE | PM_QS_SENDMESSAGE | PM_QS_PAINT | PM_QS_POSTMESSAGE))
        {
            if (m.message == WM_QUIT)
            {
                PostQuitMessage((int)m.wParam); // (given back to the loop that owns it)
                return -1;
            }
            DispatchMessageW(&m);
        }
    }
}

// the waiting box's timer: the run ended - the box ends with IDOK; the run's own Cancel was cancelled
// (the window closes) - the box is cancelled
static void CALLBACK GcWaitBoxTimer(HWND hwnd, UINT, UINT_PTR, DWORD)
{
    HANDLE done = (HANDLE)GetPropW(hwnd, L"TcGit.WaitDone");
    CGcCancel* outer = (CGcCancel*)GetPropW(hwnd, L"TcGit.WaitOuter");
    if (done != NULL && WaitForSingleObject(done, 0) == WAIT_OBJECT_0)
    {
        KillTimer(hwnd, 1);
        CGcForm* f = (CGcForm*)GetWindowLongPtrW(hwnd, DWLP_USER);
        if (f != NULL)
        {
            f->Result = IDOK;
            f->CallEnd();
        }
        EndDialog(hwnd, IDOK);
    }
    else if (outer != NULL && outer->IsCancelled())
    {
        KillTimer(hwnd, 1);
        PostMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), 0);
    }
}

CGcResult GcRunWaitBox(HWND owner, const CGcRun& runIn, const std::wstring& title)
{
    // 458 review round 1 (V1-1): the one copy of the run (its Stdin may hold a password: approve) and the
    // result live here; whichever thread lets go of them last wipes the copy's Stdin and a credential
    // run's output that was not handed over (the result is moved to the caller, who wipes it)
    struct CShared
    {
        HANDLE Done = CreateEventW(NULL, TRUE, FALSE, NULL);
        CGcCancel Cancel;
        CGcRun Run;
        CGcResult Res;
        ~CShared()
        {
            GcWipe(Run.Stdin);
            if (Run.Secret)
                GcWipe(Res.Out);
            if (Done != NULL)
                CloseHandle(Done);
        }
    };
    auto sh = std::make_shared<CShared>();
    if (sh->Done == NULL)
        return GcRun(runIn);
    sh->Run = runIn;
    CGcCancel* outer = runIn.Cancel; // (the tab's: it outlives the call - the context keeps it)
    sh->Run.Cancel = &sh->Cancel;
    sh->Run.CancelWrite = true;
    GcWorkerCount++;
    CGcWorker* w = new CGcWorker(
        NULL, [sh]()
        {
            sh->Res = GcRun(sh->Run);
            SetEvent(sh->Done); },
        nullptr);
    if (w->Create(GcWorkerQueue) == NULL)
    {
        GcWorkerCount--;
        delete w;
        return GcRun(runIn);
    }
    auto outerCancelled = [outer]()
    { return outer != nullptr && outer->IsCancelled(); };
    int got = GcPumpWait(sh->Done, 400);
    if (got == 0 && !outerCancelled())
    {
        CGcForm b;
        b.Title = title;
        b.WidthDip = 360;
        b.IconKind = 1;
        b.AddText(GcStr(IDS_GC_WAITOP));
        b.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        b.OnInit = [&](CGcForm& fm)
        {
            SetPropW(fm.Hwnd, L"TcGit.WaitDone", sh->Done);
            SetPropW(fm.Hwnd, L"TcGit.WaitOuter", (HANDLE)outer);
            SetTimer(fm.Hwnd, 1, 100, GcWaitBoxTimer);
        };
        b.OnEnd = [](CGcForm& fm)
        {
            KillTimer(fm.Hwnd, 1);
            RemovePropW(fm.Hwnd, L"TcGit.WaitDone");
            RemovePropW(fm.Hwnd, L"TcGit.WaitOuter");
        };
        if (b.Show(owner) != IDOK)
            sh->Cancel.Cancel(); // (Cancel, the window closing: the run's job ends - a write too)
    }
    while (got != 1 && got != -1)
    {
        if (outerCancelled())
            sh->Cancel.Cancel();
        got = GcPumpWait(sh->Done, 100);
    }
    if (got == -1) // (the thread ends: the run is ended and waited for)
    {
        sh->Cancel.Cancel();
        WaitForSingleObject(sh->Done, INFINITE);
    }
    return std::move(sh->Res); // (the worker wrote it before Done; its output is the caller's to wipe)
}

// 458 (R3-4): the servers whose password changed, with the sequence number of the change
struct CGcBgLift
{
    unsigned Seq;
    std::string Protocol, Host;
};
static std::mutex GcBgLiftLock;
static std::deque<CGcBgLift> GcBgLifts; // (the last 64)
static std::atomic<unsigned> GcBgLiftCounter{0};

void GcBgLiftNote(const std::string& protocol, const std::string& host)
{
    std::lock_guard<std::mutex> g(GcBgLiftLock);
    GcBgLifts.push_back({++GcBgLiftCounter, SalGitLower(protocol), host});
    if (GcBgLifts.size() > 64)
        GcBgLifts.pop_front();
}

unsigned GcBgLiftSeq()
{
    return GcBgLiftCounter.load();
}

bool GcBgLiftedSince(unsigned seq, const std::string& url)
{
    CSalGitCredUrl u = SalGitParseCredUrl(url);
    std::lock_guard<std::mutex> g(GcBgLiftLock);
    for (const CGcBgLift& l : GcBgLifts)
        if (l.Seq > seq && (url.empty() || (u.Ok && l.Protocol == SalGitLower(u.Scheme) && SalGitCredHostEqual(l.Protocol, l.Host, SalGitCredHostOf(u)))))
            return true;
    return false;
}

int GcWorkersRunning()
{
    return GcWorkerCount.load();
}

// the operations the Git window runs (any tab's foreground operation or a clone), kept by the
// window's thread for Release on the main thread (FR-016)
std::atomic<int> GcFrameOpsRunning{0};

void GcUnregisterClasses()
{
    // a DLL's window classes outlive it: a plug-in loaded again would meet its old class (and the
    // procedure address of the unloaded copy)
    for (const wchar_t* c : {GC_FRAME_CLASS, L"TandemGitClientDiff", GC_WIDGET_CLASS})
    {
        WNDCLASSEXW wc = {sizeof(wc)};
        if (!GetClassInfoExW(DLLInstance, c, &wc))
            continue;
        if (UnregisterClassW(c, DLLInstance))
        {
            if (wc.hIcon != NULL)
                DestroyIcon(wc.hIcon);
            if (wc.hIconSm != NULL && wc.hIconSm != wc.hIcon)
                DestroyIcon(wc.hIconSm);
        }
    }
}

BOOL GcWorkersStop(int waitMs, BOOL force)
{
    return GcWorkerQueue.KillAll(force, waitMs);
}

// ---------------------------------------------------------------------------
// the one Git window (SourceTree's model: one window, a tab per repository)

static SRWLOCK GcFrameLock = SRWLOCK_INIT;
static HWND GcFrameHwnd = NULL;
static bool GcFrameStarting = false;
static std::vector<std::wstring> GcFramePendingPaths;

HWND GcMainFrameWindow()
{
    AcquireSRWLockShared(&GcFrameLock);
    HWND h = GcFrameHwnd;
    ReleaseSRWLockShared(&GcFrameLock);
    return h;
}

void GcBroadcast(UINT msg, WPARAM wParam, LPARAM lParam)
{
    HWND h = GcMainFrameWindow();
    if (h != NULL)
        PostMessageW(h, msg, wParam, lParam);
}

void GcOpenWindow(const std::vector<std::wstring>& paths)
{
    AcquireSRWLockExclusive(&GcFrameLock);
    HWND h = GcFrameHwnd;
    if (h == NULL && GcFrameStarting)
    {
        // the window is being created: it takes the paths when it is ready
        for (const std::wstring& p : paths)
            GcFramePendingPaths.push_back(p);
        ReleaseSRWLockExclusive(&GcFrameLock);
        return;
    }
    if (h == NULL)
        GcFrameStarting = true;
    ReleaseSRWLockExclusive(&GcFrameLock);
    if (h != NULL)
    {
        for (const std::wstring& p : paths)
            PostMessageW(h, WM_GC_OPENPATH, 0, (LPARAM) new std::wstring(p));
        if (IsIconic(h))
            ShowWindow(h, SW_RESTORE);
        SetForegroundWindow(h);
        return;
    }
    CGcFrameThread* t = new CGcFrameThread(paths);
    if (t->Create(GcThreadQueue) == NULL)
    {
        delete t;
        AcquireSRWLockExclusive(&GcFrameLock);
        GcFrameStarting = false;
        ReleaseSRWLockExclusive(&GcFrameLock);
    }
}

static bool GcEditHasFocus()
{
    HWND f = GetFocus();
    if (f == NULL)
        return false;
    WCHAR cls[16];
    return GetClassNameW(f, cls, 16) > 0 && _wcsicmp(cls, L"Edit") == 0;
}

// A callback (WM_GC_ASYNC), a path (WM_GC_OPENPATH) or a question (WM_GC_SIGNIN) posted to a window
// that no longer exists: freed without running it (it would use the destroyed window's object). 458
// (R7-3, corrected): DestroyWindow removes what was posted to the window before - GcFrameDestroyDrain
// frees those at WM_DESTROY; this stays as the safety net for one that still reaches the loop.
static bool GcFreeDeadWindowMessage(const MSG& msg)
{
    if (msg.hwnd == NULL || IsWindow(msg.hwnd))
        return false;
    if (msg.message == WM_GC_ASYNC)
    {
        delete GcTakeAsync(msg.lParam);
        return true;
    }
    if (msg.message == WM_GC_OPENPATH)
    {
        delete (std::wstring*)msg.lParam;
        return true;
    }
    if (msg.message == WM_GC_SIGNIN) // 457: the question is answered "no"
    {
        GcSignInFreeMessage(msg.lParam);
        return true;
    }
    return false;
}

#ifdef _DEBUG
// 458 G2 (R7-3): a Debug-only test seam, never in a release build (probe/chan458): a window whose
// WM_DESTROY drains as the Git window's does gets a question (WM_GC_SIGNIN) and a path
// (WM_GC_OPENPATH) posted, then it is destroyed - the questions still alive after it and what the
// thread's queue still holds for it
static LRESULT CALLBACK GcTestPurgeProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DESTROY)
        GcFrameDestroyDrain(h);
    return DefWindowProcW(h, m, w, l);
}

extern "C" __declspec(dllexport) int GcTest458Purge(char* report, int reportSize)
{
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = GcTestPurgeProc;
    wc.hInstance = DLLInstance;
    wc.lpszClassName = L"GcTest458Purge";
    RegisterClassW(&wc);
    long before = CGcSignInRequest::Live;
    HWND h = CreateWindowW(L"GcTest458Purge", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, DLLInstance, NULL);
    CGcSignInRequest* req = new CGcSignInRequest(); // (the message's reference)
    bool p1 = PostMessageW(h, WM_GC_SIGNIN, 0, (LPARAM)req) != FALSE;
    std::wstring* path = new std::wstring(L"C:\\TcGit458");
    bool p2 = PostMessageW(h, WM_GC_OPENPATH, 0, (LPARAM)path) != FALSE;
    DestroyWindow(h);
    MSG msg;
    int queued = 0;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        if (msg.message == WM_GC_SIGNIN || msg.message == WM_GC_OPENPATH)
            queued++, GcFreeDeadWindowMessage(msg);
    long alive = CGcSignInRequest::Live - before;
    std::string rep = "purge: posted=" + std::to_string((int)p1 + (int)p2) + " requests-alive=" + std::to_string(alive) +
                      " queued-after-destroy=" + std::to_string(queued);
    if (alive > 0 && p1)
        req->Release(); // (the leak shown, then freed: the test program goes on)
    UnregisterClassW(L"GcTest458Purge", DLLInstance);
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return 0;
}

// 458 review round 1 (V1-4): a Debug-only test seam (probe/g4 'async'): a caller that marks itself busy
// before GcAsync - as the clone (CloneCancel), a job (BeginOp), a refresh (Refreshing) do - and is
// cleared by its 'done', or at once when GcAsync says the worker could not be started; the worker's
// thread creation fails (the fault seam GcTestFailAsync). The report: is the caller still busy after
// its window's messages were answered for a while, did it learn of the failure
static LRESULT CALLBACK GcTestAsyncProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_GC_ASYNC)
    {
        std::function<void()>* fn = GcTakeAsync(l);
        if (fn != nullptr)
        {
            (*fn)();
            delete fn;
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// the test programs load the plug-in without Tandem Commander: the plug-in's worker threads (CThread)
// trace through SalamanderDebug - a stand-in that does nothing is set when there is none
class CGcTestDebug : public CSalamanderDebugAbstract
{
public:
    void WINAPI TraceI(const char*, int, const char*) override {}
    void WINAPI TraceIW(const WCHAR*, int, const WCHAR*) override {}
    void WINAPI TraceE(const char*, int, const char*) override {}
    void WINAPI TraceEW(const WCHAR*, int, const WCHAR*) override {}
    void WINAPI TraceAttachThread(HANDLE, unsigned) override {}
    void WINAPI TraceSetThreadName(const char*) override {}
    void WINAPI TraceSetThreadNameW(const WCHAR*) override {}
    unsigned WINAPI CallWithCallStack(unsigned(WINAPI* body)(void*), void* param) override { return body(param); }
    void WINAPI Push(const char*, va_list, CCallStackMsgContext*, BOOL) override {}
    void WINAPI Pop(CCallStackMsgContext*) override {}
    void WINAPI SetThreadNameInVC(const char*) override {}
    void WINAPI SetThreadNameInVCAndTrace(const char*) override {}
    void WINAPI TraceConnectToServer() override {}
    void WINAPI AddModuleWithPossibleMemoryLeaks(const char*) override {}
};

void GcTestEnsureDebug()
{
    static CGcTestDebug stub;
    if (SalamanderDebug == NULL)
        SalamanderDebug = &stub;
}

template <class F>
static DWORD GcTestAsyncCall(F f)
{
    if constexpr (std::is_void_v<decltype(f())>)
    {
        f();
        return 0; // (a GcAsync that tells nothing)
    }
    else
        return (DWORD)f();
}

extern "C" __declspec(dllexport) int GcTest458Async(int fail, char* report, int reportSize)
{
    GcTestEnsureDebug();
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = GcTestAsyncProc;
    wc.hInstance = DLLInstance;
    wc.lpszClassName = L"GcTest458Async";
    RegisterClassW(&wc);
    HWND h = CreateWindowW(L"GcTest458Async", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, DLLInstance, NULL);
    bool busy = true, workRan = false, doneRan = false, told = false;
    // 'fail' 0 / 1: a busy-flag caller of GcAsync; review round 2: 2 / 3 a caller without a busy state
    // (GcAsyncSay) - 1 and 2 with the fault
    GcTestFailAsync = fail == 1 || fail == 2 ? 1 : 0;
    int said = 0;
    std::wstring saidText;
    DWORD e = 0;
    if (fail >= 2)
    {
        busy = false; // (no busy state: what counts is whether the caller is told)
        e = GcAsyncSay(
            h, [&]()
            { workRan = true; },
            [&]()
            { doneRan = true; },
            [&](const std::wstring& t)
            { said++; saidText = t; });
    }
    else
        e = GcTestAsyncCall([&]()
                            { return GcAsync(
                                  h, [&]()
                                  { workRan = true; },
                                  [&]()
                                  { doneRan = true; busy = false; }); });
    if (fail >= 2)
        told = said > 0;
    else if (e != 0)
    {
        busy = false; // (the caller's reset of its state)
        told = true;
    }
    DWORD t0 = GetTickCount();
    MSG msg;
    while (GetTickCount() - t0 < 500)
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&msg);
        Sleep(10);
    }
    GcTestFailAsync = 0;
    DestroyWindow(h);
    UnregisterClassW(L"GcTest458Async", DLLInstance);
    std::string rep = "async: fail=" + std::to_string(fail) + " work-ran=" + std::to_string((int)workRan) + " done-ran=" +
                      std::to_string((int)doneRan) + " caller-told=" + std::to_string((int)told) + " error=" + std::to_string(e) +
                      " busy-after=" + std::to_string((int)busy);
    if (fail >= 2)
        rep += " said=" + std::to_string(said) + " said-text=" + GcU8(saidText);
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return 0;
}
#endif

unsigned CGcFrameThread::Body()
{
    CALL_STACK_MESSAGE1("CGcFrameThread::Body()");
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); // Rec13
    OleInitialize(NULL);                                                      // IFileOperation, drag and drop
    CGcFrame* frame = new CGcFrame;
    bool ok = frame->CreateFrame(Paths);
    AcquireSRWLockExclusive(&GcFrameLock);
    GcFrameStarting = false;
    GcFrameHwnd = ok ? frame->HWindow : NULL;
    std::vector<std::wstring> pending;
    pending.swap(GcFramePendingPaths);
    ReleaseSRWLockExclusive(&GcFrameLock);
    if (ok)
    {
        for (const std::wstring& p : pending)
            PostMessageW(frame->HWindow, WM_GC_OPENPATH, 0, (LPARAM) new std::wstring(p));
        MSG msg;
        while (GetMessageW(&msg, NULL, 0, 0))
        {
            if (GcFreeDeadWindowMessage(msg))
                continue;
            HWND top = frame->HWindow;
            bool skipAccel = false;
            if (msg.message == WM_KEYDOWN && GcEditHasFocus())
            {
                // the edit's own keys win: Ctrl+C / V / X / A / Z, Delete, Home, End, ...
                bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
                UINT vk = (UINT)msg.wParam;
                if (!alt && (!ctrl || (!shift && (vk == 'C' || vk == 'V' || vk == 'X' || vk == 'A' || vk == 'Z' || vk == VK_DELETE ||
                                                  vk == VK_BACK || vk == VK_LEFT || vk == VK_RIGHT || vk == VK_HOME || vk == VK_END))))
                    skipAccel = vk != VK_F5 && vk != VK_F6 && vk != VK_F1 && vk != VK_ESCAPE && !(vk == VK_RETURN && ctrl);
            }
            if (msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST && msg.hwnd != NULL && frame->ProgressDialogMessage(&msg))
                continue; // 451: the progress windows' keys (Tab, Enter, Esc, mnemonics, F6)
            if (frame->LockFilter(&msg))
                continue; // 461: input to the views of a locked repository (FR-018, FR-023)
            if (top != NULL && frame->Accel != NULL && !skipAccel && (msg.hwnd == top || IsChild(top, msg.hwnd)) &&
                TranslateAcceleratorW(top, frame->Accel, &msg))
                continue;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        // what is still queued (WM_QUIT came first): the callbacks of destroyed windows are freed
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
            GcFreeDeadWindowMessage(msg);
    }
    GcDiffWindowsFlushClosed();
    AcquireSRWLockExclusive(&GcFrameLock);
    GcFrameHwnd = NULL;
    ReleaseSRWLockExclusive(&GcFrameLock);
    delete frame;
    OleUninitialize();
    return 0;
}

// ---------------------------------------------------------------------------
// CGcTabRepo

std::wstring CGcTabRepo::Title() const
{
    std::wstring t = Paths.TopLevel;
    size_t s = t.find_last_of(L'\\');
    std::wstring name = s != std::wstring::npos && s + 1 < t.size() ? t.substr(s + 1) : t;
    if (Paths.LinkedWorktree)
        return GcFormatStr(IDS_L_WORKTREE, name.c_str());
    return name;
}

// ---------------------------------------------------------------------------
// CGcFrame

CGcFrame::CGcFrame()
{
    Sidebar.Frame = this;
    History.Frame = this;
    Changed.Frame = this;
    Changed.Kind = 0;
    Details.Frame = this;
    StagedList.Frame = this;
    StagedList.Kind = 1;
    UnstagedList.Frame = this;
    UnstagedList.Kind = 2;
}

CGcFrame::~CGcFrame()
{
    if (Accel != NULL)
        DestroyAcceleratorTable(Accel);
    if (MenuBarBrush != NULL)
        DeleteObject(MenuBarBrush);
}

CGcTabRepo* CGcFrame::TabById(int id)
{
    for (auto& t : Tabs)
        if (t->Id == id)
            return t.get();
    return nullptr;
}

// 455 T1: a follow-up of an operation (a question, its next job) shows its own tab first
void CGcFrame::WhenNoModal(std::function<void()> fn)
{
    if (ClosingAll) // an unattended close acts only on what was decided at the question (080 / 088)
        return;
    if (GcModalDepth == 0)
    {
        fn();
        return;
    }
    HeldCalls.push_back(std::move(fn));
    SetTimer(HWindow, 10, 200, NULL);
}

CGcTabRepo* CGcFrame::ActivateTabById(int id, bool mustBeActive)
{
    for (int i = 0; i < (int)Tabs.size(); i++)
        if (Tabs[i]->Id == id)
        {
            if (i != Active)
            {
                if (GcModalDepth > 0)
                    return mustBeActive ? nullptr : Tabs[i].get(); // (the tab under the question stays)
                ActivateTab(i);
            }
            return Tabs[i].get();
        }
    return nullptr;
}

static ACCEL GcAccels[] = {
    {FVIRTKEY, VK_F5, CM_REFRESH},
    {FVIRTKEY | FCONTROL, '1', CM_FILESTATUS},
    {FVIRTKEY | FCONTROL, '2', CM_HISTORY},
    {FVIRTKEY | FCONTROL | FSHIFT, 'C', CM_FOCUSCOMMIT},
    {FVIRTKEY | FCONTROL, VK_RETURN, CM_COMMIT},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_RETURN, CM_STAGEALLCOMMIT},
    {FVIRTKEY | FCONTROL | FSHIFT, 'L', CM_PULL},
    {FVIRTKEY | FCONTROL | FSHIFT, 'P', CM_PUSH},
    {FVIRTKEY | FCONTROL | FSHIFT, 'F', CM_FETCH},
    {FVIRTKEY | FCONTROL | FSHIFT, 'B', CM_BRANCH},
    {FVIRTKEY | FCONTROL | FSHIFT, 'M', CM_MERGE},
    {FVIRTKEY | FCONTROL | FSHIFT, 'T', CM_TAG},
    {FVIRTKEY | FCONTROL | FSHIFT, 'S', CM_STASH},
    {FVIRTKEY | FCONTROL | FSHIFT, 'R', CM_DISCARD},
    {FVIRTKEY | FCONTROL | FSHIFT, 'U', CM_CHECKOUT},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_OEM_COMMA, CM_REPOSETTINGS},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_OEM_PLUS, CM_STAGE},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_ADD, CM_STAGE},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_OEM_MINUS, CM_UNSTAGE},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_SUBTRACT, CM_UNSTAGE},
    {FVIRTKEY | FCONTROL, 'D', CM_SHOWDIFF},
    {FVIRTKEY, VK_F3, CM_VIEWFILE},
    {FVIRTKEY, VK_F4, CM_EDITFILE},
    {FVIRTKEY | FCONTROL, VK_DELETE, CM_REMOVE},
    {FVIRTKEY | FSHIFT | FALT, 'T', CM_TERMINAL},
    {FVIRTKEY | FSHIFT | FALT, 'R', CM_REMOTESTATUS},
    {FVIRTKEY | FCONTROL | FSHIFT, 'O', CM_OPENREPO},
    {FVIRTKEY | FCONTROL, 'T', CM_NEWTAB},
    {FVIRTKEY | FCONTROL, 'W', CM_CLOSETAB},
    {FVIRTKEY | FCONTROL, VK_TAB, CM_NEXTTAB},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_TAB, CM_PREVTAB},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_PRIOR, CM_MOVETABLEFT}, // 462
    {FVIRTKEY | FCONTROL | FSHIFT, VK_NEXT, CM_MOVETABRIGHT},
    {FVIRTKEY | FALT, VK_DOWN, CM_NAV_PARENT},
    {FVIRTKEY | FALT, VK_UP, CM_NAV_CHILD},
    {FVIRTKEY | FALT, VK_LEFT, CM_NAV_BACK},
    {FVIRTKEY | FALT, VK_RIGHT, CM_NAV_FORWARD},
    {FVIRTKEY | FCONTROL, 'J', CM_FIND},
    {FVIRTKEY | FCONTROL, 'C', CM_COPY},
    {FVIRTKEY | FCONTROL, 'Z', CM_UNDO},
    {FVIRTKEY, VK_F6, CM_NEXTPANE},
    {FVIRTKEY | FSHIFT, VK_F6, CM_PREVPANE},
    {FVIRTKEY, VK_ESCAPE, CM_ESCAPE},
    // 452: no F1 - the Git Client has no help file (Help > Git Documentation names Git's own)
};

bool CGcFrame::CreateFrame(const std::vector<std::wstring>& openPaths)
{
    GcRegisterWidgetClasses();
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = CGcWnd::StaticProc;
    wc.hInstance = DLLInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = GC_FRAME_CLASS;
    WNDCLASSEXW have = {sizeof(have)};
    if (!GetClassInfoExW(DLLInstance, GC_FRAME_CLASS, &have)) // the icons once, not with every window
    {
        wc.hIcon = GcCreateSvgIcon(IDR_GC_APPICON, GetSystemMetrics(SM_CXICON));
        wc.hIconSm = GcCreateSvgIcon(IDR_GC_APPICON, GetSystemMetrics(SM_CXSMICON));
        RegisterClassExW(&wc);
    }

    CGcConfig cfg = GcConfigGet();
    SidebarW = cfg.Window.SidebarWidth;
    LowerRatio = cfg.Window.LowerRatio;
    FilesRatio = cfg.Window.FilesRatio;
    StatusSplit = cfg.Window.StatusSplit;
    CommitH = cfg.Window.CommitBoxHeight;
    SidebarVisible = cfg.Window.SidebarVisible != FALSE;

    // the default: 1280 x 800 DIP or 85 % of the work area of the main window's monitor
    HWND mainWnd = SalamanderGeneral->GetMainWindowHWND();
    HMONITOR mon = MonitorFromWindow(mainWnd, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    UINT mdpi = GetDpiForWindow(mainWnd);
    int w = (std::min)(GcDip(1280, mdpi), (int)((mi.rcWork.right - mi.rcWork.left) * 85 / 100));
    int h = (std::min)(GcDip(800, mdpi), (int)((mi.rcWork.bottom - mi.rcWork.top) * 85 / 100));
    int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
    int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) / 2;
    UINT show = SW_SHOWNORMAL;
    if (cfg.Window.Place.length == sizeof(WINDOWPLACEMENT))
    {
        RECT r = cfg.Window.Place.rcNormalPosition;
        SalamanderGeneral->MultiMonEnsureRectVisible(&r, TRUE);
        x = r.left;
        y = r.top;
        w = r.right - r.left;
        h = r.bottom - r.top;
        if (cfg.Window.Place.showCmd == SW_SHOWMAXIMIZED)
            show = SW_SHOWMAXIMIZED;
    }
    HWindow = CreateWindowExW(0, GC_FRAME_CLASS, GcStr(IDS_PLUGINNAME).c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w,
                              h, NULL, NULL, DLLInstance, this);
    if (HWindow == NULL)
        return false;
    SalamanderGeneral->ThemeApplyToTopLevel(HWindow);
    Accel = CreateAcceleratorTableW(GcAccels, _countof(GcAccels));

    // 459: the window never shows a state without a tab - the "New Tab" page is its state until a
    // repository arrives (the first one of any route, or a restore, takes the page's place:
    // SalGitPagePlace); it stays when none arrives (a cancelled dialog, a folder outside a repository).
    // Before the window is shown: its first paint has the page (review 1, NOTE 1)
    ShowPage(nullptr);
    ShowWindow(HWindow, show);
    UpdateWindow(HWindow);
    for (const std::wstring& p : openPaths)
        OpenPath(p, true);
    // FR-013: the tabs of the last session (only when the window opens for a panel's folder, the
    // panel's repository is activated: it was opened last above)
    if (cfg.Options.RestoreTabs)
    {
        std::vector<std::wstring> restore = cfg.OpenTabs;
        // 462: the saved order - each restored tab takes its place in it whatever the order its
        // lookup ends in (SalGitRestoreInsertAt)
        SessionOrder = restore;
        // 462 (FR-009): a window opened without a folder of its own (a "?open" / "?clone" /
        // "?init" route) shows the tab that was active when the tabs were saved; the start page
        // stays until it is restored (one activation), the others come behind it quietly
        bool ownFolder = false;
        for (const std::wstring& p : openPaths)
            if (p.empty() || p[0] != L'?')
                ownFolder = true;
        for (size_t i = 0; i < restore.size(); i++)
        {
            const std::wstring& t = restore[i];
            bool mentioned = false;
            for (const std::wstring& p : openPaths)
                if (_wcsicmp(p.c_str(), t.c_str()) == 0)
                    mentioned = true;
            if ((int)i == cfg.OpenTabsActive)
                SessionActive = t; // (kept while no tab is chosen - SaveOpenTabs)
            if (mentioned)
                MentionedRestores.push_back(t); // (review 462 #1: its own route keeps its saved place)
            if (!mentioned && GetFileAttributesW(GcExact(t).c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                PendingRestores.push_back(t); // 459: kept in the saved list until its restore ends
                if (!ownFolder && (WantActive.empty() || (int)i == cfg.OpenTabsActive))
                    WantActive = t; // (the saved active one, else the first restored)
                PostMessageW(HWindow, WM_GC_OPENPATH, 1, (LPARAM) new std::wstring(L"?restore\n" + t));
            }
        }
        if (!WantActive.empty())
            WantActivePage = Page.Serial;
    }
    return true;
}

// ---------------------------------------------------------------------------
// opening a repository

void CGcFrame::OpenPath(const std::wstring& request, bool interactive, unsigned pageSerial)
{
    std::wstring folder = request, focused;
    bool restore = false;
    if (request == L"?open")
    {
        OnCommand(CM_OPENREPO, NULL, 0);
        return;
    }
    if (request == L"?clone")
    {
        OnCommand(CM_CLONE, NULL, 0);
        return;
    }
    if (request.compare(0, 6, L"?init\n") == 0)
    {
        GcInitDialog(this, request.substr(6), 0);
        return;
    }
    if (request.compare(0, 9, L"?restore\n") == 0)
    {
        folder = request.substr(9);
        restore = true;
    }
    size_t nl = folder.find(L'\n');
    if (nl != std::wstring::npos)
    {
        focused = folder.substr(nl + 1);
        folder = folder.substr(0, nl);
    }
    HWND hwnd = HWindow;
    auto res = std::make_shared<CGcOpenPathResult>();
    res->Folder = folder;
    Progress(IDS_OP_REFRESH, std::wstring(), -1);
    DWORD ae = GcAsync(
        hwnd,
        [res, folder, focused]()
        {
            res->Git = GcDetectGit(false);
            if (res->Git.State != ggsOk)
                return;
            CGcCommandLog log;
            res->Res = GcDiscover(folder, std::wstring(), &res->Paths, &res->Message, &log);
            // FR-008: outside a repository, the focused folder when it is a working tree's root
            if (res->Res == gdrNotRepo && !focused.empty())
            {
                CGcRepoPaths p2;
                std::wstring m2;
                // 455 H4: "the root" by the folder's identity (a SUBST drive, another spelling),
                // else by the file system's rule for names
                bool root = false;
                if (GcDiscover(focused, std::wstring(), &p2, &m2, &log) == gdrOk)
                {
                    std::string idF = GcIdentityOf(focused);
                    root = !idF.empty() && !p2.Identity.empty()
                               ? idF == p2.Identity
                               : CompareStringOrdinal(p2.TopLevel.c_str(), (int)p2.TopLevel.size(), focused.c_str(), (int)focused.size(), TRUE) == CSTR_EQUAL;
                }
                if (root)
                {
                    res->Res = gdrOk;
                    res->Paths = p2;
                    res->Folder = focused;
                }
            }
            if (res->Res == gdrOk)
            {
                CGcRepoCtx ctx;
                ctx.Top = res->Paths.TopLevel;
                ctx.Log = &log;
                res->Findings = GcTrustScan(ctx, res->Paths);
            }
        },
        [this, res, interactive, restore, pageSerial]()
        {
            EndProgress();
            // 455 (review round 2, MUST-1): what the discovery found (a new tab that becomes the
            // active one, a trust or ownership question, the "New Tab" page, an error) waits until
            // no question or box of the window is open - a command waiting in its question acts on
            // the tab it was asked for; a tab of the last session is added without being activated
            if (!restore && GcModalDepth > 0)
            {
                WhenNoModal([this, res, interactive, pageSerial]()
                            { OpenPathDone(res, interactive, false, pageSerial); });
                return;
            }
            // 462 (review #5): the awaited active tab of the last session takes the start page's
            // place (or hands it on) - never under a box opened from that page
            if (restore && GcModalDepth > 0 && !WantActive.empty() && WantActive == res->Folder)
            {
                WhenNoModal([this, res, interactive, pageSerial]()
                            { OpenPathDone(res, interactive, true, pageSerial); });
                return;
            }
            OpenPathDone(res, interactive, restore, pageSerial);
        });
    if (ae != 0) // (458 review round 1, V1-4: no worker - the progress ends with the reason)
        ShowError(IDS_OP_REFRESH, GcFormatStr(IDS_E_DISCOVER, folder.c_str(), GcAsyncFailText(ae).c_str()));
}

void CGcFrame::OpenPathDone(std::shared_ptr<CGcOpenPathResult> res, bool interactive, bool restore, unsigned pageSerial)
{
    if (restore) // 459: its restore ended - its tab (if any) is saved from now on as an open tab
        ForgetPendingRestore(res->Folder);
    // 462 (FR-009): whatever the outcome below - the awaited active tab that ended without a tab
    // hands the activation on to the leftmost restored tab
    struct CRestoreEnd
    {
        CGcFrame* F;
        std::wstring Folder;
        bool On;
        ~CRestoreEnd()
        {
            if (On)
                F->RestoreWantedEnded(Folder);
        }
    } restoreEnd{this, res->Folder, restore};
    if (res->Git.State != ggsOk)
    {
        if (!restore && GcNoGitDialog(this, res->Git))
            OpenPath(res->Folder, interactive, pageSerial); // detected again
        return;
    }
    if (res->Res == gdrOwnership)
    {
        if (restore)
            return;
        std::wstring safeDir, top;
        int r = GcOwnershipDialog(this, res->Folder, &safeDir, &top);
        // 455 H2: the top level the answer was about is opened (one question, not one
        // more for the folder below it)
        if (r == 1) // trusted permanently
            OpenPath(top, interactive, pageSerial);
        else if (r == 2) // this time only
            GcOpenWithSafeDir(this, top, safeDir, pageSerial);
        return;
    }
    if (res->Res == gdrNotRepo)
    {
        // 452 (FR-024): no message box - the "New Tab" page for the folder: the page the
        // request was made on gets it, any other route shows the page (the one that exists,
        // else a new one); a tab of the last session is skipped silently
        // (under a box or a menu the page would take the place of the tab the question
        // is about: held until it ends, like WM_GC_OPENPATH - review 452)
        if (!restore && GcModalDepth > 0)
        {
            HeldNotRepo.push_back({pageSerial, res->Folder});
            SetTimer(HWindow, 10, 200, NULL);
        }
        else if (SalGitNotRepoAction(restore, pageSerial, Page.Exists, Page.Serial) != sgnrSilent)
            ShowPage(&res->Folder);
        return;
    }
    if (res->Res != gdrOk)
    {
        if (!restore)
            ShowError(IDS_OP_REFRESH, GcFormatStr(IDS_E_DISCOVER, res->Folder.c_str(), res->Message.c_str()));
        return;
    }
    GcAddRepoTab(this, res->Paths, std::wstring(), res->Findings, !restore, pageSerial);
}

// ---------------------------------------------------------------------------
// refresh

void CGcFrame::RefreshLater(CGcTabRepo* repo, int ms)
{
    if (repo == nullptr)
        return;
    repo->RefreshPending = true;
    SetTimer(HWindow, 1000 + repo->Id, ms, NULL);
}

void CGcFrame::OnFsChange(int tabId)
{
    for (auto& t : Tabs)
    {
        if (tabId != 0 && t->Id != tabId)
            continue;
        HWND fg = GetForegroundWindow();
        bool inFront = fg != NULL && (fg == HWindow || GetAncestor(fg, GA_ROOTOWNER) == HWindow);
        if (t.get() == Repo() && GcConfigGet().Options.AutoRefresh && inFront)
            RefreshLater(t.get(), 300);
        else
            t->Stale = true;
    }
    UpdateBanner();
}

// 503 (FR-012): the Git window or one of its progress windows was activated - the active tab's view
// changed meanwhile is read again (AutoRefresh on; a running operation refreshes at its end)
void CGcFrame::RefreshStaleOnActivate()
{
    CGcTabRepo* r = Repo();
    if (r != nullptr && r->Stale && GcConfigGet().Options.AutoRefresh && r->BusyOp == 0)
        Refresh(r, false);
}

void CGcFrame::Refresh(CGcTabRepo* repo, bool history)
{
    if (repo == nullptr)
        return;
    if (repo->Refreshing)
    {
        // a refresh runs: one more follows it (changes during a build do not pile up Git runs)
        repo->RefreshAgain = true;
        repo->RefreshAgainHistory = repo->RefreshAgainHistory || history;
        return;
    }
    repo->Refreshing = true;
    repo->Stale = false;
    repo->StaleAsk = false;
    repo->RefreshPending = false;
    unsigned gen = ++repo->Generation;
    int id = repo->Id;
    GcDiffWindowsRepoChanged(id); // open diff windows of the tab show the new state too
    struct CData
    {
        CGcRepoState State;
        std::vector<CSalGitRef> Refs;
        std::vector<CSalGitStash> Stashes;
        std::vector<std::string> Remotes;
        CSalGitStatus Status;
        bool StatusOk = false;
        std::wstring RefsErr, StatusErr;
        std::string UserName, UserEmail;
        std::string PullRebase, PullFf;
        bool UsesLfs = false;
        std::string HeadOid;
    };
    auto d = std::make_shared<CData>();
    CGcRepoPaths paths = repo->Paths;
    CGcRepoCtx ctx = repo->Ctx();
    bool bare = repo->IsBare();
    DWORD ae = GcAsync(
        HWindow,
        [d, paths, ctx, bare]()
        {
            GcTrustRecheck(ctx); // review round 4 (D-F1): before the reads that run filters / textconv
            d->State = GcReadRepoState(paths);
            GcReadRefs(ctx, &d->Refs, &d->RefsErr);
            GcReadStashes(ctx, &d->Stashes);
            CGcResult rr = GcRun(ctx.Make({L"remote"}));
            if (rr.Ok())
                for (const std::string& l : SalGitLines(rr.Out))
                    if (!l.empty())
                        d->Remotes.push_back(l);
            if (!bare)
                d->StatusOk = GcReadStatus(ctx, &d->Status, &d->StatusErr);
            d->UserName = GcReadConfigValue(ctx, L"user.name");
            d->UserEmail = GcReadConfigValue(ctx, L"user.email");
            d->PullRebase = GcReadConfigValue(ctx, L"pull.rebase");
            CGcResult hb = GcRun(ctx.Make({L"symbolic-ref", L"--quiet", L"--short", L"HEAD"}));
            std::string headName = hb.Ok() ? SalGitTrimEol(hb.Out) : std::string();
            if (!headName.empty())
            {
                std::string br = GcReadConfigValue(ctx, (L"branch." + GcW(headName) + L".rebase").c_str());
                if (!br.empty())
                    d->PullRebase = br; // branch.<name>.rebase wins over pull.rebase (Git's order)
            }
            d->PullFf = GcReadConfigValue(ctx, L"pull.ff");
            d->UsesLfs = GcUsesLfs(ctx, paths);
            CGcResult r = GcRun(ctx.Make({L"rev-parse", L"--verify", L"--quiet", L"HEAD"}));
            if (r.Ok())
                d->HeadOid = SalGitTrimEol(r.Out);
        },
        [this, d, id, gen, history]()
        {
            CGcTabRepo* repo = TabById(id);
            if (repo == nullptr)
                return;
            repo->Refreshing = false;
            if (repo->RefreshAgain)
            {
                bool h = repo->RefreshAgainHistory;
                repo->RefreshAgain = repo->RefreshAgainHistory = false;
                GcPostAsync(HWindow, [this, id, h]()
                            { Refresh(TabById(id), h); });
            }
            if (repo->Generation != gen)
                return;
            bool refsChanged = repo->Refs.size() != d->Refs.size() || repo->HeadOid != d->HeadOid || !repo->Loaded;
            if (!refsChanged)
                for (size_t i = 0; i < d->Refs.size(); i++)
                    if (d->Refs[i].FullName != repo->Refs[i].FullName || d->Refs[i].Oid != repo->Refs[i].Oid)
                    {
                        refsChanged = true;
                        break;
                    }
            repo->State = d->State;
            if (repo == Repo())
                UpdateCommitHint();
            repo->Refs = std::move(d->Refs);
            repo->RefsOk = d->RefsErr.empty(); // 460: a failed read is not "no branches"
            repo->Stashes = std::move(d->Stashes);
            repo->Remotes = std::move(d->Remotes);
            if (d->StatusOk)
            {
                repo->Status = std::move(d->Status);
                repo->StatusValid = true;
            }
            repo->UserName = d->UserName;
            repo->PullConfig = SalGitPullModeFromConfig(d->PullRebase, d->PullFf);
            repo->UserEmail = d->UserEmail;
            repo->UsesLfs = d->UsesLfs;
            repo->HeadOid = d->HeadOid;
            repo->Upstreams.clear();
            for (const CSalGitRef& r : repo->Refs)
                if (r.Kind == sgrkLocal && !r.Upstream.empty())
                    repo->Upstreams.push_back({r.FullName, r.Upstream});
            repo->HeadBranch.clear();
            repo->Upstream.clear();
            repo->Push.clear();
            repo->PushRemote.clear();
            repo->Ahead = repo->Behind = 0;
            for (const CSalGitRef& r : repo->Refs)
                if (r.IsHead && r.Kind == sgrkLocal)
                {
                    repo->HeadBranch = r.Name;
                    repo->Upstream = r.Upstream;
                    repo->Push = r.Push;
                    repo->PushRemote = r.PushRemote;
                    repo->Ahead = r.Ahead;
                    repo->Behind = r.Behind;
                }
            if (repo->HeadBranch.empty() && repo->StatusValid && repo->Status.BranchHead != "(detached)")
                repo->HeadBranch = repo->Status.BranchHead; // unborn branch
            repo->Loaded = true;
            // 508: a tab in the background keeps the history load its read asks for - its activation
            // loads it (before, it was dropped: an empty History until F5)
            CSalGitHistoryOnRead hr = SalGitHistoryOnRead(history, refsChanged, repo->HistoryWanted, repo == Repo());
            if (repo != Repo())
            {
                if (hr == sghrKeep)
                    repo->HistoryWanted = true;
                return;
            }
            Sidebar.Rebuild();
            RebuildStatusLists();
            UpdateToolbar();
            UpdateStatusBar();
            UpdateBanner();
            UpdateTabs();
            UpdateCommitBar();
            if (hr == sghrLoad)
                LoadHistory(repo);
            else if (History.ShowWorktreeRow != (repo->StatusValid && !repo->Status.Entries.empty()))
            {
                // review round 4 (E-F2): the commit rows move by one - the focus and the selection
                // move with them (kept as row numbers, Shift+F10 then acted on the neighbour)
                bool show = repo->StatusValid && !repo->Status.Entries.empty();
                std::vector<int> sel = History.List.Selection();
                int focus = History.List.FocusRow();
                History.ShowWorktreeRow = show;
                History.List.Reset();
                std::vector<int> moved;
                bool lost = false; // the selected worktree row went away
                for (int r : sel)
                    if (show)
                        moved.push_back(r + 1);
                    else if (r > 0)
                        moved.push_back(r - 1);
                    else
                        lost = true;
                History.List.SetSelection(moved);
                if (focus >= 0)
                    History.List.SetFocusRow(show ? focus + 1 : focus - 1, false, false);
                if (lost)
                    SelectCommits();
            }
            else
                InvalidateRect(History.List.HWindow, NULL, FALSE);
        });
    if (ae != 0) // (458 review round 1, V1-4: no worker - Refreshing would hold every later refresh back)
    {
        repo->Refreshing = false;
        if (repo == Repo())
            ShowError(IDS_OP_REFRESH, GcAsyncFailText(ae));
    }
}

// review round 4 (E-F2): the list has no focus (a first load or a reload): the focused commit of the
// last selection comes back with its selection, quietly (the details still show it); a first load
// selects HEAD's commit (or the worktree row)
// 'final': the whole history is loaded. While it streams in, a selected commit further down is not
// there yet: the selection is completed and checked only at the end (verification 2 F5 - the first
// batch cut a two-commit compare down to one commit)
static void GcRestoreHistoryFocus(CGcFrame* f, CGcTabRepo* repo, bool final)
{
    CGcHistoryView& h = f->History;
    if (h.List.HWindow == NULL)
        return;
    auto selRows = [&]()
    {
        std::vector<int> sel;
        for (const std::string& oid : repo->SelOids)
        {
            int r = repo->Graph->RowOf(oid);
            if (r >= 0)
                sel.push_back(h.ListRowOf(r));
        }
        return sel;
    };
    if (h.List.FocusRow() >= 0)
    {
        // (only when the focus is still on the focused commit; the worktree row, which SelOids
        // never holds, stays in the selection - verification 3 F2)
        int fr = repo->FocusOid.empty() ? -1 : repo->Graph->RowOf(repo->FocusOid);
        if (final && repo->SelOids.size() > 1 && fr >= 0 && h.List.FocusRow() == h.ListRowOf(fr))
        {
            std::vector<int> sel = selRows();
            std::vector<int> cur = h.List.Selection();
            if (h.ShowWorktreeRow && !cur.empty() && cur.front() == 0)
                sel.insert(sel.begin(), 0);
            h.List.SetSelection(sel);
            if (sel.size() != repo->SelOids.size() + ((h.ShowWorktreeRow && !sel.empty() && sel.front() == 0) ? 1 : 0))
                f->SelectCommits(); // (a commit of the selection is gone: the details follow - verification F6)
        }
        return;
    }
    int keep = repo->FocusOid.empty() ? -1 : repo->Graph->RowOf(repo->FocusOid);
    // while the history streams in, the focused commit may come in a later batch: nothing is
    // focused yet (a fallback to HEAD would select HEAD and lose the selection - verification 3 F3)
    if (keep < 0 && !final && !repo->FocusOid.empty())
        return;
    if (keep >= 0)
    {
        std::vector<int> sel = selRows();
        h.List.SetSelection(sel);
        h.List.SetFocusRow(h.ListRowOf(keep), false, false);
        if (final && sel.size() != repo->SelOids.size())
            f->SelectCommits(); // (a commit of the selection is gone: the details follow - verification F6)
        return;
    }
    int row = repo->HeadOid.empty() ? -1 : repo->Graph->RowOf(repo->HeadOid);
    if (row >= 0)
        h.List.SetFocusRow(h.ListRowOf(row));
    else if (h.ShowWorktreeRow && repo->Commits.empty())
        h.List.SetFocusRow(0);
}

void CGcFrame::LoadHistory(CGcTabRepo* repo)
{
    if (repo == nullptr)
        return;
    unsigned gen = ++repo->HistoryGen;
    int id = repo->Id;
    repo->HistoryWanted = false; // 508: the load a background read asked for is this one
    repo->Commits.clear();
    repo->Graph = std::make_unique<CSalGitGraph>(10);
    repo->HistoryLoading = true;
    repo->HistoryComplete = false;
    repo->HistoryCapped = false;
    repo->HistoryError.clear();
    // review round 4 (E-F2): with the commits gone the focus would clamp onto the worktree row and the
    // focused commit (FocusOid) was never found again - unless that row itself had the focus, the
    // list starts without one and the load restores it by the commit
    bool worktreeFocused = repo == Repo() && History.ShowWorktreeRow && History.List.FocusRow() == 0;
    History.ShowWorktreeRow = repo->StatusValid && !repo->Status.Entries.empty() && !repo->IsBare();
    if (repo == Repo())
    {
        History.List.Reset();
        if (!(worktreeFocused && History.ShowWorktreeRow))
        {
            History.List.ClearSelection();
            History.List.SetFocusRow(-1, false, false);
        }
        UpdateStatusBar();
    }
    CGcLogQuery q;
    q.AllBranches = repo->Settings.BranchScope == 0;
    q.ShowRemotes = repo->Settings.ShowRemotes != FALSE;
    q.TopoOrder = repo->Settings.Order == 1;
    q.FirstParent = repo->Settings.FirstParent != FALSE;
    q.ShowTags = repo->Settings.ShowTags != FALSE;
    q.Author = History.AuthorFilter;
    q.Message = History.MessageFilter;
    q.IncludeHead = !repo->HeadOid.empty();
    int cap = GcConfigGet().Options.HistoryCap;
    q.Max = cap > 0 ? cap : 0;
    repo->GraphMode = !q.Author.empty() || !q.Message.empty() ? sggmFiltered : q.FirstParent ? sggmFirstParent
                                                                                             : sggmFull;
    // 455 P9: the load this one replaces ends now (it would read the whole history for nothing)
    if (repo->HistoryCancel)
        repo->HistoryCancel->Cancel();
    repo->HistoryCancel = std::make_shared<CGcCancel>();
    LoadHistoryMore(repo, q, gen);
}

void CGcFrame::LoadHistoryMore(CGcTabRepo* repo, CGcLogQuery q, unsigned gen)
{
    int id = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    if (!repo->HistoryCancel)
        repo->HistoryCancel = std::make_shared<CGcCancel>();
    ctx.Cancel = repo->HistoryCancel.get(); // (closing the tab cancels it too)
    ctx.KeepCancel = repo->HistoryCancel;
    HWND hwnd = HWindow;
    auto err = std::make_shared<std::wstring>();
    auto total = std::make_shared<int>(0);
    repo->HistoryLoading = true;
    DWORD ae = GcAsync(
        hwnd,
        [ctx, q, hwnd, id, gen, err, total, this]()
        {
            std::vector<CSalGitLogRecord> pending;
            DWORD last = GetTickCount();
            bool first = true;
            auto flush = [&]()
            {
                if (pending.empty())
                    return;
                auto batch = std::make_shared<std::vector<CSalGitLogRecord>>(std::move(pending));
                pending.clear();
                GcPostAsync(hwnd, [this, batch, id, gen]()
                            { AppendHistory(id, gen, *batch); });
            };
            GcStreamLog(
                ctx, q,
                [&](std::vector<CSalGitLogRecord>& batch)
                {
                    *total += (int)batch.size();
                    for (auto& r : batch)
                        pending.push_back(std::move(r));
                    DWORD now = GetTickCount();
                    if ((first && pending.size() >= 200) || pending.size() >= 2000 || now - last >= 50)
                    {
                        first = false;
                        last = now;
                        flush();
                    }
                },
                err.get());
            flush();
        },
        [this, id, gen, err, total, q]()
        {
            CGcTabRepo* repo = TabById(id);
            if (repo == nullptr || repo->HistoryGen != gen)
                return;
            repo->HistoryLoading = false;
            repo->HistoryError = GcU8(*err);
            repo->HistoryCapped = q.Max > 0 && *total >= q.Max;
            repo->HistoryComplete = !repo->HistoryCapped;
            repo->Graph->Finish();
            if (repo == Repo())
            {
                History.List.Reset();
                UpdateStatusBar();
                UpdateBanner();
                GcRestoreHistoryFocus(this, repo, true);
                if (History.List.FocusRow() < 0 && History.List.HWindow != NULL && History.ShowWorktreeRow)
                    History.List.SetFocusRow(0); // (no commit to focus: the worktree row)
                else if (History.List.FocusRow() < 0)
                    SelectCommits(); // (nothing to select: the details keep no old commit - verification F6)
                if (!err->empty())
                    ShowError(IDS_OP_LOADHISTORY, *err);
            }
        });
    if (ae != 0) // (458 review round 1, V1-4: no worker - the history is not left loading)
    {
        repo->HistoryLoading = false;
        repo->HistoryError = GcU8(GcAsyncFailText(ae));
        if (repo == Repo())
        {
            UpdateStatusBar();
            ShowError(IDS_OP_LOADHISTORY, GcAsyncFailText(ae));
        }
    }
}

void CGcFrame::AppendHistory(int id, unsigned gen, std::vector<CSalGitLogRecord>& batch)
{
    CGcTabRepo* repo = TabById(id);
    if (repo == nullptr || repo->HistoryGen != gen)
        return;
    for (CSalGitLogRecord& r : batch)
    {
        repo->Graph->Add(r.Oid, r.Parents, repo->GraphMode); // 455 O2
        repo->Commits.push_back(std::move(r));
    }
    if (repo == Repo())
    {
        History.List.Reset();
        GcRestoreHistoryFocus(this, repo, false);
        UpdateStatusBar();
    }
}

void CGcFrame::LoadMoreHistory()
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr || repo->HistoryLoading || !repo->HistoryCapped)
        return;
    CGcLogQuery q;
    q.AllBranches = repo->Settings.BranchScope == 0;
    q.ShowRemotes = repo->Settings.ShowRemotes != FALSE;
    q.TopoOrder = repo->Settings.Order == 1;
    q.FirstParent = repo->Settings.FirstParent != FALSE;
    q.ShowTags = repo->Settings.ShowTags != FALSE;
    q.Author = History.AuthorFilter;
    q.Message = History.MessageFilter;
    q.IncludeHead = !repo->HeadOid.empty();
    q.Skip = (int)repo->Commits.size();
    int cap = GcConfigGet().Options.HistoryCap;
    q.Max = cap > 0 ? cap : 0;
    repo->HistoryCapped = false;
    LoadHistoryMore(repo, q, repo->HistoryGen);
}

// ---------------------------------------------------------------------------
// selection in History -> details and changed files

void CGcFrame::SelectCommits()
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    std::vector<int> sel = History.List.Selection();
    std::vector<std::string> oids;
    bool worktree = false;
    for (int row : sel)
    {
        int c = History.CommitRow(row);
        if (c < 0)
            worktree = true;
        else if (c < (int)repo->Commits.size())
            oids.push_back(repo->Commits[c].Oid);
    }
    repo->SelOids = oids;
    int focus = History.List.FocusRow();
    int fc = focus >= 0 ? History.CommitRow(focus) : -2;
    if (fc >= 0 && fc < (int)repo->Commits.size())
        repo->FocusOid = repo->Commits[fc].Oid;
    if (worktree && oids.empty())
    {
        ShowWorktreeChanges();
        return;
    }
    if (oids.empty())
    {
        Details.SetCommit(nullptr, GcStr(IDS_D_NOSELECTION));
        Changed.Files.clear();
        Changed.ContextA.clear();
        Changed.ContextB.clear();
        Changed.List.Reset();
        Changed.Header.SetText(1, std::wstring());
        return;
    }
    std::string a, b;
    if (oids.size() >= 2 || (worktree && !oids.empty()))
    {
        // two commits: the files changed between the older and the newer (the list order is
        // newest first); the worktree row with a commit: the commit against the working tree
        if (worktree)
        {
            a = oids.front();
            b.clear();
        }
        else
        {
            b = oids.front();
            a = oids.back();
        }
    }
    else
        b = oids.front();
    Changed.ContextA = a;
    Changed.ContextB = b;
    Changed.Loading = true;
    Changed.Files.clear();
    Changed.List.Reset();
    unsigned gen = ++SelectionGen;
    CGcRepoCtx ctx = repo->Ctx();
    auto rec = std::make_shared<CSalGitShowRecord>();
    auto files = std::make_shared<std::vector<CSalGitChange>>();
    auto ok = std::make_shared<bool>(false);
    bool between = oids.size() >= 2 || worktree;
    std::string showOid = between ? std::string() : b;
    DWORD ae = GcAsync(
        HWindow,
        [ctx, rec, files, ok, a, b, showOid]()
        {
            if (!showOid.empty())
                *ok = GcReadShow(ctx, showOid, rec.get());
            GcReadChanges(ctx, a, b, files.get());
        },
        [this, gen, rec, files, ok, a, b, between, worktree]()
        {
            if (gen != SelectionGen)
                return;
            Changed.Loading = false;
            Changed.Files.clear();
            for (const CSalGitChange& c : *files)
            {
                CGcFileItem f;
                f.Path = c.Path;
                f.OrigPath = c.OrigPath;
                f.Status = c.Status;
                Changed.Files.push_back(f);
            }
            Changed.List.Reset();
            Changed.List.SetFocusRow(Changed.Files.empty() ? -1 : 0, false, true);
            std::wstring count = GcFormatStr(IDS_D_FILES, (int)Changed.Files.size());
            // a merge commit lists its changes against its first parent: the header says so
            if (!between && *ok && rec->Parents.size() > 1)
                count = GcFormatStr(IDS_D_FILESVSPARENT, count.c_str(), GcW(rec->Parents[0].substr(0, 7)).c_str());
            Changed.Header.SetText(1, count);
            if (between)
            {
                std::wstring sa = GcW(a.substr(0, 7)), sb = worktree ? GcStr(IDS_H_UNCOMMITTED) : GcW(b.substr(0, 7));
                Details.SetCommit(nullptr, GcFormatStr(IDS_D_BETWEEN, sa.c_str(), sb.c_str()));
            }
            else
                Details.SetCommit(*ok ? rec.get() : nullptr, GcStr(IDS_D_NOSELECTION));
        });
    if (ae != 0) // (458 review round 1, V1-4: no worker - the list is not left loading)
    {
        Changed.Loading = false;
        Changed.List.Reset();
        ShowError(IDS_OP_REFRESH, GcAsyncFailText(ae));
    }
}

void CGcFrame::ShowWorktreeChanges()
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    ++SelectionGen;
    Changed.ContextA = repo->HeadOid;
    Changed.ContextB.clear();
    Changed.Loading = false;
    Changed.Files.clear();
    for (const CSalGitStatusEntry& e : repo->Status.Entries)
    {
        if (e.Kind == sgskIgnored)
            continue;
        CGcFileItem f;
        f.Path = e.Path;
        f.OrigPath = e.OrigPath;
        f.Index = e.IndexState;
        f.Work = e.WorktreeState;
        f.Conflict = e.Kind == sgskUnmerged;
        f.Status = e.Kind == sgskUntracked ? '?' : f.Conflict ? 'U'
                                                              : (e.WorktreeState != '.' ? e.WorktreeState : e.IndexState);
        Changed.Files.push_back(f);
    }
    Changed.List.Reset();
    Changed.Header.SetText(1, GcFormatStr(IDS_D_FILES, (int)Changed.Files.size()));
    Details.SetCommit(nullptr, GcStr(IDS_D_WORKTREE));
}

// 455 T3: the key a status row keeps across a refresh ("<staged>|<path>")
static std::string GcStatusKey(const CGcFileItem& f)
{
    return std::string(f.Staged ? "1|" : "0|") + f.Path;
}

void CGcFrame::RebuildStatusLists()
{
    CGcTabRepo* repo = Repo();
    // 455 T3: the selection and the focus follow the files, not the row numbers (a file added
    // above the selected one moved the selection onto another file)
    struct CKeep
    {
        std::vector<std::string> Sel;
        std::string Focus;
    } keep[2];
    CGcFilesView* views[2] = {&StagedList, &UnstagedList};
    for (int v = 0; v < 2; v++)
    {
        for (int row : views[v]->List.Selection())
            if (row >= 0 && row < (int)views[v]->Files.size())
                keep[v].Sel.push_back(GcStatusKey(views[v]->Files[row]));
        int fr = views[v]->List.FocusRow();
        if (fr >= 0 && fr < (int)views[v]->Files.size())
            keep[v].Focus = GcStatusKey(views[v]->Files[fr]);
    }
    StagedList.Files.clear();
    UnstagedList.Files.clear();
    if (repo != nullptr && repo->StatusValid)
    {
        for (const CSalGitStatusEntry& e : repo->Status.Entries)
        {
            CGcFileItem f;
            f.Path = e.Path;
            f.OrigPath = e.OrigPath;
            f.Index = e.IndexState;
            f.Work = e.WorktreeState;
            f.Submodule = !e.Sub.empty() && e.Sub[0] == 'S';
            if (e.Kind == sgskUnmerged)
            {
                f.Conflict = true;
                f.ConflictKind = e.Conflict;
                f.Status = 'U';
                if (StatusShow == 0 || StatusShow == 1 || StatusShow == 4)
                    UnstagedList.Files.push_back(f);
                continue;
            }
            if (e.Kind == sgskIgnored)
            {
                if (StatusShow == 3 || StatusShow == 4)
                {
                    f.Status = '!';
                    UnstagedList.Files.push_back(f);
                }
                continue;
            }
            if (e.Kind == sgskUntracked)
            {
                if (StatusShow == 0 || StatusShow == 2 || StatusShow == 4)
                {
                    f.Status = '?';
                    UnstagedList.Files.push_back(f);
                }
                continue;
            }
            if (StatusShow == 1 || StatusShow == 2 || StatusShow == 3)
                continue;
            if (e.IndexState != '.')
            {
                CGcFileItem s = f;
                s.Status = e.IndexState;
                s.Staged = true;
                StagedList.Files.push_back(s);
            }
            if (e.WorktreeState != '.')
            {
                CGcFileItem u = f;
                u.Status = e.WorktreeState;
                u.OrigPath.clear();
                UnstagedList.Files.push_back(u);
            }
        }
    }
    auto byPath = [](const CGcFileItem& a, const CGcFileItem& b)
    { return SalNameOrderCompareCI(a.Path.c_str(), (int)a.Path.size(), b.Path.c_str(), (int)b.Path.size()) < 0; };
    std::stable_sort(StagedList.Files.begin(), StagedList.Files.end(), byPath);
    std::stable_sort(UnstagedList.Files.begin(), UnstagedList.Files.end(), byPath);
    StagedList.List.Reset();
    UnstagedList.List.Reset();
    for (int v = 0; v < 2; v++)
    {
        std::vector<std::string> keys;
        for (const CGcFileItem& f : views[v]->Files)
            keys.push_back(GcStatusKey(f));
        std::vector<int> rows = SalGitRestoreSelection(keep[v].Sel, keys);
        if (!keep[v].Focus.empty())
        {
            std::vector<int> fr = SalGitRestoreSelection({keep[v].Focus}, keys);
            views[v]->List.SetFocusRow(fr.empty() ? -1 : fr[0], false, false);
        }
        views[v]->List.SetSelection(rows);
    }
    StagedList.Header.SetText(1, GcFormatStr(IDS_S_STAGED, (int)StagedList.Files.size()));
    UnstagedList.Header.SetText(1, GcFormatStr(IDS_S_UNSTAGED, (int)UnstagedList.Files.size()));
    StagedList.Header.SetEnabled(CM_B_UNSTAGEALL_S, !StagedList.Files.empty());
    StagedList.Header.SetEnabled(CM_B_UNSTAGESEL_S, !StagedList.Selected().empty());
    UnstagedList.Header.SetEnabled(CM_B_STAGEALL_S, !UnstagedList.Files.empty());
    UnstagedList.Header.SetEnabled(CM_B_STAGESEL_S, !UnstagedList.Selected().empty());
    if (!SidebarShownNow)
    {
        History.UpdateFilterBar();                   // its "File Status (n)" button
        PostMessageW(HWindow, WM_GC_RELAYOUT, 0, 0); // the edits over the bar follow its new layout
    }
    if (repo != nullptr && repo->View == 1 && History.ShowWorktreeRow && History.List.FocusRow() == 0 &&
        History.List.IsSelected(0))
        ShowWorktreeChanges();
}

// ---------------------------------------------------------------------------
// tabs

void CGcFrame::UpdateTabs()
{
    TabStrip.Tabs.clear();
    for (auto& t : Tabs)
    {
        CGcTabItem it;
        it.Title = t->Title();
        it.Tip = t->Paths.TopLevel;
        it.Id = t->Id; // 463: the strip's glides follow the tab, not its index
        it.Busy = t->BusyOp != 0 || t->HistoryLoading;
        // 451 M5: a failure not seen yet marks its tab
        if (t->Run && t->Run->State == sgrsFailed && !t->Run->Acknowledged && t.get() != Repo())
        {
            it.Failed = true;
            it.Tip = GcFormatStr(IDS_PW_TABFAILED, t->Title().c_str(), t->Run->Name.c_str()) + L"\n" + t->Paths.TopLevel;
        }
        // 461 FR-015: a kept success or a cancel waits on its tab (shown with the veil on return)
        else if (t->Run && (t->Run->State == sgrsSucceeded || t->Run->State == sgrsCancelled) && !t->Run->Acknowledged &&
                 t.get() != Repo())
        {
            it.Waits = true;
            it.Tip = GcFormatStr(IDS_PW_TABWAITS, t->Title().c_str(), t->Run->Name.c_str()) + L"\n" + t->Paths.TopLevel;
        }
        TabStrip.Tabs.push_back(it);
    }
    // 452: the "New Tab" page's item at its position
    int tabs = (int)Tabs.size();
    int pageStrip = SalGitPageStrip(tabs, Page.Exists, PagePos()); // 462: always the last item
    if (pageStrip >= 0)
    {
        CGcTabItem it;
        it.Title = GcStr(IDS_L_TAB_NEW);
        it.Tip = Page.Folder.empty() ? it.Title : it.Title + L"\n" + Page.Folder;
        it.Page = true;
        it.Id = -1; // (463)
        TabStrip.Tabs.insert(TabStrip.Tabs.begin() + pageStrip, it);
    }
    int activeStrip = PageActive() ? pageStrip : SalGitTabToStrip(Active, tabs, Page.Exists, PagePos());
    TabStrip.Active = activeStrip < 0 ? -1 : activeStrip;
    TabStrip.PlusOff = !SalGitNewTabOn(PageActive()); // 459: "+" never does visibly nothing
    TabStrip.Relayout();
    if (Active < 0 && Welcome.HWindow != NULL)
        Welcome.Rebuild(); // the start panel shows the heading and the open state of the tabs
    // the state for the GUI probes (specs/452-git-client-new-tab-panel/probe): window properties only
    SetPropW(HWindow, L"TcGit.Page", (HANDLE)(INT_PTR)(!Page.Exists ? 0 : PageActive() ? 2
                                                                                       : 1));
    SetPropW(HWindow, L"TcGit.PagePos", (HANDLE)(INT_PTR)(Page.Exists ? PagePos() : -1));
    SetPropW(HWindow, L"TcGit.StripActive", (HANDLE)(INT_PTR)TabStrip.Active);
    SetPropW(HWindow, L"TcGit.PlusOff", (HANDLE)(INT_PTR)(TabStrip.PlusOff ? 1 : 0)); // (probe 459)
    SetPropW(HWindow, L"TcGit.Tabs", (HANDLE)(INT_PTR)Tabs.size());                   // (also here: a tab closed behind the page, 459)
}

int CGcFrame::TabIndexById(int id)
{
    for (int i = 0; i < (int)Tabs.size(); i++)
        if (Tabs[i]->Id == id)
            return i;
    return -1;
}

int CGcFrame::TabOfRepo(const std::string& identity, const std::wstring& topLevel)
{
    std::string b = GcU8(topLevel);
    for (int i = 0; i < (int)Tabs.size(); i++)
    {
        const CGcRepoPaths& p = Tabs[i]->Paths;
        std::string a = GcU8(p.TopLevel);
        if ((!identity.empty() && p.Identity == identity) || SalNameOrderEqualCI(a.c_str(), (int)a.size(), b.c_str(), (int)b.size()))
            return i;
    }
    return -1;
}

CGcTabRepo* CGcFrame::ContextRepo()
{
    CGcTabRepo* r = Repo();
    if (r == nullptr && PageActive())
        r = TabById(Page.PrevTabId);
    return r;
}

void CGcFrame::LeaveActiveRepo()
{
    CGcTabRepo* old = Repo();
    if (old == nullptr)
        return;
    // keep the view state of the tab
    int len = CommitEdit != NULL ? GetWindowTextLengthW(CommitEdit) : 0;
    std::wstring msg(len, L'\0');
    if (len > 0)
        GetWindowTextW(CommitEdit, &msg[0], len + 1);
    old->DraftMessage = msg;
    old->Amend = CommitAmend;
}

void CGcFrame::ShowNoRepoView()
{
    UpdateTabs(); // (rebuilds the start panel)
    ApplyView();
    UpdateToolbar();
    UpdateStatusBar();
    UpdateBanner();
    UpdateTitle();
    TickRuns(); // 451: a run's window follows its tab (the clone's has none)
}

void CGcFrame::ShowPage(const std::wstring* folder)
{
    // the focus starts at the top (for a folder: Create - the old box's default) on a new page or
    // a new folder; going back to the same page keeps where the user was (review 452)
    bool fresh = !Page.Exists || (folder != nullptr && *folder != Page.Folder);
    if (!Page.Exists)
    {
        Page = CGcNewTabPage();
        Page.Exists = true; // (462: always the strip's last item)
        Page.Serial = NextPageSerial++;
    }
    if (folder != nullptr)
        Page.Folder = *folder;
    if (Active >= 0)
    {
        CGcTabRepo* r = Repo();
        Page.PrevTabId = r != nullptr ? r->Id : 0;
        LeaveActiveRepo();
        Active = -1;
    }
    if (fresh)
        Welcome.Focus = Page.Folder.empty() ? 0 : 2;
    ShowNoRepoView();
    if (Welcome.HWindow != NULL)
        SetFocus(Welcome.HWindow);
}

void CGcFrame::DropPage()
{
    Page = CGcNewTabPage();
}

void CGcFrame::ClosePage()
{
    if (!Page.Exists)
        return;
    bool wasActive = PageActive();
    int prev = TabIndexById(Page.PrevTabId);
    int pos = PagePos();
    if (wasActive && SalGitPageCloseTarget(prev, pos, (int)Tabs.size()) < 0)
    {
        // 459: the page is the only tab - closing it closes the window (its ordinary close: the
        // question about running operations; a close that is refused leaves the page as it was)
        PostMessageW(HWindow, WM_CLOSE, 0, 0);
        return;
    }
    DropPage();
    if (!wasActive)
    {
        UpdateTabs();
        return;
    }
    ActivateTab(SalGitPageCloseTarget(prev, pos, (int)Tabs.size()));
}

void CGcFrame::ActivateStrip(int strip)
{
    int t = SalGitStripToTab(strip, (int)Tabs.size(), Page.Exists, PagePos());
    if (t == -1)
    {
        if (!PageActive())
            ShowPage(nullptr);
    }
    else if (t >= 0 && t != Active)
        ActivateTab(t);
}

bool CGcFrame::ForgetRecent(const std::wstring& path, const std::string& identity)
{
    // FR-032: the open tab keeps and saves its settings - its entry would come back at once
    if (TabOfRepo(identity, path) >= 0)
        return false;
    if (!GcRepoForget(identity, path))
        return false;
    GcPostMainRequest(gmrSaveConfig, std::wstring());
    FillRecentMenu();
    return true;
}

void CGcFrame::ActivateTab(int index)
{
    if (index < 0 || index >= (int)Tabs.size())
        return;
    LeaveActiveRepo();
    Active = index;
    CGcTabRepo* repo = Repo();
    ++SelectionGen;
    History.List.SetFocusRow(-1, false, false);
    History.List.ClearSelection();
    History.ShowWorktreeRow = repo->StatusValid && !repo->Status.Entries.empty() && !repo->IsBare();
    // 508: the tab's list was loaded with the filters of the view (they are cleared here): such a
    // list is not the tab's history - it is loaded again below
    bool filteredList = repo->GraphMode == sggmFiltered;
    History.AuthorFilter.clear();
    History.MessageFilter.clear();
    // 508: the fields show the filters in force (they kept the left tab's text over the unfiltered
    // list); their EN_CHANGE finds field and filter equal - nothing is applied again
    for (HWND e : {History.AuthorEdit, History.MessageEdit})
        if (e != NULL && GetWindowTextLengthW(e) > 0)
            SetWindowTextW(e, L"");
    if (CommitEdit != NULL)
        SetCommitText(repo->DraftMessage.c_str());
    UpdateCommitHint();
    CommitAmend = repo->Amend;
    CommitPush = repo->Settings.PushAfterCommit != FALSE;
    CommitSignOff = repo->Settings.SignOff != FALSE;
    CommitNoVerify = false;
    Changed.Files.clear();
    Changed.List.Reset();
    Changed.Header.SetText(1, std::wstring()); // 508: the left tab's "N files" goes with its list
    // 455 T3: another tab's files - the rows selected in the previous tab mean nothing here
    StagedList.Files.clear();
    UnstagedList.Files.clear();
    StagedList.List.ClearSelection();
    UnstagedList.List.ClearSelection();
    StagedList.List.SetFocusRow(-1, false, false);
    UnstagedList.List.SetFocusRow(-1, false, false);
    Details.SetCommit(nullptr, GcStr(IDS_D_NOSELECTION));
    History.UpdateFilterBar();
    ApplyView();
    Sidebar.Rebuild();
    RebuildStatusLists();
    History.List.Reset();
    UpdateTabs();
    UpdateToolbar();
    UpdateStatusBar();
    UpdateBanner();
    UpdateTitle();
    UpdateCommitBar();
    TickRuns();     // 451: the windows follow their tabs (clarify 2026-12-04)
    SaveOpenTabs(); // 462: the active tab is saved with the tabs (FR-009)
    // 508: also a history load a read asked for while the tab was in the background, or a list
    // loaded with the filters cleared above
    CSalGitActivateHistory ah = SalGitActivateHistory(repo->Loaded, repo->Stale, repo->HistoryWanted, filteredList);
    if (ah == sgahRead || ah == sgahReadWithHistory)
        Refresh(repo, ah == sgahReadWithHistory);
    else if (ah == sgahLoad)
        LoadHistory(repo);
    else if (!repo->Commits.empty())
    {
        int row = repo->FocusOid.empty() ? -1 : repo->Graph->RowOf(repo->FocusOid);
        if (row >= 0)
            History.List.SetFocusRow(History.ListRowOf(row));
    }
    // 452: leaving the start panel (the "New Tab" page) - the focus was on it,
    // now hidden: the view's main list takes it
    HWND fh = GetFocus();
    if (fh != NULL && (fh == Welcome.HWindow || (IsChild(HWindow, fh) && !IsWindowVisible(fh))))
        SetFocus(repo->View == 1 ? History.List.HWindow : UnstagedList.List.HWindow);
}

void CGcFrame::CloseTab(int index)
{
    if (index < 0 || index >= (int)Tabs.size())
        return;
    CGcTabRepo* t = Tabs[index].get();
    if (t->BusyOp != 0)
    {
        ShowInfo(GcStr(IDS_E_BUSY));
        return;
    }
    t->Cancel->Cancel();
    t->BgCancel->Cancel();
    if (t->HistoryCancel)
        t->HistoryCancel->Cancel();
    GcWatchStop(t->Id);
    if (t->Run)
    {
        std::shared_ptr<CGcOpRun> run = t->Run;
        t->Run.reset();
        AckRun(run); // its window goes with the tab
    }
    if (index == Active)
    {
        // the draft of the closing tab is kept on disk
        int len = CommitEdit != NULL ? GetWindowTextLengthW(CommitEdit) : 0;
        std::wstring msg(len, L'\0');
        if (len > 0)
            GetWindowTextW(CommitEdit, &msg[0], len + 1);
        t->DraftMessage = msg;
    }
    GcSaveDraft(t);
    bool wasActive = index == Active;
    Tabs.erase(Tabs.begin() + index);
    SaveOpenTabs(); // (462: the page stays the last item - PagePos())
    if (Active < 0) // 452: the page is active - a tab behind it closed (middle click)
    {
        UpdateTabs(); // (the start panel: its recent item is no longer open; the heading when none is left)
        UpdateTitle();
        return;
    }
    if (wasActive && Tabs.empty())
    {
        // the last repository tab: the page - the one that exists (where the user left it, with its
        // folder line), else a new one (459: there is no window without a tab); ShowPage moves the
        // keyboard to the panel (it is not left on the hidden list - review 452)
        Active = -1;
        ShowPage(nullptr);
        return;
    }
    if (!wasActive)
    {
        // 508 review 1: a tab in the background closed - the active tab stays as it is (activating it
        // again cleared its selection, and since 508 its history filter, reloading a filtered list;
        // 452: a tab that is active already is not activated again)
        if (index < Active)
            Active--;
        SaveOpenTabs(); // (the active tab's index moved)
        UpdateTabs();
        UpdateTitle();
        return;
    }
    if (Active >= (int)Tabs.size())
        Active = (int)Tabs.size() - 1;
    int a = Active;
    Active = -1; // ActivateTab does not save the closed tab's draft into another tab
    ActivateTab(a);
}

void CGcFrame::ForgetPendingRestore(const std::wstring& folder)
{
    for (size_t i = 0; i < PendingRestores.size(); i++)
        if (PendingRestores[i] == folder) // (the very string CreateFrame posted)
        {
            PendingRestores.erase(PendingRestores.begin() + i);
            return;
        }
}

static bool GcSameTop(const std::wstring& x, const std::wstring& y)
{
    std::string a = GcU8(x), b = GcU8(y);
    return SalNameOrderEqualCI(a.c_str(), (int)a.size(), b.c_str(), (int)b.size());
}

bool CGcFrame::TakeMentioned(const std::wstring& topLevel)
{
    for (size_t i = 0; i < MentionedRestores.size(); i++)
        if (GcSameTop(MentionedRestores[i], topLevel))
        {
            MentionedRestores.erase(MentionedRestores.begin() + i);
            return true;
        }
    return false;
}

int CGcFrame::SessionRankOf(const std::wstring& topLevel) const
{
    for (size_t i = 0; i < SessionOrder.size(); i++)
        if (GcSameTop(SessionOrder[i], topLevel))
            return (int)i;
    return -1;
}

bool CGcFrame::WaitingForActive() const
{
    // the start page the awaited tab is to replace is still the active one (any choice of the
    // user meanwhile - another tab, a repository, "+" - ends the waiting)
    return !WantActive.empty() && PageActive() && Page.Serial == WantActivePage && Page.Folder.empty();
}

void CGcFrame::SaveOpenTabs()
{
    // 462: in the strip's order
    std::vector<std::wstring> tops;
    std::vector<int> ranks;
    for (auto& t : Tabs)
    {
        tops.push_back(t->Paths.TopLevel);
        ranks.push_back(t->Rank);
    }
    // 459: a tab of the last session whose restore has not ended yet stays saved (a close of the
    // window in that second - one Esc on the page - saved only the tabs restored so far);
    // 462: at its saved place among the restored tabs
    for (const std::wstring& p : PendingRestores)
    {
        bool have = false;
        for (const std::wstring& t : tops)
            if (GcSameTop(t, p))
                have = true;
        if (have)
            continue;
        int rank = SessionRankOf(p);
        int at = SalGitRestoreInsertAt(ranks.data(), (int)ranks.size(), rank);
        tops.insert(tops.begin() + at, p);
        ranks.insert(ranks.begin() + at, rank);
    }
    // 462 (FR-009): the tab active now; with the page active, the tab it was opened from; while the
    // start waits for the saved active tab, that one; while no tab has been chosen yet (the window
    // opened for a folder outside a repository shows its page), the one saved before (review 462 #6)
    std::wstring active;
    if (WaitingForActive())
        active = WantActive;
    else if (CGcTabRepo* r = ContextRepo())
        active = r->Paths.TopLevel;
    else
        active = SessionActive;
    int activeIndex = -1;
    for (size_t i = 0; i < tops.size() && !active.empty(); i++)
        if (GcSameTop(tops[i], active))
        {
            activeIndex = (int)i;
            break;
        }
    GcConfigChange([&](CGcConfig& c)
                   {
        c.OpenTabs = tops;
        c.OpenTabsActive = activeIndex; });
}

void CGcFrame::MoveTab(int from, int to, bool activate)
{
    int n = (int)Tabs.size();
    if (from < 0 || from >= n || to < 0 || to >= n)
        return;
    if (from != to)
    {
        int activeId = Active >= 0 ? Tabs[Active]->Id : 0;
        std::unique_ptr<CGcTabRepo> t = std::move(Tabs[from]);
        Tabs.erase(Tabs.begin() + from);
        Tabs.insert(Tabs.begin() + to, std::move(t));
        if (activeId != 0)
            Active = TabIndexById(activeId); // (the active tab's content stays - only its index moved)
    }
    if (activate && Active != to)
        ActivateTab(to); // (saves the order too)
    else
    {
        if (from != to)
            SaveOpenTabs();
        UpdateTabs();
    }
}

void CGcFrame::RestoreWantedEnded(const std::wstring& folder)
{
    if (WantActive.empty() || WantActive != folder)
        return; // (another restore, or the awaited tab arrived: GcAddRepoTab cleared it)
    if (!WaitingForActive())
    {
        WantActive.clear(); // the user has chosen meanwhile
        return;
    }
    // the leftmost tab that is or will be restored: the lowest rank among the tabs and the
    // restores still under way
    int bestRank = 0x7fffffff, bestTab = -1;
    std::wstring bestPending;
    for (int i = 0; i < (int)Tabs.size(); i++)
        if (Tabs[i]->Rank >= 0 && Tabs[i]->Rank < bestRank)
        {
            bestRank = Tabs[i]->Rank;
            bestTab = i;
        }
    for (const std::wstring& p : PendingRestores)
    {
        int r = SessionRankOf(p);
        if (r >= 0 && r < bestRank)
        {
            bestRank = r;
            bestTab = -1;
            bestPending = p;
        }
    }
    if (bestTab < 0 && bestPending.empty() && !Tabs.empty())
        bestTab = 0; // (no restored tab: the leftmost one)
    if (!bestPending.empty())
    {
        WantActive = bestPending; // waits on (the start page stays)
        SaveOpenTabs();
        return;
    }
    WantActive.clear();
    if (bestTab >= 0)
    {
        DropPage(); // the start page's place: one activation
        ActivateTab(bestTab);
    }
}

void CGcFrame::OnTabsCommand(int code, int strip)
{
    // 452: the strip's index -> a repository tab, or -1 = the "New Tab" page
    int index = SalGitStripToTab(strip, (int)Tabs.size(), Page.Exists, PagePos());
    switch (code)
    {
    case GCN_TAB_SELECT:
        ActivateStrip(strip);
        break;
    case GCN_TAB_CLOSE:
        if (index == -1)
            ClosePage();
        else if (index >= 0)
            CloseTab(index);
        break;
    case GCN_TAB_NEW:
        OnCommand(CM_NEWTAB, NULL, 0);
        break;
    case GCN_TAB_CONTEXT:
    {
        if (index == -1) // the page: only what applies to it (FR-012)
        {
            unsigned serial = Page.Serial;
            HMENU m = CreatePopupMenu();
            GcMenuAdd(m, CM_CLOSETAB, GcStr(IDS_M_CLOSETAB));
            POINT pt;
            GetCursorPos(&pt);
            int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
            DestroyMenu(m);
            if (cmd == CM_CLOSETAB && Page.Exists && Page.Serial == serial) // (the same page: a result may have replaced it)
                ClosePage();
            break;
        }
        if (index < 0)
            break;
        HMENU m = CreatePopupMenu();
        GcMenuAdd(m, CM_REFRESH, GcStr(IDS_M_REFRESH));
        GcMenuAdd(m, CM_SHOWINPANEL, GcStr(IDS_M_SHOWINPANEL));
        GcMenuAdd(m, CM_EXPLORER, GcStr(IDS_M_EXPLORER));
        GcMenuAdd(m, CM_TERMINAL, GcStr(IDS_M_TERMINAL));
        GcMenuAddSep(m);
        // 462 (FR-017): the keys' items, off where the tab cannot move (the menu acts on the active
        // tab: the right click selected it)
        GcMenuAdd(m, CM_MOVETABLEFT, GcStr(IDS_M_MOVETABLEFT), CmdEnabled(CM_MOVETABLEFT));
        GcMenuAdd(m, CM_MOVETABRIGHT, GcStr(IDS_M_MOVETABRIGHT), CmdEnabled(CM_MOVETABRIGHT));
        GcMenuAddSep(m);
        GcMenuAdd(m, CM_CLOSETAB, GcStr(IDS_M_CLOSETAB));
        POINT pt;
        GetCursorPos(&pt);
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m);
        if (cmd != 0)
            OnCommand(cmd, NULL, 0);
        break;
    }
    }
}

// ---------------------------------------------------------------------------
// view switching and layout

void CGcFrame::SetView(int view)
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    if (view == 0 && repo->IsBare())
        view = 1;
    repo->View = view;
    repo->Settings.View = view;
    ApplyView();
    Sidebar.List.Invalidate();
    if (view == 0)
        SetFocus(UnstagedList.Files.empty() && !StagedList.Files.empty() ? StagedList.List.HWindow : UnstagedList.List.HWindow);
    else
        SetFocus(History.List.HWindow);
}

void CGcFrame::ApplyView()
{
    CGcTabRepo* repo = Repo();
    bool has = repo != nullptr;
    bool status = has && repo->View == 0;
    bool hist = has && !status;
    auto show = [](HWND h, bool s)
    {
        if (h != NULL)
            ShowWindow(h, s ? SW_SHOWNA : SW_HIDE);
    };
    show(Sidebar.List.HWindow, has && SidebarVisible);
    show(Sidebar.Filter, has && SidebarVisible);
    show(History.FilterBar.HWindow, hist);
    show(History.JumpEdit, hist);
    show(History.AuthorEdit, hist);
    show(History.MessageEdit, hist);
    show(History.List.HWindow, hist);
    show(Changed.Header.HWindow, hist);
    show(Changed.List.HWindow, hist);
    show(Details.HWindow, hist);
    show(StatusFilterBar.HWindow, status);
    show(StagedList.Header.HWindow, status);
    show(StagedList.List.HWindow, status);
    show(UnstagedList.Header.HWindow, status);
    show(UnstagedList.List.HWindow, status);
    show(RulerBand.HWindow, status);
    show(CommitEdit, status);
    show(CommitBar.HWindow, status);
    show(Welcome.HWindow, !has);
    Layout();
}

void CGcFrame::Layout()
{
    if (HWindow == NULL || TabStrip.HWindow == NULL)
        return;
    RECT c;
    GetClientRect(HWindow, &c);
    UINT dpi = Dpi();
    int widthDip = MulDiv(c.right, 96, (int)dpi);
    // feature 570: a larger text needs the room of a narrower window
    CSalGitCollapse col = SalGitCollapseFor(MulDiv(widthDip, GcFonts(dpi).Size100, GcFonts(dpi).Size));
    CGcConfig cfg = GcConfigGet();
    Toolbar.Labels = col.ToolbarLabels && cfg.Window.ToolbarLabels;
    Toolbar.FoldRight = !col.RightGroupInline;
    // History columns that hide on narrow windows
    for (CGcColumn& cl : History.List.Columns)
    {
        if (cl.Id == 3)
            cl.Visible = col.ShowAuthor && !History.HiddenColumn(3);
        else if (cl.Id == 2)
            cl.Visible = col.ShowDate && !History.HiddenColumn(2);
        else if (cl.Id == 4)
            cl.Visible = col.ShowCommit && !History.HiddenColumn(4);
    }
    bool sidebar = SidebarVisible && col.Sidebar && Repo() != nullptr;
    if (sidebar != SidebarShownNow)
    {
        SidebarShownNow = sidebar;
        UpdateViewSwitch();
    }
    if (Sidebar.List.HWindow != NULL)
    {
        ShowWindow(Sidebar.List.HWindow, sidebar ? SW_SHOWNA : SW_HIDE);
        if (!sidebar)
            ShowWindow(Sidebar.Filter, SW_HIDE); // else placed over its row after the layout
    }
    Splits.clear();
    HDWP dwp = BeginDeferWindowPos(32);
    auto place = [&](HWND h, int x, int y, int w, int hh)
    {
        if (h != NULL)
            dwp = DeferWindowPos(dwp, h, NULL, x, y, (std::max)(0, w), (std::max)(0, hh), SWP_NOZORDER | SWP_NOACTIVATE);
    };
    int y = 0;
    int th = TabStrip.IdealHeight();
    place(TabStrip.HWindow, 0, y, c.right, th);
    y += th;
    int tbh = Toolbar.IdealHeight();
    place(Toolbar.HWindow, 0, y, c.right, tbh);
    y += tbh;
    int veilTop = y; // 461: the veil covers the banner, the sidebar and the views (FR-019, FR-022)
    bool banner = IsWindowVisible(Banner.HWindow) != 0;
    if (banner)
    {
        int bh = GcRowDip(32, dpi);
        place(Banner.HWindow, 0, y, c.right, bh);
        y += bh;
    }
    int sbh = GcRowDip(22, dpi);
    int bottom = c.bottom - sbh;
    place(StatusBar.HWindow, 0, bottom, c.right, sbh);
    int stripTop = bottom;
    if (IsWindowVisible(ProgressBar.HWindow))
    {
        int ph = GcRowDip(32, dpi);
        stripTop = bottom - ph;
        place(ProgressBar.HWindow, 0, stripTop, c.right, ph);
        // 503 (FR-011): over the views of the locked active tab - they keep their size
        if (!StripOverlay)
            bottom = stripTop;
    }
    int split = GcDip(5, dpi);
    int x = 0;
    if (sidebar)
    {
        int sw = GcDip(SidebarW, dpi);
        sw = (std::max)(GcDip(160, dpi), (std::min)(sw, (int)(c.right * 40 / 100)));
        place(Sidebar.List.HWindow, 0, y, sw, bottom - y);
        Splits.push_back({1, true, {sw, y, sw + split, bottom}});
        x = sw + split;
    }
    MainRect = {x, y, c.right, bottom};
    VeilRect = {0, veilTop, c.right, stripTop}; // (503: never under the strip lying over the views)
    int mw = c.right - x;
    CGcTabRepo* repo = Repo();
    place(Welcome.HWindow, x, y, mw, bottom - y);
    if (repo != nullptr && repo->View == 1)
    {
        int fbh = GcRowDip(32, dpi);
        place(History.FilterBar.HWindow, x, y, mw, fbh);
        History.FilterBar.Relayout(mw, fbh); // the move is deferred: lay the items out for the new size now
        // the edits of the filter bar sit on the band's placeholders
        RECT jr = History.FilterBar.ItemRect(CM_FIND);
        RECT ar = History.FilterBar.ItemRect(CM_B_FIRST + 900);
        RECT mr = History.FilterBar.ItemRect(CM_B_FIRST + 901);
        // the edits sit inside the frames the band paints for these items (26 DIP high)
        int eh = GcFonts(dpi).NormalH + GcDip(2, dpi);
        int ey = y + (fbh - eh) / 2;
        int ins = GcDip(7, dpi);
        place(History.JumpEdit, x + jr.left + ins, ey, jr.right - jr.left - 2 * ins, eh);
        place(History.AuthorEdit, x + ar.left + ins, ey, ar.right - ar.left - 2 * ins, eh);
        place(History.MessageEdit, x + mr.left + ins, ey, mr.right - mr.left - 2 * ins, eh);
        int hy = y + fbh;
        int avail = bottom - hy;
        int lowerH = avail * LowerRatio / 1000;
        lowerH = (std::max)(GcDip(120, dpi), (std::min)(lowerH, avail - GcDip(120, dpi)));
        if (avail < GcDip(240, dpi))
            lowerH = avail / 2;
        else if (col.LowerStacked)
        {
            // stacked: the files list and the details share the lower part - the details keep room
            // for their header and a few lines of the message (visual review V2-03)
            lowerH = (std::max)(lowerH, (std::min)(GcDip(300, dpi), avail - GcDip(120, dpi)));
        }
        int upperH = avail - lowerH - split;
        place(History.List.HWindow, x, hy, mw, upperH);
        Splits.push_back({2, false, {x, hy + upperH, c.right, hy + upperH + split}});
        int ly = hy + upperH + split;
        int hh = GcRowDip(30, dpi);
        if (!col.LowerStacked)
        {
            Changed.LaidOutCount = -1;
            int filesW = mw * FilesRatio / 1000;
            filesW = (std::max)(GcDip(200, dpi), (std::min)(filesW, mw - GcDip(280, dpi)));
            place(Changed.Header.HWindow, x, ly, filesW, hh);
            place(Changed.List.HWindow, x, ly + hh, filesW, bottom - ly - hh);
            Splits.push_back({3, true, {x + filesW, ly, x + filesW + split, bottom}});
            place(Details.HWindow, x + filesW + split, ly, mw - filesW - split, bottom - ly);
        }
        else
        {
            // the files list as tall as its rows (3 at least, half at most), the details the rest
            int n = Changed.List.Owner != nullptr ? Changed.List.Owner->ListCount(&Changed.List) : 0;
            Changed.LaidOutCount = n;
            int lh = hh + (std::max)(3, n) * Changed.List.RowHeight() + GcDip(4, dpi);
            lh = (std::min)(lh, (bottom - ly) / 3);
            place(Changed.Header.HWindow, x, ly, mw, hh);
            place(Changed.List.HWindow, x, ly + hh, mw, lh - hh);
            place(Details.HWindow, x, ly + lh + split, mw, bottom - ly - lh - split);
            Splits.push_back({6, false, {x, ly + lh, c.right, ly + lh + split}});
        }
    }
    else if (repo != nullptr)
    {
        int fbh = GcRowDip(32, dpi);
        place(StatusFilterBar.HWindow, x, y, mw, fbh);
        int sy = y + fbh;
        int cbh = GcRowDip(36, dpi);
        int ch = GcDip(CommitH, dpi);
        int avail = bottom - sy;
        ch = (std::max)(GcRowDip(80, dpi, 3), (std::min)(ch, avail - GcDip(160, dpi)));
        int listsH = avail - ch - split;
        int hh = GcRowDip(30, dpi);
        int stagedH = listsH * StatusSplit / 1000;
        stagedH = (std::max)(hh + GcDip(40, dpi), (std::min)(stagedH, listsH - hh - GcDip(40, dpi) - split));
        place(StagedList.Header.HWindow, x, sy, mw, hh);
        place(StagedList.List.HWindow, x, sy + hh, mw, stagedH - hh);
        Splits.push_back({4, false, {x, sy + stagedH, c.right, sy + stagedH + split}});
        int uy = sy + stagedH + split;
        int unstagedH = listsH - stagedH - split;
        place(UnstagedList.Header.HWindow, x, uy, mw, hh);
        place(UnstagedList.List.HWindow, x, uy + hh, mw, unstagedH - hh);
        int cy = uy + unstagedH;
        Splits.push_back({5, false, {x, cy, c.right, cy + split}});
        cy += split;
        int rh = GcRowDip(16, dpi);
        int pad = GcDip(8, dpi);
        int avatar = GcDip(32, dpi);
        int ex = x + pad + avatar + pad;
        place(RulerBand.HWindow, ex, cy, c.right - ex - pad, rh);
        place(CommitEdit, ex, cy + rh, c.right - ex - pad, ch - rh - cbh);
        place(CommitBar.HWindow, x, cy + ch - cbh, mw, cbh);
        CommitAvatarRect = {x + pad, cy + rh, x + pad + avatar, cy + rh + avatar};
        CommitBoxRect = {x, cy, c.right, cy + ch - cbh};
    }
    EndDeferWindowPos(dwp);
    // 503: the strip lying over the views is above them (they clip it: WS_CLIPSIBLINGS)
    if (StripOverlay && IsWindowVisible(ProgressBar.HWindow))
        SetWindowPos(ProgressBar.HWindow, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (sidebar)
        Sidebar.PlaceFilter();
    if (CommitEdit != NULL && IsWindowVisible(CommitEdit))
        UpdateRuler(); // the ruler's ticks follow the message's columns
    if (Veil.IsShown())
        Veil.Place(VeilRect, true); // 461: its new size, at the top of the views again
    InvalidateRect(HWindow, NULL, FALSE);
}

int CGcFrame::SplitAt(POINT p) const
{
    for (size_t i = 0; i < Splits.size(); i++)
        if (PtInRect(&Splits[i].Bar, p))
            return (int)i;
    return -1;
}

void CGcFrame::PaintSplitters(HDC dc)
{
    const CGcPalette& p = GcPal();
    RECT c;
    GetClientRect(HWindow, &c);
    GcFill(dc, c, p.BgChrome);
    for (const CGcSplit& s : Splits)
    {
        GcFill(dc, s.Bar, s.Id == 1 ? p.BgSidebar : p.BgChrome);
        if (s.Vertical)
            GcVLine(dc, (s.Bar.left + s.Bar.right) / 2, s.Bar.top, s.Bar.bottom, p.Line);
        else
            GcHLine(dc, s.Bar.left, s.Bar.right, (s.Bar.top + s.Bar.bottom) / 2, p.Line);
    }
    CGcTabRepo* repo = Repo();
    if (repo != nullptr && repo->View == 0 && CommitBoxRect.right > CommitBoxRect.left)
    {
        GcFill(dc, CommitBoxRect, p.BgContent);
        std::wstring name = GcW(repo->UserName);
        if (!name.empty())
            GcDrawAvatar(dc, CommitAvatarRect.left, CommitAvatarRect.top, CommitAvatarRect.right - CommitAvatarRect.left, name,
                         repo->UserEmail);
        else
            GcRoundRect(dc, CommitAvatarRect, (CommitAvatarRect.right - CommitAvatarRect.left) / 2, p.Line, p.Line, false);
    }
}

// ---------------------------------------------------------------------------
// title, status bar, banner, progress

void CGcFrame::UpdateTitle()
{
    CGcTabRepo* repo = Repo();
    std::wstring t = repo != nullptr ? repo->Title() + L" \x2014 " + GcStr(IDS_PLUGINNAME)
                     : PageActive()  ? GcStr(IDS_L_TAB_NEW) + L" \x2014 " + GcStr(IDS_PLUGINNAME) // 452
                                     : GcStr(IDS_PLUGINNAME);
    SplSetWindowTitleW(HWindow, t.c_str());
}

void CGcFrame::UpdateStatusBar()
{
    CGcTabRepo* repo = Repo();
    std::vector<CGcBandItem> items;
    const CGcPalette& p = GcPal();
    if (repo != nullptr)
    {
        CGcBandItem br;
        br.Kind = gbiLabel;
        br.IconId = IDR_GCI_BRANCH;
        br.Bold = true;
        if (!repo->HeadBranch.empty())
        {
            std::wstring t = GcW(repo->HeadBranch);
            if (repo->HeadOid.empty())
                t = GcFormatStr(IDS_ST_UNBORN, t.c_str());
            br.Text = t;
        }
        else
            br.Text = GcFormatStr(IDS_ST_DETACHED, GcW(repo->HeadOid.substr(0, 7)).c_str());
        items.push_back(br);
        if (!repo->Upstream.empty() && (repo->Ahead > 0 || repo->Behind > 0))
        {
            CGcBandItem ab;
            ab.Kind = gbiCounter;
            // only the non-zero side, as the sidebar shows it (V2-18)
            if (repo->Ahead > 0)
                ab.Text = L"\x2191" + std::to_wstring(repo->Ahead);
            if (repo->Behind > 0)
                ab.Text += (ab.Text.empty() ? L"" : L" ") + std::wstring(L"\x2193") + std::to_wstring(repo->Behind);
            items.push_back(ab);
        }
        CGcBandItem sep;
        sep.Kind = gbiSeparator;
        items.push_back(sep);
        CGcBandItem n;
        n.Kind = gbiCounter;
        int cnt = (int)repo->Commits.size();
        n.Text = repo->HistoryLoading  ? GcStr(IDS_H_LOADING)
                 : repo->HistoryCapped ? GcFormatStr(IDS_ST_COMMITSMORE, cnt)
                                       : GcFormatStr(IDS_ST_COMMITS, cnt);
        items.push_back(n);
        if (repo->HistoryCapped && !repo->HistoryLoading)
        {
            CGcBandItem more;
            more.Kind = gbiLink;
            more.Id = CM_B_LOADMORE;
            more.Text = GcStr(IDS_L_LOADMORE);
            items.push_back(more);
        }
    }
    CGcBandItem sp;
    sp.Kind = gbiSpacer;
    items.push_back(sp);
    CGcGitInfo g = GcDetectGitCached();
    if (g.State == ggsOk)
    {
        CGcBandItem gi;
        gi.Kind = gbiCounter;
        gi.Text = GcFormatStr(IDS_ST_GIT, GcW(g.Version.Text).c_str());
        items.push_back(gi);
        CGcBandItem s2;
        s2.Kind = gbiSeparator;
        items.push_back(s2);
        CGcBandItem li;
        li.Kind = gbiCounter;
        li.Text = g.Lfs.Valid ? GcFormatStr(IDS_ST_LFS, GcW(g.Lfs.Text).c_str()) : GcStr(IDS_ST_NOLFS);
        items.push_back(li);
        CGcBandItem s3;
        s3.Kind = gbiSeparator;
        items.push_back(s3);
    }
    if (DoneNoteShown && repo != nullptr && repo->Run && repo->BusyOp == 0)
    {
        // 461 FR-025: the operation the auto-close ended, for 4 s ("Pull finished.")
        CGcBandItem ok;
        ok.Kind = gbiIcon;
        ok.IconId = IDR_GCI_SUCCESS;
        ok.Color = p.HC() ? p.Text : p.BannerIcon[gbkSuccess];
        items.push_back(ok);
        CGcBandItem done;
        done.Kind = gbiCounter;
        done.Text = GcFormatStr(IDS_PW_DONE, repo->Run->Name.c_str());
        done.MinWidthDip = 60;
        items.push_back(done);
    }
    else
    {
        CGcBandItem op;
        op.Kind = gbiCounter;
        op.Text = repo != nullptr && repo->BusyOp != 0 ? GcFormatStr(IDS_ST_RUNNING, GcStr(repo->BusyOp).c_str()) : GcStr(IDS_ST_IDLE);
        op.MinWidthDip = 60;
        items.push_back(op);
    }
    StatusBar.BottomLine = false;
    StatusBar.TopLine = true;
    StatusBar.SetItems(items);
    (void)p;
    // the state for the GUI probes of the feature (specs/449-git-client-plugin/probe), which cannot
    // read the painted widgets: tab count, history rows (-1 while loading), File Status counts, the
    // running operation. Window properties only: nothing leaves the process.
    SetPropW(HWindow, L"TcGit.Tabs", (HANDLE)(INT_PTR)Tabs.size());
    INT_PTR rows = repo == nullptr || repo->HistoryLoading ? -1 : (INT_PTR)repo->Commits.size();
    SetPropW(HWindow, L"TcGit.HistoryRows", (HANDLE)rows);
    SetPropW(HWindow, L"TcGit.Staged", (HANDLE)(INT_PTR)StagedList.Files.size());
    SetPropW(HWindow, L"TcGit.Unstaged", (HANDLE)(INT_PTR)UnstagedList.Files.size());
    SetPropW(HWindow, L"TcGit.Busy", (HANDLE)(INT_PTR)(repo != nullptr ? repo->BusyOp : 0));
    NoteOps();
    SetPropW(HWindow, L"TcGit.Ahead", (HANDLE)(INT_PTR)(repo != nullptr ? repo->Ahead : 0));
    SetPropW(HWindow, L"TcGit.Behind", (HANDLE)(INT_PTR)(repo != nullptr ? repo->Behind : 0));
}

void CGcFrame::UpdateBanner()
{
    CGcTabRepo* repo = Repo();
    std::vector<CGcBandItem> items;
    int kind = -1;
    std::wstring text;
    std::vector<std::pair<int, int>> buttons; // command, text id
    std::wstring key;
    if (repo != nullptr)
    {
        const CGcRepoState& s = repo->State;
        CGcGitInfo g = GcDetectGitCached();
        if (ReadsStalled)
        {
            kind = gbkWarning;
            text = GcStr(IDS_B_NOANSWER);
            buttons = {{CM_B_STOPREADS, IDS_BTN_CANCEL}};
        }
        else if (s.Rebase)
        {
            kind = gbkWarning;
            text = GcFormatStr(IDS_B_REBASE, s.RebaseStep, s.RebaseTotal);
            buttons = {{CM_CONTINUE, IDS_B_CONTINUE}, {CM_SKIP, IDS_B_SKIP}, {CM_ABORT, IDS_B_ABORT}};
        }
        else if (s.Merge || s.CherryPick || s.Revert)
        {
            kind = gbkWarning;
            text = GcStr(s.Merge ? IDS_B_MERGE : s.CherryPick ? IDS_B_CHERRYPICK
                                                              : IDS_B_REVERT);
            buttons = {{CM_CONTINUE, IDS_B_CONTINUE}, {CM_ABORT, IDS_B_ABORT}};
        }
        else if (!repo->BgSignIn.empty())
        {
            key = L"bgsignin";
            kind = gbkWarning;
            text = repo->BgSignIn;
            if (repo->BgSignInButton)
                buttons = {{CM_SIGNIN, IDS_B_SIGNIN}};
        }
        // 503 (FR-012): with AutoRefresh on a stale view is refreshed when the window comes back
        // (RefreshStaleOnActivate) - no "Press F5" flashes before it; with it off the banner stays
        else if (repo->Stale && (!GcConfigGet().Options.AutoRefresh || repo->StaleAsk))
        {
            kind = gbkInfo;
            text = GcStr(IDS_B_STALE);
            buttons = {{CM_REFRESH, IDS_TB_REFRESH}};
        }
        else if (repo->Loaded && repo->HeadBranch.empty() && !repo->HeadOid.empty())
        {
            key = L"detached";
            kind = gbkWarning;
            text = GcFormatStr(IDS_B_DETACHED, GcW(repo->HeadOid.substr(0, 7)).c_str());
            buttons = {{CM_B_CREATEBRANCH, IDS_B_CREATEBRANCH}};
        }
        else if (repo->UsesLfs && !g.Lfs.Valid && g.State == ggsOk)
        {
            key = L"lfs";
            kind = gbkError;
            text = GcStr(IDS_B_LFSMISSING);
        }
        else if (g.BelowSecurityFloor())
        {
            key = L"floor";
            kind = gbkWarning;
            text = GcFormatStr(IDS_B_BELOWFLOOR, GcW(g.Version.Text).c_str());
        }
        else if (repo->Untrusted)
        {
            key = L"untrusted";
            kind = gbkInfo;
            text = GcStr(IDS_B_UNTRUSTED);
            if (!repo->Findings.empty())
                buttons = {{CM_B_TRUST, IDS_B_TRUST}};
        }
        else if (!repo->Paths.SuperProject.empty())
        {
            key = L"submodule";
            kind = gbkInfo;
            text = GcFormatStr(IDS_B_SUBMODULE, repo->Paths.SuperProject.c_str());
            buttons = {{CM_OPENCONTAINING, IDS_B_OPENCONTAINING}};
        }
        else if (repo->Paths.Shallow)
        {
            key = L"shallow";
            kind = gbkInfo;
            text = GcStr(IDS_B_SHALLOW);
        }
        else if (repo->IsBare())
        {
            key = L"bare";
            kind = gbkInfo;
            text = GcStr(IDS_B_BARE);
        }
        else if (!s.CommitGraph && repo->HistoryCapped)
        {
            key = L"commitgraph";
            kind = gbkInfo;
            text = GcStr(IDS_B_COMMITGRAPH);
            buttons = {{CM_B_OPTIMIZE, IDS_B_OPTIMIZE}};
        }
        if (!key.empty())
            for (const std::wstring& k : repo->Banners)
                if (k == key)
                    kind = -1;
    }
    bool visible = kind >= 0;
    // 503 probe seam (contracts/smooth-feedback.md): the active tab's stale state
    SetPropW(HWindow, L"TcGit.Stale", (HANDLE)(INT_PTR)(repo != nullptr && repo->Stale ? 1 : 0));
    if (visible)
    {
        const CGcPalette& p = GcPal();
        CGcBandItem icon;
        icon.Kind = gbiIcon;
        icon.IconId = kind == gbkError ? IDR_GCI_ERROR : kind == gbkWarning ? IDR_GCI_WARNING
                                                                            : IDR_GCI_INFO;
        icon.Color = p.BannerIcon[kind];
        items.push_back(icon);
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Text = text;
        t.Tooltip = text;
        items.push_back(t);
        CGcBandItem sp;
        sp.Kind = gbiSpacer;
        items.push_back(sp);
        for (auto& b : buttons)
        {
            CGcBandItem bi;
            bi.Kind = gbiButton;
            bi.Id = b.first;
            bi.Text = GcStr(b.second);
            items.push_back(bi);
        }
        if (!key.empty())
        {
            CGcBandItem d;
            d.Kind = gbiButton;
            d.Id = CM_B_DISMISS;
            d.IconId = IDR_GCI_CLOSE;
            d.Tooltip = GcStr(IDS_B_DISMISS);
            items.push_back(d);
        }
        Banner.Bg = p.BannerBg[kind];
        Banner.Fg = p.BannerText;
        BannerKey = key;
        Banner.SetItems(items);
    }
    bool was = IsWindowVisible(Banner.HWindow) != 0;
    ShowWindow(Banner.HWindow, visible ? SW_SHOWNA : SW_HIDE);
    if (was != visible)
        Layout();
}

void CGcFrame::Progress(int opId, const std::wstring& text, int percent)
{
    FreeProgress = true;
    FreeProgressOp = opId;
    FreeProgressText = text;
    FreeProgressPercent = percent;
    ErrorShown = false;
    ProgressPercent = percent;
    UpdateProgressStrip();
}

void CGcFrame::EndProgress()
{
    FreeProgress = false;
    UpdateProgressStrip();
}

// the commit box's placeholder: during a merge / cherry-pick / revert it shows the message the
// band's Continue commits with (V2-13)
void CGcFrame::UpdateCommitHint()
{
    CGcTabRepo* repo = Repo();
    std::wstring hint = GcStr(IDS_S_COMMITHINT);
    if (repo != nullptr && !repo->State.Rebase && !repo->State.OpMessage.empty())
        hint = GcFormatStr(IDS_S_COMMITHINTOP, GcW(repo->State.OpMessage).c_str());
    GcSetFieldPlaceholder(CommitEdit, hint);
}

void CGcFrame::ShowError(int opId, const std::wstring& message)
{
    // the line that says why, in words where Git's own words are a code (V2-02)
    CSalGitFailure why = SalGitFailureHeadline(GcU8(message));
    std::wstring first;
    switch (why.Kind)
    {
    case sgfPushStale:
        first = GcStr(IDS_E_PUSHSTALE);
        break;
    case sgfPushBehind:
        first = GcStr(IDS_E_PUSHBEHIND);
        break;
    case sgfRemoteRefused:
        first = GcFormatStr(IDS_E_PUSHREFUSED, GcW(why.Text).c_str());
        break;
    case sgfTagExists: // 507 (review NOTE 4): never the bare tag name
        first = GcFormatStr(IDS_E_PUSHTAGEXISTS, GcW(why.Text).c_str());
        break;
    default:
        first = GcW(why.Text);
    }
    ErrorText = message;
    ErrorLine = first.empty() ? GcFormatStr(IDS_P_FAILED, GcStr(opId).c_str()) : GcFormatStr(IDS_P_FAILED, GcStr(opId).c_str()) + L" " + first;
    ErrorShown = true;
    FreeProgress = false;
    StripSig.clear();
    UpdateProgressStrip();
    MessageBeep(MB_ICONEXCLAMATION);
}

void CGcFrame::ShowInfo(const std::wstring& message)
{
    Box(message, MB_OK | MB_ICONINFORMATION);
}

int CGcFrame::Box(const std::wstring& text, UINT type)
{
    GcNoteQuestion(); // 461: a box of an operation's follow-up keeps its result (FR-007)
    CGcModalScope modal;
    return SalamanderGeneral->SalMessageBox(HWindow, GcU8(text).c_str(), GcU8(GcStr(IDS_PLUGINNAME)).c_str(), type);
}

bool CGcFrame::BeginOp(CGcTabRepo* repo, int opId, const std::vector<CGcRunStep>& steps, const std::wstring& name)
{
    if (repo == nullptr)
        return false;
    if (repo->BusyOp != 0)
    {
        // S13: the running operation's window instead of a message box
        if (repo->Run && repo == Repo())
            GcProgressShowRun(this, repo->Run, true);
        else
            ShowInfo(GcStr(IDS_E_BUSY));
        return false;
    }
    // 461 FR-007: an operation a follow-up question of the tab's run started is a part of that run
    // (merge after the pull's question, the force push): its result stays shown too
    bool asked = GcFollowUpTab == repo->Id || (repo->Run && repo->Run->Held && repo->Run->Asked);
    repo->BusyOp = opId; // (first: the tab stays locked while the previous result goes)
    // the previous result of the tab is closed by the new operation (S13)
    if (repo->Run && !repo->Run->Acknowledged)
        AckRun(repo->Run);
    NoteOps();
    repo->Run = NewRun(repo, opId, steps, name);
    repo->Run->Asked = asked;
    repo->OpCancel = repo->Run->Cancel;
    if (repo->BgFetching)
    {
        // 461 FR-024: the background fetch stops and the operation waits for its end (two Git
        // processes in one repository collide on its locks) - StartOp; no "busy" message any more
        repo->BgCancel->Cancel();
        repo->BgCancel = std::make_shared<CGcCancel>(); // (for the next background fetches)
        repo->Run->WaitingBg = true;
    }
    GcWatchSuppress(repo->Id, true);
    if (repo == Repo())
    {
        UpdateToolbar();
        UpdateStatusBar();
        UpdateTabs();
    }
    TickRuns();
    return true;
}

void CGcFrame::BackgroundFetchTick()
{
    CGcOptions o = GcConfigGet().Options;
    if (!o.BackgroundFetch)
        return;
    DWORD now = GetTickCount();
    for (auto& t : Tabs)
    {
        // never for a repository not trusted yet (its configuration could run programs), never
        // while an operation runs; quiet: no credential prompt (GCM_INTERACTIVE=never)
        if (t->Untrusted || !t->Loaded || t->BusyOp != 0 || t->BgFetching || t->Remotes.empty())
            continue;
        // 458 (R3-4, decisions Q4): paused after the server refused a background run - until a password
        // of that server changed (FinishRun lifts it for a foreground network run that worked)
        if (t->BgPaused)
        {
            if (!GcBgLiftedSince(t->BgPausedSeq, t->BgPausedUrl))
                continue;
            t->BgPaused = false;
        }
        if (t->BgFetchTick != 0 && now - t->BgFetchTick < (DWORD)o.BackgroundFetchMinutes * 60000)
            continue;
        t->BgFetchTick = now;
        t->BgFetching = true;
        std::vector<std::wstring> a = {L"fetch", L"--all", L"--quiet", L"--no-write-fetch-head"};
        if (o.FetchPrune)
            a.push_back(L"--prune");
        CGcRepoCtx ctx = t->Ctx(); // (keeps the tab's log and cancel flag alive for the worker)
        CGcRun run = ctx.Make(a, gccNetwork);
        run.Background = true;
        run.Env.push_back({L"GIT_TERMINAL_PROMPT", L"0"});
        std::shared_ptr<CGcCancel> bg = t->BgCancel; // 455 P6: not the tab's (closing the window cancels that)
        run.Cancel = bg.get();
        int id = t->Id;
        NoteOps();
        // 457: a sign-in failure is kept for the band (worked out on the worker: it reads the
        // configuration); any other failure stays quiet as before
        auto signIn = std::make_shared<std::wstring>();
        auto signInButton = std::make_shared<bool>(false);
        auto refusedUrl = std::make_shared<std::string>(); // 458 (R3-4)
        auto refused = std::make_shared<bool>(false);
        unsigned liftSeq = GcBgLiftSeq(); // (a password changed while the run goes on lifts the pause)
        DWORD ae = GcAsync(
            HWindow, [ctx, run, bg, signIn, signInButton, refused, refusedUrl]()
            {
                CGcResult res = GcRun(run);
                if (!res.Ok() && !res.Cancelled)
                {
                    CGcSignInFailure f = GcSignInFailure(&ctx, res);
                    if (f.Is) // (the band's whole text; a text that names the fetch needs no prefix)
                    {
                        *signIn = f.NamesBackground ? f.Text : GcFormatStr(IDS_B_BGSIGNIN, f.Text.c_str());
                        *signInButton = f.Button;
                    }
                    // 458 (R3-4): the server refused what the run sent (a 401 / 403 - Git sends no erase
                    // for a 403, so nothing marks the stored password): the next ones would send it again
                    if (res.Started && res.Remote)
                    {
                        CSalGitAuthFailure a = SalGitAuthFailure(SalGitDropInternalLines(res.Err));
                        if (a.Kind == gafRefused)
                        {
                            *refused = true;
                            *refusedUrl = a.Url;
                        }
                    }
                }
                // 458 (G3 leftover, R2-5): a background run's refused mark the store could not keep (Git
                // sends "erase" for a refused stored password) - said in the band as in a run's outcome
                std::wstring nr = GcSignInNotRemembered(res.SignIn);
                if (!nr.empty())
                    *signIn = signIn->empty() ? GcFormatStr(IDS_B_BGSIGNIN, nr.c_str()) : *signIn + L" " + nr; },
            [this, id, bg, signIn, signInButton, refused, refusedUrl, liftSeq]()
            {
                CGcTabRepo* r = TabById(id);
                if (r == nullptr)
                    return;
                if (bg->IsCancelled())
                {
                    // 461 FR-024: stopped for an operation (or the tab closes) - it says nothing; the
                    // operation that waits for it starts now and refreshes the tab at its end
                    r->BgFetching = false;
                    NoteOps();
                    if (r->DeferredStart)
                    {
                        std::function<bool()> start = std::move(r->DeferredStart);
                        r->DeferredStart = nullptr;
                        if (r->Run)
                            r->Run->WaitingBg = false;
                        start();
                    }
                    return;
                }
                if (*refused)
                {
                    r->BgPaused = true;
                    r->BgPausedUrl = *refusedUrl;
                    r->BgPausedSeq = liftSeq;
                }
                r->BgSignInButton = *signInButton;
                if (*signIn != r->BgSignIn)
                {
                    // (a new reason shows again after a Dismiss of the old one)
                    r->Banners.erase(std::remove(r->Banners.begin(), r->Banners.end(), std::wstring(L"bgsignin")), r->Banners.end());
                    r->BgSignIn = *signIn;
                    if (r == Repo())
                        UpdateBanner();
                }
                r->BgFetching = false;
                NoteOps();
                if (r->DeferredStart)
                {
                    // (an operation began while it ended - not cancelled in time): it starts now
                    std::function<bool()> start = std::move(r->DeferredStart);
                    r->DeferredStart = nullptr;
                    if (r->Run)
                        r->Run->WaitingBg = false;
                    start();
                    return;
                }
                if (r == Repo())
                    RefreshLater(r, 100);
                else
                    r->Stale = true;
            });
        if (ae != 0) // (458 review round 1, V1-4: no worker - the tab is not left fetching; quiet, as a background fetch is)
        {
            t->BgFetching = false;
            NoteOps();
        }
    }
}

void CGcFrame::NoteOps()
{
    int ops = CloneCancel ? 1 : 0;
    bool fetching = false;
    for (auto& t : Tabs)
    {
        if (t->BusyOp != 0)
            ops++;
        fetching = fetching || t->BgFetching;
    }
    GcFrameOpsRunning = ops;
    // 455 P4: an installer's unattended close may close the window while nothing that changes
    // or transfers runs (a draft commit message is kept with the tab); the state is declared
    // only when it changes
    int closes = ops == 0 && !fetching ? 1 : 0;
    if (closes != DeclaredUnattended)
    {
        DeclaredUnattended = closes;
        SalamanderGeneral->SetWindowClosesUnattended(HWindow, closes != 0);
    }
}

void CGcFrame::EndOp(CGcTabRepo* repo)
{
    if (repo == nullptr)
        return;
    repo->BusyOp = 0;
    NoteOps();
    repo->OpCancel.reset();
    GcWatchSuppress(repo->Id, false);
    if (repo == Repo())
    {
        UpdateToolbar();
        UpdateStatusBar();
        UpdateTabs();
    }
    if (ClosePending && !AnyBusy())
        PostMessageW(HWindow, WM_CLOSE, 0, 0);
}

bool CGcFrame::AnyBusy() const
{
    // 458 (R7-4): a running clone too - closing the window ended it and its cleanup (removing the
    // folder it created) was posted to the destroyed window; the close now asks and waits (ClosePending,
    // re-checked when the clone's run is finished)
    if (CloneCancel)
        return true;
    for (auto& t : Tabs)
        if (t->BusyOp != 0)
            return true;
    return false;
}

std::wstring CGcFrame::AbsPath(const std::string& relU8) const
{
    return AbsPathIn(const_cast<CGcFrame*>(this)->Repo(), relU8);
}

std::wstring CGcFrame::AbsPathIn(const CGcTabRepo* repo, const std::string& relU8) const
{
    if (repo == nullptr)
        return std::wstring();
    // review round 4 (D-F6): a name Git listed is a path inside the work tree - a hostile commit can
    // list "../x"; Edit at that commit would open a file outside the repository
    if (!SalGitIsContainedRelPath(relU8))
        return std::wstring();
    std::wstring rel = GcW(SalGitToWindowsPath(relU8));
    std::wstring top = repo->Paths.TopLevel;
    if (!top.empty() && top.back() != L'\\')
        top += L'\\';
    return top + rel;
}

void CGcFrame::NavigateTo(const std::string& oid, bool record)
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    int row = repo->Graph->RowOf(oid);
    if (row < 0)
    {
        // not loaded yet: load more when the history was capped
        if (repo->HistoryCapped)
        {
            repo->FocusOid = oid;
            LoadMoreHistory();
        }
        return;
    }
    if (record && !repo->FocusOid.empty() && repo->FocusOid != oid)
    {
        repo->NavBack.push_back(repo->FocusOid);
        repo->NavForward.clear();
    }
    SetView(1);
    History.List.SetFocusRow(History.ListRowOf(row));
}

void CGcFrame::FocusNextPane(bool back)
{
    std::vector<HWND> panes;
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    if (RepoLocked(repo))
        panes.push_back(TabStrip.HWindow); // 461 (FR-018): the locked views take no focus - the tab strip does
    else
    {
        if (IsWindowVisible(Sidebar.List.HWindow))
            panes.push_back(Sidebar.List.HWindow);
        if (repo->View == 1)
        {
            panes.push_back(History.List.HWindow);
            panes.push_back(Changed.List.HWindow);
            panes.push_back(Details.Message);
        }
        else
        {
            panes.push_back(StagedList.List.HWindow);
            panes.push_back(UnstagedList.List.HWindow);
            panes.push_back(CommitEdit);
        }
    }
    // 451 (FR-026): a visible progress window is the last pane - the tab's, then the clone's
    for (CGcOpRun* r : {repo->Run.get(), CloneRun.get()})
        if (r != nullptr && r->Wnd != nullptr && r->Wnd->IsVisible())
            panes.push_back(r->Wnd->Hwnd);
    HWND f = GetFocus();
    int cur = -1;
    for (size_t i = 0; i < panes.size(); i++)
        if (panes[i] == f || IsChild(panes[i], f))
            cur = (int)i;
    int n = (int)panes.size();
    int next = cur < 0 ? 0 : (cur + (back ? n - 1 : 1)) % n;
    if (GetPropW(panes[next], L"TcGit.Progress") != NULL)
    {
        // into the window: its output when shown, else its default button (S21)
        HWND w = panes[next];
        HWND out = GetDlgItem(w, GC_PW_OUTPUT);
        HWND target = out != NULL && IsWindowVisible(out) ? out : NULL;
        if (target == NULL)
        {
            LRESULT def = SendMessageW(w, DM_GETDEFID, 0, 0);
            target = HIWORD(def) == DC_HASDEFID ? GetDlgItem(w, LOWORD(def)) : NULL;
        }
        SetActiveWindow(w);
        if (target != NULL)
            SendMessageW(w, WM_NEXTDLGCTL, (WPARAM)target, TRUE);
        return;
    }
    if (GetActiveWindow() != HWindow)
        SetActiveWindow(HWindow);
    SetFocus(panes[next]);
}

// ---------------------------------------------------------------------------
// window procedure

LRESULT CGcFrame::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        CreateChildren();
        BuildMenu();
        SetTimer(HWindow, 3, 1000, NULL);  // the read watchdog's band
        SetTimer(HWindow, 4, 60000, NULL); // the background fetch (Q045, off by default)
        return 0;
    case WM_GC_ASYNC:
    {
        auto* fn = GcTakeAsync(lParam);
        if (fn != nullptr)
        {
            (*fn)();
            delete fn;
        }
        return 0;
    }
    case WM_GC_OPENPATH:
    {
        std::wstring* p = (std::wstring*)lParam;
        if (p != nullptr)
        {
            if (GcModalDepth > 0)
            {
                // a new tab would become the active one under an open question: the operation
                // the person confirms must run in the tab it was asked for (final review F2)
                HeldPaths.push_back({wParam == 0, *p});
                SetTimer(HWindow, 10, 200, NULL);
            }
            else
                OpenPath(*p, wParam == 0);
            delete p;
        }
        return 0;
    }
    case WM_GC_SIGNIN: // 457: Git asks for a password (contracts/ui.md)
        GcSignInPosted(this, (CGcSignInRequest*)lParam);
        return 0;
    case WM_GC_THEMECHANGED:
        OnThemeChanged();
        return 0;
    case WM_GC_FSCHANGE:
        OnFsChange((int)wParam);
        return 0;
    case WM_GC_HISTORYCLEARED:
        BuildMenu();
        return 0;
    case WM_GC_CLOSEALL:
        Unattended = wParam != 0;
        // a held question, path or job never runs once the close is requested: timer 10 could fire
        // before timer 9 ends the close (review round 4 of the Git Client, Inbox item of 455)
        ClosingAll = true;
        KillTimer(HWindow, 10);
        HeldCalls.clear();
        HeldPaths.clear();
        HeldNotRepo.clear();
        if (CloneCancel)
            CloneCancel->Cancel();
        for (auto& t : Tabs)
        {
            t->Cancel->Cancel();
            if (t->HistoryCancel)
                t->HistoryCancel->Cancel();
            if (t->OpCancel)
                t->OpCancel->Cancel();
        }
        if (GcModalDepth > 0)
        {
            // rule of 143: never destroyed inside a menu or a box of its own thread - a menu is
            // ended, the window's own dialogs are cancelled (a shell command and the core's
            // message boxes are left to their person), the close is tried again
            EndMenu();
            EnumThreadWindows(
                GetCurrentThreadId(), [](HWND w, LPARAM) -> BOOL
                {
                                  if (GetPropW(w, L"TcGit.Form") != NULL)
                                      PostMessageW(w, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), 0);
                                  return TRUE; },
                0);
            SetTimer(HWindow, 9, 100, NULL);
            return 0;
        }
        DestroyWindow(HWindow);
        return 0;
    case WM_TIMER:
        if (wParam == 2)
        {
            KillTimer(HWindow, 2);
            ApplyHistoryFilters();
        }
        else if (wParam == 4)
            BackgroundFetchTick();
        else if (wParam == GC_TIMER_SIGNIN)
            GcSignInTimer(this);
        else if (wParam == GC_TIMER_PROGRESS)
            TickRuns();
        else if (wParam == 10) // paths held while a box was open (WM_GC_OPENPATH)
        {
            if (ClosingAll)
                KillTimer(HWindow, 10);
            else if (GcModalDepth == 0)
            {
                KillTimer(HWindow, 10);
                std::vector<std::pair<bool, std::wstring>> held;
                held.swap(HeldPaths);
                std::vector<std::pair<unsigned, std::wstring>> notRepo;
                notRepo.swap(HeldNotRepo);
                std::vector<std::function<void()>> calls;
                calls.swap(HeldCalls);
                for (auto& n : notRepo) // 452: "not a repository" results held under a box
                    if (SalGitNotRepoAction(false, n.first, Page.Exists, Page.Serial) != sgnrSilent)
                        ShowPage(&n.second);
                for (auto& h : held)
                    OpenPath(h.second, h.first);
                for (auto& c : calls) // (a call may open a box: what it holds waits for the next tick)
                    c();
            }
        }
        else if (wParam == 11) // a close waits for a menu or a box to end (WM_CLOSE)
        {
            KillTimer(HWindow, 11);
            PostMessageW(HWindow, WM_CLOSE, 0, 0);
        }
        else if (wParam == 9) // a close of the plug-in waits for a menu or a box to end (WM_GC_CLOSEALL)
        {
            KillTimer(HWindow, 9);
            PostMessageW(HWindow, WM_GC_CLOSEALL, Unattended ? 1 : 0, 0);
        }
        else if (wParam == 3)
        {
            bool stalled = GcStalledReads.load() > 0;
            if (stalled != ReadsStalled)
            {
                ReadsStalled = stalled;
                UpdateBanner();
            }
        }
        else if (wParam >= 1000)
        {
            KillTimer(HWindow, wParam);
            CGcTabRepo* t = TabById((int)wParam - 1000);
            if (t != nullptr && t->RefreshPending)
            {
                if (t->BusyOp != 0)
                    RefreshLater(t, 500);
                else if (t == Repo())
                    Refresh(t, false);
                else
                    t->Stale = true;
            }
        }
        return 0;
    case WM_COMMAND:
        if ((HWND)lParam == TabStrip.HWindow && lParam != 0)
        {
            OnTabsCommand(HIWORD(wParam), LOWORD(wParam));
            return 0;
        }
        if (HIWORD(wParam) == EN_CHANGE || HIWORD(wParam) == EN_KILLFOCUS || HIWORD(wParam) == EN_SETFOCUS)
        {
            OnEditNotify(LOWORD(wParam), HIWORD(wParam), (HWND)lParam);
            return 0;
        }
        OnCommand(LOWORD(wParam), (HWND)lParam, HIWORD(wParam));
        return 0;
    case WM_ENTERMENULOOP:
        GcModalEnter(); // the menu bar's menus: no close inside them (rule 143)
        break;
    case WM_EXITMENULOOP:
        GcModalLeave();
        break;
    case WM_INITMENUPOPUP:
        if (!HIWORD(lParam)) // not the window menu (Alt+Space): its items are the system's (review 452)
            UpdateMenu((HMENU)wParam);
        break;
    case WM_SIZE:
        Layout();
        return 0;
    case WM_GETMINMAXINFO:
    {
        MINMAXINFO* mm = (MINMAXINFO*)lParam;
        UINT dpi = Dpi();
        mm->ptMinTrackSize.x = GcDip(720, dpi);
        mm->ptMinTrackSize.y = GcDip(480, dpi);
        return 0;
    }
    case WM_DPICHANGED:
    {
        RECT* r = (RECT*)lParam;
        SetWindowPos(HWindow, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        OnDpiChanged();
        return 0;
    }
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT c;
        GetClientRect(HWindow, &c);
        {
            CGcBuffer buf(HWindow, dc, c);
            PaintSplitters(buf.DC());
        }
        EndPaint(HWindow, &ps);
        return 0;
    }
    case WM_SETCURSOR:
    {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(HWindow, &pt);
        int s = (HWND)wParam == HWindow ? SplitAt(pt) : -1;
        if (s >= 0)
        {
            SetCursor(LoadCursor(NULL, Splits[s].Vertical ? IDC_SIZEWE : IDC_SIZENS));
            return TRUE;
        }
        break;
    }
    case WM_LBUTTONDOWN:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int s = SplitAt(pt);
        if (s >= 0)
        {
            DragSplit = Splits[s].Id;
            DragStart = pt;
            DragStartValue = DragSplit == 1 ? SidebarW : DragSplit == 2 ? LowerRatio
                                                     : DragSplit == 3   ? FilesRatio
                                                     : DragSplit == 4   ? StatusSplit
                                                                        : CommitH;
            SetCapture(HWindow);
        }
        else if (PtInRect(&CommitAvatarRect, pt))
            OnCommand(CM_B_IDENTITY, NULL, 0);
        return 0;
    }
    case WM_LBUTTONDBLCLK:
    {
        // a double-click on a splitter restores its default
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int s = SplitAt(pt);
        if (s >= 0)
        {
            switch (Splits[s].Id)
            {
            case 1:
                SidebarW = 240;
                break;
            case 2:
                LowerRatio = 400;
                break;
            case 3:
                FilesRatio = 400;
                break;
            case 4:
                StatusSplit = 500;
                break;
            case 5:
                CommitH = 150;
                break;
            }
            Layout();
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (DragSplit >= 0 && GetCapture() == HWindow)
        {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            UINT dpi = Dpi();
            int dx = MulDiv(pt.x - DragStart.x, 96, (int)dpi), dy = pt.y - DragStart.y;
            int mh = MainRect.bottom - MainRect.top, mw = MainRect.right - MainRect.left;
            switch (DragSplit)
            {
            case 1:
                SidebarW = (std::max)(120, DragStartValue + dx);
                break;
            case 2:
                if (mh > 0)
                    LowerRatio = (std::max)(100, (std::min)(900, DragStartValue - dy * 1000 / mh));
                break;
            case 3:
                if (mw > 0)
                    FilesRatio = (std::max)(100, (std::min)(900, (int)(DragStartValue + (pt.x - DragStart.x) * 1000 / mw)));
                break;
            case 4:
                if (mh > 0)
                    StatusSplit = (std::max)(100, (std::min)(900, DragStartValue + dy * 1000 / mh));
                break;
            case 5:
                CommitH = (std::max)(80, DragStartValue - MulDiv(dy, 96, (int)dpi));
                break;
            }
            Layout();
            UpdateWindow(HWindow);
        }
        return 0;
    case WM_LBUTTONUP:
        if (DragSplit >= 0)
        {
            DragSplit = -1;
            ReleaseCapture();
            SaveWindowState();
        }
        return 0;
    case WM_CTLCOLOREDIT:
        return GcCtlColor((HDC)wParam, true);
    case WM_CTLCOLORSTATIC:
        return GcCtlColor((HDC)wParam, (HWND)lParam != Details.Message);
    case WM_CONTEXTMENU:
        if ((HWND)wParam == Toolbar.HWindow)
        {
            ContextMenuToolbar({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        }
        break;
    case WM_ACTIVATE:
        if (LOWORD(wParam) != WA_INACTIVE)
        {
            RefreshStaleOnActivate();
            if (LastFocus != NULL && IsWindow(LastFocus))
                SetFocus(LastFocus);
        }
        else
            LastFocus = GetFocus();
        return 0;
    case WM_SETTINGCHANGE:
        GcFontsRefresh();
        // fallthrough
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        PostMessageW(HWindow, WM_GC_THEMECHANGED, 0, 0);
        break;
    case WM_GC_RELAYOUT:
        Layout();
        return 0;
    case WM_GC_TABMOVE: // 462: a tab dropped by the strip (strip indices; the page is never one)
    {
        int n = (int)Tabs.size();
        int from = SalGitStripToTab((int)wParam, n, Page.Exists, PagePos());
        int to = SalGitStripToTab((int)lParam, n, Page.Exists, PagePos());
        if (from >= 0 && to >= 0)
            MoveTab(from, to, true);
        return 0;
    }
    case WM_NCPAINT:
    case WM_NCACTIVATE:
    {
        LRESULT r = CGcWnd::WndProc(msg, wParam, lParam);
        PaintMenuBarLine();
        return r;
    }
    case WM_CLOSE:
        if (!CanClose(true))
            return 0;
        if (GcModalDepth > 0)
        {
            SetTimer(HWindow, 11, 100, NULL); // rule of 143: never inside a menu or a box - tried again
            return 0;
        }
        DestroyWindow(HWindow);
        return 0;
    case WM_DESTROY:
    {
        GcFrameDestroyDrain(HWindow);
        for (const wchar_t* prop : {L"TcGit.Tabs", L"TcGit.HistoryRows", L"TcGit.Staged", L"TcGit.Unstaged", L"TcGit.Busy", L"TcGit.Ahead", L"TcGit.Behind", L"TcGit.SideKind", L"TcGit.SideSection", L"TcGit.SideFold", L"TcGit.ProgressHwnd", L"TcGit.TaskbarState", L"TcGit.StripKind", L"TcGit.Page", L"TcGit.PagePos",
                                    L"TcGit.StripActive", L"TcGit.WelcomeItems", L"TcGit.RecentCount", L"TcGit.WelcomeFocus", L"TcGit.PlusOff",
                                    L"TcGit.Locked", L"TcGit.Veil", L"TcGit.DoneNote", L"TcGit.Seam503", L"TcGit.TbLocked", L"TcGit.Stale"})
            RemovePropW(HWindow, prop);
        if (CloneCancel)
            CloneCancel->Cancel();
        if (RunTimer)
            KillTimer(HWindow, GC_TIMER_PROGRESS);
        RunTimer = false;
        ReleaseRuns();
        SaveWindowState();
        GcFrameOpsRunning = 0;
        for (auto& t : Tabs)
        {
            if (t->Id == ActiveId())
            {
                int len = CommitEdit != NULL ? GetWindowTextLengthW(CommitEdit) : 0;
                std::wstring m(len, L'\0');
                if (len > 0)
                    GetWindowTextW(CommitEdit, &m[0], len + 1);
                t->DraftMessage = m;
            }
            GcSaveDraft(t.get());
            t->Cancel->Cancel();
            if (t->HistoryCancel)
                t->HistoryCancel->Cancel();
            GcWatchStop(t->Id);
        }
        SaveOpenTabs();
        GcLogWindowClose();
        if (MenuBar != NULL)
            GcDarkMenuRelease(MenuBar); // Dark, and the Light bar's items
        PostQuitMessage(0);
        return 0;
    }
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

int CGcFrame::ActiveId()
{
    CGcTabRepo* r = Repo();
    return r != nullptr ? r->Id : 0;
}

bool CGcFrame::CanClose(bool ask)
{
    if (!AnyBusy())
        return true;
    if (!ask)
        return false;
    if (Box(GcStr(IDS_Q_CLOSEBUSY), MB_YESNO | MB_ICONQUESTION) == IDYES)
        ClosePending = true;
    return false;
}

void CGcFrame::SaveWindowState()
{
    WINDOWPLACEMENT wp = {sizeof(wp)};
    GetWindowPlacement(HWindow, &wp);
    int sw = SidebarW, lr = LowerRatio, fr = FilesRatio, ss = StatusSplit, ch = CommitH;
    bool sv = SidebarVisible;
    std::string cols = History.SaveColumns();
    GcConfigChange([&](CGcConfig& c)
                   {
        c.Window.Place = wp;
        c.Window.SidebarWidth = sw;
        c.Window.LowerRatio = lr;
        c.Window.FilesRatio = fr;
        c.Window.StatusSplit = ss;
        c.Window.CommitBoxHeight = ch;
        c.Window.SidebarVisible = sv;
        c.Window.Columns = cols; });
    for (auto& t : Tabs)
        GcRepoTouch(t->Settings);
}

void CGcFrame::OnThemeChanged()
{
    GcPaletteRebuild();
    bool dark = GcPal().Dark();
    Sidebar.Bg = GcPal().BgSidebar;
    SalamanderGeneral->ThemeApplyToTopLevel(HWindow);
    HWND kids[] = {Sidebar.List.HWindow, History.List.HWindow, Changed.List.HWindow, StagedList.List.HWindow,
                   UnstagedList.List.HWindow, CommitEdit, Details.Message, Sidebar.Filter, History.JumpEdit,
                   History.AuthorEdit, History.MessageEdit};
    for (HWND h : kids)
        if (h != NULL)
            SetWindowTheme(h, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
    BuildMenu();
    UpdateBanner();
    UpdateStatusBar();
    UpdateCommitBar();
    OnDpiChanged(); // feature 570: the text may have another size
    RedrawWindow(HWindow, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_ERASE | RDW_FRAME);
    GcDiffWindowsThemeChanged();
    Veil.OnThemeChanged(); // 461: its colour and alpha (the diff windows' own: GcDiffWindowsThemeChanged)
    for (auto& t : Tabs)
        if (t->Run && t->Run->Wnd != nullptr)
            t->Run->Wnd->OnThemeChanged();
    if (CloneRun && CloneRun->Wnd != nullptr)
        CloneRun->Wnd->OnThemeChanged();
    StripSig.clear();
    UpdateProgressStrip();
}

// The system draws a 1 px line of the light theme under a menu bar whose items are drawn by the
// program (the Dark menu); it lies in the non-client area just above the client area. Painted over
// with the bar's own colour after every non-client paint - the window keeps no light chrome (418).
void CGcFrame::PaintMenuBarLine()
{
    if (MenuBar == NULL || !GcPal().Dark() || IsIconic(HWindow))
        return;
    RECT client, window;
    GetClientRect(HWindow, &client);
    MapWindowPoints(HWindow, NULL, (POINT*)&client, 2);
    GetWindowRect(HWindow, &window);
    OffsetRect(&client, -window.left, -window.top);
    RECT line = {client.left, client.top - 1, client.right, client.top};
    HDC dc = GetWindowDC(HWindow);
    if (dc != NULL)
    {
        FillRect(dc, &line, SalamanderGeneral->GetThemeSysColorBrush(COLOR_MENUBAR));
        ReleaseDC(HWindow, dc);
    }
}

void CGcFrame::UpdateViewSwitch()
{
    History.UpdateFilterBar();
    std::vector<CGcBandItem> items = StagedList.Header.Items;
    if (!items.empty() && items[0].Id == CM_HISTORY)
        items.erase(items.begin());
    if (!SidebarShownNow)
    {
        CGcBandItem h;
        h.Kind = gbiButton;
        h.Id = CM_HISTORY;
        h.Text = GcStr(IDS_SB_HISTORY);
        h.Tooltip = GcStr(IDS_SB_HISTORY) + L" (Ctrl+2)";
        items.insert(items.begin(), h);
    }
    StagedList.Header.SetItems(items);
}

void CGcFrame::OnDpiChanged()
{
    UINT dpi = Dpi();
    const CGcFonts& f = GcFonts(dpi);
    HWND edits[] = {CommitEdit, Details.Message, Sidebar.Filter, History.JumpEdit, History.AuthorEdit, History.MessageEdit};
    for (HWND h : edits)
        if (h != NULL)
            SendMessageW(h, WM_SETFONT, (WPARAM)(h == CommitEdit ? f.Mono : f.Normal), TRUE);
    if (MenuBar != NULL && !GcPal().HC())
    {
        GcDarkMenuRemeasure(MenuBar);
        DrawMenuBar(HWindow);
    }
    History.UpdateFilterBar();
    Layout();
}

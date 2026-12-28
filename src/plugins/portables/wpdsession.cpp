// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdsession.cpp
	Feature 562: the threads that talk to the devices (see wpdsession.h). The WPD
	calls follow Microsoft's WpdApiSample (ContentTransfer.cpp,
	ContentEnumeration.cpp, ContentProperties.cpp).
*/

#include "precomp.h"
#include "wpdsession.h"
#include "wpdhelpers.h"
#include "wpdfake.h"
#include "wpdops.h" // WpdText
#include "globals.h"
#include "lang/lang.rh"
#include "../../common/salwpdrules.h"

using namespace ATL;

#define _WIDETEXT(s) L##s
#define WIDETEXT(s) _WIDETEXT(s)

// a lane without work and without a panel ends after this time
static const DWORD LANE_IDLE = 10000;
// Threads of one device that have not ended (three in normal work); with more of them its driver does not return and
// this device is not asked any more, the other ones are. Previews stop earlier: the panel must stay usable when
// they hang.
static const size_t MAX_DEVICE_THREADS = 8;
static const size_t MAX_DEVICE_THREADS_FOR_PREVIEW = 5;
static const size_t MAX_THREADS = 64; // of all devices together
// a bulk request that says nothing for so long is replaced by one request per object
static const DWORD BULK_SILENCE = 15000;
// a lane of previews that does one job for so long hangs, whoever asked for it
static const DWORD PREVIEW_LANE_LIMIT = 10000;
static const ULONG BATCH = 100;

// ---------------------------------------------------------------------------- the lane

namespace
{
    // Every thread of this file, by its handle: the handle says that it has ended only when it has also let go of
    // this module. A driver can hold any of them for ever.
    struct CThreadNote
    {
        HANDLE Thread;
        std::wstring Device;
        ULONG Lane; // CWpdLane::Id; 0 = calls Cancel
        bool Left;
    };
    CComAutoCriticalSection s_threadsLock; // the innermost one: nothing else is locked under it
    std::vector<CThreadNote> s_threads;
    volatile LONG s_bulkResults = 0; // objects a driver can still call
    volatile LONG s_bulkUsed = 0;

    void ForgetEndedThreads() // under s_threadsLock
    {
        for (size_t i = s_threads.size(); i-- > 0;)
        {
            if (WaitForSingleObject(s_threads[i].Thread, 0) == WAIT_OBJECT_0)
            {
                CloseHandle(s_threads[i].Thread);
                s_threads.erase(s_threads.begin() + i);
            }
        }
    }

    // NULL = not started; the caller closes the handle
    HANDLE StartThread(unsigned(__stdcall* body)(void*), void* param, const std::wstring& device, ULONG lane)
    {
        CComCritSecLock<CComAutoCriticalSection> lock(s_threadsLock);
        ForgetEndedThreads();
        try
        {
            s_threads.push_back(CThreadNote{nullptr, device, lane, false}); // first: it can fail
        }
        catch (std::bad_alloc&)
        {
            return nullptr;
        }
        // (_beginthreadex keeps this module loaded until the thread ends)
        HANDLE thread = (HANDLE)_beginthreadex(nullptr, 0, body, param, 0, nullptr);
        if (thread == nullptr)
        {
            s_threads.pop_back();
            return nullptr;
        }
        s_threads.back().Thread = thread;
        HANDLE copy = nullptr;
        if (!DuplicateHandle(GetCurrentProcess(), thread, GetCurrentProcess(), &copy, 0, FALSE, DUPLICATE_SAME_ACCESS))
            copy = GetCurrentProcess(); // (it runs, but nobody can wait for it: as if it never ended)
        return copy;
    }

    void LeaveLane(const CWpdLanePtr& lane);
    volatile LONG s_laneId = 0;
}

class CWpdLane
{
public:
    const std::wstring PnpId;
    const CWpdLaneKind Kind;
    const ULONG Id; // never used twice, unlike the address
    HANDLE Thread = nullptr;

private:
    CComAutoCriticalSection m_lock;
    HANDLE m_wake;
    std::deque<CWpdJobPtr> m_queue;
    CComPtr<IPortableDevice> m_device; // for Cancel, which another thread must call
    HANDLE m_cancelThread = nullptr;
    const CWpdJob* m_running = nullptr;
    int m_holds = 0;
    bool m_left = false, m_quit = false, m_ended = false;
    ULONGLONG m_lastUse, m_runningSince = 0;

public:
    CWpdLane(const std::wstring& pnpId, CWpdLaneKind kind)
        : PnpId(pnpId), Kind(kind), Id((ULONG)InterlockedIncrement(&s_laneId)), m_wake(CreateEventW(nullptr, FALSE, FALSE, nullptr)), m_lastUse(GetTickCount64())
    {
    }
    ~CWpdLane()
    {
        m_device.Detach(); // (empty since the thread closed the connection; never released from another thread)
        if (Thread != nullptr)
            CloseHandle(Thread);
        if (m_cancelThread != nullptr)
            CloseHandle(m_cancelThread);
        if (m_wake != nullptr)
            CloseHandle(m_wake);
    }

    bool Ready() const { return m_wake != nullptr; }

    // can it take jobs? (then it stays alive for the next LANE_IDLE ms)
    bool Touch()
    {
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        m_lastUse = GetTickCount64();
        return !m_left && !m_quit && !m_ended;
    }

    bool Post(const CWpdJobPtr& job)
    {
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        if (m_left || m_quit || m_ended)
            return false;
        m_queue.push_back(job);
        SetEvent(m_wake);
        return true;
    }

    void Hold(int change)
    {
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        m_holds += change;
        m_lastUse = GetTickCount64();
        SetEvent(m_wake);
    }

    void Quit()
    {
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        m_quit = true;
        SetEvent(m_wake);
    }

    // true = it was not left before
    bool Leave()
    {
        std::deque<CWpdJobPtr> waiting;
        {
            CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
            if (m_left || m_ended)
                return false;
            m_left = true;
            waiting.swap(m_queue);
            SetEvent(m_wake);
        }
        Refuse(waiting);
        return true;
    }
    // jobs the lane will not do: the one who waits for them (the icon reader of the other panel) must learn it
    static void Refuse(std::deque<CWpdJobPtr>& jobs)
    {
        for (const CWpdJobPtr& job : jobs)
        {
            job->Hr = WPD_E_NOANSWER;
            job->Work = nullptr;
            SetEvent(job->Done);
        }
        jobs.clear();
    }
    bool IsLeft()
    {
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        return m_left;
    }

    // for how long the lane has been doing the job it does now
    DWORD RunningFor()
    {
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        return m_runningSince != 0 ? (DWORD)(GetTickCount64() - m_runningSince) : 0;
    }

    void SetDevice(IPortableDevice* device)
    {
        CComPtr<IPortableDevice> old; // released after the lock
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        old.Attach(m_device.Detach());
        m_device = device;
    }

    // Asks the driver to end 'job', when that is what it does; in a thread of its own: the driver may not return from
    // this either. All under the lock: the next job starts only after it has seen this thread (AwaitCancel).
    void AskDriver(const CWpdJob* job)
    {
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        if (m_running != job || m_device == nullptr || m_cancelThread != nullptr)
            return;
        CComPtr<IPortableDevice> device = m_device;
        m_cancelThread = StartThread(CancelThread, device.p, PnpId, 0);
        if (m_cancelThread != nullptr)
            device.Detach(); // the thread's now
    }

    // ---- the lane's own thread

    // A Cancel meant for the last request must not end the next one (it may be the one that gives a file its name
    // back). false = the driver does not return from Cancel, nothing more can be asked in this connection.
    bool AwaitCancel()
    {
        HANDLE thread;
        {
            CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
            thread = m_cancelThread;
            m_cancelThread = nullptr;
        }
        if (thread == nullptr)
            return true;
        bool ended = WaitForSingleObject(thread, 3000) == WAIT_OBJECT_0;
        CloseHandle(thread);
        return ended;
    }

    void JobEnded()
    {
        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
        m_running = nullptr;
    }

    // the next job; NULL = the lane ends
    CWpdJobPtr Next()
    {
        for (;;)
        {
            DWORD wait = INFINITE;
            std::deque<CWpdJobPtr> refused;
            {
                CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
                m_runningSince = 0;
                if (m_left || m_quit)
                {
                    m_ended = true;
                    refused.swap(m_queue);
                }
            }
            if (m_ended) // (only this thread sets it)
            {
                Refuse(refused);
                return CWpdJobPtr();
            }
            {
                CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
                if (m_left || m_quit)
                    continue;
                if (!m_queue.empty())
                {
                    CWpdJobPtr job = m_queue.front();
                    m_queue.pop_front();
                    m_running = job.get();
                    m_lastUse = m_runningSince = GetTickCount64();
                    return job;
                }
                if (m_holds == 0)
                {
                    ULONGLONG idle = GetTickCount64() - m_lastUse;
                    if (idle >= LANE_IDLE)
                    {
                        m_ended = true;
                        return CWpdJobPtr();
                    }
                    wait = (DWORD)(LANE_IDLE - idle) + 1;
                }
            }
            WaitForSingleObject(m_wake, wait);
        }
    }

    static unsigned __stdcall CancelThread(void* param)
    {
        HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        {
            CComPtr<IPortableDevice> device;
            device.Attach(static_cast<IPortableDevice*>(param));
            device->Cancel();
        }
        if (SUCCEEDED(co))
            CoUninitialize();
        return 0;
    }
};

namespace
{
    CComAutoCriticalSection s_lanesLock;
    std::vector<CWpdLanePtr> s_lanes;
    volatile LONG s_epoch = 0;
    volatile LONG s_ftmFailed = 0;

    unsigned __stdcall LaneThread(void* param)
    {
        CWpdLanePtr lane;
        {
            std::unique_ptr<CWpdLanePtr> p(static_cast<CWpdLanePtr*>(param));
            lane = *p;
        }
        HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        {
            CWpdLink link(*lane);
            while (CWpdJobPtr job = lane->Next())
            {
                HRESULT hr = E_ABORT;
                if (!lane->AwaitCancel())
                {
                    LeaveLane(lane);
                    hr = WPD_E_NOANSWER;
                }
                else if (lane->IsLeft()) // (between Next and here)
                    hr = WPD_E_NOANSWER;
                else if (job->Stop == 0)
                {
                    InterlockedExchange64(&job->Started, (LONG64)GetTickCount64());
                    link.Job = job.get();
                    try
                    {
                        hr = job->Work(link);
                    }
                    catch (std::bad_alloc&)
                    {
                        hr = E_OUTOFMEMORY;
                    }
                    catch (...) // (a C++ exception of a library; it must not end the program)
                    {
                        hr = E_UNEXPECTED;
                    }
                    link.Job = nullptr;
                }
                lane->JobEnded();
                job->Hr = hr;
                job->Work = nullptr; // what it holds goes before the other thread may go on
                SetEvent(job->Done);
            }
            link.Close();
        }
        if (SUCCEEDED(co))
            CoUninitialize();
        return 0;
    }

    void LeaveLane(const CWpdLanePtr& lane)
    {
        CComCritSecLock<CComAutoCriticalSection> lock(s_lanesLock);
        lane->Leave();
        {
            CComCritSecLock<CComAutoCriticalSection> lock2(s_threadsLock);
            for (CThreadNote& n : s_threads)
                if (n.Lane == lane->Id)
                    n.Left = true;
        }
        for (auto it = s_lanes.begin(); it != s_lanes.end(); ++it)
        {
            if (*it == lane)
            {
                s_lanes.erase(it);
                return;
            }
        }
    }

    size_t DeviceThreads(const std::wstring& pnpId, size_t& all, bool& left)
    {
        CComCritSecLock<CComAutoCriticalSection> lock(s_threadsLock);
        ForgetEndedThreads();
        size_t count = 0;
        left = false;
        for (const CThreadNote& n : s_threads)
        {
            if (n.Device == pnpId)
            {
                count++;
                left |= n.Left;
            }
        }
        all = s_threads.size();
        return count;
    }
} // namespace

CWpdLanePtr WpdGetLane(const std::wstring& pnpId, CWpdLaneKind kind)
{
    CComCritSecLock<CComAutoCriticalSection> lock(s_lanesLock);
    for (auto it = s_lanes.begin(); it != s_lanes.end();)
    {
        if ((*it)->Kind == kind && (*it)->PnpId == pnpId)
        {
            if ((*it)->Touch())
                return *it;
            it = s_lanes.erase(it); // it has just ended
        }
        else
            ++it;
    }
    size_t all;
    bool left;
    if (DeviceThreads(pnpId, all, left) >= (kind == wlPreview ? MAX_DEVICE_THREADS_FOR_PREVIEW : MAX_DEVICE_THREADS) || all >= MAX_THREADS)
        return CWpdLanePtr();
    CWpdLanePtr lane = std::make_shared<CWpdLane>(pnpId, kind);
    if (!lane->Ready())
        return CWpdLanePtr();
    CWpdLanePtr* param = new CWpdLanePtr(lane);
    lane->Thread = StartThread(LaneThread, param, pnpId, lane->Id);
    if (lane->Thread == nullptr)
    {
        delete param;
        return CWpdLanePtr();
    }
    s_lanes.push_back(lane);
    return lane;
}

bool WpdLaneUsable(const CWpdLanePtr& lane)
{
    return lane != nullptr && lane->Touch();
}

bool WpdStopLanes()
{
    std::vector<CWpdLanePtr> lanes;
    {
        CComCritSecLock<CComAutoCriticalSection> lock(s_lanesLock);
        lanes.swap(s_lanes);
    }
    for (const CWpdLanePtr& lane : lanes)
        lane->Quit();
    lanes.clear();
    // two seconds for all of them; one that waits for its driver goes on alone
    ULONGLONG start = GetTickCount64();
    for (;;)
    {
        bool ended;
        {
            CComCritSecLock<CComAutoCriticalSection> lock(s_threadsLock);
            ForgetEndedThreads();
            ended = s_threads.empty();
        }
        if (ended && s_bulkResults == 0)
        {
            if (s_bulkUsed != 0) // the driver's thread may be on its way back from the last Release
                Sleep(50);
            return true;
        }
        if (GetTickCount64() - start >= 2000)
        {
            // A thread keeps the module by itself, but not longer than it runs, and a driver can still have an object
            // of ours then: the module must never go.
            HMODULE module;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                               (LPCWSTR)&s_bulkResults, &module);
            return false;
        }
        Sleep(20);
    }
}

void WpdLeaveLane(const CWpdLanePtr& lane)
{
    LeaveLane(lane);
}

CWpdHold::CWpdHold(const CWpdLanePtr& lane)
    : m_lane(lane)
{
    if (m_lane != nullptr)
        m_lane->Hold(1);
}

CWpdHold::~CWpdHold()
{
    if (m_lane != nullptr)
        m_lane->Hold(-1);
}

CWpdJob::CWpdJob(std::function<HRESULT(CWpdLink&)> work)
    : Work(std::move(work)), Done(CreateEventW(nullptr, TRUE, FALSE, nullptr))
{
}

CWpdJob::~CWpdJob()
{
    if (Done != nullptr)
        CloseHandle(Done);
}

// ---------------------------------------------------------------------------- waiting

// The windows of the waiting thread are drawn: the panel shows its old listing, which is still valid. No input
// is taken, so nothing else can start.
static void PaintWhileWaiting()
{
    MSG msg;
    // Windows calls a window "not responding" when its thread asked for nothing in 5 seconds; asking for one kind
    // of messages does not count (measured). Nothing is removed here.
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
    for (int i = 0; i < 30 && PeekMessageW(&msg, nullptr, WM_PAINT, WM_PAINT, PM_REMOVE); i++)
    {
        if (msg.message == WM_QUIT) // (comes through every filter)
        {
            PostQuitMessage((int)msg.wParam);
            return;
        }
        DispatchMessageW(&msg);
    }
}

static bool ProgramIsActive()
{
    HWND wnd = GetForegroundWindow();
    if (wnd == nullptr) // a window is just being activated
        return true;
    DWORD pid = 0;
    GetWindowThreadProcessId(wnd, &pid);
    return pid == GetCurrentProcessId();
}

CWpdWait* CWpdWait::s_top = nullptr;

CWpdWait::CWpdWait(const std::string& text)
    : m_outer(s_top), m_text(text),
      m_escHeld((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0), // pressed for something else (a dialog closed by it)
      m_active(ProgramIsActive())
{
    if (m_outer != nullptr)
    {
        m_outer->SetText(text);
        return;
    }
    s_top = this;
    SalamanderGeneral->CreateSafeWaitWindow(text.c_str(), WpdText(IDS_ERRTITLE), 500, TRUE,
                                            SalamanderGeneral->GetMainWindowHWND());
}

CWpdWait::~CWpdWait()
{
    if (m_outer != nullptr)
        return;
    s_top = nullptr;
    Close();
    if (m_pressed) // the keys pressed while nothing seemed to happen do not start something now
    {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
            {
                PostQuitMessage((int)msg.wParam);
                break;
            }
        }
    }
}

// feature 563: a press that ends a reading takes the window away at once, the driver may need two more seconds
void CWpdWait::Close()
{
    if (m_outer != nullptr)
        m_outer->Close();
    else if (!m_closed)
    {
        m_closed = true;
        SalamanderGeneral->DestroySafeWaitWindow();
    }
}

// ... but a change of the device (also the clean-up after a cancelled one) can still take a while: the user is told so
void CWpdWait::Reopen()
{
    if (m_outer != nullptr)
        m_outer->Reopen();
    else if (m_closed)
    {
        m_closed = false;
        SalamanderGeneral->CreateSafeWaitWindow(m_text.c_str(), WpdText(IDS_ERRTITLE), 500, TRUE,
                                                SalamanderGeneral->GetMainWindowHWND());
    }
}

void CWpdWait::ShowText(const std::string& text)
{
    if (m_closed)
        return;
    SalamanderGeneral->SetSafeWaitWindowText(text.c_str());
}

void CWpdWait::SetText(const std::string& text)
{
    if (m_outer != nullptr)
    {
        m_outer->SetText(text);
        return;
    }
    if (text != m_text)
    {
        m_text = text;
        ShowText(text);
    }
}

void CWpdWait::Poll()
{
    if (m_outer != nullptr)
    {
        m_outer->Poll();
        return;
    }
    bool active = ProgramIsActive();
    if (SalamanderGeneral->GetSafeWaitWindowClosePressed())
        m_pressed = true;
    bool esc = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
    if (m_escHeld)
        m_escHeld = esc;
    else if (esc && active)
        m_pressed = true;
    if (!active && m_active) // feature 563: not over the windows of another program (a viewer in front does not hide it)
        SalamanderGeneral->ShowSafeWaitWindow(FALSE);
    if (active && !m_active && !m_pressed)
        SalamanderGeneral->ShowSafeWaitWindow(TRUE); // the user came back: the main window cannot show it, its thread waits here
    m_active = active;
}

bool CWpdWait::Pressed()
{
    if (m_outer != nullptr)
        return m_outer->Pressed();
    if (!m_pressed)
        Poll();
    return m_pressed;
}

// waits for all of them; 'changes' only for one job
HRESULT WpdWaitForJobs(std::vector<std::pair<CWpdLanePtr, CWpdJobPtr>>& jobs, bool changes, DWORD limit)
{
    std::unique_ptr<CWpdWait> own;
    if (CWpdWait::s_top == nullptr)
        own.reset(new CWpdWait(WpdText(IDS_WAITDEVICE)));
    CWpdWait& wait = *CWpdWait::s_top;

    if (!changes && wait.Pressed())
        return FX_E_CANCELLED;
    if (changes)
        wait.Reopen();
    for (auto& j : jobs)
    {
        if (j.second->Done == nullptr || j.first == nullptr || !j.first->Post(j.second))
            j.second.reset(); // no thread for it
    }
    const std::string text = wait.m_text;
    const ULONGLONG start = GetTickCount64();
    ULONGLONG pressedAt = 0;
    LONG shownCount = 0;
    bool driverAsked = false;
    for (size_t i = 0; i < jobs.size();)
    {
        if (jobs[i].second == nullptr || WaitForSingleObject(jobs[i].second->Done, 0) == WAIT_OBJECT_0)
        {
            i++;
            continue;
        }
        MsgWaitForMultipleObjectsEx(1, &jobs[i].second->Done, 50, QS_PAINT | QS_SENDMESSAGE, 0);
        PaintWhileWaiting();
        ULONGLONG now = GetTickCount64();
        bool pressed = wait.Pressed();
        if (pressed && pressedAt == 0)
        {
            pressedAt = now;
            if (!changes) // (a change is waited for to its end)
            {
                wait.Close();
                for (size_t k = i; k < jobs.size(); k++)
                    if (jobs[k].second != nullptr)
                        InterlockedExchange(&jobs[k].second->Stop, 1);
            }
        }
        CSalWpdWaitStep step = SalWpdWaitStep(pressed, (DWORD)(pressed ? now - pressedAt : 0), changes, driverAsked);
        if (step == swwsWait && limit != 0 && now - start >= limit)
            step = swwsLeave;
        if (step == swwsAskDriver)
        {
            driverAsked = true;
            for (size_t k = i; k < jobs.size(); k++)
                if (jobs[k].second != nullptr && WaitForSingleObject(jobs[k].second->Done, 0) != WAIT_OBJECT_0)
                    jobs[k].first->AskDriver(jobs[k].second.get());
        }
        else if (step == swwsLeave)
        {
            for (size_t k = i; k < jobs.size(); k++)
            {
                if (jobs[k].second != nullptr && WaitForSingleObject(jobs[k].second->Done, 0) != WAIT_OBJECT_0)
                {
                    InterlockedExchange(&jobs[k].second->Stop, 1);
                    LeaveLane(jobs[k].first);
                    jobs[k].second.reset();
                }
            }
            break;
        }
        LONG count = jobs[i].second->Count;
        if (count != shownCount && !pressed) // "Items read: 1 200"
        {
            shownCount = count;
            wait.ShowText(text + "\n" + WpdFormat(IDS_WAITCOUNT, std::to_string(count)));
        }
    }
    return !changes && wait.Pressed() ? FX_E_CANCELLED : S_OK;
}

HRESULT WpdRunJob(const CWpdLanePtr& lane, const CWpdJobPtr& job, bool changes)
{
    std::vector<std::pair<CWpdLanePtr, CWpdJobPtr>> jobs(1, std::make_pair(lane, job));
    HRESULT hr = WpdWaitForJobs(jobs, changes, 0);
    if (FAILED(hr))
        return hr;
    return jobs[0].second != nullptr ? job->Hr : WPD_E_NOANSWER;
}

HRESULT WpdRunJobs(std::vector<std::pair<CWpdLanePtr, CWpdJobPtr>>& jobs, DWORD limit)
{
    return WpdWaitForJobs(jobs, false, limit);
}

HRESULT WpdRunJobPolled(const CWpdLanePtr& lane, const CWpdJobPtr& job, const std::function<bool()>& stop, DWORD limit)
{
    if (lane == nullptr || job->Done == nullptr || !lane->Post(job))
        return WPD_E_NOANSWER;
    const ULONGLONG posted = GetTickCount64();
    while (WaitForSingleObject(job->Done, 20) != WAIT_OBJECT_0)
    {
        if (stop())
        {
            InterlockedExchange(&job->Stop, 1);
            return E_ABORT;
        }
        // the limit counts from the start of the job; as long it may wait for its turn
        const ULONGLONG started = (ULONGLONG)InterlockedCompareExchange64(&job->Started, 0, 0);
        const ULONGLONG now = GetTickCount64();
        if (now - (started != 0 ? started : posted) > limit)
        {
            InterlockedExchange(&job->Stop, 1);
            if (started != 0 || lane->RunningFor() > PREVIEW_LANE_LIMIT) // else: the job of the other panel is not to blame yet
                LeaveLane(lane);
            return WPD_E_NOANSWER;
        }
    }
    return job->Hr;
}

// ---------------------------------------------------------------------------- the connection

static HRESULT GetWideString(IPortableDeviceValues* values, REFPROPERTYKEY key, std::wstring& s)
{
    PWSTR pwz = nullptr;
    HRESULT hr = values->GetStringValue(key, &pwz);
    if (SUCCEEDED(hr))
    {
        s = pwz != nullptr ? pwz : L"";
        ::CoTaskMemFree(pwz);
    }
    return hr;
}

static HRESULT OpenDevice(const std::wstring& pnpId, DWORD access, CWpdLane& lane, IPortableDevice** opened)
{
    HRESULT hr;
    CComPtr<IPortableDeviceValues> clientInfo;
    CComPtr<IPortableDevice> device;

#ifdef _DEBUG
    if (WpdFakeIsFakeId(pnpId.c_str())) // feature 433
        return WpdFakeOpenDevice(opened);
#endif

    if (s_ftmFailed == 0 && FAILED(device.CoCreateInstance(CLSID_PortableDeviceFTM)))
        InterlockedExchange(&s_ftmFailed, 1);
    if (device == nullptr)
    {
        hr = device.CoCreateInstance(CLSID_PortableDevice);
        if (FAILED(hr))
            return hr;
    }
    hr = clientInfo.CoCreateInstance(CLSID_PortableDeviceValues);
    if (FAILED(hr))
        return hr;

    // If we fail to set any of the properties below it is OK. Failing to
    // set a property in the client information isn't a fatal error.
    clientInfo->SetStringValue(WPD_CLIENT_NAME, WIDETEXT(VERSINFO_DESCRIPTION));
    clientInfo->SetUnsignedIntegerValue(WPD_CLIENT_MAJOR_VERSION, VERSINFO_MAJOR);
    clientInfo->SetUnsignedIntegerValue(WPD_CLIENT_MINOR_VERSION, VERSINFO_MINORA * 10 + VERSINFO_MINORB);
    clientInfo->SetUnsignedIntegerValue(WPD_CLIENT_REVISION, 0U);

    hr = clientInfo->SetUnsignedIntegerValue(WPD_CLIENT_DESIRED_ACCESS, access);
    if (FAILED(hr))
        return hr;

    // Some device drivers need to impersonate the caller in order to function
    // correctly. Since our application does not need to restrict its identity,
    // specify SECURITY_IMPERSONATION so that we work with all devices.
    clientInfo->SetUnsignedIntegerValue(WPD_CLIENT_SECURITY_QUALITY_OF_SERVICE, SECURITY_IMPERSONATION);

    lane.SetDevice(device); // opening can be cancelled too
    hr = device->Open(pnpId.c_str(), clientInfo);
    if (SUCCEEDED(hr))
        *opened = device.Detach();
    return hr;
}

HRESULT CWpdLink::Open(DWORD access)
{
    if (m_device != nullptr)
    {
        if (GetTickCount64() - m_lastOk < 2000)
            return S_OK;
        std::wstring name; // any question the device answers
        CComPtr<IPortableDeviceKeyCollection> keys;
        CComPtr<IPortableDeviceValues> values;
        if (SUCCEEDED(keys.CoCreateInstance(CLSID_PortableDeviceKeyCollection)) && SUCCEEDED(keys->Add(WPD_DEVICE_PROTOCOL)) &&
            SUCCEEDED(m_properties->GetValues(WPD_DEVICE_OBJECT_ID, keys, &values)))
        {
            m_lastOk = GetTickCount64();
            return S_OK;
        }
        if (Stopped())
            return FX_E_CANCELLED;
        Close(); // unplugged and connected again: a new connection, a new epoch
    }
    HRESULT hr = OpenDevice(m_lane.PnpId, access, m_lane, &m_device);
    if (SUCCEEDED(hr))
        hr = m_device->Content(&m_content);
    if (SUCCEEDED(hr))
        hr = m_content->Properties(&m_properties);
    if (SUCCEEDED(hr))
        hr = m_keys.CoCreateInstance(CLSID_PortableDeviceKeyCollection);
    if (SUCCEEDED(hr))
    {
        m_keys->Add(WPD_OBJECT_ID); // says in a bulk answer whose values these are
        m_keys->Add(WPD_OBJECT_ORIGINAL_FILE_NAME);
        m_keys->Add(WPD_OBJECT_NAME);
        m_keys->Add(WPD_OBJECT_CONTENT_TYPE);
        m_keys->Add(WPD_OBJECT_SIZE);
        m_keys->Add(WPD_OBJECT_ISHIDDEN);
        m_keys->Add(WPD_OBJECT_ISSYSTEM);
        m_keys->Add(WPD_OBJECT_DATE_MODIFIED);
        m_keys->Add(WPD_OBJECT_DATE_CREATED);
        m_keys->Add(WPD_FUNCTIONAL_OBJECT_CATEGORY);
    }
    if (FAILED(hr))
    {
        Close();
        return hr;
    }
    m_lane.SetDevice(m_device);
    m_epoch = (ULONG)InterlockedIncrement(&s_epoch);
    m_lastOk = GetTickCount64();
    return S_OK;
}

void CWpdLink::Close()
{
    m_lane.SetDevice(nullptr);
    m_streams.clear();
    m_bulk.Release();
    m_noBulk = false;
    m_resources.Release();
    m_keys.Release();
    m_properties.Release();
    m_content.Release();
    m_device.Release();
    m_epoch = 0;
}

HRESULT CWpdLink::DeviceInfo(CWpdDeviceInfo& info)
{
    CComPtr<IPortableDeviceKeyCollection> keys;
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = keys.CoCreateInstance(CLSID_PortableDeviceKeyCollection);
    if (FAILED(hr))
        return hr;
    keys->Add(WPD_OBJECT_NAME);
    keys->Add(WPD_DEVICE_TYPE);
    keys->Add(WPD_DEVICE_FRIENDLY_NAME);
    keys->Add(WPD_DEVICE_MANUFACTURER);
    keys->Add(WPD_DEVICE_MODEL);
    keys->Add(WPD_OBJECT_ISHIDDEN);
    hr = m_properties->GetValues(WPD_DEVICE_OBJECT_ID, keys, &values);
    if (FAILED(hr))
        return hr;
    GetWideString(values, WPD_DEVICE_FRIENDLY_NAME, info.OwnFriendlyName);
    GetWideString(values, WPD_DEVICE_MANUFACTURER, info.Manufacturer);
    GetWideString(values, WPD_DEVICE_MODEL, info.Model);
    GetWideString(values, WPD_OBJECT_NAME, info.Name);
    ULONG type;
    if (SUCCEEDED(values->GetUnsignedIntegerValue(WPD_DEVICE_TYPE, &type)))
        info.Type = type;
    BOOL b;
    if (SUCCEEDED(values->GetBoolValue(WPD_OBJECT_ISHIDDEN, &b)))
        info.Hidden = !!b;
    return S_OK;
}

HRESULT CWpdLink::DeviceProtocol(std::wstring& protocol)
{
    CComPtr<IPortableDeviceKeyCollection> keys;
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = keys.CoCreateInstance(CLSID_PortableDeviceKeyCollection);
    if (SUCCEEDED(hr))
        hr = keys->Add(WPD_DEVICE_PROTOCOL);
    if (SUCCEEDED(hr))
        hr = m_properties->GetValues(WPD_DEVICE_OBJECT_ID, keys, &values);
    return SUCCEEDED(hr) ? GetWideString(values, WPD_DEVICE_PROTOCOL, protocol) : hr;
}

// false = something the panel cannot do without is missing (the answer of a bulk request is then not enough)
static bool InfoFromValues(const std::wstring& id, IPortableDeviceValues* values, CWpdObjectInfo& info)
{
    info = CWpdObjectInfo();
    info.Id = id;
    if (FAILED(GetWideString(values, WPD_OBJECT_ORIGINAL_FILE_NAME, info.Name)) || info.Name.empty())
    {
        info.Name.clear();
        GetWideString(values, WPD_OBJECT_NAME, info.Name);
    }
    GUID guid;
    bool haveType = SUCCEEDED(values->GetGuidValue(WPD_OBJECT_CONTENT_TYPE, &guid));
    if (haveType && (IsEqualGUID(guid, WPD_CONTENT_TYPE_FOLDER) || IsEqualGUID(guid, WPD_CONTENT_TYPE_FUNCTIONAL_OBJECT)))
    {
        info.IsFolder = true;
        info.Attributes |= FILE_ATTRIBUTE_DIRECTORY;
    }
    if (info.IsFolder && SUCCEEDED(values->GetGuidValue(WPD_FUNCTIONAL_OBJECT_CATEGORY, &guid)) &&
        IsEqualGUID(guid, WPD_FUNCTIONAL_CATEGORY_STORAGE))
    {
        info.IsStorage = true;
    }
    info.HasSize = SUCCEEDED(values->GetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, &info.Size));
    if (!info.HasSize)
        info.Size = 0;
    info.HasTime = SUCCEEDED(WpdGetDateTimeValue(values, WPD_OBJECT_DATE_MODIFIED, info.LastWrite));
    info.HasCreated = SUCCEEDED(WpdGetDateTimeValue(values, WPD_OBJECT_DATE_CREATED, info.Created));
    BOOL b;
    if (SUCCEEDED(values->GetBoolValue(WPD_OBJECT_ISHIDDEN, &b)) && b)
        info.Attributes |= FILE_ATTRIBUTE_HIDDEN;
    if (SUCCEEDED(values->GetBoolValue(WPD_OBJECT_ISSYSTEM, &b)) && b)
        info.Attributes |= FILE_ATTRIBUTE_SYSTEM;
    return !info.Name.empty() && haveType;
}

HRESULT CWpdLink::GetInfo(const std::wstring& id, CWpdObjectInfo& info)
{
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = m_properties->GetValues(id.c_str(), m_keys, &values); // (S_FALSE: some of the values are missing)
    if (FAILED(hr))
        return hr;
    InfoFromValues(id, values, info);
    return S_OK;
}

// ---- many objects at once

namespace
{
    // what a bulk request brings, called by threads of the driver; lives as long as anybody has it
    class CBulkResult : public IPortableDevicePropertiesBulkCallback
    {
    private:
        volatile LONG m_ref = 1;
        CComAutoCriticalSection m_lock;
        std::map<std::wstring, CWpdObjectInfo> m_found;

    public:
        HANDLE News; // something came, or the end
        volatile LONG Ended = 0;

        CBulkResult() : News(CreateEventW(nullptr, FALSE, FALSE, nullptr))
        {
            InterlockedExchange(&s_bulkUsed, 1);
            InterlockedIncrement(&s_bulkResults);
        }
        virtual ~CBulkResult()
        {
            if (News != nullptr)
                CloseHandle(News);
            InterlockedDecrement(&s_bulkResults);
        }
        void Take(std::map<std::wstring, CWpdObjectInfo>& found)
        {
            CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
            found.swap(m_found);
        }

        STDMETHODIMP_(ULONG)
        AddRef() override { return InterlockedIncrement(&m_ref); }
        STDMETHODIMP_(ULONG)
        Release() override
        {
            LONG r = InterlockedDecrement(&m_ref);
            if (r == 0)
                delete this;
            return r;
        }
        STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
        {
            if (ppv == nullptr)
                return E_POINTER;
            if (riid == IID_IUnknown || riid == __uuidof(IPortableDevicePropertiesBulkCallback))
            {
                *ppv = static_cast<IPortableDevicePropertiesBulkCallback*>(this);
                AddRef();
                return S_OK;
            }
            *ppv = nullptr;
            return E_NOINTERFACE;
        }
        STDMETHODIMP OnStart(REFGUID) override { return S_OK; }
        STDMETHODIMP OnProgress(REFGUID, IPortableDeviceValuesCollection* results) override
        {
            DWORD count = 0;
            if (results != nullptr && SUCCEEDED(results->GetCount(&count)))
            {
                for (DWORD i = 0; i < count; i++)
                {
                    CComPtr<IPortableDeviceValues> values;
                    std::wstring id;
                    CWpdObjectInfo info;
                    if (SUCCEEDED(results->GetAt(i, &values)) && values != nullptr &&
                        SUCCEEDED(GetWideString(values, WPD_OBJECT_ID, id)) && InfoFromValues(id, values, info))
                    {
                        CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
                        m_found[id] = info;
                    }
                }
            }
            SetEvent(News);
            return S_OK;
        }
        STDMETHODIMP OnEnd(REFGUID, HRESULT) override // (what did not come is asked for one by one, whatever the result says)
        {
            InterlockedExchange(&Ended, 1);
            SetEvent(News);
            return S_OK;
        }
    };
} // namespace

// FX_E_CANCELLED, else S_OK: 'found' holds what came; the caller asks for the rest one by one
HRESULT CWpdLink::DescribeInBulk(const std::vector<std::wstring>& ids, std::map<std::wstring, CWpdObjectInfo>& found)
{
    found.clear();
    if (m_noBulk || ids.size() < 2)
        return S_OK;
    if (m_bulk == nullptr && FAILED(m_properties->QueryInterface(IID_PPV_ARGS(&m_bulk))))
    {
        m_noBulk = true; // the driver cannot do it
        return S_OK;
    }
    CComPtr<IPortableDevicePropVariantCollection> objects;
    HRESULT hr = objects.CoCreateInstance(CLSID_PortableDevicePropVariantCollection);
    for (size_t i = 0; i < ids.size() && SUCCEEDED(hr); i++)
    {
        PROPVARIANT pv;
        PropVariantInit(&pv);
        pv.vt = VT_LPWSTR;
        pv.pwszVal = const_cast<LPWSTR>(ids[i].c_str()); // Add makes its own copy
        hr = objects->Add(&pv);
    }
    CComPtr<CBulkResult> result;
    result.Attach(new CBulkResult());
    GUID context = GUID_NULL;
    if (SUCCEEDED(hr) && result->News == nullptr)
        hr = E_OUTOFMEMORY;
    if (SUCCEEDED(hr))
        hr = m_bulk->QueueGetValuesByObjectList(objects, m_keys, result, &context);
    if (SUCCEEDED(hr))
        hr = m_bulk->Start(context);
    if (FAILED(hr))
    {
        m_noBulk = true;
        return S_OK;
    }
    ULONGLONG lastNews = GetTickCount64();
    while (result->Ended == 0)
    {
        bool news = WaitForSingleObject(result->News, 50) == WAIT_OBJECT_0;
        if (news)
            lastNews = GetTickCount64();
        if (Stopped()) // (asked also when the news never stop)
        {
            m_bulk->Cancel(context);
            return FX_E_CANCELLED;
        }
        else if (GetTickCount64() - lastNews >= BULK_SILENCE)
        {
            m_bulk->Cancel(context);
            m_noBulk = true;
            break;
        }
    }
    result->Take(found);
    if (found.empty()) // it answers nothing usable: not asked again
        m_noBulk = true;
    return S_OK;
}

HRESULT CWpdLink::List(const std::wstring& parentId, std::vector<CWpdObjectInfo>& out,
                       const std::function<bool(const CWpdObjectInfo&)>& enough)
{
    out.clear();
    CComPtr<IEnumPortableDeviceObjectIDs> en;
    HRESULT hr = m_content->EnumObjects(0, parentId.c_str(), nullptr, &en);
    if (FAILED(hr))
        return hr;
    // An answer in bulk can lack a size the device tells when asked for the one file. A device that does not know it
    // either is not asked again for each of thousands of files.
    bool noSizes = false;
    for (bool more = true; more;)
    {
        if (Stopped())
            return FX_E_CANCELLED;
        PWSTR raw[BATCH] = {};
        ULONG fetched = 0;
        hr = en->Next(BATCH, raw, &fetched);
        std::vector<std::wstring> ids;
        for (ULONG i = 0; i < fetched && i < BATCH; i++)
        {
            if (raw[i] != nullptr && raw[i][0] != 0)
                ids.push_back(raw[i]);
            ::CoTaskMemFree(raw[i]);
        }
        if (FAILED(hr))
            return hr;
        if (ids.size() != fetched) // an object without an id: the listing would not be whole
            return E_UNEXPECTED;
        more = hr == S_OK && fetched > 0;

        std::map<std::wstring, CWpdObjectInfo> found;
        hr = DescribeInBulk(ids, found);
        if (FAILED(hr))
            return hr;
        for (const std::wstring& id : ids)
        {
            auto it = found.find(id);
            if (it != found.end() && (it->second.IsFolder || it->second.HasSize || noSizes))
                out.push_back(it->second);
            else
            {
                if (Stopped())
                    return FX_E_CANCELLED;
                CWpdObjectInfo info;
                hr = GetInfo(id, info);
                if (FAILED(hr))
                    return hr; // a child that cannot be read: the listing is not whole (434)
                if (it != found.end() && !info.IsFolder && !info.HasSize)
                    noSizes = true;
                out.push_back(info);
            }
            if (Job != nullptr)
                InterlockedExchange(&Job->Count, (LONG)out.size());
            if (enough && enough(out.back()))
                return S_OK;
        }
    }
    return S_OK;
}

HRESULT CWpdLink::CreateFolder(const std::wstring& parentId, const std::wstring& name, std::wstring& newId)
{
    newId.clear();
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = values.CoCreateInstance(CLSID_PortableDeviceValues);
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_PARENT_ID, parentId.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_NAME, name.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, name.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetGuidValue(WPD_OBJECT_CONTENT_TYPE, WPD_CONTENT_TYPE_FOLDER);
    if (SUCCEEDED(hr))
        hr = values->SetGuidValue(WPD_OBJECT_FORMAT, WPD_OBJECT_FORMAT_PROPERTIES_ONLY);
    if (FAILED(hr))
        return hr;
    PWSTR id = nullptr;
    hr = m_content->CreateObjectWithPropertiesOnly(values, &id);
    if (SUCCEEDED(hr))
    {
        if (id != nullptr && id[0] != 0)
            newId = id;
        else
            hr = WPD_E_MAYBEDONE; // the device says it is done, but not what it made
    }
    ::CoTaskMemFree(id);
    return hr;
}

HRESULT CWpdLink::DeleteOne(const std::wstring& id)
{
    CComPtr<IPortableDevicePropVariantCollection> objects;
    HRESULT hr = objects.CoCreateInstance(CLSID_PortableDevicePropVariantCollection);
    if (FAILED(hr))
        return hr;
    PROPVARIANT pv;
    PropVariantInit(&pv);
    pv.vt = VT_LPWSTR;
    pv.pwszVal = const_cast<LPWSTR>(id.c_str()); // Add makes its own copy
    hr = objects->Add(&pv);
    if (FAILED(hr))
        return hr;
    CComPtr<IPortableDevicePropVariantCollection> results;
    hr = m_content->Delete(PORTABLE_DEVICE_DELETE_NO_RECURSION, objects, &results);
    if (hr == S_FALSE) // the object's own result says why
    {
        hr = E_FAIL;
        DWORD count = 0;
        if (results != nullptr && SUCCEEDED(results->GetCount(&count)) && count > 0)
        {
            PROPVARIANT r;
            PropVariantInit(&r);
            if (SUCCEEDED(results->GetAt(0, &r)) && r.vt == VT_ERROR)
                hr = FAILED(r.scode) ? r.scode : S_OK;
            PropVariantClear(&r);
        }
    }
    return hr;
}

HRESULT CWpdLink::Rename(const std::wstring& id, const std::wstring& newName)
{
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = values.CoCreateInstance(CLSID_PortableDeviceValues);
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, newName.c_str());
    if (FAILED(hr))
        return hr;
    CComPtr<IPortableDeviceValues> results;
    hr = m_properties->SetValues(id.c_str(), values, &results);
    if (SUCCEEDED(hr) && results != nullptr)
    {
        HRESULT keyHr = S_OK;
        if (SUCCEEDED(results->GetErrorValue(WPD_OBJECT_ORIGINAL_FILE_NAME, &keyHr)) && FAILED(keyHr))
            hr = keyHr;
    }
    if (hr == S_FALSE)
        hr = E_FAIL; // some value was not set, and its own error could not be read
    return hr;
}

// ---- data

HRESULT CWpdLink::Resources(IPortableDeviceResources** resources)
{
    HRESULT hr = S_OK;
    if (m_resources == nullptr)
        hr = m_content->Transfer(&m_resources);
    if (SUCCEEDED(hr))
        hr = m_resources.CopyTo(resources);
    return hr;
}

HRESULT CWpdLink::OpenRead(const std::wstring& id, ULONG& stream, DWORD& optimal)
{
    CComPtr<IPortableDeviceResources> resources;
    CComPtr<IStream> s;
    HRESULT hr = Resources(&resources);
    if (SUCCEEDED(hr))
        hr = resources->GetStream(id.c_str(), WPD_RESOURCE_DEFAULT, STGM_READ, &optimal, &s);
    if (SUCCEEDED(hr))
    {
        stream = m_nextStream++;
        m_streams[stream] = s;
    }
    return hr;
}

HRESULT CWpdLink::CreateObjectFile(const std::wstring& parentId, const std::wstring& name, ULONGLONG size, ULONG& stream,
                                   DWORD& optimal)
{
    // name and exact size only (433, research R2): the device decides how to catalogue the file; a
    // wrong media type is refused by some devices
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = values.CoCreateInstance(CLSID_PortableDeviceValues);
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_PARENT_ID, parentId.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, size);
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, name.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_NAME, name.c_str());
    CComPtr<IStream> s;
    if (SUCCEEDED(hr))
        hr = m_content->CreateObjectWithPropertiesAndData(values, &s, &optimal, nullptr);
    if (SUCCEEDED(hr))
    {
        stream = m_nextStream++;
        m_streams[stream] = s;
    }
    return hr;
}

HRESULT CWpdLink::Read(ULONG stream, BYTE* buf, ULONG size, ULONG& got)
{
    auto it = m_streams.find(stream);
    return it != m_streams.end() ? it->second->Read(buf, size, &got) : E_UNEXPECTED;
}

HRESULT CWpdLink::Write(ULONG stream, const BYTE* buf, ULONG size, ULONG& written)
{
    auto it = m_streams.find(stream);
    return it != m_streams.end() ? it->second->Write(buf, size, &written) : E_UNEXPECTED;
}

HRESULT CWpdLink::Commit(ULONG stream, std::wstring& newId)
{
    newId.clear();
    auto it = m_streams.find(stream);
    if (it == m_streams.end())
        return E_UNEXPECTED;
    CComPtr<IPortableDeviceDataStream> data;
    HRESULT hr = it->second->QueryInterface(IID_PPV_ARGS(&data));
    if (FAILED(hr))
        return hr;
    hr = data->Commit(STGC_DEFAULT);
    if (FAILED(hr))
        return hr;
    PWSTR id = nullptr;
    hr = data->GetObjectID(&id);
    if (SUCCEEDED(hr))
    {
        if (id != nullptr && id[0] != 0)
            newId = id;
        else
            hr = E_UNEXPECTED;
    }
    if (FAILED(hr)) // committed, but which object it is cannot be told
        hr = WPD_E_MAYBEDONE;
    ::CoTaskMemFree(id);
    return hr;
}

void CWpdLink::CloseStream(ULONG stream)
{
    m_streams.erase(stream);
}

// a small resource whole
HRESULT CWpdLink::ReadResource(const std::wstring& id, REFPROPERTYKEY key, size_t maxBytes, std::vector<BYTE>& data)
{
    data.clear();
    CComPtr<IPortableDeviceResources> resources;
    CComPtr<IStream> s;
    DWORD optimal = 0;
    HRESULT hr = Resources(&resources);
    if (SUCCEEDED(hr))
        hr = resources->GetStream(id.c_str(), key, STGM_READ, &optimal, &s);
    std::vector<BYTE> part(64 * 1024);
    while (SUCCEEDED(hr))
    {
        if (Stopped())
            return E_ABORT;
        ULONG got = 0;
        hr = s->Read(part.data(), (ULONG)part.size(), &got);
        if (FAILED(hr) || got == 0 || got > part.size())
            break;
        if (data.size() + got > maxBytes)
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        data.insert(data.end(), part.begin(), part.begin() + got);
    }
    if (SUCCEEDED(hr) && data.empty())
        hr = HRESULT_FROM_WIN32(ERROR_NO_DATA);
    return FAILED(hr) ? hr : S_OK;
}

HRESULT CWpdLink::Preview(const std::wstring& id, std::vector<BYTE>& data)
{
    return ReadResource(id, WPD_RESOURCE_THUMBNAIL, 4 * 1024 * 1024, data);
}

HRESULT CWpdLink::DeviceIcon(std::vector<BYTE>& data)
{
    return ReadResource(WPD_DEVICE_OBJECT_ID, WPD_RESOURCE_ICON, 4 * 1024 * 1024, data);
}

// ---------------------------------------------------------------------------- the devices

// What a device said about itself when it last answered; for the main thread. A device that does not answer now
// keeps its name: paths contain it.
static std::map<std::wstring, CWpdDeviceInfo> s_knownDevices;

// it has told what it is, and its driver still holds an earlier request
static bool NeedNotBeAsked(const std::wstring& pnpId)
{
    size_t all;
    bool left;
    DeviceThreads(pnpId, all, left);
    return left && s_knownDevices.count(pnpId) != 0;
}

static HRESULT ListDevices(std::vector<CWpdDeviceInfo>& devices)
{
    CComPtr<IPortableDeviceManager> manager;
    HRESULT hr = manager.CoCreateInstance(CLSID_PortableDeviceManager);
    DWORD count = 0;
    if (SUCCEEDED(hr))
        hr = manager->GetDevices(nullptr, &count);
    if (FAILED(hr) || count == 0)
        return hr;
    std::vector<PWSTR> ids(count, nullptr);
    hr = manager->GetDevices(ids.data(), &count);
    for (size_t i = 0; i < ids.size(); i++)
    {
        if (ids[i] == nullptr)
            continue;
        if (SUCCEEDED(hr) && i < count)
        {
            CWpdDeviceInfo info;
            info.PnpId = ids[i];
            WCHAR name[500] = {};
            DWORD len = _countof(name) - 1;
            if (SUCCEEDED(manager->GetDeviceFriendlyName(ids[i], name, &len)))
                info.FriendlyName = name;
            devices.push_back(info);
        }
        ::CoTaskMemFree(ids[i]);
    }
    return hr;
}

HRESULT WpdReadDevices(std::vector<CWpdDeviceInfo>& devices)
{
    devices.clear();
    CWpdWait wait(WpdText(IDS_WAITDEVICELIST));
#ifdef _DEBUG
    if (WpdFakeWanted()) // the simulated device alone - no real device is listed or opened
    {
        PWSTR id = WpdFakeAllocPnpId();
        if (id != nullptr)
        {
            CWpdDeviceInfo info;
            info.PnpId = id;
            devices.push_back(info);
            ::CoTaskMemFree(id);
        }
    }
    else
#endif
    {
        auto list = std::make_shared<std::vector<CWpdDeviceInfo>>();
        HRESULT hr = WpdRunJob(WpdGetLane(std::wstring(), wlManager),
                               std::make_shared<CWpdJob>([list](CWpdLink&)
                                                         { return ListDevices(*list); }),
                               false);
        if (FAILED(hr))
            return hr;
        devices = *list;
    }

    // every device says itself what it is, all at once: one that does not answer holds up nobody and is shown
    // with the name Windows has for it
    std::vector<std::pair<CWpdLanePtr, CWpdJobPtr>> jobs;
    std::vector<std::shared_ptr<CWpdDeviceInfo>> infos;
    for (const CWpdDeviceInfo& d : devices)
    {
        auto info = std::make_shared<CWpdDeviceInfo>(d);
        infos.push_back(info);
        // (one whose driver still holds an earlier request is not asked: each reading of the list would leave a thread more)
        jobs.push_back(std::make_pair(NeedNotBeAsked(d.PnpId) ? CWpdLanePtr() : WpdGetLane(d.PnpId, wlMain), std::make_shared<CWpdJob>([info](CWpdLink& link)
                                                                                             {
                                                                                                 bool wasOpen = link.IsOpen();
                                                                                                 HRESULT hr = link.Open(wasOpen ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ);
                                                                                                 if (SUCCEEDED(hr))
                                                                                                     hr = link.DeviceInfo(*info);
                                                                                                 if (!wasOpen) // a drive can be removed at once
                                                                                                     link.Close();
                                                                                                 return hr;
                                                                                             })));
    }
    HRESULT hr = WpdRunJobs(jobs, 10000);
    if (FAILED(hr))
        return hr;
    for (size_t i = 0; i < jobs.size(); i++)
    {
        if (jobs[i].second != nullptr && SUCCEEDED(jobs[i].second->Hr)) // else: the shared data may still be written to
        {
            devices[i] = *infos[i];
            s_knownDevices[devices[i].PnpId] = devices[i];
        }
        else
        {
            auto known = s_knownDevices.find(devices[i].PnpId);
            if (known != s_knownDevices.end())
            {
                std::wstring friendly = devices[i].FriendlyName;
                devices[i] = known->second;
                devices[i].FriendlyName = friendly;
            }
        }
    }
    return S_OK;
}

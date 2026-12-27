// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salanswer.h
//
// Feature 559: calls to a disk that the main thread needs, made so that its windows answer. A server that stops answering can hold a call for
// minutes, and ending the call from outside can take as long (measured in 558: 238 s).
//
// While an object of CSalAnswering exists, the calls its thread makes through it (the wrappers of salfileio.h do) run on a helper thread, one after
// another. One that takes longer than a moment is waited for by a function of the program, which handles messages and lets the user give up. Then:
//   - the call is left alone; what it brings later is undone by the helper thread,
//   - every further call fails at once with ERROR_CANCELLED, so the operation ends by its usual ways, and nothing more is made,
//   - what is to be cleaned up (Later) is done by the helper thread when the server answers again.
//
// Other threads, and what message handlers do during the waiting, are not touched: their calls go directly.
//
// Header-only; checked by saltests (answer559_tests.inc).
//
//*****************************************************************************

#include <windows.h>
#include <process.h>
#include <deque>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <string>

#include "salzonework.h" // CSalZoneProgress: ends the calls of a thread

#define SAL_ANSWER_MOMENT 150 // milliseconds the thread waits by itself

class CSalAnswering
{
public:
    // waits for the event 'done' and handles messages. The user can give up: then it calls scope.CancelCalls() now and then and returns FALSE when the
    // call does not end soon
    typedef bool (*CWait)(CSalAnswering& scope, HANDLE done, void* param);
    // runs the body of the helper thread (the program's handling of exceptions)
    typedef void (*CRun)(void (*body)(void*), void* param);

    CSalAnswering(CWait wait, void* param, CRun run = NULL) : Wait(wait), Param(param), Prev(Current)
    {
        try
        {
            Shared = std::make_shared<CShared>();
            Shared->Run = run;
            Current = this;
        }
        catch (const std::bad_alloc&) // the calls go directly
        {
        }
    }
    ~CSalAnswering()
    {
        if (!Shared)
            return;
        Current = Prev;
        InterlockedExchange(&Shared->End, 1);
        SetEvent(Shared->Go);
    }
    CSalAnswering(const CSalAnswering&) = delete;
    CSalAnswering& operator=(const CSalAnswering&) = delete;

    // called on the helper thread for every folder made by SalCreateDirectory (the exact path)
    typedef std::function<void(const WCHAR*)> CFolderMade;
    static void SetFolderMade(const CFolderMade& made)
    {
        if (Current != NULL)
            Current->FolderMade = made;
    }
    static CFolderMade GetFolderMade() { return Current != NULL ? Current->FolderMade : CFolderMade(); }

    void CancelCalls() { Shared->Progress.Cancel(); }

    std::shared_ptr<void> Listings; // of salfileio.cpp: what was read ahead

    // the user has given up in another wait of the operation: no further call is waited for. Its own thread only
    void GiveUp()
    {
        GivenUp = true;
        CancelCalls();
    }

    static CSalAnswering* Get() { return Current; } // of this thread; NULL = calls go directly
    static bool IsGivenUp() { return Current != NULL && Current->GivenUp; }

    // while it exists the calls of this thread go directly
    class CDirect
    {
    public:
        CDirect() : Was(Current) { Current = NULL; }
        ~CDirect() { Current = Was; }
        CDirect(const CDirect&) = delete;
        CDirect& operator=(const CDirect&) = delete;

    private:
        CSalAnswering* Was;
    };

    // 'call' keeps all it needs by itself: it can go on when this has returned. 'failed' is returned when the user gives up (GetLastError() is
    // ERROR_CANCELLED); then 'undo' gets the result of the call, if any
    template <class R>
    static R Call(const R& failed, const std::function<R()>& call, const std::function<void(R&)>& undo = nullptr)
    {
        CSalAnswering* scope = Current;
        if (scope == NULL)
            return call();
        if (scope->GivenUp)
        {
            SetLastError(ERROR_CANCELLED);
            return failed;
        }
        std::shared_ptr<CCall<R>> c;
        try
        {
            c = std::make_shared<CCall<R>>(failed);
            const std::shared_ptr<CShared> shared = scope->Shared;
            if (!CShared::Push(shared, [c, call, undo, shared]
                               {
                    SetLastError(ERROR_SUCCESS);
                    c->Result = call();
                    c->Err = GetLastError();
                    if (InterlockedCompareExchange(&c->State, 1, 0) != 0 && undo) // left alone
                    {
                        try
                        {
                            CShared::Push(shared, [c, undo]
                                          { undo(c->Result); });
                        }
                        catch (const std::bad_alloc&)
                        {
                        }
                    }
                    SetEvent(c->Done); }))
                c.reset();
        }
        catch (const std::bad_alloc&)
        {
            c.reset();
        }
        if (!c)
        {
            CDirect direct;
            return call();
        }
        bool ended;
        {
            CDirect direct;
            ended = WaitForSingleObject(c->Done, SAL_ANSWER_MOMENT) == WAIT_OBJECT_0 || scope->Wait(*scope, c->Done, scope->Param);
        }
        scope->GivenUp = scope->Shared->Progress.IsCancelled();
        if (!ended && InterlockedCompareExchange(&c->State, 2, 0) == 0)
        {
            scope->GivenUp = true;
            scope->CancelCalls();
            SetLastError(ERROR_CANCELLED);
            return failed;
        }
        const DWORD err = c->Err;
        const R result = c->Result;
        c.reset();
        SetLastError(err);
        return result;
    }

    // the same for a function of a path. FALSE = there is no scope (or no memory): the caller does it directly
    template <class R, class F>
    static bool Path(const R& failed, R* result, const char* path, F f, const std::function<void(R&)>& undo = nullptr)
    {
        if (Current == NULL || path == NULL)
            return false;
        DWORD err;
        try
        {
            const std::string own(path);
            const std::function<R()> call = [own, f]() -> R
            { return f(own.c_str()); };
            *result = Call<R>(failed, call, undo);
            err = GetLastError();
        }
        catch (const std::bad_alloc&)
        {
            return false;
        }
        SetLastError(err);
        return true;
    }

    // a clean-up: it is not dropped when the user has given up, but nobody waits for it then
    static bool Later(const char* path, BOOL (*f)(const char*))
    {
        if (!IsGivenUp())
            return false;
        try
        {
            const std::string own(path);
            return CShared::Push(Current->Shared, [own, f]
                                 { f(own.c_str()); });
        }
        catch (const std::bad_alloc&)
        {
            return true; // it stays
        }
    }
    static bool Later(const std::function<void()>& f)
    {
        if (!IsGivenUp())
            return false;
        try
        {
            return CShared::Push(Current->Shared, f);
        }
        catch (const std::bad_alloc&)
        {
            return true;
        }
    }

private:
    template <class R>
    struct CCall
    {
        R Result;
        DWORD Err = ERROR_SUCCESS;
        volatile LONG State = 0; // 1 = ended, 2 = left alone
        HANDLE Done = CreateEventW(NULL, TRUE, FALSE, NULL);

        CCall(const R& failed) : Result(failed)
        {
            if (Done == NULL)
                throw std::bad_alloc();
        }
        ~CCall() { CloseHandle(Done); }
        CCall(const CCall&) = delete;
        CCall& operator=(const CCall&) = delete;
    };

    struct CShared // of the object and its thread
    {
        CSalZoneProgress Progress;
        CRun Run = NULL;
        HANDLE Go = CreateEventW(NULL, FALSE, FALSE, NULL);
        volatile LONG End = 0;
        SRWLOCK Lock = SRWLOCK_INIT; // of what follows
        std::deque<std::function<void()>> Queue;
        bool Started = false;

        CShared()
        {
            if (Go == NULL)
                throw std::bad_alloc();
        }
        ~CShared() { CloseHandle(Go); }
        CShared(const CShared&) = delete;
        CShared& operator=(const CShared&) = delete;

        // FALSE = there is no thread
        static bool Push(const std::shared_ptr<CShared>& shared, const std::function<void()>& what)
        {
            AcquireSRWLockExclusive(&shared->Lock);
            bool ok = shared->Started;
            try
            {
                shared->Queue.push_back(what);
                if (!ok)
                {
                    std::unique_ptr<std::shared_ptr<CShared>> param(new std::shared_ptr<CShared>(shared));
                    const HANDLE thread = (HANDLE)_beginthreadex(NULL, 0, Thread, param.get(), 0, NULL);
                    ok = shared->Started = thread != NULL;
                    if (ok)
                    {
                        param.release();
                        CloseHandle(thread);
                    }
                    else
                        shared->Queue.pop_back();
                }
            }
            catch (const std::bad_alloc&)
            {
                ReleaseSRWLockExclusive(&shared->Lock);
                throw;
            }
            ReleaseSRWLockExclusive(&shared->Lock);
            SetEvent(shared->Go);
            return ok;
        }

        bool Pop(std::function<void()>& what)
        {
            AcquireSRWLockExclusive(&Lock);
            const bool ok = !Queue.empty();
            if (ok)
            {
                what.swap(Queue.front());
                Queue.pop_front();
            }
            ReleaseSRWLockExclusive(&Lock);
            return ok;
        }

        static unsigned __stdcall Thread(void* param)
        {
            const CRun run = (*(std::shared_ptr<CShared>*)param)->Run;
            if (run != NULL)
                run(Body, param);
            else
                Body(param);
            return 0;
        }

        static void Body(void* param)
        {
            const std::unique_ptr<std::shared_ptr<CShared>> holder((std::shared_ptr<CShared>*)param);
            CShared& me = **holder;
            std::optional<CSalZoneProgress::CThread> worker(std::in_place, me.Progress); // the calls can be ended
            while (true)
            {
                const bool last = ReadAcquire(&me.End) != 0; // before the queue is looked at: then nothing is added
                std::function<void()> what;
                while (me.Pop(what))
                {
                    if (me.Progress.IsCancelled())
                        worker.reset(); // what is done now is a clean-up
                    what();
                    what = nullptr;
                }
                if (last)
                    break;
                WaitForSingleObject(me.Go, INFINITE);
            }
        }
    };

    static inline thread_local CSalAnswering* Current = NULL;

    const CWait Wait;
    void* const Param;
    CSalAnswering* const Prev;
    std::shared_ptr<CShared> Shared;
    bool GivenUp = false;
    CFolderMade FolderMade;
};

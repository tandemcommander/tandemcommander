// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "regwork.h"
#include "dialogs.h"
#include "cfgdlg.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "zip.h"
#include "pack.h"
#include "arcmark.h"
#include "salzonerun.h"

//*****************************************************************************
//
// the Windows setting "Do not preserve zone information in file attachments"
//

static BOOL ReadSaveZoneInformation(HKEY root, DWORD* value)
{
    HKEY key;
    if (!OpenKeyAux(NULL, root, "Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Attachments", key))
        return FALSE;
    BOOL ok = GetValueAux(NULL, key, "SaveZoneInformation", REG_DWORD, value, sizeof(DWORD));
    CloseKeyAux(key);
    return ok;
}

// the mark for the files unpacked from the archive; empty when they get none
static void ReadArchiveMark(const char* archiveFileName, CSalZoneMark& mark)
{
    WCHAR* path = SalPathToWExtAlloc(archiveFileName);
    if (path == NULL)
        return; // no such file can be opened either
    mark.Read(path);
    free(path);
    if (mark.IsEmpty())
        return;
    DWORD machine = 0, user = 0;
    BOOL machineSet = ReadSaveZoneInformation(HKEY_LOCAL_MACHINE, &machine);
    BOOL userSet = ReadSaveZoneInformation(HKEY_CURRENT_USER, &user); // portable: system read
    if (SalZonePolicyDropsMark(machineSet != FALSE, machine, userSet != FALSE, user))
        mark.Clear();
}

//*****************************************************************************
//
// CArchiveMarkScope
//

struct CScope
{
    CSalZoneMark Mark;
    DWORD ThreadID;
    char* TargetDir;
    CScope* Prev;
    SRWLOCK Lock;        // of what follows
    char* CheckedDir;    // feature 557: this folder below 'TargetDir', with a backslash at its end, is on a disk that holds marks: not asked again
    int Failed;          // files without the mark
    char* FirstFailed;
    DWORD FirstErr;
};

// tells the user once per unpack that files have no mark
static void ReportNotMarked(HWND parent, int count, const char* first, DWORD err)
{
    CSalHeapString text;
    if (text.Printf(LoadStrU8(IDS_PACK_MARKFAILED), count, first != NULL ? first : "", GetErrorText(err)))
        SalMessageBox(parent, text.Get(), LoadStrU8(IDS_PACKERR_TITLE), MB_OK | MB_ICONEXCLAMATION);
}

static SRWLOCK ScopeLock = SRWLOCK_INIT; // plug-ins' worker threads create files as well
static CScope* TopScope = NULL;

CArchiveMarkScope::CArchiveMarkScope(const char* archiveFileName, const char* targetDir)
{
    Scope = new CScope;
    if (Scope == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    ReadArchiveMark(archiveFileName, Scope->Mark);
    Scope->ThreadID = GetCurrentThreadId();
    Scope->TargetDir = targetDir != NULL ? DupStr(targetDir) : NULL;
    InitializeSRWLock(&Scope->Lock);
    Scope->CheckedDir = Scope->FirstFailed = NULL;
    Scope->Failed = 0;
    AcquireSRWLockExclusive(&ScopeLock);
    Scope->Prev = TopScope;
    TopScope = Scope;
    ReleaseSRWLockExclusive(&ScopeLock);
}

CArchiveMarkScope::~CArchiveMarkScope()
{
    if (Scope == NULL)
        return;
    AcquireSRWLockExclusive(&ScopeLock);
    TopScope = Scope->Prev; // scopes are nested calls of one thread
    ReleaseSRWLockExclusive(&ScopeLock);
    // a file the plug-in has given up and deleted is not worth a message
    if (Scope->Failed > 0 && (Scope->Failed > 1 || Scope->FirstFailed == NULL || SalGetFileAttributes(Scope->FirstFailed) != INVALID_FILE_ATTRIBUTES))
        ReportNotMarked(PluginMsgBoxParent != NULL ? PluginMsgBoxParent : MainWindow->HWindow, Scope->Failed, Scope->FirstFailed, Scope->FirstErr);
    free(Scope->TargetDir);
    free(Scope->CheckedDir);
    free(Scope->FirstFailed);
    delete Scope;
}

// TRUE when 'fileName' is below the folder 'dir' (which may end with a backslash)
static BOOL IsBelowFolder(const char* fileName, const char* dir)
{
    int n = 0;
    return dir != NULL && SalPathHasPrefixOrdinalCI(fileName, dir, -1, &n) && n > 0 &&
           (fileName[n] == '\\' || fileName[n - 1] == '\\');
}

void CArchiveMarkScope::FileCreated(HANDLE file, const char* fileName)
{
    AcquireSRWLockShared(&ScopeLock);
    CScope* scope = TopScope;
    BOOL below = scope != NULL && !scope->Mark.IsEmpty() && IsBelowFolder(fileName, scope->TargetDir);
    if (scope != NULL && !scope->Mark.IsEmpty() && (scope->ThreadID == GetCurrentThreadId() || below))
    {
        // over a network every question takes time: the disk is asked once for the files of a folder
        const char* name = strrchr(fileName, '\\');
        size_t dirLen = name != NULL ? name + 1 - fileName : 0;
        BOOL checked = FALSE;
        if (below)
        {
            AcquireSRWLockShared(&scope->Lock);
            checked = scope->CheckedDir != NULL && strlen(scope->CheckedDir) == dirLen && strncmp(scope->CheckedDir, fileName, dirLen) == 0;
            ReleaseSRWLockShared(&scope->Lock);
        }
        WCHAR* path = SalPathToWExtAlloc(fileName);
        DWORD err = path != NULL ? SalZoneMarkFile(file, path, scope->Mark, false, checked != FALSE) : ERROR_NOT_ENOUGH_MEMORY;
        free(path);
        if (err == ERROR_SUCCESS && below && !checked)
        {
            char* dir = (char*)malloc(dirLen + 1);
            if (dir != NULL)
            {
                memcpy(dir, fileName, dirLen);
                dir[dirLen] = 0;
                AcquireSRWLockExclusive(&scope->Lock);
                free(scope->CheckedDir);
                scope->CheckedDir = dir;
                ReleaseSRWLockExclusive(&scope->Lock);
            }
        }
        if (err != ERROR_SUCCESS && err != ERROR_NOT_SUPPORTED)
        {
            TRACE_E("CArchiveMarkScope::FileCreated(): the Mark of the Web was not written to " << fileName << ": " << GetErrorText(err));
            AcquireSRWLockExclusive(&scope->Lock);
            if (scope->Failed++ == 0)
            {
                scope->FirstFailed = DupStr(fileName);
                scope->FirstErr = err;
            }
            ReleaseSRWLockExclusive(&scope->Lock);
        }
    }
    ReleaseSRWLockShared(&ScopeLock);
}

//*****************************************************************************
//
// CArchiveMarkRun
//

struct CMarkRunState
{
    CSalZoneRun Run;
    volatile LONG Refs;
    HANDLE Go;             // set: do the step, or end when there is none
    HANDLE Done;           // set: the step is done
    volatile LONG Step;    // 1 = prepare, 2 = finish, 3 = finish without the temporary folder, 0 = end
    volatile LONG End;     // no more steps come
    volatile LONG Dropped; // the thread removes the temporary folder

    CMarkRunState() : Refs(1), Go(NOHANDLES(CreateEventW(NULL, FALSE, FALSE, NULL))), Done(NOHANDLES(CreateEventW(NULL, TRUE, FALSE, NULL))), Step(0), End(0), Dropped(0) {}
    ~CMarkRunState()
    {
        if (Go != NULL)
            NOHANDLES(CloseHandle(Go));
        if (Done != NULL)
            NOHANDLES(CloseHandle(Done));
    }

    void Release()
    {
        if (InterlockedDecrement(&Refs) == 0)
            delete this;
    }

    void DoStep(LONG step)
    {
        CSalZoneProgress::CThread thread(Run.Progress);
        if (step == 1)
            Run.Prepare();
        else
            Run.Finish(step == 2);
    }
};

static volatile LONG MarkThreads = 0; // threads that have not ended

static unsigned MarkThreadBody(void* param)
{
    CALL_STACK_MESSAGE1("MarkThreadBody()");
    SetThreadNameInVCAndTrace("ArchiveMark");
    CMarkRunState* state = (CMarkRunState*)param;
    for (;;)
    {
        WaitForSingleObject(state->Go, INFINITE);
        LONG step = InterlockedExchange(&state->Step, 0);
        if (step == 0)
            break;
        state->DoStep(step);
        SetEvent(state->Done);
        if (ReadAcquire(&state->End)) // it was let go before it took the step: 'Go' was set only once for both
            break;
    }
    if (state->Dropped)
        state->Run.RemoveTemp();
    state->Release();
    return 0;
}

static unsigned MarkThreadEH(void* param)
{
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        return MarkThreadBody(param);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread ArchiveMark: calling ExitProcess(1).");
        TerminateProcess(GetCurrentProcess(), 1); // harder exit (this one still calls something)
        return 1;
    }
#endif // CALLSTK_DISABLE
}

static DWORD WINAPI MarkThread(void* param)
{
    DWORD ret;
    {
#ifndef CALLSTK_DISABLE
        CCallStack stack;
#endif // CALLSTK_DISABLE
        ret = MarkThreadEH(param);
    }
    InterlockedDecrement(&MarkThreads); // the last thing: the program can end now
    return ret;
}

static BOOL SetExactPath(std::wstring& out, const char* path)
{
    WCHAR* wide = SalPathToWExtAlloc(path);
    if (wide == NULL)
        return FALSE;
    BOOL ok = TRUE;
    try
    {
        out = wide;
    }
    catch (const std::bad_alloc&)
    {
        ok = FALSE;
    }
    free(wide);
    return ok;
}

CArchiveMarkRun::CArchiveMarkRun(HWND parent, const char* archiveFileName)
    : State(NULL), Parent(parent), Watching(FALSE), Stopped(FALSE), Finished(FALSE), Dropped(FALSE), Arrived(FALSE)
{
    CALL_STACK_MESSAGE2("CArchiveMarkRun(, %s)", archiveFileName);
    CMarkRunState* state = new CMarkRunState;
    if (state == NULL)
    {
        TRACE_E(LOW_MEMORY);
        ReportNotMarked(Parent != NULL ? Parent : MainWindow->HWindow, 1, archiveFileName, ERROR_NOT_ENOUGH_MEMORY);
        return;
    }
    ReadArchiveMark(archiveFileName, state->Run.Mark);
    if (!state->Run.Mark.IsEmpty())
    {
        // the thread waits for the steps; it has to live through both of them: the system ends the calls of a thread with it
        if (SetExactPath(state->Run.Archive, archiveFileName) && state->Go != NULL && state->Done != NULL)
        {
            InterlockedIncrement(&state->Refs);
            InterlockedIncrement(&MarkThreads);
            DWORD id;
            HANDLE thread = HANDLES(CreateThread(NULL, 0, MarkThread, state, 0, &id));
            if (thread != NULL)
            {
                HANDLES(CloseHandle(thread));
                State = state;
                return;
            }
            InterlockedDecrement(&MarkThreads);
            InterlockedDecrement(&state->Refs);
        }
        TRACE_E("CArchiveMarkRun: no thread or no memory, the files will not get the mark");
        ReportNotMarked(Parent != NULL ? Parent : MainWindow->HWindow, 1, archiveFileName, ERROR_NOT_ENOUGH_MEMORY);
    }
    state->Release();
}

CArchiveMarkRun::~CArchiveMarkRun()
{
    CALL_STACK_MESSAGE1("CArchiveMarkRun::~CArchiveMarkRun()");
    if (State == NULL)
        return;
    HWND parent = Parent != NULL ? Parent : MainWindow->HWindow;
    CSalZoneProgress& progress = State->Run.Progress;
    InterlockedExchange(&State->End, 1);
    SetEvent(State->Go); // no step: the thread ends, one that was left as soon as it can
    if (Stopped && ReadAcquire(&State->Run.Elsewhere) != 0) // else no file without the mark is left
    {
        CSalHeapString text;
        if (text.Printf(LoadStrU8(IDS_PACK_MARKSTOPPED), progress.GetMarked()))
            SalMessageBox(parent, text.Get(), LoadStrU8(IDS_PACKERR_TITLE), MB_OK | MB_ICONEXCLAMATION);
    }
    else if (Finished && !Stopped && progress.GetFailed() > 0 && (Watching || Arrived))
    {
        char* name = NULL;
        DWORD err = ERROR_SUCCESS;
        try
        {
            std::wstring first;
            err = progress.GetFirst(&first);
            // the temporary folder is gone: what is told is where the file is below the target
            std::wstring temp = SalZoneWithSlash(State->Run.TempFolder);
            if (HasTempFolder() && first.size() > temp.size() && first.compare(0, temp.size(), temp) == 0)
                first.erase(0, temp.size());
            name = SalWToU8Alloc(SalZonePlainPath(State->Run.GetShown(first)).c_str());
        }
        catch (const std::bad_alloc&)
        {
            TRACE_E(LOW_MEMORY); // the message says it without the name
        }
        ReportNotMarked(parent, progress.GetFailed(), name, err);
        free(name);
    }
    State->Release();
}

void CArchiveMarkRun::SetTempFolder(const char* dir)
{
    if (State != NULL && !SetExactPath(State->Run.TempFolder, dir))
    {
        TRACE_E(LOW_MEMORY);
        State->Run.Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, L""); // it is said at the end
    }
}

void CArchiveMarkRun::SetCommand(const char* cmdLine, const char* workDir)
{
    if (State == NULL)
        return;
    WCHAR* command = SalU8ToWAlloc(cmdLine);
    BOOL ok = command != NULL && SetExactPath(State->Run.WorkDir, workDir);
    try
    {
        if (ok)
        {
            State->Run.Command = command;
            State->Run.Target = State->Run.WorkDir;
        }
    }
    catch (const std::bad_alloc&)
    {
        ok = FALSE;
    }
    free(command);
    if (!ok)
    {
        TRACE_E(LOW_MEMORY);
        State->Run.Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, L"");
    }
    Watching = TRUE;
}

BOOL CArchiveMarkRun::IsNeeded() const { return State != NULL; }

BOOL CArchiveMarkRun::HasTempFolder() const { return State != NULL && !State->Run.TempFolder.empty(); }

HANDLE CArchiveMarkRun::BeginPrepare()
{
    ResetEvent(State->Done);
    InterlockedExchange(&State->Step, 1);
    SetEvent(State->Go);
    return State->Done;
}

HANDLE CArchiveMarkRun::BeginFinish(BOOL keepTemp)
{
    ResetEvent(State->Done);
    InterlockedExchange(&State->Step, keepTemp ? 2 : 3);
    SetEvent(State->Go);
    Finished = TRUE;
    return State->Done;
}

void CArchiveMarkRun::Cancel()
{
    if (Finished)
        Stopped = TRUE;
    State->Run.Progress.Cancel();
}

LONG CArchiveMarkRun::GetSteps() const { return State->Run.Progress.GetSteps(); }

void CArchiveMarkRun::Leave()
{
    TRACE_I("CArchiveMarkRun::Leave(): the thread does not answer");
    // it ends after the step it is in, when this object is gone: what is still said to it (DropTempFolder) is said before that
}

void CArchiveMarkRun::DropTempFolder()
{
    if (!HasTempFolder() || Dropped)
        return;
    Dropped = TRUE;
    InterlockedExchange(&State->Dropped, 1);
}

void WaitForArchiveMarkRuns()
{
    // a temporary folder of an unpack that was cancelled is in the user's folder: its removal is not cut short while it goes on; 5 seconds without a
    // step are a server that does not answer
    LONG steps = CSalZoneProgress::GetAllSteps();
    for (int i = 0; i < 50 && ReadAcquire(&MarkThreads) > 0; i++)
    {
        Sleep(100);
        LONG now = CSalZoneProgress::GetAllSteps();
        if (now != steps)
        {
            steps = now;
            i = 0;
        }
    }
}

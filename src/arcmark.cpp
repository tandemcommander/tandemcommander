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
    SRWLOCK Lock;     // of what follows
    char* CheckedDir; // feature 557: this folder below 'TargetDir', with a backslash at its end, is on a disk that holds marks: not asked again
    int Failed;       // files without the mark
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

// orders for the thread; it does those it finds in this order
#define MARKRUN_PREPARE 1
#define MARKRUN_LIST 2   // the temporary folder is thrown away: what is in it is found out
#define MARKRUN_FINISH 4 // the target only
#define MARKRUN_FINISH_TEMP 8
#define MARKRUN_REMOVE 16
#define MARKRUN_END 32

struct CMarkRunState
{
    CSalZoneRun Run;
    char* Archive;
    std::wstring ListFile; // to be deleted with the temporary folder
    HANDLE Process;        // the program that unpacks, and its job
    HANDLE Job;
    HANDLE Mover; // feature 559: a thread that can still move files out of the temporary folder
    volatile LONG Refs;
    volatile LONG Orders;
    HANDLE Go;      // set: there are orders
    HANDLE Done;    // set: prepared, finished
    HANDLE Removed; // set: the temporary folder is gone

    CMarkRunState() : Archive(NULL), Process(NULL), Job(NULL), Mover(NULL), Refs(1), Orders(0), Go(NOHANDLES(CreateEventW(NULL, FALSE, FALSE, NULL))),
                      Done(NOHANDLES(CreateEventW(NULL, TRUE, FALSE, NULL))), Removed(NOHANDLES(CreateEventW(NULL, TRUE, FALSE, NULL))) {}
    ~CMarkRunState()
    {
        free(Archive);
        for (HANDLE h : {Process, Job, Mover, Go, Done, Removed})
        {
            if (h != NULL)
                NOHANDLES(CloseHandle(h));
        }
    }

    void Release()
    {
        if (InterlockedDecrement(&Refs) == 0)
            delete this;
    }

    void Order(LONG what)
    {
        InterlockedOr(&Orders, what);
        SetEvent(Go);
    }

    // the program or something it has started has not ended yet
    BOOL IsRunning()
    {
        JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info;
        const BOOL runs = Process != NULL && WaitForSingleObject(Process, 0) == WAIT_TIMEOUT ||
                          Job != NULL && QueryInformationJobObject(Job, JobObjectBasicAccountingInformation, &info, sizeof(info), NULL) && info.ActiveProcesses != 0;
        Run.TempSeen(runs != FALSE);
        return runs;
    }

    // the processes of the program that have not ended yet; not enough memory: none
    std::vector<DWORD> GetRunning()
    {
        std::vector<DWORD> running;
        struct
        {
            JOBOBJECT_BASIC_PROCESS_ID_LIST List;
            ULONG_PTR More[255];
        } ids = {0};
        try
        {
            if (!IsRunning())
                return running;
            if (Process != NULL)
                running.push_back(GetProcessId(Process));
            if (Job != NULL && (QueryInformationJobObject(Job, JobObjectBasicProcessIdList, &ids, sizeof(ids), NULL) || GetLastError() == ERROR_MORE_DATA))
            {
                for (DWORD i = 0; i < ids.List.NumberOfProcessIdsInList; i++)
                    running.push_back((DWORD)ids.List.ProcessIdList[i]);
            }
        }
        catch (const std::bad_alloc&)
        {
            running.clear();
        }
        return running;
    }

    // the program and all it has started were told to end: until then they can write files and hold them. FALSE = they have not ended
    BOOL WaitForEnd(CSalZoneProgress& progress, DWORD longest)
    {
        const ULONGLONG start = GetTickCount64();
        while (!progress.IsCancelled() && GetTickCount64() - start < longest)
        {
            if (!IsRunning())
                return TRUE;
            if (Process == NULL || WaitForSingleObject(Process, 50) != WAIT_TIMEOUT)
                Sleep(10);
        }
        return FALSE;
    }

    // FALSE = the end
    BOOL Do(LONG orders)
    {
        if (orders & MARKRUN_LIST)
        {
            Run.NoteTemp(Run.Removal, GetRunning());
            if (WaitForEnd(Run.Removal, 10000)) // else when it is removed
                Run.ListTemp();
        }
        if (orders & (MARKRUN_PREPARE | MARKRUN_FINISH | MARKRUN_FINISH_TEMP))
        {
            CSalZoneProgress::CThread thread(Run.Progress); // Cancel ends its calls
            if (orders & MARKRUN_PREPARE)
            {
                ReadArchiveMark(Archive, Run.Mark); // now: the program can delete the archive
                Run.Prepare();
            }
            if (orders & (MARKRUN_FINISH | MARKRUN_FINISH_TEMP))
            {
                WaitForEnd(Run.Progress, 10000);
                Run.Finish((orders & MARKRUN_FINISH_TEMP) != 0);
            }
        }
        if (orders & (MARKRUN_PREPARE | MARKRUN_FINISH | MARKRUN_FINISH_TEMP))
            SetEvent(Done);
        if (orders & MARKRUN_REMOVE)
        {
            WaitForEnd(Run.Removal, 300000);
            if (!ListFile.empty())
                DeleteFileW(ListFile.c_str());
            // a folder that is being moved is not emptied: a part of it would come to the target
            while (Mover != NULL && !Run.Removal.IsCancelled() && ReadAcquire(&CSalZoneRun::NoMoreTries) == 0 && WaitForSingleObject(Mover, 50) == WAIT_TIMEOUT)
                ;
            if (Mover == NULL || WaitForSingleObject(Mover, 0) == WAIT_OBJECT_0)
                Run.RemoveTemp();
            SetEvent(Removed);
        }
        return (orders & MARKRUN_END) == 0;
    }
};

static volatile LONG MarkThreads = 0; // threads that have not ended

typedef std::shared_ptr<void> CSharedHandle;

// the folders made for the target of one unpack
struct CNewFolders
{
    CSalZoneMadeFolders Made;
    CSharedHandle TempRemoved; // set: the temporary folder of the unpack is gone; NULL = there was none
    CSalZoneProgress Progress;
    volatile LONG State; // 0 = they wait for the temporary folder, 1 = they are being removed, 2 = they stay
    HANDLE Done;

    CNewFolders() : State(0), Done(NOHANDLES(CreateEventW(NULL, TRUE, FALSE, NULL))) {}
    ~CNewFolders()
    {
        if (Done != NULL)
            NOHANDLES(CloseHandle(Done));
    }
    CNewFolders(const CNewFolders&) = delete;
    CNewFolders& operator=(const CNewFolders&) = delete;

    void Do()
    {
        while (TempRemoved != NULL && ReadAcquire(&State) == 0 && WaitForSingleObject(TempRemoved.get(), 50) == WAIT_TIMEOUT)
            ;
        CSalZoneProgress::CThread thread(Progress); // Stop ends its calls
        if (InterlockedCompareExchange(&State, 1, 0) == 0)
            Made.Remove(Progress);
        SetEvent(Done);
    }

    void Stop()
    {
        if (InterlockedCompareExchange(&State, 2, 0) != 1)
            return;
        Progress.Cancel();
        WaitForSingleObject(Done, 200); // it does not begin another one
    }
};

typedef std::shared_ptr<CNewFolders> CNewFoldersPtr;

struct CMarkThreadParam // one of them
{
    CMarkRunState* Run;
    CNewFoldersPtr NewFolders;
};

static unsigned MarkThreadBody(void* param)
{
    CALL_STACK_MESSAGE1("MarkThreadBody()");
    SetThreadNameInVCAndTrace("ArchiveMark");
    std::unique_ptr<CMarkThreadParam> p((CMarkThreadParam*)param);
    if (p->Run != NULL)
    {
        CMarkRunState* state = p->Run;
        do
            WaitForSingleObject(state->Go, INFINITE);
        while (state->Do(InterlockedExchange(&state->Orders, 0)));
        state->Release();
        return 0;
    }
    p->NewFolders->Do();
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

static BOOL StartMarkThread(CMarkRunState* run, const CNewFoldersPtr& newFolders)
{
    CMarkThreadParam* param = new CMarkThreadParam;
    if (param == NULL)
        return FALSE;
    param->Run = run;
    param->NewFolders = newFolders;
    InterlockedIncrement(&MarkThreads);
    DWORD id;
    HANDLE thread = HANDLES(CreateThread(NULL, 0, MarkThread, param, 0, &id));
    if (thread == NULL)
    {
        InterlockedDecrement(&MarkThreads);
        delete param;
        return FALSE;
    }
    HANDLES(CloseHandle(thread));
    return TRUE;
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
    : State(NULL), Parent(parent), Stopped(FALSE), Finished(FALSE), Arrived(FALSE)
{
    CALL_STACK_MESSAGE2("CArchiveMarkRun(, %s)", archiveFileName);
    CMarkRunState* state = new CMarkRunState;
    if (state != NULL && (state->Archive = DupStr(archiveFileName)) != NULL && SetExactPath(state->Run.Archive, archiveFileName) &&
        state->Go != NULL && state->Done != NULL && state->Removed != NULL)
    {
        // the thread has to live through all the steps: the system ends the calls of a thread with it
        InterlockedIncrement(&state->Refs);
        if (StartMarkThread(state, CNewFoldersPtr()))
        {
            State = state;
            return;
        }
        InterlockedDecrement(&state->Refs);
    }
    TRACE_E("CArchiveMarkRun: no thread or no memory, the files will not get the mark");
    if (state != NULL)
        state->Release();
    CSalZoneMark mark;
    ReadArchiveMark(archiveFileName, mark);
    if (!mark.IsEmpty())
        ReportNotMarked(Parent != NULL ? Parent : MainWindow->HWindow, 1, archiveFileName, ERROR_NOT_ENOUGH_MEMORY);
}

CArchiveMarkRun::~CArchiveMarkRun()
{
    CALL_STACK_MESSAGE1("CArchiveMarkRun::~CArchiveMarkRun()");
    if (State == NULL)
        return;
    HWND parent = Parent != NULL ? Parent : MainWindow->HWindow;
    CSalZoneProgress& progress = State->Run.Progress;
    State->Order(MARKRUN_END);                               // after what it has been told to do
    if (Stopped && ReadAcquire(&State->Run.Unfinished) != 0) // else no file without the mark is left
    {
        CSalHeapString text;
        if (text.Printf(LoadStrU8(IDS_PACK_MARKSTOPPED), progress.GetMarked()))
            SalMessageBox(parent, text.Get(), LoadStrU8(IDS_PACKERR_TITLE), MB_OK | MB_ICONEXCLAMATION);
    }
    else if (Finished && !Stopped && progress.GetFailed() > 0 && (IsWatching() || Arrived))
    {
        char* name = NULL;
        DWORD err = ERROR_SUCCESS;
        try
        {
            std::wstring first;
            err = progress.GetFirst(&first);
            // the temporary folder is gone: what is told is where the file is below the target
            std::wstring temp = SalZoneWithSlash(State->Run.TempFolder);
            if (first.size() > temp.size() && first.compare(0, temp.size(), temp) == 0)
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

void CArchiveMarkRun::SetTempFolder(const char* dir, BOOL used)
{
    if (State == NULL)
        return;
    State->Run.UsesTemp = used != FALSE;
    if (!SetExactPath(State->Run.TempFolder, dir))
    {
        TRACE_E(LOW_MEMORY);
        State->Run.TempFolder.clear();
        State->Run.Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, L""); // it is said at the end
    }
}

void CArchiveMarkRun::SetTarget(const char* dir)
{
    if (State != NULL && !SetExactPath(State->Run.Target, dir))
    {
        TRACE_E(LOW_MEMORY);
        State->Run.Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, L"");
    }
}

void CArchiveMarkRun::SetProcess(HANDLE process, HANDLE job)
{
    HANDLE own = GetCurrentProcess();
    if (!NOHANDLES(DuplicateHandle(own, process, own, &State->Process, 0, FALSE, DUPLICATE_SAME_ACCESS)))
        State->Process = NULL;
    if (job != NULL && !NOHANDLES(DuplicateHandle(own, job, own, &State->Job, 0, FALSE, DUPLICATE_SAME_ACCESS)))
        State->Job = NULL;
}

HANDLE CArchiveMarkRun::BeginPrepare()
{
    State->Order(MARKRUN_PREPARE);
    return State->Done;
}

HANDLE CArchiveMarkRun::BeginFinish(BOOL keepTemp)
{
    Finished = TRUE;
    ResetEvent(State->Done);
    State->Order(keepTemp ? MARKRUN_FINISH_TEMP : MARKRUN_FINISH);
    return State->Done;
}

void CArchiveMarkRun::ProgramEnded(BOOL keepTemp)
{
    State->Run.TempEnded(); // whenever the folder is listed, what came later is not of the program
    if (!keepTemp)          // else BeginFinish notes it
        State->Order(MARKRUN_LIST);
}

void CArchiveMarkRun::Cancel()
{
    if (Finished)
        Stopped = TRUE;
    State->Run.Progress.Cancel();
}

LONG CArchiveMarkRun::GetSteps() const { return State->Run.Progress.GetSteps(); }

BOOL CArchiveMarkRun::IsNeeded() const { return !State->Run.Mark.IsEmpty(); }

BOOL CArchiveMarkRun::IsWatching() const { return !State->Run.Target.empty(); }

BOOL CArchiveMarkRun::IsTempUsed() const { return State->Run.UsesTemp; }

// of the main thread
static CNewFoldersPtr NewFolders;    // of the unpack that runs now
static CNewFoldersPtr OldNewFolders; // of the one that has failed before: its thread can still work

void CArchiveMarkRun::SetMover(HANDLE worker)
{
    if (State != NULL && State->Mover == NULL)
        State->Mover = worker;
    else
        NOHANDLES(CloseHandle(worker));
}

BOOL CArchiveMarkRun::RemoveTempFolder(const char* listFile)
{
    if (State == NULL || State->Run.TempFolder.empty())
        return FALSE;
    if (listFile != NULL && !SetExactPath(State->ListFile, listFile))
        State->ListFile.clear();
    HANDLE removed;
    if (NewFolders != NULL && NOHANDLES(DuplicateHandle(GetCurrentProcess(), State->Removed, GetCurrentProcess(), &removed, 0, FALSE, DUPLICATE_SAME_ACCESS)))
    {
        try
        {
            NewFolders->TempRemoved = CSharedHandle(removed, [](void* h) // closed also when this fails
                                                    { NOHANDLES(CloseHandle(h)); });
        }
        catch (const std::bad_alloc&)
        {
            TRACE_E(LOW_MEMORY); // a new folder with this one in it stays
        }
    }
    State->Order(MARKRUN_REMOVE);
    WaitForSingleObject(State->Removed, 250); // the panel is read again next
    return TRUE;
}

void BeginNewUnpackFolders()
{
    CALL_STACK_MESSAGE1("BeginNewUnpackFolders()");
    if (OldNewFolders != NULL)
        OldNewFolders->Stop(); // it must not delete one that is needed now
    OldNewFolders.reset();
    try
    {
        NewFolders = std::make_shared<CNewFolders>();
    }
    catch (const std::bad_alloc&)
    {
        TRACE_E(LOW_MEMORY); // the folders of an unpack that fails stay
        NewFolders.reset();
    }
}

std::function<void(const WCHAR*)> NewUnpackFolderMade()
{
    if (NewFolders == NULL)
        return NULL;
    const CNewFoldersPtr folders = NewFolders;
    return [folders](const WCHAR* path)
    { folders->Made.Add(path); };
}

void RemoveNewUnpackFolders()
{
    CALL_STACK_MESSAGE1("RemoveNewUnpackFolders()");
    if (NewFolders == NULL || NewFolders->Made.IsEmpty() || NewFolders->Done == NULL)
        return;
    OldNewFolders.swap(NewFolders);
    NewFolders.reset();
    if (!StartMarkThread(NULL, OldNewFolders))
        TRACE_E("RemoveNewUnpackFolders: no thread or no memory, the new folders stay");
    else if (OldNewFolders->TempRemoved == NULL || WaitForSingleObject(OldNewFolders->TempRemoved.get(), 0) == WAIT_OBJECT_0)
        WaitForSingleObject(OldNewFolders->Done, 200); // the panel is read again next
}

void WaitForArchiveMarkRuns()
{
    // a temporary folder of an unpack that was cancelled is in the user's folder: its removal is not cut short while it goes on; 5 seconds without a
    // step are a server that does not answer
    InterlockedExchange(&CSalZoneRun::NoMoreTries, 1); // what somebody else holds stays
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
    NewFolders.reset(); // the threads hold what they need
    OldNewFolders.reset();
}

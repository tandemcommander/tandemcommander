// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "mainwnd.h"
#include "tasklist.h"
#include "plugins.h"
extern "C"
{
#include "shexreg.h"
}
#include "salshlib.h"
#include "salipcobj.h" // feature 495
#include "common/sallonglimits.h" // feature 524

#pragma warning(disable : 4074)
#pragma init_seg(compiler) // inicializaci provedeme co nejdrive

#define NOHANDLES(function) function // obrana proti zanaseni maker HANDLES do zdrojaku pomoci CheckHnd

CTaskList TaskList;

BOOL FirstInstance_3_or_later = FALSE;

// process list je sdileny skrz vsechny salamander v lokani session
// od AS 3.0 menime pojeti "Break" udalosti - vyvola v cili exception, takze mame "plnotucny" bug report, ale zaroven tim cil konci
// proto menim nasledujici konstanty "AltapSalamander*" -> "AltapSalamander3*", abychom byli oddeleni od starsich verzi

// POZOR: pri zmene je potreba upravit salbreak.exe, proste posli mi prosim info ... dik, Petr

const char* AS_PROCESSLIST_NAME = "TandemCommander01ProcessList";                               // sdilena pamet CProcessList
const char* AS_PROCESSLIST_MUTEX_NAME = "TandemCommander01ProcessListMutex";                    // synchronizace pro pristup do sdilene pameti
const char* AS_PROCESSLIST_EVENT_NAME = "TandemCommander01ProcessListEvent";                    // odpaleni udalosti (co se ma delat je ulozeno ve sdilene pameti)
const char* AS_PROCESSLIST_EVENT_PROCESSED_NAME = "TandemCommander01ProcessListEventProcessed"; // odpalena udalost byla zpracovana

const char* FIRST_SALAMANDER_MUTEX_NAME = "TandemCommanderFirstInstance";     // zavedeno od AS 2.52 beta 1
const char* LOADSAVE_REGISTRY_MUTEX_NAME = "TandemCommanderLoadSaveRegistry"; // zavedeno od AS 2.52 beta 1

CRITICAL_SECTION CommandLineParamsCS;
CCommandLineParams CommandLineParams;
CCommandLinePanelPaths CommandLinePanelPaths;
HANDLE CommandLineParamsProcessed;

// feature 524: reads the long -L/-R/-A paths of a hand-over from the requester's unnamed mapping
// (contracts/command-line-handover.md): duplicated from the requester, mapped read-only, copied to
// private memory before it is checked; FALSE on any failure (the paths are then dropped - never cut)
static BOOL ReceiveLongCmdLinePaths(const CCommandLineParams& params, CCommandLinePanelPaths& out)
{
    out.Clear();
    DWORD size = params.LongPathsSize;
    if (params.LongPathsPID == 0 || size < 3 || size > SAL_LONGPATHS_MAX_BYTES)
        return FALSE;
    HANDLE requester = OpenProcess(PROCESS_DUP_HANDLE, FALSE, params.LongPathsPID);
    if (requester == NULL)
        return FALSE;
    HANDLE mapping = NULL;
    BOOL dup = DuplicateHandle(requester, (HANDLE)(ULONG_PTR)params.LongPathsMapping, GetCurrentProcess(),
                               &mapping, FILE_MAP_READ, FALSE, 0);
    CloseHandle(requester);
    if (!dup || mapping == NULL)
        return FALSE;
    BOOL ok = FALSE;
    const char* view = (const char*)MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, size);
    if (view != NULL)
    {
        char* copy = SalIpcViewTrusted(view, size) ? (char*)malloc(size) : NULL;
        if (copy != NULL)
        {
            memcpy(copy, view, size); // the requester cannot change what is checked below
            const char* parts[3];
            if (SalLongPathsBlockParse(copy, size, parts))
            {
                ok = TRUE;
                char** dest[3] = {&out.Left, &out.Right, &out.Active};
                for (int i = 0; i < 3 && ok; i++)
                {
                    if (parts[i][0] != 0)
                    {
                        *dest[i] = DupStr(parts[i]);
                        if (*dest[i] == NULL)
                            ok = FALSE; // low memory
                    }
                }
                if (!ok)
                    out.Clear();
            }
            free(copy);
        }
        UnmapViewOfFile(view);
    }
    CloseHandle(mapping);
    return ok;
}

// handle hlavniho okna (neni dobre z control threadu pristupovat na MainWindow, ktere se nam muze pod rukama nastavit na NULL)
HWND HSafeMainWindow = NULL;

void RaiseBreakException()
{
#ifndef CALLSTK_DISABLE
    CCallStack stack;
#endif                                                   // CALLSTK_DISABLE
    RaiseException(OPENSAL_EXCEPTION_BREAK, 0, 0, NULL); // nase vlastni "break" exception
                                                         // sem uz se kod nedostane
}

//
// ****************************************************************************
// CTaskList
//

DWORD WINAPI FControlThread(void* param)
{
    // toto vlakno neni volane s nasim CCallStack - narazil jsem pri leaknutem handlu, ze mi pri pokusu o jeho
    // vypis (pri ukonceni Salamandera) padal Salam

    CTaskList* tasklist = (CTaskList*)param;

    SetThreadNameInVC("ControlThread");

    DWORD lastTodoUID = 0;

    DWORD ourPID = GetCurrentProcessId();

    BOOL loop = TRUE;
    while (loop)
    {
        // feature 495: the wait set is built on every round - the process list's event only when the
        // list is in use, the copy-hook paste event only once InitSalShLib created it (the shell
        // extension is registered); RearmEvent wakes the thread to take a new paste event in
        enum
        {
            ctTerminate,
            ctRearm,
            ctList,
            ctPaste
        };
        HANDLE arr[4];
        int kinds[4];
        int n = 0;
        arr[n] = tasklist->TerminateEvent;
        kinds[n++] = ctTerminate;
        arr[n] = tasklist->RearmEvent;
        kinds[n++] = ctRearm;
        if (tasklist->OK && tasklist->Event != NULL)
        {
            arr[n] = tasklist->Event;
            kinds[n++] = ctList;
        }
        HANDLE pasteEvent = SalShExtDoPasteEvent;
        if (pasteEvent != NULL)
        {
            arr[n] = pasteEvent;
            kinds[n++] = ctPaste;
        }
        DWORD waitRet = WaitForMultipleObjects(n, arr, FALSE, INFINITE);
        int kind = waitRet < WAIT_OBJECT_0 + (DWORD)n ? kinds[waitRet - WAIT_OBJECT_0] : -1;
        switch (kind)
        {
        case ctTerminate:
        {
            loop = FALSE;
            break;
        }

        case ctRearm: // a new wait set (SalShExtDoPasteEvent appeared)
            break;

        case ctList: // tasklist->Event
        {
            // zabereme ProcessList
            waitRet = WaitForSingleObject(tasklist->FMOMutex, TASKLIST_TODO_TIMEOUT);
            if (waitRet == WAIT_FAILED)
                Sleep(50); // abychom nezrali CPU
            if (waitRet == WAIT_FAILED || waitRet == WAIT_TIMEOUT)
                break;

            // ochrana proti cykleni po provedeni commandu
            if (tasklist->ProcessList->TodoUID <= lastTodoUID)
            {
                // uvolnime ProcessList
                ReleaseMutex(tasklist->FMOMutex);
                Sleep(50); // dame prilezitost dalsim procesum
                break;
            }
            else
                lastTodoUID = tasklist->ProcessList->TodoUID;

            // mame zabrany ProcessList
            DWORD pid = tasklist->ProcessList->PID;
            if (pid != ourPID) // pokud se udalost netyka nas
            {
                // uvolnime ProcessList
                ReleaseMutex(tasklist->FMOMutex);
                Sleep(50); // dame prilezitost dalsim procesum
                break;
            }

            // nyni jiz bezime v procesu, ktery mel zpravu obdrzet; zaroven jsme ve vedlejsim vlakne, takze
            // pripadnou komunikaci s hlavnim vlaknem je treba resit dalsi synchronizaci

            // resetneme Event, protoze ted uz vime, ze patril nam a je zbytecne nechat bezet control thready ostatnich procesu
            ResetEvent(tasklist->Event);

            // overime z timestampu, zda jsme jiz neprosvihli dobu, kterou jsme meli k dispozici pro odbaveni prikazu
            DWORD tickCount = GetTickCount();
            if (tickCount - tasklist->ProcessList->TodoTimestamp >= TASKLIST_TODO_TIMEOUT)
            {
                // TIMEOUT
                // uvolnime ProcessList
                ReleaseMutex(tasklist->FMOMutex);
                break;
            }

            // poridime si kopii zabraneho ProcessList
            CProcessList processList;
            // feature 524: the LongPaths* fields only when the view holds them (else they stay zero)
            memcpy(&processList, tasklist->ProcessList,
                   tasklist->LongFieldsUsable ? sizeof(CProcessList) : TL_PROCESSLIST_SIZE_BEFORE_524);
            // a uvolnime sdilenou pamet
            ReleaseMutex(tasklist->FMOMutex);
            // feature 495: the command is carried out from this copy; its texts end inside their fields
            SalIpcForceNul(processList.CommandLineParams.LeftPath, sizeof(processList.CommandLineParams.LeftPath));
            SalIpcForceNul(processList.CommandLineParams.RightPath, sizeof(processList.CommandLineParams.RightPath));
            SalIpcForceNul(processList.CommandLineParams.ActivePath, sizeof(processList.CommandLineParams.ActivePath));
            SalIpcForceNul(processList.CommandLineParams.TitlePrefix, sizeof(processList.CommandLineParams.TitlePrefix));

            switch (processList.Todo)
            {
            case TASKLIST_TODO_HIGHLIGHT:
            {
                SetEvent(tasklist->EventProcessed); // zprava pro proces-zadavatele: mame hotovo
                if (HSafeMainWindow != NULL)
                    PostMessage(HSafeMainWindow, WM_USER_FLASHWINDOW, 0, 0);
                break;
            }

            case TASKLIST_TODO_BREAK:
            {
                SetEvent(tasklist->EventProcessed); // zprava pro proces-zadavatele: mame hotovo

                RaiseBreakException();
                // sem uz se kod nedostane

                break;
            }

            case TASKLIST_TODO_TERMINATE:
            {
                SetEvent(tasklist->EventProcessed); // zprava pro proces-zadavatele: mame hotovo

                HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
                if (h != NULL)
                {
                    TerminateProcess(h, 666);
                    CloseHandle(h);
                }
                break;
            }

            case TASKLIST_TODO_ACTIVATE:
            {
                // feature 524: the long paths are read while the requester still waits (it keeps its
                // mapping open until "processed"); when they cannot be read the request is not taken
                // and not answered - the requester's wait ends without "processed" and it starts its
                // own window with the paths whole (never this window with the paths silently left out)
                CCommandLinePanelPaths longPaths;
                if (processList.CommandLineParams.Version == TL_CMDLINE_PARAMS_VERSION_LONGPATHS &&
                    processList.CommandLineParams.LongPathsPID != 0)
                {
                    if (!ReceiveLongCmdLinePaths(processList.CommandLineParams, longPaths))
                    {
                        TRACE_E("FControlThread: the long -L/-R/-A paths of the request could not be read");
                        break;
                    }
                }

                // nakopirujeme ProcessList do globalni promenne CommandLineParams,
                // kterou monitoruje hlavni thread pri vstupu od idle;
                NOHANDLES(EnterCriticalSection(&CommandLineParamsCS));
                memcpy(&CommandLineParams, &processList.CommandLineParams, sizeof(CCommandLineParams));
                CommandLinePanelPaths.Swap(longPaths); // the previous request's paths are freed with 'longPaths'
                ResetEvent(CommandLineParamsProcessed);
                NOHANDLES(LeaveCriticalSection(&CommandLineParamsCS));

                // pro pripad, ze je hlavni thread v IDLE do nej strcime a vnutime mu kontrolu CommandLineParams::RequestUID
                // pokud v IDLE neni, neco prave resi a zpravu odbavi ve chvili, kdy do IDLE vstoupi (pokud se dockame)
                if (HSafeMainWindow != NULL)
                    PostMessage(HSafeMainWindow, WM_USER_WAKEUP_FROM_IDLE, 0, 0);

                // pockame 5 vterin, zda se hlavni thread ozve (zatim nevstoupime do kriticke sekce, aby tam mohl on)
                WaitForSingleObject(CommandLineParamsProcessed, TASKLIST_TODO_TIMEOUT);

                // nyni jiz do kriticke sekce muzeme vstoupit
                NOHANDLES(EnterCriticalSection(&CommandLineParamsCS));
                CommandLineParams.RequestUID = 0;                             // zakazeme hlavnimu threadu pripadne dalsi akce
                waitRet = WaitForSingleObject(CommandLineParamsProcessed, 0); // preptame se, jak vypada aktualni stav eventu
                if (waitRet == WAIT_OBJECT_0)
                    SetEvent(tasklist->EventProcessed); // zprava pro proces-zadavatele: mame hotovo
                NOHANDLES(LeaveCriticalSection(&CommandLineParamsCS));
                break;
            }

            default:
            {
                TRACE_E("FControlThread: unknown todo=" << processList.Todo);
                break;
            }
            }
            break;
        }

        case ctPaste: // SalShExtDoPasteEvent
        {
            BOOL sleep = TRUE;
            if (SalShExtSharedMemMutex != NULL && SalShExtLockSharedMem()) // feature 495: bounded wait
            {
                if (HSafeMainWindow != NULL && SalShExtSharedMemView != NULL &&
                    SalShExtSharedMemView->SalamanderMainWnd == (UINT64)(DWORD_PTR)HSafeMainWindow)
                {
                    ResetEvent(pasteEvent); // "zdrojovy" Salamander uz se nasel, dalsi hledani je zbytecne
                    sleep = FALSE;
                    PostMessage(HSafeMainWindow, WM_USER_SALSHEXT_PASTE, SalShExtSharedMemView->PostMsgIndex, 0);
                }
                ReleaseMutex(SalShExtSharedMemMutex);
            }
            if (sleep)
                Sleep(50); // dame sanci dalsim Salamanderum
            break;
        }

        default: // toto by nemelo nastat
        {
            Sleep(50); // abychom nezrali CPU
            break;
        }
        }
    }

    return 0;
}

CTaskList::CTaskList()
{
    // bezime ve skupine 'compiler', tedy pred ms_init
    OK = FALSE;
    FMO = NULL;
    ProcessList = NULL;
    FMOMutex = NULL;
    Event = NULL;
    EventProcessed = NULL;
    TerminateEvent = NULL;
    RearmEvent = NULL;
    ControlThread = NULL;
    LongFieldsUsable = FALSE;
    // vnitrni synchronizace mezi ControlThread a hlavnim vlaknem
    NOHANDLES(InitializeCriticalSection(&CommandLineParamsCS));
    CommandLineParamsProcessed = NULL;
}

BOOL CTaskList::Init()
{
    OK = FALSE;

#ifdef TC_PORTABLE
    // feature 428: the process list (Only one instance, break / terminate / highlight) and the
    // configuration's load / save lock belong to this copy only - the installed program and copies
    // from other folders never see or block it. FirstInstance stays per user: it guards the disk
    // cache in %TEMP%, which every copy shares (research R-05).
    AS_PROCESSLIST_NAME = PortableScopedName(AS_PROCESSLIST_NAME);
    AS_PROCESSLIST_MUTEX_NAME = PortableScopedName(AS_PROCESSLIST_MUTEX_NAME);
    AS_PROCESSLIST_EVENT_NAME = PortableScopedName(AS_PROCESSLIST_EVENT_NAME);
    AS_PROCESSLIST_EVENT_PROCESSED_NAME = PortableScopedName(AS_PROCESSLIST_EVENT_PROCESSED_NAME);
    LOADSAVE_REGISTRY_MUTEX_NAME = PortableScopedName(LOADSAVE_REGISTRY_MUTEX_NAME);
#endif

    // detekce ostatnich instanci Salamandera
    // feature 473: the mark lived as Global\<name>_<SID> with an Everyone descriptor - any user of a
    // shared host could create it first, and this copy then never counted as the first one (the
    // TEMP clean-up was never offered). It lives in the user's private namespace now (all sessions
    // of the user, nobody else). Without the namespace this copy is not the first: the clean-up
    // could otherwise delete files a copy in another session still uses (fail closed).
    // feature 495: decided first - it no longer depends on the process list (an untrusted list must
    // not change it).
    BOOL existed, inNamespace;
    HANDLE hMutex = SalUserCreateMutex(FIRST_SALAMANDER_MUTEX_NAME, FALSE, &existed, &inNamespace); // held until the process ends
    FirstInstance_3_or_later = hMutex != NULL && inNamespace && !existed;
    if (hMutex != NULL && !inNamespace)
    {
        TRACE_E("CTaskList::Init(): the user namespace is not available - not counted as the first instance");
        CloseHandle(hMutex);
        hMutex = NULL;
    }

    // feature 495: the shared process list of this user's copies at this integrity level; when it
    // cannot be had safely, this copy runs without it (no command is accepted from anybody)
    BOOL listOK = OpenProcessList();
    if (!listOK)
        TRACE_E("CTaskList::Init(): the process list is not used by this copy");

    TerminateEvent = NOHANDLES(CreateEvent(NULL, TRUE, FALSE, NULL));
    RearmEvent = NOHANDLES(CreateEvent(NULL, FALSE, FALSE, NULL)); // auto-reset, process-local
    if (TerminateEvent == NULL || RearmEvent == NULL)
    {
        CloseProcessList();
        return FALSE; // fail
    }

    // vnitrni synchronizace mezi ControlThread a hlavnim vlaknem
    CommandLineParamsProcessed = CreateEvent(NULL, TRUE, FALSE, NULL); // manual, nonsignaled
    if (CommandLineParamsProcessed == NULL)
    {
        CloseProcessList();
        return FALSE; // failed
    }

    // the control thread also serves the copy-hook paste event (feature 495: created later, by
    // InitSalShLib, only when the shell extension is registered) - it runs without the list too
    OK = listOK;

    // nelze pouzit _beginthreadex, protoze jeste nemusi byt inicializovana knihovna
    DWORD id;
    ControlThread = NOHANDLES(CreateThread(NULL, 0, FControlThread, this, 0, &id));
    if (ControlThread == NULL)
    {
        OK = FALSE;
        CloseProcessList();
        return FALSE; // fail
    }
    // tenhle thread se musi dostat k lizu i kdyby na chleba nebylo ...
    SetThreadPriority(ControlThread, THREAD_PRIORITY_TIME_CRITICAL);

    return OK;
}

// feature 495: the names <base>_<user SID>_<integrity RID>, the descriptor user + SYSTEM with a label at
// this level (no write / read / execute up); an object found existing is used only when its owner and
// label say it is this class's (SalIpcFoundObjectTrusted), the memory only when its view holds the list
BOOL CTaskList::OpenProcessList()
{
    WCHAR mutexName[SAL_IPC_NAME_MAX], mapName[SAL_IPC_NAME_MAX], eventName[SAL_IPC_NAME_MAX],
        eventProcessedName[SAL_IPC_NAME_MAX];
    if (!SalIpcObjectName(AS_PROCESSLIST_MUTEX_NAME, mutexName, SAL_IPC_NAME_MAX) ||
        !SalIpcObjectName(AS_PROCESSLIST_NAME, mapName, SAL_IPC_NAME_MAX) ||
        !SalIpcObjectName(AS_PROCESSLIST_EVENT_NAME, eventName, SAL_IPC_NAME_MAX) ||
        !SalIpcObjectName(AS_PROCESSLIST_EVENT_PROCESSED_NAME, eventProcessedName, SAL_IPC_NAME_MAX))
    {
        return FALSE;
    }
    SECURITY_ATTRIBUTES sa;
    PSECURITY_DESCRIPTOR sd = NULL;
    if (!SalIpcCreateAttributes(&sa, &sd))
        return FALSE;

    BOOL ok = FALSE;
    FMOMutex = NOHANDLES(CreateMutexW(&sa, FALSE, mutexName)); // task list je platny pouze pro danou session (local namespace)
    BOOL existed = GetLastError() == ERROR_ALREADY_EXISTS;
    if (FMOMutex != NULL && (!existed || SalIpcFoundObjectTrusted(FMOMutex)))
    {
        //---  zabereme FMO
        DWORD waitRet = WaitForSingleObject(FMOMutex, TASKLIST_TODO_TIMEOUT);
        if (waitRet == WAIT_OBJECT_0 || waitRet == WAIT_ABANDONED)
        {
            FMO = NOHANDLES(CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE | SEC_COMMIT,
                                               0, sizeof(CProcessList), mapName));
            BOOL created = FMO != NULL && GetLastError() != ERROR_ALREADY_EXISTS;
            if (FMO != NULL && (created || SalIpcFoundObjectTrusted(FMO)))
            {
                ProcessList = (CProcessList*)NOHANDLES(MapViewOfFile(FMO, FILE_MAP_WRITE, 0, 0, 0));
                // feature 524: the view must hold what every copy lays out; the LongPaths* fields appended
                // by 524 are used only when it holds them too (a block of an older copy is page-sized)
                if (ProcessList != NULL && SalIpcViewTrusted(ProcessList, TL_PROCESSLIST_SIZE_BEFORE_524))
                {
                    LongFieldsUsable = SalIpcViewTrusted(ProcessList, sizeof(CProcessList));
                    // aby na event bylo mozne volat SetEvent(), musi mit nahozeny EVENT_MODIFY_STATE, pro Wait* potrebuje SYNCHRONIZE
                    Event = NOHANDLES(CreateEventW(&sa, TRUE, FALSE, eventName));
                    BOOL eventOK = Event != NULL && (GetLastError() != ERROR_ALREADY_EXISTS || SalIpcFoundObjectTrusted(Event));
                    EventProcessed = NOHANDLES(CreateEventW(&sa, TRUE, FALSE, eventProcessedName));
                    BOOL processedOK = EventProcessed != NULL &&
                                       (GetLastError() != ERROR_ALREADY_EXISTS || SalIpcFoundObjectTrusted(EventProcessed));
                    if (eventOK && processedOK)
                    {
                        if (created) // jsme prvni v teto tride: inicializace sdilene pameti
                        {
                            ZeroMemory(ProcessList, sizeof(CProcessList));
                            ProcessList->Version = 1; // 3.0 beta 4
                            ProcessList->ItemsCount = 1;
                            ProcessList->ItemsStateUID++;
                            ProcessList->Items[0] = CProcessListItem();
                        }
                        else // dalsi instance: pridame zaznam do sdilene pameti
                        {
                            for (int attempt = 0; attempt < 2; attempt++)
                            {
                                DWORD c = SalIpcClampCount(ProcessList->ItemsCount, MAX_TL_ITEMS);
                                if (c < MAX_TL_ITEMS) // pokud jich neni prilis, pridame tento proces
                                {
                                    ProcessList->Items[c] = CProcessListItem();
                                    ProcessList->ItemsCount = c + 1;
                                    ProcessList->ItemsStateUID++;
                                    break;
                                }
                                // pole je plne, zkusime ho setrast (nektery z procesu mohl chcipnout a nedat nam vedet)
                                RemoveKilledItems(NULL);
                            }
                        }
                        ok = TRUE;
                    }
                }
            }
            //---  uvolnime FMO
            ReleaseMutex(FMOMutex);
        }
    }
    LocalFree(sd);
    if (!ok)
        CloseProcessList();
    return ok;
}

void CTaskList::CloseProcessList()
{
    if (ProcessList != NULL)
        NOHANDLES(UnmapViewOfFile(ProcessList));
    ProcessList = NULL;
    if (FMO != NULL)
        NOHANDLES(CloseHandle(FMO));
    FMO = NULL;
    if (FMOMutex != NULL)
        NOHANDLES(CloseHandle(FMOMutex));
    FMOMutex = NULL;
    if (Event != NULL)
        NOHANDLES(CloseHandle(Event));
    Event = NULL;
    if (EventProcessed != NULL)
        NOHANDLES(CloseHandle(EventProcessed));
    EventProcessed = NULL;
}

void CTaskList::ListenForShellExtPaste()
{
    if (RearmEvent != NULL)
        SetEvent(RearmEvent); // the control thread rebuilds its wait set with SalShExtDoPasteEvent
}

CTaskList::~CTaskList()
{
    if (ControlThread != NULL)
    {
        SetEvent(TerminateEvent);                     // terminuj se!
        WaitForSingleObject(ControlThread, INFINITE); // pockame nez se thread dokonci
        NOHANDLES(CloseHandle(ControlThread));
    }
    if (TerminateEvent != NULL)
        NOHANDLES(CloseHandle(TerminateEvent));
    if (RearmEvent != NULL)
        NOHANDLES(CloseHandle(RearmEvent));

    // vyradime se ze seznamu
    if (OK)
    {
        //---  zabereme FMO
        DWORD waitRet = WaitForSingleObject(FMOMutex, TASKLIST_TODO_TIMEOUT);
        if (waitRet == WAIT_OBJECT_0 || waitRet == WAIT_ABANDONED)
        {
            CProcessListItem* ptr = ProcessList->Items;
            int c = (int)SalIpcClampCount(ProcessList->ItemsCount, MAX_TL_ITEMS); // feature 495

            //---  vyhodime aktualni proces, ukoncuje se ...
            DWORD PID = GetCurrentProcessId();
            int i;
            for (i = 0; i < c; i++)
            {
                if (PID == ptr[i].PID)
                {
                    //---  vykopneme proces ze seznamu
                    memmove(ptr + i, ptr + i + 1, (c - i - 1) * sizeof(CProcessListItem));
                    c--;
                    i--;
                }
            }
            ProcessList->ItemsCount = c;
            ProcessList->ItemsStateUID++;

            //---  uvolnime FMO
            ReleaseMutex(FMOMutex);
        }
    }

    CloseProcessList();
    if (CommandLineParamsProcessed != NULL)
        NOHANDLES(CloseHandle(CommandLineParamsProcessed));
    NOHANDLES(DeleteCriticalSection(&CommandLineParamsCS));

    if (SalShExtDoPasteEvent != NULL)
        NOHANDLES(CloseHandle(SalShExtDoPasteEvent));
    SalShExtDoPasteEvent = NULL;
}

BOOL CTaskList::SetProcessState(DWORD processState, HWND hMainWindow, BOOL* timeouted)
{
    if (timeouted != NULL)
        *timeouted = FALSE;

    HSafeMainWindow = hMainWindow;

    if (OK)
    {
        DWORD ret = WaitForSingleObject(FMOMutex, TASKLIST_TODO_TIMEOUT);
        if (ret != WAIT_FAILED && ret != WAIT_TIMEOUT)
        {
            // dohledame se v seznamu procesu a nastavime processState a hMainWindow
            CProcessListItem* ptr = ProcessList->Items;
            int c = (int)SalIpcClampCount(ProcessList->ItemsCount, MAX_TL_ITEMS); // feature 495
            DWORD PID = GetCurrentProcessId();
            int i;
            for (i = 0; i < c; i++)
            {
                if (PID == ptr[i].PID)
                {
                    ptr[i].ProcessState = processState;
                    ptr[i].HMainWindow = (UINT64)(DWORD_PTR)hMainWindow; // 64b pro x64/x86 kompatibilitu
                    break;
                }
            }
            ReleaseMutex(FMOMutex);
            return TRUE;
        }
        else
        {
            if (timeouted != NULL)
                *timeouted = TRUE;
            TRACE_E("SetProcessState(): WaitForSingleObject failed!");
        }
    }
    return FALSE;
}

int CTaskList::GetItems(CProcessListItem* items, DWORD* itemsStateUID, BOOL* timeouted)
{
    if (timeouted != NULL)
        *timeouted = FALSE;
    if (OK)
    {
        BOOL changed = FALSE;
        //---  zabereme FMO
        DWORD waitRet = WaitForSingleObject(FMOMutex, TASKLIST_TODO_TIMEOUT);
        if (waitRet != WAIT_OBJECT_0 && waitRet != WAIT_ABANDONED)
        {
            if (timeouted != NULL)
                *timeouted = TRUE; // also a failed wait: the callers treat the list as busy (fail closed)
            return 0;              // fail
        }

        CProcessListItem* ptr = ProcessList->Items;

        //---  vyhodime killnute procesy
        RemoveKilledItems(&changed);

        // feature 495: the count read once and bounded - 'items' holds MAX_TL_ITEMS entries
        int count = (int)SalIpcClampCount(ProcessList->ItemsCount, MAX_TL_ITEMS);

        //---  navratove hodnoty
        if (items != NULL)
            memcpy(items, ptr, count * sizeof(CProcessListItem));
        if (changed)
            ProcessList->ItemsStateUID++;
        if (itemsStateUID != NULL)
            *itemsStateUID = ProcessList->ItemsStateUID;

        //---  uvolnime FMO
        ReleaseMutex(FMOMutex);
        return count;
    }
    else
        return 0;
}

BOOL CTaskList::FireEvent(DWORD todo, DWORD pid, BOOL* timeouted)
{
    if (timeouted != NULL)
        *timeouted = FALSE;
    if (OK)
    {
        // zabereme ProcessList
        DWORD waitRet = WaitForSingleObject(FMOMutex, 2000);
        if (waitRet == WAIT_FAILED)
            return FALSE;
        if (waitRet == WAIT_TIMEOUT)
        {
            if (timeouted != NULL)
                *timeouted = TRUE;
            return FALSE; // fail
        }

        // nastavime predavane parametry
        ProcessList->Todo = todo;
        ProcessList->TodoUID++;
        ProcessList->TodoTimestamp = GetTickCount();
        ProcessList->PID = pid;

        // pri breaknuti jine instance ji pustime nad nas (feature 079: zobrazuje hlaseni o padu sama)
        if (todo == TASKLIST_TODO_BREAK)
        {
            DWORD c = SalIpcClampCount(ProcessList->ItemsCount, MAX_TL_ITEMS); // feature 495
            for (DWORD i = 0; i < c; i++)
            {
                if (ProcessList->Items[i].PID == pid)
                {
                    AllowSetForegroundWindow(ProcessList->Items[i].PID);
                    break;
                }
            }
        }

        // uvolnime ProcessList
        ReleaseMutex(FMOMutex);

        // spustime kontrolu ve vsech Salamanderech
        ResetEvent(EventProcessed);
        SetEvent(Event);

        //---  dame chvilku na reakci (behem teto doby by se nekdo mel "chytnout" a ukol splnit)
        BOOL ret = (WaitForSingleObject(EventProcessed, 1000) == WAIT_OBJECT_0);

        //---  rekneme vsem Salamanderum, at se pripravi na dalsi command
        ResetEvent(Event);

        //---  nastavime zpatky break-PID
        //    ProcessList->Todo = 0;
        //    ProcessList->PID = 0;

        //---  uvolnime FMO

        return ret;
    }
    return FALSE;
}

BOOL CTaskList::ActivateRunningInstance(const CCommandLineParams* cmdLineParams, const CCommandLinePanelPaths* paths,
                                        BOOL* refused, BOOL* timeouted)
{
    if (timeouted != NULL)
        *timeouted = FALSE;
    if (refused != NULL)
        *refused = FALSE;

    if (!OK)
        return FALSE;

    // feature 524: a path over the fixed fields (519 bytes) goes in an unnamed mapping of ours, for a
    // running copy that reads it (TL_CAPS_LONG_CMDLINE_PATHS); any other copy is not asked
    BOOL needLong = paths != NULL && (!SalCmdLinePathFitsOlderCopy(paths->Left) || !SalCmdLinePathFitsOlderCopy(paths->Right) ||
                                      !SalCmdLinePathFitsOlderCopy(paths->Active));
    HANDLE longMapping = NULL;
    DWORD longSize = 0;
    BOOL longBuilt = TRUE; // review 3 of 524: refused only once a running copy is found
    if (needLong)
    {
        longSize = SalLongPathsBlockSize(paths->Left, paths->Right, paths->Active);
        if (longSize != 0 && LongFieldsUsable)
            longMapping = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, longSize, NULL);
        BOOL built = FALSE;
        if (longMapping != NULL)
        {
            char* view = (char*)MapViewOfFile(longMapping, FILE_MAP_WRITE, 0, 0, longSize);
            if (view != NULL)
            {
                built = SalLongPathsBlockBuild(paths->Left, paths->Right, paths->Active, view, longSize) == longSize;
                UnmapViewOfFile(view);
            }
        }
        if (!built)
        {
            if (longMapping != NULL)
                CloseHandle(longMapping);
            longMapping = NULL;
            longBuilt = FALSE; // nothing is sent: a cut or missing path must not be opened
        }
    }
    struct CCloseLongMapping
    {
        HANDLE H;
        ~CCloseLongMapping()
        {
            if (H != NULL)
                CloseHandle(H);
        }
    } closeLongMapping = {longMapping}; // closed once the receiver answered (or gave up)

    CProcessListItem ourProcessInfo;

    // dohledame bezici proces v nasi tride, pripadne startujici (na ktery chvili pockame jestli se rozebehne)
    int firstStarting = -1; // index procesu, ktery je z nasi tridy (shodny Integrity Level a SID) ale nema jeste hlavni okno
    int firstRunnig = -1;   // index procesu, ktery je z nasi tridy (shodny Integrity Level a SID) a jiz bezi (ma hlavni okno)
    DWORD timeStamp = GetTickCount();
    do
    {
        firstStarting = -1;
        firstRunnig = -1;
        DWORD ret = WaitForSingleObject(FMOMutex, 200);
        if (ret == WAIT_FAILED)
            return FALSE;
        if (ret != WAIT_TIMEOUT) // obdrzeli jsme mutex
        {
            int c = (int)SalIpcClampCount(ProcessList->ItemsCount, MAX_TL_ITEMS); // feature 495
            int i;
            for (i = 0; i < c; i++)
            {
                CProcessListItem* item = &ProcessList->Items[i];
                // hledam pouze procesy v nasi tride (shodny IntegrityLevel a SID)
                if (item->PID != ourProcessInfo.PID &&
                    item->IntegrityLevel == ourProcessInfo.IntegrityLevel &&
                    memcmp(item->SID_MD5, ourProcessInfo.SID_MD5, 16) == 0)
                {
                    if (item->ProcessState == PROCESS_STATE_RUNNING)
                    {
                        firstRunnig = i;
                        break; // pokud jsme nasli bezici instanci, nemusime uz startujici hledat
                    }
                    if (item->ProcessState == PROCESS_STATE_STARTING && firstStarting == -1)
                        firstStarting = i;
                }
            }

            if (firstRunnig == -1) // zadny proces z nasi tridy zatim nema hlavni okno
            {
                ReleaseMutex(FMOMutex); // takze uvolnime pamet ostatnim
                if (firstStarting == -1)
                    return FALSE; // nenasli jsme zadneho startujiciho kandidata, vypadneme
                else
                    Sleep(200); // nasli jsme startujiciho kandidata, na 200ms se odmlcime, aby mel sanci zavolat SetProcessState()
            }
        }
    } while (firstRunnig == -1 && (GetTickCount() - timeStamp < TASKLIST_TODO_TIMEOUT)); // na bezici instanci cekame maximalne 5s

    // pokud jsme nenasli zadnou instanci z nasi tridy, co by mela hlavni okno, pripadne pokud nam cekani zabralo 5s, zabalime to
    if (firstRunnig == -1)
        return FALSE;

    CProcessListItem* item = &ProcessList->Items[firstRunnig];

    // feature 524: a copy that cannot read the long paths gets nothing (it would open other folders),
    // nor one when the long paths could not be put in a mapping (low resources)
    if (needLong && (!longBuilt || item->Capabilities != TL_CAPS_LONG_CMDLINE_PATHS))
    {
        ReleaseMutex(FMOMutex);
        if (refused != NULL)
            *refused = TRUE;
        return FALSE;
    }

    // nastavime Todo, PID a parametry
    ProcessList->Todo = TASKLIST_TODO_ACTIVATE;
    ProcessList->TodoUID++; // rekneme procesum, ze se bude zpracovavat novy command
    ProcessList->TodoTimestamp = GetTickCount();
    ProcessList->PID = item->PID;

    // prebereme parametry z command-line
    // feature 524: the LongPaths* fields only when the view holds them
    memcpy(&ProcessList->CommandLineParams, cmdLineParams,
           LongFieldsUsable ? sizeof(CCommandLineParams) : offsetof(CCommandLineParams, LongPathsPID));
    // a nastavime nase vnitrni promenne
    ProcessList->CommandLineParams.Version = 1;
    if (LongFieldsUsable)
    {
        ProcessList->CommandLineParams.LongPathsPID = 0;
        ProcessList->CommandLineParams.LongPathsSize = 0;
        ProcessList->CommandLineParams.LongPathsMapping = 0;
        if (longMapping != NULL)
        {
            ProcessList->CommandLineParams.Version = TL_CMDLINE_PARAMS_VERSION_LONGPATHS;
            ProcessList->CommandLineParams.LongPathsPID = GetCurrentProcessId();
            ProcessList->CommandLineParams.LongPathsSize = longSize;
            ProcessList->CommandLineParams.LongPathsMapping = (UINT64)(ULONG_PTR)longMapping;
        }
    }
    ProcessList->CommandLineParams.RequestUID = ProcessList->TodoUID;
    ProcessList->CommandLineParams.RequestTimestamp = ProcessList->TodoTimestamp;

    // povolime aktivovanemu procesu volani SetForegroundWindow, jinak se nebude schopny vytahnout nahoru
    AllowSetForegroundWindow(item->PID);

    // spustime kontrolu ve vsech Salamanderech
    // uvolnime sdilenou pamet
    ReleaseMutex(FMOMutex);

    ResetEvent(EventProcessed);
    SetEvent(Event);

    // dame chvilku na reakci (behem teto doby by se nekdo mel "chytnout" a ukol splnit)
    // 500ms je nase rezerva, abychom bezpecne prekryli podrizena vlakna
    BOOL ret = (WaitForSingleObject(EventProcessed, TASKLIST_TODO_TIMEOUT + 500) == WAIT_OBJECT_0);

    // rekneme vsem Salamanderum, at se pripravi na dalsi command (reseti se i v control threadu, pokud nektery proces provadi todo)
    ResetEvent(Event);

    // vynulujeme todo
    // ProcessList->Todo = 0; // meli bychom si napred zabrat FMOMutex, ale v tomto pripade neni co pokazit a muzeme hodnoty vynulovat
    // ProcessList->PID = 0;

    return ret;
}

BOOL CTaskList::RemoveKilledItems(BOOL* changed)
{
    if (changed != NULL)
        *changed = FALSE;
    // feature 495: also called from OpenProcessList (before OK is set; formerly a no-op there)
    if (ProcessList == NULL)
        return FALSE;

    CProcessListItem* ptr = ProcessList->Items;
    int c = (int)SalIpcClampCount(ProcessList->ItemsCount, MAX_TL_ITEMS); // feature 495

    int i;
    for (i = 0; i < c; i++)
    {
        HANDLE h = NOHANDLES(OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, ptr[i].PID));
        if (h != NULL)
        {
            // na starsich Windows ziskame handle i pro ukonceny proces
            // je proto potreba se jeste doptat na exitcode; od W2K zrejme zbytecne
            BOOL cont = FALSE;
            DWORD exitcode;
            if (!GetExitCodeProcess(h, &exitcode) || exitcode == STILL_ACTIVE)
                cont = TRUE;
            NOHANDLES(CloseHandle(h));
            if (cont)
                continue; // nechame proces v seznamu
        }
        else
        {
            DWORD lastError = GetLastError();
            if (lastError == ERROR_ACCESS_DENIED)
            {
                continue; // nechame proces v seznamu
            }
        }
        memmove(ptr + i, ptr + i + 1, (c - i - 1) * sizeof(CProcessListItem));
        c--;
        i--;
        if (changed != NULL)
            *changed = TRUE;
    }
    ProcessList->ItemsCount = c;

    /*
// neslape pod XP pokud jsou procesy v ramci jedne session spusteny pod ruznymi uzivateli
// nemame pravo otevrit hande jineho procesu
//---  vyhodime killnuty procesy
int i;
    for (i = 0; i < c; i++)
    {
      HANDLE h = NOHANDLES(OpenProcess(PROCESS_TERMINATE, FALSE, ptr[i].PID));
      if (h != NULL)
      {
        BOOL cont = FALSE;
        DWORD exitcode;
        if (!GetExitCodeProcess(h, &exitcode) || exitcode == STILL_ACTIVE) cont = TRUE;
        NOHANDLES(CloseHandle(h));
        if (cont) continue;  // nechame proces v seznamu
      }
//---  vykopneme proces ze seznamu
      memmove(ptr + i, ptr + i + 1, (c - i - 1) * sizeof(CTLItem));
      c--;
      i--;
    }
    ((DWORD *)SharedMem)[0] = c;   // items-count
    memcpy(items, ptr, c * sizeof(CTLItem));
*/

    return TRUE;
}
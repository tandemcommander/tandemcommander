// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "regwork.h"
#include "arcmark.h"
#include "salzonemark.h"
#include "salzonewatch.h"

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
};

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
    free(Scope->TargetDir);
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
    if (TopScope != NULL && !TopScope->Mark.IsEmpty() &&
        (TopScope->ThreadID == GetCurrentThreadId() || IsBelowFolder(fileName, TopScope->TargetDir)))
    {
        WCHAR* path = SalPathToWExtAlloc(fileName);
        DWORD err = path != NULL ? SalZoneMarkFile(file, path, TopScope->Mark, false) : ERROR_NOT_ENOUGH_MEMORY;
        free(path);
        if (err != ERROR_SUCCESS && err != ERROR_NOT_SUPPORTED)
            TRACE_E("CArchiveMarkScope::FileCreated(): the Mark of the Web was not written to " << fileName << ": " << GetErrorText(err));
    }
    ReleaseSRWLockShared(&ScopeLock);
}

void MarkFilesOfArchive(const char* archiveFileName, const char* dir)
{
    CALL_STACK_MESSAGE3("MarkFilesOfArchive(%s, %s)", archiveFileName, dir);
    CSalZoneMark mark;
    ReadArchiveMark(archiveFileName, mark);
    if (mark.IsEmpty())
        return;
    WCHAR* path = SalPathToWExtAlloc(dir);
    DWORD err = ERROR_NOT_ENOUGH_MEMORY;
    int failed = path != NULL ? SalZoneMarkFolder(path, mark, &err) : 1;
    free(path);
    if (failed != 0)
        TRACE_E("MarkFilesOfArchive(): the Mark of the Web was not written to " << failed << " items below " << dir << ": " << GetErrorText(err));
}

//*****************************************************************************
//
// CArchiveTargetWatch
//

struct CWatchData
{
    CSalPathBuf Archive;
    CSalPathBuf TargetDir;
    CSalZoneMark Mark;
    CSalZoneWatch Watch;
};

CArchiveTargetWatch::CArchiveTargetWatch(const char* archiveFileName, const char* targetDir)
{
    CALL_STACK_MESSAGE3("CArchiveTargetWatch(%s, %s)", archiveFileName, targetDir);
    Data = new CWatchData;
    if (Data == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    ReadArchiveMark(archiveFileName, Data->Mark); // now: the program may delete the archive
    if (!Data->Archive.Set(archiveFileName) || !Data->TargetDir.Set(targetDir))
    {
        TRACE_E(LOW_MEMORY);
        Data->Mark.Clear();
    }
}

void CArchiveTargetWatch::Start()
{
    CALL_STACK_MESSAGE1("CArchiveTargetWatch::Start()");
    if (Data == NULL || Data->Mark.IsEmpty())
        return;
    WCHAR* archive = SalPathToWExtAlloc(Data->Archive.Get());
    WCHAR* dir = SalPathToWExtAlloc(Data->TargetDir.Get());
    if (archive != NULL && dir != NULL)
        Data->Watch.Start(dir, archive, &Data->Mark);
    else
        TRACE_E(LOW_MEMORY);
    free(archive);
    free(dir);
}

CArchiveTargetWatch::~CArchiveTargetWatch()
{
    Finish();
    delete Data;
}

void CArchiveTargetWatch::Finish()
{
    CALL_STACK_MESSAGE1("CArchiveTargetWatch::Finish()");
    if (Data == NULL)
        return;
    DWORD err;
    int failed = Data->Watch.Finish(&err);
    if (failed != 0)
        TRACE_E("CArchiveTargetWatch: the Mark of the Web was not written to " << failed << " items: " << GetErrorText(err));
}

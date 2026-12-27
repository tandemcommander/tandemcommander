// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <functional>

//*****************************************************************************
//
// arcmark.h
//
// Feature 554: files unpacked from an archive get its Mark of the Web (rules: src/common/salzonemark.h).
//
//*****************************************************************************

// While it exists, a plug-in unpacks 'archiveFileName' into 'targetDir': every file it creates by
// SafeFileCreate gets the archive's mark, before any data are in it. A file belongs to the unpack when
// it is created on the thread that called the plug-in, or below the target folder (a worker thread).
class CArchiveMarkScope
{
public:
    CArchiveMarkScope(const char* archiveFileName, const char* targetDir);
    ~CArchiveMarkScope();
    CArchiveMarkScope(const CArchiveMarkScope&) = delete;
    CArchiveMarkScope& operator=(const CArchiveMarkScope&) = delete;

    // called by SafeFileCreate for the file it has just created; does nothing outside an unpack
    static void FileCreated(HANDLE file, const char* fileName);

private:
    struct CScope* Scope;
};

// Features 557 and 558: one unpack of 'archiveFileName' by an external program (rules: src/common/salzonerun.h): the archive's mark for
// what it leaves in the target folder, and the removal of the temporary folder, also for an archive without a mark. All of that can
// wait for a disk or a server, so it is done on a thread of its own; the main thread gives it orders and never waits for it
// longer than a moment (PackRunArchiver shows messages meanwhile). The thread and this object share the state and the last one frees
// it. When the object is destroyed it tells the user once what could not be marked. Used on the main thread only.
class CArchiveMarkRun
{
public:
    CArchiveMarkRun(HWND parent, const char* archiveFileName);
    ~CArchiveMarkRun();
    CArchiveMarkRun(const CArchiveMarkRun&) = delete;
    CArchiveMarkRun& operator=(const CArchiveMarkRun&) = delete;

    BOOL IsReady() const { return State != NULL; } // else there is no thread: nothing below may be called but what says so

    // before the program runs (also when not ready)
    void SetTempFolder(const char* dir, BOOL used); // our temporary folder in the target; 'used': the program unpacks into it
    void SetTarget(const char* dir);                // the user's own command: it can write straight into the target
    void SetProcess(HANDLE process, HANDLE job);    // the program, made but not running yet; 'job' may be NULL

    // begins a step on the thread: before the program runs / after it ended or was told to ('keepTemp' FALSE: the temporary folder is
    // thrown away). Returns the event that is set when it is done
    HANDLE BeginPrepare();
    HANDLE BeginFinish(BOOL keepTemp);
    void ProgramEnded(BOOL keepTemp); // right when it has ended or was told to, before BeginFinish: what is in the temporary folder later is not of the program
    void Cancel();         // ends the step soon, does not wait; to be called again until it is done or left alone
    LONG GetSteps() const; // moves while the thread works

    // after the first step
    BOOL IsNeeded() const;   // the archive has a mark: the second step has to be done
    BOOL IsWatching() const; // files other programs write to the target meanwhile can get the mark too
    BOOL IsTempUsed() const;

    void FilesArrived() { Arrived = TRUE; } // the files of the temporary folder are in the target: what is not marked is told

    // feature 559: 'worker' (now owned by this object) can still move files out of the temporary folder: it stays until that has ended
    void SetMover(HANDLE worker);

    // the thread removes the temporary folder once the program has ended, and the file 'listFile' (may be NULL); a small one is gone on
    // return. FALSE = the caller has to do it (also when not ready)
    BOOL RemoveTempFolder(const char* listFile);

private:
    struct CMarkRunState* State;
    HWND Parent;
    BOOL Stopped; // the marking was cancelled
    BOOL Finished;
    BOOL Arrived;
};

// The folders made for the target of an unpack: when it fails or is cancelled they go, only these and only when they are empty, once the temporary
// folder of that unpack is gone, on a thread that the main one does not wait for longer than a moment. Main thread only
void BeginNewUnpackFolders();               // an unpack begins: what the one before it has not removed yet stays
std::function<void(const WCHAR*)> NewUnpackFolderMade(); // to be called for each right after it was made (the exact path), on any thread
void RemoveNewUnpackFolders();              // it has failed

// the end of the program: gives the threads that still remove a temporary folder a moment
void WaitForArchiveMarkRuns();

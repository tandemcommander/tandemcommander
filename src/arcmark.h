// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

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

// Feature 557: the mark for what an external program writes when it unpacks 'archiveFileName' (rules: src/common/salzonerun.h). The
// work is done on a thread of its own, the main thread only waits for it (PackRunArchiver) - a server that does not answer never
// holds the program. The thread and this object share the state and the last one frees it: it can be left alone (Leave).
// The mark is read when the object is made: the program may delete the archive. When it is destroyed it tells the user once what
// could not be marked. Used on the main thread only.
class CArchiveMarkRun
{
public:
    CArchiveMarkRun(HWND parent, const char* archiveFileName);
    ~CArchiveMarkRun();
    CArchiveMarkRun(const CArchiveMarkRun&) = delete;
    CArchiveMarkRun& operator=(const CArchiveMarkRun&) = delete;

    // before the program runs; an archive without a mark: nothing is done anywhere
    void SetTempFolder(const char* dir);                      // it unpacks here, into our temporary folder
    void SetCommand(const char* cmdLine, const char* workDir); // the user's own command: it can write to 'workDir', the target, and elsewhere

    BOOL IsNeeded() const; // the archive has a mark: the two steps have to be done
    BOOL IsWatching() const { return Watching; } // files other programs write meanwhile can get the mark too
    BOOL HasTempFolder() const;

    // begins a step on the thread: before the program runs / after it ended ('keepTemp' FALSE: the temporary folder is thrown away).
    // Returns the event that is set when it is done
    HANDLE BeginPrepare();
    HANDLE BeginFinish(BOOL keepTemp);
    void Cancel();           // ends the step soon; to be called again until it is done
    LONG GetSteps() const;   // moves while the thread works
    void Leave();            // it does not answer: the thread ends by itself, nothing more is asked of it
    void DropTempFolder();   // the unpack was cancelled: the thread removes the temporary folder
    BOOL HasDroppedTemp() const { return Dropped; } // then nobody else does

    void FilesArrived() { Arrived = TRUE; } // the files of the temporary folder are in the target: what is not marked is told

private:
    struct CMarkRunState* State;
    HWND Parent;
    BOOL Watching;
    BOOL Left;
    BOOL Stopped; // the marking was cancelled
    BOOL Finished;
    BOOL Dropped;
    BOOL Arrived;
};

// the end of the program: gives the threads that still remove a temporary folder a moment
void WaitForArchiveMarkRuns();

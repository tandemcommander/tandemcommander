// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "../../common/salxferprogress.h"

class CSFTPSession;

// ****************************************************************************
// CSFTPTransfer (feature 574) - one Copy or Move with the window that shows how far it is. The files are
// moved on a thread of their own (the worker), the window lives in the main thread, which handles its
// messages and waits for the end.
//
// Everything that is shown to the user goes through Ask: the worker waits, the main thread shows it
// above the window. The connection belongs to the worker meanwhile (CSFTPSession::SetTransfer).
//
// What the program has posted to itself (a command of a plug-in, a new path, a drop, a refresh) is not
// taken out of the queue: it comes after the transfer, as in the time when the main thread did the
// copying itself. Only inside a question or while the title bar is held does Windows hand it out; for
// that the file system refuses to close and a second operation is refused.
// ****************************************************************************

class CSFTPTransfer
{
public:
    typedef void (*CWork)(void* param);
    typedef int (*CAsk)(HWND parent, void* param);

    // 'dropTarget' (may be NULL): the window the files were dropped on; it stays the active one
    CSFTPTransfer(HWND parent, CSFTPSession* session, BOOL upload, BOOL move, HWND dropTarget);
    ~CSFTPTransfer();

    // ---- main thread
    void Cancel(); // the user wants to stop all of it
    // Runs 'work' on the worker and returns when it has ended. FALSE = it could not be started, nothing was done.
    BOOL Run(CWork work, void* param);
    // The file system is closed by force: stops the worker and waits for its end; a question is answered by Cancel.
    void EndNow();

    // ---- worker
    BOOL IsCancelled() const { return Cancelled != 0; }
    int Ask(CAsk ask, void* param); // 'ask' is called in the main thread, 'parent' is the window to be above
    // the numbers, see salxferprogress.h
    void FolderRead() { InterlockedIncrement(&FoldersRead); } // feature 575: one more folder is known, before Plan
    void Plan(const CSalTransferShare& share);
    CSalTransferShare LeftAfter(const CSalTransferShare& share);
    void Settle(const CSalTransferShare& left);
    void Opened(const CSalTransferShare& content);
    void BeginFile(const char* name, BOOL known, unsigned __int64 size); // 'name' is UTF-8 or what the server sent
    void FileSize(unsigned __int64 size);
    void FileStartsAt(unsigned __int64 offset);
    void FileAgain(unsigned __int64 size);
    void Bytes(int count);
    void EndFile();

private:
    enum
    {
        SHOW_AFTER = 500, // ms; a shorter transfer shows no window
        REFRESH = 100,    // ms between two looks at the numbers
        // bytes of the stack: folders nest up to 128 levels (SFTP_MAX_RECURSION), as on the main thread
        WORKER_STACK = 3 * 1024 * 1024,
    };

    HWND Parent;
    CSFTPSession* Session;
    BOOL Upload, Move;
    HWND DropTarget;

    HANDLE Thread;
    DWORD ThreadID;
    CWork Work;
    void* WorkParam;
    volatile LONG Cancelled;

    // a question of the worker
    HANDLE AskEvent, AnswerEvent;
    CAsk AskFunction;
    void* AskParam;
    int AskResult;
    volatile LONG Asked; // a question waits to be shown
    BOOL EndedNow; // EndNow was here: the session may be gone

    // the numbers; written by the worker, read by the window
    CRITICAL_SECTION Lock;
    CSalTransferProgress Progress;
    char* Name;       // of the file in work (UTF-8, malloc); NULL = none yet
    BOOL NameChanged; // since the window took it
    BOOL Planned;     // the folders have been read
    volatile LONG FoldersRead;

    // the window
    HWND Dlg;
    CGUIStaticTextAbstract *Count, *NameText, *Amount, *Time;
    CGUIProgressBarAbstract *FileBar, *TotalBar;
    int FileShown, TotalShown; // percent; -1 = not known, -2 = nothing yet

    static void KeepAwake(BOOL on);
    static unsigned __stdcall ThreadProc(void* param);
    static unsigned WINAPI ThreadBody(void* param);
    static void Written(void* context, int bytes);
    static INT_PTR CALLBACK DialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void Serve();
    BOOL Show();
    void Init();
    void Refresh();
    static void SetBar(CGUIProgressBarAbstract* bar, int percent, int* shown);
    BOOL HandleMessage(BOOL* quit, int* quitCode);

    CSFTPTransfer(const CSFTPTransfer&);
    CSFTPTransfer& operator=(const CSFTPTransfer&);
};

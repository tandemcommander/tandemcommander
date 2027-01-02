// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <openssl/crypto.h>
#include <share.h>

#include "sftp.h"
#include "sftputils.h"
#include "session.h"
#include "dialogs.h"
#include "logs.h"
#include "transfer.h"

CSFTPTransfer::CSFTPTransfer(HWND parent, CSFTPSession* session, BOOL upload, BOOL move, HWND dropTarget)
{
    Parent = parent;
    Session = session;
    Upload = upload;
    Move = move;
    DropTarget = dropTarget;
    Thread = NULL;
    ThreadID = 0;
    Work = NULL;
    WorkParam = NULL;
    Cancelled = 0;
    AskEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    AnswerEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    AskFunction = NULL;
    AskParam = NULL;
    AskResult = 0;
    EndedNow = FALSE;
    Asked = 0;
    InitializeCriticalSection(&Lock);
    Name = NULL;
    NameChanged = FALSE;
    Planned = FALSE;
    FoldersRead = 0;
    Dlg = NULL;
    Count = NameText = Amount = Time = NULL;
    FileBar = TotalBar = NULL;
    FileShown = TotalShown = -2;
}

CSFTPTransfer::~CSFTPTransfer()
{
    if (Thread != NULL)
        ::CloseHandle(Thread);
    if (AskEvent != NULL)
        ::CloseHandle(AskEvent);
    if (AnswerEvent != NULL)
        ::CloseHandle(AnswerEvent);
    DeleteCriticalSection(&Lock);
    free(Name);
}

// ---------------------------------------------------------------------------
// the worker
// ---------------------------------------------------------------------------

// feature 578: while the worker works, the computer does not fall asleep by itself; the screen may go off, and a sleep or a
// shutdown of the user is not prevented. The request belongs to the thread that made it, so only the worker calls this, and
// it ends with the thread at the latest. A refusal is no error of the transfer.
void CSFTPTransfer::KeepAwake(BOOL on)
{
    EXECUTION_STATE was = SetThreadExecutionState(on ? ES_CONTINUOUS | ES_SYSTEM_REQUIRED : ES_CONTINUOUS);
    if (was == 0)
        TRACE_E("CSFTPTransfer::KeepAwake(): refused");
#ifdef _DEBUG
    // probe seam (debug builds only): every request is a line of the file TC_SFTP_PROBE_AWAKE names: the time, what was asked
    // for, what Windows answered (the state before; 0 = refused)
    char file[MAX_PATH];
    DWORD len = GetEnvironmentVariableA("TC_SFTP_PROBE_AWAKE", file, sizeof(file));
    FILE* f;
    if (len > 0 && len < sizeof(file) && (f = _fsopen(file, "a", _SH_DENYNO)) != NULL)
    {
        fprintf(f, "%I64u\t%s\t%08X\n", GetTickCount64(), on ? "on" : "off", (unsigned)was);
        fclose(f);
    }
#endif
}

unsigned __stdcall CSFTPTransfer::ThreadProc(void* param)
{
    unsigned ret = SalamanderDebug->CallWithCallStack(ThreadBody, param);
    OPENSSL_thread_stop(); // what OpenSSL keeps for this thread; the library has no DllMain that would do it
    return ret;
}

unsigned WINAPI CSFTPTransfer::ThreadBody(void* param)
{
    CALL_STACK_MESSAGE1("CSFTPTransfer::ThreadBody()");
    CSFTPTransfer* transfer = (CSFTPTransfer*)param;
    KeepAwake(TRUE);
    transfer->Work(transfer->WorkParam);
    KeepAwake(FALSE);
    return 0;
}

int CSFTPTransfer::Ask(CAsk ask, void* param)
{
    EnterCriticalSection(&Lock);
    Progress.Pause(GetTickCount64()); // the user's time is not the line's
    LeaveCriticalSection(&Lock);
    AskFunction = ask;
    AskParam = param;
    AskResult = IDCANCEL;
    KeepAwake(FALSE); // a forgotten question does not keep a notebook awake
    InterlockedExchange(&Asked, 1);
    SetEvent(AskEvent);
    WaitForSingleObject(AnswerEvent, INFINITE); // (the main thread waits for AskEvent until this thread ends)
    if (!IsCancelled()) // (only the end comes now)
        KeepAwake(TRUE);
    EnterCriticalSection(&Lock);
    Progress.Resume(GetTickCount64());
    LeaveCriticalSection(&Lock);
    return AskResult;
}

// called by the link for every write the server has confirmed, in Write and CloseFile, so on the worker
void CSFTPTransfer::Written(void* context, int bytes)
{
    ((CSFTPTransfer*)context)->Bytes(bytes);
}

void CSFTPTransfer::Plan(const CSalTransferShare& share)
{
    EnterCriticalSection(&Lock);
    Progress.Plan(share);
    Planned = TRUE;
    LeaveCriticalSection(&Lock);
}

CSalTransferShare CSFTPTransfer::LeftAfter(const CSalTransferShare& share)
{
    EnterCriticalSection(&Lock);
    CSalTransferShare left = Progress.LeftAfter(share);
    LeaveCriticalSection(&Lock);
    return left;
}

void CSFTPTransfer::Settle(const CSalTransferShare& left)
{
    EnterCriticalSection(&Lock);
    Progress.Settle(left);
    LeaveCriticalSection(&Lock);
}

void CSFTPTransfer::Opened(const CSalTransferShare& content)
{
    EnterCriticalSection(&Lock);
    Progress.Opened(content);
    LeaveCriticalSection(&Lock);
}

void CSFTPTransfer::BeginFile(const char* name, BOOL known, unsigned __int64 size)
{
    char* copy = _strdup(CSFTPMsgText(name).Get());
    EnterCriticalSection(&Lock);
    char* old = Name;
    Name = copy;
    NameChanged = TRUE;
    Progress.BeginFile(known, size, GetTickCount64());
    LeaveCriticalSection(&Lock);
    free(old);
}

void CSFTPTransfer::FileSize(unsigned __int64 size)
{
    EnterCriticalSection(&Lock);
    Progress.FileSize(size);
    LeaveCriticalSection(&Lock);
}

void CSFTPTransfer::FileStartsAt(unsigned __int64 offset)
{
    EnterCriticalSection(&Lock);
    Progress.FileStartsAt(offset);
    LeaveCriticalSection(&Lock);
}

void CSFTPTransfer::FileAgain(unsigned __int64 size)
{
    EnterCriticalSection(&Lock);
    Progress.FileAgain(size);
    LeaveCriticalSection(&Lock);
}

void CSFTPTransfer::Bytes(int count)
{
    EnterCriticalSection(&Lock);
    Progress.Bytes(count, GetTickCount64());
    LeaveCriticalSection(&Lock);
}

void CSFTPTransfer::EndFile()
{
    EnterCriticalSection(&Lock);
    Progress.EndFile();
    LeaveCriticalSection(&Lock);
}

// ---------------------------------------------------------------------------
// the main thread
// ---------------------------------------------------------------------------

void CSFTPTransfer::Cancel()
{
    if (InterlockedExchange(&Cancelled, 1) != 0)
        return;
    Session->RequestCancel(); // ends the waiting for the server too
    if (Dlg != NULL)
    {
        SetFocus(Dlg);
        EnableWindow(GetDlgItem(Dlg, IDCANCEL), FALSE);
        Refresh();
    }
}

// The worker waits for an answer: its question is shown here. What the program has posted meanwhile is handed out by the
// box: it finds the connection in use. Only the timer that keeps it alive may use it.
// keys and clicks made before there was a window of ours were meant for the panel; in the window they would press a button
static void DropInput()
{
    MSG msg;
    while (PeekMessageW(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE) || PeekMessageW(&msg, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE) ||
           PeekMessageW(&msg, NULL, WM_NCMOUSEMOVE, WM_NCXBUTTONDBLCLK, PM_REMOVE))
    {
        if (msg.message == WM_QUIT) // (handed out whatever the range is)
        {
            PostQuitMessage((int)msg.wParam);
            break;
        }
    }
}

void CSFTPTransfer::Serve()
{
    if (Dlg == NULL)
        DropInput(); // feature 578: a letter typed for the panel must not answer "All"
    InterlockedExchange(&Asked, 0);
    Session->SetWorkerWaits(TRUE);
    int result = AskFunction(Dlg != NULL ? Dlg : Parent, AskParam);
    if (EndedNow)
        return;
    Session->SetWorkerWaits(FALSE);
    AskResult = result;
    SetEvent(AnswerEvent);
}

void CSFTPTransfer::EndNow()
{
    if (Thread == NULL || EndedNow)
        return;
    Cancel();
    // (should a question be open below us on the stack, it has not been answered yet)
    Session->SetWorkerWaits(FALSE);
    AskResult = IDCANCEL;
    while (WaitForSingleObject(Thread, 20) == WAIT_TIMEOUT)
        SetEvent(AnswerEvent);
    Session->SetTransfer(NULL, 0);
    Session->TellWritten(NULL, NULL);
    EndedNow = TRUE;
}

// One message. What was posted by the program itself (WM_USER and above) stays in the queue unless it is for our
// window; FALSE = there is no other.
BOOL CSFTPTransfer::HandleMessage(BOOL* quit, int* quitCode)
{
    MSG msg;
    if ((Dlg == NULL || !PeekMessageW(&msg, Dlg, 0, 0, PM_REMOVE)) && !PeekMessageW(&msg, NULL, 0, WM_USER - 1, PM_REMOVE))
        return FALSE;
    if (msg.message == WM_QUIT)
    {
        *quit = TRUE;
        *quitCode = (int)msg.wParam;
        Cancel();
        return TRUE;
    }
    // a key that is still held from the dialog before this one does not press Cancel
    if (msg.message == WM_KEYDOWN && (msg.lParam & 0x40000000) != 0 && (msg.wParam == VK_RETURN || msg.wParam == VK_SPACE || msg.wParam == VK_ESCAPE))
        return TRUE;
    if (Dlg == NULL || !IsDialogMessageW(Dlg, &msg))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return TRUE;
}

BOOL CSFTPTransfer::Run(CWork work, void* param)
{
    CALL_STACK_MESSAGE1("CSFTPTransfer::Run()");
    Work = work;
    WorkParam = param;
    if (AskEvent != NULL && AnswerEvent != NULL)
        Thread = (HANDLE)_beginthreadex(NULL, WORKER_STACK, ThreadProc, this, CREATE_SUSPENDED | STACK_SIZE_PARAM_IS_A_RESERVATION,
                                        (unsigned*)&ThreadID);
    if (Thread == NULL)
    {
        SalamanderGeneral->SalMessageBox(Parent, LOW_MEMORY, LoadStrU8(IDS_SFTPERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    Session->SetTransfer(this, ThreadID);
    if (Upload)
        Session->TellWritten(Written, this);
    ResumeThread(Thread);

    HWND mainWnd = SalamanderGeneral->GetMainWindowHWND();
    HWND parentWnd = GetAncestor(Parent, GA_ROOT);
    BOOL enableMain = FALSE, enableParent = FALSE;
    BOOL shown = FALSE, noWindow = FALSE;
    BOOL quit = FALSE;
    int quitCode = 0;
    const HANDLE waitFor[2] = {Thread, AskEvent};
    ULONGLONG showAt = GetTickCount64() + SHOW_AFTER;
    for (;;)
    {
        DWORD w;
        if (!shown)
        {
            // no message is taken: a short transfer leaves the keys pressed meanwhile for the panel
            ULONGLONG now = GetTickCount64();
            w = WaitForMultipleObjects(2, waitFor, FALSE, now < showAt ? (DWORD)(showAt - now) : 0);
            if (w == WAIT_TIMEOUT)
            {
                enableMain = mainWnd != NULL && !EnableWindow(mainWnd, FALSE);
                enableParent = parentWnd != NULL && parentWnd != mainWnd && !EnableWindow(parentWnd, FALSE);
                shown = TRUE;
                if (!Show()) // nobody could stop it: it ends, and the user is told
                {
                    noWindow = TRUE;
                    Cancel();
                }
                continue;
            }
        }
        else
        {
            // (no QS_POSTMESSAGE: what stays in the queue must not wake us; the timer of the window looks for the rest)
            w = MsgWaitForMultipleObjectsEx(2, waitFor, INFINITE,
                                            QS_INPUT | QS_PAINT | QS_TIMER | QS_HOTKEY | QS_SENDMESSAGE, MWMO_INPUTAVAILABLE);
        }
        if (w == WAIT_OBJECT_0)
            break;
        if (w == WAIT_OBJECT_0 + 1)
        {
            if (quit) // the program ends: no box would be closed any more
                SetEvent(AnswerEvent);
            else
                Serve();
            showAt = GetTickCount64() + SHOW_AFTER;
            continue;
        }
        if (w == WAIT_FAILED)
        {
            TRACE_E("CSFTPTransfer::Run(): the waiting failed");
            if (WaitForSingleObject(Thread, 20) == WAIT_OBJECT_0)
                break;
            continue;
        }
        for (int i = 0; i < 20 && HandleMessage(&quit, &quitCode); i++)
            ;
    }
    if (!EndedNow)
    {
        Session->SetTransfer(NULL, 0);
        Session->TellWritten(NULL, NULL);
    }
#ifdef _DEBUG
    Refresh(); // the last numbers, for the probe
#endif
    // enabled first: else Windows makes another program the active one
    if (enableParent)
        EnableWindow(parentWnd, TRUE);
    if (enableMain)
        EnableWindow(mainWnd, TRUE);
    if (Dlg != NULL)
        DestroyWindow(Dlg);
    Dlg = NULL;
    if (quit)
        PostQuitMessage(quitCode);
    else if (noWindow && !EndedNow)
        SalamanderGeneral->SalMessageBox(Parent, LOW_MEMORY, LoadStrU8(IDS_SFTPERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    return TRUE;
}

// ---------------------------------------------------------------------------
// the window
// ---------------------------------------------------------------------------

BOOL CSFTPTransfer::Show()
{
    // keys pressed since the start were meant for the panel, which cannot take them now; here one would press Cancel.
    // Feature 575: the clicks too - they were made for the main window and would be handed to it, although it is disabled
    DropInput();
    Dlg = SalCreateDialogParamU8(HLanguage, IDD_TRANSFER, Parent, DialogProc, (LPARAM)this);
    if (Dlg == NULL)
    {
        TRACE_E("CSFTPTransfer::Show(): the window was not made");
        return FALSE;
    }
    ShowWindow(Dlg, SW_SHOW);
    UpdateWindow(Dlg);
    if (DropTarget != NULL)
        SalamanderGeneral->ActivateDropTarget(DropTarget, Dlg);
    return TRUE;
}

void CSFTPTransfer::Init()
{
    SalSetWindowTextU8(Dlg, LoadStrU8(Upload ? IDS_XFER_UPLOADING : IDS_XFER_DOWNLOADING));
    Count = SalamanderGUI->AttachStaticText(Dlg, IDT_XFER_COUNT, STF_CACHED_PAINT | STF_END_ELLIPSIS);
    NameText = SalamanderGUI->AttachStaticText(Dlg, IDT_XFER_NAME, STF_CACHED_PAINT | STF_END_ELLIPSIS);
    Amount = SalamanderGUI->AttachStaticText(Dlg, IDT_XFER_AMOUNT, STF_CACHED_PAINT | STF_END_ELLIPSIS);
    Time = SalamanderGUI->AttachStaticText(Dlg, IDT_XFER_TIME, STF_CACHED_PAINT | STF_END_ELLIPSIS);
    FileBar = SalamanderGUI->AttachProgressBar(Dlg, IDC_XFER_FILE);
    TotalBar = SalamanderGUI->AttachProgressBar(Dlg, IDC_XFER_TOTAL);
    Refresh();
    SetTimer(Dlg, 1, REFRESH, NULL);
}

void CSFTPTransfer::SetBar(CGUIProgressBarAbstract* bar, int percent, int* shown)
{
    if (bar == NULL || percent == *shown)
        return;
    if (*shown == -1)
        bar->Stop();
    *shown = percent;
    if (percent < 0) // moves by itself: nothing is known
        bar->SetProgressU8((DWORD)-1, NULL);
    else
        bar->SetProgress2U8(CQuadWord(percent, 0), CQuadWord(100, 0), NULL);
}

void CSFTPTransfer::Refresh()
{
    CSalTransferNumbers n;
    char* name = NULL;
    EnterCriticalSection(&Lock);
    Progress.Get(&n, GetTickCount64());
    BOOL newName = NameChanged, planned = Planned;
    if (newName)
        name = _strdup(Name != NULL ? Name : "");
    NameChanged = FALSE;
    LeaveCriticalSection(&Lock);

    char a[120], b[120], count[300], amount[300], time[300];
    if (n.File == 0)
    {
        SplU8CopyTrunc(count, sizeof(count), planned ? "" : LoadStrU8(IDS_XFER_READING)); // (only folders)
        if (!planned && FoldersRead > 0) // feature 575: how many, a large tree takes minutes
        {
            _snprintf_s(a, _TRUNCATE, "%d", (int)FoldersRead);
            _snprintf_s(count, _TRUNCATE, LoadStrU8(IDS_XFER_READINGNO), a);
        }
    }
    else
    {
        _snprintf_s(a, _TRUNCATE, "%I64d", n.File);
        _snprintf_s(b, _TRUNCATE, "%I64d", n.Files);
        _snprintf_s(count, _TRUNCATE, LoadStrU8(n.Files >= 0 ? IDS_XFER_FILEOF : IDS_XFER_FILENO), a, b);
    }
    if (IsCancelled())
        SplU8CopyTrunc(count, sizeof(count), LoadStrU8(IDS_XFER_STOPPING));
    amount[0] = time[0] = 0;
    if (n.File > 0)
    {
        SalamanderGeneral->PrintDiskSizeU8(a, sizeof(a), CQuadWord().SetUI64((unsigned __int64)n.Done), 4);
        if (n.Total >= 0)
        {
            SalamanderGeneral->PrintDiskSizeU8(b, sizeof(b), CQuadWord().SetUI64((unsigned __int64)n.Total), 4);
            _snprintf_s(amount, _TRUNCATE, LoadStrU8(Move ? IDS_XFER_MOVED : IDS_XFER_COPIED), a, b);
        }
        else
            _snprintf_s(amount, _TRUNCATE, LoadStrU8(Move ? IDS_XFER_MOVEDONLY : IDS_XFER_COPIEDONLY), a);
        if (n.Speed >= 0)
        {
            SalamanderGeneral->PrintDiskSizeU8(a, sizeof(a), CQuadWord().SetUI64((unsigned __int64)n.Speed), 4);
            _snprintf_s(time, _TRUNCATE, LoadStrU8(IDS_XFER_SPEED), a);
            if (n.SecsLeft >= 0)
            {
                SalamanderGeneral->PrintTimeLeftU8(a, sizeof(a), CQuadWord().SetUI64((unsigned __int64)n.SecsLeft));
                _snprintf_s(b, _TRUNCATE, LoadStrU8(IDS_XFER_TIMELEFT), a);
                size_t len = strlen(time);
                _snprintf_s(time + len, sizeof(time) - len, _TRUNCATE, ", %s", b);
            }
        }
    }
    if (Dlg != NULL)
    {
        if (Count != NULL)
            Count->SetText(count);
        if (NameText != NULL && name != NULL)
            NameText->SetText(name);
        if (Amount != NULL)
            Amount->SetText(amount);
        if (Time != NULL)
            Time->SetText(time);
        SetBar(FileBar, n.FilePercent, &FileShown);
        SetBar(TotalBar, !planned ? -1 : n.TotalPercent, &TotalShown);
    }
#ifdef _DEBUG
    // probe seam (debug builds only): every look at the numbers is a line of the file TC_SFTP_PROBE_NUMBERS names
    static char file[MAX_PATH];
    static BOOL loaded = FALSE;
    if (!loaded)
    {
        loaded = TRUE;
        DWORD len = GetEnvironmentVariableA("TC_SFTP_PROBE_NUMBERS", file, sizeof(file));
        if (len == 0 || len >= sizeof(file))
            file[0] = 0;
    }
    FILE* f;
    if (file[0] != 0 && (f = _fsopen(file, "a", _SH_DENYNO)) != NULL)
    {
        fprintf(f, "%I64u\t%d\t%I64d\t%I64d\t%d\t%d\t%I64d\t%I64d\t%I64d\t%I64d\t%s\t%s\t%s\t%s\n", GetTickCount64(), Dlg != NULL, n.File, n.Files,
                n.FilePercent, n.TotalPercent, n.Done, n.Total, n.Speed, n.SecsLeft, count, name != NULL ? name : "", amount, time);
        fclose(f);
    }
#endif
    free(name);
}

INT_PTR CALLBACK CSFTPTransfer::DialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    INT_PTR themeResult;
    if (SFTPThemeDlgMsg(hwnd, msg, wParam, lParam, &themeResult))
        return themeResult;
    CSFTPTransfer* transfer = (CSFTPTransfer*)GetWindowLongPtr(hwnd, GWLP_USERDATA);
    switch (msg)
    {
    case WM_INITDIALOG:
        transfer = (CSFTPTransfer*)lParam;
        SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)transfer);
        transfer->Dlg = hwnd;
        transfer->Init();
        SalamanderGeneral->MultiMonCenterWindow(hwnd, GetParent(hwnd), TRUE);
        return TRUE; // the focus is on Cancel
    case WM_TIMER:
        if (transfer != NULL)
        {
            transfer->Refresh();
            // the menu of the window is open or its title bar is held: that loop ends when the worker waits or has ended
            if (transfer->Asked || WaitForSingleObject(transfer->Thread, 0) == WAIT_OBJECT_0)
            {
                EndMenu();
                SendMessage(hwnd, WM_CANCELMODE, 0, 0);
            }
        }
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDCANCEL && transfer != NULL) // the button, Esc, the close button of the title bar
            transfer->Cancel();
        return TRUE;
    }
    return FALSE;
}

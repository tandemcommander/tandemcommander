// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include <uxtheme.h>

#include "viewer.h"
#include "codetbl.h"
#include "salloopclose.h" // feature 515

#include "cfgdlg.h"
#include "dialogs.h"

// ****************************************************************************
// feature 015 (viewer.md): Unicode content encoding detection + decoding.
// The viewer keeps its byte-offset model; these helpers convert the raw file
// bytes to Unicode for rendering and column mapping when a Unicode encoding is
// active. They are self-contained and side-effect free.

// Strict UTF-8 validation of a byte range (rejects overlong forms, surrogates,
// out-of-range code points). A trailing truncated multi-byte sequence (the
// sample cut mid-character) is tolerated - it does not make an otherwise valid
// UTF-8 sample fail.
static BOOL ViewerIsValidUTF8(const unsigned char* p, int len)
{
    int i = 0;
    while (i < len)
    {
        unsigned char c = p[i];
        if (c < 0x80)
        {
            i++;
            continue;
        }
        int n;              // number of continuation bytes
        unsigned int minCP; // smallest code point legal for this length (reject overlong)
        unsigned int cp;
        if ((c & 0xE0) == 0xC0)
        {
            n = 1;
            minCP = 0x80;
            cp = c & 0x1F;
        }
        else if ((c & 0xF0) == 0xE0)
        {
            n = 2;
            minCP = 0x800;
            cp = c & 0x0F;
        }
        else if ((c & 0xF8) == 0xF0)
        {
            n = 3;
            minCP = 0x10000;
            cp = c & 0x07;
        }
        else
            return FALSE; // lone continuation byte or 5/6-byte form
        if (i + n >= len)
            return TRUE; // sequence truncated by the sample boundary - accept
        for (int k = 1; k <= n; k++)
        {
            unsigned char cc = p[i + k];
            if ((cc & 0xC0) != 0x80)
                return FALSE;
            cp = (cp << 6) | (cc & 0x3F);
        }
        if (cp < minCP || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
            return FALSE; // overlong, out of range, or UTF-16 surrogate
        i += n + 1;
    }
    return TRUE;
}

int ViewerDetectEncoding(const unsigned char* buf, int len, int* bomLen)
{
    if (bomLen != NULL)
        *bomLen = 0;
    if (buf == NULL || len <= 0)
        return VCE_LEGACY;
    // 1) BOM
    if (len >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF)
    {
        if (bomLen != NULL)
            *bomLen = 3;
        return VCE_UTF8;
    }
    if (len >= 2 && buf[0] == 0xFF && buf[1] == 0xFE)
    {
        if (bomLen != NULL)
            *bomLen = 2;
        return VCE_UTF16LE;
    }
    if (len >= 2 && buf[0] == 0xFE && buf[1] == 0xFF)
    {
        if (bomLen != NULL)
            *bomLen = 2;
        return VCE_UTF16BE;
    }
    // 2) no BOM: valid UTF-8 (must contain at least one multi-byte sequence to
    //    prefer it over plain ASCII/legacy - pure ASCII stays VCE_LEGACY so its
    //    rendering is byte-for-byte identical to before). A NUL byte marks the
    //    sample as binary (keeps FR-009: a binary file that happens to be valid
    //    UTF-8 is not forced to text - it falls through to the binary/hex path).
    BOOL hasHighByte = FALSE;
    for (int i = 0; i < len; i++)
    {
        if (buf[i] == 0)
            return VCE_LEGACY; // binary
        if (buf[i] >= 0x80)
            hasHighByte = TRUE;
    }
    if (hasHighByte && ViewerIsValidUTF8(buf, len))
        return VCE_UTF8;
    return VCE_LEGACY;
}

int ViewerDecodeChar(const unsigned char* p, int avail, int enc, WCHAR out[2], int* nWchars)
{
    *nWchars = 1;
    if (avail <= 0)
    {
        out[0] = L' ';
        return 0;
    }
    if (enc == VCE_UTF16LE || enc == VCE_UTF16BE)
    {
        if (avail < 2)
        {
            out[0] = 0xFFFD;
            return 1; // odd trailing byte - one byte, replacement
        }
        WCHAR w = (enc == VCE_UTF16LE) ? (WCHAR)(p[0] | (p[1] << 8))
                                       : (WCHAR)(p[1] | (p[0] << 8));
        out[0] = w;
        return 2;
    }
    // UTF-8
    unsigned char c = p[0];
    if (c < 0x80)
    {
        out[0] = (WCHAR)c;
        return 1;
    }
    int n;
    unsigned int minCP, cp;
    if ((c & 0xE0) == 0xC0)
    {
        n = 1;
        minCP = 0x80;
        cp = c & 0x1F;
    }
    else if ((c & 0xF0) == 0xE0)
    {
        n = 2;
        minCP = 0x800;
        cp = c & 0x0F;
    }
    else if ((c & 0xF8) == 0xF0)
    {
        n = 3;
        minCP = 0x10000;
        cp = c & 0x07;
    }
    else
    {
        out[0] = 0xFFFD;
        return 1; // invalid lead byte
    }
    if (avail < n + 1)
        return 0; // incomplete - caller must supply more bytes
    for (int k = 1; k <= n; k++)
    {
        if ((p[k] & 0xC0) != 0x80)
        {
            out[0] = 0xFFFD;
            return 1; // bad continuation - resync one byte at a time
        }
        cp = (cp << 6) | (p[k] & 0x3F);
    }
    if (cp < minCP || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
    {
        out[0] = 0xFFFD;
        return 1;
    }
    if (cp >= 0x10000) // beyond BMP -> surrogate pair (two display units)
    {
        cp -= 0x10000;
        out[0] = (WCHAR)(0xD800 + (cp >> 10));
        out[1] = (WCHAR)(0xDC00 + (cp & 0x3FF));
        *nWchars = 2;
    }
    else
        out[0] = (WCHAR)cp;
    return n + 1;
}

// ****************************************************************************

struct CTVData
{
    int Left, Top, Width, Height;
    CViewerWindow* View;
    const char* Name;
    UINT ShowCmd;
    BOOL Success;
    const char* Caption;
    BOOL WholeCaption;
};

HANDLE ViewerContinue = NULL;

void ThreadViewerMessageLoopBodyAux()
{
    __try
    {
        OleUninitialize();
        //    CoUninitialize();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        OCUExceptionHasOccured++;
    }
}

unsigned ThreadViewerMessageLoopBody(void* parameter)
{
    CALL_STACK_MESSAGE1("ThreadViewerMessageLoopBody(): (text/hex viewer)");
    SetThreadNameInVCAndTrace("Viewer");
    TRACE_I("Begin");
    //  TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 1");
    CTVData* data = (CTVData*)parameter;
    CViewerWindow* view = data->View;
    // feature 013: the file name/caption may be a long path (feature 012 now
    // hands the full name to the viewer); the internal viewer/file APIs accept
    // it, so these must be SAL-sized (the strcpy below overran a MAX_PATH stack
    // buffer = the F3 crash)
    // feature 525: on the heap; low memory or a longer name = the viewer is not opened
    CSalMaxPathBuffer name;
    CSalHeapString captionBuf;
    if (name.Get() == NULL || strlen(data->Name) >= (size_t)name.Size() ||
        data->Caption != NULL && !captionBuf.Copy(data->Caption))
    {
        TRACE_E(LOW_MEMORY);
        data->Success = FALSE;
        data = NULL;              // no longer valid afterwards
        SetEvent(ViewerContinue); // let the main thread continue
        return 1;
    }
    strcpy(name, data->Name);
    const char* caption = NULL;
    BOOL wholeCaption = FALSE;
    if (data->Caption != NULL)
    {
        caption = captionBuf.Get();
        wholeCaption = data->WholeCaption;
    }
    UINT showCmd = data->ShowCmd;

    //  TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 2");
    //  CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 2");
    data->Success = /*CoInitialize(NULL) == S_OK &&*/ OleInitialize(NULL) == S_OK;

    // feature 512 (F-03): the shared menu in the current theme before the window measures its bar
    ViewerMenuSyncTheme();
    //  TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 3 succes="<<data->Success);
    //  CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 3");

    // feature 515 (second opinion, review 2): the window's creation and first show are the viewer's own code too - a close
    // dispatched while they wait on another thread (an incoming sent message) is pending until OpenViewedFile ends
    SalNestedEnter(ViewerThreadNestedClose());
    if (data->Success &&
        view->CreateEx(Configuration.AlwaysOnTop ? WS_EX_TOPMOST : 0,
                       CVIEWERWINDOW_CLASSNAME,
                       LoadStr(IDS_VIEWERTITLE),
                       WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_HSCROLL,
                       data->Left,
                       data->Top,
                       data->Width,
                       data->Height,
                       NULL,
                       ViewerMenu,
                       HInstance,
                       view) != NULL)
    {
        //    TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 4");
        //    CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 4");
        view->SetObjectOrigin(ooAllocated); // switch from ooStatic because the window was created successfully
        data->Success = TRUE;
        ViewerMenuWindowCreated(view->HWindow); // feature 512 (F-03): the dark bar's items measured
        // feature 028: dark title bar + class background + scrollbars before
        // the first show
        if (IsDarkThemeActive())
        {
            ThemeUpdateWindowClassBackground(view->HWindow, COLOR_WINDOW);
            ThemeApplyToTopLevel(view->HWindow);
            SetWindowTheme(view->HWindow, L"DarkMode_Explorer", NULL);
        }
        // show the window immediately so it does not annoyingly "pop up" later
        //    TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 5");
        //    CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 5");
        ShowWindow(view->HWindow, showCmd);
        //    TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 6");
        //    CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 6");
        SetForegroundWindow(view->HWindow); // bug from 1.6 beta 1
                                            //    TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 7");
                                            //    CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 7");
        UpdateWindow(view->HWindow);
        //    TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 8");
        //    CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 8");
    }
    else
        data->Success = FALSE;
    SalNestedLeave(ViewerThreadNestedClose());

    //  TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 9");
    //  CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 9");
    BOOL ok = data->Success;
    data = NULL;              // no longer valid afterwards
    SetEvent(ViewerContinue); // let the main thread continue
                              //  TRACE_I("MoresStanislav: ThreadViewerMessageLoopBody 10");
                              //  CALL_STACK_MESSAGE1("MoresStanislav: ThreadViewerMessageLoopBody 10");

    if (ok) // if the window was created, run the application loop
    {
        CALL_STACK_MESSAGE1("ThreadViewerMessageLoopBody::message_loop");
        HWND viewHWindow = view->HWindow; // because WM_QUIT leaves the window object unallocated
        // feature 515: a close request that arrived inside a loop of the viewer's own code (its
        // long-line question during this OpenViewedFile, any box, dialog or menu) is pending; it is carried
        // out here, where none of the viewer's code is on the stack - as a WM_CLOSE at depth 1, the
        // same close as before (settings saved at WM_DESTROY)
        CSalNestedCloseState* nested = ViewerThreadNestedClose();
        if (SalGetFullName(name, NULL, NULL, NULL, NULL, name.Size()))
        {
            CViewerNestedScope openScope; // OpenViewedFile is the viewer's own code like its window procedure
            view->OpenViewedFile(name, caption, wholeCaption);
        }
        if (SalNestedTakePending(nested) && IsWindow(viewHWindow))
            SendMessageW(viewHWindow, WM_CLOSE, 0, 0);

        MSG msg;
        // feature 154: wide, as the thread's main loop (093) - the code-page form turned a character
        // typed meanwhile into a Unicode field and outside the layout's code page into '?'
        while (GetMessageW(&msg, NULL, 0, 0))
        {
            if (!TranslateAcceleratorW(viewHWindow, ViewerTable, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (SalNestedTakePending(nested) && IsWindow(viewHWindow))
                SendMessageW(viewHWindow, WM_CLOSE, 0, 0);
        }
    }

    ThreadViewerMessageLoopBodyAux();

    TRACE_I("End");
    return ok ? 0 : 1;
}

unsigned ThreadViewerMessageLoopEH(void* param)
{
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        return ThreadViewerMessageLoopBody(param);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread ViewerMessageLoop: calling ExitProcess(1).");
        //    ExitProcess(1);
        TerminateProcess(GetCurrentProcess(), 1); // more forceful exit (this variant still executes some handlers)
        return 1;
    }
#endif // CALLSTK_DISABLE
}

DWORD WINAPI ThreadViewerMessageLoop(void* param)
{
    CCallStack stack;
    return ThreadViewerMessageLoopEH(param);
}

BOOL OpenViewer(const char* name, CViewType mode, int left, int top, int width, int height,
                UINT showCmd, BOOL returnLock, HANDLE* lock, BOOL* lockOwner,
                CSalamanderPluginViewerData* viewerData, int enumFileNamesSourceUID,
                int enumFileNamesLastFileIndex)
{
    CALL_STACK_MESSAGE11("OpenViewer(%s, %d, %d, %d, %d, %d, %u, %d, , , , %d, %d)",
                         name, mode, left, top, width, height, showCmd, returnLock,
                         enumFileNamesSourceUID, enumFileNamesLastFileIndex);
    CSalamanderPluginInternalViewerData* intViewerData = NULL;
    if (viewerData != NULL && viewerData->Size == sizeof(CSalamanderPluginInternalViewerData))
    {
        intViewerData = (CSalamanderPluginInternalViewerData*)viewerData;
        mode = (intViewerData->Mode == 0) ? vtText : vtHex;
    }
    CViewerWindow* view = new CViewerWindow(NULL, mode, NULL, FALSE, ooStatic,
                                            enumFileNamesSourceUID, enumFileNamesLastFileIndex);
    if (view != NULL)
    {
        CFindSetDialog findState(NULL /* ignored */, 0 /* ignored */, 0 /* ignored */);
        ViewerFindStateGet(findState); // feature 432: a copy taken under ViewerFindStateCS
        view->InitFindDialog(findState);
        if (returnLock)
        {
            *lock = view->GetLockObject();
            *lockOwner = TRUE;
        }
    }
    if (view != NULL && view->IsGood() && (!returnLock || *lock != NULL))
    {
        CTVData data;
        data.View = view;
        data.Left = left;
        data.Top = top;
        data.Width = width;
        data.Height = height;
        data.Name = name;
        data.ShowCmd = showCmd;
        data.Caption = intViewerData != NULL ? intViewerData->Caption : NULL;

        DWORD ThreadID;
        HANDLE loop = HANDLES(CreateThread(NULL, 0, ThreadViewerMessageLoop, &data, 0, &ThreadID));
        if (loop == NULL)
        {
            TRACE_E("Unable to start ViewerMessageLoop thread.");
            goto ERROR_TV_CREATE;
        }
        else
        {
            //      SetThreadPriority(loop, THREAD_PRIORITY_HIGHEST);
        }
        AddAuxThread(loop);                            // register the thread among existing viewers (terminate it on exit)
        WaitForSingleObject(ViewerContinue, INFINITE); // wait until the thread finishes its startup
        if (!data.Success)
            goto ERROR_TV_CREATE;
        return TRUE;
    }
    else
    {
        TRACE_E("Insufficient memory for viewer or unable to get font for viewer.");

    ERROR_TV_CREATE:

        if (view != NULL && returnLock && *lock != NULL)
            view->CloseLockObject();
        if (view != NULL)
            delete view;
        return FALSE;
    }
}

//*****************************************************************************
//
// RegExpErrorText
//
// error messages from regexp.cpp
//

// feature 527: the number of the last error of this thread - its text as UTF-8 is loaded by the number
// (converting the code-page text would keep its '?')
static thread_local CRegExpErrors LastRegExpError = reeNoError;

CRegExpErrors GetLastRegExpError()
{
    return LastRegExpError;
}

static int RegExpErrorTextID(CRegExpErrors err)
{
    switch (err)
    {
    case reeNoError:
        return IDS_REGEXPERROR1;
    case reeLowMemory:
        return IDS_REGEXPERROR2;
    case reeEmpty:
        return IDS_REGEXPERROR3;
    case reeTooBig:
        return IDS_REGEXPERROR4;
    case reeTooManyParenthesises:
        return IDS_REGEXPERROR5;
    case reeUnmatchedParenthesis:
        return IDS_REGEXPERROR6;
    case reeOperandCouldBeEmpty:
        return IDS_REGEXPERROR7;
    case reeNested:
        return IDS_REGEXPERROR8;
    case reeInvalidRange:
        return IDS_REGEXPERROR9;
    case reeUnmatchedBracket:
        return IDS_REGEXPERROR10;
    case reeFollowsNothing:
        return IDS_REGEXPERROR11;
    case reeTrailingBackslash:
        return IDS_REGEXPERROR12;
    case reeInternalDisaster:
        return IDS_REGEXPERROR13;
    default:
        return -1;
    }
}

const char* RegExpErrorText(CRegExpErrors err)
{
    LastRegExpError = err;
    int id = RegExpErrorTextID(err);
    return id != -1 ? LoadStr(id) : "";
}

const char* RegExpErrorTextU8(CRegExpErrors err)
{
    int id = RegExpErrorTextID(err);
    return id != -1 ? LoadStrU8(id) : "";
}

//
//*****************************************************************************
// CViewerWindow
//

void CViewerWindow::ConfigHasChanged()
{
    CALL_STACK_MESSAGE1("CViewerWindow::ConfigHasChanged()");
    BOOL fatalErr = FALSE;
    FileChanged(NULL, FALSE, fatalErr, FALSE); // restart viewer
    if (fatalErr)
        FatalFileErrorOccured();
    if (fatalErr || ExitTextMode)
        return;
    InvalidateRect(HWindow, NULL, FALSE);
}

__int64
CViewerWindow::Prepare(HANDLE* hFile, __int64 offset, __int64 bytes, BOOL& fatalErr)
{
    fatalErr = FALSE;
    if (Seek <= offset)
        if (Seek + Loaded >= offset + bytes)
            return bytes; // o.k.
        else
        {
            if (Seek + Loaded == FileSize) // data loaded up to the end of the file
                if (Seek + Loaded > offset)
                    return Seek + Loaded - offset;
                else
                    return 0; // end of file

            if (offset + bytes - (Seek + Loaded) < VIEW_BUFFER_SIZE / 2 &&
                (Loaded <= VIEW_BUFFER_SIZE / 2 ||
                 Seek + VIEW_BUFFER_SIZE / 2 <= offset))
            {
                if (!LoadBehind(hFile))
                    fatalErr = TRUE;
            }
            else
            {
                Seek = offset;
                Loaded = 0;
                if (!LoadBehind(hFile))
                    fatalErr = TRUE;
            }
        }
    else // offset < Seek
    {
        if (Seek - offset < VIEW_BUFFER_SIZE / 2)
        {
            if (!LoadBefore(hFile))
                fatalErr = TRUE;
        }
        else
        {
            Seek = offset;
            Loaded = 0;
            if (!LoadBehind(hFile))
                fatalErr = TRUE;
        }
    }
    if (Seek <= offset)
        if (Seek + Loaded >= offset + bytes)
            return bytes; // o.k.
        else
            return Seek + Loaded > offset ? Seek + Loaded - offset : 0; // shortened
    else
        return 0; // nothing is usable (because the beginning was not loaded)
}

void CViewerWindow::CodeCharacters(unsigned char* start, unsigned char* end)
{
    if (UseCodeTable)
    {
        unsigned char* s = start - 1;
        while (++s < end)
            *s = CodeTable[*s];
    }
}

BOOL CViewerWindow::LoadBefore(HANDLE* hFile)
{
    CALL_STACK_MESSAGE1("CViewerWindow::LoadBefore()");
    if (FileName == NULL)
        return FALSE;

    HANDLE file;
    if (hFile == NULL || *hFile == NULL)
    {
        file = SalCreateFile(FileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                             OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        if (hFile != NULL && file != INVALID_HANDLE_VALUE)
            *hFile = file;
    }
    else
        file = *hFile;

    if (file != INVALID_HANDLE_VALUE)
    {
        CQuadWord size;
        DWORD err;
        BOOL haveSize = SalGetFileSize(file, size, err);
        if (!haveSize || size.Value != (unsigned __int64)FileSize) // error or file change
        {
            TRACE_I("The size of the viewed file has changed or some error occured.");
            // PostMessage(HWindow, WM_COMMAND, CM_REREADFILE, 0);  // legacy, unnecessary: it causes a "fatal error" and triggers a repaint
            Seek = Loaded = 0;
            if (hFile == NULL) // if the caller does not close the handle, it is up to us
                HANDLES(CloseHandle(file));
            return FALSE;
        }
        int read;
        if (Seek >= VIEW_BUFFER_SIZE / 2)
            read = VIEW_BUFFER_SIZE / 2;
        else
            read = (int)Seek;
        if (read == 0)
        {
            TRACE_E("Incorrect call to LoadBefore.");
            if (hFile == NULL) // if the caller does not close the handle, it is up to us
                HANDLES(CloseHandle(file));
            return FALSE;
        }
        if (Loaded > 0)
        {
            int space = VIEW_BUFFER_SIZE - read;
            memmove(Buffer + read, Buffer, (int)((space < Loaded) ? (Loaded = space) : Loaded));
            Seek -= read;
        }
        DWORD readed;
        BOOL ret;
        BOOL kill = FALSE; // TRUE means that FileName will be cleared on error
        CQuadWord resSeek;
        resSeek.SetUI64(Seek); // note, the seek for SetFilePointer is a signed value
        resSeek.LoDWord = SetFilePointer(file, resSeek.LoDWord, (PLONG)&resSeek.HiDWord, FILE_BEGIN);
        err = GetLastError();

        if ((resSeek.LoDWord != INVALID_SET_FILE_POINTER || err == NO_ERROR) && // no error
            resSeek.Value == (unsigned __int64)Seek)                            // the current file offset matches
        {
            if (ReadFile(file, Buffer, read, &readed, NULL))
            {
                if (readed != (DWORD)read)
                {
                    InvalidateRect(HWindow, NULL, FALSE);
                    Seek = Loaded = 0; // data in Buffer may be corrupted; invalidate them so nothing uses them while the message box is shown
                    kill = SalMessageBoxViewerPaintBlocked(HWindow, LoadStr(IDS_VIEWER_UNKNOWNERR),
                                                           LoadStr(IDS_ERRORREADINGFILE),
                                                           MB_RETRYCANCEL | MB_ICONEXCLAMATION) == IDCANCEL;
                    ret = FALSE;
                    Seek = Loaded = 0; // some data might have been loaded while the message box was shown, so invalidate Buffer again
                }
                else
                {
                    CodeCharacters(Buffer, Buffer + read);
                    Loaded += readed;
                    ret = TRUE;
                }
            }
            else
            {
                DWORD err2 = GetLastError();
                InvalidateRect(HWindow, NULL, FALSE);
                Seek = Loaded = 0; // data in Buffer may be corrupted; invalidate them so nothing uses them while the message box is shown
                kill = SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(err2), LoadStr(IDS_ERRORREADINGFILE),
                                                       MB_RETRYCANCEL | MB_ICONEXCLAMATION) == IDCANCEL;
                ret = FALSE;
                Seek = Loaded = 0; // some data might have been loaded while the message box was shown, so invalidate Buffer again
            }
        }
        else
        {
            InvalidateRect(HWindow, NULL, FALSE);
            Seek = Loaded = 0; // data in Buffer may be corrupted; invalidate them so nothing uses them while the message box is shown
            kill = SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(err), LoadStr(IDS_ERRORREADINGFILE),
                                                   MB_RETRYCANCEL | MB_ICONEXCLAMATION) == IDCANCEL;
            ret = FALSE;
            Seek = Loaded = 0; // some data might have been loaded while the message box was shown, so invalidate Buffer again
        }
        if (hFile == NULL) // if the caller does not close the handle, it is up to us
            HANDLES(CloseHandle(file));

        if (!ret && kill) // possibly end working with this file
        {
            free(FileName);
            FileName = NULL;
            if (Caption != NULL)
            {
                free(Caption);
                Caption = NULL;
            }
            if (Lock != NULL)
            {
                SetEvent(Lock);
                Lock = NULL; // from now on it is up to the disk cache
            }
            SetWindowText(HWindow, LoadStr(IDS_VIEWERTITLE));
            InvalidateRect(HWindow, NULL, FALSE);
        }

        return ret;
    }
    else
    {
        DWORD err = GetLastError();
        Seek = Loaded = 0;
        free(FileName);
        FileName = NULL;
        if (Caption != NULL)
        {
            free(Caption);
            Caption = NULL;
        }
        if (Lock != NULL)
        {
            SetEvent(Lock);
            Lock = NULL; // from now on it is up to the disk cache
        }
        SetWindowText(HWindow, LoadStr(IDS_VIEWERTITLE));
        InvalidateRect(HWindow, NULL, FALSE);
        SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(err), LoadStr(IDS_ERRORREADINGFILE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
}

BOOL CViewerWindow::LoadBehind(HANDLE* hFile)
{
    CALL_STACK_MESSAGE1("CViewerWindow::LoadBehind()");
    if (FileName == NULL)
        return FALSE;

    HANDLE file;
    if (hFile == NULL || *hFile == NULL)
    {
        file = SalCreateFile(FileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                             FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        if (hFile != NULL && file != INVALID_HANDLE_VALUE)
            *hFile = file;
    }
    else
        file = *hFile;

    if (file != INVALID_HANDLE_VALUE)
    {
        CQuadWord size;
        DWORD err;
        BOOL haveSize = SalGetFileSize(file, size, err);
        if (!haveSize || size.Value != (unsigned __int64)FileSize) // error or file change
        {
            TRACE_I("The size of the viewed file has changed or some error occured.");
            // PostMessage(HWindow, WM_COMMAND, CM_REREADFILE, 0);  // legacy, unnecessary: it causes a "fatal error" and triggers a repaint
            Seek = Loaded = 0;
            if (hFile == NULL) // if the caller does not close the handle, it is up to us
                HANDLES(CloseHandle(file));
            return FALSE;
        }
        int read;
        if (FileSize - (Seek + Loaded) >= VIEW_BUFFER_SIZE / 2)
            read = VIEW_BUFFER_SIZE / 2;
        else
            read = (int)(FileSize - (Seek + Loaded));
        if (read == 0)
        {
            if (hFile == NULL) // if the caller does not close the handle, it is up to us
                HANDLES(CloseHandle(file));
            return FALSE;
        }
        DWORD readed; // first the offset into Buffer, then the number of bytes read
        __int64 seekEnd = Seek + Loaded;
        if (Loaded > 0)
        {
            int space = VIEW_BUFFER_SIZE - read;
            if (space < Loaded)
            {
                memmove(Buffer, Buffer + (Loaded - space), space);
                Loaded = (readed = space);
                Seek = seekEnd - Loaded;
            }
            else
                readed = (int)Loaded;
        }
        else
            readed = 0;
        BOOL ret;
        BOOL kill = FALSE; // TRUE means that FileName will be set to NULL on error

        CQuadWord resSeek;
        resSeek.SetUI64(seekEnd); // note, the seek for SetFilePointer is a signed value
        resSeek.LoDWord = SetFilePointer(file, resSeek.LoDWord, (PLONG)&resSeek.HiDWord, FILE_BEGIN);
        err = GetLastError();
        if ((resSeek.LoDWord != INVALID_SET_FILE_POINTER || err == NO_ERROR) && // no error
            resSeek.Value == (unsigned __int64)seekEnd)                         // the current file offset matches
        {
            if (ReadFile(file, Buffer + readed, read, &readed, NULL))
            {
                if (readed != (DWORD)read)
                {
                    TRACE_I("CViewerWindow::LoadBehind(): ReadFile returned " << (DWORD)readed << " instead of " << (DWORD)read);
                    InvalidateRect(HWindow, NULL, FALSE);
                    Seek = Loaded = 0; // data in Buffer may be corrupted; invalidate them so nothing uses them while the message box is shown
                    kill = SalMessageBoxViewerPaintBlocked(HWindow, LoadStr(IDS_VIEWER_UNKNOWNERR), LoadStr(IDS_ERRORREADINGFILE),
                                                           MB_RETRYCANCEL | MB_ICONEXCLAMATION) == IDCANCEL;
                    ret = FALSE;
                    Seek = Loaded = 0; // some data might have been loaded while the message box was shown, so invalidate Buffer again
                }
                else
                {
                    CodeCharacters(Buffer + Loaded, Buffer + Loaded + read);
                    Loaded += readed;
                    ret = TRUE;
                }
            }
            else
            {
                DWORD err2 = GetLastError();
                InvalidateRect(HWindow, NULL, FALSE);
                Seek = Loaded = 0; // data in Buffer may be corrupted; invalidate them so nothing uses them while the message box is shown
                kill = SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(err2), LoadStr(IDS_ERRORREADINGFILE),
                                                       MB_RETRYCANCEL | MB_ICONEXCLAMATION) == IDCANCEL;
                ret = FALSE;
                Seek = Loaded = 0; // some data might have been loaded while the message box was shown, so invalidate Buffer again
            }
        }
        else
        {
            DWORD err2 = GetLastError();
            InvalidateRect(HWindow, NULL, FALSE);
            Seek = Loaded = 0; // data in Buffer may be corrupted; invalidate them so nothing uses them while the message box is shown
            kill = SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(err2), LoadStr(IDS_ERRORREADINGFILE),
                                                   MB_RETRYCANCEL | MB_ICONEXCLAMATION) == IDCANCEL;
            ret = FALSE;
            Seek = Loaded = 0; // some data might have been loaded while the message box was shown, so invalidate Buffer again
        }
        if (hFile == NULL) // if the caller does not close the handle, it is up to us
            HANDLES(CloseHandle(file));

        if (!ret && kill) // possibly end working with this file
        {
            free(FileName);
            FileName = NULL;
            if (Caption != NULL)
            {
                free(Caption);
                Caption = NULL;
            }
            if (Lock != NULL)
            {
                SetEvent(Lock);
                Lock = NULL; // from now on it is up to the disk cache
            }
            SetWindowText(HWindow, LoadStr(IDS_VIEWERTITLE));
            InvalidateRect(HWindow, NULL, FALSE);
        }

        return ret;
    }
    else
    {
        DWORD err = GetLastError();
        Seek = Loaded = 0;
        free(FileName);
        FileName = NULL;
        if (Caption != NULL)
        {
            free(Caption);
            Caption = NULL;
        }
        if (Lock != NULL)
        {
            SetEvent(Lock);
            Lock = NULL; // from now on it is up to the disk cache
        }
        SetWindowText(HWindow, LoadStr(IDS_VIEWERTITLE));
        InvalidateRect(HWindow, NULL, FALSE);
        SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(err), LoadStr(IDS_ERRORREADINGFILE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
}

void CViewerWindow::HeightChanged(BOOL& fatalErr)
{
    CALL_STACK_MESSAGE1("CViewerWindow::HeightChanged()");
    fatalErr = FALSE;
    switch (Type)
    {
    case vtHex:
    {
        MaxSeekY = max(0, max(0, FileSize - 1) / 16 + 1 - max(1, Height / CharHeight)) * 16;
        break;
    }

    case vtText:
    {
        MaxSeekY = FindSeekBefore(FileSize, max(Height / CharHeight, 1), fatalErr);
        break;
    }
    }
}

void CViewerWindow::OpenViewedFile(const char* file, const char* caption, BOOL wholeCaption)
{
    CALL_STACK_MESSAGE3("CViewerWindow::OpenViewedFile(%s, %s)", file, caption);
    // long-path: use the `file` argument directly; no fixed MAX_PATH intermediate
    // buffer (the name/path may exceed MAX_PATH, so an intermediate would overrun)

    if (Caption != NULL)
    {
        free(Caption);
        Caption = NULL;
    }
    if (caption != NULL)
    {
        Caption = DupStr(caption);
        WholeCaption = wholeCaption;
    }
    else
        WholeCaption = FALSE;
    if (FileName != NULL)
        free(FileName);
    FileName = (char*)malloc(strlen(file) + 1);
    if (FileName != NULL)
        strcpy(FileName, file);
    TooBigSelAction = 0;
    CanSwitchToHex = TRUE;
    CanSwitchQuietlyToHex = TRUE;
    OriginX = 0;
    SeekY = 0;
    ExitTextMode = FALSE;
    ForceTextMode = FALSE;
    CodeType = 0;
    UseCodeTable = FALSE;
    BOOL fatalErr = FALSE;
    FileChanged(NULL, FALSE, fatalErr, TRUE);
    if (fatalErr)
        FatalFileErrorOccured();
    if (fatalErr || ExitTextMode)
    {
        CanSwitchQuietlyToHex = FALSE;
        return;
    }
    if (FileName == NULL)
        SetWindowText(HWindow, LoadStr(IDS_VIEWERTITLE));
    else
        SetViewerCaption();
    InvalidateRect(HWindow, NULL, FALSE);
    UpdateWindow(HWindow);
    CanSwitchQuietlyToHex = FALSE;
}

void CViewerWindow::ReleaseMouseDrag()
{
    if (MouseDrag)
    {
        ReleaseCapture();
        KillTimer(HWindow, IDT_AUTOSCROLL);
        MouseDrag = FALSE;
        EndSelectionPrefX = -1;
    }
}

int CViewerWindow::SalMessageBoxViewerPaintBlocked(HWND hParent, LPCTSTR lpText, LPCTSTR lpCaption, UINT uType)
{
    BOOL oldEnablePaint = EnablePaint;
    // showing a message box triggers Paint = reading the file = more errors,
    // therefore disable Paint = only the viewer background will be cleared (e.g., parts of the file already displayed)
    EnablePaint = FALSE;
    int res = SalMessageBox(hParent, lpText, lpCaption, uType);
    EnablePaint = oldEnablePaint;
    return res;
}

void CViewerWindow::FileChanged(HANDLE file, BOOL testOnlyFileSize, BOOL& fatalErr,
                                BOOL detectFileType, BOOL* calledHeightChanged)
{
    CALL_STACK_MESSAGE3("CViewerWindow::FileChanged(, %d, , %d,)", testOnlyFileSize, detectFileType);
    fatalErr = FALSE;
    if (calledHeightChanged != NULL)
        *calledHeightChanged = FALSE;
    if (FileName == NULL)
        return;

    char* s = strrchr(FileName, '\\');
    char* namePart = FileName;
    if (s != NULL)
    {
        namePart = s + 1;
        if (CurrentDir.Copy(FileName)) // low memory: empty, the open dialog starts in its own folder
            CurrentDir.Get()[(s - FileName) + 1] = 0;
    }
    else
        CurrentDir.Free();

    BOOL close;
    if (file == NULL)
    {
        file = SalCreateFile(FileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                             FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        close = TRUE;
    }
    else
        close = FALSE;

    if (file != INVALID_HANDLE_VALUE)
    {
        __int64 oldFS = FileSize;
        CQuadWord size;
        DWORD err;
        BOOL haveSize = SalGetFileSize(file, size, err);
        FileSize = size.Value;
        if (!haveSize ||                               // error while determining the file size
            size >= CQuadWord(0xFFFFFFFF, 0x7FFFFFFF)) // file too large (> 8 EB)
        {
            Seek = 0;
            Loaded = 0;
            FileSize = 0;
            FindOffset = 0;
            StartSelection = EndSelection = -1;
            ReleaseMouseDrag();
            FirstLineSize = LastLineSize = ViewSize = 0;
            LastFindSeekY = -1;
            free(FileName);
            FileName = NULL;
            if (Caption != NULL)
            {
                free(Caption);
                Caption = NULL;
            }
            if (Lock != NULL)
            {
                SetEvent(Lock);
                Lock = NULL; // from now on it is up to the disk cache
            }
            SetWindowText(HWindow, LoadStr(IDS_VIEWERTITLE));
            InvalidateRect(HWindow, NULL, FALSE);
            SalMessageBoxViewerPaintBlocked(HWindow, err == NO_ERROR ? LoadStr(IDS_UNABLETOVIEWFILENT) : GetErrorText(err),
                                            LoadStr(IDS_ERRORREADINGFILE), MB_OK | MB_ICONEXCLAMATION);
            fatalErr = TRUE;
        }
        else
        {
            if (!testOnlyFileSize || FileSize != oldFS)
            {
                Seek = 0;
                Loaded = 0;
                FindOffset = 0;
                StartSelection = EndSelection = -1;
                ResetFindOffsetOnNextPaint = TRUE;
                ReleaseMouseDrag();
                FirstLineSize = LastLineSize = ViewSize = 0;
                LastFindSeekY = -1;

                if (detectFileType)
                {
                    int defViewMode = DefViewMode; // (0=Auto-Select)
                    if (defViewMode == 0)
                    {
                        // the exceptions apply only when Auto-Select is active
                        if (Configuration.TextModeMasks.AgreeMasks(namePart, NULL))
                        {
                            defViewMode = 1;               // Text
                            CanSwitchQuietlyToHex = FALSE; // if we force Text mode, prompt before switching to Hex
                        }
                        else if (Configuration.HexModeMasks.AgreeMasks(namePart, NULL))
                            defViewMode = 2; // Hex
                    }
                    else
                    {
                        if (defViewMode == 1)
                            CanSwitchQuietlyToHex = FALSE; // if we force Text mode, prompt before switching to Hex
                    }

                    // feature 015 (viewer.md): detect a Unicode content encoding
                    // (BOM, else valid UTF-8) up front, independent of the legacy
                    // code-page auto-select. A positive detection means the file
                    // is text, is rendered wide, and the single-byte CodeTable is
                    // bypassed. UTF-16 in particular must force text mode because
                    // the legacy binary heuristic would see its NUL bytes as binary.
                    ContentEncoding = VCE_LEGACY;
                    ContentBOMLen = 0;
                    if (defViewMode != 2) // not forced Hex
                    {
                        BOOL uniErr = FALSE;
                        int uniLen = (int)Prepare(NULL, 0, RECOGNIZE_FILE_TYPE_BUFFER_LEN, uniErr);
                        if (!uniErr && uniLen > 0)
                        {
                            int bom = 0;
                            int enc = ViewerDetectEncoding(Buffer, uniLen, &bom);
                            // UTF-8 is rendered wide here. UTF-16 correct rendering
                            // additionally needs the EOL/line scanner to be 16-bit
                            // aware (its LF is 0x0A00); until that follow-up lands,
                            // leave UTF-16 to the existing path (shown as hex) so it
                            // is not rendered worse than before.
                            if (enc == VCE_UTF8)
                            {
                                ContentEncoding = enc;
                                ContentBOMLen = bom;
                                Type = vtText;
                                CodeType = 0; // Unicode overrides the single-byte table
                                UseCodeTable = FALSE;
                            }
                        }
                    }

                    int len;
                    BOOL fatalErr2 = FALSE;
                    if (CodePageAutoSelect || defViewMode == 0)
                        len = (int)Prepare(NULL, 0, RECOGNIZE_FILE_TYPE_BUFFER_LEN, fatalErr2);
                    else
                        len = 0;
                    if (CodePageAutoSelect && fatalErr2)
                        fatalErr = TRUE;
                    else // when Auto-Select picks the view mode (defViewMode == 0) we ignore a Prepare error here; a bit odd, no idea why ;-) Petr
                    {
                        // with Auto-Select enabled and enough data for the heuristics,
                        // try to find a suitable conversion table
                        if (len > 0 && (defViewMode == 0 || CodePageAutoSelect))
                        {
                            BOOL isText;
                            char codePage[101];
                            char recBuf[RECOGNIZE_FILE_TYPE_BUFFER_LEN]; // to be safe, copy the data from Buffer into recBuf
                            int recLen = min(len, RECOGNIZE_FILE_TYPE_BUFFER_LEN);
                            memcpy(recBuf, (char*)Buffer, recLen);
                            BOOL oldEnablePaint = EnablePaint;
                            // displaying a message box triggers Paint = reads the file = produces more errors,
                            // so disable Paint, which only clears the viewer background (e.g., the parts already displayed)
                            EnablePaint = FALSE;
                            RecognizeFileType(HWindow, recBuf, recLen, FALSE, &isText, codePage);
                            EnablePaint = oldEnablePaint;
                            if (defViewMode == 0 && ContentEncoding == VCE_LEGACY)
                            {
                                if (isText)
                                    Type = vtText;
                                else
                                    Type = vtHex;
                            }
                            if (CodePageAutoSelect && ContentEncoding == VCE_LEGACY)
                            {
                                if (isText && defViewMode != 2)
                                {
                                    int c = CodeTables.GetConversionToWinCodePage(codePage);
                                    if (CodeTables.Valid(c))
                                        SetCodeType(c);
                                    else // conversion "none"
                                    {
                                        CodeType = 0;
                                        UseCodeTable = FALSE;
                                    }
                                }
                            }
                        }
                        if (defViewMode == 1)
                            Type = vtText;
                        else if (defViewMode == 2)
                            Type = vtHex;
                        // if auto-select is off, fall back to the default conversion
                        // (but not when a Unicode encoding was detected - it wins)
                        if (!CodePageAutoSelect && ContentEncoding == VCE_LEGACY)
                        {
                            int defCodeType;
                            if (!CodeTables.GetCodeType(DefaultConvert, defCodeType))
                                defCodeType = 0;
                            if (CodeTables.Valid(defCodeType))
                                SetCodeType(defCodeType);
                            else // conversion "none"
                            {
                                CodeType = 0;
                                UseCodeTable = FALSE;
                            }
                        }
                    }
                }

                if (!fatalErr)
                {
                    HeightChanged(fatalErr);
                    if (calledHeightChanged != NULL)
                        *calledHeightChanged = TRUE;
                    if (!fatalErr && !ExitTextMode)
                        FindNewSeekY(SeekY, fatalErr);
                }
            }
        }
        if (close)
            HANDLES(CloseHandle(file));
    }
    else
    {
        DWORD err = GetLastError();
        Seek = 0;
        Loaded = 0;
        FileSize = 0;
        FindOffset = 0;
        StartSelection = EndSelection = -1;
        ReleaseMouseDrag();
        FirstLineSize = LastLineSize = ViewSize = 0;
        LastFindSeekY = -1;
        free(FileName);
        FileName = NULL;
        if (Caption != NULL)
        {
            free(Caption);
            Caption = NULL;
        }
        if (Lock != NULL)
        {
            SetEvent(Lock);
            Lock = NULL; // from now on it is up to the disk cache
        }
        SetWindowText(HWindow, LoadStr(IDS_VIEWERTITLE));
        InvalidateRect(HWindow, NULL, FALSE);
        if (IsWindowVisible(HWindow)) // safeguard against a message box when closing the viewer while the viewed file is being overwritten
            SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(err), LoadStr(IDS_ERRORREADINGFILE), MB_OK | MB_ICONEXCLAMATION);
        fatalErr = TRUE;
    }
}

void CViewerWindow::FatalFileErrorOccured(DWORD repeatCmd)
{
    // try to set the internal viewer state so no further error occurs before
    // WM_USER_VIEWERREFRESH arrives
    WaitForViewerRefresh = TRUE;
    LastSeekY = SeekY;
    LastOriginX = OriginX;
    RepeatCmdAfterRefresh = repeatCmd;

    Seek = 0;
    Loaded = 0;
    OriginX = 0;
    SeekY = 0;
    MaxSeekY = 0;
    FileSize = 0;
    ViewSize = 0;
    FirstLineSize = 0;
    LastLineSize = 0;
    StartSelection = -1;
    EndSelection = -1;
    ReleaseMouseDrag();
    FindOffset = 0;
    LastFindSeekY = -1;
    LastFindOffset = 0;
    ScrollToSelection = FALSE;
    LineOffset.DestroyMembers();
    EnableSetScroll = TRUE;
    PostMessage(HWindow, WM_USER_VIEWERREFRESH, 0, 0);
}

BOOL CViewerWindow::FindNextEOL(HANDLE* hFile, __int64 seek, __int64 maxSeek, __int64& lineEnd, __int64& nextLineBegin, BOOL& fatalErr)
{
    CALL_STACK_MESSAGE_NONE
    // CALL_STACK_MESSAGE3("CViewerWindow::FindNextEOL(%g, %g, , ,)", (double)seek, (double)maxSeek);
    unsigned char *s, *end;
    __int64 cr = -2; // offset of the last '\r'
    __int64 len;
    fatalErr = FALSE;
    if (seek > 0) // not the start of the file
    {
        len = Prepare(hFile, seek - 1, 1, fatalErr);
        if (fatalErr)
            return FALSE;
        if (len == 1 && *(Buffer + (seek - Seek - 1)) == '\r')
            cr = seek - 1;
    }
    lineEnd = seek;
    nextLineBegin = -1;
    while (lineEnd <= maxSeek)
    {
        len = Prepare(hFile, lineEnd, APROX_LINE_LEN, fatalErr);
        if (fatalErr)
            break;
        if (len == 0)
        {
            nextLineBegin = lineEnd; // end of file
            break;
        }
        s = Buffer + (lineEnd - Seek);
        end = s + len;
        while (s < end)
        {
            if (*s <= '\r')
            {
                if (*s == '\r')
                {
                    if (Configuration.EOL_CR)
                        break;
                    cr = (s - Buffer) + Seek;
                }
                else
                {
                    if (*s == '\n')
                    {
                        if (cr + 1 == (s - Buffer) + Seek &&
                            Configuration.EOL_CRLF)
                        {
                            s--; // because of this, the '\r\n' condition below (*s might not be valid)
                            break;
                        }
                        if (Configuration.EOL_LF)
                            break;
                    }
                    else
                    {
                        if (*s == 0 && Configuration.EOL_NULL)
                            break;
                    }
                }
            }
            s++;
        }
        if (s < end) // EOL found
        {
            if (cr == (s - Buffer) + Seek) // '\r\n' already detected
            {
                lineEnd = (s - Buffer) + Seek;
                if (lineEnd > maxSeek)
                    break;
                nextLineBegin = lineEnd + 2;
            }
            else
            {
                lineEnd = (s - Buffer) + Seek;
                if (lineEnd > maxSeek)
                    break;
                nextLineBegin = lineEnd + 1;
                if (*s == '\r' && Configuration.EOL_CRLF) // test for '\r\n'
                {
                    len = Prepare(hFile, lineEnd, 2, fatalErr);
                    if (fatalErr)
                        break;
                    if (len == 2 && *(Buffer + (lineEnd - Seek + 1)) == '\n')
                        nextLineBegin++;
                }
            }
            break; // end of search
        }
        lineEnd += len;
    }
    return !fatalErr && nextLineBegin != -1;
}

BOOL CViewerWindow::FindPreviousEOL(HANDLE* hFile, __int64 seek, __int64 minSeek, __int64& lineBegin,
                                    __int64& previousLineEnd, BOOL allowWrap, BOOL takeLineBegin,
                                    BOOL& fatalErr, int* lines, __int64* firstLineEndOff,
                                    __int64* firstLineCharLen, BOOL addLineIfSeekIsWrap)
{
    SLOW_CALL_STACK_MESSAGE6("CViewerWindow::FindPreviousEOL(%g, %g, , , %d, %d, , , , , %d)",
                             (double)seek, (double)minSeek, allowWrap, takeLineBegin, addLineIfSeekIsWrap);

    if (firstLineEndOff != NULL)
        *firstLineEndOff = -1;
    if (firstLineCharLen != NULL)
        *firstLineCharLen = -1;
    BOOL collectTabs = allowWrap && WrapText || firstLineCharLen != NULL;
    unsigned char *s, *end;
    fatalErr = FALSE;
    __int64 lf = -2; // offset of the last '\n'
    __int64 len;
    if (seek < FileSize) // not the end of the file
    {
        len = Prepare(NULL, seek, 1, fatalErr);
        if (fatalErr)
            return FALSE;
        if (len == 1 && *(Buffer + (seek - Seek)) == '\n')
            lf = seek;
    }

    TDirectArray<__int64> tabs(1000, 500); // positions of tabs in the line (assumption: there will not be many ...)
    lineBegin = seek;
    previousLineEnd = -1;
    while (lineBegin >= minSeek)
    {
        if (!FindingSoDonotSwitchToHex && CanSwitchToHex && minSeek == 0 && !ForceTextMode &&
            seek - lineBegin > TEXT_MAX_LINE_LEN)
        {
            if (!CanSwitchQuietlyToHex)
                CanSwitchToHex = FALSE;
            if (CanSwitchQuietlyToHex ||
                SalMessageBoxViewerPaintBlocked(HWindow, LoadStr(IDS_VIEWER_BINFILE), LoadStr(IDS_VIEWERTITLE),
                                                MB_YESNO | MB_ICONQUESTION) == IDYES)
            {
                CanSwitchQuietlyToHex = FALSE;
                ExitTextMode = TRUE;
                PostMessage(HWindow, WM_COMMAND, CM_TO_HEX, 0);
                return FALSE;
            }
            else
                ForceTextMode = TRUE;
        }

        len = min(APROX_LINE_LEN, lineBegin);
        len = Prepare(NULL, lineBegin - len, len, fatalErr);
        if (fatalErr)
            break;
        if (len == 0)
        {
            previousLineEnd = lineBegin = 0; // start of the file
            break;
        }
        s = Buffer + (lineBegin - Seek - 1);
        end = s - len;
        while (s > end)
        {
            if (*s <= '\r')
            {
                if (*s == '\n')
                {
                    if (Configuration.EOL_LF)
                        break;
                    lf = (s - Buffer) + Seek;
                }
                else
                {
                    if (*s == '\r')
                    {
                        if (lf - 1 == (s - Buffer) + Seek &&
                            Configuration.EOL_CRLF)
                        {
                            s++; // because of this, the '\r\n' condition below (*s might not be valid)
                            break;
                        }
                        if (Configuration.EOL_CR)
                            break;
                    }
                    else
                    {
                        if (*s == 0 && Configuration.EOL_NULL)
                            break;
                        else
                        {
                            if (collectTabs && *s == '\t')
                                tabs.Add((s - Buffer) + Seek);
                        }
                    }
                }
            }
            s--;
        }
        if (s > end) // EOL found
        {
            if (lf == (s - Buffer) + Seek) // '\r\n' already detected
            {
                lineBegin = (s - Buffer) + Seek + 1;
                if (lineBegin < minSeek)
                    break;
                previousLineEnd = lineBegin - 2;
            }
            else
            {
                lineBegin = (s - Buffer) + Seek + 1;
                if (lineBegin < minSeek)
                    break;
                previousLineEnd = lineBegin - 1;
                if (*s == '\n' && Configuration.EOL_CRLF) // test for '\r\n'
                {
                    len = min(lineBegin, 2);
                    len = Prepare(NULL, lineBegin - len, len, fatalErr);
                    if (fatalErr)
                        break;
                    if (len == 2 && *(Buffer + (lineBegin - len - Seek)) == '\r')
                        previousLineEnd--;
                }
            }
            break; // end of search
        }
        lineBegin -= len;
    }

    // do not treat the start of the file as the end of the previous line (which is a bit nonsensical,
    // yet previousLineEnd pretends it is); NOTE: any line wrapping is handled later in the code
    if (lineBegin > 0 && firstLineEndOff != NULL)
        *firstLineEndOff = previousLineEnd;

    if (!fatalErr && allowWrap && WrapText && Width > 0 && Height > 0) // wrap mode
    {
        int columns = (Width - BORDER_WIDTH) / CharWidth; // window width in characters
        __int64 lineLen = seek - lineBegin;               // line length in bytes
        int tabsCount = tabs.Count;
        __int64 originalLineBegin = lineBegin;
        while (1)
        {
            __int64 tabAdd = 0; // how many spaces the tabs add
            while (tabsCount > 0 && tabs[tabsCount - 1] + tabAdd < lineBegin + columns)
            {
                int tab = (int)(Configuration.TabSize - ((tabs[tabsCount - 1] + tabAdd - lineBegin) % Configuration.TabSize));
                if (tabs[tabsCount - 1] + tabAdd + tab > lineBegin + columns)
                {
                    tab = (int)(lineBegin + columns - tabs[tabsCount - 1] - tabAdd);
                }
                tabAdd += tab - 1;
                tabsCount--;
            }
            if ((takeLineBegin && lineBegin + columns - tabAdd > seek) || // treat "seek" as the offset of the character in the line (at line boundaries it acts as the start of the line)
                (!takeLineBegin && lineBegin + columns - tabAdd >= seek)) // treat "seek" as the offset of the end of the line (at line boundaries it acts as the end of the line)
            {
                if (takeLineBegin && addLineIfSeekIsWrap && originalLineBegin < lineBegin && lineBegin == seek)
                {
                    // the start of this wrapped line is also the end of the previous wrapped line, 'addLineIfSeekIsWrap' is
                    // TRUE if 'seek' should be considered the end of the previous one (means skipping one additional "EOL")
                    if (lines != NULL)
                        (*lines)++;
                    addLineIfSeekIsWrap = FALSE; // we can do it only once
                }
                if (!takeLineBegin && firstLineCharLen != NULL) // "seek" is the end of the line, calculate its length
                {
                    *firstLineCharLen = seek - lineBegin + tabAdd;
                    firstLineCharLen = NULL; // we have what we wanted, no further adjustments (that would involve lengths of previous lines)
                }
                if (firstLineEndOff != NULL)
                {
                    if (originalLineBegin < lineBegin) // wrapped line
                        *firstLineEndOff = lineBegin;  // the start of this wrapped line is also the end of the previous wrapped line
                    firstLineEndOff = NULL;            // we have what we wanted, no further adjustments (could potentially concern ends of previous lines up to the count of "lines")
                }

                if (originalLineBegin < lineBegin) // wrapped line
                {
                    if (lines != NULL && *lines > 0)
                    { // if we need to look for the start of more lines, do it while we are here (so the loaded data is used)
                        (*lines)--;
                        takeLineBegin = FALSE; // from now on treat "seek" as the offset of the end of the line
                        seek = lineBegin;
                        lineBegin = originalLineBegin;
                        tabsCount = tabs.Count;
                        continue;
                    }
                    previousLineEnd = lineBegin;
                }
                break;
            }
            lineBegin += columns - tabAdd; // adjust the offset
        }
    }
    else
    {
        if (!fatalErr && !takeLineBegin && firstLineCharLen != NULL)
        {
            __int64 tabAdd = 0; // how many spaces the tabs add
            int tabsCount = tabs.Count;
            while (tabsCount-- > 0)
            {
                int tab = (int)(Configuration.TabSize - ((tabs[tabsCount] + tabAdd - lineBegin) % Configuration.TabSize));
                tabAdd += tab - 1;
            }
            *firstLineCharLen = seek - lineBegin + tabAdd; // line length in bytes + the extra from tabs
        }
    }
    return !fatalErr && previousLineEnd != -1;
}

__int64
CViewerWindow::FindSeekBefore(__int64 seek, int lines, BOOL& fatalErr, __int64* firstLineEndOff,
                              __int64* firstLineCharLen, BOOL addLineIfSeekIsWrap) // text display
{
    CALL_STACK_MESSAGE3("CViewerWindow::FindSeekBefore(%g, %d, , ,)", (double)seek, lines);
    fatalErr = FALSE;
    if (firstLineEndOff != NULL)
        *firstLineEndOff = -1;
    if (firstLineCharLen != NULL)
        *firstLineCharLen = -1;
    __int64 beg = seek, prevEnd;
    BOOL first = TRUE; // the positions at the start and end of the line coincide; at a wrapped line end
                       // the first seek must take the position at the start, the others at the end
    while (lines--)
    {
        FindPreviousEOL(NULL, seek, 0, beg, prevEnd, TRUE, first, fatalErr, &lines, first ? firstLineEndOff : NULL,
                        firstLineCharLen != NULL && *firstLineCharLen == -1 ? firstLineCharLen : NULL,
                        first ? addLineIfSeekIsWrap : FALSE);
        if (fatalErr || ExitTextMode)
            return 0;
        seek = prevEnd;
        first = FALSE;
    }
    return beg;
}

__int64
CViewerWindow::ZeroLineSize(BOOL& fatalErr, __int64* firstLineEndOff, __int64* firstLineCharLen)
{
    CALL_STACK_MESSAGE1("CViewerWindow::ZeroLineSize()");
    fatalErr = FALSE;
    if (firstLineEndOff != NULL)
        *firstLineEndOff = -1;
    if (firstLineCharLen != NULL)
        *firstLineCharLen = -1;
    switch (Type)
    {
    case vtHex:
        return 16; // NOTE: 'firstLineEndOff' and 'firstLineCharLen' are not computed for Hex mode because it is not used yet
    case vtText:
    {
        __int64 offset = FindSeekBefore(SeekY, 2, fatalErr, firstLineEndOff, firstLineCharLen);
        if (fatalErr || ExitTextMode)
            return 0;
        return SeekY - offset;
    }
    }
    return 0;
}

__int64
CViewerWindow::FindBegin(__int64 seek, BOOL& fatalErr)
{
    CALL_STACK_MESSAGE2("CViewerWindow::FindBegin(%g,)", (double)seek);
    fatalErr = FALSE;
    switch (Type)
    {
    case vtHex:
        return seek - (seek % 16);
    case vtText:
        return FindSeekBefore(seek, 1, fatalErr);
    }
    return 0;
}

void CViewerWindow::ChangeType(CViewType type)
{
    CALL_STACK_MESSAGE2("CViewerWindow::ChangeType(%d)", type);
    __int64 startSel = StartSelection;
    __int64 endSel = EndSelection;
    SetToolTipOffset(-1);
    Type = type;
    __int64 oldSeekY = SeekY;
    BOOL fatalErr;
    FileChanged(NULL, FALSE, fatalErr, FALSE);
    if (!fatalErr && !ExitTextMode)
        FindNewSeekY(oldSeekY, fatalErr);
    if (fatalErr)
        FatalFileErrorOccured();
    if (fatalErr || ExitTextMode)
        return;
    if (startSel >= 0 && startSel < FileSize && // there was a valid selection
        endSel >= 0 && endSel < FileSize)
    {
        StartSelection = startSel; // restore the selection (helpful for orientation when switching modes)
        EndSelection = endSel;
    }
    InvalidateRect(HWindow, NULL, FALSE);
    UpdateWindow(HWindow); // so ViewSize is calculated for the next PageDown
}

BOOL CViewerWindow::GetOffsetOrXAbs(__int64 x, __int64* offset, __int64* offsetX, __int64 lineBegOff,
                                    __int64 lineCharLen, __int64 lineEndOff, BOOL& fatalErr, BOOL* onHexNum,
                                    BOOL getXFromOffset, __int64 findOffset, __int64* foundX)
{
    if (offset != NULL)
        *offset = -1;
    if (offsetX != NULL)
        *offsetX = x;
    fatalErr = FALSE;
    if (onHexNum != NULL)
        *onHexNum = FALSE;
    if (foundX != NULL)
        *foundX = -1;
    switch (Type)
    {
    case vtText:
    {
        if (lineBegOff > lineEndOff ||
            getXFromOffset && (findOffset < lineBegOff || findOffset > lineEndOff))
        {
            TRACE_C("Unexpected in CViewerWindow::GetOffsetOrXAbs().");
        }
        if (getXFromOffset ? findOffset == lineEndOff : x >= lineCharLen)
        {
            if (foundX != NULL)
                *foundX = lineCharLen;
            if (offset != NULL)
                *offset = lineEndOff;
            if (offsetX != NULL)
                *offsetX = lineCharLen;
            return TRUE;
        }
        if (getXFromOffset ? findOffset == lineBegOff : x <= 0)
        {
            if (foundX != NULL)
                *foundX = 0;
            if (offset != NULL)
                *offset = lineBegOff;
            if (offsetX != NULL)
                *offsetX = 0;
            return TRUE;
        }
        __int64 off = lineBegOff, lineLen = 0;
        while (1)
        {
            __int64 readLen = APROX_LINE_LEN;
            if (off + readLen > lineEndOff)
                readLen = lineEndOff - off;
            __int64 len = Prepare(NULL, off, readLen, fatalErr);
            if (fatalErr)
                return FALSE;
            if (len > 0 && ContentEncoding != VCE_LEGACY)
            {
                // feature 015: code-point stepping. 'off' is a byte offset, 'lineLen'
                // a display column; a code point advances 'off' by its byte length and
                // 'lineLen' by its cell count (2 for a beyond-BMP surrogate pair).
                char* s = (char*)(Buffer + (off - Seek));
                int avail = (int)len;
                while (avail > 0)
                {
                    unsigned char* p = (unsigned char*)s;
                    __int64 colStart = lineLen; // column at this character's start
                    __int64 offStart = off;
                    int stepBytes, stepCols;
                    if (*p == '\t')
                    {
                        stepBytes = 1;
                        stepCols = (int)(Configuration.TabSize - (lineLen % Configuration.TabSize));
                    }
                    else
                    {
                        WCHAR w[2];
                        int nW;
                        stepBytes = ViewerDecodeChar(p, avail, ContentEncoding, w, &nW);
                        if (stepBytes == 0)
                            break;     // code point split at the window end -> re-Prepare from 'off'
                        stepCols = nW; // 1, or 2 for a surrogate pair
                    }
                    if (!getXFromOffset && x >= colStart && x < colStart + stepCols)
                    { // the requested column falls on this character
                        if (offset != NULL)
                            *offset = offStart;
                        if (offsetX != NULL)
                            *offsetX = colStart;
                        return TRUE;
                    }
                    lineLen += stepCols;
                    s += stepBytes;
                    off += stepBytes;
                    avail -= stepBytes;
                    if (getXFromOffset ? findOffset <= off : x == lineLen)
                    {
                        if (foundX != NULL)
                            *foundX = getXFromOffset ? (findOffset <= offStart ? colStart : lineLen) : lineLen;
                        if (offset != NULL)
                            *offset = off;
                        if (offsetX != NULL)
                            *offsetX = lineLen;
                        return TRUE;
                    }
                }
                // if avail>0 here a code point was split at the window edge: loop
                // around; Prepare(off,...) brings the whole character into the buffer
            }
            else if (len > 0)
            {
                char* s = (char*)(Buffer + (off - Seek));
                while (len--)
                {
                    if (*s == '\t')
                    {
                        int tab = (int)(Configuration.TabSize - (lineLen % Configuration.TabSize));
                        if (!getXFromOffset && x >= lineLen && x <= lineLen + tab)
                        {
                            if (offset != NULL)
                                *offset = off + (x > lineLen + tab / 2 ? 1 : 0);
                            if (offsetX != NULL)
                                *offsetX = lineLen + (x > lineLen + tab / 2 ? tab : 0);
                            return TRUE;
                        }
                        lineLen += tab;
                    }
                    else
                        lineLen++;
                    s++;
                    off++;
                    if (getXFromOffset ? findOffset == off : x == lineLen)
                    {
                        if (foundX != NULL)
                            *foundX = lineLen;
                        if (offset != NULL)
                            *offset = off;
                        if (offsetX != NULL)
                            *offsetX = lineLen;
                        return TRUE;
                    }
                }
            }
            else // the last line is empty; nothing was read
            {
                if (offset != NULL)
                    *offset = lineBegOff;
                if (offsetX != NULL)
                    *offsetX = 0;
                if (foundX != NULL)
                    *foundX = 0;
                return TRUE;
            }
        }
        break; // execution never reaches here
    }

    case vtHex:
    {
        if (getXFromOffset)
            TRACE_C("CViewerWindow::GetOffsetOrXAbs(): Unsupported function!"); // we only support text mode
        __int64 foundOff = -1;
        if (x < 62 - 8 + HexOffsetLength)
        {
            if (onHexNum != NULL)
            {
                *onHexNum = (x > 9 - 8 + HexOffsetLength && x < 61 - 8 + HexOffsetLength) &&
                            ((((x - (9 - 8 + HexOffsetLength)) % 13) % 3) >= 1);
            }
            if (x > 10 - 8 + HexOffsetLength)
            {
                x = ((x - (9 - 8 + HexOffsetLength)) - (x - (9 - 8 + HexOffsetLength)) / 13) / 3;
            }
            else
                x = 0;
            foundOff = lineBegOff + x;
            if (foundOff > FileSize)
                foundOff = FileSize;
        }
        else
        {
            if (onHexNum != NULL)
                *onHexNum = TRUE; // even though it is in the text column, it is directly on the character...
            if (x > 62 + 16 - 8 + HexOffsetLength)
                x = 62 + 16 - 8 + HexOffsetLength;
            foundOff = lineBegOff + (x - (62 - 8 + HexOffsetLength));
            if (foundOff > FileSize)
                foundOff = FileSize;
        }
        if (offset != NULL)
            *offset = foundOff;
        return TRUE;
    }
    }
    return FALSE;
}

BOOL CViewerWindow::GetOffset(__int64 x, __int64 y, __int64& offset, BOOL& fatalErr,
                              BOOL leftMost, BOOL* onHexNum)
{
    CALL_STACK_MESSAGE4("CViewerWindow::GetOffset(%d, %d, , , %d)", (int)x, (int)y, leftMost);
    fatalErr = FALSE;
    if (onHexNum != NULL)
        *onHexNum = FALSE;
    if (x >= 0 && y >= 0 && x < Width && y < Height)
    {
        if (!leftMost)
            x = (x - BORDER_WIDTH + CharWidth / 2) / CharWidth;
        else
            x = (x - BORDER_WIDTH) / CharWidth;
        y = y / CharHeight;
        switch (Type)
        {
        case vtText:
        {
            if (3 * y + 2 < LineOffset.Count)
            {
                return GetOffsetOrXAbs(x + OriginX, &offset, NULL, LineOffset[(int)(3 * y)], LineOffset[(int)(3 * y + 2)],
                                       LineOffset[(int)(3 * y + 1)], fatalErr, onHexNum);
            }
            break;
        }

        case vtHex:
            return GetOffsetOrXAbs(x + OriginX, &offset, NULL, SeekY + y * 16, 0, 0, fatalErr, onHexNum);
        }
    }
    return FALSE;
}

void CViewerWindow::SetScrollBar()
{
    CALL_STACK_MESSAGE1("CViewerWindow::SetScrollBar()");
    if (EnableSetScroll)
    { // vertical scrollbar
        SCROLLINFO si;
        si.cbSize = sizeof(si);
        si.fMask = SIF_ALL;
        GetScrollInfo(HWindow, SB_VERT, &si);

        __int64 max = ViewSize + MaxSeekY;
        ScrollScaleY = ((double)max) / 20000.0;
        if (ScrollScaleY < 0.00001)
            ScrollScaleY = 0.00001; // against "divide by zero"
        int page = (int)(ViewSize / ScrollScaleY + 0.5 + 1);
        if (max == 0 || si.nMin != 0 || si.nMax != max / ScrollScaleY + 0.5 + 1 ||
            si.nPage != (DWORD)page ||
            si.nPos != SeekY / ScrollScaleY + 0.5) // if it needs to be set ...
        {
            si.cbSize = sizeof(si);
            si.fMask = SIF_ALL | SIF_DISABLENOSCROLL;
            si.nMin = 0;
            if (max != 0 && MaxSeekY != 0)
            {
                si.nMax = (int)(max / ScrollScaleY + 0.5 + 1);
                si.nPage = page;
                si.nPos = (int)(SeekY / ScrollScaleY + 0.5);
            }
            else
            {
                si.nMax = 0;
                si.nPage = 0;
                si.nPos = 0;
            }
            SetScrollInfo(HWindow, SB_VERT, &si, TRUE);
        }

        // horizontal scrollbar
        si.cbSize = sizeof(si);
        si.fMask = SIF_ALL;
        GetScrollInfo(HWindow, SB_HORZ, &si);

        max = OriginX + (Width - BORDER_WIDTH) / CharWidth;
        __int64 maxLL = GetMaxVisibleLineLen();
        if (max < maxLL)
            max = maxLL;

        ScrollScaleX = ((double)max) / 20000.0;
        if (ScrollScaleX < 0.00001)
            ScrollScaleX = 0.00001; // against "divide by zero"
        page = (int)(((Width - BORDER_WIDTH) / CharWidth) / ScrollScaleX + 0.5 + 2);
        if (max == 0 || si.nMin != 0 || si.nMax != max / ScrollScaleX + 0.5 + 1 ||
            si.nPage != (DWORD)page ||
            si.nPos != OriginX / ScrollScaleX + 0.5) // if it needs to be set ...
        {
            si.cbSize = sizeof(si);
            si.fMask = SIF_ALL | SIF_DISABLENOSCROLL;
            si.nMin = 0;
            if (max != 0)
            {
                si.nMax = (int)(max / ScrollScaleX + 0.5 + 1);
                si.nPage = page;
                si.nPos = (int)(OriginX / ScrollScaleX + 0.5);
            }
            else
            {
                si.nMax = 0;
                si.nPage = 0;
                si.nPos = 0;
            }
            SetScrollInfo(HWindow, SB_HORZ, &si, TRUE);
        }
    }
}

BOOL CViewerWindow::GetFindText(char* buf, int bufSize, int& len)
{
    CALL_STACK_MESSAGE1("CViewerWindow::GetFindText()");
    len = 0;
    if (StartSelection == EndSelection || bufSize < 1)
        return FALSE;

    __int64 startSel = min(StartSelection, EndSelection);
    // if (startSel == -1) startSel = 0; // cannot occur (both can be -1 only together, and we never reach this)
    __int64 endSel = max(StartSelection, EndSelection);
    // if (endSel == -1) endSel = 0; // cannot occur (both can be -1 only together, and we never reach this)
    BOOL fatalErr = FALSE;

    if (endSel - startSel > bufSize - 1)
        endSel = startSel + bufSize - 1;

    char* s = buf;
    __int64 off = startSel;
    while (off < endSel)
    {
        int l = (int)Prepare(NULL, off, min(1000, endSel - off), fatalErr);
        if (fatalErr)
            break;
        if (l == 0)
            return FALSE;
        memcpy(s, Buffer + (off - Seek), l);
        s += l;
        off += l;
    }
    *s = 0;

    if (fatalErr)
    {
        FatalFileErrorOccured();
        return FALSE;
    }
    else
    {
        len = (int)(endSel - startSel);
        return TRUE;
    }
}

BOOL CViewerWindow::CheckSelectionIsNotTooBig(HWND parent, BOOL* msgBoxDisplayed)
{
    if (msgBoxDisplayed != NULL)
        *msgBoxDisplayed = FALSE;
    __int64 startSel = min(StartSelection, EndSelection);
    if (startSel == -1)
        startSel = 0;
    __int64 endSel = max(StartSelection, EndSelection);
    if (endSel == -1)
        endSel = 0;
    if (endSel - startSel > 100 * 1024 * 1024)
    {
        if (TooBigSelAction != 0 /* ask */)
            return TooBigSelAction == 1 /* YES */;

        if (msgBoxDisplayed != NULL)
            *msgBoxDisplayed = TRUE;
        int res = SalMessageBox(parent, LoadStr(IDS_VIEWER_BLOCKTOOBIG), LoadStr(IDS_VIEWERTITLE),
                                MB_YESNOCANCEL | MB_ICONQUESTION);
        if (res == IDYES)
            TooBigSelAction = 2 /* NO */; // is the question skipped? YES = do not copy/do not drag
        if (res == IDNO)
            TooBigSelAction = 1 /* YES */;
        return res == IDNO;
    }
    return TRUE; // less than 100MB = YES
}

HGLOBAL
CViewerWindow::GetSelectedText(BOOL& fatalErr)
{
    fatalErr = FALSE;
    CALL_STACK_MESSAGE1("CViewerWindow::GetSelectedText()");
    __int64 startSel = min(StartSelection, EndSelection);
    if (startSel == -1)
        startSel = 0;
    __int64 endSel = max(StartSelection, EndSelection);
    if (endSel == -1)
        endSel = 0;
    if (startSel == endSel)
        startSel = endSel = 0;
    BOOL lowMem = FALSE;
#ifndef _WIN64
    if (endSel - startSel < (unsigned __int64)0xFFFFFFFF) // we can at least try (the 32-bit version really cannot handle more than 4GB)
#endif                                                    // _WIN64
    {
        HGLOBAL h = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, (DWORD)(endSel - startSel + 1)));
        if (h != NULL)
        {
            char* s = (char*)HANDLES(GlobalLock(h));
            if (s != NULL)
            {
                __int64 off = startSel, len;
                while (off < endSel)
                {
                    len = Prepare(NULL, off, min(1000, endSel - off), fatalErr);
                    if (fatalErr)
                        break;
                    if (len == 0)
                    {
                        HANDLES(GlobalUnlock(h));
                        NOHANDLES(GlobalFree(h));
                        return NULL;
                    }
                    memcpy(s, Buffer + (off - Seek), (int)len);
                    s += len;
                    off += len;
                }
                *s = 0;
                HANDLES(GlobalUnlock(h));
                if (!fatalErr)
                    return h;
            }
            else
                lowMem = TRUE;
            NOHANDLES(GlobalFree(h));
        }
        else
            lowMem = TRUE;
    }
#ifndef _WIN64
    else
        lowMem = TRUE;
#endif // _WIN64
    if (lowMem)
    {
        SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStr(IDS_ERRORTITLE),
                                        MB_OK | MB_ICONEXCLAMATION);
    }
    return NULL;
}

void CViewerWindow::SetToolTipOffset(__int64 offset)
{
    if (HToolTip != NULL)
    {
        if (ToolTipOffset != offset)
        {
            SendMessage(HToolTip, TTM_ACTIVATE, FALSE, 0);
        }
        if (offset != -1)
        {
            SendMessage(HToolTip, TTM_ACTIVATE, TRUE, 0);
        }
    }
    ToolTipOffset = offset;
}

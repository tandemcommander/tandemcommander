// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salfolderpick.h (feature 453)
//
// The program's folder picker: the modern Windows folder picker (the common
// item dialog, IFileOpenDialog in its pick-folders form - address bar,
// navigation pane, search, resizable, themed by Windows) for the core's
// GetTargetDirectory (shellib.cpp) and the plug-ins' SplBrowseForFolderU8
// (src/plugins/shared/splfiledlg.h). It replaced the old SHBrowseForFolder
// tree, whose core version set a UTF-8 caption with the code-page
// SetWindowText (garbled title) and which stayed light in Dark mode.
//
// Header-only: the core, the plug-ins (relative include) and saltests use it.
// The pure part (which folder the picker opens in) is checked by saltests
// (TestFolderPick453); contract: specs/453-modern-folder-picker/contracts/folder-picker.md.
//
//*****************************************************************************

#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <ole2.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "salexactpath.h" // 545

namespace SalFolderPickDetail
{
inline BOOL IsSep(WCHAR c) { return c == L'\\' || c == L'/'; }
inline BOOL IsLetter(WCHAR c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); }

// appends 'c' to out[*n] when a terminator still fits after it
inline BOOL Put(WCHAR* out, size_t outCount, size_t* n, WCHAR c)
{
    if (*n + 1 >= outCount)
        return FALSE;
    out[(*n)++] = c;
    return TRUE;
}
} // namespace SalFolderPickDetail

// Units of the root of a normalized folder (SalFolderPickStartW's output) that are never removed:
// "X:\" = 3, "\\server\share" = its length; 0 = not a normalized folder.
inline size_t SalFolderPickRootLenW(const WCHAR* path)
{
    if (path == NULL)
        return 0;
    if (SalFolderPickDetail::IsLetter(path[0]) && path[1] == L':' && path[2] == L'\\')
        return 3;
    if (path[0] == L'\\' && path[1] == L'\\')
    {
        const WCHAR* s = wcschr(path + 2, L'\\');
        if (s == NULL || s == path + 2 || s[1] == 0 || s[1] == L'\\')
            return 0; // no server or no share
        const WCHAR* e = wcschr(s + 1, L'\\');
        return e != NULL ? (size_t)(e - path) : wcslen(path);
    }
    return 0;
}

// The first folder to try for the caller's start text 'in': TRUE and 'out' (outCount units) holds
// the normalized absolute folder - "X:\..." or "\\server\share..." ('/' read as '\', the "\\?\" and
// "\\?\UNC\" prefixes removed, doubled separators collapsed, trailing separators removed except
// the drive root's, "X:" -> "X:\"). FALSE (and 'out' empty) for anything else: a relative path,
// "X:name" (relative to the drive), a URL or plug-in path ("ftp://..."), a server without a share,
// a device path ("\\.\", "\\?\Volume{...}"), an empty text, or a folder that does not fit 'out'.
inline BOOL SalFolderPickStartW(const WCHAR* in, WCHAR* out, size_t outCount)
{
    using namespace SalFolderPickDetail;
    if (out == NULL || outCount == 0)
        return FALSE;
    out[0] = 0;
    if (in == NULL || in[0] == 0)
        return FALSE;
    const WCHAR* src = in;
    BOOL unc = FALSE;
    if (IsSep(src[0]) && IsSep(src[1]) && src[2] == L'?' && IsSep(src[3]))
    {
        src += 4;
        if ((src[0] == L'U' || src[0] == L'u') && (src[1] == L'N' || src[1] == L'n') &&
            (src[2] == L'C' || src[2] == L'c') && IsSep(src[3]))
        {
            src += 4;
            unc = TRUE;
        }
        else if (!(IsLetter(src[0]) && src[1] == L':'))
            return FALSE; // "\\?\Volume{...}" and other device forms
    }
    else if (IsSep(src[0]) && IsSep(src[1]))
    {
        src += 2;
        unc = TRUE;
    }

    size_t n = 0;
    if (unc)
    {
        if (!Put(out, outCount, &n, L'\\') || !Put(out, outCount, &n, L'\\'))
            goto REFUSE;
        // the server: not empty, not a device namespace ("." or "?")
        const WCHAR* server = src;
        while (*src != 0 && !IsSep(*src))
        {
            if (!Put(out, outCount, &n, *src++))
                goto REFUSE;
        }
        size_t serverLen = (size_t)(src - server);
        if (serverLen == 0 || (serverLen == 1 && (server[0] == L'.' || server[0] == L'?')))
            goto REFUSE;
        while (IsSep(*src))
            src++;
        if (*src == 0) // "\\server" alone is not a folder
            goto REFUSE;
        if (!Put(out, outCount, &n, L'\\'))
            goto REFUSE;
        while (*src != 0 && !IsSep(*src))
        {
            if (!Put(out, outCount, &n, *src++))
                goto REFUSE;
        }
    }
    else
    {
        if (!IsLetter(src[0]) || src[1] != L':')
            goto REFUSE;
        if (src[2] != 0 && !IsSep(src[2]))
            goto REFUSE; // "X:name" is relative to the drive's current folder
        if (!Put(out, outCount, &n, src[0]) || !Put(out, outCount, &n, L':') || !Put(out, outCount, &n, L'\\'))
            goto REFUSE;
        src += 2;
    }
    // the rest: components separated by one '\'
    while (*src != 0)
    {
        while (IsSep(*src))
            src++;
        if (*src == 0)
            break;
        if (out[n - 1] != L'\\' && !Put(out, outCount, &n, L'\\'))
            goto REFUSE;
        while (*src != 0 && !IsSep(*src))
        {
            if (!Put(out, outCount, &n, *src++))
                goto REFUSE;
        }
    }
    out[n] = 0;
    return TRUE;

REFUSE:
    out[0] = 0;
    return FALSE;
}

// In place: the parent of a normalized folder (SalFolderPickStartW's output); FALSE and 'path'
// unchanged at the root ("X:\", "\\server\share") or for a text that is not a normalized folder.
inline BOOL SalFolderPickParentW(WCHAR* path)
{
    size_t root = SalFolderPickRootLenW(path);
    if (root == 0)
        return FALSE;
    size_t len = wcslen(path);
    if (len <= root)
        return FALSE;
    size_t i = len;
    while (i > root && path[i - 1] != L'\\')
        i--;
    if (i > root)
        path[i - 1] = 0; // "C:\a\b" -> "C:\a", "\\s\sh\a" -> "\\s\sh"
    else
        path[root] = 0; // "C:\a" -> "C:\" (the drive root keeps its backslash)
    return TRUE;
}

namespace SalFolderPickDetail
{
// the shell item of the first existing folder among the start text's folder and its parents,
// or NULL (the picker then opens where Windows chooses)
inline IShellItem* StartItem(const WCHAR* startDir)
{
    if (startDir == NULL || startDir[0] == 0)
        return NULL;
    size_t count = wcslen(startDir) + 4; // "X:" -> "X:\" grows; nothing grows more
    WCHAR* folder = (WCHAR*)malloc(count * sizeof(WCHAR));
    if (folder == NULL)
        return NULL;
    IShellItem* item = NULL;
    if (SalFolderPickStartW(startDir, folder, count))
    {
        do
        {
            if (SalPathWin32AltersW(folder)) // 545: the shell would open another folder; its parent is right
                continue;
            // plain path: a folder Windows reads as another one was left out above
            DWORD attrs = GetFileAttributesW(folder);
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                // plain path: a folder Windows reads as another one was left out above
                if (SUCCEEDED(SHCreateItemFromParsingName(folder, NULL, IID_PPV_ARGS(&item))))
                    break;
                item = NULL;
            }
            else if (attrs == INVALID_FILE_ATTRIBUTES)
            {
                DWORD err = GetLastError();
                if (err == ERROR_BAD_NETPATH || err == ERROR_BAD_NET_NAME || err == ERROR_NETWORK_UNREACHABLE ||
                    err == ERROR_HOST_UNREACHABLE || err == ERROR_NOT_READY)
                {
                    break; // a missing server / share or an empty drive: its parents cannot help, and asking costs time
                }
            }
        } while (SalFolderPickParentW(folder));
    }
    free(folder);
    return item;
}

// the calling thread's COM, as far as the picker is concerned (reviews 1 and 2 of 453)
enum CComState
{
    ComReady,     // a single-threaded apartment (or a state COM does not name): the picker runs here
    ComNone,      // no COM of its own (none at all, or the process' implicit MTA): OLE is
                  // initialised here for the one call
    ComExplicitMta // the thread joined the multithreaded apartment: the picker - an
                  // apartment-threaded object - runs on a helper thread of its own
};

inline CComState ComStateOfThread()
{
    APTTYPE type;
    APTTYPEQUALIFIER qualifier;
    HRESULT hr = CoGetApartmentType(&type, &qualifier);
    if (hr == CO_E_NOTINITIALIZED)
        return ComNone;
    if (FAILED(hr))
        return ComReady;
    if (type == APTTYPE_MTA)
        return qualifier == APTTYPEQUALIFIER_IMPLICIT_MTA ? ComNone : ComExplicitMta;
    return ComReady;
}

// runs 'call' on a new thread with OLE (a single-threaded apartment) and waits for it while the
// calling thread keeps dispatching its messages (the picker's owner belongs to it: disabling and
// re-enabling it are messages to this thread); a WM_QUIT met while waiting is posted again after
template <class CALL> HRESULT OnStaThread(CALL& call)
{
    struct CContext
    {
        CALL* Call;
        HRESULT Result;
    } context = {&call, E_FAIL};
    auto proc = [](void* param) -> DWORD
    {
        CContext* c = (CContext*)param;
        HRESULT init = OleInitialize(NULL);
        if (FAILED(init))
            c->Result = init;
        else
        {
            c->Result = (*c->Call)();
            OleUninitialize();
        }
        return 0;
    };
    HANDLE thread = CreateThread(NULL, 0, proc, &context, 0, NULL);
    if (thread == NULL)
        return HRESULT_FROM_WIN32(GetLastError());
    BOOL quit = FALSE;
    WPARAM quitCode = 0;
    for (;;)
    {
        DWORD w = MsgWaitForMultipleObjectsEx(1, &thread, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (w == WAIT_OBJECT_0)
            break; // the thread ended
        if (w != WAIT_OBJECT_0 + 1)
        {
            // review 3 of 453: the wait failed - never wait without dispatching (the owner's
            // messages would hang the picker): poll the thread and dispatch in between
            if (WaitForSingleObject(thread, 50) == WAIT_OBJECT_0)
                break;
        }
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
            {
                quit = TRUE;
                quitCode = msg.wParam;
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    if (quit)
        PostQuitMessage((int)quitCode);
    return context.Result;
}

// Review 453 (SHOULD 1 of both reviews): runs 'call' (returns an HRESULT) where the picker can
// run: on a thread without COM of its own (a dialog thread of the core, a plug-in's worker) OLE
// is initialised for the one call and released after it (OLE, not only COM: drag and drop and
// the clipboard inside the picker's folder view); on a thread of the multithreaded apartment the
// call runs on a helper thread (there the picker would be created on a COM host thread and
// Show would wait for ever on the owner of this thread); a single-threaded apartment is left
// exactly as it is.
template <class CALL> HRESULT WithCom(CALL call)
{
    switch (ComStateOfThread())
    {
    case ComNone:
    {
        HRESULT init = OleInitialize(NULL);
        if (FAILED(init))
            return init;
        HRESULT hr = call();
        OleUninitialize();
        return hr;
    }
    case ComExplicitMta:
        return OnStaThread(call);
    default:
        return call();
    }
}

// the owner that the picker is modal to: a child window (a panel) is replaced by its top-level
// window, so the whole program window is disabled while the picker is open, never only the panel
inline HWND OwnerWindow(HWND owner)
{
    if (owner != NULL && IsWindow(owner) && (GetWindowLongPtrW(owner, GWL_STYLE) & WS_CHILD) != 0)
    {
        HWND root = GetAncestor(owner, GA_ROOT);
        if (root != NULL)
            return root;
    }
    return owner;
}

inline HRESULT PickFolderOnCom(HWND owner, const WCHAR* title, const WCHAR* comment, const WCHAR* startDir,
                               BOOL network, WCHAR** picked);
} // namespace SalFolderPickDetail

// Shows the modern folder picker; only file-system folders can be picked.
//   owner    - the owner window (the picker is modal to it)
//   title    - the caption (UTF-16); NULL or "" = Windows' own
//   comment  - a line of text shown in the picker (UTF-16, why or what to pick); NULL or "" = none
//   startDir - the start text (UTF-16): the picker opens in that folder or its nearest existing
//              parent (SalFolderPickStartW); NULL / "" / unusable = where Windows chooses
//   network  - TRUE = open at Network (startDir ignored); the user may still go elsewhere
//   picked   - S_OK: the picked folder's file-system path, release it with CoTaskMemFree
// Returns S_OK (picked), S_FALSE (cancelled) or the error that kept the picker from showing.
// Any thread: on one without COM, OLE is initialised for the call; on one of the multithreaded
// apartment, the picker runs on a helper thread while this one dispatches its messages
// (SalFolderPickDetail::WithCom). A child window as the owner stands for its top-level window.
inline HRESULT SalPickFolderW(HWND owner, const WCHAR* title, const WCHAR* comment, const WCHAR* startDir,
                              BOOL network, WCHAR** picked)
{
    if (picked == NULL)
        return E_POINTER;
    *picked = NULL;
    HWND top = SalFolderPickDetail::OwnerWindow(owner);
    return SalFolderPickDetail::WithCom([&]() -> HRESULT
                                        { return SalFolderPickDetail::PickFolderOnCom(top, title, comment, startDir, network, picked); });
}

// the picker itself, on a thread with COM (SalPickFolderW's contract otherwise)
inline HRESULT SalFolderPickDetail::PickFolderOnCom(HWND owner, const WCHAR* title, const WCHAR* comment,
                                                    const WCHAR* startDir, BOOL network, WCHAR** picked)
{
    *picked = NULL;
    IFileOpenDialog* dlg = NULL;
    HRESULT hr = CoCreateInstance(__uuidof(FileOpenDialog), NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg));
    if (FAILED(hr) || dlg == NULL)
        return FAILED(hr) ? hr : E_FAIL;
    FILEOPENDIALOGOPTIONS opts = 0;
    hr = dlg->GetOptions(&opts);
    if (SUCCEEDED(hr))
        hr = dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
    if (SUCCEEDED(hr))
    {
        if (title != NULL && title[0] != 0)
            dlg->SetTitle(title);
        if (comment != NULL && comment[0] != 0)
        {
            // review 2 of 453: the old dialog's comment line said why a folder is asked for
            // (Undelete: "... a temporary directory on a different logical disk than C:")
            IFileDialogCustomize* custom = NULL;
            if (SUCCEEDED(dlg->QueryInterface(IID_PPV_ARGS(&custom))) && custom != NULL)
            {
                custom->AddText(1, comment);
                custom->Release();
            }
        }
        IShellItem* start = NULL;
        if (network)
        {
            // FOLDERID_NetworkFolder, spelled out so that no GUID library is needed
            static const GUID networkFolder = {0xD20BEEC4, 0x5CA8, 0x4905, {0xAE, 0x3B, 0xBF, 0x25, 0x1E, 0xA0, 0x9B, 0x53}};
            if (FAILED(SHGetKnownFolderItem(networkFolder, KF_FLAG_DEFAULT, NULL, IID_PPV_ARGS(&start))))
                start = NULL;
        }
        else
            start = SalFolderPickDetail::StartItem(startDir);
        if (start != NULL)
        {
            dlg->SetFolder(start);
            start->Release();
        }
        hr = dlg->Show(owner);
        if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
            hr = S_FALSE;
        else if (SUCCEEDED(hr))
        {
            IShellItem* result = NULL;
            hr = dlg->GetResult(&result);
            if (SUCCEEDED(hr) && result != NULL)
            {
                hr = result->GetDisplayName(SIGDN_FILESYSPATH, picked);
                result->Release();
                if (SUCCEEDED(hr) && *picked == NULL)
                    hr = E_FAIL;
                if (SUCCEEDED(hr))
                    hr = S_OK;
            }
            else if (SUCCEEDED(hr))
                hr = E_FAIL;
        }
    }
    dlg->Release();
    if (hr != S_OK && *picked != NULL)
    {
        CoTaskMemFree(*picked);
        *picked = NULL;
    }
    return hr;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 449 (plug-in interface 111): the requests a plug-in hands to the core from any thread -
// ViewFileW, EditFileW, OpenCommandShellW, CompareFilesW. A request is copied into a queue and the
// main window is woken; the main loop runs the queue in its idle part (rule 421: SalamanderBusy is
// TRUE while any message is dispatched, so "is the program idle?" is decided only there), one
// request at a time, in the order of arrival. Nothing here touches a panel's path, focus or
// selection. Contract: specs/449-git-client-plugin/contracts/plugin-api-111.md; the pure rules
// are in src/common/salplugreq111.h (saltests).

#include "precomp.h"

#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "plugreq111.h"
#include "common/salplugreq111.h"

#include <string>
#include <vector>

// created before WinMain (static initialization, one thread) and destroyed after it, so a plug-in
// thread can queue a request at any moment the plug-in is loaded
static CRITICAL_SECTION PluginReq111CS;
static BOOL PluginReq111CSReady = FALSE;
static std::deque<CSalPlugReq111>* PluginReq111Queue = NULL;
static volatile LONG PluginReq111Count = 0;

static struct CPluginReq111Life
{
    CPluginReq111Life()
    {
        InitializeCriticalSection(&PluginReq111CS);
        PluginReq111Queue = new std::deque<CSalPlugReq111>;
        PluginReq111CSReady = TRUE;
    }
    ~CPluginReq111Life()
    {
        PluginReq111CSReady = FALSE;
        delete PluginReq111Queue;
        PluginReq111Queue = NULL;
        DeleteCriticalSection(&PluginReq111CS);
    }
} PluginReq111Life;

static BOOL PluginReq111IsFile(const std::wstring& w);
static BOOL PluginReq111IsDir(const std::wstring& w);

BOOL PluginReq111Add(int kind, const WCHAR* first, const WCHAR* second)
{
    if (!PluginReq111CSReady || PluginReq111Queue == NULL)
        return FALSE;
    if (!SalPlugReq111Valid((CSalPlugReq111Kind)kind, first, second))
        return FALSE;
    // the contract's FALSE for a file / folder that does not exist (checked again when the
    // request runs: it may be gone by then)
    if (kind == sprkShell ? !PluginReq111IsDir(first)
                          : (!PluginReq111IsFile(first) || (kind == sprkCompare && !PluginReq111IsFile(second))))
        return FALSE;
    BOOL ok;
    EnterCriticalSection(&PluginReq111CS);
    ok = SalPlugReq111Push(*PluginReq111Queue, (CSalPlugReq111Kind)kind, first, second);
    if (ok)
        InterlockedIncrement(&PluginReq111Count);
    LeaveCriticalSection(&PluginReq111CS);
    if (ok && MainWindow != NULL && MainWindow->HWindow != NULL)
        PostMessage(MainWindow->HWindow, WM_USER_WAKEUP_FROM_IDLE, 0, 0); // the idle part runs the queue
    return ok;
}

BOOL PluginReq111Pending()
{
    return PluginReq111Count > 0;
}

// a wide path as the core's UTF-8 (WTF-8: a lone surrogate survives); NULL when it cannot be
// converted - the caller refuses, a path is never cut
static char* PluginReq111ToU8(const std::wstring& w)
{
    int need = SalWToU8(w.c_str(), -1, NULL, 0);
    if (need <= 0)
        return NULL;
    char* s = (char*)malloc(need);
    if (s == NULL)
        return NULL;
    if (SalWToU8(w.c_str(), -1, s, need) <= 0)
    {
        free(s);
        return NULL;
    }
    return s;
}

static BOOL PluginReq111IsFile(const std::wstring& w)
{
    char* u8 = PluginReq111ToU8(w);
    if (u8 == NULL)
        return FALSE;
    DWORD a = SalGetFileAttributes(u8); // long-path capable (feature 004)
    free(u8);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static BOOL PluginReq111IsDir(const std::wstring& w)
{
    char* u8 = PluginReq111ToU8(w);
    if (u8 == NULL)
        return FALSE;
    DWORD a = SalGetFileAttributes(u8);
    free(u8);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

// File Comparator: loaded (its LoadConfiguration starts the receiver of fcremote.exe's requests,
// feature 102), then fcremote.exe of the same plug-in folder hands it the two names - the route the
// user's own "compare" commands take, so the comparison window behaves as any other
static void PluginReq111Compare(const CSalPlugReq111& r)
{
    int index;
    if (!Plugins.FindDLL("filecomp\\filecomp.spl", index))
    {
        SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_PLUGREQ111_NOFILECOMP), LoadStrU8(IDS_ERRORTITLE),
                      MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    CPluginData* data = Plugins.Get(index);
    if (data == NULL || (!data->GetLoaded() && !data->InitDLL(MainWindow->HWindow)))
        return; // InitDLL reported why
    WCHAR dir[MAX_PATH * 2];
    DWORD len = GetModuleFileNameW(HInstance, dir, _countof(dir));
    if (len == 0 || len >= _countof(dir))
        return;
    WCHAR* slash = wcsrchr(dir, L'\\');
    if (slash == NULL)
        return;
    slash[1] = 0;
    std::wstring exe = std::wstring(dir) + L"plugins\\filecomp\\fcremote.exe";
    std::wstring cmd = L"\"" + exe + L"\" \"" + r.First + L"\" \"" + r.Second + L"\"";
    std::vector<WCHAR> buf(cmd.begin(), cmd.end());
    buf.push_back(0);
    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    if (CreateProcessW(exe.c_str(), buf.data(), NULL, NULL, FALSE, CREATE_DEFAULT_ERROR_MODE | NORMAL_PRIORITY_CLASS,
                       NULL, NULL, &si, &pi))
    {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    else
    {
        DWORD err = GetLastError();
        SalMessageBox(MainWindow->HWindow, GetErrorText(err), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    }
}

void PluginReq111RunOne()
{
    if (!PluginReq111CSReady || PluginReq111Queue == NULL || MainWindow == NULL)
        return;
    CSalPlugReq111 r;
    BOOL have;
    EnterCriticalSection(&PluginReq111CS);
    have = SalPlugReq111Pop(*PluginReq111Queue, &r);
    if (have)
        InterlockedDecrement(&PluginReq111Count);
    LeaveCriticalSection(&PluginReq111CS);
    if (!have)
        return;

    CFilesWindow* panel = MainWindow->GetActivePanel();
    switch (r.Kind)
    {
    case sprkView:
    case sprkEdit:
    {
        if (panel == NULL || !PluginReq111IsFile(r.First))
            break;
        char* name = PluginReq111ToU8(r.First);
        if (name == NULL)
            break;
        // the panel only hosts the viewer / editor association code (the Find window's route,
        // WM_USER_VIEWFILE / WM_USER_EDITFILE); its path, focus and selection stay as they are
        if (r.Kind == sprkView)
            panel->ViewFile(name, FALSE, 0xFFFFFFFF, -1, -1);
        else
            panel->EditFile(name);
        free(name);
        break;
    }

    case sprkShell:
    {
        if (!PluginReq111IsDir(r.First))
            break;
        char* folder = PluginReq111ToU8(r.First);
        if (folder == NULL)
            break;
        MainWindow->OpenCommandShell(panel, folder);
        free(folder);
        break;
    }

    case sprkCompare:
    {
        if (PluginReq111IsFile(r.First) && PluginReq111IsFile(r.Second))
            PluginReq111Compare(r);
        break;
    }
    }
}

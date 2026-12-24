// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"
#include "salheapstr.h" // feature 163

#include <shlwapi.h>
#undef PathIsPrefix // otherwise conflicts with CSalamanderGeneral::PathIsPrefix

#include "htmlhelp.h"
#include "stswnd.h"
#include "editwnd.h"
#include "usermenu.h"
#include "execute.h"
#include "plugins.h"
#include "fileswnd.h"
#include "toolbar.h"
#include "mainwnd.h"
#include "cfgdlg.h"
#include "salnamerun.h" // feature 261
#include "salumvalue.h" // feature 280
#include "dialogs.h"
#include "snooper.h"
#include "shellib.h"
#include "menu.h"
#include "pack.h"
#include "filesbox.h"
#include "drivelst.h"
#include "cache.h"
#include "gui.h"
#include <uxtheme.h>
#include "zip.h"
#include "upddlg.h" // feature 123: checking for a new version
#include "mapi.h"   // feature 544: Files > Email
#include "cfgimport.h" // feature 245: settings import
#include "salcfglock.h" // feature 473
#include "tasklist.h"
#include "jumplist.h"
extern "C"
{
#include "shexreg.h"
}
#include "salshlib.h"
#include "worker.h"
#include "find.h"
#include "viewer.h"

// critical shutdown: the maximum time we can spend in WM_QUERYENDSESSION (after that,
// KILL comes from Windows). It is 5s (5s with an open message box, 10s without pumping
// messages). I left a 500ms reserve. Tested on Vista, Win7, Win8, Win10.
#define QUERYENDSESSION_TIMEOUT 4500

// variables used when saving configuration during shutdown, log-off or restart
// we must pump messages so the system does not kill us as "not responding"
CWaitWindow* GlobalSaveWaitWindow = NULL; // if a global wait window for Save exists, it's here (otherwise NULL)
int GlobalSaveWaitWindowProgress = 0;     // current progress value of the global wait window for Save

// borrow constants from a newer SDK
#define WM_APPCOMMAND 0x0319
#define FAPPCOMMAND_MOUSE 0x8000
#define FAPPCOMMAND_KEY 0
#define FAPPCOMMAND_OEM 0x1000
#define FAPPCOMMAND_MASK 0xF000
#define GET_APPCOMMAND_LPARAM(lParam) ((short)(HIWORD(lParam) & ~FAPPCOMMAND_MASK))
#define APPCOMMAND_BROWSER_BACKWARD 1
#define APPCOMMAND_BROWSER_FORWARD 2
/* not supported yet
#define APPCOMMAND_BROWSER_SEARCH         5
#define APPCOMMAND_HELP                   27
#define APPCOMMAND_BROWSER_REFRESH        3
#define APPCOMMAND_FIND                   28
#define APPCOMMAND_COPY                   36
#define APPCOMMAND_CUT                    37
#define APPCOMMAND_PASTE                  38
*/

const int SPLIT_LINE_WIDTH = 3; // width of the split line in points
// if the middle toolbar is visible, the composition will be SPLIT_LINE_WIDTH + toolbar + SPLIT_LINE_WIDTH

const int MIN_WIN_WIDTH = 2; // minimal panel width

extern BOOL CacheNextSetFocus;

BOOL MainFrameIsActive = FALSE;

// code for testing time losses
/*
  const char *s1 = "aj hjka sakjSJKAHS AJKSH JKDSHFJSDH FJS HDFJSD HFJS";
  const char *s2 = "Aj hjka sakjSJKAHS AJKSH JKDSHFJSDH FJS HDFJSD HFJS";

  LARGE_INTEGER t1, t2, t3, f;

  int len1 = strlen(s1);
  int count = 100000;
  QueryPerformanceCounter(&t1);
  int c = 0;
  int i;
  for (i = 0; i < count; i++)
    c += MemICmp(s1, s2, len1);
  QueryPerformanceCounter(&t2);
  c = 0;
  for (i = 0; i < count; i++)
    c += StrICmp(s1, len1, s2, len1);
  QueryPerformanceCounter(&t3);

  QueryPerformanceFrequency(&f);

  char buff[200];
  double a = (double)(t2.QuadPart - t1.QuadPart) / f.QuadPart;
  double b = (double)(t3.QuadPart - t2.QuadPart) / f.QuadPart;
  sprintf(buff, "t1=%1.4lg\nt2=%1.4lg", a, b);
  MessageBox(HWindow, buff, "Results", MB_OK);
*/

//****************************************************************************
//
// HtmlHelp support
//

// feature 069 (F-P1-10): the install directory as UTF-8 (feature 520: 0 and "" when it does not
// fit or cannot be read - never the code-page form). The
// language and plug-in loaders use SalGetModuleDirU8 (salfileio.h, feature 170: no fallback,
// loaded wide), and so does the conversion-table loader (feature 171).
DWORD GetModuleFileNameU8(HMODULE module, char* buf, DWORD bufSize)
{
    WCHAR pathW[MAX_PATH];
    DWORD len = GetModuleFileNameW(module, pathW, _countof(pathW));
    if (len != 0 && len < _countof(pathW) && SalWToU8(pathW, -1, buf, bufSize) != 0)
        return (DWORD)strlen(buf);
    if (buf != NULL && bufSize > 0)
        buf[0] = 0;
    return 0;
}

// universal callback for our MessageBox when the user clicks the HELP button
// should be called, for example, like this:
//    MSGBOXEX_PARAMS params;
//    params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;
//    params.ContextHelpId = IDH_LICENSE;
//    params.HelpCallback = MessageBoxHelpCallback;
void CALLBACK MessageBoxHelpCallback(LPHELPINFO helpInfo)
{
    OpenHtmlHelp(NULL, MainWindow->HWindow, HHCDisplayContext, (UINT)helpInfo->dwContextId, FALSE); // MSGBOXEX_PARAMS::ContextHelpId
}

CSalamanderHelp SalamanderHelp;

void CSalamanderHelp::OnHelp(HWND hWindow, UINT helpID, HELPINFO* helpInfo,
                             BOOL ctrlPressed, BOOL shiftPressed)
{
    if (!ctrlPressed && !shiftPressed)
    {
        OpenHtmlHelp(NULL, hWindow, HHCDisplayContext, helpID, FALSE);
    }
}

void CSalamanderHelp::OnContextMenu(HWND hWindow, WORD xPos, WORD yPos)
{
}

typedef struct tagHH_LAST_ERROR
{
    int cbStruct;
    HRESULT hr;
    BSTR description;
} HH_LAST_ERROR;

BOOL OpenHtmlHelp(char* helpFileName, HWND parent, CHtmlHelpCommand command, DWORD_PTR dwData, BOOL quiet)
{
    //  SalMessageBox(parent, "This beta version doesn't contain help.\nPlease wait for the next beta version.",
    //                "Open Salamander Help", MB_OK | MB_ICONINFORMATION);

    HANDLES(EnterCriticalSection(&OpenHtmlHelpCS));

    char helpPath[MAX_PATH + 50];
    if (CurrentHelpDir[0] == 0)
    {
        char helpSubdir[MAX_PATH];
        helpSubdir[0] = 0;
        CLanguage language;
        if (language.Init(Configuration.LoadedSLGName, NULL))
        {
            lstrcpyn(helpSubdir, language.HelpDir, MAX_PATH);
            language.Free();
        }
        if (helpSubdir[0] == 0)
        {
            TRACE_E("OpenHtmlHelp(): unable to get (or empty) SLGHelpDir!");
            strcpy(helpSubdir, "english");
        }
        BOOL ok = FALSE;
        // feature 069 (F-P1-10): the ANSI GetModuleFileName returned the install
        // directory in the code page and DirExists below is the strict UTF-8
        // facade, so on an install path with a non-ASCII character (or a
        // portable copy under such a path) F1 reported that help cannot be
        // found although help\english\ sits right next to the executable.
        // The whole chain moves: this producer, the search below, and the
        // HtmlHelp call at the end of the function.
        if (GetModuleFileNameU8(HInstance, CurrentHelpDir, MAX_PATH) != 0 &&
            CutDirectory(CurrentHelpDir) &&
            SalPathAppend(CurrentHelpDir, "help", MAX_PATH) &&
            DirExists(CurrentHelpDir))
        {
            lstrcpyn(helpPath, CurrentHelpDir, MAX_PATH);
            if (!SalPathAppend(helpPath, helpSubdir, MAX_PATH) ||
                !DirExists(helpPath))
            { // the directory from the current .slg file does not exist
                lstrcpyn(helpPath, CurrentHelpDir, MAX_PATH);
                if (_stricmp(helpSubdir, "english") == 0 || // we already tested "english" and it does not exist so no point in trying again
                    !SalPathAppend(helpPath, "english", MAX_PATH) ||
                    !DirExists(helpPath))
                { // the ENGLISH directory does not exist
                    lstrcpyn(helpPath, CurrentHelpDir, MAX_PATH);
                    if (SalPathAppend(helpPath, "*", MAX_PATH))
                    { // try to find at least some other directory
                        // feature 069 (F-P1-10): the path is UTF-8 now, so the
                        // search must go through the facade too
                        WIN32_FIND_DATA data;
                        WIN32_FIND_DATAW dataW;
                        char helpNameU8[SAL_FIND_NAME_U8];
                        HANDLE find = SalFindFirstFile(helpPath, &dataW); // registers with HANDLES itself
                        if (find != INVALID_HANDLE_VALUE)
                        {
                            do
                            {
                                SalConvertFindDataW(&dataW, &data, helpNameU8, sizeof(helpNameU8), NULL, 0);
                                if (strcmp(helpNameU8, ".") != 0 && strcmp(helpNameU8, "..") != 0 &&
                                    (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) // only if it is a directory
                                {
                                    lstrcpyn(helpPath, CurrentHelpDir, MAX_PATH);
                                    if (SalPathAppend(helpPath, helpNameU8, MAX_PATH))
                                    {
                                        ok = TRUE;
                                        break;
                                    }
                                }
                            } while (SalFindNextFile(find, &dataW));
                            HANDLES(FindClose(find));
                        }
                    }
                }
                else
                    ok = TRUE;
            }
            else
                ok = TRUE;
            if (ok)
                lstrcpyn(CurrentHelpDir, helpPath, MAX_PATH);
        }
        if (!ok)
        {
            CurrentHelpDir[0] = 0;

            HANDLES(LeaveCriticalSection(&OpenHtmlHelpCS));

            if (!quiet)
            {
                SalMessageBox(parent, LoadStrU8(IDS_FAILED_TO_FIND_HELP),
                              LoadStrU8(IDS_HELPERROR), MB_OK | MB_ICONEXCLAMATION);
            }
            return FALSE;
        }
    }

    HANDLES(LeaveCriticalSection(&OpenHtmlHelpCS));

    HH_FTS_QUERY query;
    DWORD uCommand = 0;
    // feature 069 (F-P1-10): only the help FILE PATH needs to be wide.  'dwData'
    // may carry an ANSI payload, and this is a plugin-facing service
    // (CSalamanderGeneral::OpenHtmlHelp): spl_gen.h documents dwData as a topic
    // string for HHCDisplayTOC, a keyword for HHCDisplayIndex and an
    // HH_FTS_QUERY - the A struct in this build - for HHCDisplaySearch.  Handing
    // any of those to HtmlHelpW would make it read a narrow string as wide, so
    // the wide call is used only when dwData carries no caller-supplied text.
    BOOL dwDataIsAnsiPayload = dwData != 0 &&
                               (command == HHCDisplayTOC ||     // topic string
                                command == HHCDisplayIndex ||   // keyword string
                                command == HHCDisplaySearch);   // HH_FTS_QUERYA
    switch (command)
    {
    case HHCDisplayTOC:
    {
        uCommand = HH_DISPLAY_TOC;
        break;
    }

    case HHCDisplayIndex:
    {
        uCommand = HH_DISPLAY_INDEX;
        if (dwData == 0)
            dwData = 0;
        break;
    }

    case HHCDisplaySearch:
    {
        uCommand = HH_DISPLAY_SEARCH;
        if (dwData == 0)
        {
            ZeroMemory(&query, sizeof(query));
            query.cbStruct = sizeof(query);
            dwData = (DWORD_PTR)&query;
        }
        break;
    }

    case HHCDisplayContext:
    {
        uCommand = HH_HELP_CONTEXT;
        break;
    }

    default:
    {
        TRACE_E("OpenHtmlHelp(): unknown command = " << command);
        return FALSE;
    }
    }

    if (helpFileName != NULL) // plugin help: to open the window in the right position
    {                         // with remembered Favorites, we must open "salamand.chm" first (then
                              // the plugin help opens in this same window)
        lstrcpyn(helpPath, CurrentHelpDir, MAX_PATH);
        WCHAR mainHelpW[MAX_PATH + 50];
        if (SalPathAppend(helpPath, "salamand.chm", MAX_PATH) &&
            FileExists(helpPath) && SalU8ToW(helpPath, -1, mainHelpW, _countof(mainHelpW)) != 0)
        {
            HtmlHelpW(NULL, mainHelpW, HH_DISPLAY_TOC, 0); // ignore potential error; feature 520: wide (UTF-8 path)
        }
    }

    BOOL ret = FALSE;

    lstrcpyn(helpPath, CurrentHelpDir, MAX_PATH);
    if (SalPathAppend(helpPath, helpFileName == NULL ? "salamand.chm" : helpFileName, MAX_PATH) &&
        FileExists(helpPath))
    {
        // feature 069 (F-P1-10): helpPath is UTF-8 (see the note above) and the
        // un-suffixed HtmlHelp is the ANSI entry point, so a help file under a
        // non-ASCII install path could not be opened.  The wide call is taken
        // only when dwData carries no ANSI payload (see dwDataIsAnsiPayload) -
        // for the zero/self-built HH_FTS_QUERY case the A and W structs are
        // layout-identical and every string member is NULL, so that one is safe.
        WCHAR helpPathW[MAX_PATH + 50];
        BOOL useWideHelp = !dwDataIsAnsiPayload &&
                           SalU8ToW(helpPath, -1, helpPathW, _countof(helpPathW)) != 0;
        HWND helpWnd;
        if (useWideHelp)
            helpWnd = HtmlHelpW(NULL, helpPathW, uCommand, dwData);
        else
        {
#pragma warning(suppress : 4995) // code-page call: a plug-in's help topic or search text is code-page text only the A entry point reads (feature 069 limit); plugin-ansi-services-interface-decision
            helpWnd = HtmlHelpA(NULL, helpPath, uCommand, dwData);
        }
        if (helpWnd == NULL)
        {
            BOOL errorHandled = FALSE;
            HH_LAST_ERROR lasterror;
            lasterror.cbStruct = sizeof(lasterror);
            if (HtmlHelpW(NULL, NULL, HH_GET_LAST_ERROR, (DWORD_PTR)&lasterror) != NULL) // no path: the same struct for A and W
            {
                // Only report an error if we found one:
                if (FAILED(lasterror.hr))
                {
                    // Is there a text message to display...
                    if (lasterror.description)
                    {
                        if (!quiet)
                        {
                            char* text = SalWToU8Alloc(lasterror.description); // feature 526: UTF-8, whole
                            SysFreeString(lasterror.description);

                            // Display
                            SalMessageBox(parent, text != NULL ? text : LoadStrU8(IDS_FAILED_TO_LAUNCH_HELP),
                                          LoadStrU8(IDS_HELPERROR), MB_OK);
                            free(text);
                        }
                        errorHandled = TRUE;
                    }
                }
            }
            if (!errorHandled && !quiet)
            {
                SalMessageBox(parent, LoadStrU8(IDS_FAILED_TO_LAUNCH_HELP),
                              LoadStrU8(IDS_HELPERROR), MB_OK | MB_ICONEXCLAMATION);
            }
        }
        else
        {
            ret = TRUE;
        }
    }
    else
    {
        if (!quiet)
        {
            SalMessageBox(parent, LoadStrU8(IDS_FAILED_TO_FIND_HELP),
                          LoadStrU8(IDS_HELPERROR), MB_OK | MB_ICONEXCLAMATION);
        }
    }
    return ret;
}

//****************************************************************************
//
// CMWDropTarget
//
// used only for moving dragged images
//

class CMWDropTarget : public IDropTarget
{
private:
    long RefCount; // object lifetime

public:
    CMWDropTarget()
    {
        RefCount = 1;
    }

    virtual ~CMWDropTarget()
    {
        if (RefCount != 0)
            TRACE_E("Preliminary destruction of object");
    }

    STDMETHOD(QueryInterface)
    (REFIID refiid, void FAR* FAR* ppv)
    {
        if (refiid == IID_IUnknown || refiid == IID_IDropTarget)
        {
            *ppv = this;
            AddRef();
            return NOERROR;
        }
        else
        {
            *ppv = NULL;
            return E_NOINTERFACE;
        }
    }

    STDMETHOD_(ULONG, AddRef)
    (void) { return ++RefCount; }
    STDMETHOD_(ULONG, Release)
    (void)
    {
        if (--RefCount == 0)
        {
            delete this;
            return 0; // cannot touch the object anymore, it no longer exists
        }
        return RefCount;
    }

    STDMETHOD(DragEnter)
    (IDataObject* pDataObject, DWORD grfKeyState,
     POINTL pt, DWORD* pdwEffect)
    {
        if (ImageDragging)
            ImageDragEnter(pt.x, pt.y);
        *pdwEffect = DROPEFFECT_NONE;
        return S_OK;
    }

    STDMETHOD(DragOver)
    (DWORD grfKeyState, POINTL pt, DWORD* pdwEffect)
    {
        if (ImageDragging)
            ImageDragMove(pt.x, pt.y);
        *pdwEffect = DROPEFFECT_NONE;
        return S_OK;
    }

    STDMETHOD(DragLeave)
    ()
    {
        if (ImageDragging)
            ImageDragLeave();
        return E_UNEXPECTED;
    }

    STDMETHOD(Drop)
    (IDataObject* pDataObject, DWORD grfKeyState, POINTL pt,
     DWORD* pdwEffect)
    {
        *pdwEffect = DROPEFFECT_NONE;
        return E_UNEXPECTED;
    }
};

//
// ****************************************************************************
// MyShutdownBlockReasonCreate a MyShutdownBlockReasonDestroy
//
// Vista+: dynamically obtain functions for setting/clearing shutdown block reasons
//

BOOL MyShutdownBlockReasonCreate(HWND hWnd, LPCWSTR pwszReason)
{
    typedef BOOL(WINAPI * FT_ShutdownBlockReasonCreate)(HWND hWnd, LPCWSTR pwszReason);
    static FT_ShutdownBlockReasonCreate shutdownBlockReasonCreate = NULL;
    if (shutdownBlockReasonCreate == NULL && User32DLL != NULL && WindowsVistaAndLater)
    {
        shutdownBlockReasonCreate = (FT_ShutdownBlockReasonCreate)GetProcAddress(User32DLL,
                                                                                 "ShutdownBlockReasonCreate"); // Min: Vista
    }
    if (shutdownBlockReasonCreate != NULL)
        return shutdownBlockReasonCreate(hWnd, pwszReason);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL MyShutdownBlockReasonDestroy(HWND hWnd)
{
    typedef BOOL(WINAPI * FT_ShutdownBlockReasonDestroy)(HWND hWnd);
    static FT_ShutdownBlockReasonDestroy shutdownBlockReasonDestroy = NULL;
    if (shutdownBlockReasonDestroy == NULL && User32DLL != NULL && WindowsVistaAndLater)
    {
        shutdownBlockReasonDestroy = (FT_ShutdownBlockReasonDestroy)GetProcAddress(User32DLL,
                                                                                   "ShutdownBlockReasonDestroy"); // Min: Vista
    }
    if (shutdownBlockReasonDestroy != NULL)
        return shutdownBlockReasonDestroy(hWnd);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

//
// ****************************************************************************
// Closing for an update (feature 080)
//
// An installer that has to replace our files asks the Restart Manager to close us:
// WM_QUERYENDSESSION and then WM_ENDSESSION, both with ENDSESSION_CLOSEAPP. Nobody kills the
// process and nobody sits at the machine, so we decide at the question (no side effects) and
// act at the instruction (the ordinary exit sequence, but without ever asking anything).
// Measured protocol facts: specs/080-restart-manager-upgrade/research.md R2;
// contract: specs/080-restart-manager-upgrade/contracts/close-request.md
//
// The request state is file-scope on purpose: the WM_ENDSESSION branch uses it after the
// execute stage returns, when the main window object may already be gone. Main thread only.

static BOOL CloseAppAgreed = FALSE;       // the question stage agreed; WM_ENDSESSION is expected
static BOOL CloseAppExecuting = FALSE;    // TRUE around the re-dispatch from WM_ENDSESSION = the execute stage
static BOOL CloseAppSwallowClose = FALSE; // one-shot: ignore the WM_CLOSE the Restart Manager sends right after WM_ENDSESSION
static DWORD CloseAppExecuteTime = 0;     // GetTickCount() at the start of the execute stage

// the Restart Manager waits 30 s for the process to end (measured), plus a margin
#define CLOSEAPP_SWALLOW_CLOSE_MS 35000

#define CLOSEAPP_MAX_WINDOWS 512

struct CCloseAppEnumData
{
    DWORD ProcessId;
    HWND MainWnd;
    TDirectArray<HWND>* FindWnds;
    CSalCloseAppWindow* Windows;
    HWND* Handles; // parallel to Windows, for the trace only
    int Count;
    BOOL Overflow;
};

static BOOL CALLBACK CloseAppEnumWindowsProc(HWND hwnd, LPARAM lParam)
{
    CCloseAppEnumData* data = (CCloseAppEnumData*)lParam;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != data->ProcessId)
        return TRUE;
    if (data->Count >= CLOSEAPP_MAX_WINDOWS)
    {
        data->Overflow = TRUE;
        return FALSE;
    }
    data->Handles[data->Count] = hwnd;
    CSalCloseAppWindow& w = data->Windows[data->Count++];
    w.Visible = IsWindowVisible(hwnd);
    w.Style = (DWORD)GetWindowLongPtr(hwnd, GWL_STYLE);
    w.ExStyle = (DWORD)GetWindowLongPtr(hwnd, GWL_EXSTYLE);
    w.Kind = scawOther;
    // feature 088: read, not asked - GetProp sends the window nothing
    w.ClosesUnattended = GetPropA(hwnd, SALCLOSEAPP_WINDOW_PROP) != NULL;
    if (hwnd == data->MainWnd)
        w.Kind = scawMain;
    else
    {
        char cls[100];
        if (GetClassNameA(hwnd, cls, _countof(cls)) > 0)
        {
            if (strcmp(cls, CVIEWERWINDOW_CLASSNAME) == 0)
                w.Kind = scawInternalViewer; // closed by the exit sequence without questions
            else if (strcmp(cls, "HH Parent") == 0)
                w.Kind = scawHelp; // the HTML Help window lives in our process and goes away with it
        }
        for (int i = 0; w.Kind == scawOther && i < data->FindWnds->Count; i++)
        {
            if ((*data->FindWnds)[i] == hwnd)
                w.Kind = scawFind;
        }
    }
    return TRUE;
}

// Makes the program eligible to be started again by an installer that closed it (Restart
// Manager). Update case only: not after a crash, a hang or a reboot. The command line carries
// identity (the title prefix and the icon given on the command line), never location - the
// panels' directories and the tabs come back from the stored configuration.
// Called when start-up is complete and whenever the forced title prefix / icon change.
// Contract: specs/080-restart-manager-upgrade/contracts/restart-registration.md
void RegisterRestartForUpdates()
{
    // the forced prefix is UTF-8 and was cut to TITLE_PREFIX_MAX bytes with lstrcpyn - possibly in the
    // middle of a character, which the strict converter refuses: drop a torn tail first. An EMPTY
    // forced prefix is an identity too (-t "" forces "no prefix" over the configured one).
    char prefixU8[TITLE_PREFIX_MAX];
    lstrcpyn(prefixU8, Configuration.TitleBarPrefixForced, _countof(prefixU8));
    SalU8TrimIncompleteTail(prefixU8);
    WCHAR prefixW[TITLE_PREFIX_MAX + 1];
    prefixW[0] = 0;
    BOOL hasPrefix = Configuration.UseTitleBarPrefixForced != 0;
    if (hasPrefix && prefixU8[0] != 0 && SalU8ToW(prefixU8, -1, prefixW, _countof(prefixW)) <= 0)
        hasPrefix = FALSE; // not convertible: better no prefix than a wrong one
    BOOL hasIcon = Configuration.MainWindowIconIndexForced != -1;

    WCHAR cmdLine[RESTART_MAX_CMD_LINE];
    if (!SalRestartCommandLine(cmdLine, _countof(cmdLine), hasPrefix, prefixW,
                               hasIcon, Configuration.MainWindowIconIndexForced))
        cmdLine[0] = 0;

    HRESULT hr = RegisterApplicationRestart(cmdLine, RESTART_NO_CRASH | RESTART_NO_HANG | RESTART_NO_REBOOT);
    if (FAILED(hr))
        TRACE_E("RegisterApplicationRestart() failed, hr=0x" << std::hex << hr << std::dec);
}

//
// ****************************************************************************
// feature 123: the notification about a new version found by the automatic check
//
// Contract: specs/123-new-version-check/contracts/ui.md, "Showing". The notification never
// appears while another modal window or a menu is open, and it takes the keyboard only from a
// user who is not doing anything.

static BOOL UpdateNoticePending = FALSE;   // a start-up result waits to be shown
static CSalUpdRelease UpdateNoticeRelease; // valid when UpdateNoticePending
static int UpdateNoticeTries = 0;          // how many times it could not be shown yet
static CUpdateNoticeForm UpdateNoticePendingForm = unfClassic; // feature 420: the form of the waiting one
static BOOL UpdateFlowNotify = TRUE; // feature 420: the running download's result is to be shown

// how long the user must have been idle for the notification to be activated
#define UPDATENOTICE_IDLE_MS 2000

// TRUE when a dialog or message box of this thread other than 'except' is on screen - also one
// that has no owner or another owner and therefore leaves the main window enabled
static BOOL CALLBACK UpdateNoticeOtherDialogProc(HWND hwnd, LPARAM lParam)
{
    HWND* data = (HWND*)lParam; // [0] in: the window to ignore, [1] out: the dialog found
    if (hwnd != data[0] && IsWindowVisible(hwnd))
    {
        char cls[20];
        if (GetClassNameA(hwnd, cls, _countof(cls)) > 0 && strcmp(cls, "#32770") == 0)
        {
            data[1] = hwnd;
            return FALSE;
        }
    }
    return TRUE;
}

void CMainWindow::TryShowUpdateNotice()
{
    CALL_STACK_MESSAGE1("CMainWindow::TryShowUpdateNotice()");
    if (!UpdateNoticePending)
    {
        KillTimer(HWindow, IDT_UPDATENOTICE);
        return;
    }
    if (UpdateNotice_FindAny() != NULL) // one notification per user: another instance shows it
    {
        UpdateNoticePending = FALSE;
        KillTimer(HWindow, IDT_UPDATENOTICE);
        return;
    }
    BOOL canShow = (CanClose || CanCloseButInEndSuspendMode) && // start-up finished
                   IsWindowEnabled(HWindow) &&                  // no modal window owned by us is open
                   IsWindowVisible(HWindow) && !IsIconic(HWindow) &&
                   GetCapture() == NULL && // no drag, no popup menu of ours
                   (MenuBar == NULL || !MenuBar->IsInMenuLoop());
    if (canShow)
    {
        GUITHREADINFO gti;
        gti.cbSize = sizeof(gti);
        if (GetGUIThreadInfo(GetCurrentThreadId(), &gti) &&
            (gti.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE)) != 0)
            canShow = FALSE; // a system menu (e.g. a shell context menu) or a move/size loop
    }
    if (canShow)
    {
        HWND data[2] = {NULL, NULL};
        EnumThreadWindows(GetCurrentThreadId(), UpdateNoticeOtherDialogProc, (LPARAM)data);
        if (data[1] != NULL)
            canShow = FALSE; // some dialog or message box of the main thread is open
    }
    if (!canShow)
    {
        // try again in a second; after half a minute of waiting (a minimised window, a dialog
        // left open) every ten seconds is often enough
        if (UpdateNoticeTries < 1000)
            UpdateNoticeTries++;
        SetTimer(HWindow, IDT_UPDATENOTICE, UpdateNoticeTries <= 30 ? 1000 : 10000, NULL);
        return;
    }
    UpdateNoticePending = FALSE;
    KillTimer(HWindow, IDT_UPDATENOTICE);

    // the keyboard is taken only from a user who is not working: our window is in front, nothing
    // is typed in the command line and there was no input for a moment
    BOOL activate = GetForegroundWindow() == HWindow;
    if (activate && EditWindow != NULL && EditWindow->GetEditLine() != NULL &&
        EditWindow->GetEditLine()->HWindow != NULL &&
        GetWindowTextLengthW(EditWindow->GetEditLine()->HWindow) > 0)
        activate = FALSE;
    if (activate)
    {
        LASTINPUTINFO lii;
        lii.cbSize = sizeof(lii);
        if (GetLastInputInfo(&lii) && GetTickCount() - lii.dwTime < UPDATENOTICE_IDLE_MS)
            activate = FALSE;
    }
    UpdateNotice_Show(HWindow, UpdateNoticeRelease, activate, UpdateNoticePendingForm);
}

// feature 420: queues the notification in 'form' (shown when nothing is in its way)
static void QueueUpdateNotice(CMainWindow* wnd, const CSalUpdRelease& release, CUpdateNoticeForm form)
{
    UpdateNoticeRelease = release;
    UpdateNoticePendingForm = form;
    UpdateNoticePending = TRUE;
    UpdateNoticeTries = 0;
    wnd->TryShowUpdateNotice();
}

// feature 420 (UX test 1, 2): a check the user asked for showed the classic form at once while the
// installer downloads; when the download ends, the classic form is replaced when it is still open,
// and nothing more happens when the user already answered it (Remind Me Later, Skip, Download)
static BOOL UpdateClassicDuringDownload = FALSE;
static CSalUpdVersion UpdateClassicVersion;
static BOOL UpdateDownloadSkippedAtStart = FALSE; // round 3 M2: the version was skipped before the download

// feature 421 / 422: the flow was started by the user in the application (Help > Check for New Version, the
// About box's Check now, a level chosen in the notification) - it always shows the notification, it never
// installs on its own (maintainer requirement of 422); the automatic install follows only the background
// check at start-up
static BOOL UpdateFlowUserAsked = FALSE;

// feature 421: the silent automatic install waits for its moment (contracts/ui.md, research R1)
static BOOL UpdateSilentPending = FALSE;
static CSalUpdRelease UpdateSilentRelease;
static BOOL UpdateSilentTried = FALSE; // started once in this session for UpdateSilentTriedVersion
static CSalUpdVersion UpdateSilentTriedVersion = {0, 0, 0};
static BOOL UpdateSilentDue = FALSE; // the idle part of the main loop is to look (TrySilentUpdateInstall)
// 421 review 2 S-A / 422: the user decided about this version in this session (cancelled Download &
// Install, asked for the check in the application) - offered, never installed silently
static BOOL UpdateSilentCancelled = FALSE;
static CSalUpdVersion UpdateSilentCancelledVersion = {0, 0, 0};
#define UPDATESILENT_RETRY_MS 5000

// how ShowDownloadedUpdate shows the notification
#define UPDSHOW_QUEUE 0   // when nothing is in its way, without the keyboard when the user works (123)
#define UPDSHOW_NOW 1     // at once, activated (a check the user asked for)
#define UPDSHOW_REPLACE 2 // at once in place of our open classic form, without taking the keyboard

// feature 421: the automatic level installs 'release' without a window as soon as its moment comes
static void StartSilentUpdateInstall(CMainWindow* wnd, const CSalUpdRelease& release)
{
    UpdateSilentPending = TRUE;
    UpdateSilentRelease = release;
    TRACE_I("Update: the silent automatic install waits for its moment");
    SetTimer(wnd->HWindow, IDT_UPDATEAUTOINSTALL, UPDATESILENT_RETRY_MS, NULL);
    UpdateSilentDue = TRUE; // perhaps now already: the next idle moment of the main loop looks
}

// feature 422: the user decides about 'version' in this session - a waiting silent install of it ends
static void UpdateSilentLeaveToUser(CMainWindow* wnd, const CSalUpdVersion& version)
{
    UpdateSilentCancelled = TRUE;
    UpdateSilentCancelledVersion = version;
    if (UpdateSilentPending && SalUpdVersionCompare(UpdateSilentRelease.Version, version) == 0)
    {
        UpdateSilentPending = FALSE;
        KillTimer(wnd->HWindow, IDT_UPDATEAUTOINSTALL);
    }
}

// feature 420: a verified installer of 'release' is in the updates folder - offer it, or (features
// 421 / 422) after the background check at the automatic level plan it and install it right away
// without a window; 'userAsked': the flow was started by the user in the application - always offered
static void ShowDownloadedUpdate(CMainWindow* wnd, const CSalUpdRelease& release, int how, BOOL userAsked)
{
    BOOL activateNow = how == UPDSHOW_NOW;
    // review S2: the settings are read again - they may have changed while the installer downloaded
    CUpdateState state;
    UpdateCheck_LoadState(&state);
    CSalUpdLevel level = UpdInstall_GetLevel();
    if (!state.CheckAtStartup && !UpdateTestMode && !userAsked)
        return; // the check was turned off meanwhile: nothing is offered or armed
    if (level == sulNotify) // "notify me only" was chosen meanwhile: feature 123's notification
    {
        if (how == UPDSHOW_REPLACE)
            return; // the classic form is on screen already
        if (activateNow)
            UpdateNotice_Show(wnd->HWindow, release, TRUE, unfClassic);
        else
            QueueUpdateNotice(wnd, release, unfClassic);
        return;
    }
    CUpdateNoticeForm form = unfOffer;
    CSalUpdArm arm;
    BOOL hasArm = UpdInstall_LoadArm(&arm);
    if (hasArm && SalUpdVersionCompare(arm.Version, release.Version) < 0)
    {
        // review 2: an update armed for an older version gives way to the newer one (the start-up
        // completion must not install the older version)
        UpdInstall_SkipVersion(arm.Version);
        hasArm = FALSE;
    }
    if (level == sulAutomatic && userAsked)
        UpdateSilentLeaveToUser(wnd, release.Version); // 422: the user decides - the notification, no silent install
    // review S1: an arm whose launches are used up is never started on its own - offered only; round 4
    // SHOULD: a version the user skipped is never installed on its own either - a check the user asked
    // for offers it
    BOOL skipped = !UpdateTestMode && state.HasSkipped && SalUpdVersionCompare(state.Skipped, release.Version) == 0;
    if (level == sulAutomatic && !userAsked && !skipped && SalUpdAutomaticArmUsable(hasArm, arm, release.Version))
    {
        UpdInstall_Arm(release, SALUPD_ARM_AUTOMATIC);
        // features 421 / 422: no window - the plan is installed right away when nothing can be lost; a
        // plan whose installer ran since it was planned (or used up) is offered instead (420 round 6,
        // the maintainer's lock-out trap)
        CSalUpdArm planned;
        BOOL hasPlanned = UpdInstall_LoadArm(&planned);
        // 421 review 2: never closed under the user - a notification the user works in (it has the
        // keyboard) and a version the user decided about in this session are offered instead
        HWND open = UpdateNotice_GetWindow();
        BOOL userInIt = open != NULL && IsWindow(open) && GetForegroundWindow() == open;
        BOOL cancelled = UpdateSilentCancelled && SalUpdVersionCompare(UpdateSilentCancelledVersion, release.Version) == 0;
        if (SalUpdSilentInstallPlanned(hasPlanned, planned, release.Version) && !userInIt && !cancelled)
        {
            CSalUpdRelease shown;
            if (UpdateNotice_GetRelease(&shown) && SalUpdVersionCompare(shown.Version, release.Version) == 0)
                UpdateNotice_Close(); // what is left of an earlier notification of it
            if (UpdateNoticePending && SalUpdVersionCompare(UpdateNoticeRelease.Version, release.Version) == 0)
                UpdateNoticePending = FALSE;
            StartSilentUpdateInstall(wnd, release);
            return;
        }
    }
    if (how != UPDSHOW_QUEUE)
    {
        UpdateNoticePending = FALSE;
        UpdateNotice_Show(wnd->HWindow, release, activateNow, form);
    }
    else
        QueueUpdateNotice(wnd, release, form);
}

void CMainWindow::StartUpdateFlow(const CSalUpdRelease& release, BOOL classicNow, BOOL notify, int userAsked)
{
    CALL_STACK_MESSAGE3("CMainWindow::StartUpdateFlow(, %d, %d)", classicNow, notify);
    // feature 422: the background check at start-up (it notifies, not at once) is the only one that is not the user's
    UpdateFlowUserAsked = userAsked == -1 ? (classicNow || !notify) : userAsked != 0;
    BOOL ready = FALSE;
    if (UpdInstall_AfterCheck(HWindow, release, &ready) == suacDownload)
    {
        if (ready) // a verified installer from an earlier session
        {
            ShowDownloadedUpdate(this, release, classicNow ? UPDSHOW_NOW : UPDSHOW_QUEUE, UpdateFlowUserAsked);
            return;
        }
        UpdateFlowNotify = notify;
        CUpdateState skipState; // round 3 M2: was this version skipped already when the download started?
        UpdateCheck_LoadState(&skipState);
        UpdateDownloadSkippedAtStart = skipState.HasSkipped && SalUpdVersionCompare(skipState.Skipped, release.Version) == 0;
        UpdInstall_TakeSkipClick(release.Version); // round 4: only a click during this download counts
        if (classicNow && notify) // a check the user asked for answers at once
        {
            UpdateNotice_Show(HWindow, release, TRUE, unfClassic);
            UpdateClassicDuringDownload = TRUE;
            UpdateClassicVersion = release.Version;
        }
        return; // the downloaded form follows (WM_USER_UPDATEDOWNLOAD_DONE)
    }
    if (!notify)
        return;
    if (classicNow)
    {
        UpdateNoticePending = FALSE;
        UpdateNotice_Show(HWindow, release, TRUE, unfClassic);
    }
    else
        QueueUpdateNotice(this, release, unfClassic);
}

// feature 420: the download of a new version's installer finished (WM_USER_UPDATEDOWNLOAD_DONE)
void CMainWindow::OnUpdateDownloadDone()
{
    CALL_STACK_MESSAGE1("CMainWindow::OnUpdateDownloadDone()");
    CUpdDownloadDone done;
    if (!UpdInstall_TakeDownloadResult(&done))
        return;
    // feature 421: Download & Install waits for this download - the click decides, not the level
    if (UpdInstall_TakeInstallRequest(done.Release.Version))
    {
        UpdateClassicDuringDownload = FALSE;
        UpdateDownloadSkippedAtStart = FALSE;
        UpdInstall_TakeSkipClick(done.Release.Version); // a Skip click dropped the request already
        HWND notice = UpdateNotice_GetWindow();
        HWND parent = notice != NULL && IsWindow(notice) ? notice : HWindow;
        if (!done.Ok)
        {
            UpdInstall_ReportDownloadFailed(parent, done.Release.Version); // the window offers Download again
            return;
        }
        // as Install Now: verified again, planned, started; a failure is reported and the window stays
        int res = UpdInstall_InstallNow(parent, done.Release);
        if (res == UPDNOW_STARTED)
            UpdateNotice_Close(); // the installer closes the program
        return;
    }
    // UX test 1, 2: a classic form shown for this version while the installer downloaded
    BOOL classicShown = UpdateClassicDuringDownload &&
                        SalUpdVersionCompare(UpdateClassicVersion, done.Release.Version) == 0;
    UpdateClassicDuringDownload = FALSE;
    HWND open = UpdateNotice_GetWindow();
    BOOL classicOpen = open != NULL && IsWindow(open) && UpdateNotice_GetForm() == unfClassic;
    // a version skipped meanwhile (also on another instance's notification) is neither offered nor
    // armed, and its installer does not stay on disk (UX test 2, item 6)
    CUpdateState state;
    UpdateCheck_LoadState(&state);
    // round 3 M2: only a skip made DURING the download counts - a check the user asked for on a
    // version skipped earlier offers it (123: "also a version skipped earlier")
    BOOL skippedAtStart = UpdateDownloadSkippedAtStart;
    UpdateDownloadSkippedAtStart = FALSE;
    // round 4 NOTE: and Skip clicked on this instance's notification during the download, always
    BOOL skipClicked = UpdInstall_TakeSkipClick(done.Release.Version);
    if (done.Ok && (skipClicked || (!UpdateTestMode && !skippedAtStart && state.HasSkipped &&
                                    SalUpdVersionCompare(state.Skipped, done.Release.Version) == 0)))
    {
        UpdInstall_SkipVersion(done.Release.Version);
        return;
    }
    if (classicShown && !classicOpen)
        return; // the user already answered it: the verified installer waits for the next check
    if (done.Ok)
    {
        // the downloaded form: in place of the classic one still open, else when nothing is in its way
        ShowDownloadedUpdate(this, done.Release, classicShown ? UPDSHOW_REPLACE : UPDSHOW_QUEUE, UpdateFlowUserAsked);
        return;
    }
    // no verified installer: 123's notification, unless it is already on screen
    if (UpdateFlowNotify && !classicOpen)
        QueueUpdateNotice(this, done.Release, unfClassic);
}

BOOL CMainWindow::SilentUpdateDue()
{
    return UpdateSilentDue;
}

#ifdef _DEBUG
// test seam, Debug builds only: a probe reads the decisions of the silent install
static void UpdateSilentProbeLog(const char* text)
{
    WCHAR logName[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(L"TC_UPDATE_PROBE_SILENTLOG", logName, _countof(logName));
    if (len == 0 || len >= _countof(logName))
        return;
    HANDLE f = NOHANDLES(CreateFileW(logName, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
                                     FILE_ATTRIBUTE_NORMAL, NULL));
    if (f == INVALID_HANDLE_VALUE)
        return;
    DWORD written;
    WriteFile(f, text, (DWORD)strlen(text), &written, NULL);
    WriteFile(f, "\r\n", 2, &written, NULL);
    NOHANDLES(CloseHandle(f));
}
#endif // _DEBUG

// feature 421: the silent automatic install - is this its moment? (research R1). Called only from the
// idle part of the main message loop: DecideCloseApp() inside any message handler sees the program busy.
void CMainWindow::TrySilentUpdateInstall()
{
    CALL_STACK_MESSAGE1("CMainWindow::TrySilentUpdateInstall()");
    UpdateSilentDue = FALSE;
    if (!UpdateSilentPending)
    {
        KillTimer(HWindow, IDT_UPDATEAUTOINSTALL);
        return;
    }
    const CSalUpdRelease& release = UpdateSilentRelease;
    CSalUpdArm arm;
    BOOL hasArm = UpdInstall_LoadArm(&arm);
    BOOL honoured = hasArm && UpdInstall_ArmHonoured(arm);
    CSalUpdVersion running;
    UpdateCheck_GetInstalledVersion(&running);
    BOOL tried = UpdateSilentTried && SalUpdVersionCompare(UpdateSilentTriedVersion, release.Version) == 0;
    // the cheap facts first; the process and window enumerations only when they can still matter
    CSalUpdSilentInstall d = SalUpdSilentInstallDecision(hasArm, arm, release.Version, honoured,
                                                         UpdInstall_IsEligible(NULL), UpdateTestMode, running, tried,
                                                         TRUE, FALSE, TRUE);
    if (d == susiNow)
    {
        // feature 422: no idle wait - right away when nothing can be lost
        CSalCloseAppDecision closeWhy = DecideCloseApp();
        BOOL closeAgree = closeWhy == scadAgree;
        // review S1: what the installer's close does not ask about but the user would lose - text typed
        // in the command line, a Quick Rename edit in progress (the close agrees with both)
        BOOL typing = closeAgree && (QuickRenameWindowActive() ||
                                     (EditWindow != NULL && EditWindow->GetEditLine() != NULL &&
                                      EditWindow->GetEditLine()->HWindow != NULL &&
                                      GetWindowTextLengthW(EditWindow->GetEditLine()->HWindow) > 0));
        // 422 review 2 S1: an open Find window (its typed criteria, the results of a finished search) - the
        // installer's close takes an idle one without asking, 421's idle wait used to protect it
        if (closeAgree && !typing)
        {
            TDirectArray<HWND> findWnds(10, 5);
            FindDialogQueue.AddToArray(findWnds);
            typing = findWnds.Count > 0;
        }
        if (typing)
            closeAgree = FALSE;
        BOOL last = closeAgree && UpdInstall_IsLastInstance();
        BOOL installer = last && UpdInstall_InstallerRunning();
        d = SalUpdSilentInstallDecision(hasArm, arm, release.Version, honoured, TRUE, UpdateTestMode, running, tried,
                                        last, installer, closeAgree);
        TRACE_I("Update: silent install - close agrees " << closeAgree << ", last instance " << last << ": "
                                                         << SalUpdSilentInstallName(d));
#ifdef _DEBUG
        char line[300];
        _snprintf_s(line, _TRUNCATE, "%s close=%s typing=%d agree=%d last=%d installer=%d", SalUpdSilentInstallName(d),
                    SalCloseAppDecisionName(closeWhy), typing, closeAgree, last, installer);
        UpdateSilentProbeLog(line);
#endif // _DEBUG
    }
#ifdef _DEBUG
    else
    {
        char line[200];
        _snprintf_s(line, _TRUNCATE, "%s (plan: arm %d source %u launches %u confirmed %u honoured %d tried %d)",
                    SalUpdSilentInstallName(d), hasArm, arm.Source, arm.Launches, arm.ConfirmedAt, honoured, tried);
        UpdateSilentProbeLog(line);
    }
#endif // _DEBUG
    if (d == susiWait)
        return; // the timer looks again
    UpdateSilentPending = FALSE;
    KillTimer(HWindow, IDT_UPDATEAUTOINSTALL);
    if (d != susiNow)
    {
        TRACE_I("Update: the silent automatic install is not made in this session");
        // found on the way (fix-log): the level was lowered meanwhile (Configuration > General drops the
        // automatic plan) - the downloaded update is shown as that level shows it, instead of vanishing
        // until the next check a day later; never for a skipped version, never with the check off
        CUpdateState state;
        UpdateCheck_LoadState(&state);
        BOOL skipped = state.HasSkipped && SalUpdVersionCompare(state.Skipped, release.Version) == 0;
        if (!hasArm && !tried && UpdInstall_GetLevel() != sulAutomatic && (state.CheckAtStartup || UpdateTestMode) &&
            (UpdateTestMode || !skipped) && UpdInstall_HasVerified(release))
        {
            CSalUpdRelease shown = release;
            ShowDownloadedUpdate(this, shown, UPDSHOW_QUEUE, FALSE);
        }
        return; // the next start decides (feature 422: never the exit)
    }
    UpdateSilentTried = TRUE;
    UpdateSilentTriedVersion = release.Version;
    CSalUpdRelease copy = release;
    // as Install Now (research R2): verified again, the launch counted, a failure reported and the plan
    // from before restored (the next start offers it instead of installing it). Review S3: called from the
    // idle part of the main loop - busy (and not closable) while it runs, as the other idle actions that
    // may show a message box are; the installer's own close comes after this returns.
    BOOL oldBusy = SalamanderBusy;
    BOOL oldCannotClose = CannotCloseSalMainWnd;
    SalamanderBusy = TRUE;
    CannotCloseSalMainWnd = TRUE;
    UpdInstall_InstallNow(HWindow, copy);
    CannotCloseSalMainWnd = oldCannotClose;
    SalamanderBusy = oldBusy;
}

void CMainWindow::OnUpdateDownloadCancelled(const CSalUpdVersion& version)
{
    UpdateSilentLeaveToUser(this, version); // a wait already running for it ends too
}

// feature 421: the level was changed in the notification - what it does to the open window
void CMainWindow::OnUpdateNoticeLevel(int level)
{
    CALL_STACK_MESSAGE2("CMainWindow::OnUpdateNoticeLevel(%d)", level);
    CSalUpdRelease release;
    if (level < (int)sulNotify || level > (int)sulAutomatic || !UpdateNotice_GetRelease(&release))
        return;
    BOOL offer = UpdateNotice_GetForm() == unfOffer;
    CSalUpdLevelChange change = SalUpdNoticeLevelChange(offer, (CSalUpdLevel)level, UpdInstall_DownloadInstallOffered(release));
    TRACE_I("Update: level " << level << " chosen in the notification, change " << (int)change);
    switch (change)
    {
    case sulchClassic:
        UpdateNotice_Reshow(HWindow, unfClassic);
        break;
    case sulchFlow: // download (or a verified installer at once); the classic form stays meanwhile, then the
        // offer replaces it - feature 422: a choice in the window is the user's, never a silent install
        StartUpdateFlow(release, TRUE, TRUE, TRUE);
        break;
    default:
        break;
    }
}

// a check for a new version finished (WM_USER_UPDATECHECK_DONE)
void CMainWindow::OnUpdateCheckDone()
{
    CALL_STACK_MESSAGE1("CMainWindow::OnUpdateCheckDone()");
    if (UpdateCheck_ManualUIWaiting())
        return; // the command that asked for the check takes the result itself
    CUpdateCheckDone done;
    if (!UpdateCheck_TakeResult(&done))
        return;
    if (UpdateAboutWindow != NULL) // the About dialog shows what the program knows
        PostMessage(UpdateAboutWindow, WM_USER_UPDATECHECK_DONE, 0, 0);
    // An automatic check is silent unless it found a newer version the user did not skip; so is
    // a result nobody waits for any more.
    CUpdateState state;
    UpdateCheck_LoadState(&state);
    // feature 420: a test announces the release whatever was skipped
    if (done.Result == surNewer &&
        (UpdateTestMode || SalUpdStartupNoticeWanted(done.Result, done.Release.Version, state.HasSkipped, state.Skipped)))
        StartUpdateFlow(done.Release, FALSE, TRUE); // download, or 123's notification
}

CSalCloseAppDecision
CMainWindow::DecideCloseApp()
{
    CALL_STACK_MESSAGE1("CMainWindow::DecideCloseApp()");

    CSalCloseAppSnapshot s;
    memset(&s, 0, sizeof(s));
    s.StartupFinished = CanClose || CanCloseButInEndSuspendMode;
    s.CloseInProgress = CannotCloseSalMainWnd;
    s.Busy = SalamanderBusy || !IsWindowEnabled(HWindow);
    s.InsidePlugin = AlreadyInPlugin > 0;
    s.FileOperations = ProgressDlgArray.RemoveFinishedDlgs();

    // Find windows: a running search makes a manual exit ask "stop searching?"
    TDirectArray<HWND> findWnds(10, 5);
    FindDialogQueue.AddToArray(findWnds);
    for (int i = 0; i < findWnds.Count; i++)
    {
        WindowsManager.CS.Enter(); // we do not want any changes to WindowsManager
        CFindDialog* findDlg = (CFindDialog*)WindowsManager.GetWindowPtr(findWnds[i]);
        if (findDlg != NULL && findDlg->IsSearchInProgress())
            s.FindSearching++;
        WindowsManager.CS.Leave();
    }

    if (LeftPanel != NULL && RightPanel != NULL)
    {
        s.ArchiveEditsPending = LeftPanel->AssocUsed || RightPanel->AssocUsed;
        s.PluginFSOpen = LeftPanel->Is(ptPluginFS) || RightPanel->Is(ptPluginFS);
    }
    if (DetachedFSList != NULL && DetachedFSList->Count > 0)
        s.PluginFSOpen = TRUE;

    // every top-level window of this process: a visible one the core cannot account for belongs
    // to a plug-in, and unloading that plug-in would make it ask
    static CSalCloseAppWindow windows[CLOSEAPP_MAX_WINDOWS + 1]; // main thread only
    static HWND handles[CLOSEAPP_MAX_WINDOWS + 1];
    CCloseAppEnumData data;
    data.ProcessId = GetCurrentProcessId();
    data.MainWnd = HWindow;
    data.FindWnds = &findWnds;
    data.Windows = windows;
    data.Handles = handles;
    data.Count = 0;
    data.Overflow = FALSE;
    BOOL enumOK = EnumWindows(CloseAppEnumWindowsProc, (LPARAM)&data);
    if (data.Overflow || !enumOK)
    { // more windows than we can look at, or the enumeration failed: never "agree" on a picture we do
        // not have - count the unknown rest as one unknown window (= decline)
        handles[data.Count] = NULL;
        CSalCloseAppWindow& w = windows[data.Count++];
        w.Visible = TRUE;
        w.Style = WS_CAPTION;
        w.ExStyle = 0;
        w.Kind = scawOther;
        w.ClosesUnattended = FALSE; // feature 088: the array is static - never inherit an old declaration
    }
    s.Windows = windows;
    s.WindowCount = data.Count;

    CSalCloseAppDecision decision = SalCloseAppDecide(s);
    if (decision == scadForeignWindow)
    { // name the window: a third-party DLL in our process could make every update decline, with no clue why
        for (int i = 0; i < data.Count; i++)
        {
            if (SalCloseAppWindowIsForeign(windows[i]))
            {
                char cls[100];
                if (handles[i] == NULL || GetClassNameA(handles[i], cls, _countof(cls)) == 0)
                    lstrcpynA(cls, "(unknown)", _countof(cls));
                TRACE_I("CMainWindow::DecideCloseApp(): declining because of the window 0x" << std::hex << (UINT_PTR)handles[i] << std::dec << ", class: " << cls);
                break;
            }
        }
    }
    return decision;
}

//
// ****************************************************************************
// CMainWindow
//

VOID CALLBACK SkipOneARTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime)
{
    SkipOneActivateRefresh = FALSE;
    KillTimer(hwnd, idEvent);
}

void CMainWindow::SafeHandleMenuNewMsg2(UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT* plResult)
{
    __try
    {
        IContextMenu3* contextMenu3 = NULL;
        *plResult = 0;
        if (uMsg == WM_MENUCHAR)
        {
            if (SUCCEEDED(ContextMenuNew->GetMenu2()->QueryInterface(IID_IContextMenu3, (void**)&contextMenu3)))
            {
                contextMenu3->HandleMenuMsg2(uMsg, wParam, lParam, plResult);
                contextMenu3->Release();
                return;
            }
        }
        // the menu is destroyed directly from the menu it was attached to
        ContextMenuNew->GetMenu2()->HandleMenuMsg(uMsg, wParam, lParam); // this call occasionally crashes
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 11))
    {
        MenuNewExceptionHasOccured++;
        if (ContextMenuNew != NULL)
            ContextMenuNew->Release(); // substitute for calling ReleaseMenuNew
                                       //    ReleaseMenuNew();
    }
}

void CMainWindow::PostChangeOnPathNotification(const char* path, BOOL includingSubdirs)
{
    CALL_STACK_MESSAGE3("CMainWindow::PostChangeOnPathNotification(%s, %d)", path, includingSubdirs);

    HANDLES(EnterCriticalSection(&DispachChangeNotifCS));

    // add this notification to the array (for later processing)
    CChangeNotifData data;
    data.Path = DupStr(path); // any length (feature 525); freed by WM_USER_DISPACHCHANGENOTIF
    data.IncludingSubdirs = includingSubdirs;
    if (data.Path != NULL) // ignore errors (at worst we won't refresh)
    {
        ChangeNotifArray.Add(data);
        if (!ChangeNotifArray.IsGood())
        {
            ChangeNotifArray.ResetState();
            free(data.Path);
        }
    }

    // post a request to distribute path change notifications
    HANDLES(EnterCriticalSection(&TimeCounterSection));
    int t1 = MyTimeCounter++;
    HANDLES(LeaveCriticalSection(&TimeCounterSection));
    PostMessage(HWindow, WM_USER_DISPACHCHANGENOTIF, 0, t1);

    HANDLES(LeaveCriticalSection(&DispachChangeNotifCS));
}

void CMainWindowWindowProcAux(IContextMenu* menu2, CMINVOKECOMMANDINFO& ici)
{
    CALL_STACK_MESSAGE_NONE

    // temporarily lower the thread priority so a misbehaving shell extension does not hog the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    __try
    {
        menu2->InvokeCommand(&ici);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 12))
    {
        ICExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);
}

void BroadcastConfigChanged()
{
    // Internal Viewer and Find: refresh all windows (for example after global font change)
    ViewerWindowQueue.BroadcastMessage(WM_USER_CFGCHANGED, 0, 0);
    FindDialogQueue.BroadcastMessage(WM_USER_CFGCHANGED, 0, 0);
}

void CMainWindow::FillViewModeMenu(CMenuPopup* popup, int firstIndex, int type)
{
    char buff[VIEW_NAME_MAX + 10];

    DWORD fistCMID;
    CFilesWindow* panel;

    switch (type)
    {
    case 0:
    {
        fistCMID = CM_ACTIVEMODE_1;
        panel = GetActivePanel();
        break;
    }

    case 1:
    {
        fistCMID = CM_LEFTMODE_1;
        panel = LeftPanel;
        break;
    }

    case 2:
    {
        fistCMID = CM_RIGHTMODE_1;
        panel = RightPanel;
        break;
    }

    default:
    {
        TRACE_E("Uknown type=" << type);
        return;
    }
    }

    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_STATE |
               MENU_MASK_ID /*| MENU_MASK_SKILLLEVEL*/;
    mii.Type = MENU_TYPE_STRING | MENU_TYPE_RADIOCHECK;
    mii.String = buff;
    int i;
    for (i = 0; i < VIEW_TEMPLATES_COUNT; i++)
    {
        CViewTemplate* tmpl = &ViewTemplates.Items[i]; // feature 454: 0 is the Tree view
        if (tmpl->Name[0] != 0)
        {
            sprintf(buff, "%s\tAlt+%d", tmpl->Name, i < VIEW_TEMPLATES_COUNT - 1 ? i + 1 : 0);

            mii.ID = fistCMID + i;

            //      mii.SkillLevel = MENU_LEVEL_INTERMEDIATE | MENU_LEVEL_ADVANCED;
            //      if (i > 2)
            //        mii.SkillLevel |= MENU_LEVEL_BEGINNER;

            mii.State = panel->GetViewTemplateIndex() == i ? MENU_STATE_CHECKED : 0; // feature 454: Tree stays checked in an archive (D2)

            popup->InsertItem(firstIndex, TRUE, &mii);
            firstIndex++;
        }
    }

    // feature 454 (FR-019): Set as Tree Root - enabled on a folder row of a tree
    {
        MENU_ITEM_INFO sep;
        sep.Mask = MENU_MASK_TYPE;
        sep.Type = MENU_TYPE_SEPARATOR;
        popup->InsertItem(firstIndex++, TRUE, &sep);
        mii.Type = MENU_TYPE_STRING;
        char setRoot[200];
        lstrcpyn(setRoot, LoadStrU8(IDS_TREE_SETROOT), _countof(setRoot)); // review 13: the menu draws UTF-8 (ro "ș")
        if (SalTabKeysBrowserLike(Configuration.PanelTabs, Configuration.PanelTabsBrowserKeys))
        {
            char* tab = strchr(setRoot, '\t'); // feature 312: Ctrl+PgDn is Next Tab then - no key shown
            if (tab != NULL)
                *tab = 0;
        }
        mii.String = setRoot;
        mii.ID = type == 1 ? CM_LEFT_TREESETROOT : type == 2 ? CM_RIGHT_TREESETROOT : CM_ACTIVE_TREESETROOT;
        int caret = panel->GetCaretIndex();
        BOOL folderRow = panel->IsTreeActive() && caret >= 0 && caret < panel->Dirs->Count &&
                         strcmp(panel->Dirs->At(caret).Name, "..") != 0;
        mii.State = folderRow ? 0 : MENU_STATE_GRAYED;
        popup->InsertItem(firstIndex++, TRUE, &mii);
    }

    // feature 454 (FR-040): the tree's Show Excluded Items, while exclusion masks are set
    if (Configuration.TreeExcludeMasks.GetMasksString()[0] != 0)
    {
        mii.Type = MENU_TYPE_STRING;
        mii.String = LoadStrU8(IDS_TREE_SHOWEXCLUDED); // review 13: UTF-8, as the view names (ro "ș")
        mii.ID = CM_TREE_SHOWEXCLUDED;
        mii.State = (Configuration.TreeShowExcluded ? MENU_STATE_CHECKED : 0) |
                    (panel->IsTreeActive() ? 0 : MENU_STATE_GRAYED);
        popup->InsertItem(firstIndex++, TRUE, &mii);
    }
}

void CMainWindow::SetDoNotLoadAnyPlugins(BOOL doNotLoad)
{
    if (doNotLoad)
    {
        DoNotLoadAnyPlugins = TRUE;
    }
    else
    {
        DoNotLoadAnyPlugins = FALSE;
        if (!CriticalShutdown)
        {
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t1 = MyTimeCounter++;
            int t2 = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));

            if (LeftPanel->GetViewMode() == vmThumbnails)
            {
                PostMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1); // ensure the icon cache is refilled (thumbnails can be shown again)
            }
            if (RightPanel->GetViewMode() == vmThumbnails)
            {
                PostMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2); // ensure the icon cache is refilled (thumbnails can be shown again)
            }
        }
    }
}

void CMainWindow::ShowHideTwoDriveBarsInternal(BOOL show)
{
    LockWindowUpdate(HWindow);

    if (show)
    {
        REBARBANDINFOW rbi;
        rbi.cbSize = sizeof(REBARBANDINFOW);

        int count = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0);
        // drive bar 1
        int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR, 0);
        SendMessage(HTopRebar, RB_MOVEBAND, (WPARAM)index, (LPARAM)count - 1);
        rbi.fMask = RBBIM_STYLE;
        rbi.fStyle = RBBS_NOGRIPPER | RBBS_BREAK;
        SendMessage(HTopRebar, RB_SETBANDINFOW, count - 1, (LPARAM)&rbi);

        // drive bar 2
        index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR2, 0);
        SendMessage(HTopRebar, RB_MOVEBAND, (WPARAM)index, (LPARAM)count - 1);
        rbi.fMask = RBBIM_STYLE;
        rbi.fStyle = RBBS_NOGRIPPER;
        SendMessage(HTopRebar, RB_SETBANDINFOW, count - 1, (LPARAM)&rbi);
    }
    else
    {
        int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR, 0);
        SendMessage(HTopRebar, RB_SHOWBAND, index, FALSE);

        index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR2, 0);
        SendMessage(HTopRebar, RB_SHOWBAND, index, FALSE);
    }

    LockWindowUpdate(NULL);
}

int CMainWindow::GetSplitBarWidth()
{
    if (MiddleToolBar != NULL && MiddleToolBar->HWindow != NULL)
        return 2 * SPLIT_LINE_WIDTH + MiddleToolBar->GetNeededWidth();
    else
        return SPLIT_LINE_WIDTH;
}

BOOL CMainWindow::IsPanelZoomed(BOOL leftPanel)
{
    if (leftPanel)
        return SplitPosition >= 0.99;
    else
        return SplitPosition <= 0.01;
}

void CMainWindow::ToggleSmartColumnMode(CFilesWindow* panel)
{
    if (panel->IsTreeActive()) // feature 454 (FR-010): a tree never narrows its Name column
        return;
    if (panel->GetViewMode() == vmDetailed) // the panel must be running in detailed mode
    {
        if (panel->Columns.Count < 1)
            return;
        CColumn* column = &panel->Columns[0];
        BOOL leftPanel = (panel == LeftPanel);
        BOOL smartMode = !(!column->FixedWidth &&
                           (leftPanel && panel->ViewTemplate->LeftSmartMode ||
                            !leftPanel && panel->ViewTemplate->RightSmartMode));
        if (smartMode && column->FixedWidth)
        { // smart mode works only for elastic columns (must be changed in the view template)
            if (leftPanel)
                panel->ViewTemplate->Columns[0].LeftFixedWidth = 0;
            else
                panel->ViewTemplate->Columns[0].RightFixedWidth = 0;
        }
        if (leftPanel)
        {
            panel->ViewTemplate->LeftSmartMode = smartMode;
            LeftPanel->SelectViewTemplate(LeftPanel->GetViewTemplateIndex(), TRUE, FALSE, VALID_DATA_ALL, TRUE);
        }
        else
        {
            panel->ViewTemplate->RightSmartMode = smartMode;
            RightPanel->SelectViewTemplate(RightPanel->GetViewTemplateIndex(), TRUE, FALSE, VALID_DATA_ALL, TRUE);
        }
    }
}

BOOL CMainWindow::GetSmartColumnMode(CFilesWindow* panel)
{
    if (panel->Columns.Count < 1 || panel->IsTreeActive()) // feature 454: no Smart Mode in a tree
        return FALSE;
    CColumn* column = &panel->Columns[0];
    BOOL smartMode = (!column->FixedWidth &&
                      (panel == LeftPanel && panel->ViewTemplate->LeftSmartMode ||
                       panel == RightPanel && panel->ViewTemplate->RightSmartMode));
    return smartMode;
}

void CMainWindow::SafeHandleMenuChngDrvMsg2(UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT* plResult)
{
    CALL_STACK_MESSAGE_NONE
    __try
    {
        IContextMenu3* contextMenu3 = NULL;
        *plResult = 0;
        if (uMsg == WM_MENUCHAR)
        {
            if (SUCCEEDED(ContextMenuChngDrv->QueryInterface(IID_IContextMenu3, (void**)&contextMenu3)))
            {
                contextMenu3->HandleMenuMsg2(uMsg, wParam, lParam, plResult);
                contextMenu3->Release();
                return;
            }
        }
        ContextMenuChngDrv->HandleMenuMsg(uMsg, wParam, lParam);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 3))
    {
    }
}

void CMainWindow::ApplyCommandLineParams(const CCommandLineParams* cmdLineParams, const CCommandLinePanelPaths* paths,
                                         BOOL setActivePanelAndPanelPaths)
{
    if (setActivePanelAndPanelPaths)
    {
        // first set the active panel
        if (cmdLineParams->ActivatePanel == 1 && GetActivePanel() == RightPanel ||
            cmdLineParams->ActivatePanel == 2 && GetActivePanel() == LeftPanel)
        {
            ChangePanel(FALSE);
        }
        // then we can set the path in the active panel
        // feature 524: the paths whole (the fixed fields hold only what fits 519 bytes)
        const char* leftPath = CmdLinePanelPath(cmdLineParams->LeftPath, paths != NULL ? paths->Left : NULL);
        const char* rightPath = CmdLinePanelPath(cmdLineParams->RightPath, paths != NULL ? paths->Right : NULL);
        const char* activePath = CmdLinePanelPath(cmdLineParams->ActivePath, paths != NULL ? paths->Active : NULL);
        if (leftPath[0] == 0 && rightPath[0] == 0 && activePath[0] != 0)
            GetActivePanel()->ChangeDir(activePath); // makes no sense to combine with setting the left/right panel
        else
        {
            if (leftPath[0] != 0)
                LeftPanel->ChangeDir(leftPath);
            if (rightPath[0] != 0)
                RightPanel->ChangeDir(rightPath);
        }
    }

    if (cmdLineParams->SetMainWindowIconIndex)
    {
        Configuration.MainWindowIconIndexForced = cmdLineParams->MainWindowIconIndex;
        SetWindowIcon();
    }
    if (cmdLineParams->SetTitlePrefix)
    {
        Configuration.UseTitleBarPrefixForced = TRUE;
        lstrcpyn(Configuration.TitleBarPrefixForced, cmdLineParams->TitlePrefix, TITLE_PREFIX_MAX);
        SetWindowTitle();
    }
    if (CanClose && (cmdLineParams->SetMainWindowIconIndex || cmdLineParams->SetTitlePrefix))
        RegisterRestartForUpdates(); // feature 080: the identity a restart after an update must keep has changed
}

BOOL CMainWindow::SHChangeNotifyInitialize()
{
    if (SHChangeNotifyRegisterID != 0)
    {
        TRACE_E("SHChangeNotifyRegisterID != 0");
        return FALSE;
    }

    LPITEMIDLIST pidl;
    if (!SUCCEEDED(SHGetSpecialFolderLocation(HWindow, CSIDL_DESKTOP, &pidl)))
    {
        TRACE_E("SHGetSpecialFolderLocation failed on CSIDL_DESKTOP");
        return FALSE;
    }

    SHChangeNotifyEntry entry;
    entry.pidl = pidl;
    entry.fRecursive = TRUE;

    // message WM_USER_SHCHANGENOTIFY, which will be delivered to us on notifications, crosses process boundaries
    // by using the constant SHCNRF_NewDelivery (also known as SHCNF_NO_PROXY) we assume responsibility
    // for accessing the memory passed with the message (via SHChangeNotification_Lock) and tell the OS not to
    // create proxy windows (note: a bug has been reported on XP where the proxy window is created but not destroyed):
    // http://groups.google.com/groups?selm=3CDFD449.6BA0CDB4%40ic.ac.uk&output=gplain
    //
    // through SHCNE_ASSOCCHANGED we receive notifications about association changes
    SHChangeNotifyRegisterID = SHChangeNotifyRegister(HWindow, SHCNRF_ShellLevel | SHCNRF_NewDelivery,
                                                      SHCNE_MEDIAINSERTED | SHCNE_MEDIAREMOVED | SHCNE_DRIVEREMOVED |
                                                          SHCNE_DRIVEADD | SHCNE_NETSHARE | SHCNE_NETUNSHARE |
                                                          SHCNE_DRIVEADDGUI | SHCNE_ASSOCCHANGED | SHCNE_UPDATEITEM,
                                                      WM_USER_SHCHANGENOTIFY,
                                                      1, &entry);

    // dealokace pidl
    IMalloc* alloc;
    if (SUCCEEDED(CoGetMalloc(1, &alloc)))
    {
        alloc->Free(pidl);
        alloc->Release();
    }

    return TRUE;
}

BOOL CMainWindow::SHChangeNotifyRelease()
{
    if (SHChangeNotifyRegisterID != 0)
    {
        SHChangeNotifyDeregister(SHChangeNotifyRegisterID);
        SHChangeNotifyRegisterID = 0;
    }
    return TRUE;
}

typedef WINSHELLAPI BOOL(WINAPI* FT_FileIconInit)(
    BOOL bFullInit);

void CMainWindow::RebuildForDpi(int dpi)
{
    CALL_STACK_MESSAGE2("CMainWindow::RebuildForDpi(%d)", dpi);

    BOOL canDraw[2] = {FALSE, FALSE};
    CFilesWindow* panels[2] = {LeftPanel, RightPanel};
    for (int i = 0; i < 2; i++)
    {
        if (panels[i] != NULL)
        {
            // the icon reader works with IconSizes and the lists replaced here
            panels[i]->SleepIconCacheThread();
            canDraw[i] = panels[i]->CanDrawItems;
            panels[i]->CanDrawItems = FALSE;
            panels[i]->IconCache->Destroy();
        }
    }

    SystemDPI = dpi;
    CreatePanelFont();
    ColorsChanged(TRUE, FALSE, LeftPanel != NULL && RightPanel != NULL, TRUE); // sets IconSizes

    for (int i = 0; i < 2; i++)
    {
        if (panels[i] != NULL)
            panels[i]->SleepIconCacheThread(); // ColorsChanged woke it; what it uses is replaced below
    }

    Associations.Destroy(); // also its image lists: they are made for one icon size
    Associations.ReadAssociations(FALSE);

    for (int i = 0; i < 2; i++)
    {
        if (panels[i] != NULL)
        {
            panels[i]->RefreshSimplePluginIcons();
            panels[i]->CanDrawItems = canDraw[i];

            // The cache is empty: the refresh posted by OnDpiChanged must start the reader, which it does only
            // for a cache not valid. The reader sleeps till then; a 'reading finished' it posted for the
            // emptied cache would make it valid again.
            panels[i]->IconCacheValid = FALSE;
            MSG msg;
            while (PeekMessage(&msg, panels[i]->HWindow, WM_USER_ICONREADING_END, WM_USER_ICONREADING_END, PM_REMOVE))
                ;
        }
    }
}

void CMainWindow::OnDpiChanged(int dpi, const RECT* place)
{
    CALL_STACK_MESSAGE2("CMainWindow::OnDpiChanged(%d, )", dpi);

    int from = SystemDPI;
    BOOL rebuilt = FALSE;
    if (dpi != from)
    {
        // the scaling the widths below are for: not 'from' when this call came inside another one's RebuildForDpi
        static int widthsDpi = 0; // 0 = SystemDPI
        if (widthsDpi == 0)
            widthsDpi = from;
        RebuildForDpi(dpi);
        if (dpi != SystemDPI)
            return; // a nested call did the work, for its own scaling
        from = widthsDpi;
        widthsDpi = 0;
        rebuilt = TRUE;

        // widths the user chose; before the window is moved, which may bring another DPI and this call again
        ViewTemplates.ScaleColumns(from, dpi);
        LeftPanel->ReloadColumnWidths();
        RightPanel->ReloadColumnWidths();
        ScaleBandWidths(from, dpi);
        REBARBANDINFOW rbbi;
        rbbi.cbSize = sizeof(REBARBANDINFOW);
        rbbi.fMask = RBBIM_SIZE;
        for (int i = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0) - 1; i >= 0; i--)
        {
            if (SendMessage(HTopRebar, RB_GETBANDINFOW, i, (LPARAM)&rbbi))
            {
                rbbi.cx = SalDpiScaleLength(rbbi.cx, from, dpi);
                SendMessage(HTopRebar, RB_SETBANDINFOW, i, (LPARAM)&rbbi);
            }
        }
    }

    if (place != NULL)
    {
        SetWindowPos(HWindow, NULL, place->left, place->top, place->right - place->left,
                     place->bottom - place->top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (dpi != SystemDPI || !rebuilt) // the new place brought another DPI (its own message did the work), or nothing changed
        return;

    SetFont(); // refreshes the panels of a visible window, and with them the icons (RebuildForDpi)
    if (!IsWindowVisible(HWindow))
    {
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        int t2 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        PostMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
        PostMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);
    }
    LeftPanel->OnPanelFontReplaced();
    RightPanel->OnPanelFontReplaced();
    SetEnvFont(TRUE);

    // the heights the bars need now
    int count = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0);
    for (int i = 0; i < count; i++)
    {
        REBARBANDINFOW rbbi;
        rbbi.cbSize = sizeof(REBARBANDINFOW);
        rbbi.fMask = RBBIM_ID | RBBIM_CHILDSIZE;
        if (!SendMessage(HTopRebar, RB_GETBANDINFOW, i, (LPARAM)&rbbi))
            continue;
        switch (rbbi.wID)
        {
        case BANDID_MENU:
            rbbi.cyMinChild = MenuBar->GetNeededHeight();
            break;
        case BANDID_TOPTOOLBAR:
            rbbi.cyMinChild = TopToolBar->GetNeededHeight();
            break;
        case BANDID_PLUGINSBAR:
            rbbi.cyMinChild = PluginsBar->GetNeededHeight();
            break;
        case BANDID_UMTOOLBAR:
            rbbi.cyMinChild = UMToolBar->GetNeededHeight();
            break;
        case BANDID_HPTOOLBAR:
            rbbi.cyMinChild = HPToolBar->GetNeededHeight();
            break;
        case BANDID_DRIVEBAR:
        case BANDID_DRIVEBAR2:
            rbbi.cyMinChild = DriveBar->GetNeededHeight();
            break;
        }
        rbbi.fMask = RBBIM_CHILDSIZE;
        SendMessage(HTopRebar, RB_SETBANDINFOW, i, (LPARAM)&rbbi);
    }

    if (!IsIconic(HWindow))
    {
        // the children lay themselves out only when their size changes; the size of the window itself is
        // left alone - it could carry the window over to the other monitor again
        RECT r;
        GetClientRect(HWindow, &r);
        SendMessage(HWindow, WM_SIZE, IsZoomed(HWindow) ? SIZE_MAXIMIZED : SIZE_RESTORED, MAKELPARAM(r.right + 1, r.bottom + 1));
        SendMessage(HWindow, WM_SIZE, IsZoomed(HWindow) ? SIZE_MAXIMIZED : SIZE_RESTORED, MAKELPARAM(r.right, r.bottom));
    }
    LeftPanel->RefreshListBox(-1, -1, LeftPanel->FocusedIndex, FALSE, FALSE);
    RightPanel->RefreshListBox(-1, -1, RightPanel->FocusedIndex, FALSE, FALSE);

    Plugins.Event(PLUGINEVENT_SETTINGCHANGE, 0); // the fonts changed
}

BOOL CMainWindow::OnAssociationsChangedNotification(BOOL showWaitWnd)
{
    // tweak the icon size

    LoadSaveToRegistryMutex.Enter(); // users reported shrunken icons, see https://forum.altap.cz/viewtopic.php?t=638
    // this synchronization ensures that two Salamanders do not interfere with each other
    // unfortunately the trick with changing "Shell Icon Size" to rebuild the cache is used by many tools (including Tweak UI),
    // so if they refresh at the same time as Salamander, conflicts occur
    // we try to avoid this by postponing the following mess using IDT_ASSOCIATIONSCHNG

    HKEY hKey;
#ifdef TC_PORTABLE
    // feature 428: the portable edition never writes Windows' settings - not even this temporary
    // "Shell Icon Size" change (the shell's icon cache is refreshed without it)
    hKey = NULL;
    if (FALSE)
#else
    if (HANDLES(RegOpenKeyEx(HKEY_CURRENT_USER, "Control Panel\\Desktop\\WindowMetrics", 0, KEY_READ | KEY_WRITE, &hKey)) == ERROR_SUCCESS) // portable: not reached (TC_PORTABLE)
#endif
    {
        // older SHELL32.DLL versions may not export this, fileIconInit will be NULL
        FT_FileIconInit fileIconInit = NULL;
        fileIconInit = (FT_FileIconInit)GetProcAddress(Shell32DLL, MAKEINTRESOURCE(660)); // no header available

        char size[50];
        BOOL deleteVal = FALSE;
        if (!GetValueAux(NULL, hKey, "Shell Icon Size", REG_SZ, size, 50))
        {
            // The values for the icon size are Shell Icon Size and
            // Shell Small Icon Size (both are stored as strings - not
            // DWORDs). You only need to change one of them to cause
            // the refresh to happen (typically the large icon size). If those
            // values don't exist, the shell uses the SM_CXICON metric
            // (GetSystemMetrics) as the default size for large icons, and
            // half of that for the small icon size. If you're trying to cause
            // a refresh and the registry entry doesn't exist, you can just
            // assume that the size is set to SM_CXICON.
            sprintf(size, "%d", GetSystemMetrics(SM_CXICON));
            deleteVal = TRUE;
        }
        int val = atoi(size);
        if (val > 0) // unfortunately (according to net) users set icon sizes randomly (72, 96, 128, etc.) so we cannot filter out "strange" sizes
        {
            IgnoreWM_SETTINGCHANGE = TRUE;

            sprintf(size, "%d", val - 1);
            SetValueAux(NULL, hKey, "Shell Icon Size", REG_SZ, size, -1);
            SendMessage(MainWindow->HWindow, WM_SETTINGCHANGE, SPI_SETICONMETRICS, (LPARAM) "WindowMetrics");
            if (fileIconInit != NULL)
                fileIconInit(FALSE);
            sprintf(size, "%d", val);
            SetValueAux(NULL, hKey, "Shell Icon Size", REG_SZ, size, -1);
            SendMessage(MainWindow->HWindow, WM_SETTINGCHANGE, SPI_SETICONMETRICS, (LPARAM) "WindowMetrics");
            if (fileIconInit != NULL)
                fileIconInit(TRUE);
            if (deleteVal)
                RegDeleteValue(hKey, "Shell Icon Size"); // clean up after ourselves
            HANDLES(RegCloseKey(hKey));

            IgnoreWM_SETTINGCHANGE = FALSE;
        }
    }

    LoadSaveToRegistryMutex.Leave();

    /*
  if (fileIconInit != NULL)
    fileIconInit(TRUE);

  // debug icon display
  SHFILEINFO shi;
  HIMAGELIST systemIL = (HIMAGELIST)SHGetFileInfo("C:\\TEST.QWE", 0, &shi, sizeof(shi),
                                       SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_SHELLICONSIZE);
  TRACE_I("systemIL="<<hex<<systemIL <<" index="<<dec<<shi.iIcon);
  if (systemIL != NULL)
  {
    HDC hDC = GetWindowDC(MainWindow->HWindow);
    ImageList_Draw(systemIL, shi.iIcon, hDC, 0, 0, ILD_NORMAL);
    ImageList_Draw(systemIL, shi.iIcon, hDC, 0, 25, ILD_NORMAL);
    ReleaseDC(MainWindow->HWindow, hDC);
  }
  */

    // our own associations refresh
    BOOL lCanDrawItems = LeftPanel->CanDrawItems;
    LeftPanel->CanDrawItems = FALSE;
    BOOL rCanDrawItems = RightPanel->CanDrawItems;
    RightPanel->CanDrawItems = FALSE;
    Associations.Release();
    Associations.ReadAssociations(showWaitWnd);
    LeftPanel->CanDrawItems = lCanDrawItems;
    RightPanel->CanDrawItems = rCanDrawItems;
    HANDLES(EnterCriticalSection(&TimeCounterSection));
    int t1 = MyTimeCounter++;
    int t2 = MyTimeCounter++;
    HANDLES(LeaveCriticalSection(&TimeCounterSection));
    SendMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
    SendMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);

    return TRUE;
}

void CMainWindow::RebuildDriveBarsIfNeeded(BOOL useDrivesMask, DWORD drivesMask, DWORD netDisconnectedMask,
                                           BOOL checkCloudStorages, DWORD cloudStoragesMask, BOOL quiet)
{
    if ((DriveBar != NULL && DriveBar->HWindow != NULL) || (DriveBar2 != NULL && DriveBar2->HWindow != NULL))
    {
        if (!useDrivesMask)
        {
            DWORD netDrives; // bit array of network drives
            GetNetworkDrives(netDrives, NULL, !quiet);
            DWORD logicalDrives = GetLogicalDrives();
            drivesMask = logicalDrives | netDrives;
            netDisconnectedMask = GetNetDisconnectedMask(logicalDrives, netDrives); // feature 246
        }
#ifdef _DEBUG
        // probe seam (feature 246)
        ProbeDrivesDump("CHECK quiet=%d drives=%08X netdisc=%08X", quiet ? 1 : 0, drivesMask, netDisconnectedMask);
        // the tooltips of the bar as it is (before any rebuild)
        if (DriveBar != NULL && DriveBar->HWindow != NULL)
            DriveBar->ProbeDumpToolTips();
#endif // _DEBUG

        CDriveBar* copyDrivesListFrom = NULL;
        if (DriveBar != NULL && DriveBar->HWindow != NULL)
        {
            if (DriveBar->GetCachedDrivesMask() != drivesMask ||
                DriveBar->GetCachedNetDisconnectedMask() != netDisconnectedMask ||
                checkCloudStorages && DriveBar->GetCachedCloudStoragesMask() != cloudStoragesMask)
            {
                // notifications about drive changes or cloud storage availability do not work; rebuild the drive bar manually
                TRACE_I("Forced drives rebuild for DriveBar!");
#ifdef _DEBUG
                // probe seam (feature 246)
                ProbeDrivesDump("REBUILD bar1");
#endif // _DEBUG
                DriveBar->RebuildDrives(NULL, quiet);
                copyDrivesListFrom = DriveBar;
            }
        }
        if (DriveBar2 != NULL && DriveBar2->HWindow != NULL)
        {
            if (DriveBar2->GetCachedDrivesMask() != drivesMask ||
                DriveBar2->GetCachedNetDisconnectedMask() != netDisconnectedMask ||
                checkCloudStorages && DriveBar2->GetCachedCloudStoragesMask() != cloudStoragesMask)
            {
                // notifications about drive changes or cloud storage availability do not work; rebuild the drive bar manually
                TRACE_I("Forced drives rebuild for DriveBar2!");
#ifdef _DEBUG
                // probe seam (feature 246)
                ProbeDrivesDump("REBUILD bar2");
#endif // _DEBUG
                DriveBar2->RebuildDrives(copyDrivesListFrom, quiet);
            }
        }
    }
}

LRESULT
CMainWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CMainWindow::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_CREATE:
    {
        // feature 536: the graphics were made for the primary monitor; the window may open on another one
        if (SalDpiOfWindow(HWindow) != SystemDPI)
            RebuildForDpi(SalDpiOfWindow(HWindow));

        SHChangeNotifyInitialize(); // request receiving Shell Notifications

        SetTimer(HWindow, IDT_ADDNEWMODULES, 15000, NULL); // timer after 15 seconds for AddNewlyLoadedModulesToGlobalModulesStore()

        CMWDropTarget* dropTarget = new CMWDropTarget();
        if (dropTarget != NULL)
        {
            HANDLES(RegisterDragDrop(HWindow, dropTarget));
            dropTarget->Release(); // RegisterDragDrop called AddRef()
        }

        HMENU h = GetSystemMenu(HWindow, FALSE);
        if (h != NULL)
        {
            int items = GetMenuItemCount(h);
            int pos = items; // append new items at the end of the menu

            // if the last two menu items are a separator and Close, insert above them
            // (users have long complained they accidentally click our AOT instead of the intended Close)
            if (items > 2)
            {
                UINT predLastCmd = GetMenuItemID(h, items - 2);
                UINT lastCmd = GetMenuItemID(h, items - 1);
                if (predLastCmd == 0 && lastCmd == SC_CLOSE)
                    pos = items - 2;
            }

            /* used by the export_mnu.py script which generates salmenu.mnu for Translator.
   Keep this synchronized with the InsertMenu() call below...
MENU_TEMPLATE_ITEM AddToSystemMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_ALWAYSONTOP
  {MNTT_PE, 0
};
*/
            SalInsertMenuU8(h, pos, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
            SalInsertMenuU8(h, pos + 1, MF_BYPOSITION | MF_STRING | MF_ENABLED | (Configuration.AlwaysOnTop ? MF_CHECKED : MF_UNCHECKED),
                       CM_ALWAYSONTOP, LoadStrU8(IDS_ALWAYSONTOP));
        }
        SetWindowPos(HWindow,
                     Configuration.AlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                     0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

        HTopRebar = SalCreateWindowExU8(WS_EX_TOOLWINDOW, REBARCLASSNAME, "",
                                   WS_VISIBLE | WS_BORDER | WS_CHILD |
                                       WS_CLIPCHILDREN | WS_CLIPSIBLINGS |
                                       RBS_VARHEIGHT | CCS_NODIVIDER |
                                       RBS_BANDBORDERS | CCS_NOPARENTALIGN |
                                       RBS_AUTOSIZE,
                                   0, 0, 0, 0, // dummy
                                   HWindow, (HMENU)0, HInstance, NULL);
        if (HTopRebar == NULL)
        {
            TRACE_E("CreateWindowEx on " << REBARCLASSNAME);
            return -1;
        }

        // we do not want visual styles for the rebar
        // disable them
        SetWindowTheme(HTopRebar, (L" "), (L" "));

        // enforce WS_BORDER which somehow "disappeared"
        DWORD style = (DWORD)GetWindowLongPtr(HTopRebar, GWL_STYLE);
        style |= WS_BORDER;
        SetWindowLongPtr(HTopRebar, GWL_STYLE, style);

        // feature 028 / 418: the classic rebar border / band separators in the theme's colours
        ThemeUpdateRebarStyle(HTopRebar);

        MenuBar = new CMenuBar(&MainMenu, HWindow);
        if (MenuBar == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        if (!MenuBar->CreateWnd(HTopRebar))
            return -1;

        LeftPanel = new CFilesWindow(this);
        if (LeftPanel == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        if (!LeftPanel->Create(CWINDOW_CLASSNAME2, "",
                               WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                               0, 0, 0, 0,
                               HWindow,
                               NULL,
                               HInstance,
                               LeftPanel))
        {
            TRACE_E("LeftPanel->Create failed");
            return -1;
        }
        SetActivePanel(LeftPanel);
        //      ReleaseMenuNew();
        RightPanel = new CFilesWindow(this);
        if (RightPanel == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        if (!RightPanel->Create(CWINDOW_CLASSNAME2, "",
                                WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                                0, 0, 0, 0,
                                HWindow,
                                NULL,
                                HInstance,
                                RightPanel))
        {
            TRACE_E("RightPanel->Create failed");
            return -1;
        }

        EditWindow = new CEditWindow;
        if (EditWindow == NULL || !EditWindow->IsGood())
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }

        TopToolBar = new CMainToolBar(HWindow, mtbtTop);
        if (TopToolBar == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        TopToolBar->SetImageList(HGrayToolBarImageList);
        TopToolBar->SetHotImageList(HHotToolBarImageList);
        TopToolBar->SetStyle(TLB_STYLE_IMAGE | TLB_STYLE_ADJUSTABLE);
        TOOLBAR_PADDING padding;
        TopToolBar->GetPadding(&padding);
        padding.ToolBarVertical = 1;
        padding.IconLeft = 2;
        padding.IconRight = 3;
        TopToolBar->SetPadding(&padding);

        MiddleToolBar = new CMainToolBar(HWindow, mtbtMiddle);
        if (MiddleToolBar == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        MiddleToolBar->SetImageList(HGrayToolBarImageList);
        MiddleToolBar->SetHotImageList(HHotToolBarImageList);
        MiddleToolBar->SetStyle(TLB_STYLE_IMAGE | TLB_STYLE_ADJUSTABLE | TLB_STYLE_VERTICAL);
        MiddleToolBar->GetPadding(&padding);
        padding.ToolBarVertical = 1;
        padding.IconLeft = 2;
        padding.IconRight = 3;
        MiddleToolBar->SetPadding(&padding);

        PluginsBar = new CPluginsBar(HWindow);
        if (PluginsBar == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }

        //      AnimateBar = new CAnimate(HWorkerBitmap, 50, 0, RGB(255, 255, 255)); // 50 frames total, loop from 0, white background
        //      AnimateBar = new CAnimate(HWorkerBitmap, 43, 3, RGB(0, 0, 0)); // 43 frames total, loop from 3, black background
        //      if (AnimateBar == NULL)
        //      {
        //        TRACE_E(LOW_MEMORY);
        //        return -1;
        //      }
        //      if (!AnimateBar->IsGood())
        //        return -1;

        // User Menu Bar
        UMToolBar = new CUserMenuBar(HWindow);
        if (UMToolBar == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        UMToolBar->GetPadding(&padding);
        padding.IconLeft = 2;
        padding.IconRight = 3;
        padding.ButtonIconText = 2;
        padding.TextRight = 4;
        UMToolBar->SetPadding(&padding);

        // Hot Path Bar
        HPToolBar = new CHotPathsBar(HWindow);
        if (HPToolBar == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        HPToolBar->GetPadding(&padding);
        padding.IconLeft = 2;
        padding.IconRight = 3;
        padding.ButtonIconText = 2;
        padding.TextRight = 4;
        HPToolBar->SetPadding(&padding);

        // Drive Bar
        DriveBar = new CDriveBar(HWindow);
        if (DriveBar == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        DriveBar2 = new CDriveBar(HWindow);
        if (DriveBar2 == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }

        BottomToolBar = new CBottomToolBar(HWindow);
        if (BottomToolBar == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        BottomToolBar->SetImageList(HBottomTBImageList);
        BottomToolBar->SetHotImageList(HHotBottomTBImageList);

        TaskbarRestartMsg = RegisterWindowMessage(TEXT("TaskbarCreated"));

        Created = TRUE;
        return 0;
    }

    // case WM_CHANGEUISTATE: // it seems both messages always arrive
    case WM_UPDATEUISTATE:
    {
        if (MenuBar != NULL && MenuBar->HWindow != NULL)
            SendMessage(MenuBar->HWindow, WM_UPDATEUISTATE, wParam, lParam);
        // TRACE_I("KeyboardCuesAlwaysVisible="<<std::hex<<KeyboardCuesAlwaysVisible );
        break;
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORLISTBOX:
    {
        // feature 028: dark colors for the command line edit/combo controls
        INT_PTR themeResult;
        if (ThemeHandleCtlColor(uMsg, wParam, lParam, &themeResult))
            return themeResult;
        break;
    }

    case WM_SYSCOLORCHANGE:
    {
        UserMenuIconBkgndReader.SetSysColorsChanged();

        // feature 028: High Contrast may have toggled - it overrides the Dark
        // theme, so re-resolve the effective palette before rebuilding
        RefreshThemeHighContrastState();
        UpdateCurrentColorsForTheme();
        ThemeUpdateWindowClassBackground(HWindow, COLOR_WINDOW);
        ThemeApplyToTopLevel(HWindow);

        // propagate the color change to the rebar
        if (HTopRebar != NULL)
            SendMessage(HTopRebar, uMsg, wParam, lParam);

        // the color depth may have changed - rebuild image lists to obtain new icons
        ColorsChanged(TRUE, FALSE, TRUE); // rebuild everything; we have enough time
        return 0;
    }

    case WM_DPICHANGED: // feature 536
    {
        if (Created && LeftPanel != NULL && RightPanel != NULL)
            OnDpiChanged(HIWORD(wParam), (const RECT*)lParam);
        return 0;
    }

    case WM_THEMECHANGED:
    {
        // a visual-style refresh silently resets every SetWindowTheme
        // assignment comctl32 tracks; re-apply the per-child dark theming
        // (feature 049, defect G2; idempotent, no-op in the Default theme)
        ThemeApplyToDialog(HWindow);
        break; // DefWindowProc must still see WM_THEMECHANGED
    }

    case WM_SETTINGCHANGE:
    {
        if (IgnoreWM_SETTINGCHANGE || LeftPanel == NULL || RightPanel == NULL) // a bug report showed that WM_SETTINGCHANGE was delivered immediately from WM_CREATE of the main window (panels didn't exist yet, causing a NULL access)
            return 0;

        // feature 049 (defect G1): SPI_SETHIGHCONTRAST arrives as
        // WM_SETTINGCHANGE; if this Windows build does not also send
        // WM_SYSCOLORCHANGE, the cached High Contrast state would go stale
        // and the High-Contrast-wins invariant would silently break -
        // run the same sequence as WM_SYSCOLORCHANGE (idempotent if both
        // notifications arrive)
        if (wParam == SPI_SETHIGHCONTRAST)
        {
            UserMenuIconBkgndReader.SetSysColorsChanged();
            RefreshThemeHighContrastState();
            UpdateCurrentColorsForTheme();
            ThemeUpdateWindowClassBackground(HWindow, COLOR_WINDOW);
            ThemeApplyToTopLevel(HWindow);
            if (HTopRebar != NULL)
                SendMessage(HTopRebar, WM_SYSCOLORCHANGE, 0, 0);
            ColorsChanged(TRUE, FALSE, TRUE);
            return 0;
        }

        // detection based on EXPLORER.EXE on NT4
        if (lParam != 0 && stricmp((LPCTSTR)lParam, "Environment") == 0)
        {
            // environment variables changed, refresh them
            if (Configuration.ReloadEnvVariables)
                RegenEnvironmentVariables();
            return 0;
        }
        if (lParam != 0 && stricmp((LPCTSTR)lParam, "Extensions") == 0)
        {
            // file associations changed, refresh them
            // this path is probably no longer used, it's some old branch,
            // nowadays SHCNE_ASSOCCHANGED broadcasts the change, but NT4 Explorer
            // still handles this branch

            // delay one second so we don't collide with other software using the icon size change trick to reset the icon cache
            if (!SetTimer(HWindow, IDT_ASSOCIATIONSCHNG, 1000, NULL))
                OnAssociationsChangedNotification(FALSE);
            return 0;
        }

        // unknown change, rebuild everything

        GotMouseWheelScrollLines = FALSE; // reload number of lines for wheel scrolling
        InitLocales();
        SetFont(); // panel font follows the system font by default
        SetEnvFont();

        GetShortcutOverlay();
        // Internal Viewer and Find: refresh all windows (font already changed)
        BroadcastConfigChanged();
        if (!IsIconic(HWindow))
        {
            // ensure child windows are laid out again - toolbar sizes may have changed
            RECT wr;
            GetWindowRect(HWindow, &wr);
            int width = wr.right - wr.left;
            int height = wr.bottom - wr.top;
            SetWindowPos(HWindow, NULL, 0, 0, width + 1, height + 1,
                         SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER);
            SetWindowPos(HWindow, NULL, 0, 0, width, height,
                         SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER);
        }
        LeftPanel->RefreshListBox(-1, -1, LeftPanel->FocusedIndex, FALSE, FALSE);
        RightPanel->RefreshListBox(-1, -1, RightPanel->FocusedIndex, FALSE, FALSE);
        RefreshDiskFreeSpace();

        // the font changed; notify plugins so their toolbars and menu bars call SetFont()
        Plugins.Event(PLUGINEVENT_SETTINGCHANGE, 0);

        return 0;
    }

    case WM_USER_SHCHANGENOTIFY: // received thanks to SHChangeNotifyRegister
    {
        LONG wEventId;
        HANDLE hLock = NULL;

        //      TRACE_E("WM_USER_SHCHANGENOTIFY lParam="<<hex<<lParam<<" wParam="<<hex<<wParam);

        // with newer shell32.dll we must request access to mapped memory containing the parameters
        // (memory cannot be passed between processes and this message came from Explorer)
        // see doc\interesting.zip\Shell Notifications.mht (http://www.geocities.com/SiliconValley/4942/notify.html)

        LPITEMIDLIST* ppidl;
        hLock = SHChangeNotification_Lock((HANDLE)wParam, (DWORD)lParam, &ppidl, &wEventId); // FIXME_X64 - verify casting to (DWORD)
        if (hLock == NULL)
        {
            TRACE_E("SHChangeNotification_Lock failed");
            break;
        }

        // convert PIDL to a path
        CSalMaxPathBuffer szPathBuf;
        if (szPathBuf == NULL)
        {
            TRACE_E(LOW_MEMORY);
            SHChangeNotification_Unlock(hLock);
            return 0;
        }
        char* szPath = szPathBuf.Get();
        szPath[0] = 0; // an empty path means everything changed
        if (ppidl != NULL)
        {
            switch (wEventId)
            {
            case SHCNE_CREATE:
            case SHCNE_DELETE:
            case SHCNE_MKDIR:
            case SHCNE_RMDIR:
            case SHCNE_MEDIAINSERTED:
            case SHCNE_MEDIAREMOVED:
            case SHCNE_DRIVEREMOVED:
            case SHCNE_DRIVEADD:
            case SHCNE_NETSHARE:
            case SHCNE_NETUNSHARE:
            case SHCNE_ATTRIBUTES:
            case SHCNE_UPDATEDIR:
            case SHCNE_UPDATEITEM:
            case SHCNE_SERVERDISCONNECT:
            case SHCNE_DRIVEADDGUI:
            case SHCNE_EXTENDED_EVENT:
            {
                // feature 061 (contract C3): panel paths are UTF-8 since feature 004,
                // so the notified path must be UTF-8 too — the ANSI variant never
                // matched the IsTheSamePath() gate in IconOverlaysChangedOnPath() on
                // non-ASCII paths, so asynchronous overlay providers (Tortoise) were
                // never re-asked there; feature 525: a path of any length ("" when there is none)
                SalGetPathFromIDListU8(ppidl[0], szPath, szPathBuf.Size());
                break;
            }
            }
        }
        SHChangeNotification_Unlock(hLock); // ppidl is translated, we can free the memory
        ppidl = NULL;

        if (wEventId == SHCNE_UPDATEITEM)
        {
            //        TRACE_I("SHCNE_UPDATEITEM: " << szPath);
            if (LeftPanel != NULL && RightPanel != NULL)
            {
                LeftPanel->IconOverlaysChangedOnPath(szPath);
                RightPanel->IconOverlaysChangedOnPath(szPath);
                if (CutDirectory(szPath))
                {
                    LeftPanel->IconOverlaysChangedOnPath(szPath);
                    RightPanel->IconOverlaysChangedOnPath(szPath);
                }
            }
        }
        else
        {
            if (wEventId == SHCNE_ASSOCCHANGED)
            {
                // change in associations
                // delay one second so we don't collide with other software using the icon size change trick to reset the icon cache
                if (!SetTimer(HWindow, IDT_ASSOCIATIONSCHNG, 1000, NULL))
                    OnAssociationsChangedNotification(FALSE);
            }
            else
            {
                // change in media or drives

                // after media insertion, automatically perform Retry in the "drive not ready" message box
                // (if it is displayed for the drive with inserted media)
                if (wEventId == SHCNE_MEDIAINSERTED)
                {
                    if (CheckPathRootWithRetryMsgBox[0] != 0 &&
                        HasTheSameRootPath(CheckPathRootWithRetryMsgBox, szPath))
                    {
                        if (LastDriveSelectErrDlgHWnd != NULL)
                            PostMessage(LastDriveSelectErrDlgHWnd, WM_COMMAND, IDRETRY, 0);
                    }
                }

                // if the Alt+F1/F2 menu is open, refresh (read the volume name)
                CFilesWindow* panel = GetActivePanel();
                if (panel != NULL)
                    PostMessage(MainWindow->HWindow, WM_USER_DRIVES_CHANGE, 0, 0);

                // if the panels show CD-ROM or removable media, refresh them
                while (1)
                {
                    if ((panel->Is(ptDisk) || panel->Is(ptZIPArchive)) && !IsUNCPath(panel->GetPath()))
                    {
                        UINT type = MyGetDriveType(panel->GetPath());
                        if (type == DRIVE_CDROM || type == DRIVE_REMOVABLE)
                        {
                            HANDLES(EnterCriticalSection(&TimeCounterSection)); // capture the time when a refresh is needed
                            int t1 = MyTimeCounter++;
                            HANDLES(LeaveCriticalSection(&TimeCounterSection));
                            PostMessage(panel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
                        }
                        if (type == DRIVE_NO_ROOT_DIR) // device disappeared (the drive is invalid)
                        {
                            if (LeftPanel == panel)
                            {
                                if (!ChangeLeftPanelToFixedWhenIdleInProgress)
                                    ChangeLeftPanelToFixedWhenIdle = TRUE;
                            }
                            else
                            {
                                if (!ChangeRightPanelToFixedWhenIdleInProgress)
                                    ChangeRightPanelToFixedWhenIdle = TRUE;
                            }
                        }
                    }
                    if (panel != GetNonActivePanel())
                        panel = GetNonActivePanel();
                    else
                        break;
                }
            }
        }
        break;
    }

        /*
    // WM_DEVICECHANGE didn't work well, for example under Win XP when connecting the DSC F707 camera.
    // A notification about device connection arrived, but the subsequent device name detection
    // (if the Alt+F1/2 menu was displayed) via SHGetFileInfo returned an empty string.
    // I found a thread on Google where someone complains about the same problem
    //
    // http://groups.google.com/groups?hl=en&lr=&ie=UTF-8&oe=UTF-8&threadm=99a435fa.0203280715.69a286a8%40posting.
    // google.com&rnum=1&prev=/groups%3Fhl%3Den%26lr%3D%26ie%3DUTF-8%26oe%3DUTF-8%26q%3Ddevice%2Bname%2Bshgetfileinfo
    //
    // and he solved it with a wait. People recommended abandoning WM_DEVICECHANGE and switching to
    // the undocumented function SHChangeNotifyRegister...
    // (http://www.geocities.com/SiliconValley/4942/notify.html)
    case WM_DEVICECHANGE:
    {
      if (wParam == DBT_DEVICEARRIVAL || wParam == DBT_DEVICEREMOVECOMPLETE ||
          wParam == DBT_CONFIGCHANGED)  // CD-ROM media change
      {
        // if the Alt+F1/F2 menu is open, refresh (read volume name)
        CFilesWindow *panel = GetActivePanel();
        if (panel != NULL)
          PostMessage(MainWindow->HWindow, WM_USER_DRIVES_CHANGE, 0, 0);

        // if the panels show CD-ROM or removable media, refresh them
        while (1)
        {
          if (panel->Is(ptDisk) || panel->Is(ptZIPArchive))
          {
            UINT type = MyGetDriveType(panel->GetPath());
            if (type == DRIVE_CDROM || type == DRIVE_REMOVABLE)
            {
              HANDLES(EnterCriticalSection(&TimeCounterSection));  // capture the time when a refresh is needed
              int t1 = MyTimeCounter++;
              HANDLES(LeaveCriticalSection(&TimeCounterSection));
              PostMessage(panel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
            }
          }
          if (panel != GetNonActivePanel()) panel = GetNonActivePanel();
          else break;
        }
      }
      break;
    }
    */

    case WM_USER_PROCESSDELETEMAN:
    {
        // delay data processing due to the main window activation after ESC from the viewer on WinXP;
        // without this hack, it somehow did not catch up - the main window stayed inactive and the safe-wait window never appeared
        if (!SetTimer(HWindow, IDT_DELETEMNGR_PROCESS, 200, NULL))
            DeleteManager.ProcessData(); // if the timer fails, run immediately; forget about WinXP
        return 0;
    }

    case WM_USER_DRIVES_CHANGE:
    {
        CFilesWindow* panel = GetActivePanel();
        if (panel->OpenedDrivesList != NULL)
        {
            // rebuild the menu
            panel->OpenedDrivesList->RebuildMenu();
        }
        CDriveBar* copyDrivesListFrom = NULL;
        if (DriveBar != NULL && DriveBar->HWindow != NULL)
        {
            DriveBar->RebuildDrives();
            copyDrivesListFrom = DriveBar;
        }
        if (DriveBar2 != NULL && DriveBar2->HWindow != NULL)
            DriveBar2->RebuildDrives(copyDrivesListFrom);
        return 0;
    }

    case WM_USER_ENTERMENULOOP:
    case WM_USER_LEAVEMENULOOP:
    {
        // turn off any tooltip
        SetCurrentToolTip(NULL, 0);

        // if someone is monitoring the mouse, end the monitoring
        TRACKMOUSEEVENT tme;
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_QUERY;
        if (TrackMouseEvent(&tme) && tme.hwndTrack != NULL)
            SendMessage(tme.hwndTrack, WM_MOUSELEAVE, 0, 0);

        // let the existing caret hide (or show again) so it does not distract the user
        CancelPanelsUI(); // cancel QuickSearch and QuickEdit
        if (EditMode)
        {
            if (uMsg == WM_USER_ENTERMENULOOP)
                EditWindow->HideCaret();
            else
                EditWindow->ShowCaret();
        }

        if (uMsg == WM_USER_ENTERMENULOOP)
            UserMenuIconBkgndReader.BeginUserMenuIconsInUse();
        else
            UserMenuIconBkgndReader.EndUserMenuIconsInUse();

        // feature 375: the clipboard was busy at the last check - look now, so the menu shows
        // the paste commands as the clipboard is now (a new series of later looks if still busy)
        if (uMsg == WM_USER_ENTERMENULOOP)
            RequestIdleClipCheckIfBusy();

        // Ensure the enablers are set correctly so enabled items in the menu reflect
        // the real state. Also update the bottom toolbar status.
        OnEnterIdle();
        return 0;
    }

    case WM_USER_TBDROPDOWN:
    {
        CToolBar* tlb = (CToolBar*)WindowsManager.GetWindowPtr((HWND)wParam);
        if (tlb == NULL)
            return 0;
        int index = (int)lParam;
        TLBI_ITEM_INFO2 tii;
        tii.Mask = TLBI_MASK_ID;
        if (!tlb->GetItemInfo2(index, TRUE, &tii))
            return 0;

        DWORD id = tii.ID;

        RECT r;
        tlb->GetItemRect(index, r);

        switch (id)
        {
        case CM_LCHANGEDRIVE:
        case CM_RCHANGEDRIVE:
        {
            SendMessage(HWindow, WM_COMMAND, id, 0);
            break;
        }

        case CM_OPENHOTPATHSDROP:
        {
            CMenuPopup menu;
            HotPaths.FillHotPathsMenu(&menu, CM_ACTIVEHOTPATH_MIN);
            menu.Track(0, r.left, r.bottom, HWindow, &r);
            break;
        }

        case CM_USERMENUDROP:
        {
            UserMenuIconBkgndReader.BeginUserMenuIconsInUse();
            CMenuPopup menu;
            FillUserMenu(&menu);
            // another lock/unlock cycle (BeginUserMenuIconsInUse + EndUserMenuIconsInUse)
            // will occur in WM_USER_ENTERMENULOOP + WM_USER_LEAVEMENULOOP, but
            // it is nested and lightweight, so we ignore it and do not fight it
            menu.Track(0, r.left, r.bottom, HWindow, &r);
            UserMenuIconBkgndReader.EndUserMenuIconsInUse();
            break;
        }

        case CM_NEWDROP:
        {
            CMenuPopup menu(CML_FILES_NEW);
            menu.Track(0, r.left, r.bottom, HWindow, &r);
            break;
        }

        case CM_OPEN_FOLDER_DROP:
        {
            CMenuPopup menu;

            CGUIMenuPopupAbstract* popup = MainMenu.GetSubMenu(CML_COMMANDS, FALSE);
            if (popup != NULL)
            {
                popup = popup->GetSubMenu(CML_COMMANDS_FOLDERS, FALSE);
                if (popup != NULL)
                    popup->Track(0, r.left, r.bottom, HWindow, &r);
            }
            break;
        }

        case CM_ACTIVEBACK:
        case CM_ACTIVEFORWARD:
        case CM_LBACK:
        case CM_LFORWARD:
        case CM_RBACK:
        case CM_RFORWARD:
        {
            BOOL forward = id == CM_ACTIVEFORWARD || id == CM_LFORWARD || id == CM_RFORWARD;

            CMenuPopup menu;
            CFilesWindow* panel = GetActivePanel();
            if (id == CM_LBACK || id == CM_LFORWARD)
                panel = LeftPanel;
            if (id == CM_RBACK || id == CM_RFORWARD)
                panel = RightPanel;
            panel->PathHistory->FillBackForwardPopupMenu(&menu, forward);
            DWORD cmd = menu.Track(MENU_TRACK_RETURNCMD,
                                   r.left, r.bottom,
                                   HWindow, &r);
            if (cmd != 0)
                panel->PathHistory->Execute(cmd, forward, panel);
            break;
        }

        case CM_ACTIVEVIEWMODE:
        case CM_LEFTVIEWMODE:
        case CM_RIGHTVIEWMODE:
        {
            CMenuPopup menu;
            int type = 0;
            if (id == CM_LEFTVIEWMODE)
                type = 1;
            else if (id == CM_RIGHTVIEWMODE)
                type = 2;
            FillViewModeMenu(&menu, 0, type);
            menu.Track(0, r.left, r.bottom, HWindow, &r);
            break;
        }

        case CM_VIEW:
        case CM_EDIT:
        {
            CFilesWindow* activePanel = GetActivePanel();
            if (activePanel == NULL)
                break;

            CMenuPopup popup(id == CM_VIEW ? CML_FILES_VIEWWITH : 0);

            if (id == CM_VIEW)
                activePanel->FillViewWithMenu(&popup);
            else
                activePanel->FillEditWithMenu(&popup);

            popup.Track(0, r.left, r.bottom, HWindow, &r);
            break;
        }
        }

        if (id >= CM_USERMENU_MIN && id <= CM_USERMENU_MAX)
        {
            // user clicked a group in the User Menu Toolbar
            int iterator = id - CM_USERMENU_MIN;
            int endIndex = UserMenuItems->GetSubmenuEndIndex(iterator);
            if (endIndex != -1)
            {
                UserMenuIconBkgndReader.BeginUserMenuIconsInUse();
                iterator++;
                CMenuPopup menu;
                FillUserMenu2(&menu, &iterator, endIndex);
                // another lock/unlock cycle (BeginUserMenuIconsInUse + EndUserMenuIconsInUse)
                // will occur in WM_USER_ENTERMENULOOP + WM_USER_LEAVEMENULOOP,
                // but it is nested and lightweight, so we ignore it
                menu.Track(0, r.left, r.bottom, HWindow, &r);
                UserMenuIconBkgndReader.EndUserMenuIconsInUse();
            }
        }

        if (id >= CM_PLUGINCMD_MIN && id <= CM_PLUGINCMD_MAX)
        {
            // user clicked on the plugin icon in the PluginsBar;
            int index2 = id - CM_PLUGINCMD_MIN; // index of the plugin in CPlugions::Data
            CMenuPopup menu(CML_PLUGINS_SUBMENU);
            if (Plugins.InitPluginMenuItemsForBar(HWindow, index2, &menu))
                menu.Track(0, r.left, r.bottom, HWindow, &r);
        }

        if (id >= CM_DRIVEBAR_MIN && id <= CM_DRIVEBAR_MAX)
            DriveBar->Execute(id);
        if (id >= CM_DRIVEBAR2_MIN && id <= CM_DRIVEBAR2_MAX)
            DriveBar2->Execute(id);
        return 0;
    }

    case WM_USER_REPAINTALLICONS:
    {
        if (LeftPanel != NULL)
            LeftPanel->RepaintIconOnly(-1); // all
        if (RightPanel != NULL)
            RightPanel->RepaintIconOnly(-1); // all
        return 0;
    }

    case WM_USER_REPAINTSTATUSBARS:
    {
        if (LeftPanel != NULL && LeftPanel->DirectoryLine != NULL)
            LeftPanel->DirectoryLine->InvalidateAndUpdate(FALSE);
        if (RightPanel != NULL && RightPanel->DirectoryLine != NULL)
            RightPanel->DirectoryLine->InvalidateAndUpdate(FALSE);
        return 0;
    }

    case WM_USER_SHOWWINDOW:
    {
        if (!SalamanderBusy)
        {
            SalamanderBusy = TRUE; // now BUSY
            LastSalamanderIdleTime = GetTickCount();
            BringWindowToTop(HWindow); // probably not important, but I saw it in a sample so I am adding it here too
            if (IsIconic(HWindow))
            {
                // SetForegroundWindow: this is crucial. If we don't call it and
                // "only one instance" with the tray is active, Salamander sometimes
                // appears in the background and only later moves to the front.
                SetForegroundWindow(HWindow);
                ShowWindow(HWindow, SW_RESTORE);
            }
            else
                SetForegroundWindow(HWindow);
        }
        return 0;
    }

    case WM_USER_SKIPONEREFRESH:
    {
        if (!SetTimer(NULL, 0, 500, SkipOneARTimerProc))
        {
            SkipOneActivateRefresh = FALSE;
        }
        return 0;
    }

        /*
    case WM_USER_SETPATHS:
    {
      if (!SalamanderBusy && MainWindow != NULL && MainWindow->CanClose)  // not BUSY and already started, otherwise ignore requests from other processes
      {
        SalamanderBusy = TRUE;   // now BUSY
        LastSalamanderIdleTime = GetTickCount();
        CSetPathsParams params;
        ZeroMemory(&params, sizeof(params)); // default values
        HANDLE sendingProcess = HANDLES_Q(OpenProcess(PROCESS_DUP_HANDLE, FALSE, wParam));
        HANDLE sendingFM = (HGLOBAL)lParam;

        HANDLE fm;
        BOOL alreadyDone = FALSE;
        if (sendingProcess != NULL &&
            HANDLES(DuplicateHandle(sendingProcess, sendingFM,          // sending-process file-mapping
                                    GetCurrentProcess(), &fm,           // this process file-mapping
                                    0, FALSE, DUPLICATE_SAME_ACCESS)))
        {
          CSetPathsParams *unsafe = (CSetPathsParams *)HANDLES(MapViewOfFile(fm, FILE_MAP_WRITE, 0, 0, sizeof(CSetPathsParams))); // FIXME_X64 are we passing x86/x64 incompatible data?
          if (unsafe != NULL)
          {
            alreadyDone = unsafe->Received;
            if (!alreadyDone)
            {
              lstrcpyn(params.LeftPath, unsafe->LeftPath, MAX_PATH);
              lstrcpyn(params.RightPath, unsafe->RightPath, MAX_PATH - 1);

              if (unsafe->MagicSignature1 == 0x07f2ab13 && unsafe->MagicSignature2 == 0x471e0901)
              {
                // new features since 2.52
                // WORD version = unsafe->StructVersion; // not used yet, the first version is recognized by the presence of signatures
                lstrcpyn(params.ActivePath, unsafe->ActivePath, MAX_PATH);
                params.ActivatePanel = unsafe->ActivatePanel;
              }
              // we return the result value having taken over the data
              unsafe->Received = TRUE;
            }
            HANDLES(UnmapViewOfFile(unsafe));
          }
          HANDLES(CloseHandle(fm));
        }
        if (sendingProcess != NULL) HANDLES(CloseHandle(sendingProcess));

        if (!alreadyDone)
          ApplyCommandLineParams(&params);
      }
      return 0;
    }
*/

    case WM_USER_AUTOCONFIG:
    {
        PackAutoconfig(HWindow);
        return 0;
    }

    case WM_USER_VIEWERCONFIG:
    {
        if (GetForegroundWindow() != HWindow)
            SetForegroundWindow(HWindow); // so we rise above the viewer
        WindowProc(WM_USER_CONFIGURATION, 3, 0);
        HWND hCaller = (HWND)wParam;
        if (IsWindow(hCaller))
        {
            // If the window that invoked us still exists, try to bring it to
            // the foreground. This is a bit dirty because if it opens a modal
            // dialog in the meantime, it won't get activation. But I don't care,
            // the viewer will (hopefully) end up inside Salamander - in the plugin ;-)
            SetForegroundWindow(hCaller);
        }
        return 0;
    }

    case WM_USER_CFGIMPORT_OFFER: // feature 245: the one-time offer at the first start
    {
        // never inside another box or menu of the start-up (e.g. the incomplete-language
        // notice): the offer waits until the main window is free
        GUITHREADINFO gti;
        gti.cbSize = sizeof(gti);
        BOOL busy = !IsWindowEnabled(HWindow) || GetCapture() != NULL ||
                    (MenuBar != NULL && MenuBar->IsInMenuLoop()) ||
                    (GetGUIThreadInfo(GetCurrentThreadId(), &gti) &&
                     (gti.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE)) != 0);
        if (busy)
        {
            SetTimer(HWindow, IDT_CFGIMPORT_OFFER, 1000, NULL);
            return 0;
        }
        CfgImpShowFirstStartOffer(HWindow);
        return 0;
    }

    case WM_USER_DROPTOOLONG: // feature 516: a dropped path was refused as too long (posted by the drop)
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return 0;
    }

    case WM_USER_CFGREADONLY: // feature 473 (review 3): once per session, when the main window is free
    {
        static BOOL shown = FALSE;
        if (shown || !CfgSessionReadOnly)
            return 0;
        GUITHREADINFO gti;
        gti.cbSize = sizeof(gti);
        BOOL busy = !IsWindowEnabled(HWindow) || GetCapture() != NULL ||
                    (MenuBar != NULL && MenuBar->IsInMenuLoop()) ||
                    (GetGUIThreadInfo(GetCurrentThreadId(), &gti) &&
                     (gti.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE)) != 0);
        if (busy)
        {
            SetTimer(HWindow, IDT_CFGREADONLY, 1000, NULL);
            return 0;
        }
        shown = TRUE;
        SalMessageBox(HWindow, LoadStrU8(IDS_CFGREADONLY), SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONWARNING);
        return 0;
    }

    case WM_USER_CFGMIGRATE_FAILED: // feature 343: once per start, when the main window is free
    {
        GUITHREADINFO gti;
        gti.cbSize = sizeof(gti);
        BOOL busy = !IsWindowEnabled(HWindow) || GetCapture() != NULL ||
                    (MenuBar != NULL && MenuBar->IsInMenuLoop()) ||
                    (GetGUIThreadInfo(GetCurrentThreadId(), &gti) &&
                     (gti.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE)) != 0);
        if (busy)
        {
            SetTimer(HWindow, IDT_CFGMIGRATE_FAILED, 1000, NULL);
            return 0;
        }
        if (CfgMigrateFailed && CfgMigrateNewRoot != NULL)
        {
            CfgMigrateFailed = FALSE;
            char buf[1000];
            // the roots are ASCII; the box shows UTF-8 text (feature 069)
            _snprintf_s(buf, _TRUNCATE, LoadStrU8(IDS_CFGMIGRATE_FAILED), CfgMigrateNewRoot, SALCFG_LEGACY_ROOT);
            SalMessageBox(HWindow, buf, SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONWARNING);
        }
        return 0;
    }

    case WM_USER_MAILFAILED: // feature 544: the default mail app did not create the message
    {
        GUITHREADINFO gti;
        gti.cbSize = sizeof(gti);
        BOOL busy = !IsWindowEnabled(HWindow) || GetCapture() != NULL ||
                    (MenuBar != NULL && MenuBar->IsInMenuLoop()) ||
                    (GetGUIThreadInfo(GetCurrentThreadId(), &gti) &&
                     (gti.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE)) != 0);
        if (busy)
            SetTimer(HWindow, IDT_MAILFAILED, 1000, NULL);
        else
            ShowMailFailures(HWindow);
        return 0;
    }

#ifdef TC_PORTABLE
    case WM_USER_PORTABLE_NOTE: // feature 428: a message of the portable settings store, when the main window is free
    {
        if (wParam == 1) // the About box's settings link: the folder in the active panel (created if missing)
        {
            CreateDirectoryW(PortableStore_SettingsDirW(), NULL);
            if (GetActivePanel() != NULL)
                GetActivePanel()->ChangePathToDisk(HWindow, PortableStore_SettingsDirU8());
            return 0;
        }
        GUITHREADINFO gti;
        gti.cbSize = sizeof(gti);
        BOOL busy = !IsWindowEnabled(HWindow) || GetCapture() != NULL ||
                    (MenuBar != NULL && MenuBar->IsInMenuLoop()) ||
                    (GetGUIThreadInfo(GetCurrentThreadId(), &gti) &&
                     (gti.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE)) != 0);
        if (busy)
        {
            SetTimer(HWindow, IDT_PORTABLE_NOTE, 1000, NULL);
            return 0;
        }
        PortableStore_ShowPendingNotes(HWindow);
        return 0;
    }
#endif

#ifdef _DEBUG
    case WM_USER_CFGIMPORT_AUTORUN: // feature 245: the automation seam (research R18)
    {
        CfgImpRunAutomation(HWindow);
        return 0;
    }
#endif

    case WM_USER_CONFIGURATION:
    {
        if (!SalamanderBusy)
        {
            SalamanderBusy = TRUE; // now BUSY
            LastSalamanderIdleTime = GetTickCount();
        }

        BeginStopRefresh(); // snooper takes a break

        CCfgRefreshState oldState; // feature 245: shared with the settings import
        oldState.Capture();

        UserMenuIconBkgndReader.ResetSysColorsChanged(); // now, we start watching system color changes (icon reload required)
        BOOL readingUMIcons = UserMenuIconBkgndReader.IsReadingIcons();
        if (readingUMIcons) // new icons are on their way to the user menu; show them after configuration is done (on OK reload icons again so newly added ones are read as well)
            UserMenuIconBkgndReader.BeginUserMenuIconsInUse();
        CConfigurationDlg dlg(HWindow, UserMenuItems, (int)wParam, (int)lParam);
        int res = dlg.Execute(LoadStrU8(IDS_BUTTON_OK), LoadStrU8(IDS_BUTTON_CANCEL),
                              LoadStrU8(IDS_BUTTON_HELP));
        if (readingUMIcons)
            UserMenuIconBkgndReader.EndUserMenuIconsInUse();

        // dialog closed - the user could have changed the clipboard, check it
        IdleRefreshStates = TRUE;  // force status variable check on next Idle
        IdleCheckClipboard = TRUE; // also check the clipboard

        if (res == IDOK) // values changed -> refresh everything possible
            RefreshAfterConfiguration(oldState, dlg.PageView.IsDirty());

        EndStopRefresh(); // snooper starts again now
        return 0;
    }

    case WM_SYSCOMMAND:
    {
        if (HasLockedUI())
            break;

        // if the user pressed the Alt button while the initial splash window was shown,
        // the system menu could be entered before MainWindow appeared and the splash
        // window remained open until the user pressed Escape
        // if MainWindow is not yet visible, disable entering the Window menu
        if (wParam == SC_KEYMENU && !IsWindowVisible(HWindow))
            return 0;

        // set status bar as appropriate
        UINT nItemID = wParam != CM_ALWAYSONTOP ? ((UINT)wParam & 0xFFF0) : (UINT)wParam;

        // don't interfere with system commands if not in help mode
        if (HelpMode)
        {
            switch (nItemID)
            {
            case SC_SIZE:
            case SC_MOVE:
            case SC_MINIMIZE:
            case SC_MAXIMIZE:
            case SC_NEXTWINDOW:
            case SC_PREVWINDOW:
            case SC_CLOSE:
            case SC_RESTORE:
            case SC_TASKLIST:
            {
                OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, IDH_SYSMENUCMDS, FALSE);
                return 0;
            }

            case CM_ALWAYSONTOP:
            {
                OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, nItemID, FALSE);
                return 0;
            }
            }
        }

        if (wParam == CM_ALWAYSONTOP)
            WindowProc(WM_COMMAND, wParam, lParam); // pass it on

        if (Configuration.StatusArea && wParam == SC_MINIMIZE)
        {
            ShowWindow(HWindow, SW_MINIMIZE);
            ShowWindow(HWindow, SW_HIDE);
            return 0;
        }
        break;
    }

    case WM_USER_FLASHWINDOW:
    {
        FlashWindow(HWindow, TRUE);
        Sleep(100);
        FlashWindow(HWindow, FALSE);
        return 0;
    }

    case WM_APPCOMMAND:
    {
        // we catch messages coming especially from newer mice (4th button and above)
        // and multimedia keyboards
        // viz https://forum.altap.cz/viewtopic.php?t=192
        DWORD cmd = GET_APPCOMMAND_LPARAM(lParam);
        switch (cmd)
        {
        case APPCOMMAND_BROWSER_BACKWARD:
        {
            SendMessage(HWindow, WM_COMMAND, CM_ACTIVEBACK, 0);
            return TRUE;
        }

        case APPCOMMAND_BROWSER_FORWARD:
        {
            SendMessage(HWindow, WM_COMMAND, CM_ACTIVEFORWARD, 0);
            return TRUE;
        }
        }
        break;
    }

    case WM_COMMAND:
    {
        if (HelpMode && (HWND)lParam == NULL && LOWORD(wParam) != CM_HELP_CONTEXT)
        {
            DWORD id = LOWORD(wParam);

            if (id >= CM_PLUGINCMD_MIN && id <= CM_PLUGINCMD_MAX)
            { // command of a plugin (submenu of Plugins menu)
                if (Plugins.HelpForMenuItem(HWindow, LOWORD(wParam)))
                    return 0;
                else
                    id = CM_LAST_PLUGIN_CMD; // if the plugin has no help, show Salamander's help "Using Plugins"
            }

            // adjust ranges to their first value
            if (id > CM_USERMENU_MIN && id <= CM_USERMENU_MAX)
                id = CM_USERMENU_MIN;
            if (id > CM_DRIVEBAR_MIN && id <= CM_DRIVEBAR_MAX)
                id = CM_DRIVEBAR_MIN;
            if (id > CM_DRIVEBAR2_MIN && id <= CM_DRIVEBAR2_MAX)
                id = CM_DRIVEBAR2_MIN;
            if (id > CM_PLUGINCFG_MIN && id <= CM_PLUGINCFG_MAX)
                id = CM_PLUGINCFG_MIN;
            if (id > CM_PLUGINABOUT_MIN && id <= CM_PLUGINABOUT_MAX)
                id = CM_PLUGINABOUT_MIN;

            if (id > CM_ACTIVEMODE_1 && id <= CM_ACTIVEMODE_10)
                id = CM_ACTIVEMODE_1;
            if (id > CM_LEFTMODE_1 && id <= CM_LEFTMODE_10)
                id = CM_LEFTMODE_1;
            if (id > CM_RIGHTMODE_1 && id <= CM_RIGHTMODE_10)
                id = CM_RIGHTMODE_1;

            if (id > CM_LEFTSORTBY_MIN && id <= CM_LEFTSORTBY_MAX)
                id = CM_LEFTSORTBY_MIN;
            if (id > CM_RIGHTSORTBY_MIN && id <= CM_RIGHTSORTBY_MAX)
                id = CM_RIGHTSORTBY_MIN;

            if (id > CM_LEFTHOTPATH_MIN && id <= CM_LEFTHOTPATH_MAX)
                id = CM_LEFTHOTPATH_MIN;
            if (id > CM_RIGHTHOTPATH_MIN && id <= CM_RIGHTHOTPATH_MAX)
                id = CM_RIGHTHOTPATH_MIN;

            if (id > CM_LEFTHISTORYPATH_MIN && id <= CM_LEFTHISTORYPATH_MAX)
                id = CM_LEFTHISTORYPATH_MIN;
            if (id > CM_RIGHTHISTORYPATH_MIN && id <= CM_RIGHTHISTORYPATH_MAX)
                id = CM_RIGHTHISTORYPATH_MIN;

            if (id > CM_CODING_MIN && id <= CM_CODING_MAX)
                id = CM_CODING_MIN;

            if (id > CM_NEWMENU_MIN && id <= CM_NEWMENU_MAX)
                id = CM_NEWMENU_MIN;

            OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, id, FALSE);

            return 0;
        }
        CFilesWindow* activePanel = GetActivePanel();
        if (activePanel == NULL || LeftPanel == NULL || RightPanel == NULL)
        {
            TRACE_E("activePanel == NULL || LeftPanel == NULL || RightPanel == NULL");
            return 0;
        }

        // exit quick-search mode
        if (LOWORD(wParam) != CM_ACTIVEREFRESH &&         // except refresh in the active panel
            LOWORD(wParam) != CM_LEFTREFRESH &&           // except refresh in the left panel
            LOWORD(wParam) != CM_RIGHTREFRESH &&          // except refresh in the right panel
            (HIWORD(wParam) == 0 || HIWORD(wParam) == 1)) // only from menu or accelerator
        {
            CancelPanelsUI(); // cancel QuickSearch and QuickEdit
        }

        if (LOWORD(wParam) >= CM_NEWMENU_MIN && LOWORD(wParam) <= CM_NEWMENU_MAX)
        { // command from the New menu
            if (ContextMenuNew->MenuIsAssigned() && activePanel->CheckPath(TRUE) == ERROR_SUCCESS)
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                {
                    CALL_STACK_MESSAGE1("CMainWindow::WindowProc::menu_new");
                    IContextMenu* menu2 = ContextMenuNew->GetMenu2();
                    menu2->AddRef(); // just in case ContextMenuNew vanishes asynchronously (message loop)
                    CShellExecuteWnd shellExecuteWnd;
                    CMINVOKECOMMANDINFO ici;
                    ici.cbSize = sizeof(CMINVOKECOMMANDINFO);
                    ici.fMask = 0;
                    ici.hwnd = shellExecuteWnd.Create(HWindow, "SEW: CMainWindow::WindowProc cmd=%d", LOWORD(wParam) - CM_NEWMENU_MIN);
                    ici.lpVerb = MAKEINTRESOURCE((LOWORD(wParam) - CM_NEWMENU_MIN));
                    ici.lpParameters = NULL;
                    ici.lpDirectory = activePanel->GetPath();
                    ici.nShow = SW_SHOWNORMAL;
                    ici.dwHotKey = 0;
                    ici.hIcon = 0;
                    activePanel->FocusFirstNewItem = TRUE; // select the newly generated file/directory

                    CMainWindowWindowProcAux(menu2, ici);

                    menu2->Release();
                }
                //---  refresh directories that are not automatically refreshed
                // announce a change in the current directory (a new file or directory is most likely created there)
                MainWindow->PostChangeOnPathNotification(activePanel->GetPath(), FALSE);
            }
            else
                TRACE_E("ContextMenuNew is not valid anymore, it is not posible to invoke menu New command.");
            return 0;
        }

        if (LOWORD(wParam) >= CM_PLUGINABOUT_MIN && LOWORD(wParam) <= CM_PLUGINABOUT_MAX)
        {
            Plugins.OnPluginAbout(HWindow, LOWORD(wParam) - CM_PLUGINABOUT_MIN);
            return 0;
        }

        if (LOWORD(wParam) >= CM_PLUGINCFG_MIN && LOWORD(wParam) <= CM_PLUGINCFG_MAX)
        {
            Plugins.OnPluginConfiguration(HWindow, LOWORD(wParam) - CM_PLUGINCFG_MIN);
            return 0;
        }

        if (LOWORD(wParam) >= CM_PLUGINCMD_MIN && LOWORD(wParam) <= CM_PLUGINCMD_MAX)
        { // command from a plugin menu
            // lower the thread priority to "normal" (so operations don't burden the system)
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

            if (Plugins.ExecuteMenuItem(activePanel, HWindow, LOWORD(wParam)))
            {
                activePanel->StoreSelection();                               // save selection for Restore Selection command
                activePanel->SetSel(FALSE, -1, TRUE);                        // explicit redraw
                PostMessage(activePanel->HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
            }

            // raise the thread priority again, the operation has finished
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

            // restoring the contents of non-automatic panels is up to plugins

            UpdateWindow(HWindow);
            return 0;
        }

        if (LOWORD(wParam) == CM_LAST_PLUGIN_CMD)
        { // Plugins/Last Command action
            // lower the thread priority to "normal" (so operations don't burden the system)
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

            if (Plugins.OnLastCommand(activePanel, HWindow))
            {
                activePanel->StoreSelection();                               // save selection for Restore Selection command
                activePanel->SetSel(FALSE, -1, TRUE);                        // explicit redraw
                PostMessage(activePanel->HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
            }

            // raise the thread priority again, the operation has finished
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

            // restoring the contents of non-automatic panels is up to plugins

            UpdateWindow(HWindow);
            return 0;
        }

        if (LOWORD(wParam) >= CM_USERMENU_MIN && LOWORD(wParam) <= CM_USERMENU_MAX)
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command

                CUserMenuAdvancedData userMenuAdvancedData;
                if (!userMenuAdvancedData.IsGood()) // feature 524: its values are on the heap
                {
                    SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE),
                                  MB_OK | MB_ICONEXCLAMATION);
                    return 0;
                }

                char* list = userMenuAdvancedData.ListOfSelNames;
                char* listEnd = list + USRMNUARGS_MAXLEN - 1;
                BOOL smallBuf = FALSE;
                if (activePanel->SelectedCount > 0)
                {
                    int count = activePanel->Files->Count + activePanel->Dirs->Count;
                    int i;
                    for (i = 0; i < count; i++)
                    {
                        CFileData* file = (i < activePanel->Dirs->Count) ? &activePanel->Dirs->At(i) : &activePanel->Files->At(i - activePanel->Dirs->Count);
                        if (file->Selected)
                        {
                            if (list > userMenuAdvancedData.ListOfSelNames)
                            {
                                if (list < listEnd)
                                    *list++ = ' ';
                                else
                                    break;
                            }
                            // feature 454 (FR-035): the own name (a tree row's Name is relative to the root)
                            int skip = activePanel->TreeNameSkip(file);
                            if (!AddToListOfNames(&list, listEnd, file->Name + skip, file->NameLen - skip))
                                break;
                        }
                    }
                    if (i < count)
                        smallBuf = TRUE;
                }
                else // take the focused item
                {
                    BOOL subDir;
                    if (activePanel->Dirs->Count > 0)
                        subDir = (strcmp(activePanel->Dirs->At(0).Name, "..") == 0);
                    else
                        subDir = FALSE;
                    int index = activePanel->GetCaretIndex();
                    if (index >= 0 && index < activePanel->Files->Count + activePanel->Dirs->Count &&
                        (index != 0 || !subDir))
                    {
                        CFileData* file = (index < activePanel->Dirs->Count) ? &activePanel->Dirs->At(index) : &activePanel->Files->At(index - activePanel->Dirs->Count);
                        int skip = activePanel->TreeNameSkip(file); // feature 454: the own name
                        if (!AddToListOfNames(&list, listEnd, file->Name + skip, file->NameLen - skip))
                            smallBuf = TRUE;
                    }
                }
                if (smallBuf)
                {
                    userMenuAdvancedData.ListOfSelNames[0] = 0; // small buffer for the list of selected names
                    userMenuAdvancedData.ListOfSelNamesIsEmpty = FALSE;
                }
                else
                {
                    *list = 0;
                    userMenuAdvancedData.ListOfSelNamesIsEmpty = userMenuAdvancedData.ListOfSelNames[0] == 0;
                }

                char* listFull = userMenuAdvancedData.ListOfSelFullNames;
                char* listFullEnd = listFull + USRMNUARGS_MAXLEN - 1;
                smallBuf = FALSE;
                // feature 280: whole full names (the panel path was cut into MAX_PATH - a list that fits
                // was refused as too long); as the Find window's list since 004
                CSalPathBuf fullName;
                if (activePanel->SelectedCount > 0)
                {
                    int count = activePanel->Files->Count + activePanel->Dirs->Count;
                    int i;
                    for (i = 0; i < count; i++)
                    {
                        CFileData* file = (i < activePanel->Dirs->Count) ? &activePanel->Dirs->At(i) : &activePanel->Files->At(i - activePanel->Dirs->Count);
                        if (file->Selected)
                        {
                            if (listFull > userMenuAdvancedData.ListOfSelFullNames)
                            {
                                if (listFull < listFullEnd)
                                    *listFull++ = ' ';
                                else
                                    break;
                            }
                            if (!fullName.Set(activePanel->GetPath()) || !fullName.AppendComponent(file->Name) ||
                                !AddToListOfNames(&listFull, listFullEnd, fullName.Get(), fullName.Length()))
                                break;
                        }
                    }
                    if (i < count)
                        smallBuf = TRUE;
                }
                else // take the focused item
                {
                    BOOL subDir;
                    if (activePanel->Dirs->Count > 0)
                        subDir = (strcmp(activePanel->Dirs->At(0).Name, "..") == 0);
                    else
                        subDir = FALSE;
                    int index = activePanel->GetCaretIndex();
                    if (index >= 0 && index < activePanel->Files->Count + activePanel->Dirs->Count &&
                        (index != 0 || !subDir))
                    {
                        CFileData* file = (index < activePanel->Dirs->Count) ? &activePanel->Dirs->At(index) : &activePanel->Files->At(index - activePanel->Dirs->Count);
                        if (!fullName.Set(activePanel->GetPath()) || !fullName.AppendComponent(file->Name) ||
                            !AddToListOfNames(&listFull, listFullEnd, fullName.Get(), fullName.Length()))
                        {
                            smallBuf = TRUE;
                        }
                    }
                }
                if (smallBuf)
                {
                    userMenuAdvancedData.ListOfSelFullNames[0] = 0; // small buffer for the list of selected full names
                    userMenuAdvancedData.ListOfSelFullNamesIsEmpty = FALSE;
                }
                else
                {
                    *listFull = 0;
                    userMenuAdvancedData.ListOfSelFullNamesIsEmpty = userMenuAdvancedData.ListOfSelFullNames[0] == 0;
                }

                // feature 280: whole or empty + "too long" (a panel path cut at 259 bytes right after a
                // backslash was its parent folder - the command ran on another folder)
                userMenuAdvancedData.FullPathLeftTooLong = FALSE;
                userMenuAdvancedData.FullPathRightTooLong = FALSE;
                if (LeftPanel->Is(ptDisk))
                    userMenuAdvancedData.FullPathLeftTooLong = !SalUMPathWithBackslash(LeftPanel->GetPath(), userMenuAdvancedData.FullPathLeft, UM_ADV_PATH_SIZE);
                else
                    userMenuAdvancedData.FullPathLeft[0] = 0;
                if (RightPanel->Is(ptDisk))
                    userMenuAdvancedData.FullPathRightTooLong = !SalUMPathWithBackslash(RightPanel->GetPath(), userMenuAdvancedData.FullPathRight, UM_ADV_PATH_SIZE);
                else
                    userMenuAdvancedData.FullPathRight[0] = 0;
                userMenuAdvancedData.FullPathInactive = (activePanel == LeftPanel) ? userMenuAdvancedData.FullPathRight : userMenuAdvancedData.FullPathLeft;
                userMenuAdvancedData.FullPathInactiveTooLong = (activePanel == LeftPanel) ? userMenuAdvancedData.FullPathRightTooLong : userMenuAdvancedData.FullPathLeftTooLong;

                userMenuAdvancedData.CompareName1[0] = 0;
                userMenuAdvancedData.CompareName2[0] = 0;
                userMenuAdvancedData.CompareNamesAreDirs = FALSE;
                userMenuAdvancedData.CompareNamesReversed = FALSE;
                CFilesWindow* inactivePanel = (activePanel == LeftPanel) ? RightPanel : LeftPanel;
                CFileData* f1 = NULL;
                CFileData* f2 = NULL;
                BOOL f2FromInactPanel = FALSE;
                BOOL f2Guessed = FALSE; // feature 280: f2 is the same name looked up in the inactive panel
                int focus = activePanel->GetCaretIndex();
                BOOL focusOnUpDir = (focus == 0 && activePanel->Dirs->Count > 0 &&
                                     strcmp(activePanel->Dirs->At(0).Name, "..") == 0);
                int indexes[3];
                int selCount = activePanel->GetSelItems(3, indexes); // interested in: 0-2=number selected, 3=more than two
                int tgtIndexes[2];
                int tgtSelCount = inactivePanel->Is(ptDisk) ? inactivePanel->GetSelItems(2, tgtIndexes) : 0; // interested in: 0-1=number selected, 2=more than one
                if (selCount == 2)                                                                           // two selected items in the source panel
                {
                    if ((indexes[0] < activePanel->Dirs->Count) == (indexes[1] < activePanel->Dirs->Count)) // both items are files/directories
                    {
                        f1 = (indexes[0] < activePanel->Dirs->Count) ? &activePanel->Dirs->At(indexes[0]) : &activePanel->Files->At(indexes[0] - activePanel->Dirs->Count);
                        f2 = (indexes[1] < activePanel->Dirs->Count) ? &activePanel->Dirs->At(indexes[1]) : &activePanel->Files->At(indexes[1] - activePanel->Dirs->Count);
                        userMenuAdvancedData.CompareNamesAreDirs = (indexes[0] < activePanel->Dirs->Count);
                    }
                }
                else
                {
                    if (selCount == 1) // one selected item in the source panel
                    {
                        f1 = (indexes[0] < activePanel->Dirs->Count) ? &activePanel->Dirs->At(indexes[0]) : &activePanel->Files->At(indexes[0] - activePanel->Dirs->Count);
                        userMenuAdvancedData.CompareNamesAreDirs = (indexes[0] < activePanel->Dirs->Count);
                        if (!focusOnUpDir && focus != indexes[0] && tgtSelCount != 1)
                        {
                            if ((focus < activePanel->Dirs->Count) == userMenuAdvancedData.CompareNamesAreDirs) // both items are files/directories
                            {
                                f2 = (focus < activePanel->Dirs->Count) ? &activePanel->Dirs->At(focus) : &activePanel->Files->At(focus - activePanel->Dirs->Count);
                            }
                        }
                    }
                    else
                    {
                        if (selCount == 0) // no selected item in the source panel, take the focus
                        {
                            if (!focusOnUpDir)
                            {
                                if (focus >= 0 && focus < activePanel->Dirs->Count + activePanel->Files->Count)
                                {
                                    f1 = (focus < activePanel->Dirs->Count) ? &activePanel->Dirs->At(focus) : &activePanel->Files->At(focus - activePanel->Dirs->Count);
                                    userMenuAdvancedData.CompareNamesAreDirs = (focus < activePanel->Dirs->Count);
                                }
                            }
                        }
                    }
                }
                if (f1 != NULL && f2 == NULL)
                {
                    if (tgtSelCount == 1 &&
                        (tgtIndexes[0] < inactivePanel->Dirs->Count) == userMenuAdvancedData.CompareNamesAreDirs) // both items are files/directories
                    {
                        f2 = (tgtIndexes[0] < inactivePanel->Dirs->Count) ? &inactivePanel->Dirs->At(tgtIndexes[0]) : &inactivePanel->Files->At(tgtIndexes[0] - inactivePanel->Dirs->Count);
                        f2FromInactPanel = TRUE;
                    }
                    else
                    {
                        if (inactivePanel->Is(ptDisk))
                        {
                            // both items are files/directories: the name is looked up among the items of
                            // its kind (feature 092: the file system's identity rule; no byte-length guard
                            // in front of it - equal names need not have equal UTF-8 lengths)
                            // feature 261 (salnamerun.h): the byte-identical item, else the only one of
                            // the same name ignoring case - in a case-sensitive folder holding "a.txt" and
                            // "A.txt" the first case-insensitive match was the other twin
                            // feature 454: by the own name of f1, among the other panel's items of its folder
                            // (in a tree only the children of its root - a nested row's Name is a relative
                            // path, never the same name)
                            CFilesArray* list = userMenuAdvancedData.CompareNamesAreDirs ? inactivePanel->Dirs : inactivePanel->Files;
                            int f1Skip = activePanel->TreeNameSkip(f1);
                            int i = SalNamePickIndex(list->Count, f1->Name + f1Skip, (int)f1->NameLen - f1Skip,
                                                     [list, inactivePanel](int k, const char** n, int* len)
                                                     {
                                                         BOOL nested = inactivePanel->TreeNameSkip(&list->At(k)) != 0;
                                                         *n = nested ? "" : list->At(k).Name;
                                                         *len = nested ? 0 : (int)list->At(k).NameLen;
                                                     });
                            if (i != -1)
                            {
                                f2 = &list->At(i);
                                f2FromInactPanel = TRUE;
                                f2Guessed = TRUE;
                            }
                        }
                    }
                }
                // feature 280: a name to compare whole, or empty + "too long" (the User Menu refuses a
                // command that uses it - the compare dialog opened empty without a reason)
                userMenuAdvancedData.CompareName1TooLong = FALSE;
                userMenuAdvancedData.CompareName2TooLong = FALSE;
                if (f1 != NULL)
                    userMenuAdvancedData.CompareName1TooLong = !SalUMJoinWhole(activePanel->GetPath(), f1->Name, userMenuAdvancedData.CompareName1, UM_ADV_PATH_SIZE);
                if (f2 != NULL)
                {
                    userMenuAdvancedData.CompareName2TooLong = !SalUMJoinWhole((f2FromInactPanel ? inactivePanel : activePanel)->GetPath(),
                                                                                f2->Name, userMenuAdvancedData.CompareName2, UM_ADV_PATH_SIZE);
                    // a name only guessed (the same name in the other panel, not chosen by the user) that
                    // does not fit is no match: the dialog asks for it, as before (review of 280)
                    if (userMenuAdvancedData.CompareName2TooLong && f2Guessed)
                        userMenuAdvancedData.CompareName2TooLong = FALSE;
                    if (userMenuAdvancedData.CompareName2[0] != 0)
                    {
                        if (f2FromInactPanel && inactivePanel == LeftPanel)
                            userMenuAdvancedData.CompareNamesReversed = TRUE;
                    }
                }
                if (userMenuAdvancedData.CompareName1[0] != 0 &&
                    userMenuAdvancedData.CompareName2[0] == 0 && activePanel == RightPanel)
                {
                    userMenuAdvancedData.CompareNamesReversed = TRUE;
                }

                CUMDataFromPanel data(activePanel);
                // feature 226: a command without an initial directory runs in the panel's folder
                // (the A call never set a folder with letters outside ASCII - the command ran in
                // the program's resting current folder, the system folder); when it cannot be set,
                // that system folder - never another panel's; feature 454 (FR-035): in a tree the
                // folder of the items the command acts on (their names are given relative to it)
                char* cmdFolder = (char*)malloc(SAL_MAX_PATH_UTF8);
                int cmdSkip = 0;
                if (cmdFolder == NULL || !activePanel->TreeCommandFolder(cmdFolder, SAL_MAX_PATH_UTF8, &cmdSkip) ||
                    !SalSetCurrentDirectoryU8(cmdFolder))
                {
                    SetCurrentDirectoryToSystem();
                }
                if (cmdFolder != NULL)
                    free(cmdFolder);
                if (cmdSkip < 0)
                {
                    // review 11: names from more folders, relative to none of them - never run in the
                    // system folder instead (FR-032 keeps a selection in one folder; a refusal, as the
                    // core's operations give)
                    SalMessageBox(HWindow, LoadStrU8(IDS_TREE_MOREFOLDERS), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    return 0;
                }
                BOOL started = UserMenu(HWindow, LOWORD(wParam) - CM_USERMENU_MIN, GetNextFileFromPanel,
                                        &data, &userMenuAdvancedData);
                SetCurrentDirectoryToSystem();
                // the enumeration ended (every item handed on): the selection is cleared - not after a
                // command that failed to start (feature 280: the commands start after the enumeration)
                if (data.EndReached && started)
                {
                    activePanel->SetSel(FALSE, -1, TRUE);                        // explicit redraw
                    PostMessage(activePanel->HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                }
            }
            return 0;
        }

        if (LOWORD(wParam) >= CM_VIEWWITH_MIN && LOWORD(wParam) <= CM_VIEWWITH_MAX)
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->OnViewFileWith(LOWORD(wParam) - CM_VIEWWITH_MIN);
            return 0;
        }

        if (LOWORD(wParam) >= CM_EDITWITH_MIN && LOWORD(wParam) <= CM_EDITWITH_MAX)
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->OnEditFileWith(LOWORD(wParam) - CM_EDITWITH_MIN);
            return 0;
        }

        if (LOWORD(wParam) >= CM_DRIVEBAR_MIN && LOWORD(wParam) <= CM_DRIVEBAR_MAX)
        {
            DriveBar->Execute(LOWORD(wParam));
            return 0;
        }

        if (LOWORD(wParam) >= CM_DRIVEBAR2_MIN && LOWORD(wParam) <= CM_DRIVEBAR2_MAX)
        {
            DriveBar2->Execute(LOWORD(wParam));
            return 0;
        }

        if (LOWORD(wParam) >= CM_ACTIVEHOTPATH_MIN && LOWORD(wParam) < CM_ACTIVEHOTPATH_MIN + HOT_PATHS_COUNT)
        {
            activePanel->GotoHotPath(LOWORD(wParam) - CM_ACTIVEHOTPATH_MIN);
            return 0;
        }

        if (LOWORD(wParam) >= CM_LEFTHOTPATH_MIN && LOWORD(wParam) < CM_LEFTHOTPATH_MIN + HOT_PATHS_COUNT)
        {
            LeftPanel->GotoHotPath(LOWORD(wParam) - CM_LEFTHOTPATH_MIN);
            return 0;
        }

        if (LOWORD(wParam) >= CM_RIGHTHOTPATH_MIN && LOWORD(wParam) < CM_RIGHTHOTPATH_MIN + HOT_PATHS_COUNT)
        {
            RightPanel->GotoHotPath(LOWORD(wParam) - CM_RIGHTHOTPATH_MIN);
            return 0;
        }

        if (LOWORD(wParam) >= CM_LEFTHISTORYPATH_MIN && LOWORD(wParam) <= CM_LEFTHISTORYPATH_MAX)
        {
            DirHistory->Execute(LOWORD(wParam) - CM_LEFTHISTORYPATH_MIN + 1, FALSE, LeftPanel, TRUE, FALSE);
            return 0;
        }

        if (LOWORD(wParam) >= CM_RIGHTHISTORYPATH_MIN && LOWORD(wParam) <= CM_RIGHTHISTORYPATH_MAX)
        {
            DirHistory->Execute(LOWORD(wParam) - CM_RIGHTHISTORYPATH_MIN + 1, FALSE, RightPanel, TRUE, FALSE);
            return 0;
        }

        if (LOWORD(wParam) >= CM_ACTIVEMODE_1 && LOWORD(wParam) <= CM_ACTIVEMODE_10)
        {
            int index = LOWORD(wParam) - CM_ACTIVEMODE_1;
            if (activePanel->IsViewTemplateValid(index))
                activePanel->SelectViewTemplate(index, TRUE, FALSE);
            return 0;
        }

        if (LOWORD(wParam) >= CM_LEFTMODE_1 && LOWORD(wParam) <= CM_LEFTMODE_10)
        {
            int index = LOWORD(wParam) - CM_LEFTMODE_1;
            if (LeftPanel->IsViewTemplateValid(index))
                LeftPanel->SelectViewTemplate(index, TRUE, FALSE);
            return 0;
        }

        if (LOWORD(wParam) >= CM_RIGHTMODE_1 && LOWORD(wParam) <= CM_RIGHTMODE_10)
        {
            int index = LOWORD(wParam) - CM_RIGHTMODE_1;
            if (RightPanel->IsViewTemplateValid(index))
                RightPanel->SelectViewTemplate(index, TRUE, FALSE);
            return 0;
        }

        if (LOWORD(wParam) >= CM_ACTIVEHOTPATH_MIN && LOWORD(wParam) < CM_ACTIVEHOTPATH_MIN + HOT_PATHS_COUNT)
        {
            activePanel->GotoHotPath(LOWORD(wParam) - CM_ACTIVEHOTPATH_MIN);
            return 0;
        }

        switch (LOWORD(wParam))
        {
        case CM_HELP_CONTEXT:
        {
            OnContextHelp();
            return 0;
        }

            /*
        case CM_HELP_KEYBOARD:
        {
          ShellExecute(HWindow, "open", "https://www.altap.cz/salam_en/features/keyboard.html", NULL, NULL, SW_SHOWNORMAL);
          return 0;
        }
*/
        case CM_FORUM:
        {
            ShellExecuteW(HWindow, L"open", L"https://github.com/tandemcommander/tandemcommander/issues", NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }

        case CM_HELP_CONTENTS:
        case CM_HELP_SEARCH:
        case CM_HELP_INDEX:
        case CM_HELP_KEYBOARD:
        {
            CHtmlHelpCommand command;
            DWORD_PTR dwData = 0;
            switch (LOWORD(wParam))
            {
            case CM_HELP_CONTENTS:
            {
                OpenHtmlHelp(NULL, HWindow, HHCDisplayTOC, 0, TRUE); // we don't want two message boxes in a row
                command = HHCDisplayContext;
                dwData = IDH_INTRODUCTION;
                break;
            }

            case CM_HELP_INDEX:
            {
                command = HHCDisplayIndex;
                break;
            }

            case CM_HELP_SEARCH:
            {
                command = HHCDisplaySearch;
                break;
            }

            case CM_HELP_KEYBOARD:
            {
                command = HHCDisplayContext;
                dwData = CM_HELP_KEYBOARD;
                break;
            }
            }

            OpenHtmlHelp(NULL, HWindow, command, dwData, FALSE);

            return 0;
        }

        case CM_HELP_CHECKVERSION: // feature 123: always answers
        {
            CUpdateCheckDone done;
            UpdateNoticePending = FALSE; // the answer of this check replaces a waiting start-up one
            if (UpdateCheck_RunManualUI(HWindow, &done))
                StartUpdateFlow(done.Release, TRUE, TRUE); // also a version skipped earlier (feature 420: downloads too)
            return 0;
        }

        case CM_HELP_ABOUT:
        {
            CAboutDialog dlg(HWindow);
            dlg.Execute();
            return 0;
        }

            /*
        case CM_HELP_TIP:
        {
          BOOL openQuiet = lParam == 0xffffffff;
          if (TipOfTheDayDialog != NULL)
          {
            TipOfTheDayDialog->IncrementTipIndex();
            TipOfTheDayDialog->InvalidateTipWindow();
            SetForegroundWindow(TipOfTheDayDialog->HWindow);
          }
          else
          {
            TipOfTheDayDialog = new CTipOfTheDayDialog(openQuiet);
            if (TipOfTheDayDialog != NULL)
            {
              if (TipOfTheDayDialog->IsGood())
              {
                TipOfTheDayDialog->Create();
              }
              else
              {
                delete TipOfTheDayDialog;
                TipOfTheDayDialog = NULL;
                // the file probably does not exist - next time we won't even try at startup
                if (openQuiet)
                  Configuration.ShowTipOfTheDay = FALSE;
              }
            }
          }
          return 0;
        }
*/
        case CM_ALWAYSONTOP:
        {
            if (!Configuration.AlwaysOnTop && Configuration.CnfrmAlwaysOnTop)
            {
                BOOL dontShow = !Configuration.CnfrmAlwaysOnTop;

                MSGBOXEX_PARAMS params;
                memset(&params, 0, sizeof(params));
                params.HParent = HWindow;
                params.Flags = MSGBOXEX_OKCANCEL | MSGBOXEX_ICONINFORMATION | MSGBOXEX_SILENT | MSGBOXEX_HINT;
                params.Caption = LoadStrU8(IDS_INFOTITLE);
                params.Text = LoadStrU8(IDS_WANTALWAYSONTOP);
                params.CheckBoxText = LoadStrU8(IDS_DONTSHOWAGAINAT);
                params.CheckBoxValue = &dontShow;
                int ret = SalMessageBoxEx(&params);
                Configuration.CnfrmAlwaysOnTop = !dontShow;
                if (ret == IDCANCEL)
                    return 0;
            }

            Configuration.AlwaysOnTop = !Configuration.AlwaysOnTop;
            HMENU h = GetSystemMenu(HWindow, FALSE);
            if (h != NULL)
            {
                CheckMenuItem(h, CM_ALWAYSONTOP, MF_BYCOMMAND | (Configuration.AlwaysOnTop ? MF_CHECKED : MF_UNCHECKED));
            }

            SetWindowPos(HWindow,
                         Configuration.AlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

            return 0;
        }

        case CM_MINIMIZE:
            MinimizeApp(MainWindow->HWindow);
            return 0;

        case CM_TASKLIST:
        {
            CTaskListDialog(HWindow).Execute();
            return 0;
        }

        case CM_CLIPCOPYFULLNAME:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->CopyFocusedNameToClipboard(cfnmFull);
            return 0;
        }

        case CM_CLIPCOPYNAME:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->CopyFocusedNameToClipboard(cfnmShort);
            return 0;
        }

        case CM_CLIPCOPYFULLPATH:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->CopyCurrentPathToClipboard();
            return 0;
        }

        case CM_CLIPCOPYUNCNAME:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->CopyFocusedNameToClipboard(cfnmUNC);
            return 0;
        }

        case CM_OPEN_IN_OTHER_PANEL:
        case CM_OPEN_IN_OTHER_PANEL_ACT:
        {
            activePanel->OpenFocusedInOtherPanel(LOWORD(wParam) == CM_OPEN_IN_OTHER_PANEL_ACT);
            return 0;
        }

        case CM_PLUGINS:
        {
            BeginStopRefresh(); // snooper takes a break

            CPluginsDlg dlg(HWindow);
            dlg.Execute();
            if (dlg.GetRefreshPanels())
            {
                UpdateWindow(HWindow);

                if ((LeftPanel->Is(ptDisk) || LeftPanel->Is(ptZIPArchive)) &&
                    IsUNCPath(LeftPanel->GetPath()) &&
                    LeftPanel->DirectoryLine != NULL)
                {
                    LeftPanel->DirectoryLine->BuildHotTrackItems();
                }
                if ((RightPanel->Is(ptDisk) || RightPanel->Is(ptZIPArchive)) &&
                    IsUNCPath(RightPanel->GetPath()) &&
                    RightPanel->DirectoryLine != NULL)
                {
                    RightPanel->DirectoryLine->BuildHotTrackItems();
                }

                HANDLES(EnterCriticalSection(&TimeCounterSection));
                int t1 = MyTimeCounter++;
                int t2 = MyTimeCounter++;
                HANDLES(LeaveCriticalSection(&TimeCounterSection));
                SendMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
                SendMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);
            }
            if (dlg.GetRefreshPanels() || // also refresh drive bars because of the Nethood plugin (Network Neighborhood icon appears/disappears)
                dlg.GetDrivesBarChange()) // change in visibility of the FS item in the Drive bars
            {
                PostMessage(HWindow, WM_USER_DRIVES_CHANGE, 0, 0);
            }

            const char* focusPlugin = dlg.GetFocusPlugin();
            CSalHeapString newPathBuf; // feature 150: the whole path (lstrcpyn into MAX_PATH cut it)
            if (focusPlugin[0] != 0 && newPathBuf.Copy(focusPlugin, 0))
            {
                char* newPath = newPathBuf.Get();
                const char* newName;
                char* p = strrchr(newPath, '\\');
                if (p != NULL)
                {
                    p++;
                    *p = 0;
                    newName = focusPlugin + int(p - newPath);
                }
                else
                    newName = "";
                SendMessage(GetActivePanel()->HWindow, WM_USER_FOCUSFILE, (WPARAM)newName, (LPARAM)newPath);
            }

            EndStopRefresh(); // snooper starts again now
            return 0;
        }

        case CM_SAVECONFIG:
        {
            // if an exported configuration already exists, show a warning
            if (FileExists(ConfigurationName))
            {
                // encoding-check: allow mixed-composition - configuration name chosen in-app, not a file name
                //   (feature 042, FR-010)
                // feature 069 (F-P2-13): ConfigurationName is UTF-8 from every
                // producer now (F-P1-10), so the template must be too - the user
                // was being asked to confirm overwriting a file whose name they
                // could not read, in seven of the eight shipped languages
                // feature 524: the message on the heap - the name whole (3,000 bytes cut a long one)
                CSalHeapString buff;
                buff.Printf(LoadStrU8(IDS_SAVECFG_EXPFILEEXISTS), ConfigurationName);
                int ret = SalMessageBox(HWindow, buff.Text(), LoadStrU8(IDS_INFOTITLE),
                                        MB_ICONINFORMATION | MB_OKCANCEL);
                if (ret == IDCANCEL)
                {
                    // navigate the user to the correct directory and focus the configuration file to make it easier
                    CSalMaxPathBuffer pathBuf; // feature 524: as long as ConfigurationName (never on the stack)
                    char* path = pathBuf.Get();
                    char* s = strrchr(ConfigurationName, '\\');
                    if (s != NULL && path != NULL)
                    {
                        memcpy(path, ConfigurationName, s - ConfigurationName);
                        path[s - ConfigurationName] = 0;
                        SendMessage(activePanel->HWindow, WM_USER_FOCUSFILE, (WPARAM)(s + 1), (LPARAM)path);
                    }
                    return 0;
                }
            }
            SaveConfig();
            return 0;
        }

        case CM_EXPORTCONFIG:
        {
            int ret = SalMessageBox(HWindow, LoadStrU8(IDS_PREDCONFIGEXPORT),
                                    LoadStrU8(IDS_QUESTION), MB_YESNOCANCEL | MB_ICONQUESTION);
            if (ret == IDCANCEL)
                return 0;

            if (ret == IDYES)
            {
                SaveConfig();
            }

            // feature 172: a wide dialog - the code-page one turned letters outside the code page
            // into '?' (the export failed) and its start folder had to be code page
            CSalHeapArray<WCHAR, SAL_MAX_PATH_W> fileW; // the picked file, any length
            CSalMaxPathBuffer file;                     // UTF-8 of any name the dialog returns
            if (fileW == NULL || file == NULL)
            {
                TRACE_E(LOW_MEMORY);
                return 0;
            }
            lstrcpyW(fileW, L"config_.reg");

            BOOL clearKeyBeforeImport = TRUE;

            MSGBOXEX_PARAMS params;
            memset(&params, 0, sizeof(params));
            params.HParent = HWindow;
            params.Flags = MSGBOXEX_OK | MSGBOXEX_ICONINFORMATION | MSGBOXEX_SILENT;
            params.Caption = LoadStrU8(IDS_INFOTITLE);
#ifdef TC_PORTABLE
            params.Text = LoadStrU8(IDS_PORTABLE_EXPORTHINT); // feature 428: no config.reg / -C import at start
#else
            params.Text = LoadStrU8(WindowsVistaAndLater ? IDS_CONFIGEXPVISTA : IDS_CONFIGEXPUPTOXP);
#endif
            params.CheckBoxText = LoadStrU8(IDS_CONFIGEXPCLEARKEY);
            params.CheckBoxValue = &clearKeyBeforeImport;
            SalMessageBoxEx(&params);

            char defDirU8[SAL_MODULE_PATH_U8]; // UTF-8 (069 F-P1-24, 170)
            if (WindowsVistaAndLater)
            {
                if (!CreateOurPathInRoamingAPPDATA(defDirU8, _countof(defDirU8)))
                {
#ifdef TC_PORTABLE
                    // feature 428 (test review): a portable folder whose settings\ path does not fit
                    // MAX_PATH - the dialog opens without a start folder instead of nothing happening
                    defDirU8[0] = 0;
#else
                    TRACE_E("CM_EXPORTCONFIG: unexpected situation: unable to get our directory under CSIDL_APPDATA");
                    return 0;
#endif
                }
            }
            else
            {
                if (!SalGetModuleDirU8(HInstance, defDirU8, (int)sizeof(defDirU8)))
                    defDirU8[0] = 0;
            }
            WCHAR* defDirW = SalU8ToWAlloc(defDirU8); // NULL: no start folder (the dialog picks one)
            OPENFILENAMEW ofn;
            memset(&ofn, 0, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = HWindow;
            WCHAR filterW[500];
            lstrcpynW(filterW, LoadStrW(IDS_REGFILTER), _countof(filterW));
            for (WCHAR* f = filterW; *f != 0; f++) // create a double-null-terminated list
                if (*f == L'|')
                    *f = 0;
            ofn.lpstrFilter = filterW;
            ofn.nFilterIndex = 1;
            ofn.lpstrFile = fileW;
            ofn.nMaxFile = fileW.Size();
            ofn.lpstrInitialDir = defDirW;

            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
            ofn.lpstrDefExt = L"reg";

            BOOL chosen = SafeGetSaveFileNameW(&ofn);
            if (defDirW != NULL)
                free(defDirW);
            if (chosen && SalWToU8(fileW, -1, file, file.Size()) != 0)
            {
                if (SalGetFullName(file, NULL, NULL, NULL, NULL, file.Size()))
                {
                    // perform the export; a failure leaves the file as it was (feature 174: it was
                    // deleted - also an older backup the export had not touched)
                    if (ExportConfiguration(HWindow, file, clearKeyBeforeImport))
                    {
                        SalMessageBox(HWindow, LoadStrU8(IDS_CONFIGEXPORTED), LoadStrU8(IDS_INFOTITLE),
                                      MB_OK | MB_ICONINFORMATION);
                    }
                }
            }
            return 0;
        }

        case CM_IMPORTCONFIG:
        {
#ifdef TC_PORTABLE
            // feature 428 (FR-013): Registry Editor would write the user's registry - the portable
            // edition imports the file itself, at its next start
            PortableStore_ImportConfigurationCommand(HWindow);
#else
            SalMessageBox(HWindow, LoadStrU8(IDS_CONFIGHOWTOIMPORT), LoadStrU8(IDS_INFOTITLE),
                          MB_OK | MB_ICONINFORMATION);
#endif
            return 0;
        }

        case CM_IMPORTFROMSALAMANDER: // feature 245
        {
            CfgImpRunWizard(HWindow, FALSE);
            return 0;
        }

        case CM_SHARES:
        {
            CSharesDialog dlg(HWindow);
            if (dlg.Execute() == IDOK)
            {
                // user chose Focus
                const char* path = dlg.GetFocusedPath();
                CSalHeapString newPathBuf; // feature 150: the whole path (lstrcpyn into MAX_PATH cut it)
                if (path != NULL && newPathBuf.Copy(path, 0))
                {
                    char* newPath = newPathBuf.Get();
                    const char* newName;
                    char* p = strrchr(newPath, '\\');
                    if (p != NULL)
                    {
                        p++;
                        *p = 0;
                        newName = path + int(p - newPath);
                    }
                    else
                        newName = "";
                    SendMessage(GetActivePanel()->HWindow, WM_USER_FOCUSFILE, (WPARAM)newName, (LPARAM)newPath);
                }
            }
            break;
        }

        case CM_SKILLLEVEL:
        {
            CSkillLevelDialog dlg(HWindow, &Configuration.SkillLevel);
            if (dlg.Execute() == IDOK)
                MainMenu.SetSkillLevel(CfgSkillLevelToMenu(Configuration.SkillLevel));
            break;
        }

        case CM_THEME_DEFAULT:
        {
            SetThemeMode(THEME_MODE_DEFAULT); // feature 028
            break;
        }

        case CM_THEME_DARK:
        {
            SetThemeMode(THEME_MODE_DARK); // feature 028
            break;
        }

        case CM_CONFIGURATION:
        {
            PostMessage(HWindow, WM_USER_CONFIGURATION, 0, 0); // standard configuration
            break;
        }

        case CM_AUTOCONFIG:
        {
            PostMessage(HWindow, WM_USER_AUTOCONFIG, 0, 0);
            break;
        }

        case CM_LCUSTOMIZEVIEW:
        {
            PostMessage(HWindow, WM_USER_CONFIGURATION, 4, LeftPanel->GetShownViewTemplateIndex());
            return 0;
        }

        case CM_RCUSTOMIZEVIEW:
        {
            PostMessage(HWindow, WM_USER_CONFIGURATION, 4, RightPanel->GetShownViewTemplateIndex());
            return 0;
        }

        case CM_LEFTNAME:
        {
            LeftPanel->ChangeSortType(stName, TRUE);
            return 0;
        }

        case CM_LEFTEXT:
        {
            LeftPanel->ChangeSortType(stExtension, TRUE);
            return 0;
        }

        case CM_LEFTTIME:
        {
            LeftPanel->ChangeSortType(stTime, TRUE);
            return 0;
        }

        case CM_LEFTSIZE:
        {
            LeftPanel->ChangeSortType(stSize, TRUE);
            return 0;
        }

        case CM_LEFTATTR:
        {
            LeftPanel->ChangeSortType(stAttr, TRUE);
            return 0;
        }
            // change sorting in the right panel
        case CM_RIGHTNAME:
        {
            RightPanel->ChangeSortType(stName, TRUE);
            return 0;
        }

        case CM_RIGHTEXT:
        {
            RightPanel->ChangeSortType(stExtension, TRUE);
            return 0;
        }

        case CM_RIGHTTIME:
        {
            RightPanel->ChangeSortType(stTime, TRUE);
            return 0;
        }

        case CM_RIGHTSIZE:
        {
            RightPanel->ChangeSortType(stSize, TRUE);
            return 0;
        }

        case CM_RIGHTATTR:
        {
            RightPanel->ChangeSortType(stAttr, TRUE);
            return 0;
        }
            // change sorting in the current panel
        case CM_ACTIVENAME:
            activePanel->ChangeSortType(stName, TRUE);
            return 0;
        case CM_ACTIVEEXT:
            activePanel->ChangeSortType(stExtension, TRUE);
            return 0;
        case CM_ACTIVETIME:
            activePanel->ChangeSortType(stTime, TRUE);
            return 0;
        case CM_ACTIVESIZE:
            activePanel->ChangeSortType(stSize, TRUE);
            return 0;
        case CM_ACTIVEATTR:
            activePanel->ChangeSortType(stAttr, TRUE);
            return 0;

        case CM_SORTOPTIONS:
        {
            PostMessage(HWindow, WM_USER_CONFIGURATION, 5, 0);
            return 0;
        }

        // toggle Smart Mode (Ctrl+N)
        case CM_ACTIVE_SMARTMODE:
            ToggleSmartColumnMode(activePanel);
            return 0;
        case CM_LEFT_SMARTMODE:
            ToggleSmartColumnMode(LeftPanel);
            return 0;
        case CM_RIGHT_SMARTMODE:
            ToggleSmartColumnMode(RightPanel);
            return 0;

            // change the current drive in the left panel
        case CM_LCHANGEDRIVE:
        {
            if (activePanel != LeftPanel)
            {
                ChangePanel();
                if (GetActivePanel() != LeftPanel)
                    return 0;          // the panel cannot be activated
                UpdateWindow(HWindow); // render the focus before the menu appears
            }
            if (LeftPanel->DirectoryLine != NULL)
                LeftPanel->DirectoryLine->SetDrivePressed(TRUE);
            LeftPanel->ChangeDrive();
            if (LeftPanel->DirectoryLine != NULL)
                LeftPanel->DirectoryLine->SetDrivePressed(FALSE);
            return 0;
        }
            // change of the current drive in the right panel
        case CM_RCHANGEDRIVE:
        {
            if (activePanel != RightPanel)
            {
                ChangePanel();
                if (GetActivePanel() != RightPanel)
                    return 0;          // the panel cannot be activated
                UpdateWindow(HWindow); // render the focus before the menu appears
            }
            if (RightPanel->DirectoryLine != NULL)
                RightPanel->DirectoryLine->SetDrivePressed(TRUE);
            RightPanel->ChangeDrive();
            if (RightPanel->DirectoryLine != NULL)
                RightPanel->DirectoryLine->SetDrivePressed(FALSE);
            return 0;
        }
            // change the file filter
        case CM_LCHANGEFILTER:
        {
            LeftPanel->ChangeFilter();
            return 0;
        }

        case CM_RCHANGEFILTER:
        {
            RightPanel->ChangeFilter();
            return 0;
        }

        case CM_CHANGEFILTER:
            activePanel->ChangeFilter();
            return 0;

        case CM_ACTIVEPARENTDIR:
        {
            activePanel->CtrlPageUpOrBackspace();
            return 0;
        }

        case CM_LPARENTDIR:
        {
            LeftPanel->CtrlPageUpOrBackspace();
            return 0;
        }

        case CM_RPARENTDIR:
        {
            RightPanel->CtrlPageUpOrBackspace();
            return 0;
        }

        case CM_ACTIVEROOTDIR:
        {
            activePanel->GotoRoot();
            return 0;
        }

        case CM_LROOTDIR:
        {
            LeftPanel->GotoRoot();
            return 0;
        }

        case CM_RROOTDIR:
        {
            RightPanel->GotoRoot();
            return 0;
        }
            // enabling/diabling the left panel status line
        case CM_LEFTSTATUS:
        {
            LeftPanel->ToggleStatusLine();
            IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
            return 0;
        }
            // enabling/disabling the right panel status line
        case CM_RIGHTSTATUS:
        {
            RightPanel->ToggleStatusLine();
            IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
            return 0;
        }
            // enabling/disabling the left panel directory line
        case CM_LEFTDIRLINE:
        {
            LeftPanel->ToggleDirectoryLine();
            IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
            return 0;
        }
            // enabling/disabling the right panel directory line
        case CM_RIGHTDIRLINE:
        {
            RightPanel->ToggleDirectoryLine();
            IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
            return 0;
        }

        case CM_LEFTHEADER:
        {
            LeftPanel->ToggleHeaderLine();
            LeftPanel->HeaderLineVisible = !LeftPanel->HeaderLineVisible;
            return 0;
        }

        case CM_RIGHTHEADER:
        {
            RightPanel->ToggleHeaderLine();
            RightPanel->HeaderLineVisible = !RightPanel->HeaderLineVisible;
            return 0;
        }

        case CM_LEFTREFRESH: // refresh the left panel
        {
            LeftPanel->NextFocusName[0] = 0;
            while (SnooperSuspended)
                EndSuspendMode(); // safety catch to resume refreshing
            while (StopRefresh)
                EndStopRefresh(FALSE); // safety catch to resume refreshing
            while (StopIconRepaint)
                EndStopIconRepaint(FALSE); // safety catch to resume refreshing
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t1 = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));
            SendMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
            RebuildDriveBarsIfNeeded(FALSE, 0, 0, FALSE, 0); // maybe the user refreshed to update the drives list?
            return 0;
        }

        case CM_RIGHTREFRESH: // refresh the right panel
        {
            RightPanel->NextFocusName[0] = 0;
            while (SnooperSuspended)
                EndSuspendMode(); // safety catch to resume refreshing
            while (StopRefresh)
                EndStopRefresh(FALSE); // safety catch to resume refreshing
            while (StopIconRepaint)
                EndStopIconRepaint(FALSE); // safety catch to resume refreshing
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t1 = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));
            SendMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
            RebuildDriveBarsIfNeeded(FALSE, 0, 0, FALSE, 0); // maybe the user refreshed to update the drives list?
            return 0;
        }

        case CM_ACTIVEREFRESH: // refresh the right panel
        {
            activePanel->NextFocusName[0] = 0;
            while (SnooperSuspended)
                EndSuspendMode(); // safety catch to resume refreshing
            while (StopRefresh)
                EndStopRefresh(FALSE); // safety catch to resume refreshing
            while (StopIconRepaint)
                EndStopIconRepaint(FALSE); // safety catch to resume refreshing
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t1 = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));
            SendMessage(activePanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
            RebuildDriveBarsIfNeeded(FALSE, 0, 0, FALSE, 0); // maybe the user refreshed to update the drives list?
            return 0;
        }

        case CM_ACTIVEFORWARD:
        {
            activePanel->PathHistory->Execute(1, TRUE, activePanel);
            return 0;
        }

        case CM_ACTIVEBACK:
        {
            activePanel->PathHistory->Execute(2, FALSE, activePanel);
            return 0;
        }

        case CM_LFORWARD:
        {
            LeftPanel->PathHistory->Execute(1, TRUE, LeftPanel);
            return 0;
        }

        case CM_LBACK:
        {
            LeftPanel->PathHistory->Execute(2, FALSE, LeftPanel);
            return 0;
        }

        case CM_RFORWARD:
        {
            RightPanel->PathHistory->Execute(1, TRUE, RightPanel);
            return 0;
        }

        case CM_RBACK:
        {
            RightPanel->PathHistory->Execute(2, FALSE, RightPanel);
            return 0;
        }

        case CM_REFRESHASSOC: // reload associations from the Registry
        {
            OnAssociationsChangedNotification(TRUE);
            return 0;
        }

        case CM_EMAILFILES: // emailing files and directories
        {
            if (!EnablerFilesOnDisk)
                return 0;
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->StoreSelection(); // save selection for Restore Selection command

            // if no item is selected, select the focused one and store its name
            CSalHeapString temporarySelected; // feature 163: the whole name (a cut one stayed selected)
            activePanel->SelectFocusedItemAndGetName(temporarySelected);

            activePanel->EmailFiles();

            // if we selected an item, deselect it again
            activePanel->UnselectItemWithName(temporarySelected.Text());

            return 0;
        }

        case CM_COPYFILES: // copy files and directories
            if (!EnablerFilesCopy)
                return 0;
        case CM_MOVEFILES: // move/rename files and directories
            if (LOWORD(wParam) == CM_MOVEFILES && !EnablerFilesMove)
                return 0;
        case CM_DELETEFILES: // delete files and directories
            if (LOWORD(wParam) == CM_DELETEFILES && !EnablerFilesDelete)
                return 0;
        case CM_OCCUPIEDSPACE: // calculate occupied disk space
            if (LOWORD(wParam) == CM_OCCUPIEDSPACE && !EnablerOccupiedSpace)
                return 0;
        case CM_CHANGECASE: // change case in names
        {
            if (LOWORD(wParam) == CM_CHANGECASE && !EnablerFilesOnDisk)
                return 0;
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->StoreSelection(); // save selection for Restore Selection command

            // if no item is selected, select the focused one and store its name
            CSalHeapString temporarySelected; // feature 163: the whole name (a cut one stayed selected)
            activePanel->SelectFocusedItemAndGetName(temporarySelected);

            if (activePanel->Is(ptDisk)) // source is disk - all operations go here
            {
                CActionType type;
                switch (LOWORD(wParam))
                {
                case CM_COPYFILES:
                    type = atCopy;
                    break;
                case CM_MOVEFILES:
                    type = atMove;
                    break;
                case CM_DELETEFILES:
                    type = atDelete;
                    break;
                case CM_OCCUPIEDSPACE:
                    type = atCountSize;
                    break;
                case CM_CHANGECASE:
                    type = atChangeCase;
                    break;
                }

                // perform the action
                activePanel->FilesAction(type, GetNonActivePanel());
            }
            else
            {
                if (activePanel->Is(ptZIPArchive)) // source is an archive - all operations go here
                {
                    BOOL archMaybeUpdated;
                    activePanel->OfferArchiveUpdateIfNeeded(HWindow, IDS_ARCHIVECLOSEEDIT2, &archMaybeUpdated);
                    if (!archMaybeUpdated)
                    {
                        switch (LOWORD(wParam))
                        {
                        case CM_OCCUPIEDSPACE:
                            activePanel->CalculateOccupiedZIPSpace();
                            break;
                        case CM_COPYFILES:
                            activePanel->UnpackZIPArchive(GetNonActivePanel());
                            break;
                        case CM_DELETEFILES:
                            activePanel->DeleteFromZIPArchive();
                            break;
                        }
                    }
                }
                else
                {
                    if (activePanel->Is(ptPluginFS)) // source is a FS - all operations go here
                    {
                        CPluginFSActionType type;
                        switch (LOWORD(wParam))
                        {
                        case CM_COPYFILES:
                            type = fsatCopy;
                            break;
                        case CM_MOVEFILES:
                            type = fsatMove;
                            break;
                        case CM_DELETEFILES:
                            type = fsatDelete;
                            break;
                        case CM_OCCUPIEDSPACE:
                            type = fsatCountSize;
                            break;
                        }
                        activePanel->PluginFSFilesAction(type);
                    }
                }
            }

            // if we selected an item temporarily, deselect it again
            activePanel->UnselectItemWithName(temporarySelected.Text());

            return 0;
        }

        case CM_MENU:
        {
            MenuBar->EnterMenu();
            return 0;
        }

        case CM_DIRMENU:
        {
            ShellAction(activePanel, saContextMenu, FALSE, FALSE);
            return 0;
        }

        case CM_CONTEXTMENU:
        { // panel type checks are done later in ShellAction
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->StoreSelection(); // save selection for Restore Selection command
            ShellAction(activePanel, saContextMenu, TRUE, FALSE);
            return 0;
        }

        case CM_CALCDIRSIZES:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->CalculateDirSizes();
            return 0;
        }

        case CM_RENAMEFILE:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->RenameFile();
            return 0;
        }

        case CM_QUICKRENAMEINPLACE: // feature 346: Shift+F6, Files > Rename in Place
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->QuickRenameOnIndex(activePanel->GetCaretIndex());
            return 0;
        }

        case CM_CHANGEATTR:
        {
            if (EnablerChangeAttrs)
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->ChangeAttr();
            }
            return 0;
        }

        case CM_CONVERTFILES:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command

                // if no item is selected, choose the one under the focus and store its name
                CSalHeapString temporarySelected; // feature 163: the whole name (a cut one stayed selected)
                activePanel->SelectFocusedItemAndGetName(temporarySelected);

                activePanel->Convert();

                // if we selected an item temporarily, deselect it again
                activePanel->UnselectItemWithName(temporarySelected.Text());
            }
            return 0;
        }

        case CM_COMPRESS:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->ChangeAttr(TRUE, TRUE);
            }
            return 0;
        }

        case CM_UNCOMPRESS:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->ChangeAttr(TRUE, FALSE);
            }
            return 0;
        }

        case CM_ENCRYPT:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->ChangeAttr(FALSE, FALSE, TRUE, TRUE);
            }
            return 0;
        }

        case CM_DECRYPT:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->ChangeAttr(FALSE, FALSE, TRUE, FALSE);
            }
            return 0;
        }

        case CM_PACK:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->Pack(GetNonActivePanel());
            }
            return 0;
        }

        case CM_UNPACK:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->Unpack(GetNonActivePanel());
            }
            return 0;
        }

        case CM_AFOCUSSHORTCUT:
        {
            if (EnablerFileOrDirLinkOnDisk) // enabler for activePanel
            {
                //            activePanel->UserWorkedOnThisPath = TRUE; // it's just navigation, don't mark the path dirty
                activePanel->FocusShortcutTarget(activePanel);
            }
            return 0;
        }

        case CM_PROPERTIES:
        {
            if (EnablerShowProperties)
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                ShellAction(activePanel, saProperties, TRUE, FALSE);
            }
            return 0;
        }

        case CM_OPEN:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->CtrlPageDnOrEnter(VK_RETURN);
            return 0;
        }

        case CM_VIEW:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->ViewFile(NULL, FALSE, 0xFFFFFFFF, activePanel->Is(ptDisk) ? activePanel->EnumFileNamesSourceUID : -1, -1);
            return 0;
        }

        case CM_ALTVIEW:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->ViewFile(NULL, TRUE, 0xFFFFFFFF, activePanel->Is(ptDisk) ? activePanel->EnumFileNamesSourceUID : -1, -1);
            return 0;
        }

        case CM_VIEW_WITH:
        {
            POINT menuPos;
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->GetContextMenuPos(&menuPos);
            activePanel->ViewFileWith(NULL, HWindow, &menuPos, NULL,
                                      activePanel->Is(ptDisk) ? activePanel->EnumFileNamesSourceUID : -1, -1);
            return 0;
        }

        case CM_EDIT:
        {
            if (EnablerFileOnDiskOrArchive)
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                if (activePanel->Is(ptZIPArchive))
                {
                    int index = activePanel->GetCaretIndex();
                    if (index >= activePanel->Dirs->Count &&
                        index < activePanel->Dirs->Count + activePanel->Files->Count)
                    {
                        activePanel->ExecuteFromArchive(index, TRUE);
                    }
                }
                else
                    activePanel->EditFile(NULL);
            }
            return 0;
        }

        case CM_EDITNEW:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->EditNewFile();
            }
            return 0;
        }

        case CM_EDIT_WITH:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            POINT menuPos;
            activePanel->GetContextMenuPos(&menuPos);
            if (activePanel->Is(ptDisk))
            {
                activePanel->EditFileWith(NULL, HWindow, &menuPos);
            }
            else
            {
                if (activePanel->Is(ptZIPArchive))
                {
                    int index = activePanel->GetCaretIndex();
                    if (index >= activePanel->Dirs->Count &&
                        index < activePanel->Dirs->Count + activePanel->Files->Count)
                    {
                        activePanel->ExecuteFromArchive(index, TRUE, HWindow, &menuPos);
                    }
                }
            }
            return 0;
        }

        case CM_FINDFILE:
        {
            if (activePanel->Is(ptDisk)) // does Find relate to the current path? (archives and FS not yet)
            {
                activePanel->UserWorkedOnThisPath = TRUE;
            }

            activePanel->FindFile();
            return 0;
        }

        case CM_DRIVEINFO:
        {
            activePanel->DriveInfo();
            return 0;
        }

        case CM_CREATEDIR:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->CreateDir(GetNonActivePanel());
            return 0;
        }

        case CM_ACTIVE_NEWTAB: // feature 078: the 21 tab commands (active / left / right x 7)
        case CM_LEFT_NEWTAB:
        case CM_RIGHT_NEWTAB:
        case CM_ACTIVE_CLOSETAB:
        case CM_LEFT_CLOSETAB:
        case CM_RIGHT_CLOSETAB:
        case CM_ACTIVE_NEXTTAB:
        case CM_LEFT_NEXTTAB:
        case CM_RIGHT_NEXTTAB:
        case CM_ACTIVE_PREVTAB:
        case CM_LEFT_PREVTAB:
        case CM_RIGHT_PREVTAB:
        case CM_ACTIVE_DUPTAB:
        case CM_LEFT_DUPTAB:
        case CM_RIGHT_DUPTAB:
        case CM_ACTIVE_CLOSEOTHERTABS:
        case CM_LEFT_CLOSEOTHERTABS:
        case CM_RIGHT_CLOSEOTHERTABS:
        case CM_ACTIVE_CLOSETABSRIGHT:
        case CM_LEFT_CLOSETABSRIGHT:
        case CM_RIGHT_CLOSETABSRIGHT:
        case CM_ACTIVE_REOPENTAB: // feature 312
        case CM_LEFT_REOPENTAB:
        case CM_RIGHT_REOPENTAB:
        case CM_LEFT_MOVETABTOOTHER: // feature 404
        case CM_RIGHT_MOVETABTOOTHER:
        case CM_LEFT_NEWTABASOTHER:
        case CM_RIGHT_NEWTABASOTHER:
        {
            HandleTabCommand(LOWORD(wParam));
            return 0;
        }

        case CM_TOGGLEPANELTABS: // feature 312: Options > Show > Tabs, the toolbar context menu
        {
            TogglePanelTabs();
            return 0;
        }

        case CM_ACTIVE_CHANGEDIR:
        {
            activePanel->ChangeDir();
            return 0;
        }

        case CM_LEFT_CHANGEDIR:
        {
            LeftPanel->ChangeDir();
            return 0;
        }

        case CM_RIGHT_CHANGEDIR:
        {
            RightPanel->ChangeDir();
            return 0;
        }

        case CM_ACTIVE_AS_OTHER:
        {
            activePanel->ChangePathToOtherPanelPath();
            return 0;
        }

        case CM_LEFT_AS_OTHER:
        {
            LeftPanel->ChangePathToOtherPanelPath();
            return 0;
        }

        case CM_RIGHT_AS_OTHER:
        {
            RightPanel->ChangePathToOtherPanelPath();
            return 0;
        }

        case CM_ACTIVESELECTALL:
        {
            activePanel->SelectUnselect(TRUE, TRUE, FALSE);
            return 0;
        }

        case CM_ACTIVEUNSELECTALL:
        {
            activePanel->SelectUnselect(TRUE, FALSE, FALSE);
            return 0;
        }

        case CM_ACTIVESELECT:
        {
            activePanel->SelectUnselect(FALSE, TRUE, TRUE);
            return 0;
        }

        case CM_ACTIVEUNSELECT:
        {
            activePanel->SelectUnselect(FALSE, FALSE, TRUE);
            return 0;
        }

        case CM_ACTIVEINVERTSEL:
        {
            activePanel->InvertSelection(FALSE);
            return 0;
        }

        case CM_ACTIVEINVERTSELALL:
        {
            activePanel->InvertSelection(TRUE);
            return 0;
        }

        case CM_RESELECT:
        {
            activePanel->Reselect();
            return 0;
        }

        case CM_SELECTBYFOCUSEDNAME:
        {
            activePanel->SelectUnselectByFocusedItem(TRUE, TRUE);
            return 0;
        }

        case CM_UNSELECTBYFOCUSEDNAME:
        {
            activePanel->SelectUnselectByFocusedItem(FALSE, TRUE);
            return 0;
        }

        case CM_SELECTBYFOCUSEDEXT:
        {
            activePanel->SelectUnselectByFocusedItem(TRUE, FALSE);
            return 0;
        }

        case CM_UNSELECTBYFOCUSEDEXT:
        {
            activePanel->SelectUnselectByFocusedItem(FALSE, FALSE);
            return 0;
        }

        case CM_HIDE_SELECTED_NAMES:
        {
            activePanel->ShowHideNames(1); // hide selected
            return 0;
        }

        case CM_HIDE_UNSELECTED_NAMES:
        {
            activePanel->ShowHideNames(2); // hide unselected
            return 0;
        }

        case CM_SHOW_ALL_NAME:
        {
            activePanel->ShowHideNames(0); // show all
            return 0;
        }

        case CM_STORESEL:
        {
            activePanel->StoreGlobalSelection();
            return 0;
        }

        case CM_RESTORESEL:
        {
            activePanel->RestoreGlobalSelection();
            return 0;
        }

        case CM_GOTO_PREV_SEL:
        case CM_GOTO_NEXT_SEL:
        {
            activePanel->GotoSelectedItem(LOWORD(wParam) == CM_GOTO_NEXT_SEL);
            return 0;
        }

        case CM_COMPAREDIRS:
        {
            // feature 454 (FR-036): not while a panel shows a tree (a tree row's Name is a relative
            // path, the comparison marks items of one listing per panel); the menu and the toolbar
            // disable it (EnablerCompareDirs), a hot key or a plug-in may still post it
            if (LeftPanel->IsTreeActive() || RightPanel->IsTreeActive())
            {
                MessageBeep(MB_ICONEXCLAMATION);
                return 0;
            }
            // currently we support only ptDisk<->ptDisk, ptDisk<->ptZIPArchive and ptZIPArchive<->ptZIPArchive
            //if (LeftPanel->Is(ptPluginFS) || RightPanel->Is(ptPluginFS))
            //{
            //  SalMessageBox(HWindow, LoadStr(IDS_COMPARE_FS), LoadStr(IDS_COMPAREDIRSTITLE), MB_OK | MB_ICONINFORMATION);
            //  return 0;
            //}

            // if both panels point to the same path, exit
            CSalMaxPathBuffer leftPath;
            CSalMaxPathBuffer rightPath;
            if (leftPath == NULL || rightPath == NULL)
            {
                TRACE_E(LOW_MEMORY);
                return 0;
            }
            // feature 097: two locations that were cut are not "the same path" because their starts are
            BOOL leftWhole = LeftPanel->GetGeneralPath(leftPath, leftPath.Size());
            BOOL rightWhole = RightPanel->GetGeneralPath(rightPath, rightPath.Size());
            if (leftWhole && rightWhole && strcmp(leftPath, rightPath) == 0) // case sensitive; if this condition fails, it's fine
            {
                SalMessageBox(HWindow, LoadStrU8(IDS_COMPARE_SAMEPATH), LoadStrU8(IDS_COMPAREDIRSTITLE), MB_OK | MB_ICONINFORMATION);
                return 0;
            }

            BOOL enableByDateAndTime = (LeftPanel->ValidFileData & (VALID_DATA_DATE | VALID_DATA_PL_DATE)) &&
                                       (RightPanel->ValidFileData & (VALID_DATA_DATE | VALID_DATA_PL_DATE));
            BOOL enableBySize = (LeftPanel->ValidFileData & (VALID_DATA_SIZE | VALID_DATA_PL_SIZE)) &&
                                (RightPanel->ValidFileData & (VALID_DATA_SIZE | VALID_DATA_PL_SIZE));
            BOOL enableByAttrs = (LeftPanel->ValidFileData & VALID_DATA_ATTRIBUTES) &&
                                 (RightPanel->ValidFileData & VALID_DATA_ATTRIBUTES);
            BOOL enableByContent = LeftPanel->Is(ptDisk) && RightPanel->Is(ptDisk);
            BOOL enableSubdirs = !LeftPanel->Is(ptPluginFS) && !RightPanel->Is(ptPluginFS);
            BOOL enableCompAttrsOfSubdirs = enableSubdirs && enableByAttrs;
            CCompareDirsDialog dlg(HWindow, enableByDateAndTime, enableBySize, enableByAttrs,
                                   enableByContent, enableSubdirs, enableCompAttrsOfSubdirs,
                                   LeftPanel, RightPanel);
            if (dlg.Execute() == IDOK)
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                DWORD flags = 0;
                if (enableByDateAndTime && Configuration.CompareByTime)
                    flags |= COMPARE_DIRECTORIES_BYTIME;
                if (enableBySize && Configuration.CompareBySize)
                    flags |= COMPARE_DIRECTORIES_BYSIZE;
                if (enableByContent && Configuration.CompareByContent)
                    flags |= COMPARE_DIRECTORIES_BYCONTENT;
                if (enableByAttrs && Configuration.CompareByAttr)
                    flags |= COMPARE_DIRECTORIES_BYATTR;
                if (enableSubdirs && Configuration.CompareSubdirs)
                    flags |= COMPARE_DIRECTORIES_SUBDIRS;
                else
                {
                    if (Configuration.CompareOnePanelDirs)
                    {
                        flags |= COMPARE_DIRECTORIES_ONEPANELDIRS;
                        Configuration.CompareSubdirs = FALSE; // handles case when CompareSubdirs is enabled and a compare is run for FS and the user toggles CompareOnePanelDirs - without this line, on the next open of the disk dialog, CompareSubdirs would take precedence over CompareOnePanelDirs, which isn’t quite right...
                    }
                }
                if (enableCompAttrsOfSubdirs && Configuration.CompareSubdirsAttr)
                    flags |= COMPARE_DIRECTORIES_SUBDIRS_ATTR;
                if (Configuration.CompareIgnoreFiles)
                    flags |= COMPARE_DIRECTORIES_IGNFILENAMES;
                if ((enableSubdirs && Configuration.CompareSubdirs || Configuration.CompareOnePanelDirs) &&
                    Configuration.CompareIgnoreDirs)
                    flags |= COMPARE_DIRECTORIES_IGNDIRNAMES;
                CompareDirectories(flags);
            }
            return 0;
        }

        case CM_EXIT:
        {
            PostMessage(HWindow, WM_USER_CLOSE_MAINWND, 0, 0);
            return 0;
        }

        case CM_CONNECTNET:
        {
            activePanel->ConnectNet(FALSE);
            return 0;
        }

        case CM_DISCONNECTNET:
        {
            activePanel->DisconnectNet();
            return 0;
        }

        case CM_FILEHISTORY:
        {
            if (!FileHistory->HasItem())
                return 0;
            MainWindow->CancelPanelsUI(); // cancel QuickSearch and QuickEdit

            BeginStopRefresh(); // snooper takes a break

            RECT r;
            GetWindowRect(HWindow, &r);
            int x = r.left + (r.right - r.left) / 2;
            int y = r.top + (r.bottom - r.top) / 2;

            CMenuPopup menu;
            FileHistory->FillPopupMenu(&menu);
            DWORD cmd = menu.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_CENTERALIGN | MENU_TRACK_VCENTERALIGN,
                                   x, y, HWindow, NULL);
            if (cmd != 0)
                FileHistory->Execute(cmd);

            EndStopRefresh(); // snooper starts again now

            return 0;
        }

        case CM_DIRHISTORY:
        {
            activePanel->OpenDirHistory();
            return 0;
        }

        case CM_USERMENU:
        {
            if (activePanel->Is(ptDisk))
            {
                BeginStopRefresh(); // no refreshes needed

                MainWindow->CancelPanelsUI(); // cancel QuickSearch and QuickEdit

                UserMenuIconBkgndReader.BeginUserMenuIconsInUse();
                CMenuPopup menu;
                FillUserMenu(&menu);
                POINT p;
                activePanel->GetContextMenuPos(&p);
                // another lock/unlock cycle (BeginUserMenuIconsInUse + EndUserMenuIconsInUse) will occur
                // in WM_USER_ENTERMENULOOP + WM_USER_LEAVEMENULOOP, but it is nested and lightweight,
                // so we ignore it and do not fight it
                menu.Track(0, p.x, p.y, HWindow, NULL);
                UserMenuIconBkgndReader.EndUserMenuIconsInUse();

                EndStopRefresh();
            }
            return 0;
        }

        case CM_OPENHOTPATHS:
        {
            BeginStopRefresh(); // no refreshes needed

            MainWindow->CancelPanelsUI(); // cancel QuickSearch and QuickEdit

            RECT r;
            GetWindowRect(GetActivePanelHWND(), &r);
            int dirHeight = GetDirectoryLineHeight();

            CMenuPopup menu;
            HotPaths.FillHotPathsMenu(&menu, CM_ACTIVEHOTPATH_MIN);
            menu.Track(0, r.left, r.top + dirHeight, HWindow, NULL);

            EndStopRefresh();
            return 0;
        }

        case CM_CUSTOMIZE_HOTPATHS:
        {
            PostMessage(HWindow, WM_USER_CONFIGURATION, 1, -1);
            return 0;
        }

        case CM_CUSTOMIZE_USERMENU:
        {
            PostMessage(HWindow, WM_USER_CONFIGURATION, 2, 0);
            return 0;
        }

        case CM_EDITLINE:
        {
            if (SystemPolicies.GetNoRun())
            {
                MSGBOXEX_PARAMS params;
                memset(&params, 0, sizeof(params));
                params.HParent = HWindow;
                params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;
                params.Caption = LoadStrU8(IDS_POLICIESRESTRICTION_TITLE);
                params.Text = LoadStrU8(IDS_POLICIESRESTRICTION);
                params.ContextHelpId = IDH_GROUPPOLICY;
                params.HelpCallback = MessageBoxHelpCallback;
                SalMessageBoxEx(&params);
                return 0;
            }
            if (EditWindow->HWindow != NULL)
            {
                if (EditWindow->IsEnabled())
                    SetFocus(EditWindow->HWindow);
            }
            else
            {
                if (EditPermanentVisible || EditWindow->IsEnabled()) // there may be an archive in the panel
                    ShowCommandLine();
            }
            return 0;
        }

        case CM_TOGGLEEDITLINE:
        {
            if (SystemPolicies.GetNoRun())
            {
                MSGBOXEX_PARAMS params;
                memset(&params, 0, sizeof(params));
                params.HParent = HWindow;
                params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;
                params.Caption = LoadStrU8(IDS_POLICIESRESTRICTION_TITLE);
                params.Text = LoadStrU8(IDS_POLICIESRESTRICTION);
                params.ContextHelpId = IDH_GROUPPOLICY;
                params.HelpCallback = MessageBoxHelpCallback;
                SalMessageBoxEx(&params);
                return 0;
            }
            EditPermanentVisible = !EditPermanentVisible;
            if (EditWindow->HWindow != NULL && !EditPermanentVisible)
                HideCommandLine();
            else if (EditWindow->HWindow == NULL)
            {
                if (EditPermanentVisible)
                {
                    ShowCommandLine();
                    if (lParam == 0)
                        SetFocus(EditWindow->HWindow);
                }
            }
            return 0;
        }

        case CM_TOGGLETOPTOOLBAR:
        {
            ToggleTopToolBar();
            //          LayoutWindows();
            break;
        }

        case CM_TOGGLEPLUGINSBAR:
        {
            TogglePluginsBar();
            break;
        }

        case CM_TOGGLEMIDDLETOOLBAR:
        {
            ToggleMiddleToolBar();
            InvalidateRect(HWindow, NULL, FALSE);
            LayoutWindows();
            break;
        }

        case CM_TOGGLEUSERMENUTOOLBAR:
        {
            ToggleUserMenuToolBar();
            IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
                                      //          LayoutWindows();
            break;
        }

        case CM_TOGGLEHOTPATHSBAR:
        {
            ToggleHotPathsBar();
            IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
                                      //          LayoutWindows();
            break;
        }

        case CM_TOGGLEDRIVEBAR:
        case CM_TOGGLEDRIVEBAR2:
        {
            ToggleDriveBar(LOWORD(wParam) == CM_TOGGLEDRIVEBAR2);
            //          LayoutWindows();
            break;
        }

        case CM_TOGGLEBOTTOMTOOLBAR:
        {
            ToggleBottomToolBar();
            IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
            LayoutWindows();
            break;
        }

        case CM_TOGGLE_UMLABELS:
        {
            UMToolBar->ToggleLabels();
            break;
        }

            //        case CM_TOGGLE_HPLABELS:
            //        {
            //          HPToolBar->ToggleLabels();
            //          break;
            //        }

        case CM_TOGGLE_GRIPS:
        {
            ToggleToolBarGrips();
            break;
        }

        case CM_CUSTOMIZETOP:
        {
            if (TopToolBar->HWindow == NULL)
            {
                ToggleTopToolBar();
                IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
                LayoutWindows();
            }
            TopToolBar->Customize();
            break;
        }

        case CM_CUSTOMIZEPLUGINS:
        {
            if (PluginsBar->HWindow == NULL)
            {
                TogglePluginsBar();
                LayoutWindows();
            }
            // let the Plugins Manager open
            PostMessage(MainWindow->HWindow, WM_COMMAND, CM_PLUGINS, 0);
            break;
        }

        case CM_CUSTOMIZEMIDDLE:
        {
            if (MiddleToolBar->HWindow == NULL)
            {
                ToggleMiddleToolBar();
                IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
                LayoutWindows();
            }
            MiddleToolBar->Customize();
            break;
        }

        case CM_CUSTOMIZEUM:
        {
            if (UMToolBar->HWindow == NULL)
            {
                ToggleUserMenuToolBar();
                IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
                LayoutWindows();
            }
            // expand the UserMenu page and edit the item at the given index
            PostMessage(HWindow, WM_USER_CONFIGURATION, 2, 0);
            break;
        }

        case CM_CUSTOMIZEHP:
        {
            if (HPToolBar->HWindow == NULL)
            {
                ToggleHotPathsBar();
                IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
                LayoutWindows();
            }
            // let the HotPaths page expand
            PostMessage(HWindow, WM_USER_CONFIGURATION, 1, -1);
            break;
        }

        case CM_CUSTOMIZELEFT:
        {
            if (LeftPanel->DirectoryLine->HWindow == NULL)
                LeftPanel->ToggleDirectoryLine();
            if (LeftPanel->DirectoryLine->ToolBar != NULL)
                LeftPanel->DirectoryLine->ToolBar->Customize();
            break;
        }

        case CM_CUSTOMIZERIGHT:
        {
            if (RightPanel->DirectoryLine->HWindow == NULL)
                RightPanel->ToggleDirectoryLine();
            if (RightPanel->DirectoryLine->ToolBar != NULL)
                RightPanel->DirectoryLine->ToolBar->Customize();
            break;
        }

        case CM_DOSSHELL:
        {
            // feature 071: the program is a user setting (Configuration > Command
            // Shell); the launch moved to cmdshell.cpp
            OpenCommandShell(activePanel);
            return 0;
        }

        case CM_FILELIST:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            activePanel->StoreSelection(); // save selection for Restore Selection command
            MakeFileList();
            return 0;
        }

        case CM_OPENACTUALFOLDER:
        {
            activePanel->OpenActiveFolder();
            return 0;
        }

        case CM_SWAPPANELS:
        {
            // swap panels
            CFilesWindow* swap = LeftPanel;
            LeftPanel = RightPanel;
            RightPanel = swap;
            // swap toolbar records
            char buff[1024];
            lstrcpy(buff, Configuration.LeftToolBar);
            lstrcpy(Configuration.LeftToolBar, Configuration.RightToolBar);
            lstrcpy(Configuration.RightToolBar, buff);
            // set panel variables and load the toolbars
            LeftPanel->DirectoryLine->SetLeftPanel(TRUE);
            RightPanel->DirectoryLine->SetLeftPanel(FALSE);
            // the icon must be changed in the image list
            LeftPanel->UpdateDriveIcon(FALSE);
            RightPanel->UpdateDriveIcon(FALSE);

            // if the active panel was ZOOMed, after Ctrl+U, the minimized panel would remain active
            if (GetActivePanel() == LeftPanel && IsPanelZoomed(FALSE) ||
                GetActivePanel() == RightPanel && IsPanelZoomed(TRUE))
            {
                // so activate the visible one
                ChangePanel(TRUE);
            }

            LockWindowUpdate(HWindow);
            LayoutWindows();
            LockWindowUpdate(NULL);

            // reload columns again (column widths are not swapped)
            LeftPanel->SelectViewTemplate(LeftPanel->GetViewTemplateIndex(), TRUE, FALSE);
            RightPanel->SelectViewTemplate(RightPanel->GetViewTemplateIndex(), TRUE, FALSE);

            // distribute this news among plugins as well
            Plugins.Event(PLUGINEVENT_PANELSSWAPPED, 0);

            return 0;
        }

        case CM_OPENRECYCLEBIN:
        {
            OpenSpecFolder(HWindow, CSIDL_BITBUCKET);
            return 0;
        }

        case CM_OPENCONROLPANEL:
        {
            OpenSpecFolder(HWindow, CSIDL_CONTROLS);
            return 0;
        }

        case CM_OPENDESKTOP:
        {
            OpenSpecFolder(HWindow, CSIDL_DESKTOP);
            return 0;
        }

        case CM_OPENMYCOMP:
        {
            OpenSpecFolder(HWindow, CSIDL_DRIVES);
            return 0;
        }

        case CM_OPENFONTS:
        {
            OpenSpecFolder(HWindow, CSIDL_FONTS);
            return 0;
        }

        case CM_OPENNETNEIGHBOR:
        {
            OpenSpecFolder(HWindow, CSIDL_NETWORK);
            return 0;
        }

        case CM_OPENPRINTERS:
        {
            OpenSpecFolder(HWindow, CSIDL_PRINTERS);
            return 0;
        }

        case CM_OPENDESKTOPDIR:
        {
            OpenSpecFolder(HWindow, CSIDL_DESKTOPDIRECTORY);
            return 0;
        }

        case CM_OPENPERSONAL:
        {
            OpenSpecFolder(HWindow, CSIDL_PERSONAL);
            return 0;
        }

        case CM_OPENPROGRAMS:
        {
            OpenSpecFolder(HWindow, CSIDL_PROGRAMS);
            return 0;
        }

        case CM_OPENRECENT:
        {
            OpenSpecFolder(HWindow, CSIDL_RECENT);
            return 0;
        }

        case CM_OPENSENDTO:
        {
            OpenSpecFolder(HWindow, CSIDL_SENDTO);
            return 0;
        }

        case CM_OPENSTARTMENU:
        {
            OpenSpecFolder(HWindow, CSIDL_STARTMENU);
            return 0;
        }

        case CM_OPENSTARTUP:
        {
            OpenSpecFolder(HWindow, CSIDL_STARTUP);
            return 0;
        }

        case CM_OPENTEMPLATES:
        {
            OpenSpecFolder(HWindow, CSIDL_TEMPLATES);
            return 0;
        }

        case CM_CLIPCOPY:
        {
            if (activePanel->Is(ptDisk) || activePanel->Is(ptZIPArchive))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->ClipboardCopy();
            }
            return 0;
        }

        case CM_CLIPCUT:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                activePanel->ClipboardCut();
            }
            return 0;
        }

        case CM_CLIPPASTE:
        {
            activePanel->UserWorkedOnThisPath = TRUE;
            if (!activePanel->Is(ptDisk) || !activePanel->ClipboardPaste()) // attempt to paste files to disk
            {
                if (!activePanel->Is(ptZIPArchive) && !activePanel->Is(ptPluginFS) ||
                    !activePanel->ClipboardPasteToArcOrFS(FALSE, NULL)) // attempt to paste files into an archive or the file system
                {
                    activePanel->ClipboardPastePath(); // or change the current path
                }
            }
            return 0;
        }

        case CM_CLIPPASTELINKS:
        {
            if (activePanel->Is(ptDisk))
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->ClipboardPasteLinks();
            }
            return 0;
        }

        case CM_TOGGLEELASTICSMART:
        {
            ToggleSmartColumnMode(activePanel);
            return 0;
        }

        case CM_ACTIVE_TREESETROOT: // feature 454 (FR-019): Set as Tree Root on the focused folder row
        case CM_LEFT_TREESETROOT:
        case CM_RIGHT_TREESETROOT:
        {
            CFilesWindow* p = LOWORD(wParam) == CM_LEFT_TREESETROOT ? LeftPanel : LOWORD(wParam) == CM_RIGHT_TREESETROOT ? RightPanel : GetActivePanel();
            int caret = p->GetCaretIndex();
            if (!p->IsTreeActive() || caret < 0 || caret >= p->Dirs->Count || strcmp(p->Dirs->At(caret).Name, "..") == 0 ||
                !p->TreeSetRootAt(caret))
            {
                MessageBeep(0);
            }
            return 0;
        }

        case CM_TREE_SHOWEXCLUDED: // feature 454 (FR-040): the tree's exclusion masks off / on
        {
            Configuration.TreeShowExcluded = !Configuration.TreeShowExcluded;
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t1 = MyTimeCounter++;
            int t2 = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));
            if (LeftPanel->IsTreeActive())
                SendMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
            if (RightPanel->IsTreeActive())
                SendMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);
            return 0;
        }

        case CM_TOGGLEHIDDENFILES:
        {
            Configuration.NotHiddenSystemFiles = !Configuration.NotHiddenSystemFiles;
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t1 = MyTimeCounter++;
            int t2 = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));
            SendMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
            SendMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);

            // distribute this news among plug-ins as well
            Plugins.Event(PLUGINEVENT_CONFIGURATIONCHANGED, 0);
            return 0;
        }

        case CM_SEC_PERMISSIONS:
        {
            if (EnablerPermissions)
            {
                activePanel->UserWorkedOnThisPath = TRUE;
                activePanel->StoreSelection(); // save selection for Restore Selection command
                ShellAction(activePanel, saPermissions, TRUE, FALSE);
            }
            return 0;
        }

        case CM_ACTIVEZOOMPANEL:
        case CM_LEFTZOOMPANEL:
        case CM_RIGHTZOOMPANEL:
        {
            if (IsPanelZoomed(TRUE) || IsPanelZoomed(FALSE))
            {
                SplitPosition = BeforeZoomSplitPosition;
                // better protect ourselves against a bad value in BeforeZoomSplitPosition
                if (IsPanelZoomed(TRUE) || IsPanelZoomed(FALSE))
                    SplitPosition = 0.5;
            }
            else
            {
                BeforeZoomSplitPosition = SplitPosition;
                if (LOWORD(wParam) == CM_ACTIVEZOOMPANEL)
                {
                    if (activePanel == LeftPanel)
                        SplitPosition = 1.0;
                    else
                        SplitPosition = 0.0;
                }
                else
                {
                    if (LOWORD(wParam) == CM_LEFTZOOMPANEL)
                        SplitPosition = 1.0;
                    else
                        SplitPosition = 0.0;
                }
            }
            LayoutWindows();
            FocusPanel(GetActivePanel());
            return 0;
        }

        case CM_FULLSCREEN:
        {
            if (IsZoomed(HWindow))
                ShowWindow(HWindow, SW_RESTORE);
            else
                ShowWindow(HWindow, SW_MAXIMIZE);
            return 0;
        }
        }
        break;
    }

    case WM_USER_DISPACHCHANGENOTIF:
    {
        if (LastDispachChangeNotifTime < lParam) // not an outdated message
        {
            if (AlreadyInPlugin || StopRefresh > 0)
                NeedToResentDispachChangeNotif = TRUE;
            else
            {
                char* path = NULL; // taken over from the array (feature 525)
                BOOL includingSubdirs;
                BOOL ok = TRUE;
                while (1)
                {
                    HANDLES(EnterCriticalSection(&DispachChangeNotifCS));
                    if (ChangeNotifArray.Count > 0)
                    {
                        CChangeNotifData* item = &ChangeNotifArray[ChangeNotifArray.Count - 1];
                        path = item->Path;
                        item->Path = NULL; // ours now (the array may still hold the item after an error)
                        includingSubdirs = item->IncludingSubdirs;
                        ChangeNotifArray.Delete(ChangeNotifArray.Count - 1);
                        if (!ChangeNotifArray.IsGood())
                        {
                            ChangeNotifArray.ResetState();
                            for (int i = 0; i < ChangeNotifArray.Count; i++)
                                free(ChangeNotifArray[i].Path);
                            ChangeNotifArray.DestroyMembers();
                            ChangeNotifArray.ResetState();
                            ok = FALSE;
                        }
                    }
                    else
                        ok = FALSE;
                    if (!ok) // store the time of the last refresh (still in the critical section)
                    {
                        HANDLES(EnterCriticalSection(&TimeCounterSection));
                        LastDispachChangeNotifTime = MyTimeCounter++;
                        HANDLES(LeaveCriticalSection(&TimeCounterSection));
                    }
                    HANDLES(LeaveCriticalSection(&DispachChangeNotifCS));

                    if (ok) // distribute a notification about the change on 'path' with 'includingSubdirs'
                    {
                        // send the message to all loaded plugins
                        Plugins.AcceptChangeOnPathNotification(path, includingSubdirs);

                        if (GetNonActivePanel() != NULL) // non-active panel first (due to timestamps of subdirectory changes on NTFS)
                        {
                            GetNonActivePanel()->AcceptChangeOnPathNotification(path, includingSubdirs);
                        }
                        if (GetActivePanel() != NULL) // then the active panel
                        {
                            GetActivePanel()->AcceptChangeOnPathNotification(path, includingSubdirs);
                        }

                        if (DetachedFSList->Count > 0)
                        {
                            // for better input/output optimization with plugins, the EnterPlugin/LeavePlugin section
                            // is exported here (not inside the interface encapsulation)
                            EnterPlugin();
                            int i;
                            for (i = 0; i < DetachedFSList->Count; i++)
                            {
                                CPluginFSInterfaceEncapsulation* fs = DetachedFSList->At(i);
                                fs->AcceptChangeOnPathNotification(fs->GetPluginFSName(), path, includingSubdirs);
                            }
                            LeavePlugin();
                        }
                        free(path);
                        path = NULL;
                    }
                    else
                    {
                        free(path); // NULL, or a path the array could not give up properly
                        break;      // end of loop
                    }
                }
            }
        }
        return 0;
    }

    case WM_USER_DISPACHCFGCHANGE:
    {
        // broadcast a message about configuration changes to the plugins
        Plugins.Event(PLUGINEVENT_CONFIGURATIONCHANGED, 0);
        return 0;
    }

    case WM_USER_TBCHANGED:
    {
        HWND hToolBar = (HWND)wParam;
        if (TopToolBar != NULL && hToolBar == TopToolBar->HWindow)
        {
            TopToolBar->Save(Configuration.TopToolBar);
        }
        if (MiddleToolBar != NULL && hToolBar == MiddleToolBar->HWindow)
        {
            MiddleToolBar->Save(Configuration.MiddleToolBar);
        }
        if (LeftPanel->DirectoryLine->ToolBar != NULL && hToolBar == LeftPanel->DirectoryLine->ToolBar->HWindow)
        {
            LeftPanel->DirectoryLine->LayoutWindow();
            LeftPanel->DirectoryLine->ToolBar->Save(Configuration.LeftToolBar);
        }
        if (RightPanel->DirectoryLine->ToolBar != NULL && hToolBar == RightPanel->DirectoryLine->ToolBar->HWindow)
        {
            RightPanel->DirectoryLine->LayoutWindow();
            RightPanel->DirectoryLine->ToolBar->Save(Configuration.RightToolBar);
        }
        return FALSE; // we have no buttons
    }

    case WM_USER_TBENUMBUTTON2:
    {
        HWND hToolBar = (HWND)wParam;
        // we forward it to our toolbar
        if (TopToolBar != NULL && hToolBar == TopToolBar->HWindow)
            return TopToolBar->OnEnumButton(lParam);
        if (MiddleToolBar != NULL && hToolBar == MiddleToolBar->HWindow)
            return MiddleToolBar->OnEnumButton(lParam);
        if (LeftPanel->DirectoryLine->ToolBar != NULL && hToolBar == LeftPanel->DirectoryLine->ToolBar->HWindow)
            return LeftPanel->DirectoryLine->ToolBar->OnEnumButton(lParam);
        if (RightPanel->DirectoryLine->ToolBar != NULL && hToolBar == RightPanel->DirectoryLine->ToolBar->HWindow)
            return RightPanel->DirectoryLine->ToolBar->OnEnumButton(lParam);
        return FALSE; // we have no buttons
    }

    case WM_USER_TBRESET:
    {
        HWND hToolBar = (HWND)wParam;
        // forward to our toolbar
        if (TopToolBar != NULL && hToolBar == TopToolBar->HWindow)
            TopToolBar->OnReset();
        if (MiddleToolBar != NULL && hToolBar == MiddleToolBar->HWindow)
            MiddleToolBar->OnReset();
        if (LeftPanel->DirectoryLine->ToolBar != NULL && hToolBar == LeftPanel->DirectoryLine->ToolBar->HWindow)
            LeftPanel->DirectoryLine->ToolBar->OnReset();
        if (RightPanel->DirectoryLine->ToolBar != NULL && hToolBar == RightPanel->DirectoryLine->ToolBar->HWindow)
            RightPanel->DirectoryLine->ToolBar->OnReset();
        return FALSE; // we have no buttons
    }

    case WM_USER_TBGETTOOLTIP:
    {
        HWND hToolBar = (HWND)wParam;
        // we forward it to our toolbar
        if (TopToolBar != NULL && hToolBar == TopToolBar->HWindow)
            TopToolBar->OnGetToolTip(lParam);
        if (MiddleToolBar != NULL && hToolBar == MiddleToolBar->HWindow)
            MiddleToolBar->OnGetToolTip(lParam);
        if (PluginsBar != NULL && hToolBar == PluginsBar->HWindow)
            PluginsBar->OnGetToolTip(lParam);
        if (UMToolBar != NULL && hToolBar == UMToolBar->HWindow)
            UMToolBar->OnGetToolTip(lParam);
        if (HPToolBar != NULL && hToolBar == HPToolBar->HWindow)
            HPToolBar->OnGetToolTip(lParam);
        if (DriveBar != NULL && hToolBar == DriveBar->HWindow)
            DriveBar->OnGetToolTip(lParam);
        if (DriveBar2 != NULL && hToolBar == DriveBar2->HWindow)
            DriveBar2->OnGetToolTip(lParam);
        if (LeftPanel->DirectoryLine->ToolBar != NULL && hToolBar == LeftPanel->DirectoryLine->ToolBar->HWindow)
            LeftPanel->DirectoryLine->ToolBar->OnGetToolTip(lParam);
        if (RightPanel->DirectoryLine->ToolBar != NULL && hToolBar == RightPanel->DirectoryLine->ToolBar->HWindow)
            RightPanel->DirectoryLine->ToolBar->OnGetToolTip(lParam);
        if (BottomToolBar != NULL && hToolBar == BottomToolBar->HWindow)
            BottomToolBar->OnGetToolTip(lParam);
        return FALSE; // we have no buttons
    }

    case WM_USER_TBENDADJUST:
    {
        // some toolbar was configured - force an update
        IdleForceRefresh = TRUE;
        IdleRefreshStates = TRUE;
        return 0;
    }

    case WM_USER_LEAVEMENULOOP2:
    {
        // this message arrives after the command, so any New menu command has already been processed
        if (ContextMenuNew != NULL)
            ContextMenuNew->Release();
        return 0;
    }

    case WM_USER_UNINITMENUPOPUP:
    {
        CMenuPopup* popup = (CMenuPopup*)(CGUIMenuPopupAbstract*)wParam;
        WORD popupID = HIWORD(lParam);

        switch (popupID)
        {
        case CML_OPTIONS_PLUGINS:
        case CML_HELP_ABOUTPLUGINS:
        case CML_PLUGINS:
        case CML_PLUGINS_SUBMENU:
        case CML_FILES_VIEWWITH:
        {
            HIMAGELIST hIcons = popup->GetImageList();
            if (hIcons != NULL)
            {
                popup->SetImageList(NULL); // just to be safe, so the popup doesn't own an invalid handle
                ImageList_Destroy(hIcons);
            }
            hIcons = popup->GetHotImageList();
            if (hIcons != NULL)
            {
                popup->SetHotImageList(NULL); // just to be safe, so the popup doesn't own an invalid handle
                ImageList_Destroy(hIcons);
            }
            if (popupID == CML_PLUGINS) // closing the Plugins menu; dynamic icons can be freed (they are rebuilt before each next menu opening)
                Plugins.ReleasePluginDynMenuIcons();
            break;
        }

        case CML_FILES_NEW:
        {
            popup->SetTemplateMenu(NULL);
            EndStopRefresh(); // closed in WM_USER_UNINITMENUPOPUP/WM_USER_INITMENUPOPUP
            break;
        }
        }
        return 0;
    }

    case WM_USER_INITMENUPOPUP:
    {
        CMenuPopup* popup = (CMenuPopup*)(CGUIMenuPopupAbstract*)wParam;
        WORD popupID = HIWORD(lParam);

        switch (popupID)
        {
        case CML_LEFT:
        case CML_RIGHT:
        {
            BOOL left = popupID == CML_LEFT;

            popup->CheckItem(left ? CM_LCHANGEFILTER : CM_RCHANGEFILTER, FALSE,
                             (left ? LeftPanel : RightPanel)->FilterEnabled);

            DWORD firstID = left ? CML_LEFT_VIEWS1 : CML_RIGHT_VIEWS1;
            DWORD lastID = left ? CML_LEFT_VIEWS2 : CML_RIGHT_VIEWS2;
            // find the separator above and below the views
            int firstIndex = popup->FindItemPosition(firstID);
            int lastIndex = popup->FindItemPosition(lastID);
            if (firstIndex == -1 || lastIndex == -1)
            {
                TRACE_E("Requested items were not found");
            }
            else
            {
                // remove the current contents
                if (firstIndex + 1 < lastIndex - 1)
                    popup->RemoveItemsRange(firstIndex + 1, lastIndex - 1);

                // populate the list of views
                FillViewModeMenu(popup, firstIndex + 1, left ? 1 : 2);
            }

            // feature 078: the Tabs submenu (the last two items: separator + submenu) is
            // offered only while tabs are on; re-created from its template when turned on
            DWORD tabsID = left ? CML_LEFT_TABS : CML_RIGHT_TABS;
            int tabsIndex = popup->FindItemPosition(tabsID);
            if (!Configuration.PanelTabs)
            {
                if (tabsIndex != -1)
                    popup->RemoveItemsRange(tabsIndex > 0 ? tabsIndex - 1 : tabsIndex, tabsIndex);
            }
            else if (tabsIndex == -1)
            {
                CMenuPopup* sub = new CMenuPopup(tabsID);
                if (sub != NULL)
                {
                    sub->LoadFromTemplate(HLanguage, left ? LeftTabsMenuTemplate : RightTabsMenuTemplate, NULL,
                                          HGrayToolBarImageList, HHotToolBarImageList);
                    MENU_ITEM_INFO mii;
                    mii.Mask = MENU_MASK_TYPE;
                    mii.Type = MENU_TYPE_SEPARATOR;
                    popup->InsertItem(0xffffffff, TRUE, &mii);
                    mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STRING | MENU_MASK_SUBMENU;
                    mii.Type = MENU_TYPE_STRING;
                    mii.ID = tabsID;
                    mii.String = LoadStrU8(left ? IDS_MENU_LEFT_TABS : IDS_MENU_RIGHT_TABS);
                    mii.SubMenu = sub;
                    popup->InsertItem(0xffffffff, TRUE, &mii);
                }
            }
            break;
        }

        case CML_LEFT_TABS: // feature 078
        case CML_RIGHT_TABS:
        {
            BOOL left = popupID == CML_LEFT_TABS;
            CFilesWindow* panel = left ? LeftPanel : RightPanel;
            int count = panel->Tabs.Count();
            popup->EnableItem(left ? CM_LEFT_CLOSETAB : CM_RIGHT_CLOSETAB, FALSE, count > 1);
            popup->EnableItem(left ? CM_LEFT_NEXTTAB : CM_RIGHT_NEXTTAB, FALSE, count > 1);
            popup->EnableItem(left ? CM_LEFT_PREVTAB : CM_RIGHT_PREVTAB, FALSE, count > 1);
            popup->EnableItem(left ? CM_LEFT_CLOSEOTHERTABS : CM_RIGHT_CLOSEOTHERTABS, FALSE, count > 1);
            popup->EnableItem(left ? CM_LEFT_CLOSETABSRIGHT : CM_RIGHT_CLOSETABSRIGHT, FALSE,
                              panel->Tabs.ActiveIndex < count - 1);
            // feature 312: Reopen Closed Tab, and the keys of the mode in effect in the labels
            popup->EnableItem(left ? CM_LEFT_REOPENTAB : CM_RIGHT_REOPENTAB, FALSE, panel->Tabs.Closed.Count > 0);
            SetTabKeyLabel(popup, left ? CM_LEFT_NEWTAB : CM_RIGHT_NEWTAB, IDS_MENU_TAB_NEW);
            SetTabKeyLabel(popup, left ? CM_LEFT_CLOSETAB : CM_RIGHT_CLOSETAB, IDS_MENU_TAB_CLOSE);
            SetTabKeyLabel(popup, left ? CM_LEFT_NEXTTAB : CM_RIGHT_NEXTTAB, IDS_MENU_TAB_NEXT);
            SetTabKeyLabel(popup, left ? CM_LEFT_PREVTAB : CM_RIGHT_PREVTAB, IDS_MENU_TAB_PREVIOUS);
            SetTabKeyLabel(popup, left ? CM_LEFT_REOPENTAB : CM_RIGHT_REOPENTAB, IDS_MENU_TAB_REOPEN);
            break;
        }

        case CML_COMMANDS:
        {
            // feature 312: Ctrl+T in the classic mode, Ctrl+Shift+G with the browser-like tab shortcuts
            SetTabKeyLabel(popup, CM_AFOCUSSHORTCUT, IDS_MENU_CMD_FOCUSLNK);
            break;
        }

        case CML_LEFT_GO:
        case CML_RIGHT_GO:
        {
            static int GO_ITEMS_COUNT = -1;

            int count = popup->GetItemCount();
            if (GO_ITEMS_COUNT == -1)
                GO_ITEMS_COUNT = count;

            if (count > GO_ITEMS_COUNT)
            {
                // remove the existing contents
                popup->RemoveItemsRange(GO_ITEMS_COUNT, count - 1);
            }

            // append hot paths, if any exist
            DWORD firstID = popupID == CML_LEFT_GO ? CM_LEFTHOTPATH_MIN : CM_RIGHTHOTPATH_MIN;
            HotPaths.FillHotPathsMenu(popup, firstID, FALSE, FALSE, FALSE, TRUE);

            // append directory history, at most 10 items
            firstID = popupID == CML_LEFT_GO ? CM_LEFTHISTORYPATH_MIN : CM_RIGHTHISTORYPATH_MIN;
            DirHistory->FillHistoryPopupMenu(popup, firstID, 10, TRUE);
            break;
        }

        case CML_LEFT_VISIBLE:
        {
            popup->CheckItem(CM_LEFTDIRLINE, FALSE, LeftPanel->DirectoryLine->HWindow != NULL);
            popup->EnableItem(CM_LEFTHEADER, FALSE, LeftPanel->GetViewMode() == vmDetailed);
            popup->CheckItem(CM_LEFTHEADER, FALSE, LeftPanel->GetViewMode() == vmDetailed && LeftPanel->HeaderLineVisible);
            popup->CheckItem(CM_LEFTSTATUS, FALSE, LeftPanel->StatusLine->HWindow != NULL);
            break;
        }

        case CML_RIGHT_VISIBLE:
        {
            popup->CheckItem(CM_RIGHTDIRLINE, FALSE, RightPanel->DirectoryLine->HWindow != NULL);
            popup->EnableItem(CM_RIGHTHEADER, FALSE, RightPanel->GetViewMode() == vmDetailed);
            popup->CheckItem(CM_RIGHTHEADER, FALSE, RightPanel->GetViewMode() == vmDetailed && RightPanel->HeaderLineVisible);
            popup->CheckItem(CM_RIGHTSTATUS, FALSE, RightPanel->StatusLine->HWindow != NULL);
            break;
        }

        case CML_LEFT_SORTBY:
        case CML_RIGHT_SORTBY:
        {
            BOOL left = popupID == CML_LEFT_SORTBY;
            (left ? LeftPanel : RightPanel)->FillSortByMenu(popup);
            break;
        }

        case CML_FILES:
        {
            break;
        }

        case CML_EDIT:
        {
            // If this is a "change directory" paste operation, show it in the Paste item
            char text[600];
            char tail[100];
            tail[0] = 0;

            // UTF-8 like every label of the program's menus (feature 464)
            lstrcpyn(text, LoadStrU8(IDS_MENU_EDIT_PASTE), _countof(text));

            CFilesWindow* activePanel = GetActivePanel();
            BOOL activePanelIsDisk = (activePanel != NULL && activePanel->Is(ptDisk));
            if (EnablerPastePath &&
                (!activePanelIsDisk || !EnablerPasteFiles) && // PasteFiles has higher priority
                !EnablerPasteFilesToArcOrFS)                  // PasteFilesToArcOrFS has higher priority
            {
                char* p = strrchr(text, '\t');
                if (p != NULL)
                    lstrcpyn(tail, p, _countof(tail));
                else
                    p = text + strlen(text);

                if (_snprintf_s(p, _countof(text) - (p - text), _TRUNCATE, " (%s)%s", LoadStrU8(IDS_PASTE_CHANGE_DIRECTORY), tail) < 0)
                    strcpy(p, tail); // never a label cut inside a character: without the suffix
            }

            MENU_ITEM_INFO mii;
            mii.Mask = MENU_MASK_STRING;
            mii.String = text;
            popup->SetItemInfo(CM_CLIPPASTE, FALSE, &mii);
            // feature 312: Ctrl+W in the classic mode, Ctrl+Shift+W with the browser-like tab shortcuts
            SetTabKeyLabel(popup, CM_RESELECT, IDS_MENU_EDIT_RESELECT);
            break;
        }

        case CML_FILES_NEW:
        {
            CFilesWindow* activePanel = GetActivePanel();
            if (activePanel == NULL)
                break;
            BeginStopRefresh(); // we close in WM_USER_UNINITMENUPOPUP/CML_FILES_NEW,
                                // which is guaranteed to pair with this entry

            // if the menu does not exist, let it be created
            if ((!ContextMenuNew->MenuIsAssigned()) && activePanel->Is(ptDisk) &&
                activePanel->CheckPath(FALSE) == ERROR_SUCCESS)
                GetNewOrBackgroundMenu(HWindow, activePanel->GetPath(), ContextMenuNew, CM_NEWMENU_MIN, CM_NEWMENU_MAX, FALSE);

            // if the menu exists, build our menu based on it
            if (ContextMenuNew->MenuIsAssigned())
                popup->SetTemplateMenu(ContextMenuNew->GetMenu());
            else
            {
                // otherwise insert a message that the New menu is unavailable
                popup->RemoveAllItems();
                MENU_ITEM_INFO mii;
                mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_STATE;
                mii.Type = MENU_TYPE_STRING;
                mii.String = LoadStrU8(IDS_NEWISNOTAVAILABLE);
                mii.State = MENU_STATE_GRAYED;
                popup->InsertItem(0, TRUE, &mii);
            }
            break;
        }

        case CML_FILES_VIEWWITH:
        {
            CFilesWindow* activePanel = GetActivePanel();
            if (activePanel == NULL)
                break;

            HIMAGELIST hIcons = Plugins.CreateIconsList(FALSE); // the image list will be destroyed in WM_USER_UNINITMENUPOPUP
            HIMAGELIST hIconsGray = Plugins.CreateIconsList(TRUE);
            popup->SetImageList(hIconsGray);
            popup->SetHotImageList(hIcons);

            activePanel->FillViewWithMenu(popup);
            break;
        }

        case CML_FILES_EDITWITH:
        {
            CFilesWindow* activePanel = GetActivePanel();
            if (activePanel == NULL)
                break;
            activePanel->FillEditWithMenu(popup);
            break;
        }

        case CML_COMMANDS_USERMENU:
        {
            popup->RemoveAllItems();
            FillUserMenu(popup); // expanding the user menu here is handled via WM_USER_ENTERMENULOOP/WM_USER_LEAVEMENULOOP (UserMenuIconBkgndReader.BeginUserMenuIconsInUse / EndUserMenuIconsInUse)
            break;
        }

        case CML_PLUGINS:
        {
            // initialize the Plugins menu
            HIMAGELIST hIcons = Plugins.CreateIconsList(FALSE); // the image list will be destroyed in WM_USER_UNINITMENUPOPUP
            HIMAGELIST hIconsGray = Plugins.CreateIconsList(TRUE);
            popup->SetImageList(hIconsGray);
            popup->SetHotImageList(hIcons);

            Plugins.InitMenuItems(HWindow, popup);
            popup->AssignHotKeys();
            break;
        }

        case CML_PLUGINS_SUBMENU:
        {
            // initialize a submenu of one of the plugins
            Plugins.InitSubMenuItems(HWindow, popup);
            break;
        }

        case CML_OPTIONS:
        {
            popup->CheckItem(CM_ALWAYSONTOP, FALSE, Configuration.AlwaysOnTop);
            break;
        }

        case CML_OPTIONS_PLUGINS:
        {
            popup->RemoveAllItems();

            HIMAGELIST hIcons = Plugins.CreateIconsList(FALSE); // the image list will be destroyed in WM_USER_UNINITMENUPOPUP
            HIMAGELIST hIconsGray = Plugins.CreateIconsList(TRUE);
            popup->SetImageList(hIconsGray);
            popup->SetHotImageList(hIcons);
            // we want only plugins with configuration options
            if (Plugins.AddNamesToMenu(popup, CM_PLUGINCFG_MIN, CM_PLUGINCFG_MAX - CM_PLUGINCFG_MIN, TRUE))
                popup->AssignHotKeys();
            break;
        }

        case CML_OPTIONS_THEME:
        {
            // feature 028: radio-check the active visual theme
            popup->CheckRadioItem(CM_THEME_DEFAULT, CM_THEME_DARK,
                                  Configuration.ThemeMode == THEME_MODE_DARK ? CM_THEME_DARK : CM_THEME_DEFAULT,
                                  FALSE);
            break;
        }

        case CML_OPTIONS_VISIBLE:
        {
            popup->CheckItem(CM_TOGGLETOPTOOLBAR, FALSE, TopToolBar->HWindow != NULL);
            popup->CheckItem(CM_TOGGLEPLUGINSBAR, FALSE, PluginsBar->HWindow != NULL);
            popup->CheckItem(CM_TOGGLEMIDDLETOOLBAR, FALSE, MiddleToolBar->HWindow != NULL);
            popup->CheckItem(CM_TOGGLEUSERMENUTOOLBAR, FALSE, UMToolBar->HWindow != NULL);
            popup->CheckItem(CM_TOGGLEHOTPATHSBAR, FALSE, HPToolBar->HWindow != NULL);
            popup->CheckItem(CM_TOGGLEDRIVEBAR, FALSE, DriveBar->HWindow != NULL && DriveBar2->HWindow == NULL);
            popup->CheckItem(CM_TOGGLEDRIVEBAR2, FALSE, DriveBar2->HWindow != NULL);
            popup->CheckItem(CM_TOGGLEEDITLINE, FALSE, EditPermanentVisible);
            popup->CheckItem(CM_TOGGLEPANELTABS, FALSE, Configuration.PanelTabs); // feature 312
            popup->CheckItem(CM_TOGGLEBOTTOMTOOLBAR, FALSE, BottomToolBar->HWindow != NULL);
            popup->CheckItem(CM_TOGGLE_UMLABELS, FALSE, Configuration.UserMenuToolbarLabels);
            popup->CheckItem(CM_TOGGLE_GRIPS, FALSE, !Configuration.GripsVisible);
            break;
        }

        case CML_HELP_ABOUTPLUGINS:
        {
            popup->RemoveAllItems();

            HIMAGELIST hIcons = Plugins.CreateIconsList(FALSE); // the image list will be destroyed in WM_USER_UNINITMENUPOPUP
            HIMAGELIST hIconsGray = Plugins.CreateIconsList(TRUE);
            popup->SetImageList(hIconsGray);
            popup->SetHotImageList(hIcons);
            // we want all plugins
            if (Plugins.AddNamesToMenu(popup, CM_PLUGINABOUT_MIN, CM_PLUGINABOUT_MAX - CM_PLUGINABOUT_MIN, FALSE))
                popup->AssignHotKeys();
            break;
        }
        }
        return 0;
    }

    case WM_INITMENUPOPUP: // note: similar code is also in CFilesBox
    case WM_DRAWITEM:
    case WM_MEASUREITEM:
    case WM_MENUCHAR:
    {
        LRESULT plResult = 0;
        if (ContextMenuChngDrv != NULL)
        {
            // if the user right-clicks HotPath in the ChangeDrive menu, it comes here
            CALL_STACK_MESSAGE1("CMainWindow::WindowProc::ContextMenuChngDrv");
            SafeHandleMenuChngDrvMsg2(uMsg, wParam, lParam, &plResult);
        }
        if (ContextMenuNew != NULL && ContextMenuNew->MenuIsAssigned())
        {
            CALL_STACK_MESSAGE1("CMainWindow::WindowProc::SafeHandleMenuMsg2");
            SafeHandleMenuNewMsg2(uMsg, wParam, lParam, &plResult);
        }
        return plResult;
    }

    case WM_SETCURSOR:
    {
        if (HasLockedUI())
            break;
        if (HelpMode)
        {
            SetCursor(HHelpCursor);
            return TRUE;
        }
        POINT p, p2;
        GetCursorPos(&p);
        p2 = p;
        ScreenToClient(HWindow, &p);
        RECT r;
        GetSplitRect(r);
        if (IsWindowEnabled(HWindow) && PtInRect(&r, p) && GetCapture() == NULL)
        {
            BOOL aboveMiddle = FALSE;
            if (MiddleToolBar != NULL && MiddleToolBar->HWindow != NULL)
            {
                GetWindowRect(MiddleToolBar->HWindow, &r);
                aboveMiddle = PtInRect(&r, p2);
            }
            if (!aboveMiddle)
            {
                SetCursor(LoadCursor(NULL, IDC_SIZEWE));
                return TRUE;
            }
        }
        break;
    }

    case WM_CONTEXTMENU:
    {
        if (HasLockedUI())
            break;
        if (!DragMode)
        {
            OnWmContextMenu((HWND)wParam, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        }
        break;
    }

    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        if (HasLockedUI())
            break;

        POINT p;
        p.x = (short)LOWORD(lParam);
        p.y = (short)HIWORD(lParam);

        RECT r;
        GetSplitRect(r);

        if (PtInRect(&r, p))
        {
            if (uMsg == WM_LBUTTONDOWN) // click -> start dragging
            {
                UpdateWindow(HWindow);        // if Salamander is underneath, repaint all windows
                MainWindow->CancelPanelsUI(); // cancel QuickSearch and QuickEdit
                BeginStopIconRepaint();       // we do not want any icon repaints
                if (!DragFullWindows)
                    BeginStopStatusbarRepaint(); // skip throbber repaints when dragging the XOR split bar

                DragMode = TRUE;
                DragAnchorX = p.x - r.left;
                SetCapture(HWindow);

                HWND toolTip = SalCreateWindowExU8(0,
                                              TOOLTIPS_CLASS,
                                              NULL,
                                              TTS_ALWAYSTIP | TTS_NOPREFIX,
                                              CW_USEDEFAULT,
                                              CW_USEDEFAULT,
                                              CW_USEDEFAULT,
                                              CW_USEDEFAULT,
                                              NULL,
                                              NULL,
                                              HInstance,
                                              NULL);
                ToolTipWindow.AttachToWindowKeepKind(toolTip);
                ToolTipWindow.SetToolWindow(HWindow);
                // tooltips are WS_POPUP - the per-dialog child sweep never
                // reaches them (feature 049, defect E4)
                ThemeApplyToTooltip(toolTip);
                TOOLINFOW ti = {0};
                ti.cbSize = TTTOOLINFOW_V2_SIZE;
                ti.uFlags = TTF_SUBCLASS | TTF_ABSOLUTE | TTF_TRACK;
                ti.hwnd = HWindow;
                ti.uId = 1;
                GetClientRect(HWindow, &ti.rect);
                ti.hinst = HInstance;
                ti.lpszText = LPSTR_TEXTCALLBACKW;
                SendMessage(ToolTipWindow.HWindow, TTM_ADDTOOLW, 0, (LPARAM)&ti);

                int splitWidth = MainWindow->GetSplitBarWidth();
                DragSplitPosition = SplitPosition;
                POINT mp;
                GetCursorPos(&mp);
                POINT p2;
                p2.x = r.left;
                p2.y = 0;
                ClientToScreen(HWindow, &p2);
                mp.x = p2.x;
                SendMessage(ToolTipWindow.HWindow, TTM_TRACKPOSITION, 0, (LPARAM)(DWORD)MAKELONG(mp.x + splitWidth + 2, mp.y + 10));
                SendMessage(ToolTipWindow.HWindow, TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti);

                GetWindowSplitRect(r);
                DragSplitX = p.x - DragAnchorX;
                DrawSplitLine(HWindow, DragSplitX, -1, r);
                return 0;
            }
            if (uMsg == WM_LBUTTONDBLCLK)
            {
                if (SplitPosition != 0.5)
                {
                    SplitPosition = 0.5;
                    LayoutWindows();
                    FocusPanel(GetActivePanel());
                }
                return 0;
            }
        }
        break;
    }

    case WM_MOUSEMOVE:
    {
        if (HasLockedUI())
            break;
        if (DragMode && (wParam & MK_LBUTTON))
        {
            int x = (short)LOWORD(lParam);
            RECT r;
            GetWindowSplitRect(r);

            int splitWidth = MainWindow->GetSplitBarWidth();

            // stopper at the center
            double splitPosition = (double)(x - DragAnchorX) / (WindowWidth - splitWidth);

            if (splitPosition >= 0.49 && splitPosition <= 0.51)
            {
                x = (WindowWidth - splitWidth) / 2 + DragAnchorX;
                splitPosition = 0.5;
            }

            if (splitPosition < 0)
                splitPosition = 0;
            if (splitPosition > 1)
                splitPosition = 1;

            int leftWidth = x - DragAnchorX;
            if (leftWidth < MIN_WIN_WIDTH + 1)
                leftWidth = MIN_WIN_WIDTH + 1;
            int rightWidth = WindowWidth - 2 - leftWidth - splitWidth;
            if (rightWidth < MIN_WIN_WIDTH - 1)
            {
                rightWidth = MIN_WIN_WIDTH - 1;
                leftWidth = WindowWidth - 2 - splitWidth - rightWidth;
            }

            TOOLINFO ti;
            ti.cbSize = sizeof(TOOLINFO);
            ti.uFlags = 0;
            ti.hwnd = HWindow;
            ti.uId = 1;
            GetClientRect(HWindow, &ti.rect);

            DragSplitPosition = splitPosition;

            POINT p;
            GetCursorPos(&p);
            POINT p2;
            p2.x = leftWidth;
            p2.y = 0;
            ClientToScreen(HWindow, &p2);
            p.x = p2.x;
            SendMessage(ToolTipWindow.HWindow, TTM_TRACKPOSITION, 0, (LPARAM)(DWORD)MAKELONG(p.x + splitWidth + 2, p.y + 10));
            UpdateWindow(HWindow);

            if (DragFullWindows)
            {
                if (DragSplitX != leftWidth)
                {
                    DragSplitX = leftWidth;
                    SplitPosition = DragSplitPosition;
                    LayoutWindows();
                }
            }
            else
            {
                DrawSplitLine(HWindow, leftWidth, DragSplitX, r);
                DragSplitX = leftWidth;
            }

            //        ti.hinst = HInstance;
            //        ti.lpszText = LPSTR_TEXTCALLBACK;
            //        SendMessage(ToolTipWindow.HWindow, TTM_UPDATETIPTEXT, 0, (LPARAM)&ti);
        }
        break;
    }

    case WM_CANCELMODE:
    case WM_LBUTTONUP:
    {
        if (HasLockedUI())
            break;
        if (DragMode)
        {
            RECT r;
            GetClientRect(HWindow, &r);
            RECT r2;
            GetSplitRect(r2);
            r2.left = r.left;
            r2.right = r.right;
            DrawSplitLine(HWindow, -1, DragSplitX, r2);
            SendMessage(ToolTipWindow.HWindow, TTM_ACTIVATE, FALSE, 0);
            DestroyWindow(ToolTipWindow.HWindow); // just detaches the tooltip from the control
            if (uMsg == WM_LBUTTONUP)
            {
                // accept the position only when the drag finishes legally
                //          int splitWidth = MainWindow->GetSplitBarWidth();
                //          SplitPosition = (double)DragSplitX / (WindowWidth - splitWidth);
                SplitPosition = DragSplitPosition;
                LayoutWindows();
            }
            DragMode = FALSE;
            ReleaseCapture();
            FocusPanel(GetActivePanel());
            EndStopIconRepaint(TRUE); // resume icon repainting and repaint them now
            if (!DragFullWindows)
                EndStopStatusbarRepaint(); // resume throbber repaints when dragging the XOR split bar
            return 0;
        }
        break;
    }

    case WM_NOTIFY:
    {
        if (!Created)
            break;
        // feature 418: the Dark repaint of the rebar grips' light middle (before the UI-lock
        // test: a paint must not show the light stripe while the UI is locked)
        if (HTopRebar != NULL && ((LPNMHDR)lParam)->hwndFrom == HTopRebar && ((LPNMHDR)lParam)->code == NM_CUSTOMDRAW)
            return ThemeRebarCustomDraw(HTopRebar, (LPNMCUSTOMDRAW)lParam);
        if (HasLockedUI())
            break;
        LPNMHDR lphdr = (LPNMHDR)lParam;
        // the split-bar percentage; the tip asks in the kind (WM_NOTIFYFORMAT) of this window
#pragma warning(suppress : 4995) // code-page call: the tool tip may ask in either kind, both are answered
        if ((lphdr->code == TTN_NEEDTEXTW || lphdr->code == TTN_NEEDTEXTA) && lphdr->hwndFrom == ToolTipWindow.HWindow)
        {
            char text[80];
            sprintf(text, "%.1lf %%", DragSplitPosition * 100);
            PointToLocalDecimalSeparator(text, _countof(text));
            CSalShownText w(text);
            if (lphdr->code == TTN_NEEDTEXTW)
                lstrcpynW(((NMTTDISPINFOW*)lParam)->szText, w.Text, 80);
            else
                WideCharToMultiByte(CP_ACP, 0, w.Text, -1, ((NMTTDISPINFOA*)lParam)->szText, 80, NULL, NULL);
            return 0;
        }

        if (lphdr->code == NM_RCLICK &&
            (LeftPanel->DirectoryLine->ToolBar != NULL &&
             lphdr->hwndFrom == LeftPanel->DirectoryLine->ToolBar->HWindow))
        {
            CToolBar* toolBar = LeftPanel->DirectoryLine->ToolBar;
            DWORD pos = GetMessagePos();
            POINT p;
            p.x = GET_X_LPARAM(pos);
            p.y = GET_Y_LPARAM(pos);
            ScreenToClient(toolBar->HWindow, &p);
            int index = toolBar->HitTest(p.x, p.y);
            if (index >= 0)
            {
                TLBI_ITEM_INFO2 tii;
                tii.Mask = TLBI_MASK_ID;
                if (toolBar->GetItemInfo2(index, TRUE, &tii))
                {
                    if (tii.ID == CM_LCHANGEDRIVE)
                    {
                        LeftPanel->UserWorkedOnThisPath = TRUE;
                        ShellAction(LeftPanel, saContextMenu, FALSE);
                        return 1;
                    }
                }
            }
            break;
        }

        if (lphdr->code == NM_RCLICK &&
            (RightPanel->DirectoryLine->ToolBar != NULL &&
             lphdr->hwndFrom == RightPanel->DirectoryLine->ToolBar->HWindow))
        {
            CToolBar* toolBar = RightPanel->DirectoryLine->ToolBar;
            DWORD pos = GetMessagePos();
            POINT p;
            p.x = GET_X_LPARAM(pos);
            p.y = GET_Y_LPARAM(pos);
            ScreenToClient(toolBar->HWindow, &p);
            int index = toolBar->HitTest(p.x, p.y);
            if (index >= 0)
            {
                TLBI_ITEM_INFO2 tii;
                tii.Mask = TLBI_MASK_ID;
                if (toolBar->GetItemInfo2(index, TRUE, &tii))
                {
                    if (tii.ID == CM_RCHANGEDRIVE)
                    {
                        RightPanel->UserWorkedOnThisPath = TRUE;
                        ShellAction(RightPanel, saContextMenu, FALSE);
                        return 1;
                    }
                }
            }
            break;
        }

        if (lphdr->code == NM_RCLICK &&
            (DriveBar != NULL && DriveBar->HWindow != NULL &&
             lphdr->hwndFrom == DriveBar->HWindow))
        {
            if (DriveBar->OnContextMenu())
                return 1;
            break;
        }

        if (lphdr->code == NM_RCLICK &&
            (DriveBar2 != NULL && DriveBar2->HWindow != NULL &&
             lphdr->hwndFrom == DriveBar2->HWindow))
        {
            if (DriveBar2->OnContextMenu())
                return 1;
            break;
        }

        if (lphdr->code == TBN_TOOLBARCHANGE)
        {
            if (LeftPanel->DirectoryLine->ToolBar != NULL &&
                lphdr->hwndFrom == LeftPanel->DirectoryLine->ToolBar->HWindow)
                LeftPanel->DirectoryLine->LayoutWindow();
            if (RightPanel->DirectoryLine->ToolBar != NULL &&
                lphdr->hwndFrom == RightPanel->DirectoryLine->ToolBar->HWindow)
                RightPanel->DirectoryLine->LayoutWindow();
            IdleRefreshStates = TRUE; // on the next Idle, force a check of status variables
            return 0;
        }
        if (lphdr->code == RBN_AUTOSIZE)
        {
            LPNMRBAUTOSIZE lpnmas = (LPNMRBAUTOSIZE)lParam;
            LayoutWindows();
            return 0;
        }
        if (lphdr->code == RBN_LAYOUTCHANGED)
        {
            StoreBandsPos();
            return 0;
        }

        if (lphdr->code == RBN_BEGINDRAG && DriveBar2->HWindow != NULL)
        {
            // hide the drive bars while dragging bands
            ShowHideTwoDriveBarsInternal(FALSE);
            return 0;
        }

        if (lphdr->code == RBN_ENDDRAG && DriveBar2->HWindow != NULL)
        {
            // after dragging, show our two bands again and move them to the end
            ShowHideTwoDriveBarsInternal(TRUE);
            return 0;
        }

        break;
    }

    case WM_WINDOWPOSCHANGED:
    {
        GetWindowRect(HWindow, &WindowRect);
        break;
    }

    case WM_SIZE: // panel size adjustment
    {
        // at Tonda's, WM_SIZE arrives before WM_CREATE finishes
        // (bug report execution address = 0x004743C3)
        if (!Created)
        {
            PostMessage(HWindow, uMsg, wParam, lParam);
            break;
        }

        WindowWidth = LOWORD(lParam);
        WindowHeight = HIWORD(lParam);

        if (SplitPosition < 0)
            SplitPosition = 0;
        if (SplitPosition > 1)
            SplitPosition = 1;

        int splitWidth = GetSplitBarWidth();
        int middleToolbarWidth = 0;
        if (MiddleToolBar->HWindow != NULL)
            middleToolbarWidth = MiddleToolBar->GetNeededWidth();

        int leftWidth = (int)((WindowWidth - splitWidth) * SplitPosition) - 1;
        if (leftWidth < MIN_WIN_WIDTH)
            leftWidth = MIN_WIN_WIDTH;
        int rightWidth = WindowWidth - 2 - leftWidth - splitWidth;
        if (rightWidth < MIN_WIN_WIDTH)
        {
            rightWidth = MIN_WIN_WIDTH;
            leftWidth = WindowWidth - 2 - rightWidth - splitWidth;
        }
        SplitPositionPix = 1 + leftWidth;

        TopRebarHeight = 0;
        BottomToolBarHeight = 0;
        EditHeight = 0;
        PanelsHeight = WindowHeight - 1;

        int windowsCount = 3;

        RECT rebRect;
        GetWindowRect(HTopRebar, &rebRect);
        TopRebarHeight = rebRect.bottom - rebRect.top;

        if (MiddleToolBar->HWindow != NULL)
        {
            windowsCount++;
        }
        if (BottomToolBar->HWindow != NULL)
        {
            windowsCount++;
            BottomToolBarHeight = BottomToolBar->GetNeededHeight();
        }
        if (EditWindow->HWindow != NULL)
        {
            windowsCount++;
            EditHeight = EditWindow->GetNeededHeight() + 1;
        }

        PanelsHeight -= TopRebarHeight + BottomToolBarHeight + EditHeight;
        if (PanelsHeight < 0)
            PanelsHeight = 0;

        HDWP hdwp = HANDLES(BeginDeferWindowPos(windowsCount));
        if (hdwp != NULL)
        {
            hdwp = HANDLES(DeferWindowPos(hdwp, HTopRebar, NULL,
                                          0, 0, WindowWidth, TopRebarHeight,
                                          SWP_NOACTIVATE | SWP_NOZORDER));

            hdwp = HANDLES(DeferWindowPos(hdwp, LeftPanel->HWindow, NULL,
                                          1, TopRebarHeight, leftWidth, PanelsHeight,
                                          SWP_NOACTIVATE | SWP_NOZORDER));
            hdwp = HANDLES(DeferWindowPos(hdwp, RightPanel->HWindow, NULL,
                                          SplitPositionPix + splitWidth, TopRebarHeight, rightWidth, PanelsHeight,
                                          SWP_NOACTIVATE | SWP_NOZORDER));

            if (MiddleToolBar->HWindow != NULL)
            {
                // move the toolbar down if any panel has a directory line (feature 078: or a tab strip)
                int offset1 = LeftPanel->GetTabStripHeight();
                int offset2 = RightPanel->GetTabStripHeight();
                if (LeftPanel->DirectoryLine != NULL && LeftPanel->DirectoryLine->HWindow != NULL)
                    offset1 += LeftPanel->DirectoryLine->GetNeededHeight();
                if (RightPanel->DirectoryLine != NULL && RightPanel->DirectoryLine->HWindow != NULL)
                    offset2 += RightPanel->DirectoryLine->GetNeededHeight();
                int offset = max(offset1, offset2);
                hdwp = HANDLES(DeferWindowPos(hdwp, MiddleToolBar->HWindow, NULL,
                                              SplitPositionPix + SPLIT_LINE_WIDTH, TopRebarHeight + offset,
                                              middleToolbarWidth, PanelsHeight - offset,
                                              SWP_NOACTIVATE | SWP_NOZORDER));
            }

            // HWND_BOTTOM - prevents flickering during window resize
            // if the bottom toolbar ends up down there, it flickers when resizing
            if (EditWindow->HWindow != NULL)
                hdwp = HANDLES(DeferWindowPos(hdwp, EditWindow->HWindow, HWND_BOTTOM,
                                              0, TopRebarHeight + PanelsHeight + 2, WindowWidth, EditHeight + 150,
                                              SWP_NOACTIVATE /*| SWP_NOZORDER*/));

            if (BottomToolBar->HWindow != NULL)
                hdwp = HANDLES(DeferWindowPos(hdwp, BottomToolBar->HWindow, NULL,
                                              1, TopRebarHeight + PanelsHeight + EditHeight + 1, WindowWidth - 2, BottomToolBarHeight,
                                              SWP_NOACTIVATE | SWP_NOZORDER));
            HANDLES(EndDeferWindowPos(hdwp));
        }
        if (DriveBar2->HWindow != NULL)
        {
            REBARBANDINFOW rbi;
            rbi.cbSize = sizeof(REBARBANDINFOW);
            rbi.fMask = RBBIM_SIZE;

            RECT r;
            // at Tomas Jelinek the second band strip could stick to the right side after maximizing the main window
            // and refused to move; this might solve the problem
            GetClientRect(RightPanel->HWindow, &r);
            rbi.cx = r.right;
            int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR2, 0);
            SendMessage(HTopRebar, RB_SETBANDINFOW, index, (LPARAM)&rbi);

            GetClientRect(LeftPanel->HWindow, &r);
            rbi.cx = r.right + MainWindow->GetSplitBarWidth() / 2 - 1;
            index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR, 0);
            SendMessage(HTopRebar, RB_SETBANDINFOW, index, (LPARAM)&rbi);
        }
        break;
    }

    case WM_NCACTIVATE:
    {
        // set the global variable indicating the main window frame state
        CaptionIsActive = (BOOL)wParam;

        // repaint the directory line of the active window
        // if selection is being lost, request an update quickly so we don't
        // destroy the buffer of the opening window with CS_SAVEBITS
        CFilesWindow* panel = GetActivePanel();
        if (panel != NULL && panel->DirectoryLine != NULL)
            panel->DirectoryLine->InvalidateAndUpdate(!CaptionIsActive);
        if (panel != NULL) // feature 078: the active tab uses the caption colours too
            panel->UpdateTabStrip();

        if (!CaptionIsActive)
        {
            // let the bottom toolbar reset to its default position
            UpdateBottomToolBar();
        }
        break;
    }

    case WM_ENABLE:
    {
        if (WindowsVistaAndLater)
        {
            // Windows Vista UAC patch: when starting a file from the panels caused the UAC elevation prompt to appear
            // and then was closed using Cancel, Salamander would lose focus from the panel.
            // The main window is disabled at the time messages like WM_ACTIVATE or WM_SETFOCUS arrive, and the focus is received by Microsoft IME-supported popups.
            BOOL enabled = (BOOL)wParam;
            if (enabled)
            {
                HWND hFocused = GetFocus();
                HWND hPanelListbox = NULL;
                CFilesWindow* activePanel = GetActivePanel();
                if (activePanel != NULL && !EditMode)
                {
                    hPanelListbox = activePanel->GetListBoxHWND();
                    if (hFocused == NULL || hFocused != hPanelListbox)
                        FocusPanel(activePanel);
                }
            }
        }
        break;
    }

    case WM_ACTIVATE:
    {
        int active = LOWORD(wParam);
        if (active == WA_INACTIVE)
            CacheNextSetFocus = TRUE; // for a smooth switch to Salamander; otherwise focus would be drawn aggressively (like old versions)
        else
            SuppressToolTipOnCurrentMousePos(); // suppress an unwanted tooltip when switching to the window
        ExitHelpMode();

        // ensure hiding/showing the Wait window if it exists
        ShowSafeWaitWindow(active != WA_INACTIVE);

        if (active != WA_INACTIVE)
            BringLockedUIToolWnd();

        if (active == WA_ACTIVE || active == WA_CLICKACTIVE)
        {
            if (!EditMode)
            {
                if (GetActivePanel() != NULL)
                {
                    FocusPanel(GetActivePanel());
                    return 0;
                }
            }
            else
            {
                if (EditWindow->HWindow != NULL)
                {
                    SetFocus(EditWindow->HWindow);
                    return 0;
                }
            }
        }
        break;
    }

    case WM_USER_POSTCMDORUNLOADPLUGIN:
    {
        CPluginData* data = Plugins.GetPluginData((CPluginInterfaceAbstract*)wParam);
        if (data != NULL && data->GetLoaded())
        {
            if (lParam == 0)
                data->ShouldUnload = TRUE; // set the flag to unload the plugin
            else
            {
                if (lParam == 1)
                    data->ShouldRebuildMenu = TRUE; // set the flag to rebuild the plugin menu
                else
                    data->Commands.Add(LOWORD(lParam - 2)); // add salCmd/menuCmd
            }
            ExecCmdsOrUnloadMarkedPlugins = TRUE; // inform Salamander to scan all plugin data
        }
        else
        {
            // may occur while waiting for Release(force==TRUE) method of the plugin to finish
            //        TRACE_E("Unexpected situation in WM_USER_POSTCMDORUNLOADPLUGIN.");
        }
        return 0;
    }

    case WM_USER_POSTMENUEXTCMD:
    {
        CPluginData* data = Plugins.GetPluginData((CPluginInterfaceAbstract*)wParam);
        if (data != NULL && data->GetLoaded())
        {
            if (data->GetPluginInterfaceForMenuExt()->NotEmpty())
            {
                CALL_STACK_MESSAGE4("CPluginInterfaceForMenuExt::ExecuteMenuItem(, , %d,) (%s v. %s)",
                                    (int)lParam, data->DLLName, data->Version);

                // lower the thread priority to "normal" (so operations don't burden the system)
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

                data->GetPluginInterfaceForMenuExt()->ExecuteMenuItem(NULL, HWindow, (int)lParam, 0);

                // raise the thread priority again, the operation has finished
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
            }
            else
            {
                TRACE_E("Plugin must have PluginInterfaceForMenuExt when "
                        "calling CSalamanderGeneral::PostMenuExtCommand()!");
            }
        }
        else
        {
            // it must be loaded because post-menu-ext-cmd was invoked from a loaded plugin...
            // post-unload runs during "idle", so the unload couldn't have happened yet...
            TRACE_E("Unexpected situation in WM_USER_POSTMENUEXTCMD.");
        }
        return 0;
    }

    case WM_USER_SALSHEXT_TRYRELDATA:
    {
        //      TRACE_I("WM_USER_SALSHEXT_TRYRELDATA: begin");
        if (SalShExtSharedMemView != NULL && // shared memory is available (we cannot handle cut/copy&paste errors)
            SalShExtLockSharedMem())         // feature 495: bounded; busy = try again at the next message
        {
            BOOL needRelease = TRUE;
            if (!SalShExtSharedMemView->BlockPasteDataRelease)
            {
                if (!SalShExtPastedData.IsLocked())
                {
                    BOOL isOnClipboard = FALSE;
                    if (SalShExtSharedMemView->DoPasteFromSalamander &&
                        SalShExtSharedMemView->SalamanderMainWndPID == GetCurrentProcessId() &&
                        SalShExtSharedMemView->SalamanderMainWndTID == GetCurrentThreadId() &&
                        SalShExtSharedMemView->PastedDataID == SalShExtPastedData.GetDataID())
                    {
                        ReleaseMutex(SalShExtSharedMemMutex);
                        needRelease = FALSE;

                        IDataObject* dataObj;
                        if (OleGetClipboard(&dataObj) == S_OK && dataObj != NULL)
                        {
                            if (IsFakeDataObject(dataObj, NULL, NULL, 0))
                            {
                                isOnClipboard = TRUE;
                            }
                            dataObj->Release();
                        }
                    }

                    if (!isOnClipboard)
                    {
                        if (needRelease)
                            ReleaseMutex(SalShExtSharedMemMutex);
                        needRelease = FALSE;

                        //TRACE_I("WM_USER_SALSHEXT_TRYRELDATA: clearing paste-data!");
                        SalShExtPastedData.Clear();
                    }
                    //            else TRACE_I("WM_USER_SALSHEXT_TRYRELDATA: fake-data-object is still on clipboard");
                }
                //          else TRACE_I("WM_USER_SALSHEXT_TRYRELDATA: paste-data is locked");
            }
            //        else TRACE_I("WM_USER_SALSHEXT_TRYRELDATA: release of paste-data is blocked");
            if (needRelease)
                ReleaseMutex(SalShExtSharedMemMutex);
        }
        //      TRACE_I("WM_USER_SALSHEXT_TRYRELDATA: end");
        return 0;
    }

    case WM_USER_SALSHEXT_PASTE:
    {
        //      TRACE_I("WM_USER_SALSHEXT_PASTE: begin");
        if (SalShExtSharedMemView != NULL) // shared memory is available (we cannot handle cut/copy&paste errors)
        {
            BOOL tmpPasteDone = FALSE;
            CSalHeapString tgtPath;
            int operation = 0;
            DWORD dataID = -1;
            BOOL locked = SalShExtLockSharedMem();                            // feature 495: bounded
            if (locked && SalShExtSharedMemView->PostMsgIndex == (int)wParam) // process only the "current" messages
            {
                if (SalamanderBusy)
                    SalShExtSharedMemView->SalBusyState = 2 /* Salamander is busy, postpone paste for later */;
                else
                {
                    SalamanderBusy = TRUE;
                    SalShExtPastedData.SetLock(TRUE);
                    LastSalamanderIdleTime = GetTickCount();
                    SalShExtSharedMemView->SalBusyState = 1 /* Salamander is not busy and now is waiting for a paste operation */;
                    SalShExtSharedMemView->PasteDone = FALSE;

                    int count = 0;
                    while (count++ < 50) // wait no longer than 5 seconds
                    {
                        ReleaseMutex(SalShExtSharedMemMutex);
                        Sleep(100);                   // give the copy hook 100 ms to respond
                        if (!SalShExtLockSharedMem()) // feature 495: not taken = nothing to release
                        {
                            locked = FALSE;
                            break;
                        }
                        if (SalShExtSharedMemView->PasteDone) // copy hook supplied the target path for Paste and other data
                        {
                            //                TRACE_I("WM_USER_SALSHEXT_PASTE: copy hook returned: paste done!");
                            operation = SalShExtSharedMemView->Operation;
                            dataID = SalShExtSharedMemView->PastedDataID;
                            tmpPasteDone = tgtPath.Copy(SalShExtSharedMemView->TargetPath); // whole or not at all
                            if (!tmpPasteDone)
                                TRACE_E(LOW_MEMORY);
                            break;
                        }
                    }
                    SalamanderBusy = FALSE;
                }
            }
            if (locked)
                ReleaseMutex(SalShExtSharedMemMutex);

            if (tmpPasteDone && operation == SALSHEXT_COPY && SalShExtPastedData.GetDataID() == dataID) // perform the Paste operation
            {
                SalamanderBusy = TRUE;
                LastSalamanderIdleTime = GetTickCount();
                //          TRACE_I("WM_USER_SALSHEXT_PASTE: calling SalShExtPastedData.DoPasteOperation");
                ProgressDialogActivateDrop = LastWndFromPasteGetData;
                SalShExtPastedData.DoPasteOperation(operation == SALSHEXT_COPY, tgtPath.Text());
                ProgressDialogActivateDrop = NULL; // clear global variable for next use of the progress dialog
                LastWndFromPasteGetData = NULL;    // reset for the next Paste operation here
#pragma warning(suppress : 4995) // code-page call: the target path is the code-page text of the shell extension's copy hook; copy-hook-for-drag-out-of-archives
                SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATH, tgtPath.Text(), NULL);
                SalamanderBusy = FALSE;
            }
            SalShExtPastedData.SetLock(FALSE);
            PostMessage(HWindow, WM_USER_SALSHEXT_TRYRELDATA, 0, 0); // after unlocking, optionally release the data
        }
        //      TRACE_I("WM_USER_SALSHEXT_PASTE: end");
        return 0;
    }

    case WM_USER_REFRESH_SHARES:
    {
        Shares.Refresh();
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        int t2 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        if (LeftPanel != NULL && LeftPanel->Is(ptDisk) && !LeftPanel->GetNetworkDrive())
        {
            PostMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
        }
        if (RightPanel != NULL && RightPanel->Is(ptDisk) && !RightPanel->GetNetworkDrive())
        {
            PostMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
        }
        return 0;
    }

    case WM_USER_END_SUSPMODE:
    {
        // if the main window is minimized (slow restore or opening a context menu),
        // postpone panel content check ("retry" may occur when removing a disk, etc.)
        if (IsIconic(HWindow))
        {
            SetTimer(HWindow, IDT_POSTENDSUSPMODE, 500, NULL);
            //      originally instead of using a timer: PostMessage(HWindow, WM_USER_END_SUSPMODE, 0, 0);
            return 0;
        }

        if (--ActivateSuspMode < 0)
        {
            ActivateSuspMode = 0;
            // TRACE_E("WM_USER_END_SUSPMODE: problem 2");  // opening a message box with a NULL parent resends WM_ACTIVATEAPP "activate" (Salamander is already active)
            return 0; // the message was already cancelled
        }
        HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

        // first we must finish activating the window
        static BOOL recursion = FALSE;
        if (!recursion)
        {
            recursion = TRUE;
            MSG msg;
            CanCloseButInEndSuspendMode = CanClose;
            BOOL oldCanClose = CanClose;
            CanClose = FALSE; // don't let ourselves be closed; we are inside the method
            BOOL postWM_USER_CLOSE_MAINWND = FALSE;
            BOOL postWM_USER_FORCECLOSE_MAINWND = FALSE;
            // feature 154: wide, as the thread's main loop (093) - the code-page form turned a character
            // typed meanwhile into a Unicode field and outside the layout's code page into '?'
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
            {
                if (msg.message == WM_USER_CLOSE_MAINWND && msg.hwnd == HWindow)
                    postWM_USER_CLOSE_MAINWND = TRUE;
                else
                {
                    if (msg.message == WM_USER_FORCECLOSE_MAINWND && msg.hwnd == HWindow)
                        postWM_USER_FORCECLOSE_MAINWND = TRUE;
                    else
                    {
                        TranslateMessage(&msg);
                        DispatchMessageW(&msg);
                    }
                }
            }
            CanClose = oldCanClose;
            CanCloseButInEndSuspendMode = FALSE;

            if (postWM_USER_CLOSE_MAINWND)
                PostMessage(HWindow, WM_USER_CLOSE_MAINWND, 0, 0);
            if (postWM_USER_FORCECLOSE_MAINWND)
                PostMessage(HWindow, WM_USER_FORCECLOSE_MAINWND, 0, 0);

            recursion = FALSE;
        }
        //      else
        //      {
        //#pragma message (__FILE__ " (2120): remove")
        //        SalMessageBox(HWindow, "problem3", "problem3", MB_OK); // debug message
        //      }

        // window is activated, perform a refresh
        // EndSuspendMode();   // removed, we want to refresh even when the main window is inactive

        LeftPanel->Activate(FALSE);
        RightPanel->Activate(FALSE);

        // if OneDrive Personal/Business was connected or disconnected, refresh the Drive bars
        // so the icon or drop down menu disappears or appears
        BOOL oneDrivePersonal = OneDrivePath[0] != 0;
        int oneDriveBusinessStoragesCount = OneDriveBusinessStorages.Count;
        InitOneDrivePath();
        if (oneDrivePersonal != (OneDrivePath[0] != 0) ||
            oneDriveBusinessStoragesCount != OneDriveBusinessStorages.Count)
        {
            PostMessage(HWindow, WM_USER_DRIVES_CHANGE, 0, 0);
        }
        else
        {
            // feature 246: Windows sends no notification when a network drive's server stops
            // answering or a remembered drive changes between connected and unavailable; the
            // user looks at the drive bars again now - rebuild them if a drive or its state
            // changed (local queries only, no message box)
            RebuildDriveBarsIfNeeded(FALSE, 0, 0, FALSE, 0, TRUE);
        }

        SetCursor(oldCur);
        return 0;
    }

    case WM_TIMER:
    {
        switch (wParam)
        {
        case IDT_DELETEMNGR_PROCESS:
        {
            KillTimer(HWindow, IDT_DELETEMNGR_PROCESS);
            DeleteManager.ProcessData();
            break;
        }

        case IDT_POSTENDSUSPMODE:
        {
            KillTimer(HWindow, IDT_POSTENDSUSPMODE);
            PostMessage(HWindow, WM_USER_END_SUSPMODE, 0, 0); // if ActivateSuspMode < 1, nothing happens
            break;
        }

        case IDT_ADDNEWMODULES:
        {
            AddNewlyLoadedModulesToGlobalModulesStore();
            break;
        }

        case IDT_CFGIMPORT_OFFER: // feature 245: the offer waited for a free main window
        {
            KillTimer(HWindow, IDT_CFGIMPORT_OFFER);
            PostMessage(HWindow, WM_USER_CFGIMPORT_OFFER, 0, 0);
            break;
        }

        case IDT_CFGREADONLY: // feature 473: the message waited for a free main window
        {
            KillTimer(HWindow, IDT_CFGREADONLY);
            PostMessage(HWindow, WM_USER_CFGREADONLY, 0, 0);
            break;
        }

        case IDT_CFGMIGRATE_FAILED: // feature 343: the message waited for a free main window
        {
            KillTimer(HWindow, IDT_CFGMIGRATE_FAILED);
            PostMessage(HWindow, WM_USER_CFGMIGRATE_FAILED, 0, 0);
            break;
        }

        case IDT_MAILFAILED: // feature 544: the message waited for a free main window
        {
            KillTimer(HWindow, IDT_MAILFAILED);
            PostMessage(HWindow, WM_USER_MAILFAILED, 0, 0);
            break;
        }

        case IDT_MAILDRAFTS: // feature 544: message files of Files > Email that are old enough
        {
            if (!DeleteOldMailDrafts())
                KillTimer(HWindow, IDT_MAILDRAFTS);
            break;
        }

#ifdef TC_PORTABLE
        case IDT_PORTABLE_NOTE: // feature 428: the store's message waited for a free main window
        {
            KillTimer(HWindow, IDT_PORTABLE_NOTE);
            PostMessage(HWindow, WM_USER_PORTABLE_NOTE, 0, 0);
            break;
        }
#endif

        case IDT_UPDATENOTICE: // feature 123: the notification could not be shown yet
        {
            TryShowUpdateNotice();
            break;
        }

        case IDT_UPDATEAUTOINSTALL: // feature 421: the silent automatic install waits for its moment
        {
            UpdateSilentDue = TRUE; // looked at in the idle part of the main loop (TrySilentUpdateInstall)
            break;
        }

        case IDT_CLIPCHECKRETRY: // feature 375: look again at a clipboard another program kept open
        {
            KillTimer(HWindow, IDT_CLIPCHECKRETRY);
            IdleClipCheckRetryPending = FALSE;
            IdleClipCheckIsRetry = TRUE; // the next idle check continues the series
            IdleRefreshStates = TRUE;
            IdleCheckClipboard = TRUE;
            break;
        }

        case IDT_PLUGINFSTIMERS:
        {
            Plugins.HandlePluginFSTimers();
            break;
        }

        case IDT_ASSOCIATIONSCHNG:
        {
            KillTimer(HWindow, IDT_ASSOCIATIONSCHNG);
            OnAssociationsChangedNotification(FALSE);
            break;
        }

        default:
        {
            TRACE_E("Unknown WM_TIMER wParam=" << wParam);
            break;
        }
        }
        break;
    }

    case WM_USER_UPDATECHECK_DONE: // feature 123
    {
        OnUpdateCheckDone();
        return 0;
    }

    case WM_USER_UPDATEDOWNLOAD_DONE: // feature 420
    {
        OnUpdateDownloadDone();
        return 0;
    }

    case WM_USER_UPDATEINSTALL: // feature 420: a planned update not installed while the program ran
    {
        if (wParam == 1) // review 2: its installer ran and did not install it - offered, not forced
        {
            CSalUpdRelease release;
            if (UpdInstall_GetArmedRelease(&release))
                ShowDownloadedUpdate(this, release, UPDSHOW_QUEUE, FALSE);
        }
        else // never launched since it was planned - completed now
            UpdInstall_CompleteArmed(HWindow);
        return 0;
    }

    case WM_USER_UPDATEINSTALL_DONE: // feature 420: Install Now's installer ended with a failure
    {
        CSalUpdRelease release;
        if (UpdInstall_OnInstallerEnded(HWindow, (DWORD)wParam) && UpdInstall_GetLaunchedRelease(&release))
            UpdateNotice_Show(HWindow, release, TRUE, unfOffer); // UX test 2: the offer comes back
        return 0;
    }

    case WM_USER_UPDATENOTICE_FORM: // feature 420: the notification asks to be shown in another form
    {
        if (wParam <= (WPARAM)unfOffer)
            UpdateNotice_Reshow(HWindow, (CUpdateNoticeForm)wParam, lParam != 0);
        return 0;
    }

    case WM_USER_UPDATENOTICE_LEVEL: // feature 421: the level was changed in the notification
    {
        OnUpdateNoticeLevel((int)wParam);
        return 0;
    }

    case WM_USER_SLGINCOMPLETE:
    {
        char buff[1000];
        sprintf(buff, "%s\n", LoadStrU8(IDS_SLGINCOMPLETE_TEXT));
        Configuration.ShowSLGIncomplete = FALSE;
        CMessageBox(HWindow, MSGBOXEX_OK | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_SILENT | MSGBOXEX_ICONINFORMATION,
                    LoadStrU8(IDS_SLGINCOMPLETE_TITLE), buff, NULL,
                    NULL, NULL, 0, NULL, NULL, IsSLGIncomplete, NULL)
            .Execute();
        break;
    }

    case WM_USER_USERMENUICONS_READY:
    {
        CUserMenuIconDataArr* bkgndReaderData = (CUserMenuIconDataArr*)wParam;
        DWORD threadID = (DWORD)lParam;
        if (bkgndReaderData != NULL && // "always true"
            UserMenuIconBkgndReader.EnterCSIfCanUpdateUMIcons(&bkgndReaderData, threadID))
        { // if the user menu still wants these icons:
            // if icons can be updated immediately, lock user menu access from Find and update them; otherwise
            // postpone the update until the menu with icons closes (we cannot pull the rug from under it) or after closing
            // configuration dialog: after OK the newly loaded icons would be overwritten and reloading wouldn't start, leaving icons unloaded
            for (int i = 0; i < UserMenuItems->Count; i++)
                UserMenuItems->At(i)->GetIconHandle(bkgndReaderData, TRUE);
            UserMenuIconBkgndReader.LeaveCSAfterUMIconsUpdate();
            if (UMToolBar != NULL && UMToolBar->HWindow != NULL) // refresh the user menu toolbar
                UMToolBar->CreateButtons();
        }
        if (bkgndReaderData != NULL)
            delete bkgndReaderData;
        break;
    }

    case WM_ACTIVATEAPP:
    {
        //      TRACE_I("WM_ACTIVATEAPP: " << (wParam == TRUE ? "activate" : "deactivate"));
        if (FirstActivateApp)
        {
            if (IsWindowVisible(HWindow))
                FirstActivateApp = FALSE;
            else
                break;
        }

        // do the work for lost and undelivered messages
        int actSusMode = (wParam == TRUE) ? 1 : 0; // ActivateSuspMode should be 1 when activating, otherwise 0
        if (ActivateSuspMode < 0)
        {
            ActivateSuspMode = 0;
            TRACE_E("WM_USER_END_SUSPMODE: problem 6");
        }
        else
        {
            if (ActivateSuspMode != actSusMode) // e.g. two deactivations in a row or missed activation
            {
                KillTimer(HWindow, IDT_POSTENDSUSPMODE); // if activation hasn't happened yet, cancel (it may start again)

                MSG msg; // pump WM_USER_END_SUSPMODE from the queue, otherwise suspend mode ends shortly (e.g. opening File Comparator triggers activation+deactivation after 10ms)
                while (PeekMessage(&msg, HWindow, WM_USER_END_SUSPMODE, WM_USER_END_SUSPMODE, PM_REMOVE))
                    ;

                while (ActivateSuspMode > actSusMode)
                {
                    // EndSuspendMode();  // removed, we want to refresh even when the main window is inactive
                    ActivateSuspMode--;
                }
            }
        }

        //      if (IsWindowVisible(HWindow))    // now handled by FirstActivateApp
        //      {
        if (wParam == TRUE) // activating the app
        {
            if (!LeftPanel->DontClearNextFocusName)
                LeftPanel->NextFocusName[0] = 0;
            else
                LeftPanel->DontClearNextFocusName = FALSE;
            if (!RightPanel->DontClearNextFocusName)
                RightPanel->NextFocusName[0] = 0;
            else
                RightPanel->DontClearNextFocusName = FALSE;
            if (Windows7AndLater && IsIconic(HWindow))
            {
                SetTimer(HWindow, IDT_POSTENDSUSPMODE, 200, NULL); // hopefully we'll never find out why this timer existed; commented out because it delays directory refresh by 200 ms after operations (e.g. moving a file into a subdirectory, it is visible on a local disk)
            }
            else
            {
                // until 2.53b1 only this branch existed and the timer version was commented out
                // on Windows 7 users reported activation issues when icon grouping was enabled
                // and Salamander was minimized; sometimes clicking its preview (or Alt+Tab)
                // would not restore Salamander, only a beep; see https://forum.altap.cz/viewtopic.php?f=6&t=3791
                //
                // so we enable the delayed variant (200ms) again, but only on W7 and only if the window is minimized
                PostMessage(HWindow, WM_USER_END_SUSPMODE, 0, 0); // if ActivateSuspMode is not >= 1, nothing happens
            }
            IdleRefreshStates = TRUE;  // on the next Idle, force a check of status variables
            IdleCheckClipboard = TRUE; // also let it check the clipboard
        }
        else // deactivating the app
        {
            // when the main window deactivates, cancel quick search and quick rename modes
            CancelPanelsUI();

            //        BeginSuspendMode();    // removed, we want refresh even with inactive main window
            ActivateSuspMode++;
            //        }
            //      }
            //      if (wParam == FALSE)  // when deactivating, leave directories displayed in panels
            //      {                     // so other software can delete or disconnect them
            if (CanChangeDirectory())
            {
                SetCurrentDirectoryToSystem();
            }
        }
        break;
    }

    case WM_CLOSE:
    {
        // feature 080: right after WM_ENDSESSION the Restart Manager also sends WM_CLOSE to the
        // main window (measured, research R2/P2). Normally the window is gone by then; if the
        // unattended close had to be abandoned, this WM_CLOSE must not start the ordinary
        // INTERACTIVE exit (confirmation, questions) on a machine nobody sits at. One message,
        // one time window - any later WM_CLOSE is served as usual.
        if (CloseAppSwallowClose)
        {
            CloseAppSwallowClose = FALSE;
            if (GetTickCount() - CloseAppExecuteTime <= CLOSEAPP_SWALLOW_CLOSE_MS)
            {
                TRACE_I("WM_CLOSE: ignored, it belongs to the installer's close request");
                return 0;
            }
        }
        PostMessage(HWindow, WM_USER_CLOSE_MAINWND, 0, 0);
        return 0;
    }

    case WM_ENDSESSION:
    {
        // feature 080: the instruction stage of an installer's close request (Restart Manager);
        // contract: specs/080-restart-manager-upgrade/contracts/close-request.md C3.
        // Classified by the message itself, NOT by whether we agreed: an installer's WM_ENDSESSION
        // that arrives without our agreement must not fall into the old code below, whose "forced
        // shutdown" message box would then appear on a machine nobody sits at. That happens - measured -
        // when the requester forces the close (RmForceShutdown, Setup's /FORCECLOSEAPPLICATIONS): we
        // decline the question and still get WM_ENDSESSION with wParam TRUE, and are killed 30 s later;
        // it can also happen when two requests overlap or a sign-out query slips in between.
        if (SalIsCloseAppRequest(lParam, GetSystemMetrics(SM_SHUTTINGDOWN) != 0))
        {
            BOOL agreed = CloseAppAgreed;
            CloseAppAgreed = FALSE;
            if (!wParam)
            {
                TRACE_I("WM_ENDSESSION: the installer's close request was cancelled (somebody declined)");
                return 0; // the question stage had no side effects, nothing to undo
            }
            // from here on the Restart Manager's WM_CLOSE follows (measured - also after a forced
            // instruction we never agreed to); it belongs to this request, not to a person
            CloseAppSwallowClose = TRUE;
            CloseAppExecuteTime = GetTickCount();
            if (!agreed)
            {
                TRACE_I("WM_ENDSESSION: an installer's close instruction without our agreement - ignored (we keep running)");
                return 0; // nothing is shown and nothing is closed; a forcing requester ends the process itself
            }

            // the state may have changed since the question
            CSalCloseAppDecision decision = DecideCloseApp();
            if (decision != scadAgree)
            {
                TRACE_I("WM_ENDSESSION: the installer's close request is abandoned: " << SalCloseAppDecisionName(decision));
                return 0; // we keep running; the requester gives up after its timeout
            }

            // the execute stage: the ordinary exit sequence of a (non-critical) session request,
            // synchronously - if this request came from Windows closing programs for servicing,
            // we could be ended as soon as we return, so the configuration is saved before that.
            // WARNING: after the call the main window object may be destroyed - touch only
            // file-scope and global state below!
            TRACE_I("WM_ENDSESSION: closing for the installer (unattended)");
            UnattendedClose = TRUE;
            CloseAppExecuting = TRUE;
            WindowProc(WM_QUERYENDSESSION, 0, lParam);
            CloseAppExecuting = FALSE;
            UnattendedClose = FALSE; // feature 420: the main window's WM_DESTROY recorded it (UpdInstall_Shutdown)
            // if we are still here the close was abandoned: measure the WM_CLOSE swallow from NOW - the
            // Restart Manager posts its WM_CLOSE when WM_ENDSESSION returns, or 5 s after sending it
            // (measured), and the attempt itself may have taken long
            CloseAppExecuteTime = GetTickCount();
            return 0;
        }

        if (!wParam)
            return 0; // no shutdown or log off requested, nothing to handle

        // normal shutdown/log off should not come here at all; it is handled when
        // WM_QUERYENDSESSION arrives, at its end the main window closes and Salamander
        // is killed. Theoretically, TRUE should be returned to call WM_ENDSESSION so this
        // could arrive, everything is already done, just return 0 according to MSDN, but so far all Windows versions prefer killing the app.
        //
        // here we handle so-called "critical shutdown" (including log off) which
        // has the ENDSESSION_CRITICAL flag in lParam; it can be triggered using calling (EWX_FORCE is crucial):
        // ExitWindowsEx(EWX_LOGOFF | EWX_FORCE, SHTDN_REASON_MAJOR_OPERATINGSYSTEM |
        //               SHTDN_REASON_MINOR_UPGRADE | SHTDN_REASON_FLAG_PLANNED);
        // the code is here (search for SE_SHUTDOWN_NAME): https://msdn.microsoft.com/en-us/library/windows/desktop/aa376871%28v=vs.85%29.aspx
        //
        // Vista+ only: we also handle shutdown with EWX_FORCEIFHUNG flag here; it doesn't have
        // the ENDSESSION_CRITICAL flag set but forces the application to exit regardless of the return value
        // WM_QUERYENDSESSION is followed by WM_ENDSESSION and after it completes the app is killed
        // (unless the user interrupts the action with Cancel from the system dialog shown after 5s):
        // - I call this mode "forced shutdown"
        // - the system won't kill our process, no timeout is running, we won't forcibly terminate anything
        // - we must notify the user if they want to interrupt the shutdown; if they cancel, after processing this WM_ENDSESSION, the software will continue running normally
        //
        // during a "critical shutdown" (including log off):
        // - on W2K the system kills our process without warning, nothing to handle
        // - on XP it's annoying that WM_QUERYENDSESSION doesn't reveal it's "critical shutdown",
        //   so unless something stops it we'll start saving the configuration and if we don't finish within 5s
        //   Windows kills the process and the configuration is lost; theoretically, making a copy each during every shutdown would solve it,
        //   but XP rarely loses configuration,
        //   on XP, regardless of WM_QUERYENDSESSION's return value (even if no response comes within 5s,
        //   e.g. a prompt asking to cancel ongoing disk operations), WM_ENDSESSION is still sent,
        //   so we don't save configuration in WM_ENDSESSION, only perform the worst-case cleanup
        //   (stop ongoing disk operations)
        // - on Vista+ we first back up the configuration registry key in WM_QUERYENDSESSION (5s limit),
        //   then return TRUE to continue shutdown, and the system gives us another 5s to finish in WM_ENDSESSION, which we dedicate to saving the configuration,
        //   it might not finish in time, then we get killed and the configuration is left broken;
        //   on the next start we delete it and copy the last configuration from the backup created in WM_QUERYENDSESSION;
        //   on Vista+ when closing without saving configuration, we first wait 5s in WM_QUERYENDSESSION
        //   for disk operations to finish and then another 5s here in WM_ENDSESSION

        // Experimentally determined behavior during three types of shutdowns:
        //
        // EWX_FORCE:  (since Vista the ENDSESSION_CRITICAL flag is set)
        // W2K: kill without anything
        // XP: WM_QUERYENDSESSION, without a reply: WM_ENDSESSION arrives after 5s and after another 5s a kill
        //     WM_QUERYENDSESSION returns TRUE/FALSE: WM_ENDSESSION follows, kill after 5s
        // Win7-10: WM_QUERYENDSESSION, if there is no response: in 5s -> kill
        // +Vista   WM_QUERYENDSESSION returns TRUE/FALSE: WM_ENDSESSION will follow, then a kill after 5s
        //
        // EWX_FORCEIFHUNG:  (when the ENDSESSION_CRITICAL flag is not set)
        // W2K: behaves like Log Off from the Start menu
        // XP: same as W2K: Log Off from the Start menu
        // Win7-10: WM_QUERYENDSESSION, if there is no response in 5s: a black screen and Kill/Cancel (Cancel aborts the shutdown)
        // +Vista   WARNING: if the main window is not disabled (no parent message box or wait window) it kills after 5s,
        //          WM_QUERYENDSESSION returns TRUE/FALSE: WM_ENDSESSION follows,
        //                                               after 5s a black screen Kill/Cancel (Cancel aborts the shutdown)
        //
        // Log Off from the Start menu:
        // W2K: WM_QUERYENDSESSION, after 5s a message box Kill/Cancel (Cancel aborts the shutdown),
        //      WM_QUERYENDSESSION returns TRUE -> WM_ENDSESSION arrives, after 5s a Kill/Cancel message box (Cancel acts like Kill)
        //      WM_QUERYENDSESSION returns FALSE - aborts shutdown
        // XP: same as W2K
        // Win7-10: WM_QUERYENDSESSION, if there is no response: after 5s a black screen with Kill/Cancel (Cancel aborts the shutdown),
        // +Vista   WM_QUERYENDSESSION returns TRUE: WM_ENDSESSION arrives,
        //                                         after 5s a black screen with Kill/Cancel (Cancel aborts the shutdown)
        //          WM_QUERYENDSESSION returns FALSE: immediately shows a black screen with Kill/Cancel (Cancel aborts the shutdown)

        // see above for "forced shutdown" description; give the user a chance to stop the shutdown manually,
        // if they refuse, they can at least cancel running disk operations and will only lose configuration saving
        if (!SaveCfgInEndSession && !WaitInEndSession && WindowsVistaAndLater &&
            (lParam & ENDSESSION_CRITICAL) == 0)
        {
            if (ProgressDlgArray.RemoveFinishedDlgs() > 0)
            {
                WCHAR blockReason[MAX_STR_BLOCKREASON];
                if (HLanguage != NULL &&
                    LoadStringW(HLanguage, IDS_BLOCKSHUTDOWNDISKOPER, blockReason, _countof(blockReason)))
                {
                    MyShutdownBlockReasonCreate(HWindow, blockReason);
                }

                if (SalMessageBox(HWindow, LoadStrU8(IDS_FORCEDSHUTDOWNDISKOPER),
                                  SALAMANDER_TEXT_VERSION, MB_YESNO | MB_ICONQUESTION) == IDYES)
                {
                    ProgressDlgArray.PostCancelToAllDlgs(); // dialogs and workers run in their own threads, they may exit
                    while (ProgressDlgArray.RemoveFinishedDlgs() > 0)
                        Sleep(200); // wait until disk operations cancel
                }

                MyShutdownBlockReasonDestroy(HWindow);
            }
            else
                SalMessageBox(HWindow, LoadStrU8(IDS_FORCEDSHUTDOWN), SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONINFORMATION);
            // unfortunately there's no way to tell whether shutdown is still running or the user
            // has cancelled it (black full screen window on Win7). If not, the OS kills the app; we
            // already warned the user, nothing more to do.
            // Disk operations may still be running; if they don't get canceled, files remain in an
            // incomplete state, e.g. during copying the full file size is allocated but the content is not
            // copied, just filled with zeros, and the configuration won't be saved.
            return 0;
        }

        if (!SaveCfgInEndSession) // configuration should not be saved (handled later)
        {                         // WaitInEndSession or XP "critical shutdown": wait for disk operations to complete (if any are running)
            if (!WindowsVistaAndLater && ProgressDlgArray.RemoveFinishedDlgs() > 0)
                ProgressDlgArray.PostCancelToAllDlgs(); // dialogs and workers run in their own threads; there is a chance that they might exit

            while (ProgressDlgArray.RemoveFinishedDlgs() > 0)
                Sleep(200);
            return 0; // let the software close
        }

        if ((lParam & ENDSESSION_CRITICAL) == 0) // theoretically cannot happen (SaveCfgInEndSession is always TRUE)
        {
            TRACE_E("WM_ENDSESSION: unexpected SaveCfgInEndSession: it is not ENDSESSION_CRITICAL!");
            return 0;
        }

        // break; // this break is not missing! only "critical shutdown" (including log off) continues below to save configuration
    }
    case WM_QUERYENDSESSION:
    case WM_USER_CLOSE_MAINWND:
    case WM_USER_FORCECLOSE_MAINWND:
    {
        CALL_STACK_MESSAGE1("WM_USER_CLOSE_MAINWND::1");

        // feature 540: inside a menu loop the close would be refused below (SalamanderBusy) and lost - end the
        // menu and close after it
        if ((uMsg == WM_USER_CLOSE_MAINWND || uMsg == WM_USER_FORCECLOSE_MAINWND) &&
            SalMenuLoopPostAfter(HWindow, uMsg, wParam, lParam))
            return 0;

        DWORD msgArrivalTime = GetTickCount(); // critical shutdown lasts 5s + 5s; if exceeded, we are killed, so we measure the time

        // feature 080: the question stage of an installer's close request (Restart Manager);
        // contract: specs/080-restart-manager-upgrade/contracts/close-request.md C2.
        // Decide only - nothing is closed, stopped, saved, shown or marked busy here; the work
        // is done when WM_ENDSESSION confirms that everybody agreed (the execute stage re-enters
        // this block with CloseAppExecuting set and runs the code below as an ordinary,
        // non-critical session request, with UnattendedClose forbidding every prompt).
        if (uMsg == WM_QUERYENDSESSION && !CloseAppExecuting)
        {
            CloseAppAgreed = FALSE; // a new request supersedes whatever was pending
            if (SalIsCloseAppRequest(lParam, GetSystemMetrics(SM_SHUTTINGDOWN) != 0))
            {
                CSalCloseAppDecision decision = DecideCloseApp();
                CloseAppAgreed = decision == scadAgree;
                TRACE_I("WM_QUERYENDSESSION: an installer asks us to close: " << SalCloseAppDecisionName(decision));
                return CloseAppAgreed;
            }
        }

        if (uMsg == WM_QUERYENDSESSION)
        {
            TRACE_I("WM_QUERYENDSESSION: message received");
            SaveCfgInEndSession = FALSE;
            WaitInEndSession = FALSE;

            if ((lParam & ENDSESSION_CRITICAL) != 0)
            {
                // precaution against WM_ENDSESSION being triggered from the code handling IdleCheckClipboard
                // when OnEnterIdle() and CannotCloseSalMainWnd were TRUE (WM_ENDSESSION would refuse to run)
                // the program is about to terminate; handling IDLE makes no sense here, and it only causes delays
                DisableIdleProcessing = TRUE;
            }
        }

        // Windows XP: during critical shutdown they don't set ENDSESSION_CRITICAL, W2K: during critical
        // shutdown they don't even send WM_QUERYENDSESSION, see above at WM_ENDSESSION

        // Vista+: endAfterCleanup: TRUE = critical shutdown (killed within 5s) cannot be refused, the app
        // will 100% terminate, so perform at least the worst-case cleanup: cancel ongoing disk operations
        // (stopping searches and closing Find windows and viewers is pointless, just read)
        BOOL endAfterCleanup = FALSE;

        if (!CanClose)
        {
            if (CanCloseButInEndSuspendMode &&
                (uMsg == WM_QUERYENDSESSION || uMsg == WM_ENDSESSION))
            { // CanClose is FALSE only because of window activation; it doesn't prevent shutdown
            }
            else // "startup not completed" or "window close postponed until activation", exit now
            {
                if (uMsg == WM_QUERYENDSESSION)
                    TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: CanClose is FALSE");
                if (uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0)
                    endAfterCleanup = TRUE; // cannot be refused -> perform minimal cleanup
                else
                    return 0; // refuse close/shutdown/logoff; a forced shutdown will be detected in WM_ENDSESSION
            }
        }

        if (!endAfterCleanup && CannotCloseSalMainWnd)
        {
            TRACE_E("WM_USER_CLOSE_MAINWND: CannotCloseSalMainWnd == TRUE!");
            if (uMsg == WM_QUERYENDSESSION)
                TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: CannotCloseSalMainWnd is TRUE");
            if (uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0)
                endAfterCleanup = TRUE; // cannot be refused -> perform minimal cleanup
            else
                return 0; // refuse close/shutdown/logoff; a forced shutdown will be detected in WM_ENDSESSION
        }

        if (!endAfterCleanup && uMsg != WM_ENDSESSION)
        { // with WM_ENDSESSION the busy state was set in WM_QUERYENDSESSION, skip the test
            if (!SalamanderBusy)
            {
                SalamanderBusy = TRUE; // already BUSY, continue processing WM_USER_CLOSE_MAINWND
                LastSalamanderIdleTime = GetTickCount();
            }
            else
            {
                if (uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0)
                    endAfterCleanup = TRUE; // cannot be refused -> perform minimal cleanup
                else
                {
                    if (LockedUIReason != NULL && HasLockedUI() && !UnattendedClose) // feature 080: nothing is shown during an unattended close
                        SalMessageBox(HWindow, LockedUIReason, SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONINFORMATION);
                    else
                        TRACE_E("WM_USER_CLOSE_MAINWND: SalamanderBusy == TRUE!");
                    if (uMsg == WM_QUERYENDSESSION)
                        TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: SalamanderBusy is TRUE");
                    return 0; // refuse close/shutdown/logoff; a forced shutdown will be detected in WM_ENDSESSION
                }
            }
        }

        if (!endAfterCleanup && AlreadyInPlugin > 0)
        {
            TRACE_E("WM_USER_CLOSE_MAINWND: AlreadyInPlugin > 0!");
            if (uMsg == WM_QUERYENDSESSION)
                TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: AlreadyInPlugin > 0");
            if (uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0)
                endAfterCleanup = TRUE; // cannot be refused -> perform minimal cleanup
            else                        // cannot unload the plugin while we are in it!
                return 0;               // refuse close/shutdown/logoff; a forced shutdown will be detected in WM_ENDSESSION
        }

        // if OnClose confirmation is enabled, ask the user to confirm closing the program
        if (uMsg == WM_USER_CLOSE_MAINWND && Configuration.CnfrmOnSalClose)
        {
            MSGBOXEX_PARAMS params;
            memset(&params, 0, sizeof(params));
            params.HParent = HWindow;
            params.Flags = MSGBOXEX_YESNO | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_ICONQUESTION | MSGBOXEX_SILENT | MSGBOXEX_HINT;
            params.Caption = LoadStrU8(IDS_QUESTION);
            params.Text = LoadStrU8(IDS_CANCLOSESALAMANDER);
            params.CheckBoxText = LoadStrU8(IDS_DONTSHOWAGAINCS);
            BOOL dontShow = !Configuration.CnfrmOnSalClose;
            params.CheckBoxValue = &dontShow;
            int ret = SalMessageBoxEx(&params);
            Configuration.CnfrmOnSalClose = !dontShow;

            if (ret != IDYES)
                return 0;
        }

        // we have some dialogs with disk operations running
        WCHAR blockReason[MAX_STR_BLOCKREASON];
        if (ProgressDlgArray.RemoveFinishedDlgs() > 0)
        {
            if ((uMsg == WM_QUERYENDSESSION || uMsg == WM_ENDSESSION) && (lParam & ENDSESSION_CRITICAL) != 0)
            {                                               // "critical shutdown" (including log off) = no time to discuss, cancel everything so
                                                            // no "unfinished" mess remains on disk
                if (uMsg == WM_QUERYENDSESSION)             // cancel only upon the first critical shutdown message
                    ProgressDlgArray.PostCancelToAllDlgs(); // dialogs and workers run in their own threads, there is a chance that they may exit
            }
            else // report it in a window and wait for everything to finish; WM_ENDSESSION cannot arrive here
            {
                if (UnattendedClose)
                { // feature 080: nobody can answer the "Exiting" dialog and the installer does not wait for disk
                    // operations - refuse; DecideCloseApp() has just ruled this out, so only a race gets here
                    TRACE_I("WM_QUERYENDSESSION: unattended close abandoned: disk operations are running");
                    return 0;
                }
                if (uMsg == WM_QUERYENDSESSION && HLanguage != NULL &&
                    LoadStringW(HLanguage, IDS_BLOCKSHUTDOWNDISKOPER, blockReason, _countof(blockReason)))
                {
                    MyShutdownBlockReasonCreate(HWindow, blockReason);
                }
                CExitingOpenSal dlg(HWindow);
                INT_PTR res = dlg.Execute();
                if (uMsg == WM_QUERYENDSESSION)
                    MyShutdownBlockReasonDestroy(HWindow);
                if (res == IDCANCEL)
                {
                    if (uMsg == WM_QUERYENDSESSION)
                        TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: user rejects to close all disk operation progress dialogs");
                    // the user does not want to exit yet
                    return 0; // refuse closing/shutdown/logoff; any "forced shutdown" will be detected later in WM_ENDSESSION
                }
                UpdateWindow(HWindow);
            }
        }

        // critical shutdown cannot be refused; alternative solution: don't save the configuration, do only
        // the bare minimum cleanup and then terminate the app (the system may kill us sooner, current mode: kill within 5s),
        // for simplicity we do not proceed with closing Find and viewer windows, the first is unnecessary,
        // the second would be nice (temporary files in TEMP would vanish)
        if (endAfterCleanup)
        { // always true: uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0
            // wait up to five seconds from receiving WM_QUERYENDSESSION for disk operations to finish
            while (ProgressDlgArray.RemoveFinishedDlgs() > 0 &&
                   GetTickCount() - msgArrivalTime <= QUERYENDSESSION_TIMEOUT - 200)
                Sleep(200);
            WaitInEndSession = TRUE;
            return TRUE; // continue to WM_ENDSESSION where we will either finish or be killed while waiting
        }

        int i = 0;
        TDirectArray<HWND> destroyArray(10, 5); // array of windows to destroy
        if (uMsg != WM_ENDSESSION)
        {
            BeginStopRefresh(); // we no longer want any panel refreshes

            // gather all Find windows
            FindDialogQueue.AddToArray(destroyArray);
        }

        CALL_STACK_MESSAGE1("WM_USER_CLOSE_MAINWND::2");

        if (uMsg != WM_ENDSESSION)
        {
            HCURSOR hOldCursor = NULL;
            CWaitWindow closingFindWin(HWindow, IDS_CLOSINGFINDWINDOWS, FALSE, ooStatic);
            BOOL showCloseFindWin = destroyArray.Count > 0;
            if (showCloseFindWin)
            {
                if (uMsg == WM_QUERYENDSESSION && HLanguage != NULL &&
                    LoadStringW(HLanguage, IDS_BLOCKSHUTDOWNFINDFILES, blockReason, _countof(blockReason)))
                {
                    MyShutdownBlockReasonCreate(HWindow, blockReason);
                }

                hOldCursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
                closingFindWin.Create();
                EnableWindow(HWindow, FALSE);
            }

            // ask whether Find windows can be closed; running searches will be stopped if requested
            BOOL endProcessing = FALSE;
            for (i = 0; i < destroyArray.Count; i++)
            {
                if (IsWindow(destroyArray[i])) // if the window still exists
                {
                    BOOL canclose = TRUE; // in case the upcoming SendMessage fails

                    WindowsManager.CS.Enter(); // we do not want any changes to WindowsManager
                    CFindDialog* findDlg = (CFindDialog*)WindowsManager.GetWindowPtr(destroyArray[i]);
                    if (findDlg != NULL) // if the window still exists, we send it a close query (otherwise it is pointless)
                    {
                        BOOL myPost = findDlg->StateOfFindCloseQuery == sofcqNotUsed;
                        if (myPost) // if this is not nesting (maybe possible, not verified but unlikely)
                        {
                            findDlg->StateOfFindCloseQuery = sofcqSentToFind;
                            PostMessage(destroyArray[i], WM_USER_QUERYCLOSEFIND, 0,
                                        UnattendedClose || // feature 080: never "stop searching?" - DecideCloseApp() has just made sure nothing is searching
                                            uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0); // during critical shutdown we don't ask, we just cancel
                        }
                        BOOL cont = TRUE;
                        while (cont)
                        {
                            cont = FALSE;
                            WindowsManager.CS.Leave();
                            // pretend we are responding software by pumping messages
                            MSG msg;
                            // feature 154: wide, as the thread's main loop (093) - the code-page form turned a character
                            // typed meanwhile into a Unicode field and outside the layout's code page into '?'
                            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
                            {
                                TranslateMessage(&msg);
                                DispatchMessageW(&msg);
                            }
                            // give the Find thread some time to react
                            Sleep(50);
                            // time to check whether our query has been answered
                            WindowsManager.CS.Enter(); // no changes to WindowsManager allowed
                            findDlg = (CFindDialog*)WindowsManager.GetWindowPtr(destroyArray[i]);
                            if (findDlg != NULL) // handle only if the window still exists (otherwise it is pointless)
                            {
                                if (findDlg->StateOfFindCloseQuery == sofcqCanClose ||
                                    findDlg->StateOfFindCloseQuery == sofcqCannotClose)
                                { // decision made, we are done
                                    if (findDlg->StateOfFindCloseQuery == sofcqCannotClose)
                                        canclose = FALSE;
                                    if (myPost)
                                        findDlg->StateOfFindCloseQuery = sofcqNotUsed;
                                }
                                else
                                    cont = TRUE; // keep waiting for a response from the Find thread
                            }
                        }
                    }
                    WindowsManager.CS.Leave();

                    if (!canclose)
                    {
                        if (uMsg == WM_QUERYENDSESSION)
                        {
                            TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: unable to close all Find windows");
                            MyShutdownBlockReasonDestroy(HWindow);
                        }
                        if (uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0)
                        {
                            // EndStopRefresh(); // during critical shutdown we don't end stop-refresh (refreshes are sent to panels)
                            endAfterCleanup = TRUE; // cannot be refused -> perform minimal cleanup
                        }
                        else
                        {
                            EndStopRefresh();
                            endProcessing = TRUE;
                        }
                        break;
                    }
                }
            }

            if (showCloseFindWin)
            {
                EnableWindow(HWindow, TRUE);
                DestroyWindow(closingFindWin.HWindow);
                SetCursor(hOldCursor);
            }

            if (endProcessing)
                return 0; // refuse close/shutdown/logoff; a forced shutdown will be detected later in WM_ENDSESSION

            // let Find windows close in their own thread
            // not done during critical shutdown: closing Find windows is pointless (column widths,
            // window size and a few other minor things won't be saved, but we ignore that)
            // note: the !endAfterCleanup check here is unnecessary because outside critical shutdown
            // endAfterCleanup is always FALSE
            if (uMsg != WM_QUERYENDSESSION || (lParam & ENDSESSION_CRITICAL) == 0) // mimo criticky shutdown
            {
                for (i = 0; i < destroyArray.Count; i++)
                {
                    if (IsWindow(destroyArray[i])) // if the window still exists
                        SendMessage(destroyArray[i], WM_USER_CLOSEFIND, 0, 0);
                }
            }

            if (showCloseFindWin && !endAfterCleanup && uMsg == WM_QUERYENDSESSION)
                MyShutdownBlockReasonDestroy(HWindow);

            if (!endAfterCleanup)
            {
                // close viewer windows (they are not child windows -> WM_DESTROY is not sent automatically)
                // we also do this during critical shutdown so TEMP files get cleaned up,
                // which might otherwise be harmful (e.g. a viewer with a decrypted file starts
                // shredding the temporary file after closing and the system kills us during shredding).
                // A better approach is to shred properly after system restart, handled in DeleteTmpCopy() method;
                // shredding does not happen during critical shutdown
                // feature 515 (review 3): marked as the exit's - a viewer inside one of its own boxes ends
                // also a box with only OK, else this short wait runs out and its thread is ended unclosed
                ViewerWindowQueue.BroadcastMessage(WM_CLOSE, 0, VIEWER_WMCLOSE_PROGRAMEXIT);

                // add a delay before calling plugin unload  - if there are Find windows or the internal viewer
                // they have time to close here (they might hold Encrypt files)
                int winsCount = ViewerWindowQueue.GetWindowCount() + FindDialogQueue.GetWindowCount();
                int timeOut = 3;
                while (winsCount > 0 && timeOut--)
                {
                    Sleep(100);
                    int c = ViewerWindowQueue.GetWindowCount() + FindDialogQueue.GetWindowCount();
                    if (winsCount > c) // windows are still closing; wait at least another 300 ms
                    {
                        winsCount = c;
                        timeOut = 3;
                    }
                }
            }
        }

        // a critical shutdown cannot be refused; workaround: skip saving the configuration,
        // perform the bare minimum cleanup and then exit the software (the system may kill us earlier, current mode: kill within 5s),
        if (endAfterCleanup)
        {
            // always true: uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0
            // wait up to five seconds from WM_QUERYENDSESSION for disk operations to finish
            while (ProgressDlgArray.RemoveFinishedDlgs() > 0 &&
                   GetTickCount() - msgArrivalTime <= QUERYENDSESSION_TIMEOUT - 200)
                Sleep(200);

            WaitInEndSession = TRUE;
            return TRUE; // continue to WM_ENDSESSION where we finish or are killed if we wait longer
        }

        if (uMsg == WM_QUERYENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0) // this applies to Vista+
        {
            BOOL cfgOK = FALSE;
            if (SALAMANDER_ROOT_REG != NULL)
            {
                // ensure exclusive access to the configuration in the registry
                LoadSaveToRegistryMutex.Enter();

                HKEY salamander;
                if (OpenKeyAux(NULL, SalCfgBaseKey(), SALAMANDER_ROOT_REG, salamander))
                {
                    DWORD saveInProgress;
                    if (SalCfgSessionMaySave(CfgSessionReadOnly) && // feature 473 (review 4): a read-only session saves nothing - no backup either
                        !GetValueAux(NULL, salamander, SALAMANDER_SAVE_IN_PROGRESS, REG_DWORD, &saveInProgress, sizeof(DWORD)))
                    { // configuration is not corrupted
                        cfgOK = TRUE;
                    }
                    CloseKeyAux(salamander);
                }
                if (!cfgOK)
                    LoadSaveToRegistryMutex.Leave(); // done with the configuration; exit the section
                                                     // NOTE: LoadSaveToRegistryMutex.Leave() is called again in WM_ENDSESSION after saving the config (see below)
            }

            BOOL backupOK = FALSE;
            if (cfgOK) // old configuration seems OK; back it up in case saving the new configuration fails
            {
                char backup[200];
                sprintf_s(backup, "%s.backup.63A7CD13", SALAMANDER_ROOT_REG); // "63A7CD13" prevents the key name from matching a user key
                SHDeleteKey(SalCfgBaseKey(), backup);                       // delete the old backup if one exists
                HKEY salBackup;
                if (!OpenKeyAux(NULL, SalCfgBaseKey(), backup, salBackup)) // check that no backup exists
                {
                    if (CreateKeyAux(NULL, SalCfgBaseKey(), backup, salBackup)) // create a key for the backup
                    {
                        // I tried RegCopyTree (without KEY_ALL_ACCESS it failed) and it was as fast as SHCopyKey
                        if (SHCopyKey(SalCfgBaseKey(), SALAMANDER_ROOT_REG, salBackup, 0) == ERROR_SUCCESS)
                        { // creating the backup
                            DWORD copyIsOK = 1;
                            if (SetValueAux(NULL, salBackup, SALAMANDER_COPY_IS_OK, REG_DWORD, &copyIsOK, sizeof(DWORD)))
                                backupOK = TRUE;
                        }
                        CloseKeyAux(salBackup);
                    }
                }
                else
                    CloseKeyAux(salBackup);
                if (!backupOK)
                    LoadSaveToRegistryMutex.Leave(); // done with the configuration; exit the section
            }

            // wait up to five seconds from WM_QUERYENDSESSION for disk operations to finish
            while (ProgressDlgArray.RemoveFinishedDlgs() > 0 &&
                   GetTickCount() - msgArrivalTime <= QUERYENDSESSION_TIMEOUT - 200)
                Sleep(200);

            if (backupOK)                   // backup done, configuration will be saved in WM_ENDSESSION,
                SaveCfgInEndSession = TRUE; // if we get killed during it, the configuration will load from the backup
            else
            {
                // EndStopRefresh();  // during critical shutdown we don't end stop-refresh (refreshes are sent to panels)
                WaitInEndSession = TRUE; // backup failed, we won't risk saving the configuration
            }
            return TRUE; // we want 5s in WM_ENDSESSION, so return TRUE
        }

        if ((uMsg == WM_QUERYENDSESSION || uMsg == WM_ENDSESSION) && HLanguage != NULL &&
            LoadStringW(HLanguage, IDS_BLOCKSHUTDOWNSAVECFG, blockReason, _countof(blockReason)))
        {
            MyShutdownBlockReasonCreate(HWindow, blockReason);
        }

        HCURSOR hOldCursor = NULL;
        CWaitWindow analysing(HWindow, IDS_SAVINGCONFIGURATION, FALSE, ooStatic, TRUE);
        HWND oldPluginMsgBoxParent = PluginMsgBoxParent;
        BOOL shutdown = uMsg == WM_QUERYENDSESSION || uMsg == WM_ENDSESSION;
        if (shutdown) // during shutdown/log-off/restart show a wait window for all Saves (including plugins) and process the message loop (so we aren't marked as "not responding" and killed early)
        {
            // start a thread that will handle registry work while saving the configuration;
            // meanwhile this (main) thread will pump messages in the message loop
            RegistryWorkerThread.StartThread();

            hOldCursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
            analysing.SetProgressMax(7 /* number from CMainWindow::SaveConfig() -- MUST stay in sync! */ +
                                     Plugins.GetPluginSaveCount()); // minus one so they can enjoy a viewing 100%
            analysing.Create();
            GlobalSaveWaitWindow = &analysing;
            GlobalSaveWaitWindowProgress = 0;
            EnableWindow(HWindow, FALSE);

            // SaveConfiguration of plugins will be called too -> parent must be set for their message boxes
            PluginMsgBoxParent = analysing.HWindow;
        }

        // declare a "critical shutdown" so all routines should respect it and terminate everything as quickly as possible
        CriticalShutdown = uMsg == WM_ENDSESSION && (lParam & ENDSESSION_CRITICAL) != 0;

        // unload all plugins (paths in panels may point to fixed drives)
        SetDoNotLoadAnyPlugins(TRUE); // for now due to thumbnails
        if (!Plugins.UnloadAll(shutdown ? analysing.HWindow : HWindow))
        {
            SetDoNotLoadAnyPlugins(FALSE);

            if (uMsg == WM_QUERYENDSESSION)
                TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: unable to unload all plugins");

        EXIT_WM_USER_CLOSE_MAINWND:
            if (shutdown)
            {
                GlobalSaveWaitWindow = NULL;
                GlobalSaveWaitWindowProgress = 0;
                EnableWindow(HWindow, TRUE);
                PluginMsgBoxParent = oldPluginMsgBoxParent;
                DestroyWindow(analysing.HWindow);
                SetCursor(hOldCursor);

                // stop the thread that handled registry work during configuration saving...
                RegistryWorkerThread.StopThread();
            }
            if (uMsg == WM_QUERYENDSESSION || uMsg == WM_ENDSESSION)
                MyShutdownBlockReasonDestroy(HWindow);

            if (uMsg != WM_ENDSESSION) // during critical shutdown we don't end stop-refresh (refreshes are sent to the panels)
            {
                EndStopRefresh();
                return 0; // refuse close/shutdown/logoff; any "forced shutdown" will be detected in WM_ENDSESSION
            }
            else
            {
                // wait for disk operations to finish; the drive system might kill our process before that
                while (ProgressDlgArray.RemoveFinishedDlgs() > 0)
                    Sleep(200);
                CriticalShutdown = FALSE; // just to be safe
                return 0;                 // application exit
            }
        }

        // if CShellExecuteWnd windows exist, offer to abort closing or send a bug report and terminate
        char reason[BUG_REPORT_REASON_MAX]; // problem reason + list of windows (multiline)
        strcpy(reason, "Some faulty shell extension has locked our main window.");
        if (EnumCShellExecuteWnd(shutdown ? analysing.HWindow : HWindow,
                                 reason + (int)strlen(reason), BUG_REPORT_REASON_MAX - ((int)strlen(reason) + 1)) > 0)
        {
            // ask whether Salamander should continue or generate a bug report
            if (CriticalShutdown || // during critical shutdown there's no point in asking anything, let the system terminate us quietly
                UnattendedClose ||  // feature 080: nobody to ask - keep running (the same branch as "Continue")
                SalMessageBox(shutdown ? analysing.HWindow : HWindow,
                              LoadStrU8(IDS_SHELLEXTBREAK3), SALAMANDER_TEXT_VERSION,
                              MSGBOXEX_CONTINUEABORT | MB_ICONINFORMATION) != IDABORT)
            {
                if (uMsg == WM_QUERYENDSESSION)
                    TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: some faulty shell extension has locked our main window");
                goto EXIT_WM_USER_CLOSE_MAINWND; // we should continue
            }

            // and break here
            strcpy(BugReportReasonBreak, reason);
            TaskList.FireEvent(TASKLIST_TODO_BREAK, GetCurrentProcessId());
            // freeze this thread
            while (1)
                Sleep(1000);
        }

        CALL_STACK_MESSAGE1("WM_USER_CLOSE_MAINWND::3");

        // ask the panels whether we can exit
        if (LeftPanel != NULL && RightPanel != NULL)
        {
            // feature 244: a running quick search ends before the panels close their paths
            LeftPanel->QFEndAtPathChange();
            RightPanel->QFEndAtPathChange();
            // feature 454 (SC-004, review 12): the tree's focus is taken while the listings still exist
            // (closing the paths releases them before the configuration is saved)
            LeftPanel->TreeCaptureState();
            RightPanel->TreeCaptureState();
            BOOL canClose = FALSE;
            BOOL detachFS1, detachFS2;
            if (LeftPanel->PrepareCloseCurrentPath(shutdown ? analysing.HWindow : LeftPanel->HWindow, TRUE, FALSE, detachFS1, FSTRYCLOSE_UNLOADCLOSEFS /* unnecessary - plugins (including FS) already unloaded */))
            {
                if (RightPanel->PrepareCloseCurrentPath(shutdown ? analysing.HWindow : RightPanel->HWindow, TRUE, FALSE, detachFS2, FSTRYCLOSE_UNLOADCLOSEFS /* unnecessary - plugins (including FS) already unloaded */))
                {
                    canClose = TRUE; // close both panels at the same time or none
                    if (RightPanel->UseSystemIcons || RightPanel->UseThumbnails)
                        RightPanel->SleepIconCacheThread();
                    RightPanel->CloseCurrentPath(shutdown ? analysing.HWindow : RightPanel->HWindow, FALSE, detachFS2, FALSE, FALSE, TRUE); // close the right panel

                    // protect the list box from errors caused by redraw requests (we just cut its data)
                    RightPanel->ListBox->SetItemsCount(0, 0, 0, TRUE);
                    RightPanel->SelectedCount = 0;
                    // If WM_USER_UPDATEPANEL is delivered, the panel contents are redrawn
                    // and scroll bars adjusted. The message loop may deliver it when creating
                    // a message box. Otherwise the panel would appear unchanged and the message
                    // would be removed from the queue.
                    PostMessage(RightPanel->HWindow, WM_USER_UPDATEPANEL, 0, 0);
                }
                if (canClose)
                {
                    if (LeftPanel->UseSystemIcons || LeftPanel->UseThumbnails)
                        LeftPanel->SleepIconCacheThread();
                    LeftPanel->CloseCurrentPath(shutdown ? analysing.HWindow : LeftPanel->HWindow, FALSE, detachFS1, FALSE, FALSE, TRUE); // close the left panel

                    // Protect the list box from errors caused by redraw requests (after we just cut the data)
                    LeftPanel->ListBox->SetItemsCount(0, 0, 0, TRUE);
                    LeftPanel->SelectedCount = 0;
                    // If WM_USER_UPDATEPANEL is delivered, the panel contents are redrawn
                    // and scroll bars adjusted. The message loop may deliver it when creating
                    // a message box. Otherwise the panel would appear unchanged and the message
                    // would be removed from the queue.
                    PostMessage(LeftPanel->HWindow, WM_USER_UPDATEPANEL, 0, 0);
                }
                else
                    LeftPanel->CloseCurrentPath(shutdown ? analysing.HWindow : LeftPanel->HWindow, TRUE, detachFS1, FALSE, FALSE, TRUE); // cancel closing the left panel
            }
            if (!canClose)
            {
                SetDoNotLoadAnyPlugins(FALSE);
                if (uMsg == WM_QUERYENDSESSION)
                    TRACE_I("WM_QUERYENDSESSION: cancelling shutdown: unable to close paths in panels");
                goto EXIT_WM_USER_CLOSE_MAINWND; // panels cannot be closed
            }
        }

        CALL_STACK_MESSAGE1("WM_USER_CLOSE_MAINWND::4");

        // !!! WARNING: from this point (until DestroyWindow) no interruption must occur,
        // if the window opens up, the user would find both panels empty (listing released).
        // This is already violated during Shutdown / Log Off / Restart because we must distribute
        // messages, otherwise we are considered "not responding" and the system kills us prematurely.

        if (StrICmp(Configuration.SLGName, Configuration.LoadedSLGName) != 0) // if the user changed Salamander's language
        {
            Plugins.ClearLastSLGNames(); // so that a new fallback language will be selected for all plugins if needed
            Configuration.UseAsAltSLGInOtherPlugins = FALSE;
            Configuration.AltPluginSLGName[0] = 0;
        }

        if (Configuration.AutoSave)
            SaveConfig();

        if (uMsg == WM_ENDSESSION)
            LoadSaveToRegistryMutex.Leave(); // pairs with Enter() called when WM_QUERYENDSESSION was received

        if (shutdown)
        {
            GlobalSaveWaitWindow = NULL;
            GlobalSaveWaitWindowProgress = 0;
            EnableWindow(HWindow, TRUE);
            PluginMsgBoxParent = oldPluginMsgBoxParent;
            DestroyWindow(analysing.HWindow);
            SetCursor(hOldCursor);

            // stop the thread that handled registry work during configuration saving...
            RegistryWorkerThread.StopThread();
        }

        CALL_STACK_MESSAGE1("WM_USER_CLOSE_MAINWND::5");

        DiskCache.PrepareForShutdown(); // clean any empty tmp directories from disk

        //      if (TipOfTheDayDialog != NULL)
        //        DestroyWindow(TipOfTheDayDialog->HWindow);  // the dialog already saved its data (transfer happens there at runtime)

        MainWindowCS.SetClosed();

        CanDestroyMainWindow = TRUE; // it's now safe to call DestroyWindow on MainWindow

        DestroyWindow(HWindow);

        // WM_QUERYENDSESSION and WM_ENDSESSION: all Windows versions kill the process as soon as
        // the main window is destroyed during shutdown, so the following code is dead code in that case.
        // feature 080: NOT so when an installer asked us to close (the execute stage, see
        // WM_ENDSESSION): nobody kills us, the process ends by itself - WM_DESTROY posted the quit
        // message. From here on only globals and locals may be touched.

        CriticalShutdown = FALSE; // just to be safe

        if (uMsg == WM_QUERYENDSESSION)
        {
            TRACE_I("WM_QUERYENDSESSION: allowing shutdown...");
            // main window already closed - nobody to deliver WM_ENDSESSION to, neither WaitInEndSession
            // and SaveCfgInEndSession needs to be set
            return TRUE; // if it gets this far, allow the shutdown
        }
        return 0; // return value for WM_USER_CLOSE_MAINWND, WM_USER_FORCECLOSE_MAINWND and WM_ENDSESSION
    }

    case WM_ERASEBKGND:
    {
        /*
      HDC dc = (HDC)wParam;
      HPEN oldPen = (HPEN)SelectObject(dc, BtnFacePen);
      MoveToEx(dc, 0, 0, NULL);
      LineTo(dc, 0, WindowHeight - 1);
      LineTo(dc, WindowWidth - 1, WindowHeight - 1);
      LineTo(dc, WindowWidth - 1, 0);
      SelectObject(dc, oldPen);
*/
        return TRUE;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT ps;

        HDC dc = HANDLES(BeginPaint(HWindow, &ps));
        HPEN oldPen = (HPEN)SelectObject(dc, BtnShadowPen);

        RECT r;
        if (TopToolBar->HWindow != NULL)
        {
            MoveToEx(dc, 0, 0, NULL);
            LineTo(dc, WindowWidth + 1, 0);
            SelectObject(dc, BtnHilightPen);
            MoveToEx(dc, 0, 1, NULL);
            LineTo(dc, WindowWidth + 1, 1);
        }

        if (PanelsHeight > 0)
        {
            r.left = SplitPositionPix;
            r.top = TopRebarHeight;
            r.right = SplitPositionPix + MainWindow->GetSplitBarWidth();
            //        SelectObject(dc, shadowPen);
            //        MoveToEx(dc, r.left, r.top, NULL);
            //        LineTo(dc, r.right, r.top);
            //        SelectObject(dc, lightPen);
            //        MoveToEx(dc, r.left, r.top + 1, NULL);
            //        LineTo(dc, r.right, r.top + 1);
            r.bottom = r.top + PanelsHeight;
            FillRect(dc, &r, HDialogBrush);

            SelectObject(dc, BtnFacePen);
            MoveToEx(dc, 0, 0, NULL);
            LineTo(dc, 0, WindowHeight - 1);
            LineTo(dc, WindowWidth - 1, WindowHeight - 1);
            LineTo(dc, WindowWidth - 1, 0);
        }

        if (EditWindow->HWindow != NULL)
        {
            r.left = 0;
            r.top = TopRebarHeight + PanelsHeight;
            r.right = WindowWidth;
            r.bottom = r.top + 2;
            FillRect(dc, &r, HDialogBrush);
        }

        if (BottomToolBar->HWindow != NULL)
        {
            r.left = 0;
            r.top = TopRebarHeight + PanelsHeight + EditHeight;
            r.right = WindowWidth;
            r.bottom = r.top + 2;
            FillRect(dc, &r, HDialogBrush);
        }

        SelectObject(dc, oldPen);
        HANDLES(EndPaint(HWindow, &ps));
        return 0;
    }

    case WM_DESTROY:
    {
        if (!CanDestroyMainWindow)
        {
            // some crazy shell extension has just called DestroyWindow on Salamander's main window

            MSG msg; // flush the message queue (WMP9 buffered Enter and dismissed our OK)
            // while (PeekMessage(&msg, HWindow, 0, 0, PM_REMOVE));  // Petr: I replaced it by discarding key messages only; without TranslateMessage and DispatchMessage we risk an endless loop (discovered during unloading Automation with memory leaks; before showing the leak message box, an infinite loop occurred because WM_PAINT kept being added to the queue and we kept discarding it)
            while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
                ;

            // ask the user to send us a break report
            SalMessageBox(HWindow, LoadStrU8(IDS_SHELLEXTBREAK), SALAMANDER_TEXT_VERSION,
                          MB_OK | MB_ICONSTOP);

            // and break here
            strcpy(BugReportReasonBreak, "Some faulty shell extension destroyed our main window.");
            TaskList.FireEvent(TASKLIST_TODO_BREAK, GetCurrentProcessId());
            // freeze this thread
            // MainWindow no longer exists anyway; we would crash at the next opportunity
            while (1)
                Sleep(1000);
        }

        // notify the task list that we are exiting
        TaskList.SetProcessState(PROCESS_STATE_ENDING, NULL);

        UserMenuIconBkgndReader.EndProcessing();

        SHChangeNotifyRelease(); // we no longer accept Shell Notifications
        KillTimer(HWindow, IDT_ADDNEWMODULES);
        // feature 123: a running check for a new version is aborted (the exit never waits for the
        // network) and the notification goes without a question, as "Remind Me Later"
        KillTimer(HWindow, IDT_UPDATENOTICE);
        UpdateNoticePending = FALSE;
        UpdateCheck_Shutdown();
        UpdInstall_Shutdown(); // feature 420: a running download is abandoned too
        UpdateNotice_Close();
        HANDLES(RevokeDragDrop(HWindow));
        if (Configuration.StatusArea)
            RemoveTrayIcon();
        //--- destroy child windows
        if (EditWindow != NULL)
        {
            if (EditWindow->HWindow != NULL)
                DestroyWindow(EditWindow->HWindow);
            delete EditWindow;
            EditWindow = NULL;
        }
        if (TopToolBar != NULL)
        {
            if (TopToolBar->HWindow != NULL)
                DestroyWindow(TopToolBar->HWindow);
            delete TopToolBar;
            TopToolBar = NULL;
        }
        if (PluginsBar != NULL)
        {
            if (PluginsBar->HWindow != NULL)
                DestroyWindow(PluginsBar->HWindow);
            delete PluginsBar;
            PluginsBar = NULL;
        }
        if (MiddleToolBar != NULL)
        {
            if (MiddleToolBar->HWindow != NULL)
                DestroyWindow(MiddleToolBar->HWindow);
            delete MiddleToolBar;
            MiddleToolBar = NULL;
        }
        if (UMToolBar != NULL)
        {
            if (UMToolBar->HWindow != NULL)
                DestroyWindow(UMToolBar->HWindow);
            delete UMToolBar;
            UMToolBar = NULL;
        }
        if (HPToolBar != NULL)
        {
            if (HPToolBar->HWindow != NULL)
                DestroyWindow(HPToolBar->HWindow);
            delete HPToolBar;
            HPToolBar = NULL;
        }
        if (DriveBar != NULL)
        {
            if (DriveBar->HWindow != NULL)
                DestroyWindow(DriveBar->HWindow);
            delete DriveBar;
            DriveBar = NULL;
        }
        if (DriveBar2 != NULL)
        {
            if (DriveBar2->HWindow != NULL)
                DestroyWindow(DriveBar2->HWindow);
            delete DriveBar2;
            DriveBar2 = NULL;
        }
        if (BottomToolBar != NULL)
        {
            if (BottomToolBar->HWindow != NULL)
                DestroyWindow(BottomToolBar->HWindow);
            delete BottomToolBar;
            BottomToolBar = NULL;
        }
        if (MenuBar != NULL)
        {
            SalDestroyMenuBar(MenuBar); // feature 540
            MenuBar = NULL;
        }
        SetMessagesParent(NULL);
        PostQuitMessage(0);
        break;
    }

    case WM_USER_ICON_NOTIFY:
    {
        UINT uID = (UINT)wParam;
        if (uID != TASKBAR_ICON_ID)
            break;
        UINT uMouseMsg = (UINT)lParam;
        if (uMouseMsg == WM_LBUTTONDOWN)
        {
            if (!IsWindowVisible(HWindow))
            {
                ShowWindow(HWindow, SW_SHOW);
                if (IsIconic(HWindow))
                    ShowWindow(HWindow, SW_RESTORE);
            }
            else
            {
                SetForegroundWindow(GetLastActivePopup(HWindow));
            }
        }
        if (uMouseMsg == WM_LBUTTONDBLCLK)
        {
            if (GetActiveWindow() == HWindow)
            {
                ShowWindow(HWindow, SW_MINIMIZE);
                ShowWindow(HWindow, SW_HIDE);
            }
        }
        if (uMouseMsg == WM_RBUTTONDOWN)
        {
            /* used by the export_mnu.py script which generates salmenu.mnu for the Translator;
               keep synchronized with the InsertMenu() call below...
MENU_TEMPLATE_ITEM TaskBarIconMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_CONTEXTMENU_EXIT
  {MNTT_PE, 0
};
*/
            HMENU hMenu = CreatePopupMenu();
            SalInsertMenuU8(hMenu, 0, MF_BYPOSITION | MF_STRING, CM_EXIT, LoadStrU8(IDS_CONTEXTMENU_EXIT));

            POINT p;
            GetCursorPos(&p);

            DWORD cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_LEFTBUTTON | TPM_RIGHTBUTTON,
                                       p.x, p.y, 0, HWindow, NULL);
            DestroyMenu(hMenu);
            if (cmd != 0)
                PostMessage(HWindow, WM_COMMAND, CM_EXIT, 0);
        }
        break;
    }

#if (_MSC_VER < 1700)
    // handle messages sent from the file manager extension
    case FM_GETDRIVEINFOW:
    {
        TRACE_E("FM_GETDRIVEINFOW not implemented");
        break;
    }

    case FM_GETFILESELW:
    {
        TRACE_E("FM_GETFILESELW not implemented");
        break;
    }

    case FM_GETFILESELLFNW:
    {
        if (!GetActivePanel()->Is(ptDisk))
            return 0; // we operate only on the disk

        int index = (int)wParam;
        FMS_GETFILESELW* fs = (FMS_GETFILESELW*)lParam;
        CFilesWindow* activePanel = GetActivePanel();

        int count = activePanel->GetSelCount();
        if (count != 0)
        {
            // determine the index of the nth (index) selected item
            int totalCount = activePanel->Dirs->Count + activePanel->Files->Count;
            if (totalCount == 0 || index >= totalCount)
                return 0;
            int selectedCount = 0;
            int i;
            for (i = 0; i < totalCount; i++)
            {
                CFileData* f = (i < activePanel->Dirs->Count) ? &activePanel->Dirs->At(i) : &activePanel->Files->At(i - activePanel->Dirs->Count);
                if (f->Selected == 1)
                {
                    if (index == selectedCount)
                    {
                        index = i;
                        break;
                    }
                    selectedCount++;
                }
            }
        }
        else
        {
            index = GetActivePanel()->GetCaretIndex();
        }

        CFileData* f;
        f = (index < GetActivePanel()->Dirs->Count) ? &GetActivePanel()->Dirs->At(index) : &GetActivePanel()->Files->At(index - GetActivePanel()->Dirs->Count);

        char buff[MAX_PATH]; // WinFile FMExt szName is MAX_PATH by ABI; bound instead of overrunning (feature 027)
        lstrcpyn(buff, GetActivePanel()->GetPath(), _countof(buff));
        SalPathAppend(buff, f->Name, _countof(buff));
        MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, buff, -1, fs->szName, sizeof(fs->szName) / 2);
        fs->szName[sizeof(fs->szName) / 2 - 1] = 0;
        fs->ftTime = f->LastWrite;
        fs->dwSize = f->Size.LoDWord;
        fs->bAttr = (BYTE)f->Attr;
        return 0;
    }

    case FM_GETFOCUS:
    {
        return FMFOCUS_DIR;
    }

    case FM_GETSELCOUNT:
    {
        TRACE_E("FM_GETSELCOUNT not implemented");
        return 0;
    }

    case FM_GETSELCOUNTLFN:
    {
        if (!GetActivePanel()->Is(ptDisk))
            return 0; // we operate only on the disk

        CFilesWindow* activePanel = GetActivePanel();

        if (activePanel->Dirs->Count + activePanel->Files->Count == 0)
            return 0;
        int count = GetActivePanel()->GetSelCount();
        if (count == 0)
        {
            int index = GetActivePanel()->GetCaretIndex();
            if (index == 0 && GetActivePanel()->Dirs->Count > 0 &&
                strcmp(GetActivePanel()->Dirs->At(0).Name, "..") == 0)
                count = 0;
            else
                count = 1;
        }
        return count;
    }

    case FM_REFRESH_WINDOWS:
    {
        CFilesWindow* panel = GetActivePanel();
        if (panel != NULL && panel->Is(ptDisk))
        {
            //--- refresh directories that are not automatically refreshed
            // a change in the directory shown in the panel and preferably its subdirectories (who knows what the system does)
            PostChangeOnPathNotification(panel->GetPath(), TRUE);
        }
        break;
    }

    case FM_RELOAD_EXTENSIONS:
    {
        break;
    }
#endif // _MSC_VER < 1700

    default:
    {
        if (uMsg == TaskbarRestartMsg && Configuration.StatusArea)
            AddTrayIcon();
        if (TaskbarBtnCreatedMsg != 0 && uMsg == TaskbarBtnCreatedMsg)
            TaskBarList3.Init(HWindow);
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// feature 245: the refresh after the configuration changed in memory - what the
// Configuration dialog did after OK, shared with the settings import
//

void CCfgRefreshState::Capture()
{
    StatusArea = Configuration.StatusArea;
    PanelCaption = Configuration.ShowPanelCaption;
    PanelZoom = Configuration.ShowPanelZoom;
    PanelTabs = Configuration.PanelTabs; // feature 078
    ToolbarIconSet = Configuration.ToolbarIconSet; // feature 416
    PanelTabStyle = Configuration.PanelTabStyle;   // feature 423
    UseCustomPanelFont = ::UseCustomPanelFont;
    LogFont = ::LogFont;
}

void CMainWindow::RefreshAfterConfiguration(const CCfgRefreshState& old, BOOL viewTemplatesDirty)
{
    if (!Configuration.QuickSearchFilter) // feature 244: the new mode switched off ends its search
    {
        LeftPanel->QFEndAtPathChange();
        RightPanel->QFEndAtPathChange();
    }
    if (viewTemplatesDirty)
    {
        // user changed something in the view configuration - rebuild the columns
        LeftPanel->SelectViewTemplate(LeftPanel->GetViewTemplateIndex(), TRUE, FALSE);
        RightPanel->SelectViewTemplate(RightPanel->GetViewTemplateIndex(), TRUE, FALSE);
    }
    if (memcmp(&old.LogFont, &LogFont, sizeof(LogFont)) != 0 ||
        old.UseCustomPanelFont != UseCustomPanelFont)
    {
        SetFont();
        // if the header line is shown, we must set its correct size
        LeftPanel->LayoutListBoxChilds();
        RightPanel->LayoutListBoxChilds();
    }

    if (Configuration.ThumbnailSize != LeftPanel->GetThumbnailSize() ||
        Configuration.ThumbnailSize != RightPanel->GetThumbnailSize())
    {
        // if the thumbnail size changed, it must be propagated to the panels
        LeftPanel->SetThumbnailSize(Configuration.ThumbnailSize);
        RightPanel->SetThumbnailSize(Configuration.ThumbnailSize);
    }

    if (old.StatusArea != Configuration.StatusArea)
    {
        if (Configuration.StatusArea)
            AddTrayIcon();
        else
            RemoveTrayIcon();
    }

    if (UMToolBar != NULL && UMToolBar->HWindow != NULL)
        UMToolBar->CreateButtons();

    if (HPToolBar != NULL && HPToolBar->HWindow != NULL)
        HPToolBar->CreateButtons();

    if (Windows7AndLater)
        CreateJumpList();

    // the user could have enabled/disabled Documents
    CDriveBar* copyDrivesListFrom = NULL;
    if (DriveBar != NULL && DriveBar->HWindow != NULL)
    {
        DriveBar->RebuildDrives(DriveBar); // we don't need slow drive enumeration
        copyDrivesListFrom = DriveBar;
    }
    if (DriveBar2 != NULL && DriveBar2->HWindow != NULL)
        DriveBar2->RebuildDrives(copyDrivesListFrom);

    if (old.PanelCaption != Configuration.ShowPanelCaption || old.PanelZoom != Configuration.ShowPanelZoom)
    {
        if (LeftPanel->DirectoryLine != NULL && LeftPanel->DirectoryLine->HWindow != NULL)
            LeftPanel->DirectoryLine->Repaint();
        if (RightPanel->DirectoryLine != NULL && RightPanel->DirectoryLine->HWindow != NULL)
            RightPanel->DirectoryLine->Repaint();
    }

    if (SalIconSetFromStored(true, (unsigned int)old.ToolbarIconSet) != GetActiveIconSet())
    {
        // feature 416: another icon set - the theme switch's pipeline rebuilds every icon site
        // (toolbar image lists, menus, the ".." symbol, drive bars, drive icons, tabs) at once
        ColorsChanged(TRUE, FALSE, TRUE);
    }

    if (SalTabStyleFromStored(TRUE, (unsigned int)old.PanelTabStyle) != GetActiveTabStyle())
    {
        // feature 423: another tab style - the strips read it at every paint; nothing moves
        LeftPanel->UpdateTabStrip();
        RightPanel->UpdateTabStrip();
    }

    if (old.PanelTabs != Configuration.PanelTabs) // feature 078: strips on/off, no restart
    {
        LockWindowUpdate(HWindow);
        LeftPanel->SetTabsEnabled(Configuration.PanelTabs);
        RightPanel->SetTabsEnabled(Configuration.PanelTabs);
        LayoutWindows();
        LockWindowUpdate(NULL);
    }

    // main window icon
    SetWindowIcon();
    // icon in progress windows
    ProgressDlgArray.PostIconChange();

    // tell both panels they need to refresh
    LeftPanel->RefreshForConfig();
    RightPanel->RefreshForConfig();

    // clear stored data in SalShExtPastedData (the archiver may have changed)
    SalShExtPastedData.ReleaseStoredArchiveData();

    // Internal Viewer and Find: refresh all windows (font already changed)
    BroadcastConfigChanged();

    // distribute this news among plugins as well
    Plugins.Event(PLUGINEVENT_CONFIGURATIONCHANGED, 0);
}

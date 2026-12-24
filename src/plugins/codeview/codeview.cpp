// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// codeview.cpp - plugin entry point, CPluginInterface, viewer registration.

#include "precomp.h"
#include "langmap.h"
#include "schemes.h"
#include "webkeeper.h"
#include "webhost.h" // feature 428: TcWebSetUserDataFolder

// plugin interface objects
CPluginInterface PluginInterface;
CPluginInterfaceForViewer InterfaceForViewer;
CPluginInterfaceForMenuExt InterfaceForMenuExt;

// Files a viewer thread asked to hand to the built-in viewer (spec FR-029).
// Written on viewer threads, drained on the main thread inside ExecuteMenuItem,
// so it is guarded -- and it is a QUEUE, because each window has its own thread
// and two of them can answer the notice before the main thread is idle once.
static CRITICAL_SECTION CvPendingCS;
static BOOL CvPendingCSReady = FALSE;
static std::vector<std::string> CvPendingBuiltin;

// feature 262: the remembered conversion table (see codeview.h)
static CRITICAL_SECTION CvDefaultConvertCS;
static BOOL CvDefaultConvertCSReady = FALSE;
static char CvDefaultConvert[CV_DEFAULTCONVERT_SIZE] = "";

const char* PluginNameEN = "CodeView";

HINSTANCE DLLInstance = NULL;
HINSTANCE HLanguage = NULL;

CSalamanderGeneralAbstract* SalamanderGeneral = NULL;
CSalamanderDebugAbstract* SalamanderDebug = NULL;
int SalamanderVersion = 0;
CSalamanderGUIAbstract* SalamanderGUI = NULL;

// The plugin's own session keeper (contracts/webview-host-sharing.md S3.3):
// its own hidden controller, its own window class, armed at this plugin's
// first actual view and never earlier.
CTcWebKeeper CvKeeper;

const wchar_t* CV_KEEPER_CLASS = L"TandemCvKeeperWnd";

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    if (fdwReason == DLL_PROCESS_ATTACH)
    {
        DLLInstance = hinstDLL;
        InitializeCriticalSection(&CvPendingCS);
        CvPendingCSReady = TRUE;
        InitializeCriticalSection(&CvDefaultConvertCS);
        CvDefaultConvertCSReady = TRUE;
        INITCOMMONCONTROLSEX ic;
        ic.dwSize = sizeof(ic);
        ic.dwICC = ICC_BAR_CLASSES; // no ICC_STANDARD_CLASSES (constitution VI)
        InitCommonControlsEx(&ic);
    }
    else if (fdwReason == DLL_PROCESS_DETACH && CvPendingCSReady)
    {
        CvPendingCSReady = FALSE;
        DeleteCriticalSection(&CvPendingCS);
        if (CvDefaultConvertCSReady)
        {
            CvDefaultConvertCSReady = FALSE;
            DeleteCriticalSection(&CvDefaultConvertCS);
        }
    }
    return TRUE;
}

void CvGetDefaultConvert(char* buf, int size)
{
    if (buf == NULL || size <= 0)
        return;
    buf[0] = 0;
    if (!CvDefaultConvertCSReady)
        return;
    EnterCriticalSection(&CvDefaultConvertCS);
    if ((int)strlen(CvDefaultConvert) < size) // the whole name or nothing
        strcpy_s(buf, size, CvDefaultConvert);
    LeaveCriticalSection(&CvDefaultConvertCS);
}

BOOL CvSetDefaultConvert(const char* name)
{
    if (!CvDefaultConvertCSReady)
        return FALSE;
    BOOL fits = name != NULL && strlen(name) < sizeof(CvDefaultConvert);
    EnterCriticalSection(&CvDefaultConvertCS);
    if (fits)
        strcpy_s(CvDefaultConvert, name);
    else
        CvDefaultConvert[0] = 0; // never a cut name - forget instead
    LeaveCriticalSection(&CvDefaultConvertCS);
    return fits;
}

BOOL CvRequestBuiltinViewer(const char* nameUtf8)
{
    if (!CvPendingCSReady || nameUtf8 == NULL || *nameUtf8 == 0)
        return FALSE;
    EnterCriticalSection(&CvPendingCS);
    CvPendingBuiltin.push_back(nameUtf8);
    LeaveCriticalSection(&CvPendingCS);
    // waitForSalIdle=TRUE: runs once the main thread is idle, which is exactly
    // what ViewFileInPluginViewer's "not from a busy main thread" needs.
    SalamanderGeneral->PostMenuExtCommand(CV_MENUCMD_OPEN_BUILTIN, TRUE);
    return TRUE;
}

BOOL WINAPI CPluginInterfaceForMenuExt::ExecuteMenuItem(CSalamanderForOperationsAbstract* salamander,
                                                        HWND parent, int id, DWORD eventMask)
{
    if (id != CV_MENUCMD_OPEN_BUILTIN)
        return FALSE;
    std::string name;
    if (CvPendingCSReady)
    {
        EnterCriticalSection(&CvPendingCS);
        if (!CvPendingBuiltin.empty())
        {
            name.swap(CvPendingBuiltin.front()); // one per posted command
            CvPendingBuiltin.erase(CvPendingBuiltin.begin());
        }
        LeaveCriticalSection(&CvPendingCS);
    }
    if (name.empty())
        return FALSE;
    // Main thread here (the core calls ExecuteMenuItem there), so the
    // main-thread-only viewer API may finally be used.
    CSalamanderPluginInternalViewerData data;
    ZeroMemory(&data, sizeof(data));
    data.Size = sizeof(data);
    data.FileName = name.c_str();
    data.Mode = 0;
    data.Caption = NULL;
    data.WholeCaption = FALSE;
    int err = 0;
    if (!SalamanderGeneral->ViewFileInPluginViewer(NULL, &data, FALSE, NULL, NULL, err))
        TRACE_E("codeview: built-in viewer could not be opened, error " << err);
    return FALSE;
}

const char* LoadStrU8(int resID)
{
    return SplLoadStrU8(SalamanderGeneral, HLanguage, resID);
}

void OnAbout(HWND hParent)
{
    char buf[1000];
    _snprintf_s(buf, _TRUNCATE,
                SAL_U8_LITERAL("%s " VERSINFO_VERSION "\n\n" VERSINFO_COPYRIGHT "\n\n%s"),
                LoadStrU8(IDS_PLUGINNAME), LoadStrU8(IDS_PLUGIN_DESCRIPTION));
    SalamanderGeneral->SalMessageBox(hParent, buf, LoadStrU8(IDS_ABOUT), MB_OK | MB_ICONINFORMATION);
}

int WINAPI SalamanderPluginGetReqVer()
{
    return LAST_VERSION_OF_SALAMANDER;
}

CPluginInterfaceAbstract* WINAPI SalamanderPluginEntry(CSalamanderPluginEntryAbstract* salamander)
{
    SalamanderDebug = salamander->GetSalamanderDebug();
    SalamanderVersion = salamander->GetVersion();
    HANDLES_CAN_USE_TRACE();
    CALL_STACK_MESSAGE1("SalamanderPluginEntry()");

    if (SalamanderVersion < LAST_VERSION_OF_SALAMANDER)
    {
        SalWinMessageBoxU8(salamander->GetParentWindow(), REQUIRE_LAST_VERSION_OF_SALAMANDER,
                   PluginNameEN, MB_OK | MB_ICONERROR);
        return NULL;
    }

    HLanguage = salamander->LoadLanguageModule(salamander->GetParentWindow(), PluginNameEN);
    if (HLanguage == NULL)
        return NULL;

    SalamanderGeneral = salamander->GetSalamanderGeneral();
    SalamanderGUI = salamander->GetSalamanderGUI();

    // feature 428 (interface 109): the portable edition keeps the WebView2 data in its session
    // folder in %TEMP% (removed at exit), never in the profile; without that folder no web view is
    // created at all. The normal edition keeps its folder and creates it when the engine starts.
    if (SalamanderGeneral->IsPortableEdition())
    {
        WCHAR webDataFolder[1024];
        if (SalamanderGeneral->GetUserDataFolderW(SALUSERDATA_WEBVIEW2, webDataFolder, _countof(webDataFolder)))
            TcWebSetUserDataFolder(webDataFolder);
        else
            TcWebRefuseUserDataFolder();
    }

    if (!InitViewer())
        return NULL;

    salamander->SetBasicPluginData(LoadStrU8(IDS_PLUGINNAME),
                                   FUNCTION_CONFIGURATION | FUNCTION_LOADSAVECONFIGURATION | FUNCTION_VIEWER,
                                   VERSINFO_VERSION_NO_PLATFORM, SAL_U8_LITERAL(VERSINFO_COPYRIGHT),
                                   LoadStrU8(IDS_PLUGIN_DESCRIPTION), "CODEVIEW", NULL, NULL);

    salamander->SetPluginHomePageURL(LoadStrU8(IDS_PLUGIN_HOME));

    return &PluginInterface;
}

//
// CPluginInterface
//

void WINAPI CPluginInterface::About(HWND parent) { OnAbout(parent); }

BOOL WINAPI CPluginInterface::Release(HWND parent, BOOL force)
{
    CALL_STACK_MESSAGE2("CPluginInterface::Release(, %d)", force);
    BOOL ret = ViewerWindowQueue.Empty();
    // feature 088 (interface 107): an installer is closing the program and nobody sits at the
    // machine - no question; the viewer windows are closed (not forced: threads are not
    // terminated), and if one does not close in time the plug-in refuses to unload
    BOOL unattended = !force && SalamanderGeneral->IsUnattendedClose();
    if (!ret && unattended)
        ret = ViewerWindowQueue.CloseAllWindows(FALSE, 5000);
    else if (!ret && (force || SalamanderGeneral->SalMessageBox(parent, LoadStrU8(IDS_VIEWER_OPENWNDS),
                                                           LoadStrU8(IDS_PLUGINNAME),
                                                           MB_YESNO | MB_ICONQUESTION) == IDYES))
    {
        ret = ViewerWindowQueue.CloseAllWindows(force) || force;
    }
    if (ret)
    {
        // feature 088: unattended, the window threads get the same 5 s the windows got
        if (!(unattended ? ThreadQueue.KillAll(FALSE, 5000) : ThreadQueue.KillAll(force)) && !force)
            ret = FALSE;
        else
        {
            CvKeeper.Disarm(); // release the session keeper before unload
            ReleaseViewer();
        }
    }
    return ret;
}

void WINAPI CPluginInterface::Connect(HWND parent, CSalamanderConnectAbstract* salamander)
{
    CALL_STACK_MESSAGE1("CPluginInterface::Connect(,)");

    // Register the claimed file types (contracts/claimed-types.md S3). Every
    // AddViewer call inserts ONE row at the top of the Viewers list, so the
    // rows are issued in reverse: the generated table is in display order and
    // the last call ends up highest. With force=FALSE this happens only on the
    // load that installs the plugin -- later edits by the user are permanent
    // (spec FR-011).
    for (int i = CvMaskRowCount - 1; i >= 0; i--)
        salamander->AddViewer(CvMaskRows[i], FALSE);

    // A "restore default file types" requested from the configuration dialog
    // is carried out here: this is the only place the core hands out the
    // connect interface (spl_base.h:638). force=TRUE adds a mask only when it
    // is not present already, so families the user kept are not duplicated.
    if (g_restoreTypes)
    {
        for (int i = CvMaskRowCount - 1; i >= 0; i--)
            salamander->AddViewer(CvMaskRows[i], TRUE);
        g_restoreTypes = FALSE;
    }

    HBITMAP hBmp = (HBITMAP)HANDLES(LoadImageW(DLLInstance, MAKEINTRESOURCEW(IDB_PLUGINICO),
                                               IMAGE_BITMAP, 16, 16, LR_DEFAULTCOLOR));
    if (hBmp != NULL)
    {
        salamander->SetBitmapWithIcons(hBmp);
        HANDLES(DeleteObject(hBmp));
        salamander->SetPluginIcon(0);
        salamander->SetPluginMenuAndToolbarIcon(0);
    }
}

void WINAPI CPluginInterface::Event(int event, DWORD param)
{
    if (event == PLUGINEVENT_SETTINGCHANGE)
        ViewerWindowQueue.BroadcastMessage(WM_USER_VIEWERCFGCHNG, 0, 0);
}

CPluginInterfaceForViewerAbstract* WINAPI CPluginInterface::GetInterfaceForViewer()
{
    return &InterfaceForViewer;
}

CPluginInterfaceForMenuExtAbstract* WINAPI CPluginInterface::GetInterfaceForMenuExt()
{
    return &InterfaceForMenuExt; // no menu items; see codeview.h
}

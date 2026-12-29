// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// mdview.cpp - plugin entry point, CPluginInterface, configuration, About.

#include "precomp.h"
#include "render.h"
#include "htmlgen.h"
#include "webglue.h" // feature 081: MdKeeperDisarm, a wrapper over the shared CTcWebKeeper
#include "webhost.h" // feature 428: TcWebSetUserDataFolder

// plugin interface objects
CPluginInterface PluginInterface;
CPluginInterfaceForViewer InterfaceForViewer;

const char* PluginNameEN = "MDView";

HINSTANCE DLLInstance = NULL;
HINSTANCE HLanguage = NULL;

CSalamanderGeneralAbstract* SalamanderGeneral = NULL;
CSalamanderDebugAbstract* SalamanderDebug = NULL;
int SalamanderVersion = 0;
CSalamanderGUIAbstract* SalamanderGUI = NULL;

// --- configuration ---
char g_scheme[32] = "paper";
int g_followSys = 0;
char g_schemeLight[32] = "paper";
char g_schemeDark[32] = "graphite";
int g_zoom = 100;
int g_pageWidth = MDPW_NORMAL; // feature 314: the page of before 314 is the default
BOOL g_savePos = TRUE;
WINDOWPLACEMENT g_wndPlacement = {0};
BOOL g_keepReady = TRUE; // default on (spec 065 FR-008)
BOOL g_autoRefresh = FALSE; // feature 430: off by default - nothing is watched until the user turns it on

#define CURRENT_CONFIG_VERSION 1
static const char* CONFIG_VERSION = "Version";
static const char* CONFIG_SCHEME = "ColorScheme";
static const char* CONFIG_FOLLOWSYS = "FollowSystemTheme";
static const char* CONFIG_SCHEMELIGHT = "SchemeLight";
static const char* CONFIG_SCHEMEDARK = "SchemeDark";
static const char* CONFIG_ZOOM = "ZoomPercent";
static const char* CONFIG_PAGEWIDTH = "PageWidth"; // feature 314: MdPageWidth, 0..3
static const char* CONFIG_SAVEPOS = "SavePosition";
static const char* CONFIG_WNDPLACEMENT = "WindowPlacement";
static const char* CONFIG_KEEPREADY = "KeepReady";
static const char* CONFIG_AUTOREFRESH = "AutoRefresh"; // feature 430: REG_DWORD 0/1

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    if (fdwReason == DLL_PROCESS_ATTACH)
    {
        DLLInstance = hinstDLL;
        INITCOMMONCONTROLSEX ic;
        ic.dwSize = sizeof(ic);
        ic.dwICC = ICC_BAR_CLASSES; // no ICC_STANDARD_CLASSES (constitution VI)
        InitCommonControlsEx(&ic);
    }
    return TRUE;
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
                                   LoadStrU8(IDS_PLUGIN_DESCRIPTION), "MDVIEW", NULL, NULL);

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
            MdKeeperDisarm(); // feature 065: release the session keeper before unload
            ReleaseViewer();
        }
    }
    return ret;
}

static void ClampScheme(char* s)
{
    if (MdThemeById(s) == NULL)
        lstrcpynA(s, "paper", 32);
}

void WINAPI CPluginInterface::LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry)
{
    if (regKey != NULL)
    {
        DWORD ver = CURRENT_CONFIG_VERSION;
        registry->GetValue(regKey, CONFIG_VERSION, REG_DWORD, &ver, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_SCHEME, REG_SZ, g_scheme, sizeof(g_scheme));
        registry->GetValue(regKey, CONFIG_FOLLOWSYS, REG_DWORD, &g_followSys, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_SCHEMELIGHT, REG_SZ, g_schemeLight, sizeof(g_schemeLight));
        registry->GetValue(regKey, CONFIG_SCHEMEDARK, REG_SZ, g_schemeDark, sizeof(g_schemeDark));
        registry->GetValue(regKey, CONFIG_ZOOM, REG_DWORD, &g_zoom, sizeof(DWORD));
        DWORD width = MDPW_NORMAL; // missing or of another type -> stays NORMAL
        if (registry->GetValue(regKey, CONFIG_PAGEWIDTH, REG_DWORD, &width, sizeof(DWORD)))
            g_pageWidth = MdPageWidthFromStored(width); // unknown value -> NORMAL
        registry->GetValue(regKey, CONFIG_SAVEPOS, REG_DWORD, &g_savePos, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_WNDPLACEMENT, REG_BINARY, &g_wndPlacement, sizeof(WINDOWPLACEMENT));
        registry->GetValue(regKey, CONFIG_KEEPREADY, REG_DWORD, &g_keepReady, sizeof(DWORD));
        DWORD autoRefresh = 0; // missing, of another type or unreadable -> off (feature 430)
        if (registry->GetValue(regKey, CONFIG_AUTOREFRESH, REG_DWORD, &autoRefresh, sizeof(DWORD)))
            g_autoRefresh = autoRefresh != 0 ? TRUE : FALSE;
    }
    // corruption tolerance (FR-063): clamp to valid values
    ClampScheme(g_scheme);
    if (MdThemeById(g_schemeLight) == NULL || MdThemeById(g_schemeLight)->dark)
        lstrcpynA(g_schemeLight, "paper", 32);
    if (MdThemeById(g_schemeDark) == NULL || !MdThemeById(g_schemeDark)->dark)
        lstrcpynA(g_schemeDark, "graphite", 32);
    if (g_zoom < 50 || g_zoom > 300)
        g_zoom = 100;
    g_keepReady = g_keepReady ? TRUE : FALSE; // missing/corrupt -> stays default (on)
}

void WINAPI CPluginInterface::SaveConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry)
{
    DWORD v = CURRENT_CONFIG_VERSION;
    registry->SetValue(regKey, CONFIG_VERSION, REG_DWORD, &v, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_SCHEME, REG_SZ, g_scheme, -1);
    registry->SetValue(regKey, CONFIG_FOLLOWSYS, REG_DWORD, &g_followSys, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_SCHEMELIGHT, REG_SZ, g_schemeLight, -1);
    registry->SetValue(regKey, CONFIG_SCHEMEDARK, REG_SZ, g_schemeDark, -1);
    registry->SetValue(regKey, CONFIG_ZOOM, REG_DWORD, &g_zoom, sizeof(DWORD));
    DWORD width = (DWORD)MdPageWidthFromStored((unsigned)g_pageWidth);
    registry->SetValue(regKey, CONFIG_PAGEWIDTH, REG_DWORD, &width, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_SAVEPOS, REG_DWORD, &g_savePos, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_WNDPLACEMENT, REG_BINARY, &g_wndPlacement, sizeof(WINDOWPLACEMENT));
    registry->SetValue(regKey, CONFIG_KEEPREADY, REG_DWORD, &g_keepReady, sizeof(DWORD));
    DWORD autoRefresh = g_autoRefresh ? 1 : 0; // feature 430
    registry->SetValue(regKey, CONFIG_AUTOREFRESH, REG_DWORD, &autoRefresh, sizeof(DWORD));
}

// feature 430: the one global setting; every open viewer window follows at once (its menu check
// mark and its watch). Called from a viewer thread (the menu) or the main thread (Configuration).
void SetAutoRefresh(BOOL on)
{
    g_autoRefresh = on ? TRUE : FALSE;
    ViewerWindowQueue.BroadcastMessage(WM_USER_AUTOREFRESHCHNG, 0, 0);
}

static INT_PTR CALLBACK CfgDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // feature 049: raw dialog proc - the two-touchpoint theme pattern
    // (WM_INITDIALOG apply + WM_CTLCOLOR* fallback; the FindDlgProc precedent)
    if (msg >= WM_CTLCOLORMSGBOX && msg <= WM_CTLCOLORSTATIC)
    {
        INT_PTR brush;
        if (SalamanderGeneral->ThemeHandleCtlColor(msg, wParam, lParam, &brush))
            return brush;
    }

    switch (msg)
    {
    case WM_INITDIALOG:
        CheckDlgButton(hDlg, IDC_CFG_KEEPREADY, g_keepReady ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CFG_AUTOREFRESH, g_autoRefresh ? BST_CHECKED : BST_UNCHECKED); // feature 430
        // feature 430 (review 2): the state shown - OK changes the option only when the user changed
        // the checkbox, not when a viewer's menu changed the option while the dialog was open
        SetWindowLongPtr(hDlg, DWLP_USER, (LONG_PTR)(g_autoRefresh ? 1 : 0));
        SalamanderGeneral->ThemeApplyToDialog(hDlg);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
        {
            BOOL keep = IsDlgButtonChecked(hDlg, IDC_CFG_KEEPREADY) == BST_CHECKED;
            if (g_keepReady && !keep)
                MdKeeperDisarm(); // turning off releases the kept-ready engine now (FR-008)
            g_keepReady = keep;   // turning on applies from the next view
            BOOL autoRefresh = IsDlgButtonChecked(hDlg, IDC_CFG_AUTOREFRESH) == BST_CHECKED;
            BOOL shown = GetWindowLongPtr(hDlg, DWLP_USER) != 0;
            if (autoRefresh != shown && autoRefresh != g_autoRefresh)
                SetAutoRefresh(autoRefresh); // feature 430: every open window at once
            EndDialog(hDlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

void WINAPI CPluginInterface::Configuration(HWND parent)
{
    // feature 065: keep the rendering engine ready (FR-008); feature 430: Automatic refresh
    CSalUiTemplate dlg(HLanguage, IDD_CFG, parent); // feature 570: the text size of Windows
    DialogBoxIndirectParamW(HLanguage, dlg.Get(), parent, CfgDlgProc, 0);
}

void WINAPI CPluginInterface::Connect(HWND parent, CSalamanderConnectAbstract* salamander)
{
    CALL_STACK_MESSAGE1("CPluginInterface::Connect(,)");
    // register the Markdown viewer masks (respect later user overrides)
    salamander->AddViewer("*.md;*.markdown", FALSE);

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

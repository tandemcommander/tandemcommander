// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// --- global plugin data ---
extern const char* PluginNameEN;
extern HINSTANCE DLLInstance; // .SPL (language-independent) resources
extern HINSTANCE HLanguage;   // .SLG (language-dependent) resources

extern CSalamanderGeneralAbstract* SalamanderGeneral;
extern CSalamanderGUIAbstract* SalamanderGUI;

const char* LoadStrU8(int resID); // UTF-8, valid until the plug-in unloads (feature 546)

BOOL InitViewer();
void ReleaseViewer();

// --- configuration (persisted to the plugin registry key) ---
extern char g_scheme[32];      // active color scheme id (stable ASCII)
extern int g_followSys;        // follow OS light/dark
extern char g_schemeLight[32]; // per-polarity slot for follow-system mode
extern char g_schemeDark[32];
extern int g_zoom;     // zoom percent (50..300)
extern int g_pageWidth; // feature 314: MdPageWidth (0..3) for viewer windows opened next
extern BOOL g_savePos; // persist window placement
extern WINDOWPLACEMENT g_wndPlacement;
extern BOOL g_keepReady; // feature 065: keep the WebView2 engine warm
                         // for the session after the first view (FR-008)
extern BOOL g_autoRefresh; // feature 430: Automatic refresh - every viewer window watches its file
                           // and reloads it when it changes on disk; default off

// [0,0] broadcast to open viewer windows: configuration changed
#define WM_USER_VIEWERCFGCHNG (WM_APP + 3400)
// [0,0] broadcast to open viewer windows: g_autoRefresh changed (feature 430) - start or stop the
// watch, update the menu check mark
#define WM_USER_AUTOREFRESHCHNG (WM_APP + 3401)

void SetAutoRefresh(BOOL on); // feature 430: sets g_autoRefresh and tells every viewer window

// --- viewer menu command ids (our own top-level window) ---
#define CM_FILE_OPENTEXT 101
#define CM_FILE_CLOSE 102
#define CM_EDIT_COPY 103
#define CM_EDIT_SELALL 104
#define CM_EDIT_FIND 105
#define CM_EDIT_FINDNEXT 106
#define CM_EDIT_FINDPREV 107
#define CM_VIEW_FOLLOWSYS 108
#define CM_VIEW_ZOOMIN 109
#define CM_VIEW_ZOOMOUT 110
#define CM_VIEW_ZOOMRESET 111
#define CM_HELP_ABOUT 112
#define CM_NEXTFILE 113
#define CM_PREVFILE 114
#define CM_VIEW_REMOTEIMG 115
#define CM_VIEW_REFRESH 116     // feature 430: View > Refresh (F5)
#define CM_VIEW_AUTOREFRESH 117 // feature 430: View > Automatic Refresh (checked)
#define CM_SCHEME_FIRST 200 // 200..209 (one per theme)
#define CM_SCHEME_NEXT 210
#define CM_SCHEME_PREV 211
#define CM_VIEW_WIDTH_FIRST 220 // 220..223: View > Page Width, one per MdPageWidth (feature 314)

void OnAbout(HWND hParent);

//
// CPluginInterface
//

class CPluginInterfaceForViewer : public CPluginInterfaceForViewerAbstract
{
public:
    virtual BOOL WINAPI ViewFile(const char* name, int left, int top, int width, int height,
                                 UINT showCmd, BOOL alwaysOnTop, BOOL returnLock, HANDLE* lock,
                                 BOOL* lockOwner, CSalamanderPluginViewerData* viewerData,
                                 int enumFilesSourceUID, int enumFilesCurrentIndex);
    virtual BOOL WINAPI CanViewFile(const char* name);
};

class CPluginInterface : public CPluginInterfaceAbstract
{
public:
    virtual void WINAPI About(HWND parent);
    virtual BOOL WINAPI Release(HWND parent, BOOL force);
    virtual void WINAPI LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry);
    virtual void WINAPI SaveConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry);
    virtual void WINAPI Configuration(HWND parent);
    virtual void WINAPI Connect(HWND parent, CSalamanderConnectAbstract* salamander);
    virtual void WINAPI ReleasePluginDataInterface(CPluginDataInterfaceAbstract* pluginData) {}
    virtual CPluginInterfaceForArchiverAbstract* WINAPI GetInterfaceForArchiver() { return NULL; }
    virtual CPluginInterfaceForViewerAbstract* WINAPI GetInterfaceForViewer();
    virtual CPluginInterfaceForMenuExtAbstract* WINAPI GetInterfaceForMenuExt() { return NULL; }
    virtual CPluginInterfaceForFSAbstract* WINAPI GetInterfaceForFS() { return NULL; }
    virtual CPluginInterfaceForThumbLoaderAbstract* WINAPI GetInterfaceForThumbLoader() { return NULL; }
    virtual void WINAPI Event(int event, DWORD param);
    virtual void WINAPI ClearHistory(HWND parent) {}
    virtual void WINAPI AcceptChangeOnPathNotification(const char* path, BOOL includingSubdirs) {}
    virtual void WINAPI PasswordManagerEvent(HWND parent, int event) {}
};

extern CWindowQueue ViewerWindowQueue;
extern CThreadQueue ThreadQueue;
extern CPluginInterface PluginInterface;

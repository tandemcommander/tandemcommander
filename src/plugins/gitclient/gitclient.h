// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gitclient - a graphical Git client in its own window (feature 449). The plug-in runs the
// installed Git (git.exe found on PATH) for everything; its window lives on its own thread.
// Design: specs/449-git-client-plugin/ (plan.md, research.md, contracts/).

#pragma once

// --- global plug-in data ---
extern const char* PluginNameEN;
extern HINSTANCE DLLInstance; // .SPL (language-independent) resources
extern HINSTANCE HLanguage;   // .SLG (language-dependent) resources

extern CSalamanderGeneralAbstract* SalamanderGeneral;
extern CSalamanderGUIAbstract* SalamanderGUI;
extern int SalamanderVersion;

const char* LoadStrU8(int resID); // UTF-8, valid until the plug-in unloads (feature 546)
// the language module's text as UTF-16 (the .slg is compiled from UTF-8, its strings are
// UTF-16 resources); any thread; "" when the id is missing
const std::wstring& GcStr(int resID);
// printf-like formatting of a wide format string (%s = const WCHAR*, %d, %u, %I64d ...)
std::wstring GcFormat(const WCHAR* fmt, ...);
std::wstring GcFormatStr(int resID, ...);

// UTF-8 (WTF-8) <-> UTF-16 for std::string / std::wstring
std::wstring GcW(const std::string& u8);
std::wstring GcExpandEnv(const wchar_t* text); // ExpandEnvironmentStringsW of any length
std::string GcU8(const std::wstring& w);

// --- menu extension command ids (plug-in menu, Plugins > Git Client) ---
#define GC_MENUCMD_OPEN 1      // Open Repository (default hot key Ctrl+Shift+G)
#define GC_MENUCMD_OPENNEW 2   // Open Repository... (a folder chooser)
#define GC_MENUCMD_CLONE 3     // Clone...
#define GC_MENUCMD_INIT 4      // Initialize Repository...
#define GC_MENUCMD_RECENT0 100 // Recent > 0..19
#define GC_MENUCMD_MAINREQ 900 // a request of a Git window to the main thread (queue)
#define GC_MENUCMD_OPTIONS 5   // Configuration

void OnAbout(HWND hParent);

// --- main-thread requests of the Git windows (panel access is main-thread-only) ---
enum CGcMainReqKind
{
    gmrShowInPanel,  // focus 'Path' (a file or folder) in the active panel
    gmrPanelRefresh, // PostChangeOnPathNotification(Path, TRUE)
    gmrSaveConfig,   // nothing to do: the configuration is saved by the core when it saves
};

struct CGcMainReq
{
    CGcMainReqKind Kind;
    std::wstring Path;
};

// queues a request and posts the menu-extension command; any thread
void GcPostMainRequest(CGcMainReqKind kind, const std::wstring& path);

//
// CPluginInterface
//

class CPluginInterfaceForMenuExt : public CPluginInterfaceForMenuExtAbstract
{
public:
    virtual DWORD WINAPI GetMenuItemState(int id, DWORD eventMask);
    virtual BOOL WINAPI ExecuteMenuItem(CSalamanderForOperationsAbstract* salamander, HWND parent,
                                        int id, DWORD eventMask);
    virtual BOOL WINAPI HelpForMenuItem(HWND parent, int id);
    virtual void WINAPI BuildMenu(HWND parent, CSalamanderBuildMenuAbstract* salamander);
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
    virtual CPluginInterfaceForViewerAbstract* WINAPI GetInterfaceForViewer() { return NULL; }
    virtual CPluginInterfaceForMenuExtAbstract* WINAPI GetInterfaceForMenuExt();
    virtual CPluginInterfaceForFSAbstract* WINAPI GetInterfaceForFS() { return NULL; }
    virtual CPluginInterfaceForThumbLoaderAbstract* WINAPI GetInterfaceForThumbLoader() { return NULL; }
    virtual void WINAPI Event(int event, DWORD param);
    virtual void WINAPI ClearHistory(HWND parent);
    virtual void WINAPI AcceptChangeOnPathNotification(const char* path, BOOL includingSubdirs);
    virtual void WINAPI PasswordManagerEvent(HWND parent, int event) {}
};

extern CPluginInterface PluginInterface;
extern CThreadQueue GcThreadQueue; // the Git window threads

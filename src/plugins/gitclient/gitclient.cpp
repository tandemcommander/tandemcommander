// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gitclient.cpp - the plug-in's entry point, its menu in Plugins > Git Client, the configuration
// load / save, events, and the main-thread requests of the Git windows (feature 449).

#include "precomp.h"
#include "gcframe.h"
#include "gcdialogs.h"
#include "gcwatch.h"
#include "gcops.h"
#include "gccred.h"

const char* PluginNameEN = "Git Client";

HINSTANCE DLLInstance = NULL;
HINSTANCE HLanguage = NULL;

CSalamanderGeneralAbstract* SalamanderGeneral = NULL;
CSalamanderDebugAbstract* SalamanderDebug = NULL;
CSalamanderGUIAbstract* SalamanderGUI = NULL;
int SalamanderVersion = 0;

CPluginInterface PluginInterface;
CPluginInterfaceForMenuExt InterfaceForMenuExt;
CThreadQueue GcThreadQueue("Git Client Windows");

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    if (fdwReason == DLL_PROCESS_ATTACH)
    {
        DLLInstance = hinstDLL;
        INITCOMMONCONTROLSEX ic;
        ic.dwSize = sizeof(ic);
        ic.dwICC = ICC_BAR_CLASSES; // tooltips
        InitCommonControlsEx(&ic);
    }
    return TRUE;
}

// ---------------------------------------------------------------------------
// strings

const char* LoadStrU8(int resID)
{
    return SplLoadStrU8(SalamanderGeneral, HLanguage, resID);
}

static SRWLOCK GcStrLock = SRWLOCK_INIT;
static std::map<int, std::wstring>* GcStrCache = nullptr;
// freed when the DLL unloads (before the debug heap's leak check of the plug-in runs)
static struct CGcStrCacheLife
{
    ~CGcStrCacheLife()
    {
        delete GcStrCache;
        GcStrCache = nullptr;
    }
} GcStrCacheLife;

const std::wstring& GcStr(int resID)
{
    AcquireSRWLockShared(&GcStrLock);
    if (GcStrCache != nullptr)
    {
        auto it = GcStrCache->find(resID);
        if (it != GcStrCache->end())
        {
            const std::wstring& s = it->second; // map nodes never move
            ReleaseSRWLockShared(&GcStrLock);
            return s;
        }
    }
    ReleaseSRWLockShared(&GcStrLock);
    const WCHAR* p = NULL;
    int n = LoadStringW(HLanguage, (UINT)resID, (LPWSTR)&p, 0); // read-only pointer into the resource
    std::wstring s = (n > 0 && p != NULL) ? std::wstring(p, n) : std::wstring();
    AcquireSRWLockExclusive(&GcStrLock);
    if (GcStrCache == nullptr)
        GcStrCache = new std::map<int, std::wstring>;
    auto ins = GcStrCache->emplace(resID, s);
    const std::wstring& r = ins.first->second;
    ReleaseSRWLockExclusive(&GcStrLock);
    return r;
}

static std::wstring GcFormatV(const WCHAR* fmt, va_list args)
{
    std::vector<WCHAR> buf(512);
    for (;;)
    {
        va_list copy;
        va_copy(copy, args);
        int n = _vsnwprintf_s(buf.data(), buf.size(), _TRUNCATE, fmt, copy);
        va_end(copy);
        if (n >= 0)
            return std::wstring(buf.data(), (size_t)n);
        if (buf.size() >= 1024 * 1024)
            return std::wstring(buf.data());
        buf.resize(buf.size() * 4); // never cut: a path in a message is shown whole (097)
    }
}

std::wstring GcFormat(const WCHAR* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    std::wstring s = GcFormatV(fmt, args);
    va_end(args);
    return s;
}

// a "{!}" text uses the core's plural syntax ("{!}%d file{s|0||1|s}", ExpandPluralString): the
// forms follow the first argument, which must be the int count
static std::wstring GcExpandPlural(const std::wstring& fmt, int count)
{
    std::string u8 = GcU8(fmt);
    CQuadWord q((DWORD)(count < 0 ? 0 : count), 0);
    std::vector<char> buf(u8.size() * 2 + 64);
    for (;;)
    {
        int n = SalamanderGeneral->ExpandPluralString(buf.data(), (int)buf.size(), u8.c_str(), 1, &q);
        if (n > 0 && n < (int)buf.size() - 1)
            return GcW(std::string(buf.data(), (size_t)n));
        if (buf.size() > 64 * 1024)
            return fmt.substr(3); // (never: the texts are short)
        buf.resize(buf.size() * 4);
    }
}

std::wstring GcFormatStr(int resID, ...)
{
    va_list args;
    va_start(args, resID);
    std::wstring fmt = GcStr(resID);
    if (fmt.compare(0, 3, L"{!}") == 0)
    {
        va_list peek;
        va_copy(peek, args);
        int count = va_arg(peek, int);
        va_end(peek);
        fmt = GcExpandPlural(fmt, count);
    }
    std::wstring s = GcFormatV(fmt.c_str(), args);
    va_end(args);
    return s;
}

std::wstring GcW(const std::string& u8)
{
    if (u8.empty())
        return std::wstring();
    // 458 (R6-1): the conversion buffer may hold a password (a secret field, a credential's text) - it
    // is wiped before it is freed, on every way out (the result is the caller's to wipe)
    std::vector<WCHAR> buf(u8.size() + 2);
    struct CWipeBuf
    {
        std::vector<WCHAR>& B;
        ~CWipeBuf() { SecureZeroMemory(B.data(), B.size() * sizeof(WCHAR)); }
    } wipeBuf{buf};
    int n = SplUnicodeDetail::Wtf8ToW(u8.c_str(), buf.data(), (int)buf.size());
    if (n <= 0)
    {
        // not UTF-8 (a legacy commit message, author or name): each bad byte as U+FFFD (FR-053)
        int m = MultiByteToWideChar(CP_UTF8, 0, u8.data(), (int)u8.size(), NULL, 0);
        if (m <= 0)
            return std::wstring();
        std::wstring w(m, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, u8.data(), (int)u8.size(), &w[0], m);
        return w;
    }
    return std::wstring(buf.data());
}

std::wstring GcExpandEnv(const wchar_t* text)
{
    DWORD n = ExpandEnvironmentStringsW(text, NULL, 0);
    if (n == 0)
        return text;
    std::wstring r(n, L'\0');
    n = ExpandEnvironmentStringsW(text, &r[0], n);
    r.resize(n > 0 ? n - 1 : 0);
    return r;
}

std::string GcU8(const std::wstring& w)
{
    if (w.empty())
        return std::string();
    // 458 (R6-1): wiped before it is freed, as GcW's
    std::vector<char> buf(w.size() * 3 + 4);
    struct CWipeBuf
    {
        std::vector<char>& B;
        ~CWipeBuf() { SecureZeroMemory(B.data(), B.size()); }
    } wipeBuf{buf};
    int n = SplUnicodeDetail::WToWtf8(w.c_str(), buf.data(), (int)buf.size());
    if (n <= 0)
        return std::string();
    return std::string(buf.data());
}

void OnAbout(HWND hParent)
{
    std::wstring t = GcStr(IDS_PLUGINNAME) + L" " + GcW(VERSINFO_VERSION) + L"\n\n" + std::wstring(L"" VERSINFO_COPYRIGHT) + L"\n\n" +
                     GcStr(IDS_PLUGIN_DESCRIPTION);
    CGcModalScope modal;
    SalamanderGeneral->SalMessageBox(hParent, GcU8(t).c_str(), GcU8(GcStr(IDS_ABOUT)).c_str(), MB_OK | MB_ICONINFORMATION);
}

// ---------------------------------------------------------------------------
// main-thread requests of the Git windows

static CRITICAL_SECTION GcMainReqCS;
static std::deque<CGcMainReq>* GcMainReqs = nullptr;
struct CGcMainReqLife
{
    CGcMainReqLife() { InitializeCriticalSection(&GcMainReqCS); }
    ~CGcMainReqLife()
    {
        delete GcMainReqs;
        DeleteCriticalSection(&GcMainReqCS);
    }
} GcMainReqLife;

void GcPostMainRequest(CGcMainReqKind kind, const std::wstring& path)
{
    EnterCriticalSection(&GcMainReqCS);
    if (GcMainReqs == nullptr)
        GcMainReqs = new std::deque<CGcMainReq>;
    if (GcMainReqs->size() < 256)
        GcMainReqs->push_back({kind, path});
    LeaveCriticalSection(&GcMainReqCS);
    // delivered only in the main window's idle loop: never inside a dialog or a plug-in file
    // system's method, where changing a panel is forbidden (review:449)
    SalamanderGeneral->PostMenuExtCommand(GC_MENUCMD_MAINREQ, TRUE);
}

static void GcRunMainRequests()
{
    for (;;)
    {
        CGcMainReq r;
        EnterCriticalSection(&GcMainReqCS);
        bool have = GcMainReqs != nullptr && !GcMainReqs->empty();
        if (have)
        {
            r = GcMainReqs->front();
            GcMainReqs->pop_front();
        }
        LeaveCriticalSection(&GcMainReqCS);
        if (!have)
            return;
        std::string u8 = GcU8(r.Path);
        switch (r.Kind)
        {
        case gmrShowInPanel:
        {
            // a file: its folder in the active panel and the name focused; a folder: the folder
            DWORD attr = GetFileAttributesW(GcExact(r.Path).c_str());
            int panel = PANEL_SOURCE;
            if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0)
                SalamanderGeneral->ChangePanelPathToDisk(panel, u8.c_str());
            else
            {
                std::wstring folder = SalGitParentFolder(r.Path);
                std::wstring name = r.Path.substr(folder.size() + (folder.size() > 3 ? 1 : 0));
                std::string folderU8 = GcU8(folder);
                if (SalamanderGeneral->ChangePanelPathToDisk(panel, folderU8.c_str()))
                    SalamanderGeneral->FocusNameInPanel(panel, folderU8.c_str(), GcU8(name).c_str());
            }
            HWND main = SalamanderGeneral->GetMainWindowHWND();
            if (IsIconic(main))
                ShowWindow(main, SW_RESTORE);
            SetForegroundWindow(main);
            break;
        }
        case gmrPanelRefresh:
            SalamanderGeneral->PostChangeOnPathNotification(u8.c_str(), TRUE);
            break;
        case gmrSaveConfig:
            break;
        }
    }
}

// the folder of the source panel and its focused folder (FR-008), the main thread
static bool GcPanelStart(HWND parent, std::wstring* folder, std::wstring* focusedDir)
{
    CSalMaxPathBuffer buf;
    int type = 0;
    char* archiveOrFS = NULL;
    if (buf.Get() == NULL || !SalamanderGeneral->GetPanelPath(PANEL_SOURCE, buf.Get(), SAL_MAX_PATH_UTF8, &type, &archiveOrFS))
        return false;
    CSalGitPanelKind kind = type == PATH_TYPE_WINDOWS ? sgpkDisk : type == PATH_TYPE_ARCHIVE ? sgpkArchive
                                                                                             : sgpkPluginFS;
    std::wstring path;
    if (type == PATH_TYPE_ARCHIVE && archiveOrFS != NULL)
        path = GcW(std::string(buf.Get(), archiveOrFS - buf.Get()));
    else
        path = GcW(buf.Get());
    CSalGitStartResult r = SalGitStartFolder(kind, path, folder);
    if (r == sgsrRefusedFS)
    {
        CGcModalScope modal;
        SalamanderGeneral->SalMessageBox(parent, GcU8(GcStr(IDS_E_PLUGINFS)).c_str(), GcU8(GcStr(IDS_PLUGINNAME)).c_str(),
                                         MB_OK | MB_ICONINFORMATION);
        return false;
    }
    if (r != sgsrFolder)
        return false;
    focusedDir->clear();
    if (type == PATH_TYPE_WINDOWS)
    {
        BOOL isDir = FALSE;
        const CFileData* f = SalamanderGeneral->GetPanelFocusedItem(PANEL_SOURCE, &isDir);
        if (f != NULL && isDir && f->Name != NULL && strcmp(f->Name, "..") != 0)
        {
            std::wstring name = GcW(f->Name);
            *focusedDir = *folder + (folder->size() > 3 ? L"\\" : L"") + name;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// plug-in menu

DWORD WINAPI CPluginInterfaceForMenuExt::GetMenuItemState(int id, DWORD eventMask)
{
    return MENU_ITEM_STATE_ENABLED;
}

BOOL WINAPI CPluginInterfaceForMenuExt::ExecuteMenuItem(CSalamanderForOperationsAbstract* salamander, HWND parent, int id,
                                                        DWORD eventMask)
{
    switch (id)
    {
    case GC_MENUCMD_MAINREQ:
        GcRunMainRequests();
        break;
    case GC_MENUCMD_OPEN:
    {
#ifdef _DEBUG
        // 462 probe seam (specs/462-git-tab-order-drag/probe): the window without a folder of its own,
        // as Plugins > Git Client > Open Repository... opens it (the plug-in menu is not driven on the
        // hidden desktop)
        if (GetEnvironmentVariableW(L"TC462_GIT_NOPATH", NULL, 0) != 0)
        {
            GcOpenWindow({});
            break;
        }
#endif
        std::wstring folder, focused;
        if (GcPanelStart(parent, &folder, &focused))
            GcOpenWindow({folder + (focused.empty() ? L"" : L"\n" + focused)});
        break;
    }
    case GC_MENUCMD_OPENNEW:
        GcOpenWindow({L"?open"});
        break;
    case GC_MENUCMD_CLONE:
        GcOpenWindow({L"?clone"});
        break;
    case GC_MENUCMD_INIT:
    {
        std::wstring folder, focused;
        if (!GcPanelStart(parent, &folder, &focused))
            folder.clear();
        GcOpenWindow({L"?init\n" + folder});
        break;
    }
    }
    return FALSE; // nothing in the panel is selected or deselected
}

BOOL WINAPI CPluginInterfaceForMenuExt::HelpForMenuItem(HWND parent, int id)
{
    // 452: the Git Client has no help file (feature 548: the core never calls this any more)
    (void)parent;
    (void)id;
    return FALSE;
}

void WINAPI CPluginInterfaceForMenuExt::BuildMenu(HWND parent, CSalamanderBuildMenuAbstract* salamander) {}

// ---------------------------------------------------------------------------
// entry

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
        SalWinMessageBoxU8(salamander->GetParentWindow(), REQUIRE_LAST_VERSION_OF_SALAMANDER, PluginNameEN, MB_OK | MB_ICONERROR);
        return NULL;
    }

    HLanguage = salamander->LoadLanguageModule(salamander->GetParentWindow(), "Git Client");
    if (HLanguage == NULL)
        return NULL;

    SalamanderGeneral = salamander->GetSalamanderGeneral();
    SalamanderGUI = salamander->GetSalamanderGUI();

    GcGdiplusStart();

    // 452: no help file (no SetHelpFileName): Help > Git Documentation names Git's own

    salamander->SetBasicPluginData(LoadStrU8(IDS_PLUGINNAME), FUNCTION_CONFIGURATION | FUNCTION_LOADSAVECONFIGURATION,
                                   VERSINFO_VERSION_NO_PLATFORM, SAL_U8_LITERAL(VERSINFO_COPYRIGHT), LoadStrU8(IDS_PLUGIN_DESCRIPTION),
                                   "GITCLIENT", NULL, NULL);
    salamander->SetPluginHomePageURL(LoadStrU8(IDS_PLUGIN_HOME));
    return &PluginInterface;
}

// ---------------------------------------------------------------------------
// CPluginInterface

void WINAPI CPluginInterface::About(HWND parent)
{
    OnAbout(parent);
}

BOOL WINAPI CPluginInterface::Release(HWND parent, BOOL force)
{
    CALL_STACK_MESSAGE2("CPluginInterface::Release(, %d)", force);
    BOOL unattended = !force && SalamanderGeneral->IsUnattendedClose();
    HWND frame = GcMainFrameWindow();
    // a Git window inside a menu, a box or a shell command cannot close now (rule 143): refuse
    // before anything is cancelled - the decision has no side effects (088)
    if (frame != NULL && !force && GcModalThreads.load() > 0)
        return FALSE;
    if (frame != NULL)
    {
        // a running operation is never cancelled for an unattended close (088): refuse instead;
        // 455 P4: reads (refreshes, history) are cancelled - they lose nothing
        if (unattended && GcFrameOpsRunning > 0)
            return FALSE;
        if (!force && !unattended && GcFrameOpsRunning > 0)
        {
            // FR-016 (Q011): a write operation runs - wait for it or cancel closing; closing never
            // stops a running Git process (an idle window closes without a question)
            CGcModalScope modal;
            std::string text = GcU8(GcStr(IDS_GC_BUSYWNDS)), caption = GcU8(GcStr(IDS_PLUGINNAME));
            std::string btns = "1\t" + GcU8(GcStr(IDS_GC_BTN_WAIT)) + "\t2\t" + GcU8(GcStr(IDS_GC_BTN_CANCELCLOSE));
            MSGBOXEX_PARAMS mb;
            ZeroMemory(&mb, sizeof(mb));
            mb.HParent = parent;
            mb.Text = text.c_str();
            mb.Caption = caption.c_str();
            mb.Flags = MSGBOXEX_OKCANCEL | MSGBOXEX_ICONQUESTION;
            mb.AliasBtnNames = btns.c_str();
            if (SalamanderGeneral->SalMessageBoxEx(&mb) != IDOK)
                return FALSE;
            std::string wait = GcU8(GcStr(IDS_GC_WAITOP));
            SalamanderGeneral->CreateSafeWaitWindow(wait.c_str(), caption.c_str(), 300, TRUE, parent);
            bool cancelled = false;
            while (GcFrameOpsRunning > 0 && GcMainFrameWindow() != NULL)
            {
                if (SalamanderGeneral->GetSafeWaitWindowClosePressed())
                {
                    cancelled = true;
                    break;
                }
                Sleep(100);
            }
            SalamanderGeneral->DestroySafeWaitWindow();
            if (cancelled)
                return FALSE;
        }
        GcBroadcast(WM_GC_CLOSEALL, unattended || force ? 1 : 0, 0);
    }
    if (force)
    {
        // 455 P3: a forced unload ends every Git process of the plug-in first, so that its threads
        // return on their own before the DLL goes - a thread killed inside GcRun, or one still
        // running when the code is unmapped, crashed the program
        GcTerminateAllRuns();
    }
    BOOL ok = unattended ? GcThreadQueue.KillAll(FALSE, 5000) : GcThreadQueue.KillAll(force, force ? 5000 : 1000);
    if (!ok && !force)
        return FALSE;
    if (!GcWatchStopAll(force) && !force)
        return FALSE; // (review round 4, A-F2: the DLL stays while a watcher thread runs)
    // 455 P6: a background fetch the close left running gets a short time to finish, then it ends
    // (review round 4: 3 s - the program's exit waited up to 10 s for a slow or hanging remote)
    if (!GcWorkersStop(3000, FALSE))
    {
        GcTerminateAllRuns();
        if (!GcWorkersStop(2000, force) && !force)
            return FALSE;
    }
    GcFreePendingAsync(); // completions no window ran (posted while it closed)
    GcCredServerStop();   // 457: the askpass channel (no Git run is left)
#ifdef _DEBUG
    if (CGcSignInRequest::Live != 0) // 458 (R7-3): a question's reference was lost
        OutputDebugStringW(L"Git Client: sign-in requests still alive at unload\n");
#endif
    GcGdiplusStop();
    GcUnregisterClasses();
    return TRUE;
}

void WINAPI CPluginInterface::LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry)
{
    GcConfigLoad(regKey, registry);
}

void WINAPI CPluginInterface::SaveConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry)
{
    GcConfigSave(regKey, registry);
}

void WINAPI CPluginInterface::Configuration(HWND parent)
{
    GcOptionsDialog(parent);
}

void WINAPI CPluginInterface::Connect(HWND parent, CSalamanderConnectAbstract* salamander)
{
    CALL_STACK_MESSAGE1("CPluginInterface::Connect(,)");
    /* for the export_mnu.py script (salmenu.mnu of the Translator); keep in step with the calls below
MENU_TEMPLATE_ITEM PluginMenu[] =
{
    {MNTT_PB, 0
    {MNTT_IT, IDS_PM_OPEN
    {MNTT_IT, IDS_PM_OPENREPO
    {MNTT_IT, IDS_PM_CLONE
    {MNTT_IT, IDS_PM_INIT
    {MNTT_PE, 0
};
*/
    // Ctrl+Shift+G: free since the browser-like Go to Shortcut moved to Ctrl+Shift+L (449)
    salamander->AddMenuItem(0, LoadStrU8(IDS_PM_OPEN), SALHOTKEY('G', HOTKEYF_CONTROL | HOTKEYF_SHIFT), GC_MENUCMD_OPEN, FALSE,
                            MENU_EVENT_TRUE, MENU_EVENT_TRUE, MENU_SKILLLEVEL_ALL);
    salamander->AddMenuItem(-1, LoadStrU8(IDS_PM_OPENREPO), 0, GC_MENUCMD_OPENNEW, FALSE, MENU_EVENT_TRUE, MENU_EVENT_TRUE,
                            MENU_SKILLLEVEL_ALL);
    salamander->AddMenuItem(-1, NULL, 0, 0, FALSE, 0, 0, MENU_SKILLLEVEL_ALL);
    salamander->AddMenuItem(-1, LoadStrU8(IDS_PM_CLONE), 0, GC_MENUCMD_CLONE, FALSE, MENU_EVENT_TRUE, MENU_EVENT_TRUE,
                            MENU_SKILLLEVEL_ALL);
    salamander->AddMenuItem(-1, LoadStrU8(IDS_PM_INIT), 0, GC_MENUCMD_INIT, FALSE, MENU_EVENT_TRUE, MENU_EVENT_TRUE,
                            MENU_SKILLLEVEL_ALL);

    HBITMAP hBmp = (HBITMAP)HANDLES(LoadImageW(DLLInstance, MAKEINTRESOURCEW(IDB_PLUGINICO), IMAGE_BITMAP, 16, 16, LR_DEFAULTCOLOR));
    if (hBmp != NULL)
    {
        salamander->SetBitmapWithIcons(hBmp);
        HANDLES(DeleteObject(hBmp));
        salamander->SetPluginIcon(0);
        salamander->SetPluginMenuAndToolbarIcon(0);
    }
}

CPluginInterfaceForMenuExtAbstract* WINAPI CPluginInterface::GetInterfaceForMenuExt()
{
    return &InterfaceForMenuExt;
}

void WINAPI CPluginInterface::Event(int event, DWORD param)
{
    if (event == PLUGINEVENT_COLORSCHANGED || event == PLUGINEVENT_SETTINGCHANGE || event == PLUGINEVENT_CONFIGURATIONCHANGED)
    {
        GcPaletteRebuild();
        GcFontsRefresh();
        GcBroadcast(WM_GC_THEMECHANGED, 0, 0);
    }
}

void WINAPI CPluginInterface::ClearHistory(HWND parent)
{
    // FR-119: the recent list and the tabs to restore, in memory, in the windows and (at the next
    // save) in the stored configuration
    GcConfigChange([](CGcConfig& c)
                   {
        c.Recent.clear();
        c.OpenTabs.clear();
        c.OpenTabsActive = -1; });
    GcForgetAllMessages(); // the recent commit messages of every repository (messages.txt)
    GcBroadcast(WM_GC_HISTORYCLEARED, 0, 0);
}

void WINAPI CPluginInterface::AcceptChangeOnPathNotification(const char* path, BOOL includingSubdirs)
{
    GcBroadcast(WM_GC_FSCHANGE, 0, 0);
}

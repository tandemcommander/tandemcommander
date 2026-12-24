// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "dbg.h"

#include "7za/C/7zVersion.h" // feature 087: the 26.03 tree (C/ upper-case)

#include "7zip.h"
#include "dialogs.h"
#include "7zip.rh"
#include "7zip.rh2"
#include "lang\lang.rh"

// feature 087: no INITGUID here - the interface GUIDs are instantiated once,
// in 7zclient.cpp (Common/MyInitGuid.h); with the 26.03 headers a second
// definition here produced duplicate IID_* symbols
#include "7zclient.h"
#include "splloadstru8.h" // feature 130
#include "../../common/sallistingname.h" // feature 528: which paths the listing of an archive takes

// ****************************************************************************

HINSTANCE DLLInstance = NULL; // handle to the SPL module - language-independent resources
HINSTANCE HLanguage = NULL;   // handle to the SLG module - language-dependent resources

// plugin interface object; its methods are called from Salamander
CPluginInterface PluginInterface;
// CPluginInterface section for the archiver
CPluginInterfaceForArchiver InterfaceForArchiver;

// CPluginInterface section for the viewer
//CPluginInterfaceForViewer InterfaceForViewer;

// interface for the menu
CPluginInterfaceForMenuExt InterfaceForMenuExt;

// Salamander general interface - valid from startup until the plugin is unloaded
CSalamanderGeneralAbstract* SalamanderGeneral = NULL;

// interface for convenient work with files
CSalamanderSafeFileAbstract* SalamanderSafeFile = NULL;

// define the variable for "dbg.h"
CSalamanderDebugAbstract* SalamanderDebug = NULL;

// define the variable for "spl_com.h"
int SalamanderVersion = 0;

// interface providing customized Windows controls used in Salamander
CSalamanderGUIAbstract* SalamanderGUI = NULL;

int ConfigVersion = 0;

// CURRENT_CONFIG_VERSION history
// 1: ?
// 2: ?
// 3: Igor changed the default values for LZMA compression (dictionary size, etc.). There are more changes,
//    so Honza Patera and I agreed that when importing old configurations we will
//    ignore the compression settings and use these new defaults.
// 4: feature 087 - RAR is read by the plug-in: "rar;r##" panel archiver (view only) and "*.rar" in
//    the custom unpacker masks.
// 5: feature 089 - the "rar;r##" registration is repeated once: the core now lets an installed
//    plug-in take over the record of an external archiver that can never browse, so an updated
//    configuration ends like a new one (and a record joined by a development build of 087 is repaired).
#define CURRENT_CONFIG_VERSION 5
const char* CONFIG_VERSION = "Version";

CConfig Config;

int SortByExtDirsAsFiles = FALSE; // current value of the Salamander configuration variable SALCFG_SORTBYEXTDIRSASFILES

// global variables used to store pointers to Salamander's global variables
// shared for both the archiver and FS
const CFileData** TransferFileData = NULL;
int* TransferIsDir = NULL;
char* TransferBuffer = NULL;
int* TransferLen = NULL;
DWORD* TransferRowData = NULL;
CPluginDataInterfaceAbstract** TransferPluginDataIface = NULL;
DWORD* TransferActCustomData = NULL;

// names of the entries in the registry
const char* CONFIG_SHOW_EXTENDED_OPTIONS = "Show Extended Options";
const char* CONFIG_EXTENDED_LIST_INFO = "Extended List Info";
const char* CONFIG_LIST_INFO_PACKED_SIZE = "List Info Packed Size";
const char* CONFIG_LIST_INFO_METHOD = "List Info Method";

const char* CONFIG_COL_PACKEDSIZE_FIXEDWIDTH = "Column PackedSize FixedWidth";
const char* CONFIG_COL_PACKEDSIZE_WIDTH = "Column PackedSize Width";
const char* CONFIG_COL_METHOD_FIXEDWIDTH = "Column Method FixedWidth";
const char* CONFIG_COL_METHOD_WIDTH = "Column Method Width";

const char* CONFIG_COMPRESS_LEVEL = "Compression Level";
const char* CONFIG_COMPRESS_METHOD = "Compression Method";
const char* CONFIG_DICT_SIZE = "Dictionary Size";
const char* CONFIG_WORD_SIZE = "Word Size";
const char* CONFIG_SOLID_ARCHIVE = "Solid Archive";

// menu id
#define IDM_TESTARCHIVE 1

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    switch (fdwReason)
    {
    case DLL_PROCESS_ATTACH:
    {
        DLLInstance = hinstDLL;
        break;
    }

    case DLL_PROCESS_DETACH:
    {
        break;
    }
    }
    return TRUE; // DLL can be loaded
}

// feature 130: the text as UTF-8, for a sentence that holds a file name or another UTF-8 text
const char* LoadStrU8(int resID)
{
    return SplLoadStrU8(SalamanderGeneral, HLanguage, resID);
}

int WINAPI SalamanderPluginGetReqVer()
{
    return LAST_VERSION_OF_SALAMANDER;
}

void WINAPI HTMLHelpCallback(HWND hWindow, UINT helpID)
{
    SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);
}

CPluginInterfaceAbstract* WINAPI SalamanderPluginEntry(CSalamanderPluginEntryAbstract* salamander)
{
    // set SalamanderDebug for "dbg.h"
    SalamanderDebug = salamander->GetSalamanderDebug();
    // set SalamanderVersion for "spl_com.h"
    SalamanderVersion = salamander->GetVersion();

    CALL_STACK_MESSAGE1("SalamanderPluginEntry()");

    // this plugin is built for the current version of Salamander and newer - verify that
    if (SalamanderVersion < LAST_VERSION_OF_SALAMANDER)
    { // reject older versions
        SalWinMessageBoxU8(salamander->GetParentWindow(),
                   REQUIRE_LAST_VERSION_OF_SALAMANDER,
                   "7-Zip" /* do not translate */, MB_OK | MB_ICONERROR);
        return NULL;
    }

    // load the language module (.slg)
    HLanguage = salamander->LoadLanguageModule(salamander->GetParentWindow(), "7-Zip" /* do not translate */);
    if (HLanguage == NULL)
        return NULL;

    // obtain Salamander's general interface
    SalamanderGeneral = salamander->GetSalamanderGeneral();
    SalamanderSafeFile = salamander->GetSalamanderSafeFile();
    // obtain the interface that provides customized Windows controls used in Salamander
    SalamanderGUI = salamander->GetSalamanderGUI();

    // set the help file name
    SalamanderGeneral->SetHelpFileName("7zip.chm");

    SalamanderGeneral->GetConfigParameter(SALCFG_SORTBYEXTDIRSASFILES, &SortByExtDirsAsFiles,
                                          sizeof(SortByExtDirsAsFiles), NULL);

    if (!InterfaceForArchiver.Init())
        return NULL;

    if (!InitializeWinLib("7zip", DLLInstance))
        return NULL;
    SetWinLibStrings("Invalid number!", LoadStrU8(IDS_PLUGINNAME));
    SetupWinLibHelp(HTMLHelpCallback);
    SetupWinLibTheme(SalamanderGeneral); // feature 036: dark theme for WinLib dialogs

    // set the basic plugin information
    salamander->SetBasicPluginData(LoadStrU8(IDS_PLUGINNAME),
                                   FUNCTION_PANELARCHIVERVIEW | FUNCTION_CUSTOMARCHIVERUNPACK |
                                       FUNCTION_PANELARCHIVEREDIT | FUNCTION_CUSTOMARCHIVERPACK |
                                       FUNCTION_CONFIGURATION | FUNCTION_LOADSAVECONFIGURATION,
                                   VERSINFO_VERSION_NO_PLATFORM, SAL_U8_LITERAL(VERSINFO_COPYRIGHT), LoadStrU8(IDS_PLUGIN_DESCRIPTION),
                                   "7zip", "7z;rar");

    salamander->SetPluginHomePageURL("www.tandemcommander.org");

    return &PluginInterface;
}

char* FormatAllocV(const char* format, va_list args)
{
    va_list args2;
    va_copy(args2, args);
    int len = _vscprintf(format, args2);
    va_end(args2);
    char* text = len >= 0 ? (char*)malloc(len + 1) : NULL;
    if (text != NULL)
        _vsnprintf_s(text, len + 1, _TRUNCATE, format, args);
    return text;
}

char* FormatAlloc(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    char* text = FormatAllocV(format, args);
    va_end(args);
    return text;
}

BOOL Warning(int resID, BOOL quiet, ...)
{
    if (!quiet)
    {
        va_list arglist;
        va_start(arglist, quiet);
        char* buf = FormatAllocV(LoadStrU8(resID), arglist); // feature 528: on the heap (paths can be long)
        va_end(arglist);

        SalamanderGeneral->ShowMessageBox(buf != NULL ? buf : LoadStrU8(IDS_INSUFFICIENT_MEMORY), LoadStrU8(IDS_PLUGINNAME), MSGBOX_WARNING);
        free(buf);
    }
    return FALSE;
}

BOOL Error(int resID, BOOL quiet, ...)
{
    if (!quiet)
    {
        va_list arglist;
        va_start(arglist, quiet);
        // feature 130: the paths are UTF-8, so is the template; feature 528: on the heap, a path is never cut
        char* buf = FormatAllocV(LoadStrU8(resID), arglist);
        va_end(arglist);

        SalamanderGeneral->ShowMessageBox(buf != NULL ? buf : LoadStrU8(IDS_INSUFFICIENT_MEMORY), LoadStrU8(IDS_PLUGINNAME), MSGBOX_ERROR);
        free(buf);
    }
    return FALSE;
}

BOOL Error(HWND hParent, int resID, BOOL quiet, ...)
{
    if (!quiet)
    {
        va_list arglist;
        va_start(arglist, quiet);
        char* buf = FormatAllocV(LoadStrU8(resID), arglist); // feature 528: on the heap (paths can be long)
        va_end(arglist);

        SalamanderGeneral->SalMessageBox(hParent, buf != NULL ? buf : LoadStrU8(IDS_INSUFFICIENT_MEMORY), LoadStrU8(IDS_PLUGINNAME), MB_OK);
        free(buf);
    }
    return FALSE;
}

/*
BOOL
SysError(char *msg, DWORD err, BOOL quiet)
{
  if (!quiet)
    if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES)  // this is an error
    {
      char buf[1024];
      sprintf(buf, "%s\n\n%s", msg, SalamanderGeneral->GetErrorText(err));
      SalamanderGeneral->ShowMessageBox(buf, LoadStrU8(IDS_PLUGINNAME), MSGBOX_ERROR);
    }

  return FALSE;
}
*/

BOOL SysError(int resID, DWORD err, BOOL quiet, ...)
{
    if (!quiet)
    {
        va_list arglist;
        va_start(arglist, quiet);
        // feature 130: the paths and GetErrorText() are UTF-8, so is the template; feature 528: on the
        // heap, a path is never cut
        char* msg = FormatAllocV(LoadStrU8(resID), arglist);
        va_end(arglist);

        char* buf = msg != NULL ? FormatAlloc("%s\n\n%s", msg, SalamanderGeneral->GetErrorText(err)) : NULL;
        SalamanderGeneral->ShowMessageBox(buf != NULL ? buf : LoadStrU8(IDS_INSUFFICIENT_MEMORY), LoadStrU8(IDS_PLUGINNAME), MSGBOX_ERROR);
        free(buf);
        free(msg);
    }

    return FALSE;
}
/*
BOOL SysError(int title, int error, ...)
{
  int lastErr = GetLastError();
  CALL_STACK_MESSAGE3("SysError(%d, %d, ...)", title, error);
  char buf[1024];
  *buf = 0;
  va_list arglist;
  va_start(arglist, error);
  vsprintf(buf, LoadStrU8(error), arglist);
  va_end(arglist);
  if (lastErr != ERROR_SUCCESS)
  {
    strcat(buf, " ");
    int l = strlen(buf);
    SalSystemErrorTextU8(lastErr, buf + l, 1024 - l);
  }
  SalamanderGeneral->ShowMessageBox(buf, LoadStrU8(title), MSGBOX_ERROR);
  return FALSE;
}
*/

void GetInfo(char* buffer, const FILETIME* lastWrite, CQuadWord size)
{
    CALL_STACK_MESSAGE2("GetInfo(, , 0x%I64X)", size.Value);
    SYSTEMTIME st;
    FILETIME ft;
    FileTimeToLocalFileTime(lastWrite, &ft);
    FileTimeToSystemTime(&ft, &st);

    char date[50], time[50], number[50];
    if (SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, &st, NULL, time, 50) == 0)
        sprintf(time, "%u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
    if (SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, date, 50) == 0)
        sprintf(date, "%u.%u.%u", st.wDay, st.wMonth, st.wYear);
    sprintf(buffer, "%s, %s, %s", SalamanderGeneral->NumberToStr(number, size), date, time);
}

void GetInfo(char* buffer, const FILETIME* lastWrite, UINT64 size)
{
    CALL_STACK_MESSAGE2("GetInfo(, , 0x%I64X)", size);
    SYSTEMTIME st;
    FILETIME ft;
    FileTimeToLocalFileTime(lastWrite, &ft);
    FileTimeToSystemTime(&ft, &st);

    CQuadWord qwsize;
    qwsize.Value = size;

    char date[50], time[50], number[50];
    if (SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, &st, NULL, time, 50) == 0)
        sprintf(time, "%u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
    if (SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, date, 50) == 0)
        sprintf(date, "%u.%u.%u", st.wDay, st.wMonth, st.wYear);
    sprintf(buffer, "%s, %s, %s", SalamanderGeneral->NumberToStr(number, qwsize), date, time);
}

// ****************************************************************************
//
// W-API file helpers
//
// Interface 104 hands us UTF-8 paths that may be longer than MAX_PATH. The -A
// entry points would reinterpret them in the ANSI code page, so every file API
// the plugin calls itself goes through UTF-16 + the \\?\ prefix (splunicode.h).
//

HANDLE CreateFileU8(const char* fileName, DWORD desiredAccess, DWORD shareMode,
                    DWORD creationDisposition)
{
    WCHAR* wFileName = SplU8ToWExtAlloc(fileName);
    if (wFileName == NULL)
    {
        ::SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }
    HANDLE file = ::CreateFileW(wFileName, desiredAccess, shareMode, NULL, creationDisposition,
                                FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD err = ::GetLastError();
    free(wFileName);
    ::SetLastError(err); // preserve CreateFileW's error across free()
    return file;
}

BOOL DeleteFileU8(const char* fileName)
{
    WCHAR* wFileName = SplU8ToWExtAlloc(fileName);
    if (wFileName == NULL)
    {
        ::SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = ::DeleteFileW(wFileName);
    DWORD err = ::GetLastError();
    free(wFileName);
    ::SetLastError(err); // preserve DeleteFileW's error across free()
    return ret;
}

BOOL RemoveDirectoryU8(const char* dirName)
{
    WCHAR* wDirName = SplU8ToWExtAlloc(dirName);
    if (wDirName == NULL)
    {
        ::SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = ::RemoveDirectoryW(wDirName);
    DWORD err = ::GetLastError();
    free(wDirName);
    ::SetLastError(err); // preserve RemoveDirectoryW's error across free()
    return ret;
}

// feature 087: used to tell a missing volume of a multi-part archive (open.cpp)
DWORD GetFileAttributesU8(const char* fileName)
{
    WCHAR* wFileName = SplU8ToWExtAlloc(fileName);
    if (wFileName == NULL)
        return INVALID_FILE_ATTRIBUTES;
    DWORD ret = ::GetFileAttributesW(wFileName);
    free(wFileName);
    return ret;
}

BOOL SetFileAttributesU8(const char* fileName, DWORD fileAttributes)
{
    WCHAR* wFileName = SplU8ToWExtAlloc(fileName);
    if (wFileName == NULL)
    {
        ::SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = ::SetFileAttributesW(wFileName, fileAttributes);
    DWORD err = ::GetLastError();
    free(wFileName);
    ::SetLastError(err); // preserve SetFileAttributesW's error across free()
    return ret;
}

BOOL SafeDeleteFile(const char* fileName, BOOL& silent)
{
    int mbRet;

    do
    {
        mbRet = DIALOG_OK;
        if (!DeleteFileU8(fileName) && !silent)
        {
            DWORD err = ::GetLastError();
            mbRet = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYSKIPCANCEL,
                                                   fileName, SalamanderGeneral->GetErrorText(err), LoadStrU8(IDS_DELETE_ERROR));
        }
    } while (mbRet == DIALOG_RETRY);

    BOOL ret = FALSE;
    switch (mbRet)
    {
    case DIALOG_OK:
        ret = TRUE;
        break;
    case DIALOG_CANCEL:
        ret = FALSE;
        break;
    case DIALOG_SKIP:
        ret = TRUE;
        break;
    case DIALOG_SKIPALL:
        ret = TRUE;
        silent = TRUE;
        break;
    }

    return ret;
}

BOOL SafeRemoveDirectory(const char* fileName, BOOL& silent)
{
    int mbRet;

    do
    {
        mbRet = DIALOG_OK;
        if (!RemoveDirectoryU8(fileName) && !silent)
        {
            DWORD err = ::GetLastError();
            mbRet = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYSKIPCANCEL,
                                                   fileName, SalamanderGeneral->GetErrorText(err), LoadStrU8(IDS_DELETE_ERROR));
        }
    } while (mbRet == DIALOG_RETRY);

    BOOL ret = FALSE;
    switch (mbRet)
    {
    case DIALOG_OK:
        ret = TRUE;
        break;
    case DIALOG_CANCEL:
        ret = FALSE;
        break;
    case DIALOG_SKIP:
        ret = TRUE;
        break;
    case DIALOG_SKIPALL:
        ret = TRUE;
        silent = TRUE;
        break;
    }

    return ret;
}

// ****************************************************************************
//
// CPluginInterface
//

void CPluginInterface::About(HWND parent)
{
    char buf[1000];
    _snprintf_s(buf, _TRUNCATE,
                SAL_U8_LITERAL("%s " VERSINFO_VERSION "\n"
                               "7za.dll " MY_VERSION "\n\n"
                               VERSINFO_COPYRIGHT "\n" MY_COPYRIGHT_CR "\n\n"
                               "%s"), // the 7-Zip engine's version, the copyright of Igor Pavlov
                LoadStrU8(IDS_PLUGINNAME),
                LoadStrU8(IDS_PLUGIN_DESCRIPTION));
    SalamanderGeneral->SalMessageBox(parent, buf, LoadStrU8(IDS_ABOUT), MB_OK | MB_ICONINFORMATION);
}

BOOL CPluginInterface::Release(HWND parent, BOOL force)
{
    CALL_STACK_MESSAGE2("CPluginInterface::Release(, %d)", force);

    ReleaseWinLib(DLLInstance);

    return TRUE;
}

void CPluginInterface::SetDefaultConfiguration()
{
    Config.ExtendedListInfo = FALSE;
    Config.ListInfoMethod = FALSE;
    Config.ListInfoPackedSize = FALSE;

    Config.ColumnPackedSizeFixedWidth = 0;
    Config.ColumnPackedSizeWidth = 0;
    Config.ColumnMethodFixedWidth = 0;
    Config.ColumnMethodWidth = 0;

    Config.ShowExtendedOptions = TRUE;

    Config.CompressParams.CompressLevel = COMPRESS_LEVEL_NORMAL;
    Config.CompressParams.Method = CCompressParams::LZMA;
    Config.CompressParams.DictSize = 16 * 1024; // Dictionary Size in KB
    Config.CompressParams.WordSize = 32;
    Config.CompressParams.SolidArchive = TRUE;
}

void CPluginInterface::LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry)
{
    CALL_STACK_MESSAGE1("CPluginInterface::LoadConfiguration(, ,)");

    if (regKey != NULL) // load from the registry
    {
        if (!registry->GetValue(regKey, CONFIG_VERSION, REG_DWORD, &ConfigVersion, sizeof(DWORD)))
            ConfigVersion = 0; // default configuration
    }
    else
    {
        ConfigVersion = 0; // default configuration
    }

    // set config defaults
    SetDefaultConfiguration();

    if (regKey != NULL) // load from the registry
    {
        registry->GetValue(regKey, CONFIG_SHOW_EXTENDED_OPTIONS, REG_DWORD, &Config.ShowExtendedOptions, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_EXTENDED_LIST_INFO, REG_DWORD, &Config.ExtendedListInfo, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_LIST_INFO_PACKED_SIZE, REG_DWORD, &Config.ListInfoPackedSize, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_LIST_INFO_METHOD, REG_DWORD, &Config.ListInfoMethod, sizeof(DWORD));

        registry->GetValue(regKey, CONFIG_COL_PACKEDSIZE_FIXEDWIDTH, REG_DWORD, &Config.ColumnPackedSizeFixedWidth, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_COL_PACKEDSIZE_WIDTH, REG_DWORD, &Config.ColumnPackedSizeWidth, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_COL_METHOD_FIXEDWIDTH, REG_DWORD, &Config.ColumnMethodFixedWidth, sizeof(DWORD));
        registry->GetValue(regKey, CONFIG_COL_METHOD_WIDTH, REG_DWORD, &Config.ColumnMethodWidth, sizeof(DWORD));

        if (ConfigVersion >= 1)
        {
            // compression params
            registry->GetValue(regKey, CONFIG_SOLID_ARCHIVE, REG_DWORD, &Config.CompressParams.SolidArchive, sizeof(DWORD));
            if (registry->GetValue(regKey, CONFIG_COMPRESS_METHOD, REG_DWORD, &Config.CompressParams.Method, sizeof(DWORD)) &&
                (Config.CompressParams.Method != CCompressParams::LZMA || ConfigVersion >= 3)) // for configuration version 3 we reset the defaults for LZMA because they differ
            {
                registry->GetValue(regKey, CONFIG_COMPRESS_LEVEL, REG_DWORD, &Config.CompressParams.CompressLevel, sizeof(DWORD));
                registry->GetValue(regKey, CONFIG_DICT_SIZE, REG_DWORD, &Config.CompressParams.DictSize, sizeof(DWORD));
                registry->GetValue(regKey, CONFIG_WORD_SIZE, REG_DWORD, &Config.CompressParams.WordSize, sizeof(DWORD));
            }
        }
    }
}

void CPluginInterface::SaveConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry)
{
    CALL_STACK_MESSAGE1("CPluginInterface::SaveConfiguration(, ,)");

    DWORD v = CURRENT_CONFIG_VERSION;
    registry->SetValue(regKey, CONFIG_VERSION, REG_DWORD, &v, sizeof(DWORD));

    registry->SetValue(regKey, CONFIG_SHOW_EXTENDED_OPTIONS, REG_DWORD, &Config.ShowExtendedOptions, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_EXTENDED_LIST_INFO, REG_DWORD, &Config.ExtendedListInfo, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_LIST_INFO_PACKED_SIZE, REG_DWORD, &Config.ListInfoPackedSize, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_LIST_INFO_METHOD, REG_DWORD, &Config.ListInfoMethod, sizeof(DWORD));

    registry->SetValue(regKey, CONFIG_COL_PACKEDSIZE_FIXEDWIDTH, REG_DWORD, &Config.ColumnPackedSizeFixedWidth, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_COL_PACKEDSIZE_WIDTH, REG_DWORD, &Config.ColumnPackedSizeWidth, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_COL_METHOD_FIXEDWIDTH, REG_DWORD, &Config.ColumnMethodFixedWidth, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_COL_METHOD_WIDTH, REG_DWORD, &Config.ColumnMethodWidth, sizeof(DWORD));

    // config version == 2
    // compression params
    registry->SetValue(regKey, CONFIG_COMPRESS_LEVEL, REG_DWORD, &Config.CompressParams.CompressLevel, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_COMPRESS_METHOD, REG_DWORD, &Config.CompressParams.Method, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_DICT_SIZE, REG_DWORD, &Config.CompressParams.DictSize, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_WORD_SIZE, REG_DWORD, &Config.CompressParams.WordSize, sizeof(DWORD));
    registry->SetValue(regKey, CONFIG_SOLID_ARCHIVE, REG_DWORD, &Config.CompressParams.SolidArchive, sizeof(DWORD));
}

void CPluginInterface::Configuration(HWND parent)
{
    CConfigurationDialog dlg(parent);

    dlg.Cfg = Config;
    if (dlg.Execute() == IDOK)
    {
        Config = dlg.Cfg;
        if (SalamanderGeneral->GetPanelPluginData(PANEL_LEFT) != NULL)
            SalamanderGeneral->PostRefreshPanelPath(PANEL_LEFT);
        if (SalamanderGeneral->GetPanelPluginData(PANEL_RIGHT) != NULL)
            SalamanderGeneral->PostRefreshPanelPath(PANEL_RIGHT);
    }
}

void CPluginInterface::Connect(HWND parent, CSalamanderConnectAbstract* salamander)
{
    CALL_STACK_MESSAGE1("CPluginInterface::Connect(,)");

    // when adding more extensions we must raise CURRENT_CONFIG_VERSION

    // BASIC SECTION
    // AddViewer and AddPanelArchiver are handled by the UPGRADE SECTION
    //  salamander->AddViewer("*.7z", FALSE); // default (plugin installation), otherwise Salamander ignores it

    salamander->AddPanelArchiver("7z", TRUE, FALSE);

    // feature 087 (P8): RAR is read-only, so it is registered for "view" only. The core takes
    // its "rar;r##" record over: the plug-in becomes the unpacker and the record keeps its packer
    // (WinRAR console, feature 084) - on a new installation of the plug-in by the overlap
    // take-over, on an installed one (configuration 1-4) by the rule of feature 089
    // (specs/089-7zip-followups/contracts/association-takeover.md), so both end the same.
    salamander->AddPanelArchiver("rar;r##", FALSE, ConfigVersion >= 1 && ConfigVersion < 5);

    salamander->AddCustomPacker("7-Zip (Plugin)", "7z", ConfigVersion < 1);
    salamander->AddCustomUnpacker("7-Zip (Plugin)", "*.7z;*.rar", ConfigVersion < 4);

    /* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep it synchronized with the calls to salamander->AddMenuItem() below...
MENU_TEMPLATE_ITEM PluginMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_TESTARCHIVE
  {MNTT_PE, 0
};
*/

    // add a diagnostic menu item that lets users easily send the first 1 MB of an ISO image
    // add a menu item for testing archive integrity
    salamander->AddMenuItem(-1, LoadStrU8(IDS_TESTARCHIVE), 0, IDM_TESTARCHIVE, FALSE, MENU_EVENT_ARCHIVE_FOCUSED,
                            MENU_EVENT_TRUE, MENU_SKILLLEVEL_ALL);

    // set the plugin icon
    HBITMAP hBmp = (HBITMAP)LoadImageW(DLLInstance, MAKEINTRESOURCEW(IDB_7ZIP),
                                       IMAGE_BITMAP, 16, 16, LR_DEFAULTCOLOR);
    salamander->SetBitmapWithIcons(hBmp);
    DeleteObject(hBmp);
    salamander->SetPluginIcon(0);
    salamander->SetPluginMenuAndToolbarIcon(0);

    /*
  // UPGRADE SECTION
  if (ConfigVersion < 2) // add nrg, pdi, cdi, cif, ncd
  {
    salamander->AddViewer("*.nrg;*.pdi;*.cdi;*.cif;*.ncd", TRUE);
    salamander->AddPanelArchiver("nrg;pdi;cdi;cif;ncd", FALSE, TRUE);
  }

  if (ConfigVersion < 3) // add c2d
  {
    salamander->AddViewer("*.c2d", TRUE);
    salamander->AddPanelArchiver("c2d", FALSE, TRUE);
  }
*/
}

void CPluginInterface::Event(int event, DWORD param)
{
    if (event == PLUGINEVENT_CONFIGURATIONCHANGED)
    {
        SalamanderGeneral->GetConfigParameter(SALCFG_SORTBYEXTDIRSASFILES, &SortByExtDirsAsFiles,
                                              sizeof(SortByExtDirsAsFiles), NULL);
    }
}

void CPluginInterface::ReleasePluginDataInterface(CPluginDataInterfaceAbstract* pluginData)
{
    delete ((CPluginDataInterface*)pluginData);
}

CPluginInterfaceForArchiverAbstract*
CPluginInterface::GetInterfaceForArchiver()
{
    return &InterfaceForArchiver;
}

/*
CPluginInterfaceForViewerAbstract *
CPluginInterface::GetInterfaceForViewer()
{
  return &InterfaceForViewer;
}
*/

CPluginInterfaceForMenuExtAbstract*
CPluginInterface::GetInterfaceForMenuExt()
{
    return &InterfaceForMenuExt;
}

// ****************************************************************************
//
// CPluginInterfaceForArchiver
//

CPluginInterfaceForArchiver::CPluginInterfaceForArchiver()
{
}

BOOL CPluginInterfaceForArchiver::Init()
{
    CALL_STACK_MESSAGE1("CPluginInterfaceForArchiver::Init()");

    return TRUE;
}

BOOL CPluginInterfaceForArchiver::ListArchive(CSalamanderForOperationsAbstract* salamander,
                                              const char* fileName,
                                              CSalamanderDirectoryAbstract* dir,
                                              CPluginDataInterfaceAbstract*& pluginDataPar)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::ListArchive(, %s, ,)", fileName);

    C7zClient* client = new C7zClient();
    if (client == NULL)
        return Error(IDS_INSUFFICIENT_MEMORY);

    CPluginDataInterface* pluginData;
    pluginDataPar = pluginData = new CPluginDataInterface(client);
    if (pluginData == NULL)
    {
        delete client;
        return Error(IDS_INSUFFICIENT_MEMORY);
    }

    // open the archive
    // pass the complete listing to the Salamander core
    if (!client->ListArchive(fileName, dir, pluginData, pluginData->Password))
    {
        delete pluginData;
        return FALSE;
    }

    return TRUE;
}

void FreeString(void* strig)
{
    free(strig);
}

BOOL CPluginInterfaceForArchiver::UnpackArchive(CSalamanderForOperationsAbstract* salamander, const char* fileName,
                                                CPluginDataInterfaceAbstract* pluginDataPar, const char* targetDir,
                                                const char* archiveRoot, SalEnumSelection next, void* nextParam)
{
    CALL_STACK_MESSAGE4("CPluginInterfaceForArchiver::UnpackArchive(, %s, , %s, %s, ,)", fileName, targetDir, archiveRoot);

    if (pluginDataPar == NULL)
    {
        TRACE_E("Internal error");
        return FALSE;
    }

    CPluginDataInterface* pluginData = (CPluginDataInterface*)pluginDataPar;
    C7zClient* client = pluginData->Get7zClient();
    if (client == NULL)
    {
        TRACE_E("Internal error");
        return FALSE;
    }

    BOOL ret = FALSE;
    // compute 'totalSize' for the progress dialog
    BOOL isDir;
    CQuadWord size;
    CQuadWord totalSize(0, 0);
    int itemCount = 0; // number of processed items
    const char* name;
    const CFileData* fileData;
    int errorOccured;

    // first compute how much we will process and how large it will be
    while ((name = next(SalamanderGeneral->GetMsgBoxParent(), 1, &isDir, &size, &fileData, nextParam, &errorOccured)) != NULL)
    {
        if (fileData->PluginData != 0)
            itemCount++;

        totalSize += size;
    }
    // check whether an error occurred and the user did not request cancellation
    if (errorOccured == SALENUM_CANCEL)
        return FALSE;

    BOOL delTempDir = TRUE;
    if (itemCount > 0 &&
        SalamanderGeneral->TestFreeSpace(SalamanderGeneral->GetMsgBoxParent(),
                                         targetDir, totalSize, LoadStrU8(IDS_UNPACKING_ARCHIVE)))
    {
        salamander->OpenProgressDialog(LoadStrU8(IDS_UNPACKING_ARCHIVE), FALSE, NULL, FALSE);
        salamander->ProgressDialogAddText(LoadStrU8(IDS_READING_ARCHIVEITEMS), FALSE);

        // store the processed items in an array
        TIndirectArray<CArchiveItemInfo> itemList(itemCount, 10, dtDelete);
        next(NULL, -1, NULL, NULL, NULL, nextParam, NULL);
        errorOccured = SALENUM_SUCCESS;
        while ((name = next(NULL /* we do not log errors the second time */, 1, &isDir, &size, &fileData, nextParam, &errorOccured)) != NULL)
        {
            if (fileData->PluginData != 0)
            {
                CArchiveItemInfo* aii = new CArchiveItemInfo(name, fileData, isDir == TRUE);
                if (aii == NULL)
                    return Error(IDS_INSUFFICIENT_MEMORY);
                itemList.Add(aii);
            }
        }
        if (errorOccured == SALENUM_CANCEL) // feature 528: low memory for a long path - the list is not whole
        {
            salamander->CloseProgressDialog();
            return FALSE;
        }

        salamander->ProgressDialogAddText(LoadStrU8(IDS_UNPACKING), FALSE);
        // feature 087: only a complete extraction is a success (no failed item, no link left
        // out); Skip at the overwrite prompt is the user's choice and does not count
        ret = client->Decompress(salamander, fileName, targetDir, &itemList, pluginData->Password) == OPER_OK;
        salamander->CloseProgressDialog();
    }

    return ret;
}

BOOL CPluginInterfaceForArchiver::UnpackOneFile(CSalamanderForOperationsAbstract* salamander,
                                                const char* fileName, CPluginDataInterfaceAbstract* pluginDataPar,
                                                const char* nameInArchive, const CFileData* fileData,
                                                const char* targetDir, const char* newFileName,
                                                BOOL* renamingNotSupported)
{
    CALL_STACK_MESSAGE4("CPluginInterfaceForArchiver::UnpackOneFile(, %s, , %s, , %s, ,)", fileName,
                        nameInArchive, targetDir);

    if (newFileName != NULL)
    {
        *renamingNotSupported = TRUE;
        return FALSE;
    }

    if (pluginDataPar == NULL)
    {
        TRACE_E("Internal error");
        return FALSE;
    }

    CPluginDataInterface* pluginData = (CPluginDataInterface*)pluginDataPar;
    C7zClient* client = pluginData->Get7zClient();
    if (client == NULL)
    {
        TRACE_E("Internal error");
        return FALSE;
    }

    BOOL ret = FALSE;
    TIndirectArray<CArchiveItemInfo> archiveItems(1, 10, dtDelete);
    if (fileData->PluginData != 0)
    {
        CArchiveItemInfo* aii = new CArchiveItemInfo(fileData->Name, fileData, FALSE);
        if (aii == NULL)
            return Error(IDS_INSUFFICIENT_MEMORY);
        archiveItems.Add(aii);

        if (SalamanderGeneral->TestFreeSpace(SalamanderGeneral->GetMsgBoxParent(),
                                             targetDir, CQuadWord(fileData->Size), LoadStrU8(IDS_UNPACKING_ARCHIVE)))
        {
            salamander->OpenProgressDialog(LoadStrU8(IDS_UNPACKING_ARCHIVE), FALSE, NULL, FALSE);
            ret = client->Decompress(salamander, fileName, targetDir, &archiveItems, pluginData->Password, TRUE) == OPER_OK;
            //      ret = client->Decompress(salamander, fileName, targetDir, &archiveItems) == OPER_OK;
            salamander->CloseProgressDialog();
        }
    }

    return ret;
}

// feature 528: one level of the walks below - a listing may be SAL_LISTING_MAX_DEPTH folders deep, so its
// levels are kept on the heap, not on the stack
struct CWalkLevel
{
    CSalamanderDirectoryAbstract const* Dir;
    int NextDir; // the next subfolder to enter; -1 = the files were not done yet
    int PathLen; // length of the path of 'Dir' in the shared buffer
};

// NOTE: it is assumed itemCount is inited on entry
// feature 528: FALSE = low memory (not reported)
static BOOL CalcSize(CSalamanderDirectoryAbstract const* rootDir, const char* mask, CQuadWord& size, int& itemCount)
{
    try
    {
        std::vector<CSalamanderDirectoryAbstract const*> pending(1, rootDir);
        while (!pending.empty())
        {
            CSalamanderDirectoryAbstract const* dir = pending.back();
            pending.pop_back();

            int count = dir->GetFilesCount();
            int i;
            for (i = 0; i < count; i++)
            {
                CFileData const* file = dir->GetFile(i);
                if (SalamanderGeneral->AgreeMask(file->Name, mask, file->Ext[0] != 0))
                {
                    size += file->Size + CQuadWord(1, 0);
                    if (file->PluginData != 0)
                        itemCount++;
                }
            }

            count = dir->GetDirsCount();
            int j;
            for (j = 0; j < count; j++)
            {
                if (dir->GetDir(j)->PluginData != 0)
                    itemCount++;
                pending.push_back(dir->GetSalDir(j));
            }
        }
    }
    catch (const std::bad_alloc&)
    {
        return FALSE;
    }
    return TRUE;
}

// 'archivePath' is a UTF-8 path inside the archive, a buffer of U8_MAX_PATH bytes; it is the one buffer of
// the whole walk. 'leftOut' is set to TRUE when an item's path did not fit (it is not on the list)
static int GatherItems(CSalamanderDirectoryAbstract const* rootDir, const char* mask, TIndirectArray<CArchiveItemInfo>* archiveItems,
                       char* archivePath, BOOL* leftOut)
{
    try
    {
        std::vector<CWalkLevel> levels;
        CWalkLevel first = {rootDir, -1, lstrlen(archivePath)};
        levels.push_back(first);
        while (!levels.empty())
        {
            CWalkLevel level = levels.back();
            CSalamanderDirectoryAbstract const* dir = level.Dir;
            archivePath[level.PathLen] = '\0';

            if (level.NextDir < 0) // the files of the folder
            {
                levels.back().NextDir = 0;
                int count = dir->GetFilesCount();
                int i;
                for (i = 0; i < count; i++)
                {
                    CFileData const* fileData = dir->GetFile(i);
                    if (!SalamanderGeneral->AgreeMask(fileData->Name, mask, fileData->Ext[0] != 0) ||
                        fileData->PluginData == 0)
                    {
                        continue;
                    }
                    if (!SalamanderGeneral->SalPathAppend(archivePath, fileData->Name, U8_MAX_PATH)) // reuse archivePath for the file name in the archive
                    {
                        *leftOut = TRUE;
                        continue;
                    }
                    archiveItems->Add(new CArchiveItemInfo(archivePath, fileData, FALSE));
                    archivePath[level.PathLen] = '\0';
                }
                continue;
            }

            if (level.NextDir >= dir->GetDirsCount())
            {
                levels.pop_back();
                continue;
            }

            levels.back().NextDir++;
            CFileData const* fileData = dir->GetDir(level.NextDir);
            if (!SalamanderGeneral->SalPathAppend(archivePath, fileData->Name, U8_MAX_PATH))
            {
                *leftOut = TRUE;
                continue;
            }
            // include directories in processing (but only those that have PluginData defined)
            if (SalamanderGeneral->AgreeMask(fileData->Name, mask,
                                             strchr(fileData->Name, '.') != NULL) && // for a directory the extension may be missing, so we look for the dot via strchr
                fileData->PluginData != 0)
            {
                archiveItems->Add(new CArchiveItemInfo(archivePath, fileData, TRUE));
            }
            CWalkLevel sub = {dir->GetSalDir(level.NextDir), -1, lstrlen(archivePath)};
            levels.push_back(sub);
        }
    }
    catch (const std::bad_alloc&)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return OPER_CANCEL;
    }
    if (!archiveItems->IsGood()) // an item could not be added: the list is not whole
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return OPER_CANCEL;
    }

    return OPER_OK;
}

BOOL CPluginInterfaceForArchiver::UnpackWholeArchive(CSalamanderForOperationsAbstract* salamander, const char* fileName,
                                                     const char* mask, const char* targetDir, BOOL delArchiveWhenDone,
                                                     CDynamicString* archiveVolumes)
{
    CALL_STACK_MESSAGE5("CPluginInterfaceForArchiver::UnpackWholeArchive(, %s, %s, %s, %d,)",
                        fileName, mask, targetDir, delArchiveWhenDone);

    if (delArchiveWhenDone)
        archiveVolumes->Add(fileName, -2); // the other parts of a multi-part RAR are added after unpacking (below); .7z.001 sets are not supported
    CSalamanderDirectoryAbstract* dir = SalamanderGeneral->AllocSalamanderDirectory(FALSE);
    if (dir == NULL)
        return Error(IDS_INSUFFICIENT_MEMORY);

    BOOL ret = FALSE;

    C7zClient* client = new C7zClient();
    if (client)
    {
        CPluginDataInterface* pluginData = new CPluginDataInterface(client);
        if (pluginData)
        {
            // open the archive
            if (client->ListArchive(fileName, dir, pluginData, pluginData->Password))
            {
                CQuadWord totalSize(0, 0);
                int itemCount = 0;
                BOOL sized = CalcSize(dir, mask, totalSize, itemCount);
                if (!sized)
                    Error(IDS_INSUFFICIENT_MEMORY);

                //
                if (sized &&
                    SalamanderGeneral->TestFreeSpace(SalamanderGeneral->GetMsgBoxParent(),
                                                     targetDir, totalSize, LoadStrU8(IDS_UNPACKING_ARCHIVE)))
                {
                    salamander->OpenProgressDialog(LoadStrU8(IDS_UNPACKING_ARCHIVE), FALSE, NULL, FALSE);
                    salamander->ProgressDialogAddText(LoadStrU8(IDS_READING_ARCHIVEITEMS), FALSE);

                    // feature 528: PrepareMask writes up to strlen(mask) + 1 bytes (it was char[256])
                    char* modmask = (char*)malloc(strlen(mask) + 1);
                    if (modmask != NULL)
                        SalamanderGeneral->PrepareMask(modmask, mask);

                    // paths inside the archive can be long, so keep them on the heap
                    char* archivePath = (char*)malloc(U8_MAX_PATH);
                    if (archivePath == NULL || modmask == NULL)
                        Error(IDS_INSUFFICIENT_MEMORY);
                    else
                    {
                        archivePath[0] = '\0';

                        TIndirectArray<CArchiveItemInfo> archiveItems(itemCount, 10, dtDelete);
                        // feature 528: an item left out makes the result incomplete, as one the listing refused
                        if (GatherItems(dir, modmask, &archiveItems, archivePath, &client->ListingIncomplete) != OPER_CANCEL)
                        {
                            C7zClient* client2 = ((CPluginDataInterface*)pluginData)->Get7zClient();

                            salamander->ProgressDialogAddText(LoadStrU8(IDS_UNPACKING), FALSE);
                            ret = client2->Decompress(salamander, fileName, targetDir, &archiveItems, pluginData->Password) == OPER_OK;
                            // feature 087: the core deletes the archive after TRUE ("unpack and
                            // delete"). Items the listing could not hold were not unpacked, so
                            // that is no success; and a multi-part RAR is deleted with all its parts.
                            if (ret && client->ListingIncomplete)
                                ret = FALSE;
                            if (ret && delArchiveWhenDone)
                            {
                                for (unsigned v = 0; v < client2->OpenedVolumes.Size(); v++)
                                    archiveVolumes->Add(client2->OpenedVolumes[v], -2);
                            }
                        }
                    }
                    free(archivePath);
                    free(modmask);
                    salamander->CloseProgressDialog();
                }

                dir->Clear(pluginData);
                if (pluginData != NULL)
                    PluginInterface.ReleasePluginDataInterface(pluginData);

                int panel = -1;
                CanCloseArchive(salamander, fileName, TRUE, panel);
            }
            else
            {
                delete (CPluginDataInterface*)pluginData;
            }
        }
        else
        {
            ret = Error(IDS_INSUFFICIENT_MEMORY);
            delete client;
        }
    }
    else
    {
        ret = Error(IDS_INSUFFICIENT_MEMORY);
    }

    SalamanderGeneral->FreeSalamanderDirectory(dir);

    return ret;
}

BOOL CPluginInterfaceForArchiver::CanCloseArchive(CSalamanderForOperationsAbstract* salamander,
                                                  const char* fileName,
                                                  BOOL force, int panel)
{
    CALL_STACK_MESSAGE4("CPluginInterfaceForArchiver::CanCloseArchive(, %s, %d, %d)", fileName, force, panel);

    return TRUE;
}

// feature 528: would the listing of the archive take 'name' (a path relative to the source folder) stored
// under 'archiveRoot'? An item it would not take is not packed: it could not be seen or unpacked again.
// '*lowMemory' = TRUE: cannot be told (FALSE is returned)
static BOOL PackedPathFits(const char* archiveRoot, const char* name, BOOL isDir, BOOL* lowMemory)
{
    char* path = FormatAlloc("\\%s\\%s", archiveRoot, name);
    if (path == NULL)
    {
        *lowMemory = TRUE;
        return FALSE;
    }
    char* last = strrchr(path, '\\');
    *last++ = 0;
    BOOL fits = isDir ? SalListingAcceptsDirLimitU8(path, strlen(path), last, strlen(last), SAL_MAX_PATH_UTF8)
                      : SalListingAcceptsFileLimitU8(path, strlen(path), last, strlen(last), SAL_MAX_PATH_UTF8);
    free(path);
    return fits;
}

BOOL CPluginInterfaceForArchiver::PackToArchive(CSalamanderForOperationsAbstract* salamander, const char* fileName,
                                                const char* archiveRoot, BOOL move, const char* sourcePath,
                                                SalEnumSelection2 next, void* nextParam)
{
    CALL_STACK_MESSAGE5("CPluginInterfaceForArchiver::PackToArchive(, %s, %s, %d, %s, ,)", fileName,
                        archiveRoot, move, sourcePath);

    // test whether the archive exists (we need to distinguish between updating and creating a new archive)
    BOOL isNewArchive = FALSE;
    HANDLE hArchive = CreateFileU8(fileName, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING);
    if (hArchive == INVALID_HANDLE_VALUE)
    {
        isNewArchive = TRUE; // the file does not exist; this is a new archive

        // check whether the target path is writable
        hArchive = INVALID_HANDLE_VALUE;
        hArchive = CreateFileU8(fileName, GENERIC_WRITE, FILE_SHARE_WRITE, CREATE_NEW);
        if (hArchive == INVALID_HANDLE_VALUE)
            return SysError(IDS_CANT_CREATE_ARCHIVE, ::GetLastError());
        else
        {
            ::CloseHandle(hArchive);
            DeleteFileU8(fileName);
        }
    }
    else
    {
        ::CloseHandle(hArchive); // the file exists; close it, we will update it

        // check for the read-only attribute
        DWORD attrs = SalamanderGeneral->SalGetFileAttributes(fileName);
        if (attrs != -1)
        {
            if (attrs & FILE_ATTRIBUTE_READONLY)
                return Error(IDS_READONLY_ARCHIVE);
        }
        // at this point the file has no READ-ONLY attribute, or retrieving the attributes failed and the next test should catch it

        // check whether the file is writable
        hArchive = INVALID_HANDLE_VALUE;
        hArchive = CreateFileU8(fileName, GENERIC_WRITE, FILE_SHARE_WRITE, OPEN_EXISTING);
        if (hArchive == INVALID_HANDLE_VALUE)
            return SysError(IDS_CANT_UPDATE_ARCHIVE, ::GetLastError(), FALSE, fileName);
        else
            ::CloseHandle(hArchive); // the file exists; close it, we will update it
    }

    CCompressParams compressParams;
    bool passwordDefined = false;
    UString password; // feature 093: the typed text, UTF-16
    if (Config.ShowExtendedOptions)
    {
        // show the extended options dialog box
        CExtOptionsDialog dlg(SalamanderGeneral->GetMsgBoxParent());
        if (isNewArchive)
            dlg.SetTitle(LoadStrU8(IDS_CREATE_NEW_ARCHIVE));
        else
            dlg.SetTitle(LoadStrU8(IDS_ADD_FILES_TO_ARCHIVE));
        dlg.SetArchiveName(fileName);
        dlg.CompressParams = Config.CompressParams;
        int res = (int)dlg.Execute();
        if (res == IDCANCEL)
            return FALSE;

        if (res == IDOK)
        {
            passwordDefined = dlg.IsPasswordDefined() == TRUE;
            password = dlg.GetPassword();

            Config.ShowExtendedOptions = dlg.GetNotAgain() == FALSE;

            // take the config from the extended dialog
            compressParams = dlg.CompressParams;
        }
    }
    else
    {
        compressParams = Config.CompressParams;
    }

    // open progress dialog
    if (isNewArchive)
        salamander->OpenProgressDialog(LoadStrU8(IDS_PACKING_ARCHIVE), FALSE, NULL, FALSE);
    else
        salamander->OpenProgressDialog(LoadStrU8(IDS_UPDATING_ARCHIVE), FALSE, NULL, FALSE);
    salamander->ProgressDialogAddText(LoadStrU8(IDS_READING_DIRTREE), FALSE);

    BOOL isDir;
    const char* name;
    const char* dosName; // dummy
    CQuadWord size;
    DWORD attr;
    FILETIME lastWrite;
    int errorOccured;

    // count how many items we will compress
    // (we could use a growing array right away, but with a large number it would fragment memory, and iterating the list twice
    // is acceptable)
    int itemCount = 0;
    while ((name = next(SalamanderGeneral->GetMsgBoxParent(), 3, &dosName, &isDir, &size,
                        &attr, &lastWrite, nextParam, &errorOccured)) != NULL)
    {
        itemCount++;
    }
    // check whether an error occurred and the user did not request cancellation
    if (errorOccured == SALENUM_CANCEL)
    {
        salamander->CloseProgressDialog();
        return FALSE;
    }

    // prepare the list of items to compress
    TIndirectArray<CFileItem> fileList(itemCount, 20, dtDelete);
    next(NULL, -1, NULL, NULL, NULL, NULL, NULL, nextParam, NULL);
    BOOL tooLong = FALSE; // feature 528: an item was left out, its path in the archive is too long
    BOOL lowMemory = FALSE;
    errorOccured = SALENUM_SUCCESS;
    while ((name = next(NULL /* we do not log errors the second time */, 3, &dosName, &isDir, &size,
                        &attr, &lastWrite, nextParam, &errorOccured)) != NULL)
    {
        if (errorOccured == SALENUM_ERROR)
            TRACE_I("Not all files and directories from disk will be packed.");

        if (!PackedPathFits(archiveRoot, name, isDir, &lowMemory))
        {
            if (lowMemory)
                break;
            if (!tooLong) // named once, the other items go on
                Error(IDS_NAMEISTOOLONG, FALSE, name, archiveRoot);
            tooLong = TRUE;
            continue;
        }

        // building the list of files that should be packed
        CFileItem* fi = new CFileItem(sourcePath, archiveRoot, name, attr, size.Value, lastWrite, isDir == TRUE);
        if (fi == NULL)
        {
            salamander->CloseProgressDialog();
            Error(IDS_INSUFFICIENT_MEMORY);
            return FALSE;
        }
        if (move)
            fi->CanDelete = TRUE;
        fileList.Add(fi);
    }
    if (errorOccured != SALENUM_SUCCESS)
        TRACE_I("Not all files and directories from disk will be packed.");
    // feature 528: low memory - the list is not whole, nothing is packed; or nothing is left to pack
    if (lowMemory || !fileList.IsGood())
        Error(IDS_INSUFFICIENT_MEMORY);
    if (lowMemory || !fileList.IsGood() || errorOccured == SALENUM_CANCEL || (tooLong && fileList.Count == 0))
    {
        salamander->CloseProgressDialog();
        WipeUString(password);
        return FALSE;
    }

    // create the archive
    C7zClient client;
    if (isNewArchive)
        salamander->ProgressDialogAddText(LoadStrU8(IDS_PACKING), FALSE);
    else
        salamander->ProgressDialogAddText(LoadStrU8(IDS_UPDATING), FALSE);
    // feature 093: the engine gets the typed text (the dialog reads its field
    // wide). A new archive is always encrypted with it; for an existing archive
    // Update() first finds the form its content is encrypted with (contract P1).
    BOOL ret = client.Update(salamander, fileName, sourcePath, isNewArchive, &fileList, &compressParams, passwordDefined,
                             password) == OPER_OK;
    WipeUString(password);

    // delete files afterwards if we are moving them into the archive
    if (move && ret)
    { // first lock the archive file so we cannot delete it ourselves (bug: https://forum.altap.cz/viewtopic.php?f=3&t=3859)
        while (1)
        {
            hArchive = CreateFileU8(fileName, GENERIC_READ /* Using 0 was tested, but then the system allowed the file to be deleted */,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, OPEN_EXISTING);

            if (hArchive != INVALID_HANDLE_VALUE)
                break;
            DWORD err = ::GetLastError();
            if (SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(),
                                               BUTTONS_RETRYCANCEL, fileName,
                                               SalamanderGeneral->GetErrorText(err),
                                               LoadStrU8(IDS_ARCLOCK_ERROR)) != DIALOG_RETRY)
            {
                break;
            }
        }
        if (hArchive != INVALID_HANDLE_VALUE)
        {
            BOOL fileSilent = FALSE;
            BOOL dirSilent = FALSE;

            salamander->ProgressDialogAddText(LoadStrU8(IDS_REMOVING_FILES), FALSE);
            salamander->ProgressSetTotalSize(CQuadWord(itemCount, 0), CQuadWord(-1, -1));
            salamander->ProgressSetSize(CQuadWord(0, 0), CQuadWord(-1, -1), FALSE);

            // delete the files first (those that have CanDelete)
            int i;
            for (i = 0; i < fileList.Count; i++)
            {
                CFileItem* fi = fileList[i];
                if (fi->CanDelete && !fi->IsDir)
                {
                    // delete the file (FullPath is UTF-16 inside 7za, the interface wants UTF-8)
                    AString name2 = UStringToU8(fi->FullPath);

                    // drop the read-only attribute if needed
                    SalamanderGeneral->ClearReadOnlyAttr(name2);

                    if (!SafeDeleteFile(name2, fileSilent))
                    {
                        // failed to delete the file and the user pressed cancel
                        ret = FALSE;
                        break;
                    }

                    if (!salamander->ProgressAddSize(1, TRUE))
                    {
                        salamander->ProgressDialogAddText(LoadStrU8(IDS_CANCELING_OPERATION), FALSE);
                        salamander->ProgressEnableCancel(FALSE);
                        // the user canceled during deletion
                        ret = FALSE;
                        break;
                    }
                }
            }

            // files deleted (no cancel); continue with deletion, now empty directories are next
            // buffer for the full UTF-8 name on disk (a long path does not fit into MAX_PATH)
            char* sourceName = ret ? (char*)malloc(U8_MAX_PATH) : NULL;
            if (ret && sourceName == NULL)
            {
                Error(IDS_INSUFFICIENT_MEMORY);
                ret = FALSE;
            }
            if (ret)
            {
                // prepare the buffer for names
                strcpy(sourceName, sourcePath);
                char* endSource = sourceName + strlen(sourceName); // space for the names from the 'next' enumeration
                if (endSource > sourceName && *(endSource - 1) != '\\')
                {
                    *endSource++ = '\\';
                    *endSource = 0;
                }
                int endSourceSize = U8_MAX_PATH - (int)(endSource - sourceName); // maximum number of bytes for a name from the 'next' enumeration

                // delete directories; if something remains inside, they will not be removed, which is correct
                // because we iterate from leaves to the root, we can delete them this way
                next(NULL, -1, NULL, NULL, NULL, NULL, NULL, nextParam, NULL);
                while ((name = next(NULL /* we do not log errors the second time */, 3, &dosName, &isDir, &size,
                                    &attr, &lastWrite, nextParam, NULL)) != NULL)
                {
                    if (isDir)
                    {
                        if (tooLong && !PackedPathFits(archiveRoot, name, TRUE, &lowMemory))
                            TRACE_I("Not packed, so not deleted: " << name); // feature 528
                        else if ((int)strlen(name) < endSourceSize)
                        {
                            strcpy_s(endSource, endSourceSize, name);
                            // drop the read-only attribute if needed
                            SalamanderGeneral->ClearReadOnlyAttr(sourceName, attr);
                            RemoveDirectoryU8(sourceName);
                        }
                        else
                            TRACE_E("Unable to delete directory, its full name is too long: " << sourcePath << " : " << name);
                        if (!salamander->ProgressAddSize(1, TRUE))
                        {
                            salamander->ProgressDialogAddText(LoadStrU8(IDS_CANCELING_OPERATION), FALSE);
                            salamander->ProgressEnableCancel(FALSE);
                            // the user canceled during deletion
                            ret = FALSE;
                            break;
                        }
                    }
                }
            }
            free(sourceName);
            ::CloseHandle(hArchive);
        }
    }

    salamander->CloseProgressDialog();

    return ret && !tooLong; // feature 528: left out = not everything was packed (told above)
}

BOOL CPluginInterfaceForArchiver::DeleteFromArchive(CSalamanderForOperationsAbstract* salamander, const char* fileName,
                                                    CPluginDataInterfaceAbstract* pluginDataPar, const char* archiveRoot,
                                                    SalEnumSelection next, void* nextParam)
{
    CALL_STACK_MESSAGE3("CPluginInterfaceForArchiver::DeleteFromArchive(, %s, , %s, ,)",
                        fileName, archiveRoot);

    //  char password[PASSWORD_LEN];
    bool passwordDefined = false;

    // open progress dialog
    salamander->OpenProgressDialog(LoadStrU8(IDS_UPDATING_ARCHIVE), FALSE, NULL, FALSE);
    salamander->ProgressDialogAddText(LoadStrU8(IDS_READING_ARCHIVEITEMS), FALSE);

    BOOL isDir;
    CQuadWord size;
    CQuadWord totalSize(0, 0);
    const char* name;
    const CFileData* fileData;
    int errorOccured;
    int itemCount = 0;
    while ((name = next(SalamanderGeneral->GetMsgBoxParent(), 1, &isDir, &size, &fileData, nextParam, &errorOccured)) != NULL)
    {
        if (fileData->PluginData != 0)
            itemCount++;
    }
    // check whether an error occurred and the user did not request cancellation
    BOOL ret = TRUE;
    if (errorOccured == SALENUM_CANCEL)
        ret = FALSE;
    if (ret && itemCount > 0)
    {
        TIndirectArray<CArchiveItemInfo> archiveItems(itemCount, 20, dtDelete);
        next(NULL, -1, NULL, NULL, NULL, nextParam, NULL);
        errorOccured = SALENUM_SUCCESS;
        while ((name = next(NULL /* we do not log errors the second time */, 1, &isDir, &size, &fileData, nextParam, &errorOccured)) != NULL)
        {
            if (fileData->PluginData != 0)
            {
                CArchiveItemInfo* aii = new CArchiveItemInfo(name, fileData, isDir == TRUE);
                if (aii == NULL)
                    return Error(IDS_INSUFFICIENT_MEMORY);
                archiveItems.Add(aii);
            }
        }
        if (errorOccured == SALENUM_CANCEL) // feature 528: low memory for a long path - nothing is deleted
        {
            salamander->CloseProgressDialog();
            return FALSE;
        }

        salamander->ProgressDialogAddText(LoadStrU8(IDS_REMOVING), FALSE);
        CPluginDataInterface* pluginData = (CPluginDataInterface*)pluginDataPar;
        C7zClient* client = pluginData->Get7zClient();
        ret = client->Delete(salamander, fileName, &archiveItems, passwordDefined, pluginData->Password) == OPER_OK;
    }
    salamander->CloseProgressDialog();
    return ret;
}

//
// ****************************************************************************
// CPluginInterfaceForViewer
//
/*
BOOL
CPluginInterfaceForViewer::ViewFile(const char *name, int left, int top, int width,
                                    int height, UINT showCmd, BOOL alwaysOnTop,
                                    BOOL returnLock, HANDLE *lock, BOOL *lockOwner,
                                    CSalamanderPluginViewerData *viewerData,
                                    int enumFilesSourceUID, int enumFilesCurrentIndex)
{
  CALL_STACK_MESSAGE11("CPluginInterfaceForViewer::ViewFile(%s, %d, %d, %d, %d, "
                      "0x%X, %d, %d, , , , %d, %d)", name, left, top, width, height,
                      showCmd, alwaysOnTop, returnLock, enumFilesSourceUID, enumFilesCurrentIndex);

  // we do not set 'lock' or 'lockOwner'; we only need the file 'name' to remain valid
  // within this method

  HCURSOR hOldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

  CISOImage *image;
  if ((image = new CISOImage()) == NULL)
  {
    SetCursor(hOldCur);
    return Error(IDS_INSUFFICIENT_MEMORY);
  }

  if (!image->Open(name))
  {
    delete image;
    SetCursor(hOldCur);
    return FALSE;
  }

  char tempFileName[MAX_PATH];
  if (SalamanderGeneral->SalGetTempFileName(NULL, "ISO", tempFileName, TRUE, NULL))
  {
    char caption[2000];
    int err;
    CSalamanderPluginInternalViewerData viewerData;

    // create a temporary file and write the module dump to it
    FILE *outStream = fopen(tempFileName, "w");
    if (!image->DumpInfo(outStream))
    {
      // can this even happen?
    }
    fclose(outStream);
    delete image;

    // hand the file over to Salamander - it moves it to the cache and deletes it when it no longer uses it
    viewerData.Size = sizeof(viewerData);
    viewerData.FileName = tempFileName;
    viewerData.Mode = 0;  // text mode
    _snprintf_s(caption, _TRUNCATE, "%s - %s", name, LoadStrU8(IDS_UNISO)); // feature 098: bounded (this block is not compiled; the live copy in uniso.cpp is bounded)
    viewerData.Caption = caption;
    viewerData.WholeCaption = TRUE;
    if (!SalamanderGeneral->ViewFileInPluginViewer(NULL, &viewerData, TRUE, "iso_dump.txt", err))
    {
      // the file is deleted even if the operation fails
    }
  }
  else
  {
    SetCursor(hOldCur);
    SalamanderGeneral->SalMessageBox(SalamanderGeneral->GetMsgBoxParent(), LoadStrU8(IDS_ERR_TMP),
                                     LoadStrU8(IDS_UNISO), MB_OK | MB_ICONEXCLAMATION);
    delete image;
  }

  SetCursor(hOldCur);
  return TRUE;
}

BOOL
CPluginInterfaceForViewer::CanViewFile(const char *name)
{
  BOOL canView = FALSE;

  CISOImage *image;
  if ((image = new CISOImage()) != NULL)
  {
//    if (image->ReadSessions(name))
//      canView = TRUE;
//    else if (image->Open(name, TRUE))
    if (image->Open(name, TRUE))
      canView = TRUE;

    delete image;
  }

  return canView;
}
*/

//
// ****************************************************************************
// Menu Handlers
//

static BOOL TestArchive(CSalamanderForOperationsAbstract* salamander, HWND hParent)
{
    // get the path to the focused 7z archive
    const CFileData* cfd = SalamanderGeneral->GetPanelFocusedItem(PANEL_SOURCE, NULL);
    if (cfd == NULL)
        return FALSE;

    // the full archive path is a UTF-8 long path -> keep it on the heap
    char* fileName = (char*)malloc(U8_MAX_PATH);
    char* text = (char*)malloc(U8_MAX_PATH + 1024);
    if (fileName == NULL || text == NULL)
    {
        free(fileName);
        free(text);
        return Error(IDS_INSUFFICIENT_MEMORY);
    }

    C7zClient client;

    salamander->OpenProgressDialog(LoadStrU8(IDS_TESTING_ARCHIVE), FALSE, NULL, FALSE);
    // feature 130: the names are UTF-8, so are the three templates below
    _snprintf_s(text, U8_MAX_PATH + 1024, _TRUNCATE, LoadStrU8(IDS_TESTING_ARCHIVE_NAME), cfd->Name);
    SplU8TrimTornTail(text);
    salamander->ProgressDialogAddText(text, FALSE);

    fileName[0] = '\0';
    SalamanderGeneral->GetPanelPath(PANEL_SOURCE, fileName, U8_MAX_PATH, NULL, NULL);
    SalamanderGeneral->SalPathAppend(fileName, cfd->Name, U8_MAX_PATH);
    int ret = client.TestArchive(salamander, fileName);
    salamander->CloseProgressDialog();

    if (ret == OPER_OK)
    {
        _snprintf_s(text, U8_MAX_PATH + 1024, _TRUNCATE, LoadStrU8(IDS_TESTARCHIVEOK), fileName);
        SplU8TrimTornTail(text);
        SalamanderGeneral->SalMessageBox(hParent, text, LoadStrU8(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
        ret = TRUE;
    }
    else if (ret == OPER_CONTINUE)
    {
        _snprintf_s(text, U8_MAX_PATH + 1024, _TRUNCATE, LoadStrU8(IDS_TESTARCHIVECORRUPTED), fileName);
        SplU8TrimTornTail(text);
        SalamanderGeneral->SalMessageBox(hParent, text, LoadStrU8(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
        ret = FALSE;
    }

    free(fileName);
    free(text);

    return ret;
}

//
// ****************************************************************************
// CPluginInterfaceForMenuExt
//
BOOL CPluginInterfaceForMenuExt::ExecuteMenuItem(CSalamanderForOperationsAbstract* SalOp,
                                                 HWND parent, int id, DWORD eventMask)
{
    CALL_STACK_MESSAGE3("CPluginInterfaceForMenuExt::ExecuteMenuItem( , , %ld, %X)", id, eventMask);

    switch (id)
    {
    case IDM_TESTARCHIVE:
    {
        return TestArchive(SalOp, parent);
    }

    default:
    {
        TRACE_E("Wrong menu ID");
    }
    }
    return FALSE;
}

BOOL CPluginInterfaceForMenuExt::HelpForMenuItem(HWND parent, int id)
{
    int helpID = 0;
    switch (id)
    {
    case IDM_TESTARCHIVE:
        helpID = IDH_TESTARCHIVE;
        break;
    }
    if (helpID != 0)
        SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, helpID, FALSE);
    return helpID != 0;
}

// ****************************************************************************
//
// CPluginDataInterface
//

// callback invoked by Salamander to obtain text
// see spl_com.h / FColumnGetText for a description
void WINAPI GetPackedSizeText()
{
    if (*TransferIsDir)
    {
        *TransferLen = 0;
    }
    else
    {
        C7zClient::CItemData* itemData = (C7zClient::CItemData*)(*TransferFileData)->PluginData;
        if (itemData->PackedSize != 0)
        {
            SalamanderGeneral->NumberToStr(TransferBuffer, CQuadWord().SetUI64(itemData->PackedSize));
            *TransferLen = (int)_tcslen(TransferBuffer);
        }
        else
        {
            *TransferLen = 0;
        }
    }
}

void WINAPI GetMethodText()
{
    if (*TransferIsDir)
    {
        *TransferLen = 0;
    }
    else
    {
        C7zClient::CItemData* itemData = (C7zClient::CItemData*)(*TransferFileData)->PluginData;
        *TransferLen = sprintf(TransferBuffer, "%s", itemData->Method);
    }
}

CPluginDataInterface::CPluginDataInterface(C7zClient* client)
{
    Client = client;
}

CPluginDataInterface::~CPluginDataInterface()
{
    // feature 087: overwrite the whole buffer (assigning a shorter text, as before,
    // left the rest of a longer password in memory)
    WipeUString(Password);
    delete Client;
    Client = NULL;
}

void CPluginDataInterface::ReleasePluginData(CFileData& file, BOOL isDir)
{
    delete (C7zClient::CItemData*)file.PluginData;
}

void WINAPI
CPluginDataInterface::SetupView(BOOL leftPanel, CSalamanderViewAbstract* view, const char* archivePath,
                                const CFileData* upperDir)
{
    view->GetTransferVariables(TransferFileData, TransferIsDir, TransferBuffer, TransferLen, TransferRowData,
                               TransferPluginDataIface, TransferActCustomData);

    // adjust columns only in detailed mode
    if (view->GetViewMode() == VIEW_MODE_DETAILED)
    {
        // try to find the standard Size column and insert ourselves after it; if it is not found,
        // append at the end
        int sizeIndex = view->GetColumnsCount();
        int i;
        for (i = 0; i < sizeIndex; i++)
            if (view->GetColumn(i)->ID == COLUMN_ID_SIZE)
            {
                sizeIndex = i + 1;
                break;
            }

        CColumn column;
        if (Config.ListInfoPackedSize)
        {
            // column for displaying the compressed size
            SalCopyTextU8(column.Name, _countof(column.Name), LoadStrU8(IDS_LISTINFO_PAKEDSIZE));
            SalCopyTextU8(column.Description, _countof(column.Description), LoadStrU8(IDS_LISTINFO_PAKEDSIZE_DESC));
            column.GetText = GetPackedSizeText;
            column.SupportSorting = 0;
            column.LeftAlignment = 0;
            column.ID = COLUMN_ID_CUSTOM;
            column.CustomData = 0;
            column.Width = leftPanel ? LOWORD(Config.ColumnPackedSizeWidth) : HIWORD(Config.ColumnPackedSizeWidth);
            column.FixedWidth = leftPanel ? LOWORD(Config.ColumnPackedSizeFixedWidth) : HIWORD(Config.ColumnPackedSizeFixedWidth);
            view->InsertColumn(sizeIndex, &column);
        }

        if (Config.ListInfoMethod)
        {
            // column for displaying the method
            sizeIndex = view->GetColumnsCount();
            SalCopyTextU8(column.Name, _countof(column.Name), LoadStrU8(IDS_LISTINFO_METHOD));
            SalCopyTextU8(column.Description, _countof(column.Description), LoadStrU8(IDS_LISTINFO_METHOD_DESC));
            column.GetText = GetMethodText;
            column.SupportSorting = 0;
            column.LeftAlignment = 1;
            column.ID = COLUMN_ID_CUSTOM;
            column.CustomData = 1;
            column.Width = leftPanel ? LOWORD(Config.ColumnMethodWidth) : HIWORD(Config.ColumnMethodWidth);
            column.FixedWidth = leftPanel ? LOWORD(Config.ColumnMethodFixedWidth) : HIWORD(Config.ColumnMethodFixedWidth);
            view->InsertColumn(sizeIndex, &column);
        }
    }
}

void CPluginDataInterface::ColumnFixedWidthShouldChange(BOOL leftPanel, const CColumn* column, int newFixedWidth)
{
    if (column->CustomData == 1)
    {
        if (leftPanel)
            Config.ColumnMethodFixedWidth = MAKELONG(newFixedWidth, HIWORD(Config.ColumnMethodFixedWidth));
        else
            Config.ColumnMethodFixedWidth = MAKELONG(LOWORD(Config.ColumnMethodFixedWidth), newFixedWidth);
    }
    else
    {
        if (leftPanel)
            Config.ColumnPackedSizeFixedWidth = MAKELONG(newFixedWidth, HIWORD(Config.ColumnPackedSizeFixedWidth));
        else
            Config.ColumnPackedSizeFixedWidth = MAKELONG(LOWORD(Config.ColumnPackedSizeFixedWidth), newFixedWidth);
    }
    if (newFixedWidth)
        ColumnWidthWasChanged(leftPanel, column, column->Width);
}

void CPluginDataInterface::ColumnWidthWasChanged(BOOL leftPanel, const CColumn* column, int newWidth)
{
    if (column->CustomData == 1)
    {
        if (leftPanel)
            Config.ColumnMethodWidth = MAKELONG(newWidth, HIWORD(Config.ColumnMethodWidth));
        else
            Config.ColumnMethodWidth = MAKELONG(LOWORD(Config.ColumnMethodWidth), newWidth);
    }
    else
    {
        if (leftPanel)
            Config.ColumnPackedSizeWidth = MAKELONG(newWidth, HIWORD(Config.ColumnPackedSizeWidth));
        else
            Config.ColumnPackedSizeWidth = MAKELONG(LOWORD(Config.ColumnPackedSizeWidth), newWidth);
    }
}

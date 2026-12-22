// Feature 527: a small plug-in that calls every service of the feature and writes the answers as
// bytes. One source, two builds:
//   svcold.spl  - compiled with the plug-in SDK of commit 8e30da73b (interface 111, before the
//                 feature); it is the "plug-in built before the change" of the item: the same file is
//                 loaded by the old and the new program and the two outputs are compared.
//   svcnew.spl  - compiled with /DSVC_NEW and the SDK of the tree; it calls the new services too.
// Output: the file named by the environment variable TC527_OUT, one line per call:
//   <service>|<arguments>|<returned value>|<text as hex bytes>
// The plug-in closes the program when it is done.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <CommDlg.h>
#include <shlobj.h>
#include <commctrl.h>
#include <process.h>
#include <stdio.h>

#include "spl_com.h"
#include "spl_base.h"
#include "spl_gen.h"
#include "spl_arc.h"
#include "spl_menu.h"
#include "spl_view.h"
#include "spl_fs.h"
#include "spl_thum.h"
#include "spl_vers.h"

#ifdef SVC_NEW
#define PLUGIN_NAME "SvcNew527"
#else
#define PLUGIN_NAME "SvcOld527"
#endif

CSalamanderGeneralAbstract* Gen = NULL;
HINSTANCE DLLInstance = NULL;
static FILE* Out = NULL;

static void Line(const char* service, const char* args, int ret, const char* text)
{
    fprintf(Out, "%s|%s|%d|", service, args, ret);
    if (text == NULL)
        fprintf(Out, "<null>");
    else
        for (const unsigned char* s = (const unsigned char*)text; *s != 0; s++)
            fprintf(Out, "%02X", *s);
    fprintf(Out, "\n");
    fflush(Out);
}

// a checksum of a 256-byte table
static int TableSum(const char* table)
{
    unsigned h = 2166136261u;
    if (table != NULL)
        for (int i = 0; i < 256; i++)
            h = (h ^ (unsigned char)table[i]) * 16777619u;
    return (int)(h & 0x7FFFFFFF);
}

static const unsigned __int64 Sizes[] = {0, 1, 2, 3, 4, 5, 21, 22, 999, 1000, 1023, 1024, 1234, 9999, 1048576,
                                         1234567, 123456789, 5368709120ull, 1125899906842624ull, 0xFFFFFFFFFFFFFFFFull};
static const unsigned __int64 Times[] = {0, 1, 2, 5, 59, 60, 61, 120, 300, 3599, 3600, 3661, 7322, 18305, 360000, 86399999};
static const int Counts[][2] = {{1, 0}, {2, 0}, {5, 0}, {22, 0}, {0, 1}, {0, 2}, {0, 5}, {1, 1}, {2, 5}, {5, 22}, {0, 0}, {123456, 654321}};

static CQuadWord QW(unsigned __int64 v)
{
    CQuadWord q;
    q.Value = v;
    return q;
}

static void OldTexts(const char* prefix)
{
    char args[200];
    char name[100];
    for (int mode = 0; mode <= 4; mode++)
        for (int i = 0; i < _countof(Sizes); i++)
        {
            char buf[400];
            memset(buf, 0x55, sizeof(buf));
            sprintf_s(args, "%I64u,%d", Sizes[i], mode);
            sprintf_s(name, "%sPrintDiskSize", prefix);
            char* r = Gen->PrintDiskSize(buf, QW(Sizes[i]), mode);
            Line(name, args, r == buf, buf);
        }
    for (int i = 0; i < _countof(Times); i++)
    {
        char buf[400];
        memset(buf, 0x55, sizeof(buf));
        sprintf_s(args, "%I64u", Times[i]);
        sprintf_s(name, "%sPrintTimeLeft", prefix);
        char* r = Gen->PrintTimeLeft(buf, QW(Times[i]));
        Line(name, args, r == buf, buf);
    }
    for (int mode = 0; mode <= 2; mode++)
        for (int cap = 0; cap <= 1; cap++)
            for (int i = 0; i < _countof(Counts); i++)
            {
                char buf[400];
                memset(buf, 0x55, sizeof(buf));
                sprintf_s(args, "%d,%d,%d,%d", Counts[i][0], Counts[i][1], mode, cap);
                sprintf_s(name, "%sExpandPluralFilesDirs", prefix);
                int r = Gen->ExpandPluralFilesDirs(buf, 200, Counts[i][0], Counts[i][1], mode, cap);
                Line(name, args, r, buf);
            }
    for (int sub = 0; sub <= 1; sub++)
        for (int i = 0; i < _countof(Counts); i++)
        {
            char buf[400];
            memset(buf, 0x55, sizeof(buf));
            sprintf_s(args, "1234567,%d,%d,%d", Counts[i][0], Counts[i][1], sub);
            sprintf_s(name, "%sExpandPluralBytesFilesDirs", prefix);
            int r = Gen->ExpandPluralBytesFilesDirs(buf, 200, QW(1234567), Counts[i][0], Counts[i][1], sub);
            Line(name, args, r, buf);
        }
    for (int gfn = 0; gfn <= 12; gfn++)
    {
        char buf[400];
        memset(buf, 0, sizeof(buf));
        sprintf_s(args, "%d", gfn);
        sprintf_s(name, "%sGetGFNErrorText", prefix);
        Gen->GetGFNErrorText(gfn, buf, 200);
        Line(name, args, 0, buf);
        memset(buf, 0, sizeof(buf));
        sprintf_s(args, "%d,size 10", gfn);
        Gen->GetGFNErrorText(gfn, buf, 10);
        Line(name, args, 0, buf);
    }
}

static unsigned __stdcall OldTextsThread(void*)
{
    OldTexts("thread:");
    return 0;
}

static void WritePick(const char* textU8)
{
    char file[MAX_PATH];
    GetEnvironmentVariableA("TC527_PICK", file, MAX_PATH);
    FILE* f = NULL;
    fopen_s(&f, file, "wb");
    if (f != NULL)
    {
        fwrite(textU8, 1, strlen(textU8), f);
        fclose(f);
    }
    WCHAR fileW[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, file, -1, fileW, MAX_PATH);
    SetEnvironmentVariableW(L"TC_PROBE_PICKFOLDER_FILE", fileW);
}

// folders the picker "returns" (they need not exist): ASCII, letters of the code page 1250, Greek
// and Chinese letters, a trailing backslash at a root
static const char* const Picks[] = {"C:\\Windows", "C:\\", "C:\\P\xC5\x99\xC3\xADli\xC5\xA1 \xC5\xBElu\xC5\xA5",
                                    "C:\\\xCE\x91\xCE\xB2\xCE\xB3 \xE4\xB8\xAD\xE6\x96\x87", "\\\\server\\share\\\xE4\xB8\xAD"};

static void OldServices(HWND parent)
{
    char args[600];
    OldTexts("");
    HANDLE thread = (HANDLE)_beginthreadex(NULL, 0, OldTextsThread, NULL, 0, NULL);
    if (thread != NULL)
    {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }

    // conversion tables: the list, each name given back, a few spellings, the code page
    int index = 0;
    const char* name;
    const char* table;
    char tab[256];
    int n = 0;
    while (Gen->EnumConversionTables(parent, &index, &name, &table))
    {
        sprintf_s(args, "%d", n++);
        Line("EnumConversionTables", args, TableSum(table), name);
        if (name != NULL)
        {
            memset(tab, 0, sizeof(tab));
            BOOL r = Gen->GetConversionTable(parent, tab, name);
            sprintf_s(args, "own name %d", n - 1);
            Line("GetConversionTable", args, r ? TableSum(tab) : -1, "");
            WCHAR w[300];
            char u8[900];
            if (MultiByteToWideChar(1250, 0, name, -1, w, 300) && WideCharToMultiByte(CP_UTF8, 0, w, -1, u8, 900, NULL, NULL))
            {
                r = Gen->GetConversionTable(parent, tab, u8);
                sprintf_s(args, "UTF-8 name %d", n - 1);
                Line("GetConversionTable", args, r ? TableSum(tab) : -1, "");
            }
        }
    }
    const char* asked[] = {"", "nonsense", "CP852 - CP1250", "cp852cp1250", "ISO-8859-2 - CP1250", "KOI8-R - CP1251", "&IBM EBCDIC - CP1250"};
    for (int i = 0; i < _countof(asked); i++)
    {
        BOOL r = Gen->GetConversionTable(parent, tab, asked[i]);
        Line("GetConversionTable", asked[i], r ? TableSum(tab) : -1, "");
    }
    char cp[101];
    memset(cp, 0, sizeof(cp));
    Gen->GetWindowsCodePage(parent, cp);
    Line("GetWindowsCodePage", "", 0, cp);
    // Czech texts in several code pages
    const char* patterns[] = {"P\xF8\xEDli\x9A \x9Elu\x9Dou\xE8k\xFD k\xF9\xF2 \xFAp\xECl \xEF\xE1" "belsk\xE9 \xF3" "dy\r\n",
                              "P\xFD" "\xA1li\xE7 \xA7lu\x9Cou\x9Fk\xEC k\x85\xE5 \xA3p\xD8l \xD4\xA0" "belsk\x82 \xA2" "dy\r\n",
                              "P\xF8\xEDli\xB9 \xBElu\xBBou\xE8k\xFD k\xF9\xF2 \xFAp\xECl \xEF\xE1" "belsk\xE9 \xF3" "dy\r\n",
                              "plain text\r\n", "\x01\x02\x03\x00\xFF"};
    for (int i = 0; i < _countof(patterns); i++)
    {
        BOOL isText = FALSE;
        memset(cp, 0, sizeof(cp));
        Gen->RecognizeFileType(parent, patterns[i], (int)strlen(patterns[i]), i % 2, &isText, cp);
        sprintf_s(args, "pattern %d", i);
        Line("RecognizeFileType", args, isText, cp);
    }

    // installed modules
    index = 0;
    n = 0;
    char module[MAX_PATH], version[MAX_PATH];
    while (Gen->EnumInstalledModules(&index, module, version))
    {
        const char* base = strrchr(module, '\\');
        sprintf_s(args, "%d name", n);
        Line("EnumInstalledModules", args, (int)strlen(module) > 0, base != NULL ? base + 1 : module);
        sprintf_s(args, "%d version", n++);
        Line("EnumInstalledModules", args, 0, version);
    }

    // the program's commands
    index = 0;
    int cmd, type;
    BOOL enabled;
    char nameBuf[300];
    while (Gen->EnumSalamanderCommands(&index, &cmd, nameBuf, 300, &enabled, &type))
    {
        sprintf_s(args, "cmd %d type %d", cmd, type);
        Line("EnumSalamanderCommands", args, enabled, nameBuf);
        char buf2[300];
        BOOL r = Gen->GetSalamanderCommand(cmd, buf2, 300, &enabled, &type);
        Line("GetSalamanderCommand", args, r, buf2);
        r = Gen->GetSalamanderCommand(cmd, buf2, 6, &enabled, &type);
        Line("GetSalamanderCommand size 6", args, r, buf2);
    }

    // the folder picker (Debug seam)
    for (int i = 0; i < _countof(Picks); i++)
    {
        WritePick(Picks[i]);
        char path[MAX_PATH];
        memset(path, 0, sizeof(path));
        BOOL r = Gen->GetTargetDirectory(parent, parent, "title", "comment", path, FALSE, NULL);
        sprintf_s(args, "pick %d", i);
        Line("GetTargetDirectory", args, r, path);
    }
    SetEnvironmentVariableW(L"TC_PROBE_PICKFOLDER_FILE", NULL);

    // services that keep their place at the end of the old table
    Line("GetIconSet", "", Gen->GetIconSet(), "");
    WCHAR find[SALVIEWERFIND_TEXTSIZE];
    DWORD flags;
    Line("GetViewerFindStateW", "", Gen->GetViewerFindStateW(find, SALVIEWERFIND_TEXTSIZE, &flags), "");
    char suffix[30];
    Line("GetInstanceScopeSuffix", "length", Gen->GetInstanceScopeSuffix(suffix, 30) ? (int)strlen(suffix) : -1, "");
}

#ifdef SVC_NEW
#include "svcnew.inc"
#endif

class CMenuExt : public CPluginInterfaceForMenuExtAbstract
{
public:
    virtual DWORD WINAPI GetMenuItemState(int id, DWORD eventMask) { return 0; }
    virtual BOOL WINAPI ExecuteMenuItem(CSalamanderForOperationsAbstract* salamander, HWND parent, int id, DWORD eventMask)
    {
        char file[MAX_PATH];
        if (GetEnvironmentVariableA("TC527_OUT", file, MAX_PATH) == 0)
            return FALSE;
        fopen_s(&Out, file, "wb");
        if (Out == NULL)
            return FALSE;
        OldServices(parent);
#ifdef SVC_NEW
        NewServices(parent);
#endif
        fprintf(Out, "END\n");
        fclose(Out);
        PostMessage(Gen->GetMainWindowHWND(), WM_CLOSE, 0, 0);
        return FALSE;
    }
    virtual BOOL WINAPI HelpForMenuItem(HWND parent, int id) { return FALSE; }
    virtual void WINAPI BuildMenu(HWND parent, CSalamanderBuildMenuAbstract* salamander) {}
};

static CMenuExt MenuExt;

class CIface : public CPluginInterfaceAbstract
{
public:
    virtual void WINAPI About(HWND parent) {}
    virtual BOOL WINAPI Release(HWND parent, BOOL force) { return TRUE; }
    virtual void WINAPI LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry) {}
    virtual void WINAPI SaveConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry) {}
    virtual void WINAPI Configuration(HWND parent) {}
    virtual void WINAPI Connect(HWND parent, CSalamanderConnectAbstract* salamander)
    {
        salamander->AddMenuItem(-1, "Run", SALHOTKEY('Q', HOTKEYF_CONTROL | HOTKEYF_SHIFT | HOTKEYF_ALT), 1, FALSE,
                                MENU_EVENT_TRUE, MENU_EVENT_TRUE, MENU_SKILLLEVEL_ALL);
    }
    virtual void WINAPI ReleasePluginDataInterface(CPluginDataInterfaceAbstract* pluginData) {}
    virtual CPluginInterfaceForArchiverAbstract* WINAPI GetInterfaceForArchiver() { return NULL; }
    virtual CPluginInterfaceForViewerAbstract* WINAPI GetInterfaceForViewer() { return NULL; }
    virtual CPluginInterfaceForMenuExtAbstract* WINAPI GetInterfaceForMenuExt() { return &MenuExt; }
    virtual CPluginInterfaceForFSAbstract* WINAPI GetInterfaceForFS() { return NULL; }
    virtual CPluginInterfaceForThumbLoaderAbstract* WINAPI GetInterfaceForThumbLoader() { return NULL; }
    virtual void WINAPI Event(int event, DWORD param) {}
    virtual void WINAPI ClearHistory(HWND parent) {}
    virtual void WINAPI AcceptChangeOnPathNotification(const char* path, BOOL includingSubdirs) {}
    virtual void WINAPI PasswordManagerEvent(HWND parent, int event) {}
};

static CIface Iface;

int WINAPI SalamanderPluginGetReqVer()
{
    return LAST_VERSION_OF_SALAMANDER;
}

CPluginInterfaceAbstract* WINAPI SalamanderPluginEntry(CSalamanderPluginEntryAbstract* salamander)
{
    if (salamander->GetVersion() < LAST_VERSION_OF_SALAMANDER)
        return NULL;
    Gen = salamander->GetSalamanderGeneral();
    if (!salamander->SetBasicPluginData(PLUGIN_NAME, 0, "1.0", "-", "Probe plug-in of feature 527"))
        return NULL;
    Gen->SetFlagLoadOnSalamanderStart(TRUE);
    Gen->PostMenuExtCommand(1, TRUE);
    return &Iface;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID)
{
    if (fdwReason == DLL_PROCESS_ATTACH)
        DLLInstance = hinstDLL;
    return TRUE;
}

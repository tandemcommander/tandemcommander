// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "array2.h"

#include "fdi.h"
#include "uncab.h"
#include "cabname.h" // feature 381
#include "../../common/salarcname.h" // feature 479: member names made safe (087)
#include "../../common/salpathfits.h" // feature 528: a target path is measured as Windows counts it
#include "dialogs.h"
#include "splloadstru8.h" // feature 130
#include "spllegacycp.h"  // feature 523: legacy names on a UTF-8 system

#include "uncab.rh"
#include "uncab.rh2"
#include "lang\lang.rh"

// The only sizes seen so far are 0x10660 & 0x17c7c
#define SFX_BUFF_SIZE 0x18000

// ****************************************************************************

HINSTANCE DLLInstance = NULL; // handle to the SPL - language-independent resources
HINSTANCE HLanguage = NULL;   // handle to the SLG - language-dependent resources

// plugin interface object; its methods are called from Salamander
CPluginInterface PluginInterface;
// the part of CPluginInterface interface for the archiver
CPluginInterfaceForArchiver InterfaceForArchiver;

// general Salamander interface - valid from startup until the plugin is unloaded
CSalamanderGeneralAbstract* SalamanderGeneral = NULL;

// interface for convenient work with files
CSalamanderSafeFileAbstract* SalamanderSafeFile = NULL;

// variable definition for "dbg.h"
CSalamanderDebugAbstract* SalamanderDebug = NULL;

// for now this is sufficient instead of configuration
DWORD Options;

const SYSTEMTIME MinTime = {1980, 01, 2, 01, 00, 00, 00, 000};

const char* CONFIG_OPTIONS = "Options";

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    CALL_STACK_MESSAGE_NONE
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

char* LoadStr(int resID)
{
    return SalamanderGeneral->LoadStr(HLanguage, resID);
}

// feature 130: the text as UTF-8, for a sentence that holds a file name or another UTF-8 text
const char* LoadStrU8(int resID)
{
    return SplLoadStrU8(SalamanderGeneral, HLanguage, resID);
}

int WINAPI SalamanderPluginGetReqVer()
{
    CALL_STACK_MESSAGE_NONE
    return LAST_VERSION_OF_SALAMANDER;
}

CPluginInterfaceAbstract* WINAPI SalamanderPluginEntry(CSalamanderPluginEntryAbstract* salamander)
{
    CALL_STACK_MESSAGE_NONE
    // set SalamanderDebug for "dbg.h"
    SalamanderDebug = salamander->GetSalamanderDebug();

    CALL_STACK_MESSAGE1("SalamanderPluginEntry()");

    // this plugin is built for the current Salamander version and higher - verify it
    if (salamander->GetVersion() < LAST_VERSION_OF_SALAMANDER)
    { // we reject older versions
        MessageBox(salamander->GetParentWindow(),
                   REQUIRE_LAST_VERSION_OF_SALAMANDER,
                   "UnCAB" /* neprekladat! */, MB_OK | MB_ICONERROR);
        return NULL;
    }

    // let it load the language module (.slg)
    HLanguage = salamander->LoadLanguageModule(salamander->GetParentWindow(), "UnCAB" /* neprekladat! */);
    if (HLanguage == NULL)
        return NULL;

    // obtain the general Salamander interface
    SalamanderGeneral = salamander->GetSalamanderGeneral();
    SalamanderSafeFile = salamander->GetSalamanderSafeFile();

    /*
  //beta valid until the end of February 2001
  SYSTEMTIME st;
  GetLocalTime(&st);
  if (st.wYear == 2001 && st.wMonth > 2 || st.wYear > 2001)
  {
    SalamanderGeneral->ShowMessageBox(LoadStr(IDS_EXPIRE), LoadStr(IDS_PLUGINNAME), MSGBOX_INFO);
    return NULL;
  }
  */

    if (!InterfaceForArchiver.Init())
        return NULL;

    // set the basic plugin information
    salamander->SetBasicPluginData(LoadStr(IDS_PLUGINNAME),
                                   FUNCTION_PANELARCHIVERVIEW | FUNCTION_CUSTOMARCHIVERUNPACK |
                                       FUNCTION_CONFIGURATION | FUNCTION_LOADSAVECONFIGURATION,
                                   VERSINFO_VERSION_NO_PLATFORM,
                                   VERSINFO_COPYRIGHT,
                                   LoadStr(IDS_PLUGIN_DESCRIPTION),
                                   "UnCAB" /* neprekladat! */, "cab");

    salamander->SetPluginHomePageURL("www.tandemcommander.org");

    return &PluginInterface;
}

// ****************************************************************************
//
// CCABCacheEntry
//

CCABCacheEntry::CCABCacheEntry(char* name, char* path)
{
    CALL_STACK_MESSAGE_NONE
    strcpy(CABName, name);
    strcpy(CABPath, path);
}

// ****************************************************************************
//
// interface 104: UTF-8 <-> W / ANSI conversions (see splunicode.h)
//

BOOL DeleteFileU8(const char* name)
{
    WCHAR* w = SplU8ToWExtAlloc(name);
    if (w == NULL)
        return FALSE;
    BOOL ret = DeleteFileW(w);
    free(w);
    return ret;
}

BOOL SetFileAttributesU8(const char* name, DWORD attrs)
{
    WCHAR* w = SplU8ToWExtAlloc(name);
    if (w == NULL)
        return FALSE;
    BOOL ret = SetFileAttributesW(w, attrs);
    free(w);
    return ret;
}

void SetDlgItemTextU8OrAcp(HWND dlg, int id, const char* text)
{
    WCHAR* w = SplU8ToWAlloc(text);
    if (w != NULL)
        SetDlgItemTextW(dlg, id, w);
    else
        SetDlgItemTextA(dlg, id, text != NULL ? text : ""); // not UTF-8: code-page text
    free(w);
}

int GetDlgItemTextU8(HWND dlg, int id, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return 0;
    buf[0] = 0;
    HWND ctrl = GetDlgItem(dlg, id);
    if (ctrl == NULL)
        return 0;
    int len = GetWindowTextLengthW(ctrl) + 1;
    WCHAR* w = (WCHAR*)malloc(len * sizeof(WCHAR));
    if (w == NULL)
        return 0;
    w[0] = 0;
    GetWindowTextW(ctrl, w, len);
    int ret = SplWToU8(w, buf, bufSize); // 0 (and 'buf' empty) when it does not fit
    free(w);
    return ret;
}

static_assert(CABNAME_A_NAME_IS_UTF == _A_NAME_IS_UTF, "cabname.h must use fdi.h's flag");

// CAB format boundary: a name inside a cabinet is stored either in the local ANSI
// code page or - when _A_NAME_IS_UTF is set in the entry's attributes - already in
// UTF-8. Interface 104 wants UTF-8 on the Salamander interface, so decode here,
// once, and keep UTF-8 from this point on. Pass 'attribs' = -1 where FDI does not
// report the attributes (fdintPARTIAL_FILE): the bytes are then taken as UTF-8 when
// they decode as such and as ANSI otherwise. "UTF-8" is WTF-8 here (feature 381): a
// name with an unpaired surrogate in its 3-byte form is accepted as stored - a strict
// test refused it, and the refusal aborted the whole cabinet (CabNameReadAs in
// cabname.h). Returns FALSE when the name cannot be decoded or does not fit into
// 'buf' (never cut).
static BOOL CabNameToU8(const char* name, int attribs, char* buf, int bufSize)
{
    CCabNameRead how = CabNameReadAs(name, attribs);
    if (how == CABNAME_REFUSE)
        return FALSE; // flagged UTF-8, but not even WTF-8: never guess another name
    if (how == CABNAME_UTF8)
    {
        // already UTF-8 -> pass the bytes through verbatim (never rewrite name bytes)
        if (lstrlen(name) >= bufSize)
            return FALSE;
        lstrcpy(buf, name);
        return TRUE;
    }
    // the local ANSI code page - on a system with "Beta: Use Unicode UTF-8" the legacy code page of its
    // locale (feature 523, spllegacycp.h: CP_ACP is UTF-8 there and turned every non-ASCII letter into U+FFFD)
    WCHAR w[CB_MAX_FILENAME];
    if (MultiByteToWideChar(SplLegacyNameCodePage(CP_ACP, name, lstrlen(name)), 0, name, -1, w, CB_MAX_FILENAME) == 0)
        return FALSE;
    return SplWToU8(w, buf, bufSize) != 0;
}

// Feature 479: a member name decoded by CabNameToU8 made safe in 'buf' (U8_MAX_CAB_ITEM bytes) by
// SalArcCleanItemPath (feature 087): no drive / UNC / leading separator, no "." / ".." component,
// no ':' (stream) or other invalid character, no trailing dot or space, no device name. Done once,
// where Notify decodes the name, so that the listing, the selection matching (DoThisFile) and the
// extraction (UnpackFile joins it to the target) all use the same safe name. FALSE (never cut) when
// the name cannot be decoded or the cleaned name does not fit.
static BOOL CabMemberNameToU8(const char* name, int attribs, char* buf, int bufSize)
{
    char decoded[U8_MAX_CAB_NAME];
    if (!CabNameToU8(name, attribs, decoded, U8_MAX_CAB_NAME))
        return FALSE;
    return SalArcCleanItemPath(decoded, buf, bufSize);
}

// Feature 479: the next-cabinet ('cab') and next-disk ('disk') names of a cabinet header, as FDI
// stores them, decoded here and judged by CabNextNamesAccepted (cabname.h, saltests): an empty
// next-cabinet name ends the set; else the next-cabinet name must be one plain file name in both
// readings - it is joined to the current cabinet's folder ("..\x.cab", "sub\x.cab", "C:x.cab" point
// elsewhere) - and the disk name empty or plain. A name that cannot be decoded is refused.
static BOOL CabNextNamesSafe(const char* cab, const char* disk)
{
    char cabU8[U8_MAX_CAB_NAME], diskU8[U8_MAX_CAB_NAME];
    const char* cabDecoded = cab != NULL && CabNameToU8(cab, 0, cabU8, U8_MAX_CAB_NAME) ? cabU8 : NULL;
    const char* diskDecoded = disk != NULL && CabNameToU8(disk, 0, diskU8, U8_MAX_CAB_NAME) ? diskU8 : NULL;
    return CabNextNamesAccepted(cab, cabDecoded, disk, diskDecoded);
}

// case-insensitive compare of two UTF-8 names, done on their UTF-16 form
// (the -A CompareString would read UTF-8 bytes in the local ANSI code page)
static BOOL EqualNamesU8(const char* name1, const char* name2)
{
    if (SplIsASCII(name1) && SplIsASCII(name2))
        return CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE, name1, -1, name2, -1) == CSTR_EQUAL;
    WCHAR* w1 = SplU8ToWAlloc(name1);
    WCHAR* w2 = SplU8ToWAlloc(name2);
    BOOL eq;
    if (w1 != NULL && w2 != NULL)
        eq = CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, w1, -1, w2, -1) == CSTR_EQUAL;
    else
        eq = lstrcmpi(name1, name2) == 0; // fallback for invalid UTF-8
    free(w1);
    free(w2);
    return eq;
}

// UTF-8 -> heap \\?\ wide path for the W file APIs. Falls back to the local ANSI
// code page because FDI builds the path handed to our Open() callback by
// concatenating the cabinet path (ours, UTF-8) with the next-cabinet name taken
// verbatim from the CAB header (local code page) - fdi.h states psz1 must not be
// modified, so that one component can reach us in ANSI. free() the result.
static WCHAR* CabPathToWExtAlloc(const char* path)
{
    WCHAR* w = SplU8ToWExtAlloc(path);
    if (w != NULL)
        return w; // the normal case: our own UTF-8 path
    char u8[U8_MAX_CAB_NAME + 3 * CB_MAX_CAB_PATH + 2];
    WCHAR wAcp[CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 2];
    if (MultiByteToWideChar(CP_ACP, 0, path, -1, wAcp, _countof(wAcp)) == 0 ||
        SplWToU8(wAcp, u8, sizeof(u8)) == 0)
    {
        return NULL;
    }
    return SplU8ToWExtAlloc(u8);
}

// ****************************************************************************
//
// Callback functions
//

void HUGE* FAR DIAMONDAPI Malloc(ULONG cb)
{
    CALL_STACK_MESSAGE_NONE
    return malloc(cb);
}

void FAR DIAMONDAPI Free(void HUGE* pv)
{
    CALL_STACK_MESSAGE_NONE
    free(pv);
}

INT_PTR FAR DIAMONDAPI Open(LPSTR pszFile, int oflag, int pmode)
{
    CALL_STACK_MESSAGE_NONE
    return InterfaceForArchiver.Open(pszFile, oflag, pmode);
}

UINT FAR DIAMONDAPI Read(INT_PTR hf, void FAR* pv, UINT cb)
{
    CALL_STACK_MESSAGE_NONE
    return InterfaceForArchiver.Read(hf, pv, cb);
}

UINT FAR DIAMONDAPI Write(INT_PTR hf, void FAR* pv, UINT cb)
{
    CALL_STACK_MESSAGE_NONE
    return InterfaceForArchiver.Write(hf, pv, cb);
}

int FAR DIAMONDAPI Close(INT_PTR hf)
{
    CALL_STACK_MESSAGE_NONE
    return InterfaceForArchiver.Close(hf);
}

long FAR DIAMONDAPI Seek(INT_PTR hf, long dist, int seektype)
{
    CALL_STACK_MESSAGE_NONE
    return InterfaceForArchiver.Seek(hf, dist, seektype);
}

INT_PTR FAR DIAMONDAPI Notify(FDINOTIFICATIONTYPE fdint, PFDINOTIFICATION pfdin)
{
    CALL_STACK_MESSAGE_NONE
    return InterfaceForArchiver.Notify(fdint, pfdin);
}

// ****************************************************************************
//
// CPluginInterface
//

void CPluginInterface::About(HWND parent)
{
    char buf[1000];
    _snprintf_s(buf, _TRUNCATE,
                "%s " VERSINFO_VERSION "\n\n" VERSINFO_COPYRIGHT "\n\n"
                "%s",
                LoadStr(IDS_PLUGINNAME),
                LoadStr(IDS_PLUGIN_DESCRIPTION));
    SalamanderGeneral->SalMessageBox(parent, buf, LoadStr(IDS_ABOUT), MB_OK | MB_ICONINFORMATION);
}

void CPluginInterface::LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry)
{
    CALL_STACK_MESSAGE1("CPluginInterface::LoadConfiguration(, ,)");
    Options = 0;
    if (regKey != NULL) // load from the registry
    {
        registry->GetValue(regKey, CONFIG_OPTIONS, REG_DWORD, &Options, sizeof(DWORD));
    }
}

void CPluginInterface::SaveConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry)
{
    CALL_STACK_MESSAGE1("CPluginInterface::SaveConfiguration(, ,)");
    registry->SetValue(regKey, CONFIG_OPTIONS, REG_DWORD, &Options, sizeof(DWORD));
}

void CPluginInterface::Configuration(HWND parent)
{
    CALL_STACK_MESSAGE1("CPluginInterface::Configuration()");
    ConfigDialog(parent);
}

void CPluginInterface::Connect(HWND parent, CSalamanderConnectAbstract* salamander)
{
    CALL_STACK_MESSAGE1("CPluginInterface::Connect(,)");

    salamander->AddCustomUnpacker("UnCAB (Plugin)", "*.cab", FALSE);
    salamander->AddPanelArchiver("cab", FALSE, FALSE);
}

CPluginInterfaceForArchiverAbstract*
CPluginInterface::GetInterfaceForArchiver()
{
    CALL_STACK_MESSAGE_NONE
    return &InterfaceForArchiver;
}

// ****************************************************************************
//
// CPluginInterfaceForArchiver
//

BOOL CPluginInterfaceForArchiver::ListArchive(CSalamanderForOperationsAbstract* salamander, const char* fileName,
                                              CSalamanderDirectoryAbstract* dir,
                                              CPluginDataInterfaceAbstract*& pluginData)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::ListArchive(, %s, ,)", fileName);
    Salamander = salamander;
    pluginData = NULL;
    Action = CA_LIST;
    Silent = 0;
    BOOL ret = TRUE;
    Abort = FALSE;
    NotWholeArchListed = FALSE;
    LongNameShown = FALSE;
    IOError = FALSE;
    FirstCAB = TRUE;
    HFDI hfdi;
    ERF err;
    // FDI caps the cabinet path at CB_MAX_CAB_PATH bytes and the cabinet name at
    // CB_MAX_CABINET_NAME (fdi.h); 'fileName' is a UTF-8 path from the interface and
    // can be longer than that (interface 104) -> refuse it instead of overflowing
    char arcPath[CB_MAX_CAB_PATH];
    char* arcName;
    Dir = dir;
    Count = 0;

    if (lstrlen(fileName) >= CB_MAX_CAB_PATH)
        return Error(IDS_TOOLONGNAME);
    strcpy(arcPath, fileName);
    if (!SalamanderGeneral->CutDirectory(arcPath, &arcName))
        return FALSE;
    if (lstrlen(arcName) >= CB_MAX_CABINET_NAME)
        return Error(IDS_TOOLONGNAME);
    strcpy(NextCAB, arcName);
    SalamanderGeneral->SalPathAddBackslash(arcPath, CB_MAX_CAB_PATH);

    memset(&err, 0, sizeof(ERF));
    hfdi = FDICreate(Malloc, Free, ::Open, ::Read, ::Write, ::Close, ::Seek, cpuUNKNOWN, &err);
    if (!hfdi)
        return FDIError(err.erfOper);

    while (1)
    {
        FirstCABINET_INFO = TRUE;
        ret = FDICopy(hfdi, NextCAB, arcPath, 0, ::Notify, NULL, this);
        if (!ret)
        {
            FDIError(err.erfOper);
            break;
        }
        if (!*NextCAB)
            break;
        FirstCAB = FALSE;
        char buffer[CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1];
        strcpy(buffer, arcPath);
        SalamanderGeneral->SalPathAppend(buffer, NextCAB, CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1);
        DWORD attr = SalamanderGeneral->SalGetFileAttributes(buffer); // core service: UTF-8 path
        if (attr == -1 || attr & FILE_ATTRIBUTE_DIRECTORY)
        {
            NotWholeArchListed = TRUE;
            break;
        }
    }

    FDIDestroy(hfdi);

    if (ret && NotWholeArchListed && !(Options & OP_NO_VOL_ATTENTION))
        AttentionDialog(SalamanderGeneral->GetMainWindowHWND());

    // we have already listed some files, so do not abort and display them
    if (!ret && Count)
        ret = TRUE;

    Salamander = NULL;

    return ret;
}

void FreeString(void* strig)
{
    CALL_STACK_MESSAGE_NONE
    free(strig);
}

BOOL CPluginInterfaceForArchiver::UnpackArchive(CSalamanderForOperationsAbstract* salamander, const char* fileName,
                                                CPluginDataInterfaceAbstract* pluginData, const char* targetDir,
                                                const char* archiveRoot, SalEnumSelection next, void* nextParam)
{
    CALL_STACK_MESSAGE4("CPluginInterfaceForArchiver::UnpackArchive(, %s, , %s, %s, ,)", fileName, targetDir, archiveRoot);

    Salamander = salamander;
    Action = CA_UNPACK;
    Silent = 0;
    BOOL ret = TRUE;
    Abort = FALSE;
    IOError = FALSE;
    FirstCAB = TRUE;
    HFDI hfdi;
    ERF err;
    Count = 0;
    ArcRoot = archiveRoot ? archiveRoot : "";
    if (*ArcRoot == '\\')
        ArcRoot++;
    RootLen = lstrlen(ArcRoot);
    TargetDir = targetDir;
    AllocateWholeFile = TRUE;
    TestAllocateWholeFile = TRUE;

    // FDI caps the cabinet path/name at CB_MAX_CAB_PATH/CB_MAX_CABINET_NAME (fdi.h);
    // 'fileName' is a UTF-8 path from the interface and can be longer (interface 104)
    if (lstrlen(fileName) >= CB_MAX_CAB_PATH)
        return Error(IDS_TOOLONGNAME);
    strcpy(CurrentCABPath, fileName);
    char* arcName;
    if (!SalamanderGeneral->CutDirectory(CurrentCABPath, &arcName))
        return FALSE;
    if (lstrlen(arcName) >= CB_MAX_CABINET_NAME)
        return Error(IDS_TOOLONGNAME);
    strcpy(CurrentCAB, arcName);
    SalamanderGeneral->SalPathAddBackslash(CurrentCABPath, CB_MAX_CAB_PATH);

    memset(&err, 0, sizeof(ERF));
    hfdi = FDICreate(Malloc, Free, ::Open, ::Read, ::Write, ::Close, ::Seek, cpuUNKNOWN, &err);
    if (!hfdi)
        return FDIError(err.erfOper);

    char title[1024];
    _snprintf_s(title, _TRUNCATE, LoadStrU8(IDS_EXTRPROGTITLE), CurrentCAB); // feature 130: the name is UTF-8; the core sets the title wide
    SplU8TrimTornTail(title);
    Salamander->OpenProgressDialog(title, TRUE, NULL, FALSE);
    Salamander->ProgressDialogAddText(LoadStr(IDS_PREPAREDATA), FALSE);

    ret = MakeFilesList(Files, next, nextParam, targetDir);
    if (ret && Files.Count)
    {
        Salamander->ProgressDialogAddText(LoadStr(IDS_EXTRACTFILES), FALSE);
        Salamander->ProgressSetTotalSize(CQuadWord(-1, -1), ProgressTotal);
        while (!Abort)
        {
            FirstCABINET_INFO = TRUE;
            ret = FDICopy(hfdi, CurrentCAB, CurrentCABPath, 0, ::Notify, NULL, this);
            if (!ret)
            {
                FDIError(err.erfOper);
                break;
            }
            if (!*NextCAB || !Files.Count)
                break;
            FirstCAB = FALSE;
            char buffer[CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1];
            strcpy(CurrentCAB, NextCAB);
            BOOL firstTry;
            firstTry = TRUE;
            while (1)
            {
                GetCachedCABPath(CurrentCAB, CurrentCABPath);
                strcpy(buffer, CurrentCABPath);
                SalamanderGeneral->SalPathAppend(buffer, CurrentCAB, CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1);
                DWORD attr = SalamanderGeneral->SalGetFileAttributes(buffer); // core service: UTF-8 path
                if (attr != -1 && !(attr & FILE_ATTRIBUTE_DIRECTORY))
                {
                    INT_PTR f = Open(buffer, _O_RDONLY | _O_EXCL, 0);
                    if (f == -1)
                        break;
                    FDICABINETINFO ci;
                    BOOL r = FDIIsCabinet(hfdi, f, &ci);
                    Close(f);
                    if (r)
                    {
                        if (ci.hasprev && ci.setID == SetID && ci.iCabinet == NextCABIndex)
                            break; //OK
                        err.erfOper = FDIERROR_WRONG_CABINET;
                        err.fError = TRUE;
                    }
                    if (!firstTry)
                        FDIError(err.erfOper);
                }
                if (NextVolumeDialog(SalamanderGeneral->GetMsgBoxParent(), CurrentCAB, CurrentCABPath,
                                     NextDISK, NextCABIndex + 1) != IDOK)
                {
                    Abort = TRUE;
                    break;
                }
                firstTry = FALSE;
            }
        }
    }

    Files.Destroy();
    CABCache.Destroy();
    Salamander->CloseProgressDialog();
    FDIDestroy(hfdi);
    Salamander = NULL;

    return ret;
}

BOOL CPluginInterfaceForArchiver::UnpackOneFile(CSalamanderForOperationsAbstract* salamander,
                                                const char* fileName, CPluginDataInterfaceAbstract* pluginData,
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

    Salamander = salamander;
    Action = CA_UNPACK_ONE_FILE;
    Silent = 0;
    BOOL ret = TRUE;
    Abort = FALSE;
    IOError = FALSE;
    FirstCAB = TRUE;
    HFDI hfdi;
    ERF err;
    Count = 0;
    // 'nameInArchive' is a name inside the cabinet: UTF-8 since interface 104; feature 275: one
    // that does not fit is refused, never cut (lstrcpyn cut it - then "not found")
    if (lstrlen(nameInArchive) >= U8_MAX_CAB_ITEM)
        return Error(IDS_TOOLONGNAME);
    char rootDir[U8_MAX_CAB_ITEM];
    strcpy(rootDir, nameInArchive);
    char* c = strrchr(rootDir, '\\');
    if (!c)
        c = rootDir;
    *c = 0;
    ArcRoot = rootDir;
    if (*ArcRoot == '\\')
        ArcRoot++;
    RootLen = lstrlen(ArcRoot);
    TargetDir = targetDir;
    NameInArchive = nameInArchive;
    OneFileSuccess = FALSE;
    AllocateWholeFile = TRUE;
    TestAllocateWholeFile = TRUE;

    // FDI caps the cabinet path/name at CB_MAX_CAB_PATH/CB_MAX_CABINET_NAME (fdi.h);
    // 'fileName' is a UTF-8 path from the interface and can be longer (interface 104)
    if (lstrlen(fileName) >= CB_MAX_CAB_PATH)
        return Error(IDS_TOOLONGNAME);
    strcpy(CurrentCABPath, fileName);
    char* arcName;
    if (!SalamanderGeneral->CutDirectory(CurrentCABPath, &arcName))
        return FALSE;
    if (lstrlen(arcName) >= CB_MAX_CABINET_NAME)
        return Error(IDS_TOOLONGNAME);
    strcpy(CurrentCAB, arcName);
    SalamanderGeneral->SalPathAddBackslash(CurrentCABPath, CB_MAX_CAB_PATH);

    memset(&err, 0, sizeof(ERF));
    hfdi = FDICreate(Malloc, Free, ::Open, ::Read, ::Write, ::Close, ::Seek, cpuUNKNOWN, &err);
    if (!hfdi)
        return FDIError(err.erfOper);

    while (!Abort)
    {
        FirstCABINET_INFO = TRUE;
        ret = FDICopy(hfdi, CurrentCAB, CurrentCABPath, 0, ::Notify, NULL, this);
        if (!ret)
        {
            if (OneFileSuccess)
                ret = TRUE;
            else
                FDIError(err.erfOper);
            break;
        }
        if (OneFileSuccess)
            break;
        if (!*NextCAB)
        {
            ret = Error(IDS_NOTFOUND);
            break;
        }
        FirstCAB = FALSE;
        char buffer[CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1];
        strcpy(CurrentCAB, NextCAB);
        BOOL firstTry;
        firstTry = TRUE;
        while (1)
        {
            GetCachedCABPath(CurrentCAB, CurrentCABPath);
            strcpy(buffer, CurrentCABPath);
            SalamanderGeneral->SalPathAppend(buffer, CurrentCAB, MAX_PATH + CB_MAX_CABINET_NAME + 1);
            DWORD attr = SalamanderGeneral->SalGetFileAttributes(buffer);
            if (attr != -1 && !(attr & FILE_ATTRIBUTE_DIRECTORY))
            {
                INT_PTR f = Open(buffer, _O_RDONLY | _O_EXCL, 0);
                if (f == -1)
                    break;
                FDICABINETINFO ci;
                BOOL r = FDIIsCabinet(hfdi, f, &ci);
                Close(f);
                if (r)
                {
                    if (ci.hasprev && ci.setID == SetID && ci.iCabinet == NextCABIndex)
                        break; //OK
                    err.erfOper = FDIERROR_WRONG_CABINET;
                    err.fError = TRUE;
                }
                if (!firstTry)
                    FDIError(err.erfOper);
            }
            if (NextVolumeDialog(SalamanderGeneral->GetMsgBoxParent(), CurrentCAB, CurrentCABPath,
                                 NextDISK, NextCABIndex + 1) != IDOK)
            {
                Abort = TRUE;
                break;
            }
            firstTry = FALSE;
        }
    }

    CABCache.Destroy();
    FDIDestroy(hfdi);
    Salamander = NULL;

    return ret;
}

BOOL CPluginInterfaceForArchiver::UnpackWholeArchive(CSalamanderForOperationsAbstract* salamander, const char* fileName,
                                                     const char* mask, const char* targetDir, BOOL delArchiveWhenDone,
                                                     CDynamicString* archiveVolumes)
{
    CALL_STACK_MESSAGE5("CPluginInterfaceForArchiver::UnpackWholeArchive(, %s, %s, %s, %d,)",
                        fileName, mask, targetDir, delArchiveWhenDone);

    Salamander = salamander;
    Action = CA_UNPACK_WHOLE_ARCHIVE;
    Silent = 0;
    BOOL ret = TRUE;
    Abort = FALSE;
    IOError = FALSE;
    FirstCAB = TRUE;
    HFDI hfdi;
    ERF err;
    Count = 0;
    ArcRoot = "";
    RootLen = 0;
    TargetDir = targetDir;
    AllocateWholeFile = TRUE;
    TestAllocateWholeFile = TRUE;

    // FDI caps the cabinet path/name at CB_MAX_CAB_PATH/CB_MAX_CABINET_NAME (fdi.h);
    // 'fileName' is a UTF-8 path from the interface and can be longer (interface 104)
    if (lstrlen(fileName) >= CB_MAX_CAB_PATH)
        return Error(IDS_TOOLONGNAME);
    strcpy(CurrentCABPath, fileName);
    char* arcName;
    if (!SalamanderGeneral->CutDirectory(CurrentCABPath, &arcName))
        return FALSE;
    if (lstrlen(arcName) >= CB_MAX_CABINET_NAME)
        return Error(IDS_TOOLONGNAME);
    strcpy(CurrentCAB, arcName);
    SalamanderGeneral->SalPathAddBackslash(CurrentCABPath, CB_MAX_CAB_PATH);

    memset(&err, 0, sizeof(ERF));
    hfdi = FDICreate(Malloc, Free, ::Open, ::Read, ::Write, ::Close, ::Seek, cpuUNKNOWN, &err);
    if (!hfdi)
        return FDIError(err.erfOper);

    char title[1024];
    _snprintf_s(title, _TRUNCATE, LoadStrU8(IDS_EXTRPROGTITLE), CurrentCAB); // feature 130: the name is UTF-8; the core sets the title wide
    SplU8TrimTornTail(title);
    Salamander->OpenProgressDialog(title, FALSE, NULL, FALSE);
    Salamander->ProgressDialogAddText(LoadStr(IDS_PREPAREDATA), FALSE);

    ret = ConstructMaskArray(Masks, mask);
    if (ret && Masks.Count)
    {
        Salamander->ProgressDialogAddText(LoadStr(IDS_EXTRACTFILES), FALSE);
        //Salamander->ProgressSetTotalSize(CQuadWord(-1, -1), ProgressTotal); // FIXME: ProgressTotal is not computed; then the second progress can be enabled
        while (!Abort)
        {
            FirstCABINET_INFO = TRUE;
            if (delArchiveWhenDone)
            {
                // Petr: we collect the names of multi-volume archive volumes here; the entire archive is processed volume by volume here;
                // inside FDICopy in Notify (see fdintCABINET_INFO) additional volumes are traversed if a file
                // from the current volume spills into subsequent volumes ... nevertheless those additional ones are processed again here,
                // so collecting them in Notify does not seem particularly fortunate (it would require discarding repeated volume names)
                int len = (int)strlen(CurrentCABPath);
                archiveVolumes->Add(CurrentCABPath, len);
                if (len > 0 && CurrentCABPath[len - 1] != '\\' && CurrentCABPath[len - 1] != '/')
                    archiveVolumes->Add("\\", 1);
                archiveVolumes->Add(CurrentCAB, -2);
            }
            ret = FDICopy(hfdi, CurrentCAB, CurrentCABPath, 0, ::Notify, NULL, this);
            if (!ret)
            {
                FDIError(err.erfOper);
                break;
            }
            if (!*NextCAB)
                break;
            FirstCAB = FALSE;
            char buffer[CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1];
            strcpy(CurrentCAB, NextCAB);
            BOOL firstTry;
            firstTry = TRUE;
            while (1)
            {
                GetCachedCABPath(CurrentCAB, CurrentCABPath);
                strcpy(buffer, CurrentCABPath);
                SalamanderGeneral->SalPathAppend(buffer, CurrentCAB, CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1);
                DWORD attr = SalamanderGeneral->SalGetFileAttributes(buffer); // core service: UTF-8 path
                if (attr != -1 && !(attr & FILE_ATTRIBUTE_DIRECTORY))
                {
                    INT_PTR f = Open(buffer, _O_RDONLY | _O_EXCL, 0);
                    if (f == -1)
                        break;
                    FDICABINETINFO ci;
                    BOOL r = FDIIsCabinet(hfdi, f, &ci);
                    Close(f);
                    if (r)
                    {
                        if (ci.hasprev && ci.setID == SetID && ci.iCabinet == NextCABIndex)
                            break; //OK
                        err.erfOper = FDIERROR_WRONG_CABINET;
                        err.fError = TRUE;
                    }
                    if (!firstTry)
                        FDIError(err.erfOper);
                }
                if (NextVolumeDialog(SalamanderGeneral->GetMsgBoxParent(), CurrentCAB, CurrentCABPath,
                                     NextDISK, NextCABIndex + 1) != IDOK)
                {
                    Abort = TRUE;
                    break;
                }
                firstTry = FALSE;
            }
        }
    }

    Masks.Destroy();
    CABCache.Destroy();
    Salamander->CloseProgressDialog();
    FDIDestroy(hfdi);
    Salamander = NULL;

    return ret;
}

BOOL CPluginInterfaceForArchiver::Error(int error, ...)
{
    CALL_STACK_MESSAGE_NONE
    int lastErr = GetLastError();
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::Error(%d, )", error);
    char buf[1024]; //temp variable
    *buf = 0;
    va_list arglist;
    va_start(arglist, error);
    vsprintf(buf, LoadStr(error), arglist);
    va_end(arglist);
    if (lastErr != ERROR_SUCCESS)
    {
        int l = lstrlen(buf);
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, lastErr,
                      MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), buf + l, 1024 - l, NULL);
    }
    SalamanderGeneral->ShowMessageBox(buf, LoadStr(IDS_PLUGINNAME), MSGBOX_ERROR);

    return FALSE;
}

BOOL CPluginInterfaceForArchiver::FDIError(int erfOper)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::FDIError(%d)", erfOper);
    if (!erfOper)
        return TRUE;
    int ret;
    switch (erfOper)
    {
    case FDIERROR_NONE:
        ret = 0;
        break;
    case FDIERROR_CABINET_NOT_FOUND:
        ret = IDS_CABINET_NOT_FOUND;
        break;
    case FDIERROR_NOT_A_CABINET:
        ret = IDS_NOT_A_CABINET;
        break;
    case FDIERROR_UNKNOWN_CABINET_VERSION:
        ret = IDS_UNKNOWN_CABINET_VERSION;
        break;
    case FDIERROR_CORRUPT_CABINET:
        if (!IOError)
            ret = IDS_CORRUPT_CABINET;
        else
            ret = 0;
        break;
    case FDIERROR_ALLOC_FAIL:
        ret = IDS_LOWMEM;
        break;
    case FDIERROR_BAD_COMPR_TYPE:
        ret = IDS_BAD_COMPR_TYPE;
        break;
    case FDIERROR_MDI_FAIL:
        ret = IDS_MDI_FAIL;
        break;
    case FDIERROR_TARGET_FILE:
        ret = 0;
        break;
    case FDIERROR_RESERVE_MISMATCH:
        ret = IDS_RESERVE_MISMATCH;
        break;
    case FDIERROR_WRONG_CABINET:
        ret = IDS_WRONG_CABINET;
        break;
    case FDIERROR_USER_ABORT:
        ret = 0;
        break;
    default:
        ret = IDS_UNKNOWN;
    }
    if (ret)
        return Error(ret);
    else
        return TRUE;
}

BOOL CPluginInterfaceForArchiver::Init()
{
    CALL_STACK_MESSAGE1("CPluginInterfaceForArchiver::Init()");

    return TRUE;
}

BOOL CPluginInterfaceForArchiver::MakeFilesList(TIndirectArray2<char>& files, SalEnumSelection next, void* nextParam, const char* targetDir)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::MakeFilesList(, , , %s)", targetDir);
    const char* nextName;
    BOOL isDir;
    CQuadWord size;
    int errorOccured = SALENUM_SUCCESS;

    // the former 'dir' buffer (MAX_PATH) was built from 'targetDir' here but never
    // used; dropped - a UTF-8 target path can be long and would overflow it (104)

    ProgressTotal = CQuadWord(0, 0);
    while ((nextName = next(SalamanderGeneral->GetMsgBoxParent(), 1, &isDir, &size, NULL, nextParam, &errorOccured)) != NULL)
    {
        if (!isDir)
        {
            char* str = new char[RootLen + lstrlen(nextName) + 2];
            if (!str)
                return Error(IDS_LOWMEM);
            lstrcpy(str, ArcRoot);
            char* ptr = str + RootLen;
            if (RootLen && *(ptr - 1) != '\\')
                *ptr++ = '\\';
            lstrcpy(ptr, nextName);
            if (!files.Add(str))
            {
                delete str;
                return Error(IDS_LOWMEM);
            }
            ProgressTotal += size;
        }
    }
    return errorOccured != SALENUM_CANCEL && // test whether no error occurred and the user did not wish to cancel the operation (Cancel button)
           SalamanderGeneral->TestFreeSpace(SalamanderGeneral->GetMsgBoxParent(), targetDir, ProgressTotal, LoadStr(IDS_PLUGINNAME));
}

BOOL CPluginInterfaceForArchiver::ConstructMaskArray(TIndirectArray2<char>& maskArray, const char* masks)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::ConstructMaskArray(, %s)", masks);
    const char* sour;
    char* dest;
    char* newMask;
    int newMaskLen;
    char buffer[MAX_PATH];

    sour = masks;
    while (*sour)
    {
        dest = buffer;
        while (*sour)
        {
            if (*sour == ';')
            {
                if (*(sour + 1) == ';')
                    sour++;
                else
                    break;
            }
            if (dest == buffer + MAX_PATH - 1)
            {
                SalamanderGeneral->ShowMessageBox(LoadStr(IDS_TOOLONGMASK), LoadStr(IDS_PLUGINNAME), MSGBOX_ERROR);
                return FALSE;
            }
            *dest++ = *sour++;
        }
        while (--dest >= buffer && *dest <= ' ')
            ;
        *(dest + 1) = 0;
        dest = buffer;
        while (*dest != 0 && *dest <= ' ')
            dest++;
        newMaskLen = (int)strlen(dest);
        if (newMaskLen)
        {
            newMask = new char[newMaskLen + 1];
            if (!newMask)
            {
                SalamanderGeneral->ShowMessageBox(LoadStr(IDS_LOWMEM), LoadStr(IDS_PLUGINNAME), MSGBOX_ERROR);
                return FALSE;
            }
            SalamanderGeneral->PrepareMask(newMask, dest);
            if (!maskArray.Add(newMask))
            {
                delete newMask;
                SalamanderGeneral->ShowMessageBox(LoadStr(IDS_LOWMEM), LoadStr(IDS_PLUGINNAME), MSGBOX_ERROR);
                return FALSE;
            }
        }
        if (*sour)
            sour++;
    }
    return TRUE;
}

BOOL CPluginInterfaceForArchiver::UpdateCABCache(char* name, char* path)
{
    CALL_STACK_MESSAGE1("CPluginInterfaceForArchiver::UpdateCABCache(, )");
    int i;
    for (i = 0; i < CABCache.Count; i++)
    {
        if (CompareString(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                          name, -1, CABCache[i]->CABName, -1) == CSTR_EQUAL)
        {
            strcpy(CABCache[i]->CABPath, path);
            return TRUE;
        }
    }
    CCABCacheEntry* entry = new CCABCacheEntry(name, path);
    if (!entry)
        return Error(IDS_LOWMEM);
    if (!CABCache.Add(entry))
    {
        delete entry;
        return Error(IDS_LOWMEM);
    }
    return TRUE;
}

BOOL CPluginInterfaceForArchiver::GetCachedCABPath(char* name, char* path)
{
    CALL_STACK_MESSAGE1("CPluginInterfaceForArchiver::GetCachedCABPath(, )");
    int i;
    for (i = 0; i < CABCache.Count; i++)
    {
        if (CompareString(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                          name, -1, CABCache[i]->CABName, -1) == CSTR_EQUAL)
        {
            strcpy(path, CABCache[i]->CABPath);
            return TRUE;
        }
    }
    return FALSE;
}

BOOL CPluginInterfaceForArchiver::ListFile(char* fileName, DWORD size, WORD date, WORD time, DWORD attributes)
{
    CALL_STACK_MESSAGE6("CPluginInterfaceForArchiver::ListFile( %s, 0x%X, 0x%X, "
                        "0x%X, 0x%X)",
                        fileName, size, date, time, attributes);
    CFileData fileData;
    char* slash;
    const char* path;
    char* name;
    BOOL ret = TRUE;

    path = fileName;
    name = fileName;
    slash = strrchr(fileName, '\\');
    if (slash)
    {
        *slash = 0;
        name = slash + 1;
    }
    else
        path = "";
    fileData.Name = SalamanderGeneral->DupStr(name);
    if (!fileData.Name)
    {
        SalamanderGeneral->ShowMessageBox(LoadStr(IDS_LOWMEM), LoadStr(IDS_PLUGINNAME), MSGBOX_ERROR);
        if (slash)
            *slash = '\\';
        return FALSE;
    }
    fileData.Ext = strrchr(fileData.Name, '.');
    if (fileData.Ext != NULL)
        fileData.Ext++; // ".cvspass" is an extension in Windows
    else
        fileData.Ext = fileData.Name + lstrlen(fileData.Name);
    fileData.Size = CQuadWord(size, 0);
    fileData.Attr = attributes & FILE_ATTRIBUTE_MASK;
    fileData.Hidden = fileData.Attr & FILE_ATTRIBUTE_HIDDEN ? 1 : 0;
    fileData.PluginData = -1; // unnecessary, just for form's sake
    FILETIME ft;
    if (!DosDateTimeToFileTime(date, time, &ft))
    {
        SystemTimeToFileTime(&MinTime, &ft);
    }
    LocalFileTimeToFileTime(&ft, &fileData.LastWrite);
    fileData.DosName = NULL;
    fileData.NameLen = lstrlen(fileData.Name);
    fileData.IsLink = SalamanderGeneral->IsFileLink(fileData.Ext);
    fileData.IsOffline = 0;
    BOOL added = Dir->AddFile(path, fileData, NULL);
    DWORD addErr = added ? NO_ERROR : GetLastError(); // interface 113: why it was refused
    if (slash)
        *slash = '\\';
    if (added)
        Count++;
    else
    {
        free(fileData.Name);
        if (addErr == ERROR_FILENAME_EXCED_RANGE)
        {
            // feature 528: only this member is left out (it ended the whole listing); said once
            if (!LongNameShown)
            {
                LongNameShown = TRUE;
                SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_OK, fileName,
                                               LoadStrU8(IDS_TOOLONGNAME), NULL);
            }
        }
        else
        {
            SalamanderGeneral->ShowMessageBox(LoadStr(IDS_LIST), LoadStr(IDS_PLUGINNAME), MSGBOX_ERROR);
            ret = FALSE;
        }
    }
    return ret;
}

BOOL CPluginInterfaceForArchiver::DoThisFile(char* fileName)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::DoThisFile(%s)", fileName);
    BOOL ret = FALSE;
    switch (Action)
    {
    case CA_UNPACK:
    {
        int i;
        for (i = 0; i < Files.Count; i++)
        {
            if (EqualNamesU8(fileName, Files[i])) // both sides are UTF-8 (interface 104)
            {
                ret = TRUE;
                Files.Delete(i);
                break;
            }
        }
        break;
    }
    case CA_UNPACK_ONE_FILE:
        return EqualNamesU8(fileName, NameInArchive); // both sides are UTF-8 (interface 104)
    case CA_UNPACK_WHOLE_ARCHIVE:
    {
        const char* name = SalamanderGeneral->SalPathFindFileName(fileName);
        BOOL nameHasExt = strchr(name, '.') != NULL; // ".cvspass" is an extension in Windows
        int i;
        for (i = 0; i < Masks.Count; i++)
        {
            if (SalamanderGeneral->AgreeMask(name, Masks[i], nameHasExt))
            {
                ret = TRUE;
                break;
            }
        }
        break;
    }
    }
    return ret;
}

INT_PTR
CPluginInterfaceForArchiver::UnpackFile(char* fileName, DWORD size, WORD date, WORD time, DWORD attributes)
{
    CALL_STACK_MESSAGE6("CPluginInterfaceForArchiver::UnpackFile( %s, 0x%X, 0x%X, "
                        "0x%X, 0x%X)",
                        fileName, size, date, time, attributes);
    if (!DoThisFile(fileName))
        return 0;

    char message[U8_MAX_CAB_ITEM + 64]; // 'fileName' is the safe UTF-8 name of a member (479)
    // feature 130: a UTF-8 prefix for the UTF-8 name (a mixed line is shown through the code page)
    _snprintf_s(message, _TRUNCATE, "%s%s", LoadStrU8(IDS_EXTRACTING), fileName);
    SplU8TrimTornTail(message);
    if (Action != CA_UNPACK_ONE_FILE)
        Salamander->ProgressDialogAddText(message, TRUE);

    if (Action != CA_UNPACK_ONE_FILE)
        Salamander->ProgressSetTotalSize(CQuadWord(size, 0), CQuadWord(-1, -1));
    if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressSetSize(CQuadWord(0, 0), CQuadWord(-1, -1), TRUE))
    {
        Abort = TRUE;
        return -1;
    }

    CFile* ret = new CFile;
    if (!ret || !ret->FileName)
    {
        delete ret;
        Error(IDS_LOWMEM);
        Abort = TRUE;
        return -1;
    }
    // TargetDir is UTF-8 and may be a long path (interface 104) -> U8_MAX_PATH buffer
    lstrcpyn(ret->FileName, TargetDir, U8_MAX_PATH);
    if (!SalamanderGeneral->SalPathAppend(ret->FileName, fileName + RootLen, U8_MAX_PATH) ||
        !SalPathFitsU8(ret->FileName, SAL_PATHFIT_EXTENDED)) // feature 528: longer than Windows takes
    {
        delete ret;
        ret = NULL;
        if (Silent & SF_LONGNAMES)
            return 0;
        switch (SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_SKIPCANCEL, fileName, LoadStr(IDS_TOOLONGNAME), NULL))
        {
        case DIALOG_SKIPALL:
            Silent |= SF_LONGNAMES;
        case DIALOG_SKIP:
        {
            if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressAddSize(size, TRUE))
            {
                Abort = TRUE;
                return -1;
            }
            return 0;
        }
        case DIALOG_CANCEL:
        case DIALOG_FAIL:
            Abort = TRUE;
            return -1;
        }
    }
    // cabinet path + cabinet name + the UTF-8 name inside the cabinet (display only)
    char nameInArc[CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + U8_MAX_CAB_ITEM + 2];
    strcpy(nameInArc, CurrentCABPath);
    SalamanderGeneral->SalPathAppend(nameInArc, CurrentCAB, sizeof(nameInArc));
    SalamanderGeneral->SalPathAppend(nameInArc, fileName, sizeof(nameInArc));
    char buf[100];
    FILETIME ft, lft;
    if (!DosDateTimeToFileTime(date, time, &lft))
    {
        SystemTimeToFileTime(&MinTime, &lft);
    }
    LocalFileTimeToFileTime(&lft, &ft);
    GetInfo(buf, &ft, size);
    BOOL skip;
    CQuadWord q = CQuadWord(size, 0);
    BOOL allocate = AllocateWholeFile &&
                    CQuadWord(2, 0) < q && q < CQuadWord(0, 0x80000000);
    if (TestAllocateWholeFile)
        q += CQuadWord(0, 0x80000000);
    ret->Handle = SalamanderSafeFile->SafeFileCreate(ret->FileName, GENERIC_WRITE, FILE_SHARE_READ,
                                                     attributes & FILE_ATTRIBUTE_MASK & ~FILE_ATTRIBUTE_READONLY | FILE_FLAG_SEQUENTIAL_SCAN,
                                                     FALSE, SalamanderGeneral->GetMsgBoxParent(), nameInArc, buf, &Silent, TRUE, &skip, NULL, 0,
                                                     allocate ? &q : NULL, NULL);
    if (skip)
    {
        delete ret;
        if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressAddSize(size, TRUE))
        {
            Abort = TRUE;
            return -1;
        }
        return 0;
    }
    if (ret->Handle == INVALID_HANDLE_VALUE)
    {
        delete ret;
        Abort = TRUE;
        return -1;
    }
    if (q == CQuadWord(0, 0x80000000))
    {
        // allocation failed and we will not try it anymore
        AllocateWholeFile = false;
        TestAllocateWholeFile = false;
    }
    else if (q == CQuadWord(0, 0x00000000))
    {
        // allocation failed, but we will try again next time
    }
    else
    {
        // allocation succeeded
        TestAllocateWholeFile = false;
    }
    ret->Flags = FF_EXTRFILE;

    return (INT_PTR)ret;
}

INT_PTR
CPluginInterfaceForArchiver::Open(char* pszFile, int oflag, int pmode)
{
    CALL_STACK_MESSAGE3("CPluginInterfaceForArchiver::Open(%s, 0x%X)", pszFile, oflag);
    IOError = TRUE;

    DWORD fileaccess;
    switch (oflag & (_O_RDONLY | _O_WRONLY | _O_RDWR))
    {
    case _O_RDONLY: /* read access */
        fileaccess = GENERIC_READ;
        break;
    case _O_WRONLY: /* write access */
        fileaccess = GENERIC_WRITE;
        break;
    case _O_RDWR: /* read and write access */
        fileaccess = GENERIC_READ | GENERIC_WRITE;
        break;
    default: /* error, bad oflag */
        return -1;
    }

    DWORD filecreate;
    switch (oflag & (_O_CREAT | _O_EXCL | _O_TRUNC))
    {
    case 0:
    case _O_EXCL: // ignore EXCL w/o CREAT
        filecreate = OPEN_EXISTING;
        break;
    case _O_CREAT:
        filecreate = OPEN_ALWAYS;
        break;
    case _O_CREAT | _O_EXCL:
    case _O_CREAT | _O_TRUNC | _O_EXCL:
        filecreate = CREATE_NEW;
        break;
    case _O_TRUNC:
    case _O_TRUNC | _O_EXCL: // ignore EXCL w/o CREAT
        filecreate = TRUNCATE_EXISTING;
        break;
    case _O_CREAT | _O_TRUNC:
        filecreate = CREATE_ALWAYS;
        break;
    default:
        // this can't happen ... all cases are covered
        return -1;
    }

    DWORD fileattrib = FILE_ATTRIBUTE_NORMAL; /* default */
    if (oflag & _O_TEMPORARY)
    {
        fileattrib |= FILE_FLAG_DELETE_ON_CLOSE;
        fileaccess |= DELETE;
    }
    if (oflag & _O_SHORT_LIVED)
        fileattrib |= FILE_ATTRIBUTE_TEMPORARY;
    if (oflag & _O_SEQUENTIAL)
        fileattrib |= FILE_FLAG_SEQUENTIAL_SCAN;
    else if (oflag & _O_RANDOM)
        fileattrib |= FILE_FLAG_RANDOM_ACCESS;

    CFile* ret = new CFile;
    if (!ret || !ret->FileName)
    {
        delete ret;
        Error(IDS_LOWMEM);
        return -1;
    }

    while (1)
    {
        // 'pszFile' is the cabinet path FDI built from the bytes we gave it (UTF-8)
        // -> convert to a \\?\ wide path for the W API (interface 104)
        WCHAR* wFile = CabPathToWExtAlloc(pszFile);
        if (wFile != NULL)
        {
            ret->Handle = CreateFileW(wFile, fileaccess, FILE_SHARE_READ, NULL, filecreate, fileattrib, NULL);
            DWORD lastErr = GetLastError();
            free(wFile);
            SetLastError(lastErr); // preserve the API's error across free()
        }
        else
        {
            ret->Handle = INVALID_HANDLE_VALUE;
            SetLastError(ERROR_INVALID_NAME);
        }
        if (ret->Handle != INVALID_HANDLE_VALUE)
        {
            lstrcpyn(ret->FileName, pszFile, U8_MAX_PATH);
            ret->Flags = 0;
            IOError = FALSE;
            ret->cabOffset = 0;
            if (oflag == _O_BINARY)
            {
                // opening in binary mode for reading only
                DWORD magic;

                Read((INT_PTR)ret, &magic, sizeof(magic));
                if (magic != 'FCSM')
                {
                    // does not start with CAB magic -> check for SFX EXE part
                    char* ptr = (char*)malloc(SFX_BUFF_SIZE);
                    int size;
                    if (ptr)
                    {
                        char* ptr2 = ptr;

                        size = Read((INT_PTR)ret, ptr, SFX_BUFF_SIZE) - (2 * sizeof(magic) - 1);
                        while (size > 0)
                        {
                            if ((*(DWORD*)ptr2 == 'FCSM') && (((DWORD*)ptr2)[1] == 0 /*reserved*/))
                            {
                                // there must be more than just testing FCSM to avoid wrong match with progra, code
                                ret->cabOffset = (DWORD)(ptr2 - ptr + sizeof(magic));
                                break;
                            }
                            ptr2++;
                            size--;
                        }
                        free(ptr);
                    }
                }
                SafeSeek(ret, 0, FILE_BEGIN);
            }

            return (INT_PTR)ret; //sucess
        }
        char buf[1024];
        lstrcpy(buf, LoadStr(IDS_UNABLECREATE));
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                      GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), buf + lstrlen(buf), 1024 - lstrlen(buf), NULL);
        if (SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYCANCEL, pszFile, buf, NULL) != DIALOG_RETRY)
        {
            Abort = TRUE;
            delete ret;
            return -1;
        }
    }
}

UINT CPluginInterfaceForArchiver::Read(INT_PTR hf, void* pv, UINT cb)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::Read(, 0x%X)", cb);
    CFile* file = (CFile*)hf;
    if (cb == 0)
        return 0;
    if (file->Flags & FF_SKIPFILE)
        return -1;
    IOError = TRUE;
    char buf[1024];
    DWORD pos;
    while (1)
    {
        pos = SetFilePointer(file->Handle, 0, NULL, FILE_CURRENT);
        if (pos != 0xFFFFFFFF)
            break;
        lstrcpy(buf, LoadStr(IDS_UNABLEGETFIELPOS));
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                      GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), buf + lstrlen(buf), 1024 - lstrlen(buf), NULL);

        if (Silent & SF_IOERRORS && file->Flags & FF_EXTRFILE)
            return -1;

        int ret;
        if (file->Flags & FF_EXTRFILE)
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYSKIPCANCEL, file->FileName, buf, NULL);
        else
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYCANCEL, file->FileName, buf, NULL);
        switch (ret)
        {
        case DIALOG_SKIPALL:
            Silent |= SF_IOERRORS;
        case DIALOG_SKIP:
            return -1;
        case DIALOG_CANCEL:
        case DIALOG_FAIL:
            Abort = TRUE;
            return -1;
        }
    }
    while (1)
    {
        DWORD read;
        if (ReadFile(file->Handle, pv, cb, &read, NULL))
        {
            IOError = FALSE;
            return read; //success
        }
        lstrcpy(buf, LoadStr(IDS_UNABLEREAD));
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                      GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), buf + lstrlen(buf), 1024 - lstrlen(buf), NULL);

        if (Silent & SF_IOERRORS && file->Flags & FF_EXTRFILE)
            return -1;

        int ret;
        if (file->Flags & FF_EXTRFILE)
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYSKIPCANCEL, file->FileName, buf, NULL);
        else
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYCANCEL, file->FileName, buf, NULL);
        switch (ret)
        {
        case DIALOG_SKIPALL:
            Silent |= SF_IOERRORS;
        case DIALOG_SKIP:
            return -1;
        case DIALOG_CANCEL:
        case DIALOG_FAIL:
            Abort = TRUE;
            return -1;
        }
        if (SafeSeek(file, pos - file->cabOffset, FILE_BEGIN) == -1)
            return -1;
    }
    return -1;
} /* CPluginInterfaceForArchiver::Read */

UINT CPluginInterfaceForArchiver::Write(INT_PTR hf, void* pv, UINT cb)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForArchiver::Write(, 0x%X)", cb);
    CFile* file = (CFile*)hf;
    if (cb == 0)
        return 0;
    if (file->Flags & FF_SKIPFILE)
    {
        if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressAddSize(cb, TRUE))
        {
            Abort = TRUE;
            return -1;
        }
        return cb;
    }
    char buf[1024];
    DWORD pos;
    while (1)
    {
        pos = SetFilePointer(file->Handle, 0, NULL, FILE_CURRENT);
        if (pos != 0xFFFFFFFF)
            break;
        lstrcpy(buf, LoadStr(IDS_UNABLEGETFIELPOS));
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                      GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), buf + lstrlen(buf), 1024 - lstrlen(buf), NULL);

        if (Silent & SF_IOERRORS && file->Flags & FF_EXTRFILE)
        {
            if (Action != CA_UNPACK_ONE_FILE)
                Salamander->ProgressDialogAddText(LoadStr(IDS_SKIPPING), TRUE);
            file->Flags |= FF_SKIPFILE;
            if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressAddSize(cb, TRUE))
            {
                Abort = TRUE;
                return -1;
            }
            return cb;
        }

        int ret;
        if (file->Flags & FF_EXTRFILE)
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYSKIPCANCEL, file->FileName, buf, NULL);
        else
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYCANCEL, file->FileName, buf, NULL);
        switch (ret)
        {
        case DIALOG_SKIPALL:
            Silent |= SF_IOERRORS;
        case DIALOG_SKIP:
        {
            if (file->Flags & FF_EXTRFILE)
            {
                if (Action != CA_UNPACK_ONE_FILE)
                    Salamander->ProgressDialogAddText(LoadStr(IDS_SKIPPING), TRUE);
                file->Flags |= FF_SKIPFILE;
                if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressAddSize(cb, TRUE))
                {
                    Abort = TRUE;
                    return -1;
                }
                return cb;
            }
            else
                return -1;
        }
        case DIALOG_CANCEL:
        case DIALOG_FAIL:
            Abort = TRUE;
            return -1;
        }
    }
    while (1)
    {
        DWORD written;
        if (WriteFile(file->Handle, pv, cb, &written, NULL))
        {
            if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressAddSize(cb, TRUE))
            {
                Abort = TRUE;
                return -1;
            }
            return written; // sucess
        }

        lstrcpy(buf, LoadStr(IDS_UNABLEWRITE));
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                      GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), buf + lstrlen(buf), 1024 - lstrlen(buf), NULL);

        if (Silent & SF_IOERRORS && file->Flags & FF_EXTRFILE)
        {
            if (Action != CA_UNPACK_ONE_FILE)
                Salamander->ProgressDialogAddText(LoadStr(IDS_SKIPPING), TRUE);
            file->Flags |= FF_SKIPFILE;
            if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressAddSize(cb, TRUE))
            {
                Abort = TRUE;
                return -1;
            }
            return cb;
        }

        int ret;
        if (file->Flags & FF_EXTRFILE)
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYSKIPCANCEL, file->FileName, buf, NULL);
        else
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYCANCEL, file->FileName, buf, NULL);
        switch (ret)
        {
        case DIALOG_SKIPALL:
            Silent |= SF_IOERRORS;
        case DIALOG_SKIP:
        {
            if (file->Flags & FF_EXTRFILE)
            {
                if (Action != CA_UNPACK_ONE_FILE)
                    Salamander->ProgressDialogAddText(LoadStr(IDS_SKIPPING), TRUE);
                file->Flags |= FF_SKIPFILE;
                if (Action != CA_UNPACK_ONE_FILE && !Salamander->ProgressAddSize(cb, TRUE))
                {
                    Abort = TRUE;
                    return -1;
                }
                return cb;
            }
            else
                return -1;
        }
        case DIALOG_CANCEL:
        case DIALOG_FAIL:
            Abort = TRUE;
            return -1;
        }
        if (SafeSeek(file, pos - file->cabOffset, FILE_BEGIN) == -1)
            return -1;
    }
    return -1;
} /* CPluginInterfaceForArchiver::Write */

int CPluginInterfaceForArchiver::Close(INT_PTR hf)
{
    CALL_STACK_MESSAGE1("CPluginInterfaceForArchiver::Close( )");
    CFile* file = (CFile*)hf;
    CloseHandle(file->Handle);
    // it was not successfully unpacked, so delete it
    if (file->Flags & FF_EXTRFILE)
        DeleteFileU8(file->FileName);
    delete file;
    return 0;
}

long CPluginInterfaceForArchiver::SafeSeek(CFile* file, DWORD distance, DWORD method)
{
    CALL_STACK_MESSAGE3("CPluginInterfaceForArchiver::SafeSeek(, %u, 0x%X)", distance, method);
    if (file->Flags & FF_SKIPFILE)
        return distance;
    char buf[1024];
    while (1)
    {
        DWORD pos;
        if (method == FILE_BEGIN)
            distance += file->cabOffset;
        pos = SetFilePointer(file->Handle, distance, NULL, method);
        if (pos != 0xFFFFFFFF)
            return pos - file->cabOffset; //success
        lstrcpy(buf, LoadStr(IDS_UNABLESEEK));
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                      GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), buf + lstrlen(buf), 1024 - lstrlen(buf), NULL);

        if (Silent & SF_IOERRORS && file->Flags & FF_EXTRFILE)
        {
            file->Flags |= FF_SKIPFILE;
            return distance;
        }

        int ret;
        if (file->Flags & FF_EXTRFILE)
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYSKIPCANCEL, file->FileName, buf, NULL);
        else
            ret = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_RETRYCANCEL, file->FileName, buf, NULL);
        switch (ret)
        {
        case DIALOG_SKIPALL:
            Silent |= SF_IOERRORS;
        case DIALOG_SKIP:
        {
            if (file->Flags & FF_EXTRFILE)
            {
                file->Flags |= FF_SKIPFILE;
                return distance;
            }
            else
                return -1;
        }
        case DIALOG_CANCEL:
        case DIALOG_FAIL:
            Abort = TRUE;
            return -1;
        }
    }
}

long CPluginInterfaceForArchiver::Seek(INT_PTR hf, long dist, int seektype)
{
    CALL_STACK_MESSAGE4("CPluginInterfaceForArchiver::Seek(0x%IX, %d, %d)", hf,
                        dist, seektype);
    CFile* file = (CFile*)hf;
    DWORD method;
    switch (seektype)
    {
    case SEEK_SET:
        method = FILE_BEGIN;
        break;
    case SEEK_CUR:
        method = FILE_CURRENT;
        break;
    case SEEK_END:
        method = FILE_END;
        break;
    default:
        return -1;
    }
    long ret = SafeSeek(file, dist, method);
    if (ret == -1)
        IOError = TRUE;
    return ret;
} /* CPluginInterfaceForArchiver::Seek */

INT_PTR
CPluginInterfaceForArchiver::Notify(FDINOTIFICATIONTYPE fdint, PFDINOTIFICATION pfdin)
{
    CALL_STACK_MESSAGE1("CPluginInterfaceForArchiver::Notify(, )");
    switch (fdint)
    {
    case fdintCABINET_INFO:
    {
        // feature 479: every cabinet FDI opens (also those a continued file leads to within one
        // FDICopy) - a header naming its next volume by a path is refused, the whole cabinet
        if (!CabNextNamesSafe(pfdin->psz1, pfdin->psz2))
        {
            SetLastError(ERROR_SUCCESS); // Error() would append the text of a stale last error
            Error(IDS_UNSAFENEXTCAB);
            return -1;
        }
        if (Action == CA_UNPACK || Action == CA_UNPACK_WHOLE_ARCHIVE)
        {
            strcpy(CurrentCABPath, pfdin->psz3);
            if (!UpdateCABCache(CurrentCAB, CurrentCABPath))
                return -1;
        }
        if (FirstCABINET_INFO)
        {
            // the next cabinet / disk names come from the CAB header, which stores them
            // in the local ANSI code page -> UTF-8 (interface 104); they must fit into
            // FDI's own CB_MAX_* buffers, so refuse names whose UTF-8 form is too long
            if (!CabNameToU8(pfdin->psz1, 0, NextCAB, CB_MAX_CABINET_NAME) ||
                !CabNameToU8(pfdin->psz2, 0, NextDISK, CB_MAX_DISK_NAME))
            {
                Error(IDS_TOOLONGNAME);
                return -1;
            }
            NextCABIndex = pfdin->iCabinet + 1;
            SetID = pfdin->setID;
        }
        CurrentCABIndex = pfdin->iCabinet;
        if (FirstCAB && pfdin->iCabinet != 0)
            NotWholeArchListed = TRUE;
        FirstCABINET_INFO = FALSE;
        break;
    }

    case fdintPARTIAL_FILE:
    {
        // CAB format boundary -> UTF-8 (FDI reports no attributes here, so the
        // encoding of the stored bytes has to be sniffed - see CabNameToU8); made safe (479)
        char name[U8_MAX_CAB_ITEM];
        if (!CabMemberNameToU8(pfdin->psz1, -1, name, U8_MAX_CAB_ITEM))
            return -1;
        if (Action == CA_LIST)
        {
            if (FirstCAB && !ListFile(name, 0, 0, 0, 0))
                return -1;
        }
        else
        {
            if (DoThisFile(name) && (Action != CA_UNPACK_WHOLE_ARCHIVE || FirstCAB))
            {
                INT_PTR ret;
                if (Silent & SF_CONTINUED)
                    ret = IDSKIP;
                else
                {
                    ret = ContinuedFileDialog(SalamanderGeneral->GetMsgBoxParent(), name);
                    if (ret == IDALL)
                    {
                        Silent |= SF_CONTINUED;
                        ret = IDSKIP;
                    }
                }
                if (ret != IDSKIP)
                {
                    Abort = TRUE;
                    return -1;
                }
            }
        }
        break;
    }

    case fdintCOPY_FILE:
    {
        // CAB format boundary -> UTF-8 (interface 104); _A_NAME_IS_UTF in 'attribs'
        // tells whether the stored name is already UTF-8 or in the local ANSI code page; the name
        // is made safe (479) - the listing and UnpackFile's join to the target use only this form
        char name[U8_MAX_CAB_ITEM];
        if (!CabMemberNameToU8(pfdin->psz1, pfdin->attribs, name, U8_MAX_CAB_ITEM))
            return -1;
        if (Action == CA_LIST)
        {
            if (!ListFile(name, pfdin->cb, pfdin->date, pfdin->time, pfdin->attribs))
                return -1;
        }
        else
            return UnpackFile(name, pfdin->cb, pfdin->date, pfdin->time, pfdin->attribs);
        break;
    }

    case fdintCLOSE_FILE_INFO:
    {
        CFile* file = (CFile*)pfdin->hf;
        FILETIME ft, lft;
        if (!DosDateTimeToFileTime(pfdin->date, pfdin->time, &lft))
        {
            SystemTimeToFileTime(&MinTime, &lft);
        }
        LocalFileTimeToFileTime(&lft, &ft);
        SetFileTime(file->Handle, NULL, NULL, &ft);
        CloseHandle(file->Handle);
        if (file->Flags & FF_SKIPFILE)
            DeleteFileU8(file->FileName);
        else
            SetFileAttributesU8(file->FileName, pfdin->attribs & FILE_ATTRIBUTE_MASK);
        delete file;
        if (Action == CA_UNPACK_ONE_FILE)
        {
            OneFileSuccess = TRUE;
            return FALSE;
        }
        return TRUE;
    }

    case fdintNEXT_CABINET:
    {
        static BOOL firstTry;
        if (pfdin->fdie == FDIERROR_NONE)
        {
            firstTry = TRUE;
            // feature 479: FDI opens psz3 + psz1 itself once we return - a next volume named by a
            // path is refused before (its header was already checked at fdintCABINET_INFO)
            if (!CabNextNamesSafe(pfdin->psz1, pfdin->psz2))
            {
                SetLastError(ERROR_SUCCESS);
                Error(IDS_UNSAFENEXTCAB);
                return -1;
            }
            // the next-cabinet name comes from the CAB header (local ANSI code page) -> UTF-8.
            // Note: FDI itself keeps using the untouched psz1 bytes when it builds the path for
            // our Open() callback (fdi.h forbids modifying psz1), which is why Open() also
            // accepts an ANSI-encoded component - see CabPathToWExtAlloc().
            if (!CabNameToU8(pfdin->psz1, 0, CurrentCAB, CB_MAX_CABINET_NAME))
            {
                Error(IDS_TOOLONGNAME);
                return -1;
            }
            char buffer[CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1];
            GetCachedCABPath(CurrentCAB, pfdin->psz3);
            strcpy(buffer, pfdin->psz3);
            SalamanderGeneral->SalPathAppend(buffer, CurrentCAB, CB_MAX_CAB_PATH + CB_MAX_CABINET_NAME + 1);
            DWORD attr = SalamanderGeneral->SalGetFileAttributes(buffer); // core service: UTF-8 path
            if (attr != -1 && !(attr & FILE_ATTRIBUTE_DIRECTORY))
                break;
        }
        else if (!firstTry)
            FDIError(pfdin->fdie);
        if (NextVolumeDialog(SalamanderGeneral->GetMsgBoxParent(), CurrentCAB, pfdin->psz3,
                             pfdin->psz2, CurrentCABIndex + 2) != IDOK)
        {
            Abort = TRUE;
            return -1;
        }
        firstTry = FALSE;
        break;
    }

    case fdintENUMERATE:
        return 0;
    default:
        return 0;
    }
    return 0;
}

// ****************************************************************************

void GetInfo(char* buffer, FILETIME* lastWrite, unsigned size)
{
    CALL_STACK_MESSAGE2("GetInfo(, , 0x%X)", size);
    SYSTEMTIME st;
    FILETIME ft;
    FileTimeToLocalFileTime(lastWrite, &ft);
    FileTimeToSystemTime(&ft, &st);

    char date[50], time[50], number[50];
    if (GetTimeFormat(LOCALE_USER_DEFAULT, 0, &st, NULL, time, 50) == 0)
        sprintf(time, "%u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
    if (GetDateFormat(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, date, 50) == 0)
        sprintf(date, "%u.%u.%u", st.wDay, st.wMonth, st.wYear);
    sprintf(buffer, "%s, %s, %s", SalamanderGeneral->NumberToStr(number, CQuadWord(size, 0)), date, time);
}

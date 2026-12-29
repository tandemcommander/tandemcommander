// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "mainwnd.h"
#include "updcheck.h"   // feature 123
#include "updinstall.h" // feature 420
#include "usermenu.h"
#include "edtlbwnd.h"
#include "cfgdlg.h"
#include "salcfglock.h" // feature 473
#include "dialogs.h"
#include "plugins.h"
#include "fileswnd.h"
#include "saltreeview.h" // feature 454
#include "shellib.h"
#include "editwnd.h"
#include "codetbl.h"
#include "execute.h"
#include "viewer.h"
#include "find.h"
#include "gui.h"
#include "salclip.h"    // SalUMItemTextFits (feature 516)
#include "salelbtext.h" // SalElbDisplayCopyU8 (feature 516)
#include "salheapstr.h" // feature 524

//****************************************************************************
//
// CHighlightMasksItem
//

CHighlightMasksItem::CHighlightMasksItem()
{
    CALL_STACK_MESSAGE1("CHighlightMasksItem()");
    Masks = NULL;
    Attr = 0;
    ValidAttr = 0;
    NormalFg = RGBF(0, 0, 0, SCF_DEFAULT);
    NormalBk = RGBF(0, 0, 0, SCF_DEFAULT);
    FocusedFg = RGBF(0, 0, 0, SCF_DEFAULT);
    FocusedBk = RGBF(0, 0, 0, SCF_DEFAULT);
    SelectedFg = RGBF(0, 0, 0, SCF_DEFAULT);
    SelectedBk = RGBF(0, 0, 0, SCF_DEFAULT);
    FocSelFg = RGBF(0, 0, 0, SCF_DEFAULT);
    FocSelBk = RGBF(0, 0, 0, SCF_DEFAULT);
    HighlightFg = RGBF(0, 0, 0, SCF_DEFAULT);
    HighlightBk = RGBF(0, 0, 0, SCF_DEFAULT);
    Set("");
}

CHighlightMasksItem::CHighlightMasksItem(CHighlightMasksItem& item)
{
    CALL_STACK_MESSAGE1("CHighlightMasksItem(&)");
    Masks = NULL;
    Attr = item.Attr;
    ValidAttr = item.ValidAttr;
    NormalFg = item.NormalFg;
    NormalBk = item.NormalBk;
    FocusedFg = item.FocusedFg;
    FocusedBk = item.FocusedBk;
    SelectedFg = item.SelectedFg;
    SelectedBk = item.SelectedBk;
    FocSelFg = item.FocSelFg;
    FocSelBk = item.FocSelBk;
    HighlightFg = item.HighlightFg;
    HighlightBk = item.HighlightBk;
    Set(item.Masks->GetMasksString());
}

CHighlightMasksItem::~CHighlightMasksItem()
{
    if (Masks != NULL)
        delete Masks;
}

BOOL CHighlightMasksItem::Set(const char* masks)
{
    if (Masks == NULL)
        Masks = new CMaskGroup;
    if (Masks == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    Masks->SetMasksString(masks);
    return TRUE;
}

BOOL CHighlightMasksItem::IsGood()
{
    return Masks != NULL;
}

BOOL CHighlightMasks::Load(CHighlightMasks& source)
{
    CALL_STACK_MESSAGE1("CHighlightMasks::Load()");
    CHighlightMasksItem* item;
    DestroyMembers();
    int i;
    for (i = 0; i < source.Count; i++)
    {
        item = new CHighlightMasksItem(*source[i]);
        if (!item->IsGood())
        {
            delete item;
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
        Add(item);
        if (!IsGood())
        {
            delete item;
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
    }
    return TRUE;
}

//****************************************************************************
//
// ValidatePathIsNotEmpty
//
// returns FALSE when the path is empty, otherwise TRUE (the path contains 'something')

BOOL ValidatePathIsNotEmpty(HWND hParent, const char* path)
{
    const char* iterator = path;
    BOOL empty = TRUE;
    while (*iterator != 0)
    {
        if (*iterator != ' ')
        {
            empty = FALSE;
            break;
        }
        else
            iterator++;
    }

    // an empty string is not allowed
    if (empty)
    {
        SalMessageBox(hParent, LoadStrU8(IDS_THEPATHISINVALID), LoadStrU8(IDS_ERRORTITLE),
                      MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    /* originally this function was called ValidateCommandFile and checked file existence, but we abandoned that idea (maybe because of network issues?)
  if (testFileExist)
  {
    // try to access the file
    if (!FileExists(myPath))
    {
      // the file was not found - it might not exist or the path may be unreachable;
      // let the user force it
      char buff[1000];
      sprintf(buff, LoadStrU8(IDS_THECOMMANDISINVALID), myPath, itemName);
      int ret = SalMessageBox(hParent, buff, LoadStr(IDS_ERRORTITLE),
                              MB_YESNO | MB_ICONQUESTION);
      if (ret == IDYES)
        return FALSE;    // the user wants to modify the item
    }
  }
*/
    return TRUE;
}

//
// ****************************************************************************
// CLoadSaveToRegistryMutex
//

CLoadSaveToRegistryMutex::CLoadSaveToRegistryMutex()
{
    Mutex = NULL;
    DebugCheck = 0;
}

CLoadSaveToRegistryMutex::~CLoadSaveToRegistryMutex()
{
    if (DebugCheck != 0)
        TRACE_E("CLoadSaveToRegistryMutex(): fatal error: incorrect use of mutex for Load/Save to Registry: " << DebugCheck);
    if (Mutex != NULL)
        HANDLES(CloseHandle(Mutex));
    Mutex = NULL;
}

extern const char* LOADSAVE_REGISTRY_MUTEX_NAME;

void CLoadSaveToRegistryMutex::Init()
{
    // 2.52b1: adding support for FastUserSwitching/Terminal Services
    // Up to this version the mutex was created in the local namespace under the name SalamanderLoadSaveToRegistryMutex.
    // Now we want to provide interoperability across all sessions, so we place it in the Global namespace.
    // We also append the SID (from W2K on) so that mutexes of Salamander instances running under different users
    // do not collide -- they work with their own Registry trees, no synchronization needed there.
    // We could add the Salamander version into the mutex name as well (every version has its own Registry tree).
    // But new versions can remove obsolete configurations, so we won't do it.
    //
    // Feature 473: the Global\ name with an Everyone descriptor let any user of a shared host create
    // it first and hold it - this start then waited for ever. The lock now lives in the user's
    // private namespace (only this user's processes can create it, all sessions share it); without
    // the namespace a Local\ name with a descriptor for the user only (salamdr6.cpp).
    BOOL existed, inNamespace;
    Mutex = SalUserCreateMutex(LOADSAVE_REGISTRY_MUTEX_NAME, FALSE, &existed, &inNamespace);
    if (Mutex != NULL)
        HANDLES_ADD(__htMutex, __hoCreateMutex, Mutex);
    else
    {
        DWORD err = GetLastError();
        TRACE_E("CLoadSaveToRegistryMutex::Init(): Unable to create/open mutex for Load/Save to Registry synchronization! Error: " << GetErrorText(err));
    }
    if (!inNamespace)
        TRACE_E("CLoadSaveToRegistryMutex::Init(): the user namespace is not available, the lock is session-local");

    DebugCheck = 0;
}

namespace
{
    // feature 473: the lock's state of each thread and of the process (src/common/salcfglock.h)
    thread_local CSalCfgLockThread CfgLockThread = {0, FALSE, FALSE};
    volatile LONG CfgLockDegraded = FALSE; // the user chose "Cancel": short silent waits

    // review S1: the threads of this process are serialized by a recursive lock of their own, held
    // from every Enter() to its Leave() - also when the kernel mutex is skipped after "Cancel" (the
    // portable store's worker and SaveConfig must never run together, portstore.cpp review A3), and a
    // thread never waits on the kernel mutex while another thread of this process owns it (so the
    // box only ever names another process)
    INIT_ONCE CfgLockCSOnce = INIT_ONCE_STATIC_INIT;
    CRITICAL_SECTION CfgLockCS;

    BOOL CALLBACK CfgLockCSInit(PINIT_ONCE, PVOID, PVOID*)
    {
        InitializeCriticalSection(&CfgLockCS);
        return TRUE;
    }

    void CfgLockProcessEnter()
    {
        InitOnceExecuteOnce(&CfgLockCSOnce, CfgLockCSInit, NULL, NULL);
        EnterCriticalSection(&CfgLockCS);
    }

    // the box after SAL_CFGLOCK_ASK_MS; TRUE = Retry
    BOOL CfgLockAskRetry()
    {
        WCHAR text[1500];
        const WCHAR* fmt = HLanguage != NULL ? LoadStrW(IDS_CFGLOCK_TIMEOUT) : NULL;
        if (fmt == NULL || fmt[0] == 0) // before the language module: the built-in English text (as regwork.cpp)
        {
            fmt = L"Another running Tandem Commander of your account has been reading or saving the settings "
                  L"for more than %d seconds and has not finished. It may not be responding.\n\n"
                  L"Retry: wait for it again.\n"
                  L"Cancel: continue without waiting. Settings read this way will not be saved by this copy "
                  L"until it is restarted; settings saved this way may overwrite changes made in the other copy.";
        }
        if (_snwprintf_s(text, _TRUNCATE, fmt, SAL_CFGLOCK_ASK_MS / 1000) < 0)
            lstrcpynW(text, fmt, _countof(text)); // a translation without %d or too long: shown as it is
        // no owner (the main window may not exist yet), above the splash screen, modal for this
        // thread's windows (research R6)
        int ret = MessageBoxW(NULL, text, L"Tandem Commander",
                              MB_RETRYCANCEL | MB_ICONWARNING | MB_DEFBUTTON1 | MB_TASKMODAL |
                                  MB_TOPMOST | MB_SETFOREGROUND);
        return ret != IDCANCEL;
    }
} // namespace

void CLoadSaveToRegistryMutex::Enter()
{
    InterlockedIncrement(&DebugCheck);
    CfgLockProcessEnter(); // left in Leave(); recursive on this thread
    if (Mutex == NULL)
    {
        TRACE_E("CLoadSaveToRegistryMutex::Enter(): the Mutex==NULL! Not initialized?");
        SalCfgLockEntered(&CfgLockThread, FALSE); // keeps Leave() balanced
        return;
    }
    if (!SalCfgLockMustWait(&CfgLockThread))
    {
        // nested on this thread (it owns the lock, or entered without it), or a message handled
        // inside this thread's box: never waits on itself (feature 473)
        SalCfgLockEntered(&CfgLockThread, FALSE);
        return;
    }
    // feature 473: the wait is bounded - after SAL_CFGLOCK_ASK_MS the user is asked
    for (;;)
    {
        BOOL degraded = CfgLockDegraded != FALSE;
        DWORD w = WaitForSingleObject(Mutex, SalCfgLockWaitMs(degraded));
        ESalCfgLockWait result = sclwFailed;
        if (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED) // abandoned: the holder ended without releasing
            result = sclwAcquired;
        else if (w == WAIT_TIMEOUT)
            result = sclwTimeout;
        if (result == sclwFailed)
            TRACE_E("CLoadSaveToRegistryMutex::Enter(): WaitForSingleObject() failed: " << GetLastError());
        ESalCfgLockNext next = SalCfgLockAfterWait(result, degraded, !UnattendedClose);
        BOOL fromAnswer = FALSE;
        if (next == sclnAsk)
        {
            TRACE_I("CLoadSaveToRegistryMutex::Enter(): the lock is held by another process for too long, asking the user");
            CfgLockThread.Asking = TRUE;
            BOOL retry = CfgLockAskRetry();
            CfgLockThread.Asking = FALSE;
            next = SalCfgLockAfterAnswer(retry);
            fromAnswer = TRUE;
        }
        CfgLockDegraded = SalCfgLockDegradedAfter(next, fromAnswer, degraded);
        if (next == sclnEnterOwned || next == sclnEnterUnowned)
        {
            if (next == sclnEnterUnowned)
                TRACE_I("CLoadSaveToRegistryMutex::Enter(): continuing without the lock");
            SalCfgLockEntered(&CfgLockThread, next == sclnEnterOwned);
            return;
        }
        // sclnWaitAgain
    }
}

void CLoadSaveToRegistryMutex::Leave()
{
    InterlockedDecrement(&DebugCheck);
    BOOL release;
    if (!SalCfgLockLeave(&CfgLockThread, &release))
    {
        TRACE_E("CLoadSaveToRegistryMutex::Leave(): Leave() without Enter() on this thread!");
        return;
    }
    if (release && Mutex != NULL && !ReleaseMutex(Mutex))
        TRACE_E("CLoadSaveToRegistryMutex::Leave(): ReleaseMutex() failed!");
    LeaveCriticalSection(&CfgLockCS); // the pair of CfgLockProcessEnter() in Enter()
}

BOOL CLoadSaveToRegistryMutex::SkippedByThisThread()
{
    return SalCfgLockSkippedByThread(&CfgLockThread, Mutex != NULL);
}

void CLoadSaveToRegistryMutex::NoteRead()
{
    if (SalCfgReadMakesSessionReadOnly(SkippedByThisThread()))
        CfgSessionNoteReadWithoutLock();
}

//
// ****************************************************************************
// CConfiguration
//

const char* DefTopToolBar = "11,14,15,70,-1,40,56,-1,30,31,32,-1,41,42,18,27,55,33,-1,3,34,35,20,19,-1,43,46,49";
const char* DefMiddleToolBar = "2,3,17,21,22,23,72,26,24,25,27,55,28,29,30,31,32,33";
const char* DefLeftToolBar = "36";
const char* DefRightToolBar = "51";

CConfiguration::CConfiguration()
{
    ConfigVersion = 0;
    IncludeDirs = FALSE;
    AutoSave = TRUE;
    CloseShell = FALSE;
    ShowGrepErrors = FALSE; // other search tools (FAR/WinCmd/PowerDesk/Windows Find) do not show errors
    FindFullRowSelect = FALSE;
    MinBeepWhenDone = TRUE;
    UseRecycleBin = 1;
    ThemeMode = THEME_MODE_DEFAULT; // feature 028
    ToolbarIconSet = SAL_ICONSET_FLUENT; // feature 416: the default, also for an upgraded configuration
    PanelTabStyle = SALTAB_STYLE_SQUARE; // feature 423: the default, also for an upgraded configuration
    FileNameFormat = 4;             // as on the disk
    SizeFormat = SIZE_FORMAT_BYTES;
    RecycleMasks.SetMasksString("*.txt;*.doc");
    LastFocusedPage = 0;
    ConfigurationHeight = 0; // the dialog logic will not allow a smaller dialog than the largest page it contains
    ConfigurationWidth = 0;  // feature 569: the same
    ViewersAndEditorsExpanded = 0;
    PackersAndUnpackersExpanded = 0;
    ClearReadOnly = TRUE;
    PrimaryContextMenu = TRUE;
    NotHiddenSystemFiles = FALSE;
    AlwaysOnTop = FALSE;
    //  FastDirectoryMove = TRUE;
    SortUsesLocale = TRUE;
    SortDetectNumbers = TRUE;
    SortNewerOnTop = FALSE; // by default sort like Explorer on XP, newer items at the bottom
    SortDirsByName = FALSE; // so people do not report it as a bug like they did to Ghisler
    SortDirsByExt = FALSE;  // directories have no extensions, an option kept for companies/users relying on the old directory ordering
    SaveHistory = TRUE;
    SaveWorkDirs = FALSE; // by default save space in the registry, the list is large
    EnableCmdLineHistory = TRUE;
    SaveCmdLineHistory = TRUE;
    //  LantasticCheck = FALSE;
    UseSalOpen = FALSE;
    NetwareFastDirMove = FALSE; // choose the slower but 100% working mode; power users can switch it
    UseAsyncCopyAlg = TRUE;
    ReloadEnvVariables = TRUE;
    QuickRenameSelectAll = FALSE;
    EditNewSelectAll = TRUE;
    ShiftForHotPaths = TRUE;
    OnlyOneInstance = FALSE;
    ForceOnlyOneInstance = FALSE;
    StatusArea = FALSE;
    SingleClick = FALSE;
    TopToolBarVisible = TRUE;
    PluginsBarVisible = FALSE;
    MiddleToolBarVisible = FALSE;
    BottomToolBarVisible = TRUE;
    UserMenuToolBarVisible = FALSE;
    HotPathsBarVisible = FALSE;
    DriveBarVisible = TRUE;
    DriveBar2Visible = FALSE;
    IconSpacingVert = 43;
    IconSpacingHorz = 43;
    TileSpacingVert = 8;
    ThumbnailSpacingHorz = 19; // 29 on Windows XP
    ThumbnailSize = THUMBNAIL_SIZE_DEFAULT;

    // options for Compare Directories
    CompareByTime = TRUE;
    CompareBySize = TRUE;
    CompareByContent = FALSE;
    CompareByAttr = FALSE;
    CompareSubdirs = FALSE;
    CompareSubdirsAttr = FALSE;
    CompareOnePanelDirs = FALSE;
    CompareMoreOptions = FALSE;
    CompareIgnoreFiles = FALSE;
    CompareIgnoreDirs = FALSE;
    int errPos;
    CompareIgnoreFilesMasks.SetMasksString("");
    CompareIgnoreFilesMasks.PrepareMasks(errPos);
    CompareIgnoreDirsMasks.SetMasksString("");
    CompareIgnoreDirsMasks.PrepareMasks(errPos);

    // Confirmation
    CnfrmFileDirDel = TRUE;
    CnfrmNEDirDel = FALSE;
    CnfrmFileOver = TRUE;
    CnfrmDirOver = FALSE;
    CnfrmSHFileDel = TRUE;
    CnfrmSHDirDel = FALSE;
    CnfrmSHFileOver = TRUE;
    CnfrmNTFSPress = TRUE;
    CnfrmNTFSCrypt = TRUE;
    CnfrmDragDrop = FALSE;
    CnfrmCloseArchive = TRUE;
    CnfrmCreateDir = TRUE;
    CnfrmCloseFind = TRUE;
    CnfrmStopFind = TRUE;
    CnfrmCreatePath = TRUE;
    CnfrmAlwaysOnTop = TRUE;
    CnfrmOnSalClose = FALSE;
    CnfrmSendEmail = TRUE;
    CnfrmAddToArchive = TRUE;
    CnfrmChangeDirTC = TRUE;
    CnfrmShowNamesToCompare = TRUE;
    CnfrmDSTShiftsIgnored = TRUE;
    CnfrmDSTShiftsOccured = TRUE;
    CnfrmCopyMoveOptionsNS = TRUE;
    //  PanelTooltip = TRUE;
    KeepPluginsSorted = TRUE;
    ShowSLGIncomplete = TRUE;

    LastUsedSpeedLimit = 1024 * 1024; // default 1 MB/s

    QuickSearchEnterAlt = FALSE;
    QuickSearchFilter = TRUE;

    // for displaying items in the panel
    FullRowSelect = FALSE;
    FullRowHighlight = TRUE;
    UseIconTincture = TRUE;
    ShowPanelCaption = TRUE;
    ShowPanelZoom = TRUE;
    PanelTabs = TRUE; // feature 078
    PanelTabsBrowserKeys = FALSE; // feature 312
    TreeIndentChars = SAL_TREE_INDENT_DEFAULT; // feature 454
    TreeIndentGuides = TRUE;
    TreeRememberExpansion = TRUE;
    TreeExpandLimit = SAL_TREE_LIMIT_DEFAULT;
    TreeExcludeMasks.SetMasksString("");
    TreeShowExcluded = FALSE;
    strcpy(InfoLineContent, "$(FileName): $(FileSize), $(FileDate), $(FileTime), $(FileAttributes), $(FileDOSName)");

    HotPathAutoConfig = TRUE;

    DrvSpecFloppyMon = TRUE;
    DrvSpecFloppySimple = TRUE;
    DrvSpecRemovableMon = TRUE;
    DrvSpecRemovableSimple = FALSE; // 2.5b11: since floppies have their own category, we can afford to read icons
    DrvSpecFixedMon = TRUE;
    DrvSpecFixedSimple = FALSE;
    DrvSpecRemoteMon = TRUE;
    DrvSpecRemoteSimple = FALSE;
    DrvSpecRemoteDoNotRefreshOnAct = FALSE;
    DrvSpecCDROMMon = TRUE;
    DrvSpecCDROMSimple = FALSE;

    IfPathIsInaccessibleGoToIsMyDocs = TRUE;
    IfPathIsInaccessibleGoTo[0] = 0;

    SpaceSelCalcSpace = TRUE;

    UseTimeResolution = TRUE;
    TimeResolution = 2;
    IgnoreDSTShifts = FALSE;

    UseDragDropMinTime = TRUE;
    DragDropMinTime = 500;

    strcpy(TopToolBar, DefTopToolBar);
    strcpy(MiddleToolBar, DefMiddleToolBar);
    strcpy(LeftToolBar, DefLeftToolBar);
    strcpy(RightToolBar, DefRightToolBar);

    SkillLevel = SKILL_LEVEL_ADVANCED; // try to present as many options as possible

    int i;
    for (i = 0; i < SELECT_HISTORY_SIZE; i++)
        SelectHistory[i] = NULL;
    for (i = 0; i < COPY_HISTORY_SIZE; i++)
        CopyHistory[i] = NULL;
    for (i = 0; i < EDIT_HISTORY_SIZE; i++)
        EditHistory[i] = NULL;
    for (i = 0; i < CHANGEDIR_HISTORY_SIZE; i++)
        ChangeDirHistory[i] = NULL;
    for (i = 0; i < FILELIST_HISTORY_SIZE; i++)
        FileListHistory[i] = NULL;
    for (i = 0; i < CREATEDIR_HISTORY_SIZE; i++)
        CreateDirHistory[i] = NULL;
    for (i = 0; i < QUICKRENAME_HISTORY_SIZE; i++)
        QuickRenameHistory[i] = NULL;
    for (i = 0; i < EDITNEW_HISTORY_SIZE; i++)
        EditNewHistory[i] = NULL;
    for (i = 0; i < CONVERT_HISTORY_SIZE; i++)
        ConvertHistory[i] = NULL;
    for (i = 0; i < FILTER_HISTORY_SIZE; i++)
        FilterHistory[i] = NULL;

    FileListHistory[0] = DupStr("$(FileName)$(CRLF)"); // default for MakeFileList

    FileListName[0] = 0;
    FileListAppend = FALSE;
    FileListDestination = 0;
    // Internal Viewer:
    CopyFindText = TRUE;
    EOL_CRLF = TRUE;
    EOL_CR = TRUE;
    EOL_LF = TRUE;
    EOL_NULL = TRUE;
    DefViewMode = 0; // Auto-Select
    TabSize = 8;
    SavePosition = FALSE;
    TextModeMasks.SetMasksString("*.txt;*.602;*.xml");
    TextModeMasks.PrepareMasks(errPos);
    HexModeMasks.SetMasksString("");
    HexModeMasks.PrepareMasks(errPos);
    WindowPlacement.length = 0;
    WrapText = TRUE;
    CodePageAutoSelect = TRUE;
    DefaultConvert[0] = 0;
    AutoCopySelection = FALSE;
    GoToOffsetIsHex = TRUE;

    // Change drive
    ChangeDriveShowMyDoc = TRUE;
    ChangeDriveShowDesktop = TRUE; // feature 425
    ChangeDriveShowAnother = TRUE;
    ChangeDriveShowNet = TRUE;
    ChangeDriveCloudStorage = TRUE;
    // feature 374
    ChangeDriveShowWSL = TRUE;

    MenuIndex = 0;
    MenuBreak = TRUE;
    MenuWidth = 1; // dummy

    TopToolbarIndex = 1;
    TopToolbarBreak = TRUE;
    TopToolbarWidth = 1; // dummy

    PluginsBarIndex = 2;
    PluginsBarBreak = TRUE;
    PluginsBarWidth = 1; // dummy

    UserMenuToolbarIndex = 3;
    UserMenuToolbarBreak = TRUE;
    UserMenuToolbarWidth = 1; // dummy
    UserMenuToolbarLabels = 1;

    HotPathsBarIndex = 4;
    HotPathsBarBreak = TRUE;
    HotPathsBarWidth = 1; // dummy

    DriveBarIndex = 5;
    DriveBarBreak = TRUE;
    DriveBarWidth = 1; // dummy

    GripsVisible = TRUE;

    // Packers / Unpackers
    UseAnotherPanelForPack = FALSE;   // like WinZip folks - let's annoy them
    UseAnotherPanelForUnpack = FALSE; // or rather strip them bare :-)
    UseSubdirNameByArchiveForUnpack = FALSE;
    UseSimpleIconsInArchives = FALSE;

    UseEditNewFileDefault = FALSE;
    EditNewFileDefault[0] = 0;

    // feature 071: Command Prompt = the pre-071 behaviour (%COMSPEC%)
    CommandShellPreset = sspCommandPrompt;
    CommandShellProgram[0] = 0;
    CommandShellArguments[0] = 0;

    // Tip of the Day
    //  ShowTipOfTheDay = TRUE;
    //  LastTipOfTheDay = 0;

    LastPluginVer = 0;
    LastPluginVerOP = 0;

    ConfigWasImported = FALSE;

    // Find dialog
    SearchFileContent = FALSE;
    FindDialogWindowPlacement.length = 0; // not valid yet
    // column width of the Find dialog
    FindColNameWidth = -1; // let it be set according to the window size

    // Language
    LoadedSLGName[0] = 0;
    SLGName[0] = 0;
    DoNotDispCantLoadPluginSLG = FALSE;
    DoNotDispCantLoadPluginSLG2 = FALSE;
    UseAsAltSLGInOtherPlugins = FALSE;
    AltPluginSLGName[0] = 0;

    // the ConversionTable variable is not loaded from the configuration
    strcpy(ConversionTable, "*");

    TitleBarShowPath = TRUE;
    TitleBarMode = TITLE_BAR_MODE_DIRECTORY; // like Explorer
    UseTitleBarPrefix = FALSE;
    strcpy(TitleBarPrefix, "ADMIN");
    UseTitleBarPrefixForced = FALSE;
    TitleBarPrefixForced[0] = 0;

    MainWindowIconIndex = 0; // default icon
    MainWindowIconIndexForced = -1;

    ClickQuickRename = TRUE;

    VisibleDrives = DRIVES_MASK; // by default show all drives
    SeparatedDrives = 0;         // insert no separators by default, we do not know where

    ShowSplashScreen = TRUE;

    EnableCustomIconOverlays = TRUE;
    DisabledCustomIconOverlays = NULL;
}

CConfiguration::~CConfiguration()
{
    ClearHistory();
    ClearListOfDisabledCustomIconOverlays();
}

void CConfiguration::ClearHistory()
{
    int i;
    for (i = 0; i < SELECT_HISTORY_SIZE; i++)
    {
        if (SelectHistory[i] != NULL)
        {
            free(SelectHistory[i]);
            SelectHistory[i] = NULL;
        }
    }

    for (i = 0; i < COPY_HISTORY_SIZE; i++)
    {
        if (CopyHistory[i] != NULL)
        {
            free(CopyHistory[i]);
            CopyHistory[i] = NULL;
        }
    }

    for (i = 0; i < EDIT_HISTORY_SIZE; i++)
    {
        if (EditHistory[i] != NULL)
        {
            free(EditHistory[i]);
            EditHistory[i] = NULL;
        }
    }

    for (i = 0; i < CHANGEDIR_HISTORY_SIZE; i++)
    {
        if (ChangeDirHistory[i] != NULL)
        {
            free(ChangeDirHistory[i]);
            ChangeDirHistory[i] = NULL;
        }
    }

    for (i = 0; i < FILELIST_HISTORY_SIZE; i++)
    {
        if (FileListHistory[i] != NULL)
        {
            free(FileListHistory[i]);
            FileListHistory[i] = NULL;
        }
    }

    for (i = 0; i < CREATEDIR_HISTORY_SIZE; i++)
    {
        if (CreateDirHistory[i] != NULL)
        {
            free(CreateDirHistory[i]);
            CreateDirHistory[i] = NULL;
        }
    }

    for (i = 0; i < QUICKRENAME_HISTORY_SIZE; i++)
    {
        if (QuickRenameHistory[i] != NULL)
        {
            free(QuickRenameHistory[i]);
            QuickRenameHistory[i] = NULL;
        }
    }

    for (i = 0; i < EDITNEW_HISTORY_SIZE; i++)
    {
        if (EditNewHistory[i] != NULL)
        {
            free(EditNewHistory[i]);
            EditNewHistory[i] = NULL;
        }
    }

    for (i = 0; i < CONVERT_HISTORY_SIZE; i++)
    {
        if (ConvertHistory[i] != NULL)
        {
            free(ConvertHistory[i]);
            ConvertHistory[i] = NULL;
        }
    }

    for (i = 0; i < FILTER_HISTORY_SIZE; i++)
    {
        if (FilterHistory[i] != NULL)
        {
            free(FilterHistory[i]);
            FilterHistory[i] = NULL;
        }
    }
}

BOOL CConfiguration::PrepareRecycleMasks(int& errorPos)
{
    return RecycleMasks.PrepareMasks(errorPos);
}

BOOL CConfiguration::AgreeRecycleMasks(const char* fileName, const char* fileExt)
{
    return RecycleMasks.AgreeMasks(fileName, fileExt);
}

int CConfiguration::GetMainWindowIconIndex()
{
    int index = MainWindowIconIndexForced != -1 ? MainWindowIconIndexForced : MainWindowIconIndex;
    if (index >= 0 && index < MAINWINDOWICONS_COUNT)
        return index;
    else
        return 0; // default
}

//
// ****************************************************************************
// CConfigurationDlg
//

CConfigurationDlg::CConfigurationDlg(HWND parent, CUserMenuItems* userMenuItems,
                                     int mode, int param)
    : CTreePropDialog(parent, HLanguage, LoadStrU8(IDS_CONFIGURATION),
                      mode == 0 ? Configuration.LastFocusedPage : mode == 1 ? 16 /* feature 312: +1, Tabs precedes; 454: +1, Tree View */
                                                              : mode == 2   ? 15 /* feature 454: +1, Tree View precedes */
                                                              : mode == 3   ? 24 /* feature 071: +1, Command Shell precedes; 312: +1; 454: +1 */
                                                              : mode == 4   ? 13
                                                              : mode == 5   ? 1
                                                                            : 12 /* mode == 6 */,
                      PSH_NOAPPLYNOW,
                      &Configuration.LastFocusedPage,
                      &Configuration.ConfigurationHeight,
                      &Configuration.ConfigurationWidth),
      PageView(mode == 4 ? param : -1), //-1 = active panel
      PageUserMenu(userMenuItems),
      PageHotPath(mode == 1 ? TRUE : FALSE, param),
      PageDrives(mode == 6 ? TRUE : FALSE),
      Page14(TRUE)
{
    HOldPluginMsgBoxParent = NULL;
    // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
    // when the page order changes, update the constructor
    // mode == 0 ? Configuration.LastFocusedPage : 4
    // in 1.6b2 this fooled me
    // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
    /*00*/ Add(&PageGeneral);       // General
    /*01*/ Add(&PagePanels);        // Panels
    /*02*/ Add(&PageHistory);       // History
    /*03*/ Add(&PageSystem);        // System
    /*04*/ Add(&PageRegional);      // Regional
    /*05*/ Add(&PageMainWindow);    // MainWindow
    /*06*/ Add(&PageAppear);        // Appearance
    /*07*/ Add(&PageTabs);          // Tabs (feature 312; an older remembered page index is mapped at load: SalCfgPageIndexFrom311)
    /*08*/ Add(&PageColors);        // Colors
    /*09*/ Add(&PageKeyboard);      // Keyboard
    /*10*/ Add(&PageConfirmations); // Confirmations
    /*11*/ Add(&PageChangeDrive);   // Change Drive Menu
    /*12*/ Add(&PageDrives);        // Drives
    /*13*/ Add(&PageView);          // Views
    /*14*/ Add(&PageTreeView);      // Tree View (feature 454; an older remembered page index is mapped at load: SalCfgPageIndexFrom453)
    /*15*/ Add(&PageUserMenu);      // User Menu
    /*16*/ Add(&PageHotPath);       // Hot Paths
    /*17*/ Add(&PageCmdShell);      // Command Shell (feature 071)
    /*18*/ Add(&PageSecurity);      // Security
    /*19*/ Add(&PageIconOvrls);     // Icon Overlays
    /*20*/ Add(&PageViewEdit, NULL, &Configuration.ViewersAndEditorsExpanded);
    /*21*/ Add(&Page13, &PageViewEdit);
    /*22*/ Add(&Page14, &PageViewEdit);
    /*23*/ Add(&Page15, &PageViewEdit);
    /*24*/ Add(&PageViewer, &PageViewEdit);
    /*25*/ Add(&PagePP, NULL, &Configuration.PackersAndUnpackersExpanded);
    /*26*/ Add(&PageP4, &PagePP);
    /*27*/ Add(&PageP3, &PagePP);
    /*28*/ Add(&PageP1, &PagePP);
    /*29*/ Add(&PageP2, &PagePP);
    /*30*/ //  Add(&PageShellExtensions);
           // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
           // when the page order changes, update the constructor
           // mode == 0 ? Configuration.LastFocusedPage : 4
           // in 1.6b2 this fooled me
           // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
}

void CConfigurationDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        // ColorsChanged() calls a plug-in method (when colors change PLUGINEVENT_COLORSCHANGED
        // is called) -> we must set the parent for their message boxes
        HOldPluginMsgBoxParent = PluginMsgBoxParent;
        PluginMsgBoxParent = Dialog.HWindow;
        MultiMonCenterWindow(Dialog.HWindow, Parent, TRUE);
        break;
    }

    case WM_DESTROY:
    {
        if (GetKeyState(VK_ESCAPE) & 0x8000) // prevent listing interruption in the panel after each ESC
            WaitForESCReleaseBeforeTestingESC = TRUE;

        PluginMsgBoxParent = HOldPluginMsgBoxParent;
        break;
    }

    case WM_SYSCOLORCHANGE:
    {
        int i;
        for (i = 0; i < Count; i++)
        {
            HWND w = At(i)->HWindow;
            if (w != NULL)
                PostMessage(w, WM_SYSCOLORCHANGE, 0, 0);
        }
        break;
    }
    }
}

//
// ****************************************************************************
// CCfgPageGeneral
//

CCfgPageGeneral::CCfgPageGeneral()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_GENERAL, IDD_CFGPAGE_GENERAL, PSP_USETITLE, NULL)
{
    ShownCheckNewVersion = -1;
    ShownUpdateLevel = -1;
}

void CCfgPageGeneral::Validate(CTransferInfo& ti)
{
    BOOL useTimeRes;
    ti.CheckBox(IDC_TIMERESOLUTION, useTimeRes);
    if (useTimeRes)
    {
        int timerRes;
        ti.EditLine(IDE_TIMERESOLUTION, timerRes);
        if (timerRes < 0 || timerRes > 3600)
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_BADTIMERESOLUTION), LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
            ti.ErrorOn(IDE_TIMERESOLUTION);
        }
    }
}

void CCfgPageGeneral::Transfer(CTransferInfo& ti)
{
    ti.CheckBox(IDC_AUTOSAVE, Configuration.AutoSave);
    ti.CheckBox(IDC_CLOSESHELL, Configuration.CloseShell);
    ti.CheckBox(IDC_CLEARREADONLY, Configuration.ClearReadOnly);
    //  ti.CheckBox(IDC_FASTDIRMOVE, Configuration.FastDirectoryMove);
    ti.CheckBox(IDC_TIMERESOLUTION, Configuration.UseTimeResolution);
    ti.CheckBox(IDC_IGNOREDSTSHIFTS, Configuration.IgnoreDSTShifts);
    ti.EditLine(IDE_TIMERESOLUTION, Configuration.TimeResolution);
    //  ti.CheckBox(IDC_LANTASTICCHECK, Configuration.LantasticCheck);
    ti.CheckBox(IDC_ONLYONEINSTANCE, Configuration.OnlyOneInstance);
    ti.CheckBox(IDC_MINBEEPWHENDONE, Configuration.MinBeepWhenDone);
    ti.CheckBox(IDC_USESALOPEN, Configuration.UseSalOpen);
    ti.CheckBox(IDC_QUICKRENAME_SELALL, Configuration.QuickRenameSelectAll);
    ti.CheckBox(IDC_EDITNEW_SELALL, Configuration.EditNewSelectAll);
    ti.CheckBox(IDC_NETWAREFASTDIRMOVE, Configuration.NetwareFastDirMove);
    int dummy = 0;
    ti.CheckBox(IDC_ASYNCCOPYALG, Windows7AndLater ? Configuration.UseAsyncCopyAlg : dummy);
    int oldReloadEnvVariables = Configuration.ReloadEnvVariables;
    ti.CheckBox(IDC_RELOADENVVARS, Configuration.ReloadEnvVariables);
    if (ti.Type == ttDataFromWindow && Configuration.ReloadEnvVariables && oldReloadEnvVariables != Configuration.ReloadEnvVariables)
    {
        InitEnvironmentVariablesDifferences();
    }

    // feature 123: the check for a new version at start-up. Not a member of Configuration: the
    // value lives in its own registry key, is read fresh and written at once, so that it is one
    // setting with the check box of the notification window and holds for other instances
    // (specs/123-new-version-check/contracts/stored-state.md).
    // The value is written only when the user changed the box on this page: the option may have
    // been changed elsewhere meanwhile (the notification window stays usable while the
    // configuration is open), and a page that merely showed the old state must not put it back.
    if (ti.Type == ttDataToWindow)
    {
        CUpdateState updateState;
        UpdateCheck_LoadState(&updateState);
        ShownCheckNewVersion = updateState.CheckAtStartup ? 1 : 0;
    }
    int checkNewVersion = ShownCheckNewVersion == 1;
    ti.CheckBox(IDC_CHECKNEWVERSION, checkNewVersion);
    if (ti.Type == ttDataFromWindow && ShownCheckNewVersion != -1 && (checkNewVersion != 0) != (ShownCheckNewVersion == 1))
    {
        UpdateCheck_SetCheckAtStartup(checkNewVersion != 0);
        ShownCheckNewVersion = checkNewVersion != 0 ? 1 : 0;
        UpdInstall_OnSettingsChanged(); // feature 420: an automatic arm needs the check on
    }

    // feature 420: what happens with a new version - the same pattern: read fresh, written at once
    // and only when the user changed it here
    HWND hLevel = GetDlgItem(HWindow, IDC_UPDATELEVEL);
#ifdef TC_PORTABLE
    // feature 428 (FR-017, Q-14): the portable edition never downloads or installs - the levels are
    // not offered (only the check on / off above); they are the last controls of the page, so hiding
    // them leaves no gap
    if (hLevel != NULL && ti.Type == ttDataToWindow)
    {
        ShowWindow(hLevel, SW_HIDE);
        ShowWindow(GetDlgItem(HWindow, IDC_UPDATELEVEL_LABEL), SW_HIDE);
    }
    hLevel = NULL;
#endif
    if (hLevel != NULL)
    {
        if (ti.Type == ttDataToWindow)
        {
            SendMessageW(hLevel, CB_RESETCONTENT, 0, 0);
            SendMessageW(hLevel, CB_ADDSTRING, 0, (LPARAM)LoadStrW(IDS_UPDATE_LEVEL_NOTIFY));
            SendMessageW(hLevel, CB_ADDSTRING, 0, (LPARAM)LoadStrW(IDS_UPDATE_LEVEL_OFFER));
            SendMessageW(hLevel, CB_ADDSTRING, 0, (LPARAM)LoadStrW(IDS_UPDATE_LEVEL_AUTO));
            ShownUpdateLevel = (int)UpdInstall_GetLevel();
            SendMessageW(hLevel, CB_SETCURSEL, (WPARAM)ShownUpdateLevel, 0);
        }
        else if (ShownUpdateLevel != -1)
        {
            int level = (int)SendMessageW(hLevel, CB_GETCURSEL, 0, 0);
            if (level >= (int)sulNotify && level <= (int)sulAutomatic && level != ShownUpdateLevel)
            {
                UpdInstall_SetLevel((CSalUpdLevel)level);
                ShownUpdateLevel = level;
                UpdInstall_OnSettingsChanged(); // a lowered level drops an automatic arm
            }
        }
    }

    if (ti.Type == ttDataToWindow)
        EnableControls();
}

void CCfgPageGeneral::EnableControls()
{
    BOOL useTimeRes = IsDlgButtonChecked(HWindow, IDC_TIMERESOLUTION);
    EnableWindow(GetDlgItem(HWindow, IDE_TIMERESOLUTION), useTimeRes);
    EnableWindow(GetDlgItem(HWindow, IDC_ASYNCCOPYALG), Windows7AndLater);
    // feature 420: the level applies only while the check is on; feature 442: and only in a copy
    // installed by the installer - one that cannot install only notifies (as the notification
    // window decides, 421); the disabled list still shows the stored level and is not written
    BOOL check = IsDlgButtonChecked(HWindow, IDC_CHECKNEWVERSION) == BST_CHECKED;
    BOOL levelOn = SalUpdLevelChoiceEnabled(check, UpdInstall_IsEligible(NULL));
    EnableWindow(GetDlgItem(HWindow, IDC_UPDATELEVEL_LABEL), levelOn);
    EnableWindow(GetDlgItem(HWindow, IDC_UPDATELEVEL), levelOn);
}

INT_PTR
CCfgPageGeneral::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED)
            EnableControls();
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageRegional
//

CCfgPageRegional::CCfgPageRegional()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_REGIONAL, IDD_CFGPAGE_REGIONAL, PSP_USETITLE, NULL)
{
    lstrcpy(SLGName, Configuration.SLGName);
    lstrcpy(DirName, Configuration.ConversionTable);
}

void CCfgPageRegional::LoadControls()
{
    CLanguage language;
    if (language.Init(SLGName, NULL))
    {
        char buff[200];
        // feature 043: the language name is UTF-8 (GetLanguageName, the language's own
        // name since 551); the ANSI SetDlgItemText rendered it as mojibake
        language.GetLanguageName(buff, 200);
        SalSetDlgItemTextU8(HWindow, IDE_LANGUAGE, buff);
        language.Free();
    }
}

void CCfgPageRegional::Transfer(CTransferInfo& ti)
{
    if (ti.Type == ttDataToWindow)
    {
        LoadControls();
    }
    else
    {
        if (stricmp(Configuration.SLGName, SLGName) != 0)
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_LANGUAGE_CHANGE), LoadStrU8(IDS_INFOTITLE),
                          MB_OK | MB_ICONINFORMATION);
            lstrcpy(Configuration.SLGName, SLGName);
            Configuration.ShowSLGIncomplete = TRUE; // if the language is not complete, show a message at startup (recruit translators)
        }
        // if the table has changed and the old one is already loaded we need to restart Salamander
        if (stricmp(Configuration.ConversionTable, DirName) != 0)
        {
            lstrcpy(Configuration.ConversionTable, DirName);
            if (CodeTables.IsLoaded())
            {
                SalMessageBox(HWindow, LoadStrU8(IDS_CONVERSION_CHANGE), LoadStrU8(IDS_INFOTITLE),
                              MB_OK | MB_ICONINFORMATION);
            }
        }
    }
}

INT_PTR
CCfgPageRegional::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        if (IsSLGIncomplete[0] != 0)
        {
            new CStaticText(HWindow, IDC_CFGREG_INCOMPLETE_TITLE, STF_BOLD);
            SalSetDlgItemTextU8(HWindow, IDC_CFGREG_INCOMPLETE_TITLE, LoadStrU8(IDS_SLGINCOMPLETE_TITLE));
            SalSetDlgItemTextU8(HWindow, IDC_CFGREG_INCOMPLETE_TEXT, LoadStrU8(IDS_SLGINCOMPLETE_TEXT));
            SalSetDlgItemTextU8(HWindow, IDC_CFGREG_INCOMPLETE_URL, IsSLGIncomplete);
            CHyperLink* hl = new CHyperLink(HWindow, IDC_CFGREG_INCOMPLETE_URL);
            hl->SetActionOpen(IsSLGIncomplete);
        }
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDB_LANGUAGE:
        {
            CLanguageSelectorDialog dlg(HWindow, SLGName, NULL);
            dlg.Initialize();
            if (dlg.Execute() == IDOK)
            {
                LoadControls();
                PostMessage(GetParent(), WM_NEXTDLGCTL, (WPARAM)GetDlgItem(GetParent(), 5 /* _TPD_IDC_OK */), TRUE);
            }
            return 0;
        }

        case IDB_CONVERSION:
        {
            CConversionTablesDialog dlg(HWindow, DirName);
            dlg.Execute();
            return 0;
        }
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageView
//

// used only to suppress quick search in the list view
class CMyListView : public CWindow
{
public:
    CMyListView(HWND hDlg, int ctrlID) : CWindow(hDlg, ctrlID) {}

protected:
    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if (uMsg == WM_CHAR)
        {
            PostMessage(GetParent(HWindow), WM_USER_CHAR, wParam, lParam);
            return 0;
        }

        if (uMsg == WM_LBUTTONDBLCLK)
        {
            int index = ListView_GetNextItem(HWindow, -1, LVNI_SELECTED);
            ListView_EditLabel(HWindow, index);
            return 0;
        }

        return CWindow::WindowProc(uMsg, wParam, lParam);
    }
};

CCfgPageView::CCfgPageView(int index)
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_VIEWS, IDD_CFGPAGE_VIEWS, PSP_USETITLE, NULL)
{
    Dirty = FALSE;
    Header = NULL;
    HListView = NULL;
    Header2 = NULL;
    HListView2 = NULL;
    DisableNotification = FALSE;
    LabelEdit = FALSE;
    if (index == -1)
        index = MainWindow->GetActivePanel()->GetViewTemplateIndex();
    SelectIndex = index;
}

BOOL CCfgPageView::IsDirty()
{
    return Dirty;
}

void CCfgPageView::Transfer(CTransferInfo& ti)
{
    if (ti.Type == ttDataToWindow)
    {
        Config.Load(MainWindow->ViewTemplates);
        ConfigDpi = GetSystemDPI();

        DisableNotification = TRUE;
        char buff[200];
        int i;
        for (i = 0; i < VIEW_TEMPLATES_COUNT; i++)
        {
            LVITEM lvi;
            lvi.mask = LVIF_STATE;
            lvi.iItem = i;
            lvi.iSubItem = 0;
            lvi.state = 0;
            SalListViewInsertItemU8(HListView, &lvi);
            SalListViewSetItemTextU8(HListView, i, 0, Config.Items[i].Name); // name is UTF-8 (feature 005)

            switch (Config.Items[i].Mode)
            {
            case VIEW_MODE_TREE:
                lstrcpy(buff, LoadStrU8(IDS_TREE_VIEW_NAME));
                break;
            case VIEW_MODE_BRIEF:
                lstrcpy(buff, LoadStrU8(IDS_BRIEF_VIEW_NAME));
                break;
            case VIEW_MODE_DETAILED:
                lstrcpy(buff, LoadStrU8(IDS_DETAILED_VIEW_NAME));
                break;
            case VIEW_MODE_ICONS:
                lstrcpy(buff, LoadStrU8(IDS_ICONS_VIEW_NAME));
                break;
            case VIEW_MODE_THUMBNAILS:
                lstrcpy(buff, LoadStrU8(IDS_THUMBNAILS_VIEW_NAME));
                break;
            case VIEW_MODE_TILES:
                lstrcpy(buff, LoadStrU8(IDS_TILES_VIEW_NAME));
                break;
            }
            SalListViewSetItemTextU8(HListView, i, 1, buff);

            sprintf(buff, "Alt+%d", i < VIEW_TEMPLATES_COUNT - 1 ? i + 1 : 0);
            SalListViewSetItemTextU8(HListView, i, 2, buff);
        }
        // set column widths
        ListView_SetColumnWidth(HListView, 0, LVSCW_AUTOSIZE_USEHEADER);
        int w = ListView_GetColumnWidth(HListView, 0);
        w += 30;
        ListView_SetColumnWidth(HListView, 0, w);
        ListView_SetColumnWidth(HListView, 1, LVSCW_AUTOSIZE_USEHEADER);
        ListView_SetColumnWidth(HListView, 2, LVSCW_AUTOSIZE_USEHEADER);

        DWORD state = LVIS_SELECTED | LVIS_FOCUSED;
        ListView_SetItemState(HListView, SelectIndex, state, state);
        DisableNotification = FALSE;
        LoadControls();
        EnableHeader();
    }
    else
    {
        if (ConfigDpi != GetSystemDPI()) // the scaling changed while the dialog was open
        {
            Config.ScaleColumns(ConfigDpi, GetSystemDPI());
            ConfigDpi = GetSystemDPI();
        }
        MainWindow->ViewTemplates.Load(Config);
    }
}

void CCfgPageView::Validate(CTransferInfo& ti)
{
}

const int CFGP2ItemsCount = 8 /*9*/;
const int CFGP2Flags[CFGP2ItemsCount] = {0, VIEW_SHOW_EXTENSION, VIEW_SHOW_DOSNAME, VIEW_SHOW_SIZE, VIEW_SHOW_TYPE, VIEW_SHOW_DATE, VIEW_SHOW_TIME, VIEW_SHOW_ATTRIBUTES /*, VIEW_SHOW_DESCRIPTION*/};
const int CFGP2ResID[CFGP2ItemsCount] = {IDS_COLUMN_CFG_NAME, IDS_COLUMN_CFG_EXT, IDS_COLUMN_CFG_DOSNAME, IDS_COLUMN_CFG_SIZE, IDS_COLUMN_CFG_TYPE, IDS_COLUMN_CFG_DATE, IDS_COLUMN_CFG_TIME, IDS_COLUMN_CFG_ATTR /*,  IDS_COLUMN_CFG_DESC*/};

// feature 454: the views whose columns the page configures - Tree (0) and the detailed ones
static BOOL CfgViewHasColumns(int index)
{
    return index == 0 || (index >= 2 && index != 3 && index != 4 && index != 5);
}

void CCfgPageView::LoadControls()
{
    DisableNotification = TRUE;
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);

    BOOL checked[CFGP2ItemsCount];

    BOOL empty = TRUE;
    if (CfgViewHasColumns(index)) // brief, icons, thumbnails and tiles have no columns (feature 454: Tree has)
    {
        checked[0] = TRUE;
        int i;
        for (i = 1; i < CFGP2ItemsCount; i++)
            checked[i] = (Config.Items[index].Flags & CFGP2Flags[i]) ? TRUE : FALSE;
        empty = FALSE;
    }
    DWORD count = ListView_GetItemCount(HListView2);
    if (empty && count > 0)
        ListView_DeleteAllItems(HListView2);
    if (!empty && count == 0)
    {
        int i;
        for (i = 0; i < CFGP2ItemsCount; i++)
        {
            LVITEM lvi;
            lvi.mask = LVIF_TEXT | LVIF_STATE;
            lvi.iItem = i;
            lvi.iSubItem = 0;
            lvi.state = 0;
            lvi.pszText = LoadStrU8(CFGP2ResID[i]);
            SalListViewInsertItemU8(HListView2, &lvi);
        }
        ListView_SetItemState(HListView2, 0, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
        ListView_SetColumnWidth(HListView2, 0, LVSCW_AUTOSIZE_USEHEADER);
    }
    int index2 = -1;
    if (!empty)
    {
        int i;
        for (i = 0; i < CFGP2ItemsCount; i++)
        {
            UINT state = INDEXTOSTATEIMAGEMASK((checked[i] ? 2 : 1));
            ListView_SetItemState(HListView2, i, state, LVIS_STATEIMAGEMASK);
        }
        CTransferInfo ti(HWindow, ttDataToWindow);
        int tmp = Config.Items[index].LeftSmartMode;
        ti.CheckBox(IDC_VIEW_LEFT_SMARTMODE, tmp);
        tmp = Config.Items[index].RightSmartMode;
        ti.CheckBox(IDC_VIEW_RIGHT_SMARTMODE, tmp);
        index2 = ListView_GetNextItem(HListView2, -1, LVNI_SELECTED);
        if (index2 != -1)
        {
            tmp = Config.Items[index].Columns[index2].LeftFixedWidth;
            ti.CheckBox(IDC_VIEW_LEFT_FIXED, tmp);
            tmp = Config.Items[index].Columns[index2].RightFixedWidth;
            ti.CheckBox(IDC_VIEW_RIGHT_FIXED, tmp);
            tmp = Config.Items[index].Columns[index2].LeftWidth;
            ti.EditLine(IDC_VIEW_LEFT_WIDTH, tmp);
            tmp = Config.Items[index].Columns[index2].RightWidth;
            ti.EditLine(IDC_VIEW_RIGHT_WIDTH, tmp);
        }
    }

    EnableControls();
    DisableNotification = FALSE;
}

void CCfgPageView::StoreControls()
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    if (CfgViewHasColumns(index))
    {
        DWORD flags = 0;
        int i;
        for (i = 1; i < CFGP2ItemsCount; i++)
        {
            DWORD state = ListView_GetItemState(HListView2, i, LVIS_STATEIMAGEMASK);
            if (state == INDEXTOSTATEIMAGEMASK(2))
                flags |= CFGP2Flags[i];
        }
        Config.Items[index].Flags = flags;
        Dirty = TRUE;
    }
}

void CCfgPageView::EnableControls()
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    BOOL enable = TRUE;
    if (index == -1 || !CfgViewHasColumns(index) || strlen(Config.Items[index].Name) == 0)
        enable = FALSE;

    int index2 = ListView_GetNextItem(HListView2, -1, LVNI_SELECTED);
    BOOL supportFixedWidth = (index2 != -1 && enable);
    // feature 454 (review 8): a tree's Name column is always elastic and Smart Mode is off in a tree -
    // the controls that would not act are disabled (the column list stays)
    BOOL treeView = index == 0;
    if (treeView && index2 == 0)
        supportFixedWidth = FALSE;
    BOOL enableSmart = enable && !treeView;

    EnableWindow(HListView2, enable);
    CTransferInfo ti(HWindow, ttDataToWindow);
    int tmp = 0;
    if (!supportFixedWidth)
    {
        // review 9: emptying the fields is display only - their EN_CHANGE must not store 0 widths (the
        // Name column of Tree is selected here, a column the handler would write into)
        BOOL disabled = DisableNotification;
        DisableNotification = TRUE;
        ti.CheckBox(IDC_VIEW_LEFT_FIXED, tmp);
        ti.CheckBox(IDC_VIEW_RIGHT_FIXED, tmp);
        char buff[] = "";
        ti.EditLine(IDC_VIEW_LEFT_WIDTH, buff, 1);
        ti.EditLine(IDC_VIEW_RIGHT_WIDTH, buff, 1);
        DisableNotification = disabled;
    }
    if (!enableSmart)
    {
        ti.CheckBox(IDC_VIEW_LEFT_SMARTMODE, tmp);
        ti.CheckBox(IDC_VIEW_RIGHT_SMARTMODE, tmp);
    }
    BOOL enableLeftEdit = supportFixedWidth && IsDlgButtonChecked(HWindow, IDC_VIEW_LEFT_FIXED) == BST_CHECKED;
    BOOL enableRightEdit = supportFixedWidth && IsDlgButtonChecked(HWindow, IDC_VIEW_RIGHT_FIXED) == BST_CHECKED;

    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_TEXT4), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_TEXT6), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_LEFT_FIXED), supportFixedWidth);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_RIGHT_FIXED), supportFixedWidth);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_LEFT_WIDTH), enableLeftEdit);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_RIGHT_WIDTH), enableRightEdit);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_TEXT2), supportFixedWidth);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_TEXT5), supportFixedWidth);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_TEXT7), enableSmart);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_LEFT_SMARTMODE), enableSmart);
    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_RIGHT_SMARTMODE), enableSmart);
}

DWORD
CCfgPageView::GetEnabledFunctions()
{
    DWORD mask = 0;
    if (!LabelEdit)
    {
        int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
        if (index > 6)
        {
            mask |= TLBHDRMASK_MODIFY;
            if (lstrlen(Config.Items[index].Name) > 0)
            {
                mask |= TLBHDRMASK_DELETE;
                if (index > 7)
                    mask |= TLBHDRMASK_UP;
                if (index < VIEW_TEMPLATES_COUNT - 1)
                    mask |= TLBHDRMASK_DOWN;
            }
        }
    }
    return mask;
}

void CCfgPageView::EnableHeader()
{
    Header->EnableToolbar(GetEnabledFunctions());
}

void CCfgPageView::OnModify()
{
    if ((GetEnabledFunctions() & TLBHDRMASK_MODIFY) == 0)
        return;
    Dirty = TRUE;
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    if (index != -1)
        PostMessage(HListView, LVM_EDITLABEL, index, 0);
}

void CCfgPageView::OnDelete()
{
    if ((GetEnabledFunctions() & TLBHDRMASK_DELETE) == 0)
        return;
    Dirty = TRUE;
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    if (index != -1)
    {
        Config.Items[index].Name[0] = 0;
        char buff[] = "";
        SalListViewSetItemTextU8(HListView, index, 0, buff);
        LoadControls();
    }
    EnableHeader();
}

void CCfgPageView::OnMove(BOOL up)
{
    CALL_STACK_MESSAGE2("CCfgPageView::OnMove(%d)", up);
    DWORD mask = GetEnabledFunctions();
    if (up && (mask & TLBHDRMASK_UP) == 0 ||
        !up && (mask & TLBHDRMASK_DOWN) == 0)
        return;
    Dirty = TRUE;
    DisableNotification = TRUE;
    int index1 = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    int index2 = index1;
    if (index1 == -1)
        return;
    if (up && index1 > 0)
        index2 = index1 - 1;
    if (!up && index1 < VIEW_TEMPLATES_COUNT - 1)
        index2 = index1 + 1;
    if (index2 != index1)
    {
        SalListViewSetItemTextU8(HListView, index1, 0, Config.Items[index2].Name); // names are UTF-8 (feature 010)
        SalListViewSetItemTextU8(HListView, index2, 0, Config.Items[index1].Name);
        DWORD state1 = ListView_GetItemState(HListView, index1, LVIS_STATEIMAGEMASK);
        DWORD state2 = ListView_GetItemState(HListView, index2, LVIS_STATEIMAGEMASK);
        ListView_SetItemState(HListView, index1, state2, LVIS_STATEIMAGEMASK);
        state1 |= LVIS_FOCUSED | LVIS_SELECTED;
        ListView_SetItemState(HListView, index2, state1, LVIS_STATEIMAGEMASK | LVIS_FOCUSED | LVIS_SELECTED);
        Config.SwapItems(index1, index2);
        LoadControls();
    }
    DisableNotification = FALSE;
    EnableHeader();
}

INT_PTR
CCfgPageView::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CCfgPageView::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        CMyListView* listView = new CMyListView(HWindow, IDC_VIEW_LIST);
        HListView = listView->HWindow;
        HListView2 = GetDlgItem(HWindow, IDC_VIEW_LIST2);
        Header = new CToolbarHeader(HWindow, IDC_VIEWLIST_HEADER, HListView,
                                    TLBHDRMASK_MODIFY | TLBHDRMASK_DELETE |
                                        TLBHDRMASK_UP | TLBHDRMASK_DOWN);
        if (Header == NULL)
            TRACE_E(LOW_MEMORY);

        Header2 = new CToolbarHeader(HWindow, IDC_VIEWLIST_HEADER2, HListView2, 0);
        if (Header2 == NULL)
            TRACE_E(LOW_MEMORY);

        DWORD exFlags = LVS_EX_FULLROWSELECT /*| LVS_EX_CHECKBOXES*/;
        DWORD origFlags = ListView_GetExtendedListViewStyle(HListView);
        ListView_SetExtendedListViewStyle(HListView, origFlags | exFlags); // 4.71

        exFlags = LVS_EX_FULLROWSELECT | LVS_EX_CHECKBOXES;
        origFlags = ListView_GetExtendedListViewStyle(HListView2);
        ListView_SetExtendedListViewStyle(HListView2, origFlags | exFlags); // 4.71

        // determine the list view size
        RECT r;
        GetClientRect(HListView, &r);

        // fill the list view with Name, Mode and HotKey columns
        LVCOLUMN lvc;
        lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
        lvc.pszText = LoadStrU8(IDS_HOTPATH_NAME);
        lvc.cx = 1; // dummy
        lvc.fmt = LVCFMT_LEFT;
        lvc.iSubItem = 0;
        SalListViewInsertColumnU8(HListView, 0, &lvc);

        lvc.mask |= LVCF_SUBITEM;
        lvc.pszText = LoadStrU8(IDS_VIEW_MODE);
        lvc.iSubItem = 1;
        SalListViewInsertColumnU8(HListView, 1, &lvc);
        ListView_SetColumnWidth(HListView, 1, LVSCW_AUTOSIZE_USEHEADER);

        lvc.mask |= LVCF_SUBITEM;
        lvc.pszText = LoadStrU8(IDS_HOTPATH_HOTKEY);
        lvc.iSubItem = 2;
        SalListViewInsertColumnU8(HListView, 2, &lvc);
        ListView_SetColumnWidth(HListView, 2, LVSCW_AUTOSIZE_USEHEADER);

        // insert the Name column into the list view with columns
        GetClientRect(HListView2, &r);
        lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
        lvc.pszText = LoadStrU8(IDS_COLUMN_NAME);
        lvc.fmt = LVCFMT_LEFT;
        lvc.iSubItem = 0;
        SalListViewInsertColumnU8(HListView2, 0, &lvc);

        // dialog elements should stretch with the dialog size, set split controls
        ElasticVerticalLayout(2, IDC_VIEW_LIST, IDC_VIEW_LIST2);

        break;
    }

    case WM_SYSCOLORCHANGE:
    {
        ListView_SetBkColor(HListView, ThemeSysColor(COLOR_WINDOW));
        ListView_SetBkColor(HListView2, ThemeSysColor(COLOR_WINDOW));
        break;
    }

    case WM_USER_CHAR:
    {
        int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
        if (wParam != ' ' && !LabelEdit)
        {
            ListView_EditLabel(HListView, index);
            HWND hEdit = ListView_GetEditControl(HListView);
            SendMessage(hEdit, WM_CHAR, wParam, 0);
        }
        return 0;
    }

    case WM_NOTIFY:
    {
        if (DisableNotification)
            break;

        if (wParam == IDC_VIEW_LIST2)
        {
            LPNMHDR nmh = (LPNMHDR)lParam;
            switch (nmh->code)
            {
            case NM_DBLCLK:
            {
                LVHITTESTINFO ht;
                DWORD pos = GetMessagePos();
                ht.pt.x = GET_X_LPARAM(pos);
                ht.pt.y = GET_Y_LPARAM(pos);
                ScreenToClient(HListView2, &ht.pt);
                ListView_HitTest(HListView2, &ht);
                int index = ListView_GetNextItem(HListView2, -1, LVNI_SELECTED);
                if (index != -1 && ht.iItem == index && ht.flags != LVHT_ONITEMICON)
                {
                    UINT state = ListView_GetItemState(HListView2, index, LVIS_STATEIMAGEMASK);
                    if (state == INDEXTOSTATEIMAGEMASK(2))
                        state = INDEXTOSTATEIMAGEMASK(1);
                    else
                        state = INDEXTOSTATEIMAGEMASK(2);
                    ListView_SetItemState(HListView2, index, state, LVIS_STATEIMAGEMASK);
                }
                break;
            }

            case LVN_ITEMCHANGING:
            {
                LPNMLISTVIEW nmhi = (LPNMLISTVIEW)nmh;
                // disagree :-) beep when attempting to hide the Name column
                if (nmhi->iItem == 0 && (nmhi->uOldState & 0xF000) != (nmhi->uNewState & 0xF000))
                {
                    MessageBeep(MB_ICONASTERISK);
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                }
                else
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);

                return TRUE;
            }

            case LVN_ITEMCHANGED:
            {
                LPNMLISTVIEW nmhi = (LPNMLISTVIEW)nmh;
                if ((nmhi->uOldState & 0xF000) != (nmhi->uNewState & 0xF000))
                {
                    StoreControls(); // save data when the checkbox is clicked
                    EnableControls();
                }
                else if (!(nmhi->uOldState & LVIS_SELECTED) && nmhi->uNewState & LVIS_SELECTED)
                    LoadControls(); // on column change, load new data to the list and edit line
                break;
            }
            }
            break;
        }

        if (wParam == IDC_VIEW_LIST)
        {
            LPNMHDR nmh = (LPNMHDR)lParam;
            switch (nmh->code)
            {
            case LVN_KEYDOWN:
            {
                LPNMLVKEYDOWN nmhk = (LPNMLVKEYDOWN)nmh;
                int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
                if (nmhk->wVKey == VK_F2)
                {
                    OnModify();
                }
                if (nmhk->wVKey == VK_DELETE)
                {
                    OnDelete();
                }
                if ((GetKeyState(VK_MENU) & 0x8000) &&
                    (nmhk->wVKey == VK_UP || nmhk->wVKey == VK_DOWN))
                {
                    OnMove(nmhk->wVKey == VK_UP);
                }
                if (!LabelEdit && nmhk->wVKey == VK_INSERT)
                    ListView_EditLabel(HListView, index);
                break;
            }

            case LVN_ITEMCHANGED:
            {
                LPNMLISTVIEW nmhi = (LPNMLISTVIEW)nmh;
                if (!(nmhi->uOldState & LVIS_SELECTED) && nmhi->uNewState & LVIS_SELECTED)
                {
                    LoadControls();
                }

                //            if (nmhi->uOldState & 0x2000 && nmhi->uNewState & 0x1000 ||
                //                nmhi->uOldState & 0x1000 && nmhi->uNewState  & 0x2000)
                //            {
                //              BOOL checked = nmhi->uNewState & 0x2000;
                //              Config->SetVisible(nmhi->iItem, checked);
                //            }

                EnableHeader();
                break;
            }

            case LVN_BEGINLABELEDIT:
            {
                if (GetEnabledFunctions() & TLBHDRMASK_MODIFY)
                {
                    LabelEdit = TRUE;
                    EnableHeader();
                    // the in-place label edit is created after the dialog's
                    // theming pass (feature 049, defect A4)
                    ThemeApplyToWindowTree(ListView_GetEditControl(HListView));
                }
                else
                {
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                    return TRUE;
                }
                break;
            }

            case LVN_ENDLABELEDIT:
            {
                NMLVDISPINFO* nmhd = (NMLVDISPINFO*)nmh;
                LabelEdit = FALSE;
                EnableHeader();
                if (nmhd->item.pszText != NULL)
                {
                    char nameBuf[VIEW_NAME_MAX];
                    char* nameAlloc = NULL;
                    char* name = nameBuf;
                    // feature 010: the A notification delivers ACP-mangled text;
                    // read the label-edit control wide and convert to UTF-8;
                    // feature 291: read whole - a name that does not fit is refused
                    // (it used to be stored cut)
                    HWND hEdit = ListView_GetEditControl(HListView);
                    if (hEdit != NULL)
                    {
                        nameAlloc = SalGetWindowTextU8Alloc(hEdit);
                        if (nameAlloc == NULL)
                        {
                            TRACE_E(LOW_MEMORY);
                            break;
                        }
                        name = nameAlloc;
                    }
                    else
                        lstrcpyn(nameBuf, nmhd->item.pszText, VIEW_NAME_MAX);
                    Config.CleanName(name);
                    if ((int)strlen(name) >= VIEW_NAME_MAX)
                    {
                        free(nameAlloc);
                        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE),
                                      MB_OK | MB_ICONEXCLAMATION);
                        break; // nothing stored, the row keeps its name
                    }
                    int index = nmhd->item.iItem;
                    if (lstrlen(Config.Items[index].Name) == 0)
                        Config.Items[index].Flags = 0;
                    lstrcpy(Config.Items[index].Name, name);
                    LoadControls();
                    SalListViewSetItemTextU8(HListView, index, 0, name);
                    free(nameAlloc);
                    Dirty = TRUE;
                    break;
                }
                break;
            }
            }
        }
        break;
    }

    case WM_COMMAND:
    {
        if (!DisableNotification && HIWORD(wParam) == BN_CLICKED)
        {
            if (LOWORD(wParam) == IDC_VIEW_LEFT_FIXED || LOWORD(wParam) == IDC_VIEW_RIGHT_FIXED ||
                LOWORD(wParam) == IDC_VIEW_LEFT_SMARTMODE || LOWORD(wParam) == IDC_VIEW_RIGHT_SMARTMODE)
            {
                int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
                int index2 = ListView_GetNextItem(HListView2, -1, LVNI_SELECTED);
                if (CfgViewHasColumns(index) && index2 != -1) // feature 454: Tree too
                {
                    BOOL checked = IsDlgButtonChecked(HWindow, LOWORD(wParam)) == BST_CHECKED;
                    switch (LOWORD(wParam))
                    {
                    case IDC_VIEW_LEFT_FIXED:
                        Config.Items[index].Columns[index2].LeftFixedWidth = checked ? 1 : 0;
                        break;
                    case IDC_VIEW_RIGHT_FIXED:
                        Config.Items[index].Columns[index2].RightFixedWidth = checked ? 1 : 0;
                        break;
                    case IDC_VIEW_LEFT_SMARTMODE:
                        Config.Items[index].LeftSmartMode = checked;
                        break;
                    case IDC_VIEW_RIGHT_SMARTMODE:
                        Config.Items[index].RightSmartMode = checked;
                        break;
                    }
                    Dirty = TRUE;
                }
                EnableControls();
            }
            break;
        }

        if (!DisableNotification && HIWORD(wParam) == EN_CHANGE)
        {
            if (LOWORD(wParam) == IDC_VIEW_LEFT_WIDTH || LOWORD(wParam) == IDC_VIEW_RIGHT_WIDTH)
            {
                int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
                int index2 = ListView_GetNextItem(HListView2, -1, LVNI_SELECTED);
                if (CfgViewHasColumns(index) && index2 != -1) // feature 454: Tree too
                {
                    CTransferInfo ti(HWindow, ttDataFromWindow);
                    int tmp;
                    if (LOWORD(wParam) == IDC_VIEW_LEFT_WIDTH)
                    {
                        ti.EditLine(IDC_VIEW_LEFT_WIDTH, tmp);
                        Config.Items[index].Columns[index2].LeftWidth = tmp;
                    }
                    else
                    {
                        ti.EditLine(IDC_VIEW_RIGHT_WIDTH, tmp);
                        Config.Items[index].Columns[index2].RightWidth = tmp;
                    }
                    Dirty = TRUE;
                }
            }
            break;
        }

        if (LOWORD(wParam) == IDC_VIEWLIST_HEADER)
        {
            if (GetFocus() != HListView)
                SetFocus(HListView);
            switch (HIWORD(wParam))
            {
            case TLBHDR_MODIFY:
                OnModify();
                break;
            case TLBHDR_DELETE:
                OnDelete();
                break;
            case TLBHDR_UP:
                OnMove(TRUE);
                break;
            case TLBHDR_DOWN:
                OnMove(FALSE);
                break;
            }
        }
        break;
    }
    }

    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageViewer
//

CCfgPageViewer::CCfgPageViewer()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_VIEWER, IDD_CFGPAGE_VIEWER, PSP_USETITLE, NULL)
{
    HFont = NULL;
    LocalUseCustomViewerFont = UseCustomViewerFont;
    memcpy(&LocalViewerLogFont, &ViewerLogFont, sizeof(LocalViewerLogFont));
    NormalText = NULL;
    SelectedText = NULL;
}

CCfgPageViewer::~CCfgPageViewer()
{
    if (HFont != NULL)
        HANDLES(DeleteObject(HFont));
}

void CCfgPageViewer::Validate(CTransferInfo& ti)
{
    int dummy;
    ti.EditLine(IDC_TABSIZE, dummy);
    if (dummy <= 0 || dummy > 30)
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_BADTABSIZE), LoadStrU8(IDS_ERRORTITLE),
                      MB_OK | MB_ICONEXCLAMATION);
        ti.ErrorOn(IDC_TABSIZE);
    }

    char buf[MAX_PATH];
    if (ti.IsGood())
    {
        // feature 291: masks whose UTF-8 form does not fit are refused, never stored cut
        if (!DlgItemTextFitsU8(HWindow, IDC_VIEW_INTEXT, &ti, MAX_PATH))
            return;
        lstrcpyn(buf, Configuration.TextModeMasks.GetMasksString(), MAX_PATH); // backup of TextModeMasks
        // provide MasksString, there is range checking, nothing serious
        ti.EditLine(IDC_VIEW_INTEXT, Configuration.TextModeMasks.GetWritableMasksString(), MAX_PATH);
        int errorPos;
        if (!Configuration.TextModeMasks.PrepareMasks(errorPos))
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_INCORRECTSYNTAX), LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
            SetFocus(GetDlgItem(HWindow, IDC_VIEW_INTEXT));
            SendMessage(GetDlgItem(HWindow, IDC_VIEW_INTEXT), EM_SETSEL, errorPos, errorPos + 1);
            ti.ErrorOn(IDC_VIEW_INTEXT);
        }
        Configuration.TextModeMasks.SetMasksString(buf); // TextModeMasks restoration
        Configuration.TextModeMasks.PrepareMasks(errorPos);
    }

    if (ti.IsGood())
    {
        if (!DlgItemTextFitsU8(HWindow, IDC_VIEW_INHEX, &ti, MAX_PATH)) // feature 291: as the text masks
            return;
        lstrcpyn(buf, Configuration.HexModeMasks.GetMasksString(), MAX_PATH); // backup of HexModeMasks
        // provide MasksString, there is range checking, nothing serious
        ti.EditLine(IDC_VIEW_INHEX, (char*)Configuration.HexModeMasks.GetWritableMasksString(), MAX_PATH);
        int errorPos;
        if (!Configuration.HexModeMasks.PrepareMasks(errorPos))
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_INCORRECTSYNTAX), LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
            SetFocus(GetDlgItem(HWindow, IDC_VIEW_INHEX));
            SendMessage(GetDlgItem(HWindow, IDC_VIEW_INHEX), EM_SETSEL, errorPos, errorPos + 1);
            ti.ErrorOn(IDC_VIEW_INHEX);
        }
        Configuration.HexModeMasks.SetMasksString(buf); // HexModeMasks restoration
        Configuration.HexModeMasks.PrepareMasks(errorPos);
    }
}

void CCfgPageViewer::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageViewer::Transfer()");
    if (ti.Type == ttDataToWindow)
        LoadControls();
    ti.CheckBox(IDC_COPYFINDTEXT, Configuration.CopyFindText);
    ti.CheckBox(IDC_CRLFEOL, Configuration.EOL_CRLF);
    ti.CheckBox(IDC_CREOL, Configuration.EOL_CR);
    ti.CheckBox(IDC_LFEOL, Configuration.EOL_LF);
    ti.CheckBox(IDC_NULLEOL, Configuration.EOL_NULL);
    ti.EditLine(IDC_TABSIZE, Configuration.TabSize);
    ti.RadioButton(IDC_SAVEONCLOSE, 1, Configuration.SavePosition);
    ti.RadioButton(IDC_SETBYMAINWINDOW, 0, Configuration.SavePosition);
    if (Configuration.SavePosition)
        Configuration.WindowPlacement.length = 0;

    // provide MasksString, there is range checking, nothing serious
    ti.EditLine(IDC_VIEW_INHEX, (char*)Configuration.HexModeMasks.GetWritableMasksString(), MAX_PATH);
    // provide MasksString, there is range checking, nothing serious
    ti.EditLine(IDC_VIEW_INTEXT, (char*)Configuration.TextModeMasks.GetWritableMasksString(), MAX_PATH);
    int errPos;
    Configuration.TextModeMasks.PrepareMasks(errPos);
    Configuration.HexModeMasks.PrepareMasks(errPos);

    if (ti.Type == ttDataToWindow)
    {
        int i;
        for (i = 0; i < NUMBER_OF_VIEWERCOLORS; i++)
            TmpColors[i] = ViewerColors[i];
        NormalText->SetColor(GetCOLORREF(TmpColors[VIEWER_FG_NORMAL]), GetCOLORREF(TmpColors[VIEWER_BK_NORMAL]));
        SelectedText->SetColor(GetCOLORREF(TmpColors[VIEWER_FG_SELECTED]), GetCOLORREF(TmpColors[VIEWER_BK_SELECTED]));
    }
    else
    {
        UseCustomViewerFont = LocalUseCustomViewerFont;
        if (memcmp(&ViewerLogFont, &LocalViewerLogFont, sizeof(LocalViewerLogFont)) != 0)
        {
            HANDLES(EnterCriticalSection(&ViewerFontMeasureCS));
            memcpy(&ViewerLogFont, &LocalViewerLogFont, sizeof(LocalViewerLogFont));
            HANDLES(LeaveCriticalSection(&ViewerFontMeasureCS));
        }
        BOOL colorChanged = FALSE;
        int i;
        for (i = 0; i < NUMBER_OF_VIEWERCOLORS; i++)
        {
            if (ViewerColors[i] != TmpColors[i])
            {
                ViewerColors[i] = TmpColors[i];
                colorChanged = TRUE;
            }
        }
        UpdateViewerColors(ViewerColors);

        // broadcast this change to the plug-ins as well
        if (colorChanged)
            Plugins.Event(PLUGINEVENT_COLORSCHANGED, 0);

        // after closing the dialog BroadcastConfigChanged will be called
    }
}

void CCfgPageViewer::LoadControls()
{
    CALL_STACK_MESSAGE1("CCfgPageViewer::LoadControls()");

    LOGFONT logFont;
    if (LocalUseCustomViewerFont)
        logFont = LocalViewerLogFont;
    else
        GetDefaultViewerLogFont(&logFont);
    // feature 536: the user's font is in pixels of SalDpiBase() (ChooseFont gives them), the default one
    // is for this window
    int fontDpi = LocalUseCustomViewerFont ? SalDpiBase() : GetSystemDPI();

    HWND hEdit = GetDlgItem(HWindow, IDE_VIEWERFONT);
    int origHeight = logFont.lfHeight;
    logFont.lfHeight = GetWindowFontHeight(hEdit); // use the edit line font size for font presentation
    if (HFont != NULL)
        HANDLES(DeleteObject(HFont));
    HFont = HANDLES(CreateFontIndirect(&logFont));
    SendMessage(hEdit, WM_SETFONT, (WPARAM)HFont, MAKELPARAM(TRUE, 0));
    char buf[3 * LF_FACESIZE + 600];
    char* faceName = SalLegacyToU8Alloc(LocalViewerLogFont.lfFaceName); // feature 546: LOGFONTA keeps it in the code page
    _snprintf_s(buf, _TRUNCATE, LoadStrU8(IDS_FONTDESCRIPTION),
                MulDiv(-origHeight, 72, fontDpi),
                faceName != NULL ? faceName : "",
                LoadStrU8(LocalUseCustomViewerFont ? IDS_FONTDESCRIPTION_CST : IDS_FONTDESCRIPTION_DEF));
    free(faceName);
    SalSetWindowTextU8(hEdit, buf);
}

INT_PTR
CCfgPageViewer::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CCfgPageViewer::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        new CButton(HWindow, IDB_VIEWERFONT, BTF_RIGHTARROW);

        NormalText = new CColorArrowButton(HWindow, IDC_IV_NORMAL_TEXT, TRUE);
        SelectedText = new CColorArrowButton(HWindow, IDC_IV_SELECTED_TEXT, TRUE);

        CHyperLink* hl = new CHyperLink(HWindow, IDC_FILEMASK_HINT, STF_DOTUNDERLINE);
        if (hl != NULL)
            hl->SetActionShowHint(LoadStrU8(IDS_MASKS_HINT));

        break;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED)
        {
            switch (LOWORD(wParam))
            {
            case IDB_VIEWERFONT:
            {
                /* used by the export_mnu.py script that generates salmenu.mnu for the Translator
    keep synchronized with the InsertMenu() call below...
MENU_TEMPLATE_ITEM CfgPageViewerMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_USEDEFAULTFONT
  {MNTT_IT, IDS_USECUSTOMFONT
  {MNTT_PE, 0
};
*/
                HMENU hMenu = CreatePopupMenu();
                BOOL cstFont = LocalUseCustomViewerFont;
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, cstFont ? 0 : MF_CHECKED | MF_BYCOMMAND | MF_STRING, 1, LoadStrU8(IDS_USEDEFAULTFONT));
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, cstFont ? MF_CHECKED : 0 | MF_BYCOMMAND | MF_STRING, 2, LoadStrU8(IDS_USECUSTOMFONT));

                TPMPARAMS tpmPar;
                tpmPar.cbSize = sizeof(tpmPar);
                GetWindowRect((HWND)lParam, &tpmPar.rcExclude);
                DWORD cmd = TrackPopupMenuEx(hMenu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_RIGHTBUTTON, tpmPar.rcExclude.right, tpmPar.rcExclude.top,
                                             HWindow, &tpmPar);
                if (cmd == 1)
                {
                    // default font
                    LocalUseCustomViewerFont = FALSE;
                    LoadControls();
                }
                if (cmd == 2)
                {
                    // custom font
                    CHOOSEFONT cf;
                    LOGFONT logFont = LocalViewerLogFont;
                    memset(&cf, 0, sizeof(CHOOSEFONT));
                    cf.lStructSize = sizeof(CHOOSEFONT);
                    cf.hwndOwner = HWindow;
                    cf.hDC = NULL;
                    cf.lpLogFont = &logFont;
                    cf.iPointSize = 10;
                    cf.Flags = CF_NOVERTFONTS | CF_FIXEDPITCHONLY | CF_SCREENFONTS |
                               CF_INITTOLOGFONTSTRUCT;
                    if (ChooseFont(&cf) != 0)
                    {
                        LocalViewerLogFont = logFont;
                        LocalUseCustomViewerFont = TRUE;
                        LoadControls();
                    }
                }
                return 0;
            }

            case IDC_IV_NORMAL_TEXT:
            case IDC_IV_SELECTED_TEXT:
            {
                CColorArrowButton* button = (CColorArrowButton*)WindowsManager.GetWindowPtr((HWND)lParam);
                if (button != NULL)
                {
                    /* used by the export_mnu.py script that generates salmenu.mnu for the Translator
    keep synchronized with the InsertMenu() call below...
MENU_TEMPLATE_ITEM CfgPageViewerMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_SETCOLOR_CUSTOM_FG
  {MNTT_IT, IDS_SETCOLOR_SYSTEM_FG
  {MNTT_IT, IDS_SETCOLOR_CUSTOM_BK
  {MNTT_IT, IDS_SETCOLOR_SYSTEM_BK
  {MNTT_PE, 0
};
*/
                    HMENU hMenu = CreatePopupMenu();
                    BOOL normal = button == NormalText;
                    BOOL checkedDefaultFg = GetFValue(TmpColors[normal ? VIEWER_FG_NORMAL : VIEWER_FG_SELECTED]) & SCF_DEFAULT;
                    BOOL checkedDefaultBk = GetFValue(TmpColors[normal ? VIEWER_BK_NORMAL : VIEWER_BK_SELECTED]) & SCF_DEFAULT;
                    SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultFg ? 0 : MF_CHECKED | MF_BYCOMMAND | MF_STRING, 1, LoadStrU8(IDS_SETCOLOR_CUSTOM_FG));
                    SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultFg ? MF_CHECKED : 0 | MF_BYCOMMAND | MF_STRING, 2, LoadStrU8(IDS_SETCOLOR_SYSTEM_FG));
                    SalInsertMenuU8(hMenu, 0xFFFFFFFF, MF_BYCOMMAND | MF_SEPARATOR, 0, NULL);
                    SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultBk ? 0 : MF_CHECKED | MF_BYCOMMAND | MF_STRING, 3, LoadStrU8(IDS_SETCOLOR_CUSTOM_BK));
                    SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultBk ? MF_CHECKED : 0 | MF_BYCOMMAND | MF_STRING, 4, LoadStrU8(IDS_SETCOLOR_SYSTEM_BK));

                    //            int i;
                    //            for (i = 0; i < 4; i++)
                    //              SetMenuItemBitmaps(hMenu, i + 1, MF_BYCOMMAND, NULL, HMenuCheckDot);

                    TPMPARAMS tpmPar;
                    tpmPar.cbSize = sizeof(tpmPar);
                    GetWindowRect(button->HWindow, &tpmPar.rcExclude);
                    DWORD cmd = TrackPopupMenuEx(hMenu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_RIGHTBUTTON, tpmPar.rcExclude.right, tpmPar.rcExclude.top,
                                                 HWindow, &tpmPar);
                    if (cmd != 0)
                    {
                        int colorIndex;
                        if (normal)
                            colorIndex = (cmd == 1 || cmd == 2) ? VIEWER_FG_NORMAL : VIEWER_BK_NORMAL;
                        else
                            colorIndex = (cmd == 1 || cmd == 2) ? VIEWER_FG_SELECTED : VIEWER_BK_SELECTED;
                        if (cmd == 1 || cmd == 3)
                        {
                            CHOOSECOLOR cc;
                            cc.lStructSize = sizeof(cc);
                            cc.hwndOwner = HWindow;
                            cc.lpCustColors = (LPDWORD)CustomColors;
                            if (cmd == 1)
                                cc.rgbResult = button->GetTextColor();
                            else
                                cc.rgbResult = button->GetBkgndColor();
                            cc.Flags = CC_RGBINIT | CC_FULLOPEN;
                            if (ChooseColor(&cc) == TRUE)
                            {
                                if (cmd == 1)
                                    button->SetTextColor(cc.rgbResult);
                                else
                                    button->SetBkgndColor(cc.rgbResult);

                                BYTE flags = GetFValue(TmpColors[colorIndex]);
                                flags &= ~SCF_DEFAULT;
                                TmpColors[colorIndex] = cc.rgbResult & 0x00ffffff | (((DWORD)flags) << 24);
                            }
                        }
                        else
                        {
                            BYTE flags = GetFValue(TmpColors[colorIndex]);
                            flags |= SCF_DEFAULT;
                            TmpColors[colorIndex] = TmpColors[colorIndex] & 0x00ffffff | (((DWORD)flags) << 24);

                            UpdateViewerColors(TmpColors);
                            button->SetColor(GetCOLORREF(TmpColors[normal ? VIEWER_FG_NORMAL : VIEWER_FG_SELECTED]),
                                             GetCOLORREF(TmpColors[normal ? VIEWER_BK_NORMAL : VIEWER_BK_SELECTED]));
                        }
                    }
                    DestroyMenu(hMenu);
                }
                return 0;
            }
            }
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}
//
// ****************************************************************************
// CCfgPageUserMenu
//
/*
void 
CSmallIconWindow::SetIcon(HICON hIcon)
{
  HIcon = hIcon;
  InvalidateRect(HWindow, NULL, TRUE);
  UpdateWindow(HWindow);
}

LRESULT 
CSmallIconWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  switch (uMsg)
  {
    case WM_PAINT:
    {
      PAINTSTRUCT ps;
      HDC hdc = HANDLES(BeginPaint(HWindow, &ps));

      RECT r;
      GetClientRect(HWindow, &r);

      FillRect(hdc, &r, HDialogBrush);

      if (IsWindowEnabled(HWindow))
        DrawIconEx(hdc, (r.right - 16) / 2, (r.bottom - 16) / 2,
                   HIcon, 0, 0, 0, NULL, DI_NORMAL);
      HANDLES(EndPaint(HWindow, &ps));
      return 0;
    }
  }
  return CWindow::WindowProc(uMsg, wParam, lParam);
}
*/

CCfgPageUserMenu::CCfgPageUserMenu(CUserMenuItems* userMenuItems)
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_USERMENU, IDD_CFGPAGE_USERMENU, PSP_USETITLE, NULL)
{
    SourceUserMenuItems = userMenuItems;
    UserMenuItems = new CUserMenuItems(10, 5);
    // feature 516 (review 4): a copy that failed for lack of memory leaves the page's list empty -
    // OK must never put that empty list in place of the user's menu (the exit save would store it)
    CopyFailed = !UserMenuItems->LoadUMI(*SourceUserMenuItems, FALSE);
    EditLB = NULL;
    //  SmallIcon = NULL;
    DisableNotification = FALSE;
}

CCfgPageUserMenu::~CCfgPageUserMenu()
{
    if (UserMenuItems != NULL)
        delete UserMenuItems;
}

void CCfgPageUserMenu::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageUserMenu::Validate()");
    int i;
    for (i = 0; i < UserMenuItems->Count; i++)
    {
        int errorPos1, errorPos2;
        CUserMenuItem* item = UserMenuItems->At(i);
        // feature 251: the item holds the whole typed text; what does not fit the buffers it is
        // loaded and run with is refused (every type: the configuration stores the fields of all);
        // feature 516: the command is a path - Windows' limit in UTF-16 units (SalUMItemTextFits)
        // feature 524: the arguments (the command line) and the initial folder likewise - they were
        // 32,772 and 260 bytes; the folder a command runs in is measured when it runs
        int tooLongID = !SalUMItemTextFits(item->UMCommand) ? IDE_COMMAND
                        : !SalUMItemTextFits(item->Arguments) ? IDE_ARGUMENTS
                        : !SalUMItemTextFits(item->InitDir)   ? IDE_INITDIR
                                                              : 0;
        if (tooLongID != 0)
        {
            EditLB->SetCurSel(i);
            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            ti.ErrorOn(tooLongID);
            return;
        }
        if (item->Type == umitItem)
        {
            if (!ValidateCommandFile(HWindow, item->UMCommand, errorPos1, errorPos2))
            {
                EditLB->SetCurSel(i);
                ti.ErrorOn(IDE_COMMAND);
                PostMessage(GetDlgItem(HWindow, IDE_COMMAND), EM_SETSEL,
                            errorPos1, errorPos2);
                return;
            }
            if (!ValidateUserMenuArguments(HWindow, item->Arguments, errorPos1, errorPos2, NULL))
            {
                EditLB->SetCurSel(i);
                ti.ErrorOn(IDE_ARGUMENTS);
                PostMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_SETSEL,
                            errorPos1, errorPos2);
                return;
            }
            if (!ValidateInitDir(HWindow, item->InitDir, errorPos1, errorPos2))
            {
                EditLB->SetCurSel(i);
                ti.ErrorOn(IDE_INITDIR);
                PostMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_SETSEL,
                            errorPos1, errorPos2);
                return;
            }
        }
    }
}

void CCfgPageUserMenu::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageUserMenu::Transfer()");
    if (ti.Type == ttDataToWindow)
    {
        int i;
        for (i = 0; i < UserMenuItems->Count; i++)
            EditLB->AddItem((INT_PTR)UserMenuItems->At(i));
        EditLB->SetCurSel(0);
        LoadControls();
        EnableButtons();
    }
    else
    {
        if (CopyFailed) // feature 516 (review 4): the page never held the whole menu
            TRACE_E("CCfgPageUserMenu: the page's copy of the user menu failed, the menu is kept as it was");
        else if (!SourceUserMenuItems->LoadUMI(*UserMenuItems, UserMenuIconBkgndReader.IsReadingIcons() ||
                                                                   UserMenuIconBkgndReader.HasSysColorsChanged())) // after a system color change copying icons is not enough, they must be reloaded (the dialog does not handle icon color changes, icons might appear "broken")
        {
            // feature 516 (review 4): the menu stays as it was - said, not silent
            SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
        }
    }
}

// pulls a child from the dialog and enables or disables it based on the 'enable' parameter;
// if 'enable' is FALSE and 'clear' is FALSE, it can also clear the edit line or the checkbox

void EnableDlgWindow(HWND hDialog, int resID, BOOL enable, BOOL clear = FALSE)
{
    HWND hChild = GetDlgItem(hDialog, resID);
    if (hChild == NULL)
    {
        TRACE_E("EnableDlgWindow: cannot find child window resID=" << resID);
        return;
    }
    EnableWindow(hChild, enable);
    if (!enable && clear)
    {
        char className[31];
        className[0] = 0;
        GetClassName(hChild, className, 30);
        if (StrICmp(className, "edit") == 0)
            SalSetWindowTextU8(hChild, "");
        else if (StrICmp(className, "button") == 0)
            SendMessage(hChild, BM_SETCHECK, BST_UNCHECKED, 0);
    }
}

void CCfgPageUserMenu::EnableButtons()
{
    BOOL oldDisableNotification = DisableNotification;
    DisableNotification = TRUE;

    BOOL validItem = TRUE;
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    if (itemID != -1)
    {
        CUserMenuItem* item = (CUserMenuItem*)itemID;
        if (item->Type == umitSubmenuEnd)
            validItem = FALSE;
    }
    if (itemID == -1)
        validItem = FALSE;

    BOOL separator = IsDlgButtonChecked(HWindow, IDC_UM_SEPARATOR);
    BOOL submenu = IsDlgButtonChecked(HWindow, IDC_UM_SUBMENU);

    EnableDlgWindow(HWindow, IDC_UM_SUBMENU, validItem & !separator, TRUE);
    EnableDlgWindow(HWindow, IDC_UM_SEPARATOR, validItem & !submenu, TRUE);

    EnableWindow(GetDlgItem(HWindow, IDB_UM_CHANGEICON), validItem & !separator & !submenu);
    /*
  EnableWindow(SmallIcon->HWindow, validItem & !separator & !submenu);
  InvalidateRect(SmallIcon->HWindow, NULL, TRUE);
  UpdateWindow(SmallIcon->HWindow);
*/
    EnableDlgWindow(HWindow, IDE_COMMAND, validItem & !separator & !submenu, TRUE);
    EnableDlgWindow(HWindow, IDE_ARGUMENTS, validItem & !separator & !submenu, TRUE);
    EnableDlgWindow(HWindow, IDE_INITDIR, validItem & !separator & !submenu, TRUE);

    EnableWindow(GetDlgItem(HWindow, IDB_BROWSECOMMAND), validItem & !separator & !submenu);
    EnableWindow(GetDlgItem(HWindow, IDB_BROWSEARGUMENTS), validItem & !separator & !submenu);
    EnableWindow(GetDlgItem(HWindow, IDB_BROWSEINITDIR), validItem & !separator & !submenu);

    EnableDlgWindow(HWindow, IDC_THROUGHSHELL, validItem & !separator & !submenu, TRUE);
    BOOL throughShell = IsDlgButtonChecked(HWindow, IDC_THROUGHSHELL);
    EnableDlgWindow(HWindow, IDC_OUTPUTWND,
                    validItem & throughShell & !separator & !submenu, TRUE);
    BOOL openShell = IsDlgButtonChecked(HWindow, IDC_OUTPUTWND);
    EnableDlgWindow(HWindow, IDC_CLOSESHELL,
                    validItem & throughShell & openShell & !separator & !submenu, TRUE);

    EnableWindow(GetDlgItem(HWindow, IDC_UM_TOOLBAR), validItem);
    DisableNotification = oldDisableNotification;
}

void CCfgPageUserMenu::LoadControls()
{
    CALL_STACK_MESSAGE1("CCfgPageUserMenu::LoadControls()");
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    BOOL empty = FALSE;
    if (itemID == -1)
        empty = TRUE;

    CUserMenuItem* item = NULL;
    if (!empty)
        item = (CUserMenuItem*)itemID;
    DisableNotification = TRUE;

    CheckDlgButton(HWindow, IDC_UM_SUBMENU, (!empty && (item->Type == umitSubmenuBegin)) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(HWindow, IDC_UM_SEPARATOR, (!empty && (item->Type == umitSeparator)) ? BST_CHECKED : BST_UNCHECKED);

    SendMessage(GetDlgItem(HWindow, IDE_COMMAND), EM_LIMITTEXT, SAL_MAX_PATH_W - 1, 0); // feature 516: a path as Windows counts it
    SendMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_LIMITTEXT, USRMNUARGS_MAXUNITS, 0); // feature 524: the command line
    SendMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_LIMITTEXT, SAL_MAX_PATH_W - 1, 0);    // feature 524: a path
    // feature 005: command/arguments/init-dir carry UTF-8 paths
    SalSetDlgItemTextU8(HWindow, IDE_COMMAND, empty ? "" : item->UMCommand);
    SalSetDlgItemTextU8(HWindow, IDE_ARGUMENTS, empty ? "" : item->Arguments);
    SendMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_SETSEL, 0, -1); // so that Browse overwrites the content
    SalSetDlgItemTextU8(HWindow, IDE_INITDIR, empty ? "" : item->InitDir);
    SendMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_SETSEL, 0, -1); // so that Browse overwrites the content

    //  SmallIcon->SetIcon(!empty ? item->HIcon : NULL);

    CheckDlgButton(HWindow, IDC_OUTPUTWND, (!empty && (item->UseWindow)) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(HWindow, IDC_THROUGHSHELL, (!empty && (item->ThroughShell)) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(HWindow, IDC_CLOSESHELL, (!empty && (item->CloseShell)) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(HWindow, IDC_UM_TOOLBAR, (!empty && (item->ShowInToolbar)) ? BST_CHECKED : BST_UNCHECKED);
    DisableNotification = FALSE;
}

void CCfgPageUserMenu::StoreControls()
{
    CALL_STACK_MESSAGE1("CCfgPageUserMenu::StoreControls()");
    int index;
    EditLB->GetCurSel(index);
    if (!DisableNotification && index >= 0 && index < EditLB->GetCount())
    {
        CUserMenuItem* item = UserMenuItems->At(index);

        // feature 005: read UTF-8 paths back from the Unicode controls; feature 251: whole - a
        // text that does not fit the buffers the item is loaded and run with is refused by
        // Validate, never stored cut
        char* command = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_COMMAND));
        char* arguments = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_ARGUMENTS));
        char* initdir = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_INITDIR));
        if (command != NULL && arguments != NULL && initdir != NULL)
            item->Set(item->ItemName, command, arguments, initdir, item->Icon);
        else
            TRACE_E(LOW_MEMORY);
        free(command);
        free(arguments);
        free(initdir);

        BOOL submenu = (IsDlgButtonChecked(HWindow, IDC_UM_SUBMENU) == BST_CHECKED);
        BOOL separator = (IsDlgButtonChecked(HWindow, IDC_UM_SEPARATOR) == BST_CHECKED);

        CUserMenuItemType type;
        if (submenu)
            type = umitSubmenuBegin;
        else if (separator)
            type = umitSeparator;
        else
            type = umitItem;
        if (item->Type != type)
        {
            item->SetType(type);
            item->GetIconHandle(NULL, FALSE);
            EditLB->RedrawFocusedItem();
        }

        item->UseWindow = (IsDlgButtonChecked(HWindow, IDC_OUTPUTWND) == BST_CHECKED);
        item->ThroughShell = (IsDlgButtonChecked(HWindow, IDC_THROUGHSHELL) == BST_CHECKED);
        item->CloseShell = (IsDlgButtonChecked(HWindow, IDC_CLOSESHELL) == BST_CHECKED);
        item->ShowInToolbar = (IsDlgButtonChecked(HWindow, IDC_UM_TOOLBAR) == BST_CHECKED);
    }
}

void CCfgPageUserMenu::DeleteSubmenuEnd(int index)
{
    int endIndex = UserMenuItems->GetSubmenuEndIndex(index);
    if (endIndex != -1)
    {
        // a closing item exists, delete it
        EditLB->DeleteItem(endIndex);
        UserMenuItems->Delete(endIndex);
    }
}

void CCfgPageUserMenu::RefreshGroupIconInUMItems()
{
    for (int i = 0; i < UserMenuItems->Count; i++)
    {
        CUserMenuItem* item = UserMenuItems->At(i);
        if (item->Type == umitSubmenuBegin)
            item->UMIcon = HGroupIcon;
    }
}

INT_PTR
CCfgPageUserMenu::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CCfgPageUserMenu::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        RefreshGroupIconInUMItems();                                                          // if colors changed before first visiting the User Menu page and we did not receive WM_SYSCOLORCHANGE, handle it here
        EditLB = new CEditListBox(HWindow, IDL_MENUITEMS, ELB_ENABLECOMMANDS | ELB_SHOWICON); // we need the enabler and icons
        if (EditLB == NULL)
            TRACE_E(LOW_MEMORY);
        ChangeToArrowButton(HWindow, IDB_BROWSECOMMAND);
        ChangeToArrowButton(HWindow, IDB_BROWSEARGUMENTS);
        ChangeToArrowButton(HWindow, IDB_BROWSEINITDIR);
        EditLB->MakeHeader(IDS_USHEADER);
        //      SmallIcon = new CSmallIconWindow(HWindow, IDC_UM_ICON);
        //      if (SmallIcon == NULL) TRACE_E(LOW_MEMORY);

        // dialog elements should stretch with the dialog size, set split controls
        ElasticVerticalLayout(1, IDL_MENUITEMS);

        break;
    }

    case WM_COMMAND:
    {
        if (DisableNotification)
            return 0;

        if (HIWORD(wParam) == BN_CLICKED)
        {
            if (LOWORD(wParam) == IDC_UM_SUBMENU)
            {
                int index;
                EditLB->GetCurSel(index);
                if (index >= 0 && index < EditLB->GetCount())
                {
                    BOOL submenu = IsDlgButtonChecked(HWindow, IDC_UM_SUBMENU) == BST_CHECKED;
                    if (submenu)
                    {
                        // user checked the Submenu checkbox; add a closing item
                        static char emptyBuffer[] = "";
                        CUserMenuItem* item = new CUserMenuItem(LoadStrU8(IDS_ENDUSERSUBMENU), emptyBuffer, emptyBuffer, emptyBuffer, emptyBuffer,
                                                                FALSE, FALSE, FALSE, FALSE, umitSubmenuEnd, NULL);
                        if (item == NULL)
                            return 0;
                        UserMenuItems->Insert(index + 1, item);
                        EditLB->InsertItem((INT_PTR)item, index + 1);

                        // the icon will change
                        //              EditLB->RedrawFocusedItem();
                    }
                    else
                    {
                        // user cleared the Submenu checkbox; remove the closing item
                        DeleteSubmenuEnd(index);
                    }
                }
            }

            EnableButtons();
            StoreControls();
        }

        if (HIWORD(wParam) == EN_CHANGE)
        {
            StoreControls();
            EnableButtons();
        }

        if (LOWORD(wParam) == IDL_MENUITEMS && HIWORD(wParam) == LBN_SELCHANGE)
        {
            EditLB->OnSelChanged();
            LoadControls();
            EnableButtons();
        }

        switch (LOWORD(wParam))
        {
        case IDB_BROWSECOMMAND:
        {
            const CExecuteItem* item;
            item = TrackExecuteMenu(HWindow, IDB_BROWSECOMMAND, IDE_COMMAND, FALSE,
                                    CommandExecutes, IDS_EXEFILTER);
            if (item != NULL)
            {
                // update icons
                int index;
                EditLB->GetCurSel(index);
                if (index >= 0 && index < EditLB->GetCount())
                {
                    CUserMenuItem* item2 = UserMenuItems->At(index);
                    item2->GetIconHandle(NULL, FALSE);
                    EditLB->RedrawFocusedItem();
                }
            }
            return 0;
        }

        case IDB_BROWSEARGUMENTS:
        {
            TrackExecuteMenu(HWindow, IDB_BROWSEARGUMENTS, IDE_ARGUMENTS, FALSE,
                             UserMenuArgsExecutes);
            return 0;
        }

        case IDB_BROWSEINITDIR:
        {
            TrackExecuteMenu(HWindow, IDB_BROWSEINITDIR, IDE_INITDIR, FALSE,
                             InitDirExecutes);
            return 0;
        }

        case IDB_UM_CHANGEICON:
        {
            // feature 524: the icon file whole (the configuration keeps it whole; it was MAX_PATH + 10
            // bytes and a longer stored value overran it); room for ",<index>" stays at the end
            CSalMaxPathBuffer fileNameBuf;
            if (fileNameBuf.Get() == NULL)
                return 0;
            char* fileName = fileNameBuf.Get();
            const int fileNameSize = fileNameBuf.Size() - 12;
            fileName[0] = 0;
            int resID = 0;

            int index;
            EditLB->GetCurSel(index);
            if (index >= 0 && index < EditLB->GetCount())
            {
                CUserMenuItem* item = UserMenuItems->At(index);
                if (item->Icon != NULL && item->Icon[0] != 0)
                {
                    // Icon is in the format "file name,resID"
                    // perform decomposition
                    char* iterator = item->Icon + strlen(item->Icon) - 1;
                    while (iterator > item->Icon && *iterator != ',')
                        iterator--;
                    if (iterator > item->Icon && *iterator == ',' && iterator - item->Icon < fileNameSize)
                    {
                        strncpy(fileName, item->Icon, iterator - item->Icon);
                        fileName[iterator - item->Icon] = 0;
                        iterator++;
                        resID = atoi(iterator);
                    }
                }
                BOOL error = FALSE;
                if (fileName[0] == 0 && item->UMCommand != NULL)
                {
                    // feature 516 (review 3): the command is a path of up to SAL_MAX_PATH_W - 1 units -
                    // expanded whole; one the icon dialog's file field cannot take (feature 524: fileNameSize)
                    // opens the dialog without a suggested file (it refused to open: "Expanded string is too large")
                    CSalMaxPathBuffer expanded;
                    if (expanded.Get() == NULL)
                        error = TRUE;
                    else if (!ExpandCommand(MainWindow->HWindow, item->UMCommand, expanded, expanded.Size(), FALSE))
                        error = TRUE;
                    else
                    {
                        while (strlen(expanded) > 2 && CutDoubleQuotesFromBothSides(expanded))
                            ;
                        if ((int)strlen(expanded) < fileNameSize)
                            strcpy(fileName, expanded);
                    }
                }

                if (!error)
                {
                    CChangeIconDialog dlg(HWindow, fileName, &resID, fileNameSize);
                    if (dlg.Execute() == IDOK)
                    {
                        sprintf(fileName + strlen(fileName), ",%d", resID);
                        item->Set(item->ItemName, item->UMCommand, item->Arguments, item->InitDir, fileName);
                        item->GetIconHandle(NULL, FALSE);
                        EditLB->RedrawFocusedItem();
                    }
                }
            }
            return 0;
        }
        }
        break;
    }

    case WM_SYSCOLORCHANGE:
    {
        RefreshGroupIconInUMItems();
        return 0;
    }

    case WM_NOTIFY:
    {
        /*
      LRESULT result;
      if (EditLB->OnWMNotify(lParam, result))
      {
        SetWindowLongPtr(HWindow, DWLP_MSGRESULT, result);
        return 0;
      }
*/
        NMHDR* nmhdr = (NMHDR*)lParam;
        switch (nmhdr->idFrom)
        {
        case IDL_MENUITEMS:
        {
            switch (nmhdr->code)
            {
            case EDTLBN_GETDISPINFO:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                if (dispInfo->ToDo == edtlbGetData)
                {
                    CUserMenuItem* item = (CUserMenuItem*)dispInfo->ItemID;
                    // feature 516: a name longer than the list's buffer (a file dropped onto the user menu
                    // bar) overran it with strcpy - shown cut at a whole letter, the edit opens empty (469)
                    dispInfo->Cut = !SalElbDisplayCopyU8(dispInfo->Buffer, dispInfo->BufferLen + 1, item->ItemName);
                    dispInfo->HIcon = item->UMIcon;
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);
                    return TRUE;
                }
                else
                {
                    CUserMenuItem* item;
                    if (dispInfo->ItemID == -1)
                    {
                        item = new CUserMenuItem();
                        if (item == NULL)
                        {
                            TRACE_E(LOW_MEMORY);
                            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                            return TRUE;
                        }
                        UserMenuItems->Add(item);
                        item->Set(dispInfo->Buffer, item->UMCommand, item->Arguments, item->InitDir, item->Icon);
                        EditLB->SetItemData((INT_PTR)item);
                    }
                    else
                    {
                        item = (CUserMenuItem*)dispInfo->ItemID;
                        item->Set(dispInfo->Buffer, item->UMCommand, item->Arguments, item->InitDir, item->Icon);
                    }

                    LoadControls();
                    EnableButtons();
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                    return TRUE;
                }
                break;
            }

            case EDTLBN_ENABLECOMMANDS:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                int index;
                EditLB->GetCurSel(index);
                dispInfo->Enable = TLBHDRMASK_NEW;
                if (index < 0 || index >= UserMenuItems->Count)
                {
                    dispInfo->Enable |= TLBHDRMASK_MODIFY;
                    return TRUE;
                }

                if (UserMenuItems->At(index)->Type != umitSubmenuEnd)
                    dispInfo->Enable |= TLBHDRMASK_DELETE | TLBHDRMASK_MODIFY;

                if (UserMenuItems->At(index)->Type == umitSubmenuBegin ||
                    UserMenuItems->At(index)->Type == umitSubmenuEnd)
                {
                    if (UserMenuItems->At(index)->Type == umitSubmenuBegin)
                    {
                        // umitSubmenuBegin - the start can always move up, down until its matching end hits the list end
                        dispInfo->Enable |= TLBHDRMASK_UP;
                        int endIndex = UserMenuItems->GetSubmenuEndIndex(index);
                        if (endIndex != -1 && endIndex + 1 < UserMenuItems->Count)
                        {
                            dispInfo->Enable |= TLBHDRMASK_DOWN;
                        }
                    }
                    else
                    {
                        // umitSubmenuEnd - do not allow the end to move over a different end or start
                        if (index > 0)
                        {
                            if (UserMenuItems->At(index - 1)->Type != umitSubmenuBegin &&
                                UserMenuItems->At(index - 1)->Type != umitSubmenuEnd)
                                dispInfo->Enable |= TLBHDRMASK_UP;
                        }
                        if (index >= 0 && index < UserMenuItems->Count - 1)
                        {
                            if (UserMenuItems->At(index + 1)->Type != umitSubmenuBegin &&
                                UserMenuItems->At(index + 1)->Type != umitSubmenuEnd)
                                dispInfo->Enable |= TLBHDRMASK_DOWN;
                        }
                    }
                }
                else
                {
                    // !umitSubmenuBegin && !umitSubmenuEnd
                    dispInfo->Enable |= TLBHDRMASK_UP | TLBHDRMASK_DOWN;
                }
                return TRUE;
            }
                /*
            case EDTLBN_MOVEITEM:
            {
              EDTLB_DISPINFO *dispInfo = (EDTLB_DISPINFO *)lParam;
              int index;
              EditLB->GetCurSel(index);

              CUserMenuItem *item = UserMenuItems->At(index);

              if (item->Type == umitSubmenuBegin)
              {
                int endIndex = UserMenuItems->GetSubmenuEndIndex(index);
                if (endIndex != -1)
                {
                  // found SubmenuEnd
                  BYTE buf[sizeof(CUserMenuItem)];
                  if (dispInfo->Up)
                  {
                    // move the whole block up
                    if (index > 0)
                    {
                      memcpy(buf, UserMenuItems->At(index - 1), sizeof(CUserMenuItem));
                      int i;
                      for (i = index; i <= endIndex; i++)
                        memcpy(UserMenuItems->At(i - 1), UserMenuItems->At(i), sizeof(CUserMenuItem));
                      memcpy(UserMenuItems->At(endIndex), buf, sizeof(CUserMenuItem));
                      EditLB->SetCurSel(index - 1);
                    }
                  }
                  else
                  {
                    // move the whole block down
                    if (endIndex > 0 && endIndex < EditLB->GetCount() - 1)
                    {
                      memcpy(buf, UserMenuItems->At(endIndex + 1), sizeof(CUserMenuItem));
                      int i;
                      for (i = endIndex; i >= index; i--)
                        memcpy(UserMenuItems->At(i + 1), UserMenuItems->At(i), sizeof(CUserMenuItem));
                      memcpy(UserMenuItems->At(index), buf, sizeof(CUserMenuItem));
                      EditLB->SetCurSel(index + 1);
                    }
                  }
                  InvalidateRect(EditLB->HWindow, NULL, FALSE);
                }

                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);  // disallow the change
                return TRUE;
              }
              else
              {
                int srcIndex = index;
                int dstIndex = index + (dispInfo->Up ? -1 : 1);

                BYTE buf[sizeof(CUserMenuItem)];
                memcpy(buf, UserMenuItems->At(srcIndex), sizeof(CUserMenuItem));
                memcpy(UserMenuItems->At(srcIndex), UserMenuItems->At(dstIndex), sizeof(CUserMenuItem));
                memcpy(UserMenuItems->At(dstIndex), buf, sizeof(CUserMenuItem));

                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);  // allow the change
                return TRUE;
              }
            }
*/
            case EDTLBN_MOVEITEM2:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                int index;
                EditLB->GetCurSel(index);
                int srcIndex = index;
                int dstIndex = dispInfo->NewIndex;

                CUserMenuItem* item = UserMenuItems->At(index);

                if (item->Type == umitSubmenuBegin)
                {
                    int endIndex = UserMenuItems->GetSubmenuEndIndex(index);
                    if (endIndex != -1)
                    {
                        // found SubmenuEnd
                        BYTE buf[sizeof(CUserMenuItem)];
                        if (srcIndex > dstIndex)
                        {
                            // move the whole block up
                            if (index > 0)
                            {
                                memcpy(buf, UserMenuItems->At(index - 1), sizeof(CUserMenuItem));
                                int i;
                                for (i = index; i <= endIndex; i++)
                                    memcpy(UserMenuItems->At(i - 1), UserMenuItems->At(i), sizeof(CUserMenuItem));
                                memcpy(UserMenuItems->At(endIndex), buf, sizeof(CUserMenuItem));
                                EditLB->SetCurSel(index - 1);
                            }
                        }
                        else
                        {
                            // move the whole block down
                            if (endIndex > 0 && endIndex < EditLB->GetCount() - 1)
                            {
                                memcpy(buf, UserMenuItems->At(endIndex + 1), sizeof(CUserMenuItem));
                                int i;
                                for (i = endIndex; i >= index; i--)
                                    memcpy(UserMenuItems->At(i + 1), UserMenuItems->At(i), sizeof(CUserMenuItem));
                                memcpy(UserMenuItems->At(index), buf, sizeof(CUserMenuItem));
                                EditLB->SetCurSel(index + 1);
                            }
                        }
                        InvalidateRect(EditLB->HWindow, NULL, FALSE);
                    }

                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE); // disallow the changes
                    return TRUE;
                }
                else
                {
                    dstIndex = index + (srcIndex > dstIndex ? -1 : 1);

                    BYTE buf[sizeof(CUserMenuItem)];
                    memcpy(buf, UserMenuItems->At(srcIndex), sizeof(CUserMenuItem));
                    memcpy(UserMenuItems->At(srcIndex), UserMenuItems->At(dstIndex), sizeof(CUserMenuItem));
                    memcpy(UserMenuItems->At(dstIndex), buf, sizeof(CUserMenuItem));

                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE); // allow the change
                    return TRUE;
                }
            }

            case EDTLBN_DELETEITEM:
            {
                int index;
                EditLB->GetCurSel(index);

                // when the user deletes a popup we must remove the closing item
                if (UserMenuItems->At(index)->Type == umitSubmenuBegin)
                    DeleteSubmenuEnd(index);

                UserMenuItems->Delete(index);
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE); // allow deletion
                return TRUE;
            }
            }
            break;
        }
        }
        break;
    }

    case WM_DRAWITEM:
    {
        int idCtrl = (int)wParam;
        if (idCtrl == IDL_MENUITEMS)
        {
            EditLB->OnDrawItem(lParam);
            return TRUE;
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageHotPath
//

CCfgPageHotPath::CCfgPageHotPath(BOOL editMode, int editIndex)
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_HOTPATH, IDD_CFGPAGE_HOTPATH, PSP_USETITLE, NULL)
{
    Dirty = FALSE;
    Header = NULL;
    HListView = NULL;
    DisableNotification = FALSE;
    EditMode = editMode;
    EditIndex = editIndex;
    if (editIndex < 0 || editIndex >= HOT_PATHS_COUNT)
    {
        EditMode = FALSE;
        EditIndex = 0;
    }
    LabelEdit = FALSE;
    Config = new CHotPathItems();
    if (Config == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
}

CCfgPageHotPath::~CCfgPageHotPath()
{
    if (Config != NULL)
        delete Config;
}

void CCfgPageHotPath::Validate(CTransferInfo& ti)
{
    if (Dirty)
    {
        HCURSOR hOldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
        int i;
        for (i = 0; i < HOT_PATHS_COUNT; i++)
        {
            int errorPos1, errorPos2;
            // feature 251: the slot holds the whole typed text; a path or name that does not fit
            // the buffers it is loaded and used with is refused, never stored cut
            int tooLongID = Config->GetPathLen(i) >= HOTPATHITEM_MAXPATH ? IDC_HOTPATH_PATH
                            : Config->GetNameLen(i) >= MAX_PATH          ? IDC_HOTPATH_NAME
                                                                         : 0;
            if (tooLongID != 0)
            {
                SetCursor(hOldCur);
                ListView_SetItemState(HListView, i, LVIS_SELECTED, LVIS_SELECTED);
                ListView_EnsureVisible(HListView, i, FALSE);
                SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                ti.ErrorOn(tooLongID);
                return;
            }
            if (Config->GetPathLen(i) > 0) // feature 047: the path defines the slot
            {
                // feature 524: on the heap (a hot path may be as long as any path Windows opens)
                CSalHeapString pathStr;
                if (!pathStr.Copy("", Config->GetPathLen(i)))
                {
                    SetCursor(hOldCur);
                    TRACE_E(LOW_MEMORY);
                    ti.ErrorOn(IDC_HOTPATH_PATH);
                    return;
                }
                Config->GetPath(i, pathStr.Get(), pathStr.Size());
                if (!ValidateHotPath(HWindow, pathStr.Text(), errorPos1, errorPos2))
                {
                    ListView_SetItemState(HListView, i, LVIS_SELECTED, LVIS_SELECTED);
                    ListView_EnsureVisible(HListView, i, FALSE);
                    ti.ErrorOn(IDC_HOTPATH_PATH);
                    PostMessage(GetDlgItem(HWindow, IDC_HOTPATH_PATH), EM_SETSEL,
                                errorPos1, errorPos2);
                    return;
                }
            }
            else if (Config->GetNameLen(i) > 0)
            {
                // feature 047: a name without a path is invalid
                SetCursor(hOldCur);
                SalMessageBox(HWindow, LoadStrU8(IDS_HOTPATH_NAMEWITHOUTPATH),
                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                ListView_SetItemState(HListView, i, LVIS_SELECTED, LVIS_SELECTED);
                ListView_EnsureVisible(HListView, i, FALSE);
                ti.ErrorOn(IDC_HOTPATH_PATH);
                return;
            }
        }
        SetCursor(hOldCur);
    }
}

extern char HotPathSetBufferName[MAX_PATH];
extern CSalHeapString HotPathSetBufferPath; // feature 524: the escaped path whole

void CCfgPageHotPath::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageHotPath::Transfer()");
    ti.CheckBox(IDC_HOTPATH_AUTOCONFIG, Configuration.HotPathAutoConfig);
    if (ti.Type == ttDataToWindow)
    {
        Config->Load(MainWindow->HotPaths);

        if (EditMode)
        {
            Config->Set(EditIndex, HotPathSetBufferName, HotPathSetBufferPath.Text());
            Config->SetIconIndex(EditIndex, 0); // feature 047: a fresh assignment starts with the default icon
        }

        int index = 0;
        DisableNotification = TRUE;
        char buff[200];
        CSalHeapString name;
        int i;
        for (i = 0; i < HOT_PATHS_COUNT; i++)
        {
            LVITEM lvi;
            lvi.mask = LVIF_STATE | LVIF_IMAGE; // feature 047: per-row gallery icon preview
            lvi.iItem = i;
            lvi.iSubItem = 0;
            lvi.state = 0;
            lvi.iImage = Config->GetIconIndex(i);
            Config->GetDisplayNameAlloc(i, name); // feature 047: name, else path (feature 525: whole)
            SalListViewInsertItemU8(HListView, &lvi);
            SalListViewSetItemTextU8(HListView, i, 0, name.Text()); // hot-path name is UTF-8 (feature 005)

            UINT state = INDEXTOSTATEIMAGEMASK((Config->GetVisible(i) ? 2 : 1));
            ListView_SetItemState(HListView, i, state, LVIS_STATEIMAGEMASK);

            if (i < 10)
            {
                sprintf(buff, "%s+%d", LoadStrU8(IDS_CTRL), i < 9 ? i + 1 : 0);
                SalListViewSetItemTextU8(HListView, i, 1, buff);
            }
        }

        RECT r;
        GetClientRect(HListView, &r);
        ListView_SetColumnWidth(HListView, 0, r.right - r.left);
        ListView_SetColumnWidth(HListView, 1, LVSCW_AUTOSIZE_USEHEADER);
        int w = ListView_GetColumnWidth(HListView, 1);
        ListView_SetColumnWidth(HListView, 0, r.right - r.left - w);

        DWORD state = LVIS_SELECTED | LVIS_FOCUSED;
        if (EditMode)
            index = EditIndex;
        ListView_SetItemState(HListView, index, state, state);
        DisableNotification = FALSE;
        LoadControls();
        EnableHeader();
    }
    else
    {
        MainWindow->HotPaths.Load(*Config);
    }
    Dirty = FALSE;
}

void CCfgPageHotPath::LoadControls()
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    // feature 251: the whole stored texts - a slot refused by Validate (a path or name that does
    // not fit) is shown as typed, never cut into a buffer (a cut inside a letter also fell back to
    // the code-page read below)
    const char* name = "";
    const char* path = "";
    BOOL visible = FALSE;
    if (index != -1)
    {
        name = Config->PeekName(index); // feature 047: only the custom name; empty = unnamed
        path = Config->PeekPath(index);
        visible = Config->GetVisible(index);
    }

    DisableNotification = TRUE;
    // feature 047: reflect the row's gallery icon in the combo
    SendDlgItemMessage(HWindow, IDC_HOTPATH_ICON, CB_SETCURSEL,
                       index != -1 ? Config->GetIconIndex(index) : 0, 0);
    SendDlgItemMessage(HWindow, IDC_HOTPATH_NAME, EM_LIMITTEXT, MAX_PATH - 1, 0);
    WCHAR* nameW = SalU8ToWAlloc(name); // the name is UTF-8 (feature 005)
    if (nameW != NULL)
    {
        SetDlgItemTextW(HWindow, IDC_HOTPATH_NAME, nameW);
        free(nameW);
    }
    else // not valid UTF-8 (transitional): keep the legacy name
        SalSetDlgItemTextU8(HWindow, IDC_HOTPATH_NAME, name);

    SendDlgItemMessage(HWindow, IDC_HOTPATH_PATH, EM_LIMITTEXT, HOTPATHITEM_MAXPATH - 1, 0);
    WCHAR* pathW = SalU8ToWAlloc(path); // the path is UTF-8 (feature 004)
    if (pathW != NULL)
    {
        SetDlgItemTextW(HWindow, IDC_HOTPATH_PATH, pathW);
        free(pathW);
    }
    else // not valid UTF-8 (transitional): keep the legacy path
        SalSetDlgItemTextU8(HWindow, IDC_HOTPATH_PATH, path);

    DisableNotification = FALSE;
    EnableControls();
}

void CCfgPageHotPath::RefreshItemLabel(int index)
{
    if (index < 0 || index >= HOT_PATHS_COUNT)
        return;
    CSalHeapString label;
    Config->GetDisplayNameAlloc(index, label);
    SalListViewSetItemTextU8(HListView, index, 0, label.Text());
}

void CCfgPageHotPath::SetItemIcon(int index, int iconIndex)
{
    if (index < 0 || index >= HOT_PATHS_COUNT)
        return;
    LVITEM lvi;
    lvi.mask = LVIF_IMAGE;
    lvi.iItem = index;
    lvi.iSubItem = 0;
    lvi.iImage = iconIndex;
    SalListViewSetItemU8(HListView, &lvi);
}

void CCfgPageHotPath::StoreControls()
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    if (index != -1)
    {
        // the path is UTF-8 (feature 004); feature 251: read whole - a path that does not fit
        // HOTPATHITEM_MAXPATH is refused by Validate (it used to be re-read through the code page: '?')
        char* path = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDC_HOTPATH_PATH));
        if (path == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return;
        }
        Config->SetPath(index, path);
        free(path);
        RefreshItemLabel(index); // unnamed rows display the path
    }
}

void CCfgPageHotPath::StoreName()
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    if (index != -1)
    {
        // the name is UTF-8 (feature 005); feature 251: read whole - a name that does not fit
        // MAX_PATH is refused by Validate (it used to be re-read through the code page: '?')
        char* name = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDC_HOTPATH_NAME));
        if (name == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return;
        }
        Config->CleanName(name); // trims spaces; an empty result means unnamed
        Config->SetName(index, name);
        free(name);
        RefreshItemLabel(index);
    }
}

void CCfgPageHotPath::EnableControls()
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    BOOL enable = index != -1; // feature 047: the path edit is primary, the name is optional
    EnableWindow(GetDlgItem(HWindow, IDC_HOTPATH_NAME), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_HOTPATH_PATH), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_HOTPATH_BROWSE), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_HOTPATH_ICON), enable);
}

void CCfgPageHotPath::EnableHeader()
{
    DWORD mask = 0;
    if (!LabelEdit)
    {
        mask |= TLBHDRMASK_MODIFY | TLBHDRMASK_DELETE;
        int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
        if (index > 0)
            mask |= TLBHDRMASK_UP;
        if (index < HOT_PATHS_COUNT - 1)
            mask |= TLBHDRMASK_DOWN;
    }
    Header->EnableToolbar(mask);
}

void CCfgPageHotPath::OnModify()
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    if (index != -1)
        PostMessage(HListView, LVM_EDITLABEL, index, 0);
}

void CCfgPageHotPath::OnDelete()
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    if (index != -1)
    {
        // feature 047: reset the whole slot - name, path, visibility and icon
        Config->Set(index, "", "", TRUE);
        Config->SetIconIndex(index, 0);
        char buffEmpty[] = "";
        SalListViewSetItemTextU8(HListView, index, 0, buffEmpty);
        ListView_SetItemState(HListView, index, INDEXTOSTATEIMAGEMASK(2), LVIS_STATEIMAGEMASK);
        SetItemIcon(index, 0);
        LoadControls();
        Dirty = TRUE;
    }
    EnableHeader();
}

void CCfgPageHotPath::OnMove(BOOL up)
{
    CALL_STACK_MESSAGE2("CCfgPageHotPath::OnMove(%d)", up);
    DisableNotification = TRUE;
    int index1 = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    int index2 = index1;
    if (index1 == -1)
        return;
    if (up && index1 > 0)
        index2 = index1 - 1;
    if (!up && index1 < HOT_PATHS_COUNT - 1)
        index2 = index1 + 1;
    if (index2 != index1)
    {
        CSalHeapString name1;
        CSalHeapString name2;
        Config->GetDisplayNameAlloc(index1, name1); // feature 047: rows show name, else path
        Config->GetDisplayNameAlloc(index2, name2);
        SalListViewSetItemTextU8(HListView, index1, 0, name2.Text()); // names are UTF-8 (feature 010)
        SalListViewSetItemTextU8(HListView, index2, 0, name1.Text());
        DWORD state1 = ListView_GetItemState(HListView, index1, LVIS_STATEIMAGEMASK);
        DWORD state2 = ListView_GetItemState(HListView, index2, LVIS_STATEIMAGEMASK);
        ListView_SetItemState(HListView, index1, state2, LVIS_STATEIMAGEMASK);
        state1 |= LVIS_FOCUSED | LVIS_SELECTED;
        ListView_SetItemState(HListView, index2, state1, LVIS_STATEIMAGEMASK | LVIS_FOCUSED | LVIS_SELECTED);
        ListView_EnsureVisible(HListView, index2, FALSE);
        Config->SwapItems(index1, index2);
        SetItemIcon(index1, Config->GetIconIndex(index1)); // feature 047: icons travel with the entries
        SetItemIcon(index2, Config->GetIconIndex(index2));
        LoadControls();
    }
    DisableNotification = FALSE;
    EnableHeader();
}

INT_PTR
CCfgPageHotPath::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CCfgPageHotPath::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_PAINT:
    {
        // Horrible mess - I need a message that arrives
        // after WM_INITDIALOG so we can set the focus
        // hopefully this will survive until the next Salamander version :-)
        if (EditMode)
        {
            SetFocus(HListView);
            SendMessage(HListView, LVM_EDITLABEL, EditIndex, 0);
            EditMode = FALSE;
        }
        break;
    }

    case WM_INITDIALOG:
    {
        CMyListView* listView = new CMyListView(HWindow, IDC_HOTPATH_LIST);
        HListView = listView->HWindow;
        //      HListView = GetDlgItem(HWindow, IDC_HOTPATH_LIST);
        Header = new CToolbarHeader(HWindow, IDC_HOTPATH_HEADER, HListView,
                                    TLBHDRMASK_MODIFY | TLBHDRMASK_DELETE |
                                        TLBHDRMASK_UP | TLBHDRMASK_DOWN);
        if (Header == NULL)
            TRACE_E(LOW_MEMORY);

        DWORD exFlags = LVS_EX_FULLROWSELECT | LVS_EX_CHECKBOXES;
        //      ListView_SetExtendedListViewStyleEx(HListView, exFlags, exFlags);  // 4.71

        DWORD origFlags = ListView_GetExtendedListViewStyle(HListView);
        ListView_SetExtendedListViewStyle(HListView, origFlags | exFlags);

        // determine the list view size
        RECT r;
        GetClientRect(HListView, &r);
        int nameWidth = r.right - (int)(r.right / 7);

        // fill the list view with the Name and HotKey columns
        LVCOLUMN lvc;
        lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
        lvc.pszText = LoadStrU8(IDS_HOTPATH_NAME);
        lvc.cx = 1;
        lvc.fmt = LVCFMT_LEFT;
        SalListViewInsertColumnU8(HListView, 0, &lvc);

        lvc.mask |= LVCF_SUBITEM;
        lvc.pszText = LoadStrU8(IDS_HOTPATH_HOTKEY);
        lvc.cx = 1;
        lvc.iSubItem = 1;
        SalListViewInsertColumnU8(HListView, 1, &lvc);

        ChangeToArrowButton(HWindow, IDC_HOTPATH_BROWSE);

        // feature 047: per-row gallery icon preview in the list
        int iconSize = GetIconSizeForSystemDPI(ICONSIZE_16);
        HIMAGELIST hIcons = ImageList_Create(iconSize, iconSize, ILC_COLOR32 | ILC_MASK,
                                             HOT_PATH_ICON_COUNT, 1);
        if (hIcons != NULL)
        {
            int i;
            for (i = 0; i < HOT_PATH_ICON_COUNT; i++)
                ImageList_AddIcon(hIcons, HHotPathIcons[i]);
            // no LVS_SHAREIMAGELISTS: the list view owns and destroys the image list
            ListView_SetImageList(HListView, hIcons, LVSIL_SMALL);
        }

        // feature 047: fill the icon gallery combo (owner-drawn, no strings);
        // set the item height explicitly - WM_MEASUREITEM is sent during control
        // creation, before this page's dialog procedure is attached
        HWND hIconCombo = GetDlgItem(HWindow, IDC_HOTPATH_ICON);
        int i;
        for (i = 0; i < HOT_PATH_ICON_COUNT; i++)
            SendMessage(hIconCombo, CB_ADDSTRING, 0, (LPARAM)i); // code-page text: the item data of an owner-drawn list
        SendMessage(hIconCombo, CB_SETITEMHEIGHT, (WPARAM)-1, iconSize + 4); // selection field
        SendMessage(hIconCombo, CB_SETITEMHEIGHT, 0, iconSize + 4);          // list items

        // dialog elements should stretch with the dialog size, set split controls
        ElasticVerticalLayout(1, IDC_HOTPATH_LIST);

        break;
    }

    case WM_MEASUREITEM:
    {
        // feature 047: icon gallery combo item height
        MEASUREITEMSTRUCT* mis = (MEASUREITEMSTRUCT*)lParam;
        if (mis->CtlID == IDC_HOTPATH_ICON)
        {
            mis->itemHeight = GetIconSizeForSystemDPI(ICONSIZE_16) + 4;
            return TRUE;
        }
        break;
    }

    case WM_DRAWITEM:
    {
        // feature 047: icon gallery combo items are icon swatches
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (dis->CtlID == IDC_HOTPATH_ICON)
        {
            BOOL selected = (dis->itemState & ODS_SELECTED) != 0;
            FillRect(dis->hDC, &dis->rcItem,
                     ThemeSysColorBrush(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
            if (dis->itemID != (UINT)-1 && dis->itemID < HOT_PATH_ICON_COUNT)
            {
                int iconSize = GetIconSizeForSystemDPI(ICONSIZE_16);
                int x = dis->rcItem.left + 3;
                int y = (dis->rcItem.top + dis->rcItem.bottom - iconSize) / 2;
                DrawIconEx(dis->hDC, x, y, HHotPathIcons[dis->itemID],
                           iconSize, iconSize, 0, NULL, DI_NORMAL);
            }
            if (dis->itemState & ODS_FOCUS)
                DrawFocusRect(dis->hDC, &dis->rcItem);
            return TRUE;
        }
        break;
    }

    case WM_USER_CHAR:
    {
        int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
        if (wParam != ' ' && !LabelEdit)
        {
            ListView_EditLabel(HListView, index);
            HWND hEdit = ListView_GetEditControl(HListView);
            SendMessage(hEdit, WM_CHAR, wParam, 0);
        }
        return 0;
    }

    case WM_NOTIFY:
    {
        if (DisableNotification)
            break;

        if (wParam == IDC_HOTPATH_LIST)
        {
            LPNMHDR nmh = (LPNMHDR)lParam;
            switch (nmh->code)
            {
            case LVN_KEYDOWN:
            {
                LPNMLVKEYDOWN nmhk = (LPNMLVKEYDOWN)nmh;
                int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
                if (nmhk->wVKey == VK_F2)
                {
                    OnModify();
                }
                if (nmhk->wVKey == VK_DELETE)
                {
                    OnDelete();
                }
                if ((GetKeyState(VK_MENU) & 0x8000) &&
                    (nmhk->wVKey == VK_UP || nmhk->wVKey == VK_DOWN))
                {
                    OnMove(nmhk->wVKey == VK_UP);
                }
                if (!LabelEdit && nmhk->wVKey == VK_INSERT)
                    ListView_EditLabel(HListView, index);
                break;
            }

            case LVN_ITEMCHANGED:
            {
                LPNMLISTVIEW nmhi = (LPNMLISTVIEW)nmh;
                if (!(nmhi->uOldState & LVIS_SELECTED) && nmhi->uNewState & LVIS_SELECTED)
                {
                    LoadControls();
                }
                if (nmhi->uOldState & 0x2000 && nmhi->uNewState & 0x1000 ||
                    nmhi->uOldState & 0x1000 && nmhi->uNewState & 0x2000)
                {
                    BOOL checked = nmhi->uNewState & 0x2000;
                    Config->SetVisible(nmhi->iItem, checked);
                }
                EnableHeader();
                break;
            }

            case LVN_BEGINLABELEDIT:
            {
                LabelEdit = TRUE;
                EnableHeader();
                // feature 270: the list view's own edit holds at most 259 characters of the row's
                // label (a long path, or a name waiting for the refusal at OK); the edit starts from
                // the whole text, else an edit would store the cut row text as the name
                HWND hLabelEdit = ListView_GetEditControl(HListView);
                int labelIndex = ((NMLVDISPINFO*)nmh)->item.iItem;
                if (hLabelEdit != NULL && labelIndex >= 0 && labelIndex < HOT_PATHS_COUNT)
                {
                    int labelSize = max(Config->GetNameLen(labelIndex), Config->GetPathLen(labelIndex)) + 1;
                    char* label = (char*)malloc(labelSize);
                    if (label != NULL)
                    {
                        Config->GetDisplayName(labelIndex, label, labelSize);
                        SalSetWindowTextU8(hLabelEdit, label);
                        free(label);
                    }
                    else
                        TRACE_E(LOW_MEMORY);
                }
                // the in-place label edit is created after the dialog's
                // theming pass (feature 049, defect A4)
                ThemeApplyToWindowTree(ListView_GetEditControl(HListView));
                break;
            }

            case LVN_ENDLABELEDIT:
            {
                NMLVDISPINFO* nmhd = (NMLVDISPINFO*)nmh;
                LabelEdit = FALSE;
                EnableHeader();
                if (nmhd->item.pszText != NULL)
                {
                    char nameBuf[MAX_PATH];
                    char* nameAlloc = NULL;
                    char* name = nameBuf;
                    // feature 010: the A notification delivers ACP-mangled text;
                    // read the label-edit control wide and convert to UTF-8;
                    // feature 270: read whole - a name that does not fit MAX_PATH is
                    // refused by Validate at OK (it used to be stored cut)
                    HWND hEdit = ListView_GetEditControl(HListView);
                    if (hEdit != NULL)
                    {
                        nameAlloc = SalGetWindowTextU8Alloc(hEdit);
                        if (nameAlloc == NULL)
                        {
                            TRACE_E(LOW_MEMORY);
                            break;
                        }
                        name = nameAlloc;
                    }
                    else
                        lstrcpyn(nameBuf, nmhd->item.pszText, MAX_PATH);
                    Config->CleanName(name);
                    int index = nmhd->item.iItem;
                    // feature 047: in-place edit changes only the custom name; an empty
                    // result is valid and means the row displays its path again
                    Config->SetName(index, name);
                    if (nameAlloc != NULL)
                        free(nameAlloc);
                    RefreshItemLabel(index);
                    LoadControls();
                    Dirty = TRUE;
                    break;
                }
                break;
            }
            }
        }
        break;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == EN_CHANGE && LOWORD(wParam) == IDC_HOTPATH_PATH)
        {
            if (!DisableNotification)
            {
                StoreControls();
                Dirty = TRUE;
            }
            return TRUE;
        }

        if (HIWORD(wParam) == EN_CHANGE && LOWORD(wParam) == IDC_HOTPATH_NAME)
        {
            if (!DisableNotification)
            {
                StoreName();
                Dirty = TRUE;
            }
            return TRUE;
        }

        if (HIWORD(wParam) == CBN_SELCHANGE && LOWORD(wParam) == IDC_HOTPATH_ICON)
        {
            // feature 047: store the picked gallery icon and update the row preview
            if (!DisableNotification)
            {
                int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
                int sel = (int)SendDlgItemMessage(HWindow, IDC_HOTPATH_ICON, CB_GETCURSEL, 0, 0);
                if (index != -1 && sel != CB_ERR)
                {
                    Config->SetIconIndex(index, sel);
                    SetItemIcon(index, sel);
                    Dirty = TRUE;
                }
            }
            return TRUE;
        }

        if (LOWORD(wParam) == IDC_HOTPATH_BROWSE)
        {
            TrackExecuteMenu(HWindow, IDC_HOTPATH_BROWSE, IDC_HOTPATH_PATH, FALSE,
                             HotPathItems);
            return TRUE;
        }

        if (LOWORD(wParam) == IDC_HOTPATH_HEADER)
        {
            if (GetFocus() != HListView)
                SetFocus(HListView);
            switch (HIWORD(wParam))
            {
            case TLBHDR_MODIFY:
                OnModify();
                break;
            case TLBHDR_DELETE:
                OnDelete();
                break;
            case TLBHDR_UP:
                OnMove(TRUE);
                break;
            case TLBHDR_DOWN:
                OnMove(FALSE);
                break;
            }
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageSystem
//

CCfgPageSystem::CCfgPageSystem()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_SYSTEM, IDD_CFGPAGE_SYSTEM, PSP_USETITLE, NULL)
{
}

void CCfgPageSystem::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageSystem::Validate()");
    // feature 291: Transfer stores the masks whatever the radio - masks whose UTF-8 form does not
    // fit are refused, never stored cut (a dropped mask sent its files past the Recycle Bin)
    if (!DlgItemTextFitsU8(HWindow, IDE_RECYCLEMASKS, &ti, MAX_PATH))
        return;
    int useRecycle;
    ti.RadioButton(IDR_RECYCLE1, 0, useRecycle);
    ti.RadioButton(IDR_RECYCLE2, 1, useRecycle);
    ti.RadioButton(IDR_RECYCLE3, 2, useRecycle);
    if (useRecycle == 2)
    {
        char buf[MAX_PATH];
        lstrcpyn(buf, Configuration.RecycleMasks.GetMasksString(), MAX_PATH); // backup of RecycleBinMasks
        // provide MasksString, there is range checking, nothing serious
        ti.EditLine(IDE_RECYCLEMASKS, Configuration.RecycleMasks.GetWritableMasksString(), MAX_PATH);
        int errorPos;
        if (!Configuration.RecycleMasks.PrepareMasks(errorPos))
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_INCORRECTSYNTAX), LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
            SetFocus(GetDlgItem(HWindow, IDE_RECYCLEMASKS));
            SendMessage(GetDlgItem(HWindow, IDE_RECYCLEMASKS), EM_SETSEL, errorPos, errorPos + 1);
            ti.ErrorOn(IDE_RECYCLEMASKS);
        }
        Configuration.RecycleMasks.SetMasksString(buf); // RecycleBinMasks restoration
    }
}

void CCfgPageSystem::Transfer(CTransferInfo& ti)
{
    ti.RadioButton(IDR_RECYCLE1, 0, Configuration.UseRecycleBin);
    ti.RadioButton(IDR_RECYCLE2, 1, Configuration.UseRecycleBin);
    ti.RadioButton(IDR_RECYCLE3, 2, Configuration.UseRecycleBin);
    // provide MasksString, there is range checking, nothing serious
    ti.EditLine(IDE_RECYCLEMASKS, Configuration.RecycleMasks.GetWritableMasksString(), MAX_PATH);

    if (ti.Type == ttDataToWindow)
        EnableControls();
}

void CCfgPageSystem::EnableControls()
{
}

INT_PTR
CCfgPageSystem::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        CHyperLink* hl = new CHyperLink(HWindow, IDC_FILEMASK_HINT, STF_DOTUNDERLINE);
        if (hl != NULL)
            hl->SetActionShowHint(LoadStrU8(IDS_MASKS_HINT));
        break;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED)
            EnableControls();
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageColors
//

#define CFG7F_SINGLECOLOR 0x01 // only one color is valid (foreground)
#define CFG7F_DEFFG 0x02       // foreground can take the default value
#define CFG7F_DEFBK 0x04       // background can take the default value

struct CConfigurationPage7SubData
{
    int Label;    // resID of the string with the first color name [static before the button]
    BYTE ColorFg; // index of the foreground color (text) to affect
    BYTE ColorBk; // index of the background color to affect
    BYTE Flags;   // options for the item
};

struct CConfigurationPage7Data
{
    int ItemLabel; // resID of the string with the item name [combobox]
    CConfigurationPage7SubData Items[CFG_COLORS_BUTTONS];
};

#define PAGE7DATA_COUNT 7

CConfigurationPage7Data Page7Data[PAGE7DATA_COUNT] =
    {
        // panel item colors
        {
            IDS_COLORITEM_PANELITEM,
            {{IDS_COLORLABEL_NORMAL, ITEM_FG_NORMAL, ITEM_BK_NORMAL, CFG7F_DEFFG | CFG7F_DEFBK},
             {IDS_COLORLABEL_FOCUSED, ITEM_FG_FOCUSED, ITEM_BK_FOCUSED, CFG7F_DEFFG},
             {IDS_COLORLABEL_SELECTED, ITEM_FG_SELECTED, ITEM_BK_SELECTED, CFG7F_DEFBK},
             {IDS_COLORLABEL_FOCUSEDSELECTED, ITEM_FG_FOCSEL, ITEM_BK_FOCSEL, 0},
             {IDS_COLORLABEL_HIGHLIGHTED, ITEM_FG_HIGHLIGHT, ITEM_BK_HIGHLIGHT, CFG7F_DEFFG | CFG7F_DEFBK}},
        },
        // pen colors for the frame around an item
        {
            IDS_COLORITEM_FOCUSEDFRAME,
            {{IDS_COLORLABEL_ACTIVENORMAL, FOCUS_ACTIVE_NORMAL, 0, CFG7F_SINGLECOLOR | CFG7F_DEFFG},
             {IDS_COLORLABEL_ACTIVESELECTED, FOCUS_ACTIVE_SELECTED, 0, CFG7F_SINGLECOLOR | CFG7F_DEFFG},
             {IDS_COLORLABEL_INACTIVENORMAL, FOCUS_FG_INACTIVE_NORMAL, FOCUS_BK_INACTIVE_NORMAL, CFG7F_DEFBK},
             {IDS_COLORLABEL_INACTIVESELECTED, FOCUS_FG_INACTIVE_SELECTED, FOCUS_BK_INACTIVE_SELECTED, CFG7F_DEFBK},
             {0, 0, 0, 0}}},
        // pen colors for the frame around thumbnails
        {
            IDS_COLORITEM_THUMBNAILFRAME,
            {{IDS_COLORLABEL_NORMAL, THUMBNAIL_FRAME_NORMAL, 0, CFG7F_SINGLECOLOR | CFG7F_DEFFG},
             {IDS_COLORLABEL_FOCUSED, THUMBNAIL_FRAME_FOCUSED, 0, CFG7F_SINGLECOLOR | CFG7F_DEFFG},
             {IDS_COLORLABEL_SELECTED, THUMBNAIL_FRAME_SELECTED, 0, CFG7F_SINGLECOLOR},
             {IDS_COLORLABEL_FOCUSEDSELECTED, THUMBNAIL_FRAME_FOCSEL, 0, CFG7F_SINGLECOLOR},
             {0, 0, 0, 0}}},
        // colors for icon blending
        {
            IDS_COLORITEM_BLENDEDICONS,
            {{IDS_COLORLABEL_SELECTED, ICON_BLEND_SELECTED, 0, CFG7F_SINGLECOLOR | CFG7F_DEFFG},
             {IDS_COLORLABEL_FOCUSED, ICON_BLEND_FOCUSED, 0, CFG7F_SINGLECOLOR},
             {IDS_COLORLABEL_FOCUSEDSELECTED, ICON_BLEND_FOCSEL, 0, CFG7F_SINGLECOLOR},
             {0, 0, 0, 0},
             {0, 0, 0, 0}}},
        // progress bar colors
        {
            IDS_COLORITEM_PROGRESS,
            {{IDS_COLORLABEL_LEFTPART, PROGRESS_FG_SELECTED, PROGRESS_BK_SELECTED, CFG7F_DEFFG | CFG7F_DEFBK},
             {IDS_COLORLABEL_RIGHTPART, PROGRESS_FG_NORMAL, PROGRESS_BK_NORMAL, CFG7F_DEFFG | CFG7F_DEFBK},
             {0, 0, 0, 0},
             {0, 0, 0, 0},
             {0, 0, 0, 0}}},
        // panel caption colors
        {
            IDS_COLORITEM_CAPTION,
            {{IDS_COLORLABEL_ACTIVE, ACTIVE_CAPTION_FG, ACTIVE_CAPTION_BK, CFG7F_DEFFG | CFG7F_DEFBK},
             {IDS_COLORLABEL_INACTIVE, INACTIVE_CAPTION_FG, INACTIVE_CAPTION_BK, CFG7F_DEFFG | CFG7F_DEFBK},
             {0, 0, 0, 0},
             {0, 0, 0, 0},
             {0, 0, 0, 0}}},
        // hot item colors
        {
            IDS_COLORITEM_HOT,
            {{IDS_COLORLABEL_HOTPANEL, HOT_PANEL, 0, CFG7F_SINGLECOLOR | CFG7F_DEFFG},
             {IDS_COLORLABEL_HOTACTIVE, HOT_ACTIVE, 0, CFG7F_SINGLECOLOR | CFG7F_DEFFG},
             {IDS_COLORLABEL_HOTINACTIVE, HOT_INACTIVE, 0, CFG7F_SINGLECOLOR | CFG7F_DEFFG},
             {0, 0, 0, 0},
             {0, 0, 0, 0}}},
};

int CConfigurationPage7Items[CFG_COLORS_BUTTONS] = {IDC_C_ITEM1_L, IDC_C_ITEM2_L, IDC_C_ITEM3_L, IDC_C_ITEM4_L, IDC_C_ITEM5_L};
int CConfigurationPage7Masks[CFG_COLORS_BUTTONS] = {IDC_C_MASK1_L, IDC_C_MASK2_L, IDC_C_MASK3_L, IDC_C_MASK4_L, IDC_C_MASK5_L};
int CConfigurationPage7ItemsBut[CFG_COLORS_BUTTONS] = {IDC_C_ITEM1_C, IDC_C_ITEM2_C, IDC_C_ITEM3_C, IDC_C_ITEM4_C, IDC_C_ITEM5_C};
int CConfigurationPage7MasksBut[CFG_COLORS_BUTTONS] = {IDC_C_MASK1_C, IDC_C_MASK2_C, IDC_C_MASK3_C, IDC_C_MASK4_C, IDC_C_MASK5_C};

CCfgPageColors::CCfgPageColors()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_COLORS, IDD_CFGPAGE_COLORS, PSP_USETITLE, NULL), HighlightMasks(10, 5)
{
    HScheme = NULL;
    HItem = NULL;
    int i;
    for (i = 0; i < CFG_COLORS_BUTTONS; i++)
    {
        Items[i] = NULL;
        Masks[i] = NULL;
    }

    EditLB = NULL;
    DisableNotification = FALSE;
    SourceHighlightMasks = MainWindow->HighlightMasks;
    HighlightMasks.Load(*SourceHighlightMasks);

    Dirty = FALSE;
}

void CCfgPageColors::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageColors::Transfer()");
    if (ti.Type == ttDataToWindow)
    {
        int i;
        for (i = 0; i < NUMBER_OF_COLORS; i++)
            TmpColors[i] = UserColors[i];

        int schemes[5] = {IDS_COLORSCHEME_SALAMANDER, IDS_COLORSCHEME_EXPLORER, IDS_COLORSCHEME_NORTON, IDS_COLORSCHEME_NAVIGATOR, IDS_COLORSCHEME_CUSTOM};
        for (i = 0; i < 5; i++)
            SalSendTextU8(HScheme, CB_ADDSTRING, 0, LoadStrU8(schemes[i]));

        for (i = 0; i < PAGE7DATA_COUNT; i++)
            SalSendTextU8(HItem, CB_ADDSTRING, 0, LoadStrU8(Page7Data[i].ItemLabel));

        int labels[CFG_COLORS_BUTTONS] = {IDS_COLORLABEL_NORMAL, IDS_COLORLABEL_FOCUSED, IDS_COLORLABEL_SELECTED, IDS_COLORLABEL_FOCUSEDSELECTED, IDS_COLORLABEL_HIGHLIGHTED};
        for (i = 0; i < CFG_COLORS_BUTTONS; i++)
            SalSetDlgItemTextU8(HWindow, CConfigurationPage7Masks[i], LoadStrU8(labels[i]));

        int index = 4; // custom
        if (SchemeColors == SalamanderColors)
            index = 0;
        else if (SchemeColors == ExplorerColors)
            index = 1;
        else if (SchemeColors == NortonColors)
            index = 2;
        else if (SchemeColors == NavigatorColors)
            index = 3;
        SendMessage(HScheme, CB_SETCURSEL, index, 0);
        SendMessage(HItem, CB_SETCURSEL, 0, 0);

        // populate the highlight items list
        for (i = 0; i < HighlightMasks.Count; i++)
            EditLB->AddItem((INT_PTR)HighlightMasks[i]);

        DisableNotification = TRUE;
        EditLB->SetCurSel(0);
        DisableNotification = FALSE;
        LoadColors();
        LoadMasks();
        EnableControls();
    }
    else
    {
        int index = (int)SendMessage(HScheme, CB_GETCURSEL, 0, 0);
        if (index == 0)
            SchemeColors = SalamanderColors;
        else if (index == 1)
            SchemeColors = ExplorerColors;
        else if (index == 2)
            SchemeColors = NortonColors;
        else if (index == 3)
            SchemeColors = NavigatorColors;
        else
        {
            SchemeColors = UserColors;
            int i;
            for (i = 0; i < NUMBER_OF_COLORS; i++)
                UserColors[i] = TmpColors[i];
        }
        UpdateCurrentColorsForTheme(); // feature 028: Dark theme keeps its palette

        ColorsChanged(TRUE, TRUE, FALSE); // save time, change only color-dependent items, do not reload icons

        SourceHighlightMasks->Load(HighlightMasks);
        int errPos;
        int i;
        for (i = 0; i < SourceHighlightMasks->Count; i++)
            SourceHighlightMasks->At(i)->Masks->PrepareMasks(errPos);
    }
}

void CCfgPageColors::LoadColors()
{
    CALL_STACK_MESSAGE1("CCfgPageColors::LoadColors()");

    COLORREF* tmpColors;
    int index = (int)SendMessage(HScheme, CB_GETCURSEL, 0, 0);
    if (index == 0)
        tmpColors = SalamanderColors;
    else if (index == 1)
        tmpColors = ExplorerColors;
    else if (index == 2)
        tmpColors = NortonColors;
    else if (index == 3)
        tmpColors = NavigatorColors;
    else
        tmpColors = TmpColors;

    // let default values be retrieved
    UpdateDefaultColors(tmpColors, &HighlightMasks, TRUE, TRUE);

    index = (int)SendMessage(HItem, CB_GETCURSEL, 0, 0);
    CConfigurationPage7Data* data = &Page7Data[index];

    int i;
    for (i = 0; i < CFG_COLORS_BUTTONS; i++)
    {
        CConfigurationPage7SubData* subData = &data->Items[i];
        const char* label;
        if (subData->Label != 0)
            label = LoadStrU8(subData->Label);
        else
            label = "";
        SalSetDlgItemTextU8(HWindow, CConfigurationPage7Items[i], label);
        if (subData->Label != 0)
        {
            if (subData->Flags & CFG7F_SINGLECOLOR)
                Items[i]->SetColor(GetCOLORREF(tmpColors[subData->ColorFg]), GetCOLORREF(tmpColors[subData->ColorFg]));
            else
                Items[i]->SetColor(GetCOLORREF(tmpColors[subData->ColorFg]), GetCOLORREF(tmpColors[subData->ColorBk]));
        }
        ShowWindow(Items[i]->HWindow, subData->Label != 0 ? SW_SHOW : SW_HIDE);
    }

    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    if (itemID != -1)
    {
        CHighlightMasksItem* item = (CHighlightMasksItem*)itemID;
        Masks[0]->SetColor(GetCOLORREF(item->NormalFg), GetCOLORREF(item->NormalBk));
        Masks[1]->SetColor(GetCOLORREF(item->FocusedFg), GetCOLORREF(item->FocusedBk));
        Masks[2]->SetColor(GetCOLORREF(item->SelectedFg), GetCOLORREF(item->SelectedBk));
        Masks[3]->SetColor(GetCOLORREF(item->FocSelFg), GetCOLORREF(item->FocSelBk));
        Masks[4]->SetColor(GetCOLORREF(item->HighlightFg), GetCOLORREF(item->HighlightBk));
    }
}

#define PAGE7_CTRLCOUNT 7
DWORD Page7Attributes[PAGE7_CTRLCOUNT] = {FILE_ATTRIBUTE_ARCHIVE, FILE_ATTRIBUTE_READONLY, FILE_ATTRIBUTE_HIDDEN, FILE_ATTRIBUTE_SYSTEM, FILE_ATTRIBUTE_COMPRESSED, FILE_ATTRIBUTE_ENCRYPTED, FILE_ATTRIBUTE_DIRECTORY};
DWORD Page7Controls[PAGE7_CTRLCOUNT] = {IDC_C_ARCHIVE, IDC_C_READONLY, IDC_C_HIDDEN, IDC_C_SYSTEM, IDC_C_COMPRESSED, IDC_C_ENCRYPTED, IDC_C_DIRECTORY};

void CCfgPageColors::LoadMasks()
{
    CALL_STACK_MESSAGE1("CCfgPageColors::LoadMask()");
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    BOOL empty = FALSE;
    if (itemID == -1)
        empty = TRUE;

    CHighlightMasksItem* item = NULL;
    if (!empty)
        item = (CHighlightMasksItem*)itemID;

    DisableNotification = TRUE;
    DWORD state = BST_UNCHECKED;
    int i;
    for (i = 0; i < PAGE7_CTRLCOUNT; i++)
    {
        if (!empty)
            state = item->ValidAttr & Page7Attributes[i] ? (item->Attr & Page7Attributes[i] ? BST_CHECKED : BST_UNCHECKED) : BST_INDETERMINATE;
        CheckDlgButton(HWindow, Page7Controls[i], state);
    }
    DisableNotification = FALSE;
}

void CCfgPageColors::StoreMasks()
{
    CALL_STACK_MESSAGE1("CCfgPageColors::StoreMask()");
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    if (!DisableNotification && itemID != -1)
    {
        CHighlightMasksItem* item = (CHighlightMasksItem*)itemID;
        item->ValidAttr = 0;
        item->Attr = 0;
        int i;
        for (i = 0; i < PAGE7_CTRLCOUNT; i++)
        {
            DWORD state = IsDlgButtonChecked(HWindow, Page7Controls[i]);
            if (state == BST_CHECKED || state == BST_UNCHECKED)
            {
                item->ValidAttr |= Page7Attributes[i];
                if (state == BST_CHECKED)
                    item->Attr |= Page7Attributes[i];
            }
        }
    }
}

void CCfgPageColors::EnableControls()
{
    CALL_STACK_MESSAGE1("CCfgPageColors::EnableControls()");
    BOOL validItem = TRUE;
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    if (itemID == -1)
        validItem = FALSE;

    EnableWindow(GetDlgItem(HWindow, IDC_C_ARCHIVE), validItem);
    EnableWindow(GetDlgItem(HWindow, IDC_C_READONLY), validItem);
    EnableWindow(GetDlgItem(HWindow, IDC_C_HIDDEN), validItem);
    EnableWindow(GetDlgItem(HWindow, IDC_C_SYSTEM), validItem);
    EnableWindow(GetDlgItem(HWindow, IDC_C_COMPRESSED), validItem);
    EnableWindow(GetDlgItem(HWindow, IDC_C_ENCRYPTED), validItem);
    EnableWindow(GetDlgItem(HWindow, IDC_C_DIRECTORY), validItem);

    // blank (no selection) swatch: white in the light theme, dialog face in
    // the dark theme - white-on-white swatches glare on the dark page (049)
    COLORREF blank = IsDarkThemeActive() ? ThemeSysColor(COLOR_BTNFACE) : RGB(255, 255, 255);
    if (!validItem)
        Masks[0]->SetColor(blank, blank);
    EnableWindow(GetDlgItem(HWindow, IDC_C_MASK1_C), validItem);
    if (!validItem)
        Masks[1]->SetColor(blank, blank);
    EnableWindow(GetDlgItem(HWindow, IDC_C_MASK2_C), validItem);
    if (!validItem)
        Masks[2]->SetColor(blank, blank);
    EnableWindow(GetDlgItem(HWindow, IDC_C_MASK3_C), validItem);
    if (!validItem)
        Masks[3]->SetColor(blank, blank);
    EnableWindow(GetDlgItem(HWindow, IDC_C_MASK4_C), validItem);
    if (!validItem)
        Masks[4]->SetColor(blank, blank);
    EnableWindow(GetDlgItem(HWindow, IDC_C_MASK5_C), validItem);
}

void CCfgPageColors::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageColors::Validate()");
    if (Dirty)
    {
        int i;
        for (i = 0; i < HighlightMasks.Count; i++)
        {
            CMaskGroup masks(HighlightMasks[i]->Masks->GetMasksString());
            int errorPos1;
            if (!masks.PrepareMasks(errorPos1))
            {
                EditLB->SetCurSel(i);
                SalMessageBox(HWindow, LoadStrU8(IDS_INCORRECTSYNTAX), LoadStrU8(IDS_ERRORTITLE),
                              MB_OK | MB_ICONEXCLAMATION);
                ti.ErrorOn(IDC_C_LIST);
                PostMessage(HWindow, WM_USER_EDIT, errorPos1, errorPos1 + 1);
                return;
            }
        }
    }
}

INT_PTR
CCfgPageColors::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CCfgPageColors::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);

    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        HScheme = GetDlgItem(HWindow, IDC_C_SCHEME);
        HItem = GetDlgItem(HWindow, IDC_C_ITEM);

        int i;
        for (i = 0; i < 5; i++)
        {
            Items[i] = new CColorArrowButton(HWindow, CConfigurationPage7ItemsBut[i], TRUE);
            Masks[i] = new CColorArrowButton(HWindow, CConfigurationPage7MasksBut[i], TRUE);
        }

        EditLB = new CEditListBox(HWindow, IDC_C_LIST);
        if (EditLB == NULL)
            TRACE_E(LOW_MEMORY);
        EditLB->MakeHeader(IDC_C_LIST_HEADER);
        EditLB->EnableDrag(::GetParent(HWindow));

        // dialog elements should stretch with the dialog size, set split controls
        ElasticVerticalLayout(1, IDC_C_LIST);

        break;
    }

    case WM_USER_EDIT:
    {
        SetFocus(GetDlgItem(HWindow, IDC_C_LIST));
        EditLB->OnBeginEdit((int)wParam, (int)lParam);
        return 0;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED)
        {
            StoreMasks();
        }

        if (HIWORD(wParam) == CBN_SELCHANGE && LOWORD(wParam) == IDC_C_SCHEME || LOWORD(wParam) == IDC_C_ITEM)
        {
            LoadColors();
            break;
        }
        if (HIWORD(wParam) == LBN_SELCHANGE && LOWORD(wParam) == IDC_C_LIST)
        {
            EditLB->OnSelChanged();
            LoadMasks();
            LoadColors();
            EnableControls();
            break;
        }

        WORD id = LOWORD(wParam);
        if (id == IDC_C_ITEM1_C || id == IDC_C_ITEM2_C || id == IDC_C_ITEM3_C || id == IDC_C_ITEM4_C || id == IDC_C_ITEM5_C ||
            id == IDC_C_MASK1_C || id == IDC_C_MASK2_C || id == IDC_C_MASK3_C || id == IDC_C_MASK4_C || id == IDC_C_MASK5_C)
        {
            CColorArrowButton* button = (CColorArrowButton*)WindowsManager.GetWindowPtr((HWND)lParam);
            HMENU hMenu = CreatePopupMenu();

            BOOL item = (id == IDC_C_ITEM1_C || id == IDC_C_ITEM2_C || id == IDC_C_ITEM3_C || id == IDC_C_ITEM4_C || id == IDC_C_ITEM5_C);

            CHighlightMasksItem* highlightItem = NULL;
            if (!item)
            {
                INT_PTR itemID;
                EditLB->GetCurSelItemID(itemID);
                if (itemID == -1)
                {
                    TRACE_E("This should never happen!");
                    break;
                }
                highlightItem = (CHighlightMasksItem*)itemID;
            }
            BOOL singleColor = FALSE;
            BOOL enabledFg = FALSE;
            BOOL enabledBk = FALSE;
            BOOL checkedDefaultFg = FALSE;
            BOOL checkedDefaultBk = FALSE;
            COLORREF* tmpColors = NULL;
            CConfigurationPage7Data* data = NULL;
            CConfigurationPage7SubData* subData = NULL;
            SALCOLOR* fgColor = NULL;
            SALCOLOR* bkColor = NULL;
            if (item)
            {
                data = &Page7Data[SendMessage(HItem, CB_GETCURSEL, 0, 0)];
                int index;

                index = (int)SendMessage(HScheme, CB_GETCURSEL, 0, 0);
                if (index == 0)
                    tmpColors = SalamanderColors;
                else if (index == 1)
                    tmpColors = ExplorerColors;
                else if (index == 2)
                    tmpColors = NortonColors;
                else if (index == 3)
                    tmpColors = NavigatorColors;
                else
                    tmpColors = TmpColors;

                if (id == IDC_C_ITEM1_C)
                    index = 0;
                else if (id == IDC_C_ITEM2_C)
                    index = 1;
                else if (id == IDC_C_ITEM3_C)
                    index = 2;
                else if (id == IDC_C_ITEM4_C)
                    index = 3;
                else if (id == IDC_C_ITEM5_C)
                    index = 4;

                subData = &data->Items[index];

                if (GetFValue(tmpColors[subData->ColorFg]) & SCF_DEFAULT)
                    checkedDefaultFg = TRUE;
                if (subData->Flags & CFG7F_SINGLECOLOR)
                    singleColor = TRUE;
                else if (GetFValue(tmpColors[subData->ColorBk]) & SCF_DEFAULT)
                    checkedDefaultBk = TRUE;

                if (subData->Flags & CFG7F_DEFFG)
                    enabledFg = TRUE;
                if (subData->Flags & CFG7F_DEFBK)
                    enabledBk = TRUE;
            }
            else
            {
                enabledFg = TRUE;
                enabledBk = TRUE;

                switch (id)
                {
                case IDC_C_MASK1_C:
                {
                    fgColor = &highlightItem->NormalFg;
                    bkColor = &highlightItem->NormalBk;
                    break;
                }

                case IDC_C_MASK2_C:
                {
                    fgColor = &highlightItem->FocusedFg;
                    bkColor = &highlightItem->FocusedBk;
                    break;
                }

                case IDC_C_MASK3_C:
                {
                    fgColor = &highlightItem->SelectedFg;
                    bkColor = &highlightItem->SelectedBk;
                    break;
                }

                case IDC_C_MASK4_C:
                {
                    fgColor = &highlightItem->FocSelFg;
                    bkColor = &highlightItem->FocSelBk;
                    break;
                }

                case IDC_C_MASK5_C:
                {
                    fgColor = &highlightItem->HighlightFg;
                    bkColor = &highlightItem->HighlightBk;
                    break;
                }
                }

                if (GetFValue(*fgColor) & SCF_DEFAULT)
                    checkedDefaultFg = TRUE;
                if (GetFValue(*bkColor) & SCF_DEFAULT)
                    checkedDefaultBk = TRUE;
            }
            int maxCmd;
            if (singleColor)
            {
                /* used by the export_mnu.py script that generates salmenu.mnu for the Translator,
    keep synchronized with the InsertMenu() call below...
MENU_TEMPLATE_ITEM CfgPageColorsMenu1[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_SETCOLOR_CUSTOM
  {MNTT_IT, IDS_SETCOLOR_SYSTEM
  {MNTT_PE, 0
};
*/
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultFg ? 0 : MF_CHECKED | MF_BYCOMMAND | MF_STRING, 1, LoadStrU8(IDS_SETCOLOR_CUSTOM));
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultFg ? MF_CHECKED : 0 | MF_BYCOMMAND | MF_STRING | enabledFg ? 0
                                                                                                                       : MF_GRAYED,
                           2, LoadStrU8(IDS_SETCOLOR_SYSTEM));
                maxCmd = 2;
            }
            else
            {
                /* used by the export_mnu.py script that generates salmenu.mnu for the Translator,
    keep synchronized with the InsertMenu() call below...
MENU_TEMPLATE_ITEM CfgPageColorsMenu2[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_SETCOLOR_CUSTOM_FG
  {MNTT_IT, IDS_SETCOLOR_SYSTEM_FG
  {MNTT_IT, IDS_SETCOLOR_CUSTOM_BK
  {MNTT_IT, IDS_SETCOLOR_SYSTEM_BK
  {MNTT_PE, 0
};
MENU_TEMPLATE_ITEM CfgPageColorsMenu3[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_SETCOLOR_CUSTOM_FG
  {MNTT_IT, IDS_SETCOLOR_DEFAULT_FG
  {MNTT_IT, IDS_SETCOLOR_CUSTOM_BK
  {MNTT_IT, IDS_SETCOLOR_DEFAULT_BK
  {MNTT_PE, 0
};
*/
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultFg ? 0 : MF_CHECKED | MF_BYCOMMAND | MF_STRING, 1, LoadStrU8(IDS_SETCOLOR_CUSTOM_FG));
                int textResID = (item || id == IDC_C_MASK5_C) ? IDS_SETCOLOR_SYSTEM_FG : IDS_SETCOLOR_DEFAULT_FG;
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultFg ? MF_CHECKED : 0 | MF_BYCOMMAND | MF_STRING | enabledFg ? 0
                                                                                                                       : MF_GRAYED,
                           2, LoadStrU8(textResID));
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, MF_BYCOMMAND | MF_SEPARATOR, 0, NULL);
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultBk ? 0 : MF_CHECKED | MF_BYCOMMAND | MF_STRING, 3, LoadStrU8(IDS_SETCOLOR_CUSTOM_BK));
                textResID = (item || id == IDC_C_MASK5_C) ? IDS_SETCOLOR_SYSTEM_BK : IDS_SETCOLOR_DEFAULT_BK;
                SalInsertMenuU8(hMenu, 0xFFFFFFFF, checkedDefaultBk ? MF_CHECKED : 0 | MF_BYCOMMAND | MF_STRING | enabledBk ? 0
                                                                                                                       : MF_GRAYED,
                           4, LoadStrU8(textResID));
                maxCmd = 4;
            }

            //        int i;
            //        for (i = 0; i < maxCmd; i++)
            //          SetMenuItemBitmaps(hMenu, i + 1, MF_BYCOMMAND, NULL, HMenuCheckDot);

            TPMPARAMS tpmPar;
            tpmPar.cbSize = sizeof(tpmPar);
            GetWindowRect(button->HWindow, &tpmPar.rcExclude);
            DWORD cmd = TrackPopupMenuEx(hMenu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_RIGHTBUTTON, tpmPar.rcExclude.right, tpmPar.rcExclude.top,
                                         HWindow, &tpmPar);
            if (cmd != 0)
            {
                int index = (int)SendMessage(HScheme, CB_GETCURSEL, 0, 0);
                if (index != 4)
                {
                    COLORREF* colors;
                    if (index == 0)
                        colors = SalamanderColors;
                    else if (index == 1)
                        colors = ExplorerColors;
                    else if (index == 2)
                        colors = NortonColors;
                    else if (index == 3)
                        colors = NavigatorColors;

                    int i;
                    for (i = 0; i < NUMBER_OF_COLORS; i++)
                        TmpColors[i] = colors[i];
                    SendMessage(HScheme, CB_SETCURSEL, 4, 0);
                }

                if (cmd == 1 || cmd == 3)
                {
                    CHOOSECOLOR cc;
                    cc.lStructSize = sizeof(cc);
                    cc.hwndOwner = HWindow;
                    cc.lpCustColors = (LPDWORD)CustomColors;

                    if (cmd == 1)
                        cc.rgbResult = button->GetTextColor();
                    else
                        cc.rgbResult = button->GetBkgndColor();
                    cc.Flags = CC_RGBINIT | CC_FULLOPEN;
                    if (ChooseColor(&cc))
                    {
                        if (item)
                        {
                            int colorIndex = (cmd == 1) ? subData->ColorFg : subData->ColorBk;
                            BYTE flags = GetFValue(TmpColors[colorIndex]);
                            flags &= ~SCF_DEFAULT;
                            TmpColors[colorIndex] = cc.rgbResult & 0x00ffffff | (((DWORD)flags) << 24);
                        }
                        else
                        {
                            // masks
                            SALCOLOR* color = (cmd == 1) ? fgColor : bkColor;
                            BYTE flags = GetFValue(*color);
                            flags &= ~SCF_DEFAULT;
                            *color = cc.rgbResult & 0x00ffffff | (((DWORD)flags) << 24);
                        }
                    }
                }
                else
                {
                    // cmd == 2 || cmd == 4
                    if (item)
                    {
                        int colorIndex = (cmd == 2) ? subData->ColorFg : subData->ColorBk;
                        BYTE flags = GetFValue(TmpColors[colorIndex]);
                        flags |= SCF_DEFAULT;
                        TmpColors[colorIndex] = TmpColors[colorIndex] & 0x00ffffff | (((DWORD)flags) << 24);
                    }
                    else
                    {
                        SALCOLOR* color = (cmd == 2) ? fgColor : bkColor;
                        BYTE flags = GetFValue(*color);
                        flags |= SCF_DEFAULT;
                        *color = *color & 0x00ffffff | (((DWORD)flags) << 24);
                    }
                }
                // load the colors into the buttons
                LoadColors();
            }
            DestroyMenu(hMenu);
            return 0;
        }
        break;
    }
    case WM_NOTIFY:
    {
        NMHDR* nmhdr = (NMHDR*)lParam;
        switch (nmhdr->idFrom)
        {
        case IDC_C_LIST:
        {
            switch (nmhdr->code)
            {
            case EDTLBN_GETDISPINFO:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                if (dispInfo->ToDo == edtlbGetData)
                {
                    // feature 524: whole when it fits the list's buffer, else cut at a whole letter for
                    // display and the in-place edit opens empty (469) - lstrcpyn cut it mid-letter
                    dispInfo->Cut = !SalElbDisplayCopyU8(dispInfo->Buffer, dispInfo->BufferLen + 1, ((CHighlightMasksItem*)dispInfo->ItemID)->Masks->GetMasksString());
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);
                    return TRUE;
                }
                else
                {
                    Dirty = TRUE;
                    CHighlightMasksItem* item;
                    if (dispInfo->ItemID == -1)
                    {
                        item = new CHighlightMasksItem();
                        if (item == NULL)
                        {
                            TRACE_E(LOW_MEMORY);
                            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                            return TRUE;
                        }
                        HighlightMasks.Add(item);
                        item->Set(dispInfo->Buffer);
                        EditLB->SetItemData((INT_PTR)item);
                        PostMessage(HWindow, WM_COMMAND, MAKELPARAM(IDC_C_LIST, LBN_SELCHANGE), (LPARAM)EditLB->HWindow);
                    }
                    else
                    {
                        item = (CHighlightMasksItem*)dispInfo->ItemID;
                        item->Set(dispInfo->Buffer);
                    }

                    LoadMasks();
                    LoadColors();
                    EnableControls();
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                    return TRUE;
                }
                break;
            }
                /*
            case EDTLBN_MOVEITEM:
            {
              EDTLB_DISPINFO *dispInfo = (EDTLB_DISPINFO *)lParam;
              int index;
              EditLB->GetCurSel(index);
              int srcIndex = index;
              int dstIndex = index + (dispInfo->Up ? -1 : 1);

              char buf[sizeof(CHighlightMasksItem)];
              memcpy(buf, HighlightMasks[srcIndex], sizeof(CHighlightMasksItem));
              memcpy(HighlightMasks[srcIndex], HighlightMasks[dstIndex], sizeof(CHighlightMasksItem));
              memcpy(HighlightMasks[dstIndex], buf, sizeof(CHighlightMasksItem));

              SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);  // allow swapping
              return TRUE;
            }
*/
            case EDTLBN_MOVEITEM2:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                int index;
                EditLB->GetCurSel(index);
                int srcIndex = index;
                int dstIndex = dispInfo->NewIndex;

                char buf[sizeof(CHighlightMasksItem)];
                memcpy(buf, HighlightMasks[srcIndex], sizeof(CHighlightMasksItem));
                if (srcIndex < dstIndex)
                {
                    int i;
                    for (i = srcIndex; i < dstIndex; i++)
                        memcpy(HighlightMasks[i], HighlightMasks[i + 1], sizeof(CHighlightMasksItem));
                }
                else
                {
                    int i;
                    for (i = srcIndex; i > dstIndex; i--)
                        memcpy(HighlightMasks[i], HighlightMasks[i - 1], sizeof(CHighlightMasksItem));
                }
                memcpy(HighlightMasks[dstIndex], buf, sizeof(CHighlightMasksItem));

                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE); // allow change
                return TRUE;
            }

            case EDTLBN_DELETEITEM:
            {
                int index;
                EditLB->GetCurSel(index);
                HighlightMasks.Delete(index);
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE); // allow deletion
                return TRUE;
            }
            }
            break;
        }
        }
        break;
    }

    case WM_DRAWITEM:
    {
        int idCtrl = (int)wParam;
        if (idCtrl == IDC_C_LIST)
        {
            EditLB->OnDrawItem(lParam);
            return TRUE;
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageHistory
//

CCfgPageHistory::CCfgPageHistory()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_HISTORY, IDD_CFGPAGE_HISTORY, PSP_USETITLE, NULL)
{
}

void CCfgPageHistory::Transfer(CTransferInfo& ti)
{
    ti.CheckBox(IDC_HISTORY_SAVEHISTORY, Configuration.SaveHistory);
    ti.CheckBox(IDC_HISTORY_WORKDIRS, Configuration.SaveWorkDirs);
    ti.CheckBox(IDC_HISTORY_ENABLECMDLINE, Configuration.EnableCmdLineHistory);
    ti.CheckBox(IDC_HISTORY_SAVECMDLINE, Configuration.SaveCmdLineHistory);

    if (ti.Type == ttDataToWindow)
        EnableControls();
    else
        MainWindow->EditWindow->FillHistory();
}

void CCfgPageHistory::EnableControls()
{
    BOOL saveHistory = IsDlgButtonChecked(HWindow, IDC_HISTORY_SAVEHISTORY) == BST_CHECKED;
    if (!saveHistory)
    {
        CheckDlgButton(HWindow, IDC_HISTORY_WORKDIRS, BST_UNCHECKED);
    }
    EnableWindow(GetDlgItem(HWindow, IDC_HISTORY_WORKDIRS), saveHistory);
    BOOL enableCmdLineHistory = IsDlgButtonChecked(HWindow, IDC_HISTORY_ENABLECMDLINE) == BST_CHECKED;
    if (!saveHistory || !enableCmdLineHistory)
        CheckDlgButton(HWindow, IDC_HISTORY_SAVECMDLINE, BST_UNCHECKED);
    EnableWindow(GetDlgItem(HWindow, IDC_HISTORY_SAVECMDLINE), saveHistory && enableCmdLineHistory);
}

void CCfgPageHistory::OnClearHistory()
{
    // feature 454 (FR-042): the trees forget their remembered roots first, so the rescue path below
    // cannot bring a remembered expansion back on screen (and into the next save)
    if (MainWindow->LeftPanel != NULL)
        MainWindow->LeftPanel->TreeClearHistory();
    if (MainWindow->RightPanel != NULL)
        MainWindow->RightPanel->TreeClearHistory();

    // set panel paths to fixed (otherwise leaving the path could
    // immediately populate Alt+F12, etc.)
    if (MainWindow->LeftPanel != NULL)
        MainWindow->LeftPanel->ChangeToRescuePathOrFixedDrive(HWindow);
    if (MainWindow->RightPanel != NULL)
        MainWindow->RightPanel->ChangeToRescuePathOrFixedDrive(HWindow);

    // main window history (FileHistory, DirHistory)
    MainWindow->ClearHistory();

    // history from the configuration (SelectHistory, CopyHistory, EditHistory, ChangeDirHistory, FileListHistory)
    Configuration.ClearHistory();
    MainWindow->EditWindow->FillHistory();

    // Find dialog history including combobox of open windows
    ClearFindHistory(FALSE);

    // internal viewer history including combobox of open Find windows
    ClearViewerHistory(FALSE);

    // storage of selected names
    GlobalSelection.Clear();

    // history of both panels (PathHistory, FilterHistory, Selection)
    if (MainWindow->LeftPanel != NULL)
        MainWindow->LeftPanel->ClearHistory();
    if (MainWindow->RightPanel != NULL)
        MainWindow->RightPanel->ClearHistory();

    // clear history in all plugins (they remain loaded so that a subsequent
    // Save can remove data from the Registry)
    Plugins.ClearHistory(HWindow);

    // also clear the memory of recently used directories on individual drives
    InitDefaultDir();
}

INT_PTR
CCfgPageHistory::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDC_HISTORY_CLEARHISTORY:
        {
            if (SalMessageBox(HWindow, LoadStrU8(IDS_CLEARHISTORY_CNFRM), LoadStrU8(IDS_QUESTION),
                              MB_YESNO | MB_ICONQUESTION) == IDYES)
            {
                OnClearHistory();
                SalMessageBox(HWindow, LoadStrU8(IDS_HISTORY_WAS_CLEARED), LoadStrU8(IDS_INFOTITLE),
                              MB_OK | MB_ICONINFORMATION);
            }
            return 0;
        }

        case IDC_HISTORY_SAVEHISTORY:
        case IDC_HISTORY_ENABLECMDLINE:
        {
            EnableControls();
            break;
        }
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageCmdShell (feature 071: which program the Command Shell command opens)
//

CCfgPageCmdShell::CCfgPageCmdShell()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_CMDSHELL, IDD_CFGPAGE_CMDSHELL, PSP_USETITLE, NULL)
{
    for (int i = 0; i < sspCount; i++)
    {
        Found[i] = FALSE;
        FoundPath[i] = NULL;
    }
    LastPreset = sspCommandPrompt;
}

CCfgPageCmdShell::~CCfgPageCmdShell()
{
    for (int i = 0; i < sspCount; i++)
        free(FoundPath[i]);
}

void CCfgPageCmdShell::LocatePresets()
{
    char* buf = (char*)malloc(SAL_MAX_PATH_UTF8);
    for (int i = 0; i < sspCustom; i++)
    {
        free(FoundPath[i]);
        FoundPath[i] = NULL;
        Found[i] = buf != NULL && SalShellLocatePreset(i, NULL, buf, SAL_MAX_PATH_UTF8);
        if (Found[i])
            FoundPath[i] = DupStr(buf);
    }
    free(buf);
}

void CCfgPageCmdShell::FillPresetCombo()
{
    HWND combo = GetDlgItem(HWindow, IDC_CMDSHELL_PRESET);
    SendMessage(combo, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < sspCount; i++)
    {
        char text[1000];
        lstrcpyn(text, LoadStrU8(GetCommandShellPresetNameResID(i)), 600);
        if (i < sspCustom && !Found[i])
            lstrcat(text, LoadStrU8(IDS_CMDSHELL_NOTFOUND)); // visibly marked, refused by Validate
        SalSendTextU8(combo, CB_ADDSTRING, 0, text);
    }
}

int CCfgPageCmdShell::GetSelectedPreset()
{
    int sel = (int)SendDlgItemMessage(HWindow, IDC_CMDSHELL_PRESET, CB_GETCURSEL, 0, 0);
    return (sel < 0 || sel >= sspCount) ? sspCommandPrompt : sel;
}

void CCfgPageCmdShell::UpdateFoundAt()
{
    int sel = GetSelectedPreset();
    if (sel == sspCustom)
        SalSetDlgItemTextU8(HWindow, IDE_CMDSHELL_FOUNDAT, "");
    else if (Found[sel] && FoundPath[sel] != NULL)
        SalSetDlgItemTextU8(HWindow, IDE_CMDSHELL_FOUNDAT, FoundPath[sel]);
    else
        SalSetDlgItemTextU8(HWindow, IDE_CMDSHELL_FOUNDAT, LoadStrU8(IDS_CMDSHELL_NOTFOUNDTEXT));
}

void CCfgPageCmdShell::EnableControls()
{
    BOOL custom = GetSelectedPreset() == sspCustom;
    static const int customCtrls[] = {IDT_CMDSHELL_CUSTPROG, IDE_CMDSHELL_CUSTPROG, IDB_CMDSHELL_BROWSE,
                                      IDT_CMDSHELL_CUSTARGS, IDE_CMDSHELL_CUSTARGS, IDT_CMDSHELL_HINT};
    for (int i = 0; i < _countof(customCtrls); i++)
        EnableWindow(GetDlgItem(HWindow, customCtrls[i]), custom);
    EnableWindow(GetDlgItem(HWindow, IDT_CMDSHELL_FOUNDAT), !custom);
    EnableWindow(GetDlgItem(HWindow, IDE_CMDSHELL_FOUNDAT), !custom);
}

void CCfgPageCmdShell::OnPresetChanged()
{
    int sel = GetSelectedPreset();
    if (sel == sspCustom)
    {
        // pre-fill EMPTY Custom fields from the preset chosen until now, so a
        // preset is a starting point (e.g. add a Windows Terminal profile);
        // the user's own text is never overwritten
        if (LastPreset < sspCustom && Found[LastPreset] && FoundPath[LastPreset] != NULL &&
            GetWindowTextLength(GetDlgItem(HWindow, IDE_CMDSHELL_CUSTPROG)) == 0 &&
            GetWindowTextLength(GetDlgItem(HWindow, IDE_CMDSHELL_CUSTARGS)) == 0)
        {
            SalSetDlgItemTextU8(HWindow, IDE_CMDSHELL_CUSTPROG, FoundPath[LastPreset]);
            SalSetDlgItemTextU8(HWindow, IDE_CMDSHELL_CUSTARGS, SalShellPresetArguments(LastPreset));
        }
    }
    else
        LastPreset = sel;
    UpdateFoundAt();
    EnableControls();
}

void CCfgPageCmdShell::OnBrowse()
{
    // the wide common dialog, so a path outside the ANSI code page round-trips (own code, not
    // BrowseCommand(): this field takes paths longer than MAX_PATH)
    WCHAR* file = (WCHAR*)malloc(SAL_MAX_PATH_W * sizeof(WCHAR));
    char* u8 = (char*)malloc(SAL_MAX_PATH_UTF8);
    if (file == NULL || u8 == NULL)
    {
        TRACE_E(LOW_MEMORY);
        free(file);
        free(u8);
        return;
    }
    SalGetDlgItemTextU8(HWindow, IDE_CMDSHELL_CUSTPROG, u8, SAL_MAX_PATH_UTF8);
    if (SalU8ToW(u8, -1, file, SAL_MAX_PATH_W) == 0)
        file[0] = 0;

    WCHAR filter[512];
    lstrcpynW(filter, LoadStrW(IDS_EXEFILTER), _countof(filter));
    for (WCHAR* w = filter; *w != 0; w++) // '|' separated -> double-null terminated
        if (*w == L'|')
            *w = 0;
    WCHAR title[200];
    lstrcpynW(title, LoadStrW(IDS_CMDSHELL_BROWSETITLE), _countof(title));

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = HWindow;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = SAL_MAX_PATH_W;
    ofn.lpstrTitle = title;
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (SafeGetOpenFileNameW(&ofn))
    {
        if (SalWToU8(file, -1, u8, SAL_MAX_PATH_UTF8) != 0)
            SalSetDlgItemTextU8(HWindow, IDE_CMDSHELL_CUSTPROG, u8);
    }
    free(u8);
    free(file);
}

void CCfgPageCmdShell::Transfer(CTransferInfo& ti)
{
    HWND combo = GetDlgItem(HWindow, IDC_CMDSHELL_PRESET);
    if (ti.Type == ttDataToWindow)
    {
        int preset = Configuration.CommandShellPreset;
        if (preset < 0 || preset >= sspCount)
            preset = sspCommandPrompt;
        SendMessage(combo, CB_SETCURSEL, preset, 0);
        LastPreset = preset < sspCustom ? preset : sspCommandPrompt;
    }
    ti.EditLine(IDE_CMDSHELL_CUSTPROG, Configuration.CommandShellProgram, SAL_MAX_PATH_UTF8);
    ti.EditLine(IDE_CMDSHELL_CUSTARGS, Configuration.CommandShellArguments, SAL_SHELL_ARGS_MAX);
    if (ti.Type == ttDataToWindow)
    {
        // feature 524: the command line as Windows counts it (EditLine set the buffer's bytes as units)
        SendDlgItemMessageW(HWindow, IDE_CMDSHELL_CUSTARGS, EM_LIMITTEXT, SAL_MAX_PATH_W - 1, 0);
        UpdateFoundAt();
        EnableControls();
    }
    else
        Configuration.CommandShellPreset = GetSelectedPreset();
}

void CCfgPageCmdShell::Validate(CTransferInfo& ti)
{
    // feature 468: Transfer stores both fields whatever the preset - a program or arguments whose
    // UTF-8 form does not fit the configuration are refused, never stored (and run) cut
    if (!DlgItemTextFitsU8(HWindow, IDE_CMDSHELL_CUSTPROG, &ti, SAL_MAX_PATH_UTF8) ||
        !DlgItemTextFitsU8(HWindow, IDE_CMDSHELL_CUSTARGS, &ti, SAL_SHELL_ARGS_MAX, IDS_TEXTTOOLONG))
        return;
    int sel = GetSelectedPreset();
    if (sel < sspCustom)
    {
        if (!Found[sel]) // US3: a preset that is not installed cannot be confirmed
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_CMDSHELL_PRESETNOTFOUND), LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
            ti.ErrorOn(IDC_CMDSHELL_PRESET);
        }
        return;
    }

    char* text = (char*)malloc(SAL_MAX_PATH_UTF8 > SAL_SHELL_ARGS_MAX ? SAL_MAX_PATH_UTF8 : SAL_SHELL_ARGS_MAX);
    if (text == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    int errorPos1 = 0;
    int errorPos2 = -1;
    SalGetDlgItemTextU8(HWindow, IDE_CMDSHELL_CUSTPROG, text, SAL_MAX_PATH_UTF8);
    const char* s = text;
    while (*s == ' ')
        s++;
    BOOL ok;
    if (*s == 0)
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_CMDSHELL_PROGRAMREQUIRED), LoadStrU8(IDS_ERRORTITLE),
                      MB_OK | MB_ICONEXCLAMATION);
        ok = FALSE;
    }
    else
        ok = ValidateCommandFile(HWindow, text, errorPos1, errorPos2); // reports the bad variable itself
    if (!ok)
    {
        SetFocus(GetDlgItem(HWindow, IDE_CMDSHELL_CUSTPROG));
        SendDlgItemMessage(HWindow, IDE_CMDSHELL_CUSTPROG, EM_SETSEL, errorPos1, errorPos2);
        ti.ErrorOn(IDE_CMDSHELL_CUSTPROG);
    }
    else
    {
        SalGetDlgItemTextU8(HWindow, IDE_CMDSHELL_CUSTARGS, text, SAL_SHELL_ARGS_MAX);
        if (!ValidateCommandShellArguments(HWindow, text, errorPos1, errorPos2))
        {
            SetFocus(GetDlgItem(HWindow, IDE_CMDSHELL_CUSTARGS));
            SendDlgItemMessage(HWindow, IDE_CMDSHELL_CUSTARGS, EM_SETSEL, errorPos1, errorPos2);
            ti.ErrorOn(IDE_CMDSHELL_CUSTARGS);
        }
    }
    free(text);
}

INT_PTR
CCfgPageCmdShell::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        LocatePresets();
        FillPresetCombo();
        break; // the base class then transfers the configuration into the controls
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == IDC_CMDSHELL_PRESET && HIWORD(wParam) == CBN_SELCHANGE)
        {
            OnPresetChanged();
            return 0;
        }
        if (LOWORD(wParam) == IDB_CMDSHELL_BROWSE && HIWORD(wParam) == BN_CLICKED)
        {
            OnBrowse();
            return 0;
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

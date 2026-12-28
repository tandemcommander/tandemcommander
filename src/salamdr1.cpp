// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include <time.h>
//#ifdef MSVC_RUNTIME_CHECKS
#include <rtcapi.h>
//#endif // MSVC_RUNTIME_CHECKS

#include "allochan.h"
#include "menu.h"
#include "cfgdlg.h"
#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "updcheck.h" // feature 123
#include "updinstall.h" // feature 420
#include "mapi.h" // feature 544
#include "cfgimport.h" // feature 245
#include "shellib.h"
#include "worker.h"
#include "snooper.h"
#include "viewer.h"
#include "editwnd.h"
#include "find.h"
#include "zip.h"
#include "pack.h"
#include "arcmark.h" // feature 557
#include "cache.h"
#include "dialogs.h"
#include "gui.h"
#include "salinserts.h" // feature 127
#include "tasklist.h"
#include "common/sallonglimits.h" // feature 524
#include <uxtheme.h>
#include "common/saldllpath.h" // feature 560
#include <delayimp.h>          // feature 560
#include "olespy.h"
#include "plugreq111.h" // feature 449 (interface 111)
#include "geticon.h"
#include "logo.h"
#include "color.h"
#include "toolbar.h"

#include "svg.h"

extern "C"
{
#include "shexreg.h"
}
#include "salshlib.h"
#include "shiconov.h"
#include "jumplist.h"
#include "themes_palette.h"
#include "usermenu.h"
#include "execute.h"
#include "drivelst.h"
#include "viewnext.h" // feature 563

#pragma comment(linker, "/ENTRY:MyEntryPoint") // chceme vlastni vstupni bod do aplikace

#pragma comment(lib, "UxTheme.lib")

// zpristupnime si puvodni vstupni bod aplikace
extern "C" int WinMainCRTStartup();

#ifdef X64_STRESS_TEST

#define X64_STRESS_TEST_ALLOC_COUNT 1000

LPVOID X64StressTestPointers[X64_STRESS_TEST_ALLOC_COUNT];

void X64StressTestAlloc()
{
    // v teto chvili jiz loader nacetl EXE a RTL a v inicializaci RTL doslo k vytvoreni a alokaci heapu,
    // ktery lezi na adresach pod 4GB; abychom dalsi alokace vystrcili nahoru nad 4GB, muysime zabrat spodek
    // virtualni pameti a pak nasledne donutit RTL pomoci alokaci k rozsireni jeho heapu
    //
    // zabereme prostor ve virtualni pameti
    UINT64 vaAllocated = 0;
    _int64 allocSize[] = {10000000, 1000000, 100000, 10000, 1000, 100, 10, 1, 0};
    for (int i = 0; allocSize[i] != 0; i++)
        while (VirtualAlloc(0, allocSize[i], MEM_RESERVE, PAGE_NOACCESS) <= (LPVOID)(UINT_PTR)0x00000000ffffffff) // pri pristupu chceme exception a nechceme MEM_COMMIT, at zbytecne nezerem
            vaAllocated += allocSize[i];

    // nyni nafoukneme RTL heap
    UINT64 rtlAllocated = 0;
    _int64 rtlAllocSize[] = {10000000, 1000000, 100000, 10000, 1000, 100, 10, 1, 0};
    for (int i = 0; rtlAllocSize[i] != 0; i++)
        while (_malloc_dbg(rtlAllocSize[i], _CRT_BLOCK, __FILE__, __LINE__) <= (LPVOID)(UINT_PTR)0x00000000ffffffff)
            rtlAllocated += rtlAllocSize[i];

    // kontrola uspechu
    void* testNew = new char; // new jede pres alloc, ale radeji take overime
    if (testNew <= (LPVOID)(UINT_PTR)0x00000000ffffffff)
        SalWinMessageBoxU8(NULL, "new address <= 0x00000000ffffffff!\nPlease report this information at github.com/tandemcommander/tandemcommander/issues.", "X64_STRESS_TEST", MB_OK | MB_ICONEXCLAMATION);
    delete testNew;
}

#endif //X64_STRESS_TEST

// We want to be notified about SEH exceptions even on x64 Windows 7 SP1 and newer
// http://blog.paulbetts.org/index.php/2010/07/20/the-case-of-the-disappearing-onload-exception-user-mode-callback-exceptions-in-x64/
// http://connect.microsoft.com/VisualStudio/feedback/details/550944/hardware-exceptions-on-x64-machines-are-silently-caught-in-wndproc-messages
// http://support.microsoft.com/kb/976038
// (feature 079: moved here from the removed crash-reporter client; a no-op for the x64 build)
static void EnableExceptionsOn64()
{
    typedef BOOL(WINAPI * FSetProcessUserModeExceptionPolicy)(DWORD dwFlags);
    typedef BOOL(WINAPI * FGetProcessUserModeExceptionPolicy)(LPDWORD dwFlags);
    typedef BOOL(WINAPI * FIsWow64Process)(HANDLE, PBOOL);
#define PROCESS_CALLBACK_FILTER_ENABLED 0x1

    HINSTANCE hDLL = LoadLibraryExW(L"KERNEL32.DLL", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hDLL != NULL)
    {
        FIsWow64Process isWow64 = (FIsWow64Process)GetProcAddress(hDLL, "IsWow64Process");                                                      // Min: XP SP2
        FSetProcessUserModeExceptionPolicy set = (FSetProcessUserModeExceptionPolicy)GetProcAddress(hDLL, "SetProcessUserModeExceptionPolicy"); // Min: Vista with hotfix
        FGetProcessUserModeExceptionPolicy get = (FGetProcessUserModeExceptionPolicy)GetProcAddress(hDLL, "GetProcessUserModeExceptionPolicy"); // Min: Vista with hotfix
        if (isWow64 != NULL && set != NULL && get != NULL)
        {
            BOOL bIsWow64;
            if (isWow64(GetCurrentProcess(), &bIsWow64) && bIsWow64)
            {
                DWORD dwFlags;
                if (get(&dwFlags))
                    set(dwFlags & ~PROCESS_CALLBACK_FILTER_ENABLED);
            }
        }
        FreeLibrary(hDLL);
    }
}

// feature 560: the first thing the program does - from here on no library comes from the current folder
// or from a folder of PATH, also not one a plug-in or a component of Windows asks for by its bare name.
// What is left: System32 and folders added by AddDllDirectory. The program's folder is left out as
// well (saldllpath.h says why). (The static imports were loaded before this: /DEPENDENTLOADFLAG and
// src/manifest_release.xml keep them to System32.)
// The empty SetDllDirectory leaves the current folder out also for a caller that asks for the old
// search order; a started program does not inherit either of the two.
static void RestrictDllDirectories()
{
    SetDefaultDllDirectories(SAL_DLL_DEFAULT_DIRS);
    SetDllDirectoryW(L"");
}

// feature 560: the delay-loaded libraries (sal_base.props) are Windows' own - the helper would ask for
// them by the bare name; this names System32 itself, whatever the rules of the process are
static FARPROC WINAPI DelayLoadFromSystem32(unsigned int notify, PDelayLoadInfo info)
{
    if (notify != dliNotePreLoadLibrary)
        return NULL;
    WCHAR name[64]; // an ASCII name of the import table: "winhttp.dll"
    int i = 0;
    for (; info->szDll[i] != 0; i++)
    {
        if (i == _countof(name) - 1)
            return NULL; // never cut
        name[i] = (unsigned char)info->szDll[i];
    }
    name[i] = 0;
    return (FARPROC)LoadLibraryExW(name, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); // NULL: the helper tries itself
}

extern "C" const PfnDliHook __pfnDliNotifyHook2 = DelayLoadFromSystem32;

// nas vlastni vstupni bod, o ktery jsme si pozadali linker pomoci pragmy
int MyEntryPoint()
{
    RestrictDllDirectories();

#ifdef X64_STRESS_TEST
    // alokacema vyzereme spodni 4GB pameti, aby dalsi alokace mely ukazatele vetsi nez DWORD
    X64StressTestAlloc();
#endif //X64_STRESS_TEST

    int ret = 1; // error

    // feature 079: no crash-reporting helper process any more; the exception filter
    // registered by CCallStack writes the report and shows the closing message itself
    EnableExceptionsOn64();

    // zavolame puvodni entry point aplikace a spustime tim program
    ret = WinMainCRTStartup();

    // sem uz mi debugger nechodi, sestreli nas v RTL (testovano pod VC 2008 s nasim RTL)

    // koncime
    return ret;
}

BOOL SalamanderBusy = TRUE;       // je Salamander busy?
DWORD LastSalamanderIdleTime = 0; // GetTickCount() z okamziku, kdy SalamanderBusy naposledy presel na TRUE

int PasteLinkIsRunning = 0; // pokud je vetsi nez nula, probiha prave Past Shortcuts prikaz v jednom z panelu

BOOL CannotCloseSalMainWnd = FALSE; // TRUE = nesmi dojit k zavreni hlavniho okna

DWORD MainThreadID = -1;

int MenuNewExceptionHasOccured = 0;
int FGIExceptionHasOccured = 0;
int ICExceptionHasOccured = 0;
int QCMExceptionHasOccured = 0;
int OCUExceptionHasOccured = 0;
int GTDExceptionHasOccured = 0;
int SHLExceptionHasOccured = 0;
int RelExceptionHasOccured = 0;

char DecimalSeparator[16] = "."; // znaky vytazene ze systemu (UTF-8, feature 041)
int DecimalSeparatorLen = 1;     // delka v bajtech bez nuly na konci
char ThousandsSeparator[16] = " ";
int ThousandsSeparatorLen = 1;

BOOL WindowsXP64AndLater = FALSE;  // JRYFIXME - zrusit
BOOL WindowsVistaAndLater = FALSE; // JRYFIXME - zrusit
BOOL Windows7AndLater = FALSE;     // JRYFIXME - zrusit
BOOL Windows8AndLater = FALSE;
BOOL Windows8_1AndLater = FALSE;
BOOL Windows10AndLater = FALSE;

BOOL Windows64Bit = FALSE;

BOOL RunningAsAdmin = FALSE;

DWORD CCVerMajor = 0;
DWORD CCVerMinor = 0;

char ConfigurationName[SAL_MAX_PATH_UTF8]; // feature 524: any path Windows opens (was MAX_PATH bytes, a -c path was cut)
BOOL ConfigurationNameIgnoreIfNotExists = TRUE;

int StopRefresh = 0;

BOOL ExecCmdsOrUnloadMarkedPlugins = FALSE;
BOOL OpenPackOrUnpackDlgForMarkedPlugins = FALSE;

int StopIconRepaint = 0;
BOOL PostAllIconsRepaint = FALSE;

int StopStatusbarRepaint = 0;
BOOL PostStatusbarRepaint = FALSE;

int ChangeDirectoryAllowed = 0;
BOOL ChangeDirectoryRequest = FALSE;

BOOL SkipOneActivateRefresh = FALSE;

const char* DirColumnStr = NULL;
int DirColumnStrLen = 0;
const char* ColExtStr = NULL;
int ColExtStrLen = 0;
int TextEllipsisWidth = 0;
const char* ProgDlgHoursStr = NULL;
const char* ProgDlgMinutesStr = NULL;
const char* ProgDlgSecsStr = NULL;

char FolderTypeName[3 * 80 + 1] = ""; // UTF-8, SAL_FOLDER_TYPE_U8_MAX (feature 289)
int FolderTypeNameLen = 0;
const char* UpDirTypeName = NULL;
int UpDirTypeNameLen = 0;
const char* CommonFileTypeName = NULL;
int CommonFileTypeNameLen = 0;
const char* CommonFileTypeName2 = NULL;

char WindowsDirectory[MAX_PATH] = "";

// pro zajisteni uniku z odstranenych drivu na fixed drive (po vysunuti device - USB flash disk, atd.)
BOOL ChangeLeftPanelToFixedWhenIdleInProgress = FALSE; // TRUE = prave se meni cesta, nastaveni ChangeLeftPanelToFixedWhenIdle na TRUE je zbytecne
BOOL ChangeLeftPanelToFixedWhenIdle = FALSE;
BOOL ChangeRightPanelToFixedWhenIdleInProgress = FALSE; // TRUE = prave se meni cesta, nastaveni ChangeRightPanelToFixedWhenIdle na TRUE je zbytecne
BOOL ChangeRightPanelToFixedWhenIdle = FALSE;
BOOL OpenCfgToChangeIfPathIsInaccessibleGoTo = FALSE; // TRUE = v idle otevre konfiguraci na Drives a focusne "If path in panel is inaccessible, go to:"

char IsSLGIncomplete[ISSLGINCOMPLETE_SIZE]; // pokud je retezec prazdny, SLG je kompletne prelozene; jinak obsahuje URL na forum do sekce daneho jazyka

UINT TaskbarBtnCreatedMsg = 0;

// ****************************************************************************

C__MainWindowCS MainWindowCS;
BOOL CanDestroyMainWindow = FALSE;
CMainWindow* MainWindow = NULL;
CSalHeapString DropFSTargetPath; // feature 528, see fileswnd.h
CFilesWindow* DropSourcePanel = NULL;
BOOL OurClipDataObject = FALSE;
const char* SALCF_IDATAOBJECT = "SalIDataObject";
const char* SALCF_FAKE_REALPATH = "SalFakeRealPath";
const char* SALCF_FAKE_SRCTYPE = "SalFakeSrcType";
const char* SALCF_FAKE_SRCFSPATH = "SalFakeSrcFSPath";

const char* MAINWINDOW_NAME = "Tandem Commander";
const char* CMAINWINDOW_CLASSNAME = "TandemCommanderMainWindowVer01";
const char* SAVEBITS_CLASSNAME = "SalamanderSaveBits";
const char* SHELLEXECUTE_CLASSNAME = "SalamanderShellExecute";

CAssociations Associations; // asociace nactene z registry
CShares Shares;

char DefaultDir['Z' - 'A' + 1][SAL_MAX_PATH_UTF8];

HACCEL AccelTable1 = NULL;
HACCEL AccelTable2 = NULL;

HINSTANCE NtDLL = NULL;             // handle k ntdll.dll
HINSTANCE Shell32DLL = NULL;        // handle k shell32.dll (ikonky)
HINSTANCE ImageResDLL = NULL;       // handle k imageres.dll (ikonky - Vista)
HINSTANCE User32DLL = NULL;         // handle k user32.dll (DisableProcessWindowsGhosting)
HINSTANCE HLanguage = NULL;         // handle k jazykove zavislym resourcum (.SPL souboru)
char CurrentHelpDir[MAX_PATH] = ""; // po prvnim pouziti helpu je zde cesta do adresare helpu (umisteni vsech .chm souboru)
WORD LanguageID = 0;                // language-id .SPL souboru

char OpenReadmeInNotepad[SAL_MAX_PATH_UTF8]; // pouziva se jen pri spusteni z instalaku: jmeno souboru, ktere mame v IDLE otevrit v notepadu (spustit notepad)

BOOL UseCustomPanelFont = FALSE;
HFONT Font = NULL;
HFONT FontUL = NULL;
LOGFONT LogFont;
int FontCharHeight = 0;
int FontCharAvgWidth = 7; // feature 454

HBRUSH HNormalBkBrush = NULL;
HBRUSH HFocusedBkBrush = NULL;
HBRUSH HSelectedBkBrush = NULL;
HBRUSH HFocSelBkBrush = NULL;
HBRUSH HDialogBrush = NULL;
HBRUSH HButtonTextBrush = NULL;
HBRUSH HDitherBrush = NULL;
HBRUSH HActiveCaptionBrush = NULL;
HBRUSH HInactiveCaptionBrush = NULL;

HBRUSH HMenuSelectedBkBrush = NULL;
HBRUSH HMenuSelectedTextBrush = NULL;
HBRUSH HMenuHilightBrush = NULL;
HBRUSH HMenuGrayTextBrush = NULL;

BOOL RebuildThemeChromeBrushes(); // feature 028: defined below ReleaseConstGraphics

HPEN HActiveNormalPen = NULL; // pera pro ramecek kolem polozky
HPEN HActiveSelectedPen = NULL;
HPEN HInactiveNormalPen = NULL;
HPEN HInactiveSelectedPen = NULL;

HPEN HThumbnailNormalPen = NULL; // pera pro ramecek kolem thumbnail
HPEN HThumbnailFucsedPen = NULL;
HPEN HThumbnailSelectedPen = NULL;
HPEN HThumbnailFocSelPen = NULL;

HPEN BtnShadowPen = NULL;
HPEN BtnHilightPen = NULL;
HPEN Btn3DLightPen = NULL;
HPEN BtnFacePen = NULL;
HPEN WndFramePen = NULL;
HPEN WndPen = NULL;
HBITMAP HFilter = NULL;
HBITMAP HHeaderSort = NULL;

HIMAGELIST HBottomTBImageList = NULL;
HIMAGELIST HHotBottomTBImageList = NULL;

CBitmap ItemBitmap;

HBITMAP HUpDownBitmap = NULL;
HBITMAP HZoomBitmap = NULL;

//HBITMAP HWorkerBitmap = NULL;

int SystemDPI = 0; // feature 536: the DPI of the main window (saldpi.h); read it with GetSystemDPI()
int IconSizes[] = {16, 32, 48}; // of the main window (SystemDPI)
int IconLRFlags = 0;
HICON HSharedOverlays[] = {0};
HICON HShortcutOverlays[] = {0};
HICON HSlowFileOverlays[] = {0};
CIconList* SimpleIconLists[] = {0};
CIconList* ThrobberFrames = NULL;
CIconList* LockFrames = NULL; // pro jednoduchost deklaruji a nacitam jako throbber

HICON HGroupIcon = NULL;
HICON HFavoritIcon = NULL;
HICON HHotPathIcons[HOT_PATH_ICON_COUNT] = {0}; // feature 047: [0] aliases HFavoritIcon
HICON HSlowFileIcon = NULL;

RGBQUAD ColorTable[256] = {0};

DWORD MouseHoverTime = 0;

SYSTEMTIME SalamanderStartSystemTime = {0}; // cas startu Salamandera (GetSystemTime)

BOOL WaitForESCReleaseBeforeTestingESC = FALSE; // ma se cekat na pusteni ESC pred zacatkem listovani cesty v panelu?

int SPACE_WIDTH = 10;

const char* LOW_MEMORY = "Low memory.";

BOOL DragFullWindows = TRUE;

CWindowQueue ViewerWindowQueue("Internal Viewers");

CFindSetDialog GlobalFindDialog(NULL /* ignored */, 0 /* ignored */, 0 /* ignored */);

CNames GlobalSelection;
CDirectorySizesHolder DirectorySizesHolder;

HWND PluginProgressDialog = NULL;
HWND PluginMsgBoxParent = NULL;

BOOL CriticalShutdown = FALSE;
BOOL UnattendedClose = FALSE; // feature 080, see consts.h

HANDLE SalOpenFileMapping = NULL;
void* SalOpenSharedMem = NULL;

// mutex pro synchronizaci load/save do Registry (dva procesy najednou nemuzou, ma to neblahe vysledky)
CLoadSaveToRegistryMutex LoadSaveToRegistryMutex;

BOOL IsNotAlphaNorNum[256]; // pole TRUE/FALSE pro znaky (TRUE = neni pismeno ani cislice)
BOOL IsAlpha[256];          // pole TRUE/FALSE pro znaky (TRUE = pismeno)

// defaultni useruv charset pro fonty; pod W2K+ uz by stacilo DEFAULT_CHARSET
//
// Pod WinXP lze v regionalnim nastaveni zvolit jako default napriklad cestinu,
// ale na zalozce Advanced nenainstalovat ceske fotny. Potom pri konstrukci
// fontu s kodovanim UserCharset operacni system vrati font s uplne
// jinym nazvem (face name), hlavne aby mel pozadovane kodovani. Proto je DULEZITE pri
// specifikaci parametru fontu spravne zvolit promennou lfPitchAndFamily,
// kde si lze volit mezi FF_SWISS a FF_ROMAN fonty (bezpatkove/patkove).
int UserCharset = DEFAULT_CHARSET;

DWORD AllocationGranularity = 1; // granularita alokaci (potreba pro pouzivani souboru mapovanych do pameti)

#ifdef USE_BETA_EXPIRATION_DATE

// urcuje prvni den, kdy uz tato beta/PB verze nepobezi
// beta/PB verze 4.0 beta 1 pojede pouze do 1. unora 2020
//                                 YEAR  MONTH DAY
SYSTEMTIME BETA_EXPIRATION_DATE = {2020, 2, 0, 1, 0, 0, 0, 0};
#endif // USE_BETA_EXPIRATION_DATE

//******************************************************************************
//
// Rizeni Idle processingu (CMainWindow::OnEnterIdle)
//

BOOL IdleRefreshStates = TRUE;  // na uvod nechame nastavit promenne
BOOL IdleForceRefresh = FALSE;  // vyradi cache Enabler*
BOOL IdleCheckClipboard = TRUE; // koukneme taky na clipboard
BOOL IdleClipCheckIsRetry = FALSE;      // feature 375
int IdleClipCheckRetries = 0;           // feature 375
BOOL IdleClipCheckRetryPending = FALSE; // feature 375
BOOL IdleClipCheckLastBusy = FALSE;     // feature 375

DWORD EnablerUpDir = FALSE;
DWORD EnablerRootDir = FALSE;
DWORD EnablerForward = FALSE;
DWORD EnablerBackward = FALSE;
DWORD EnablerFileOnDisk = FALSE;
DWORD EnablerLeftFileOnDisk = FALSE;
DWORD EnablerRightFileOnDisk = FALSE;
DWORD EnablerFileOnDiskOrArchive = FALSE;
DWORD EnablerFileOrDirLinkOnDisk = FALSE;
DWORD EnablerFiles = FALSE;
DWORD EnablerFilesOnDisk = FALSE;
DWORD EnablerFilesOnDiskCompress = FALSE;
DWORD EnablerFilesOnDiskEncrypt = FALSE;
DWORD EnablerFilesOnDiskOrArchive = FALSE;
DWORD EnablerOccupiedSpace = FALSE;
DWORD EnablerFilesCopy = FALSE;
DWORD EnablerFilesMove = FALSE;
DWORD EnablerFilesDelete = FALSE;
DWORD EnablerFileDir = FALSE;
DWORD EnablerFileDirANDSelected = FALSE;
DWORD EnablerQuickRename = FALSE;
DWORD EnablerOnDisk = FALSE;
DWORD EnablerCalcDirSizes = FALSE;
DWORD EnablerPasteFiles = FALSE;
DWORD EnablerPastePath = FALSE;
DWORD EnablerPasteLinks = FALSE;
DWORD EnablerPasteSimpleFiles = FALSE;
DWORD EnablerPasteDefEffect = FALSE;
DWORD EnablerPasteFilesToArcOrFS = FALSE;
DWORD EnablerPaste = FALSE;
DWORD EnablerPasteLinksOnDisk = FALSE;
DWORD EnablerSelected = FALSE;
DWORD EnablerUnselected = FALSE;
DWORD EnablerHiddenNames = FALSE;
DWORD EnablerSelectionStored = FALSE;
DWORD EnablerGlobalSelStored = FALSE;
DWORD EnablerSelGotoPrev = FALSE;
DWORD EnablerSelGotoNext = FALSE;
DWORD EnablerLeftUpDir = FALSE;
DWORD EnablerRightUpDir = FALSE;
DWORD EnablerLeftRootDir = FALSE;
DWORD EnablerRightRootDir = FALSE;
DWORD EnablerLeftForward = FALSE;
DWORD EnablerRightForward = FALSE;
DWORD EnablerLeftBackward = FALSE;
DWORD EnablerRightBackward = FALSE;
DWORD EnablerFileHistory = FALSE;
DWORD EnablerDirHistory = FALSE;
DWORD EnablerCustomizeLeftView = FALSE;
DWORD EnablerCustomizeRightView = FALSE;
DWORD EnablerDriveInfo = FALSE;
DWORD EnablerCreateDir = FALSE;
DWORD EnablerViewFile = FALSE;
DWORD EnablerChangeAttrs = FALSE;
DWORD EnablerShowProperties = FALSE;
DWORD EnablerItemsContextMenu = FALSE;
DWORD EnablerOpenActiveFolder = FALSE;
DWORD EnablerPermissions = FALSE;
DWORD EnablerCompareDirs = TRUE; // feature 454

COLORREF* CurrentColors = SalamanderColors;

// feature 028: the scheme selected in configuration (what CurrentColors used
// to be); CurrentColors now derives from it via UpdateCurrentColorsForTheme()
COLORREF* SchemeColors = SalamanderColors;

COLORREF UserColors[NUMBER_OF_COLORS];

SALCOLOR ViewerColors[NUMBER_OF_VIEWERCOLORS] =
    {
        RGBF(0, 0, 0, SCF_DEFAULT),       // VIEWER_FG_NORMAL
        RGBF(255, 255, 255, SCF_DEFAULT), // VIEWER_BK_NORMAL
        RGBF(255, 255, 255, SCF_DEFAULT), // VIEWER_FG_SELECTED
        RGBF(0, 0, 0, SCF_DEFAULT),       // VIEWER_BK_SELECTED
};

// feature 028: viewer draw sites read CurrentViewerColors so the Dark theme
// can substitute DarkViewerColors without touching the user's ViewerColors
SALCOLOR* CurrentViewerColors = ViewerColors;

// feature 028: built-in Dark theme viewer palette; no SCF_DEFAULT flags
// (UpdateDefaultColors must never resolve these to light system colors);
// data lives in common/themes_palette.h (shared with saltests)
SALCOLOR DarkViewerColors[NUMBER_OF_VIEWERCOLORS] =
    {
#define THEME_VIEWER_ENTRY(name, r, g, b) RGBF(r, g, b, 0),
        THEME_DARK_VIEWER_COLORS(THEME_VIEWER_ENTRY)
#undef THEME_VIEWER_ENTRY
};

namespace
{
    // compile-time check: the palette list order matches the index defines
    constexpr bool DarkViewerColorsOrderOk()
    {
#define THEME_VIEWER_INDEX(name, r, g, b) name,
        const int order[] = {THEME_DARK_VIEWER_COLORS(THEME_VIEWER_INDEX)};
#undef THEME_VIEWER_INDEX
        for (int i = 0; i < (int)(sizeof(order) / sizeof(order[0])); i++)
            if (order[i] != i)
                return false;
        return sizeof(order) / sizeof(order[0]) == NUMBER_OF_VIEWERCOLORS;
    }
    static_assert(DarkViewerColorsOrderOk(), "themes_palette.h viewer list must match consts.h indexes");
} // namespace

COLORREF SalamanderColors[NUMBER_OF_COLORS] =
    {
        // barvy pera pro ramecek kolem polozky
        RGBF(0, 0, 0, SCF_DEFAULT),       // FOCUS_ACTIVE_NORMAL
        RGBF(0, 0, 0, SCF_DEFAULT),       // FOCUS_ACTIVE_SELECTED
        RGBF(128, 128, 128, 0),           // FOCUS_FG_INACTIVE_NORMAL
        RGBF(128, 128, 128, 0),           // FOCUS_FG_INACTIVE_SELECTED
        RGBF(255, 255, 255, SCF_DEFAULT), // FOCUS_BK_INACTIVE_NORMAL
        RGBF(255, 255, 255, SCF_DEFAULT), // FOCUS_BK_INACTIVE_SELECTED

        // barvy textu polozek v panelu
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_NORMAL
        RGBF(255, 0, 0, 0),         // ITEM_FG_SELECTED
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_FOCUSED
        RGBF(255, 0, 0, 0),         // ITEM_FG_FOCSEL
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_HIGHLIGHT

        // barvy pozadi polozek v panelu
        RGBF(255, 255, 255, SCF_DEFAULT), // ITEM_BK_NORMAL
        RGBF(255, 255, 255, SCF_DEFAULT), // ITEM_BK_SELECTED
        RGBF(232, 232, 232, 0),           // ITEM_BK_FOCUSED
        RGBF(232, 232, 232, 0),           // ITEM_BK_FOCSEL
        RGBF(0, 0, 0, SCF_DEFAULT),       // ITEM_BK_HIGHLIGHT

        // barvy pro blend ikonek
        RGBF(255, 128, 128, SCF_DEFAULT), // ICON_BLEND_SELECTED
        RGBF(128, 128, 128, 0),           // ICON_BLEND_FOCUSED
        RGBF(255, 0, 0, 0),               // ICON_BLEND_FOCSEL

        // barvy progress bary
        RGBF(0, 0, 192, SCF_DEFAULT),     // PROGRESS_FG_NORMAL
        RGBF(255, 255, 255, SCF_DEFAULT), // PROGRESS_FG_SELECTED
        RGBF(255, 255, 255, SCF_DEFAULT), // PROGRESS_BK_NORMAL
        RGBF(0, 0, 192, SCF_DEFAULT),     // PROGRESS_BK_SELECTED

        // barvy hot polozek
        RGBF(0, 0, 255, SCF_DEFAULT),     // HOT_PANEL
        RGBF(128, 128, 128, SCF_DEFAULT), // HOT_ACTIVE
        RGBF(128, 128, 128, SCF_DEFAULT), // HOT_INACTIVE

        // barvy titulku panelu
        RGBF(255, 255, 255, SCF_DEFAULT), // ACTIVE_CAPTION_FG
        RGBF(0, 0, 128, SCF_DEFAULT),     // ACTIVE_CAPTION_BK
        RGBF(255, 255, 255, SCF_DEFAULT), // INACTIVE_CAPTION_FG
        RGBF(128, 128, 128, SCF_DEFAULT), // INACTIVE_CAPTION_BK

        // barvy pera pro ramecek kolem thumbnails
        RGBF(192, 192, 192, 0), // THUMBNAIL_FRAME_NORMAL
        RGBF(0, 0, 0, 0),       // THUMBNAIL_FRAME_FOCUSED
        RGBF(255, 0, 0, 0),     // THUMBNAIL_FRAME_SELECTED
        RGBF(128, 0, 0, 0),     // THUMBNAIL_FRAME_FOCSEL
};

COLORREF ExplorerColors[NUMBER_OF_COLORS] =
    {
        // barvy pera pro ramecek kolem polozky
        RGBF(0, 0, 0, SCF_DEFAULT),       // FOCUS_ACTIVE_NORMAL
        RGBF(255, 255, 0, 0),             // FOCUS_ACTIVE_SELECTED
        RGBF(128, 128, 128, 0),           // FOCUS_FG_INACTIVE_NORMAL
        RGBF(0, 0, 128, 0),               // FOCUS_FG_INACTIVE_SELECTED
        RGBF(255, 255, 255, SCF_DEFAULT), // FOCUS_BK_INACTIVE_NORMAL
        RGBF(255, 255, 0, 0),             // FOCUS_BK_INACTIVE_SELECTED

        // barvy textu polozek v panelu
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_NORMAL
        RGBF(255, 255, 255, 0),     // ITEM_FG_SELECTED
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_FOCUSED
        RGBF(255, 255, 255, 0),     // ITEM_FG_FOCSEL
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_HIGHLIGHT

        // barvy pozadi polozek v panelu
        RGBF(255, 255, 255, SCF_DEFAULT), // ITEM_BK_NORMAL
        RGBF(0, 0, 128, 0),               // ITEM_BK_SELECTED
        RGBF(232, 232, 232, 0),           // ITEM_BK_FOCUSED
        RGBF(0, 0, 128, 0),               // ITEM_BK_FOCSEL
        RGBF(0, 0, 0, SCF_DEFAULT),       // ITEM_BK_HIGHLIGHT

        // barvy pro blend ikonek
        RGBF(0, 0, 128, SCF_DEFAULT), // ICON_BLEND_SELECTED
        RGBF(128, 128, 128, 0),       // ICON_BLEND_FOCUSED
        RGBF(0, 0, 128, 0),           // ICON_BLEND_FOCSEL

        // barvy progress bary
        RGBF(0, 0, 192, SCF_DEFAULT),     // PROGRESS_FG_NORMAL
        RGBF(255, 255, 255, SCF_DEFAULT), // PROGRESS_FG_SELECTED
        RGBF(255, 255, 255, SCF_DEFAULT), // PROGRESS_BK_NORMAL
        RGBF(0, 0, 192, SCF_DEFAULT),     // PROGRESS_BK_SELECTED

        // barvy hot polozek
        RGBF(0, 0, 255, SCF_DEFAULT),     // HOT_PANEL
        RGBF(128, 128, 128, SCF_DEFAULT), // HOT_ACTIVE
        RGBF(128, 128, 128, SCF_DEFAULT), // HOT_INACTIVE

        // barvy titulku panelu
        RGBF(255, 255, 255, SCF_DEFAULT), // ACTIVE_CAPTION_FG
        RGBF(0, 0, 128, SCF_DEFAULT),     // ACTIVE_CAPTION_BK
        RGBF(255, 255, 255, SCF_DEFAULT), // INACTIVE_CAPTION_FG
        RGBF(128, 128, 128, SCF_DEFAULT), // INACTIVE_CAPTION_BK

        // barvy pera pro ramecek kolem thumbnails
        RGBF(192, 192, 192, 0), // THUMBNAIL_FRAME_NORMAL
        RGBF(0, 0, 128, 0),     // THUMBNAIL_FRAME_FOCUSED
        RGBF(0, 0, 128, 0),     // THUMBNAIL_FRAME_SELECTED
        RGBF(0, 0, 128, 0),     // THUMBNAIL_FRAME_FOCSEL
};

COLORREF NortonColors[NUMBER_OF_COLORS] =
    {
        // barvy pera pro ramecek kolem polozky
        RGBF(0, 128, 128, 0), // FOCUS_ACTIVE_NORMAL
        RGBF(0, 128, 128, 0), // FOCUS_ACTIVE_SELECTED
        RGBF(0, 128, 128, 0), // FOCUS_FG_INACTIVE_NORMAL
        RGBF(0, 128, 128, 0), // FOCUS_FG_INACTIVE_SELECTED
        RGBF(0, 0, 128, 0),   // FOCUS_BK_INACTIVE_NORMAL
        RGBF(0, 0, 128, 0),   // FOCUS_BK_INACTIVE_SELECTED

        // barvy textu polozek v panelu
        RGBF(0, 255, 255, 0),       // ITEM_FG_NORMAL
        RGBF(255, 255, 0, 0),       // ITEM_FG_SELECTED
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_FOCUSED
        RGBF(255, 255, 0, 0),       // ITEM_FG_FOCSEL
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_HIGHLIGHT

        // barvy pozadi polozek v panelu
        RGBF(0, 0, 128, 0),         // ITEM_BK_NORMAL
        RGBF(0, 0, 128, 0),         // ITEM_BK_SELECTED
        RGBF(0, 128, 128, 0),       // ITEM_BK_FOCUSED
        RGBF(0, 128, 128, 0),       // ITEM_BK_FOCSEL
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_BK_HIGHLIGHT

        // barvy pro blend ikonek
        RGBF(255, 255, 0, SCF_DEFAULT), // ICON_BLEND_SELECTED
        RGBF(128, 128, 128, 0),         // ICON_BLEND_FOCUSED
        RGBF(255, 255, 0, 0),           // ICON_BLEND_FOCSEL

        // barvy progress bary
        RGBF(0, 0, 192, SCF_DEFAULT),     // PROGRESS_FG_NORMAL
        RGBF(255, 255, 255, SCF_DEFAULT), // PROGRESS_FG_SELECTED
        RGBF(255, 255, 255, SCF_DEFAULT), // PROGRESS_BK_NORMAL
        RGBF(0, 0, 192, SCF_DEFAULT),     // PROGRESS_BK_SELECTED

        // barvy hot polozek
        RGBF(0, 0, 255, SCF_DEFAULT),     // HOT_PANEL
        RGBF(128, 128, 128, SCF_DEFAULT), // HOT_ACTIVE
        RGBF(128, 128, 128, SCF_DEFAULT), // HOT_INACTIVE

        // barvy titulku panelu
        RGBF(255, 255, 255, SCF_DEFAULT), // ACTIVE_CAPTION_FG
        RGBF(0, 0, 128, SCF_DEFAULT),     // ACTIVE_CAPTION_BK
        RGBF(255, 255, 255, SCF_DEFAULT), // INACTIVE_CAPTION_FG
        RGBF(128, 128, 128, SCF_DEFAULT), // INACTIVE_CAPTION_BK

        // barvy pera pro ramecek kolem thumbnails
        RGBF(192, 192, 192, 0), // THUMBNAIL_FRAME_NORMAL
        RGBF(0, 128, 128, 0),   // THUMBNAIL_FRAME_FOCUSED
        RGBF(255, 255, 0, 0),   // THUMBNAIL_FRAME_SELECTED
        RGBF(255, 255, 0, 0),   // THUMBNAIL_FRAME_FOCSEL
};

COLORREF NavigatorColors[NUMBER_OF_COLORS] =
    {
        // barvy pera pro ramecek kolem polozky
        RGBF(0, 128, 128, 0), // FOCUS_ACTIVE_NORMAL
        RGBF(0, 128, 128, 0), // FOCUS_ACTIVE_SELECTED
        RGBF(0, 128, 128, 0), // FOCUS_FG_INACTIVE_NORMAL
        RGBF(0, 128, 128, 0), // FOCUS_FG_INACTIVE_SELECTED
        RGBF(0, 0, 128, 0),   // FOCUS_BK_INACTIVE_NORMAL
        RGBF(0, 0, 128, 0),   // FOCUS_BK_INACTIVE_SELECTED

        // barvy textu polozek v panelu
        RGBF(255, 255, 255, 0),     // ITEM_FG_NORMAL
        RGBF(255, 255, 0, 0),       // ITEM_FG_SELECTED
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_FOCUSED
        RGBF(255, 255, 0, 0),       // ITEM_FG_FOCSEL
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_FG_HIGHLIGHT

        // barvy pozadi polozek v panelu
        RGBF(80, 80, 80, 0),        // ITEM_BK_NORMAL
        RGBF(80, 80, 80, 0),        // ITEM_BK_SELECTED
        RGBF(0, 128, 128, 0),       // ITEM_BK_FOCUSED
        RGBF(0, 128, 128, 0),       // ITEM_BK_FOCSEL
        RGBF(0, 0, 0, SCF_DEFAULT), // ITEM_BK_HIGHLIGHT

        // barvy pro blend ikonek
        RGBF(255, 255, 0, SCF_DEFAULT), // ICON_BLEND_SELECTED
        RGBF(128, 128, 128, 0),         // ICON_BLEND_FOCUSED
        RGBF(255, 255, 0, 0),           // ICON_BLEND_FOCSEL

        // barvy progress bary
        RGBF(0, 0, 192, SCF_DEFAULT),     // PROGRESS_FG_NORMAL
        RGBF(255, 255, 255, SCF_DEFAULT), // PROGRESS_FG_SELECTED
        RGBF(255, 255, 255, SCF_DEFAULT), // PROGRESS_BK_NORMAL
        RGBF(0, 0, 192, SCF_DEFAULT),     // PROGRESS_BK_SELECTED

        // barvy hot polozek
        RGBF(0, 0, 255, SCF_DEFAULT),     // HOT_PANEL
        RGBF(173, 182, 205, SCF_DEFAULT), // HOT_ACTIVE
        RGBF(212, 212, 212, SCF_DEFAULT), // HOT_INACTIVE

        // barvy titulku panelu
        RGBF(255, 255, 255, SCF_DEFAULT), // ACTIVE_CAPTION_FG
        RGBF(0, 0, 128, SCF_DEFAULT),     // ACTIVE_CAPTION_BK
        RGBF(255, 255, 255, SCF_DEFAULT), // INACTIVE_CAPTION_FG
        RGBF(128, 128, 128, SCF_DEFAULT), // INACTIVE_CAPTION_BK

        // barvy pera pro ramecek kolem thumbnails
        RGBF(192, 192, 192, 0), // THUMBNAIL_FRAME_NORMAL
        RGBF(0, 128, 128, 0),   // THUMBNAIL_FRAME_FOCUSED
        RGBF(255, 255, 0, 0),   // THUMBNAIL_FRAME_SELECTED
        RGBF(255, 255, 0, 0),   // THUMBNAIL_FRAME_FOCSEL
};

// feature 028: built-in Dark theme panel palette (Salamander scheme semantics
// transposed to dark surfaces, specs/028-visual-themes/data-model.md, sec. 4);
// intentionally no SCF_DEFAULT flags anywhere: UpdateDefaultColors would
// otherwise overwrite the entries with light system colors
COLORREF DarkColors[NUMBER_OF_COLORS] =
    {
#define THEME_PANEL_ENTRY(name, r, g, b) RGBF(r, g, b, 0),
        THEME_DARK_PANEL_COLORS(THEME_PANEL_ENTRY)
#undef THEME_PANEL_ENTRY
};

namespace
{
    // compile-time check: the palette list order matches the index defines
    constexpr bool DarkColorsOrderOk()
    {
#define THEME_PANEL_INDEX(name, r, g, b) name,
        const int order[] = {THEME_DARK_PANEL_COLORS(THEME_PANEL_INDEX)};
#undef THEME_PANEL_INDEX
        for (int i = 0; i < (int)(sizeof(order) / sizeof(order[0])); i++)
            if (order[i] != i)
                return false;
        return sizeof(order) / sizeof(order[0]) == NUMBER_OF_COLORS;
    }
    static_assert(DarkColorsOrderOk(), "themes_palette.h panel list must match consts.h indexes");
} // namespace

COLORREF CustomColors[NUMBER_OF_CUSTOMCOLORS] =
    {
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
        RGB(255, 255, 255),
};

//*****************************************************************************
//
// CRC32
//

static DWORD Crc32Tab[256];
static BOOL Crc32TabInitialized = FALSE;

void MakeCrc32Table(DWORD* crcTab)
{
    DWORD c;
    DWORD poly = 0xedb88320L; //polynomial exclusive-or pattern

    /*
  // generate crc polonomial, using precomputed poly should be faster
  // terms of polynomial defining this crc (except x^32):
  static const Byte p[] = {0,1,2,4,5,7,8,10,11,12,16,22,23,26};

  // make exclusive-or pattern from polynomial (0xedb88320L)
  poly = 0L;
  for (n = 0; n < sizeof(p)/sizeof(Byte); n++)
    poly |= 1L << (31 - p[n]);
*/
    int n;
    for (n = 0; n < 256; n++)
    {
        c = (UINT32)n;

        int k;
        for (k = 0; k < 8; k++)
            c = c & 1 ? poly ^ (c >> 1) : c >> 1;

        crcTab[n] = c;
    }
}

DWORD UpdateCrc32(const void* buffer, DWORD count, DWORD crcVal)
{
    CALL_STACK_MESSAGE_NONE

    if (buffer == NULL)
        return 0;

    if (!Crc32TabInitialized)
    {
        MakeCrc32Table(Crc32Tab);
        Crc32TabInitialized = TRUE;
    }

    BYTE* p = (BYTE*)buffer;
    DWORD c = crcVal ^ 0xFFFFFFFF;

    if (count)
        do
        {
            c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
        } while (--count);

    // Honza: meril jsem nasledujici optimalizace a nemaji zadny vyznam;
    // jedina sance by bylo prepsani do ASM a cteni pameti po DWORDech,
    // ze kterych by pak bylo mozne vyzobavat jednotlive bajty;
    // pri soucasnem nastaveni release verze neni prekladac schopen tuto
    // optimalizaci provest za nas.
    /*
  int remain = count % 8;
  count -= remain;
  while (remain)
  {
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    remain--;
  }
  while (count)
  {
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    count -= 8;
  }
*/
    /*
  int remain = count % 4;
  count -= remain;
  while (remain > 0)
  {
    c = Crc32Tab[((int)c ^ (*p++)) & 0xff] ^ (c >> 8);
    remain--;
  }


  DWORD *pdw = (DWORD*)p;
  DWORD dw;
  while (count > 0)
  {
    dw = *pdw++;
    c = Crc32Tab[((int)c ^ ((BYTE)(dw))) & 0xFF] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ ((BYTE)(dw >> 8))) & 0xFF] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ ((BYTE)(dw >> 16))) & 0xFF] ^ (c >> 8);
    c = Crc32Tab[((int)c ^ ((BYTE)(dw >> 24))) & 0xFF] ^ (c >> 8);
    count -= 4;
  }
*/
    return c ^ 0xFFFFFFFF; /* (instead of ~c for 64-bit machines) */
}

BOOL IsRemoteSession(void)
{
    return GetSystemMetrics(SM_REMOTESESSION);
}

// ****************************************************************************

BOOL SalamanderIsNotBusy(DWORD* lastIdleTime)
{
    // k SalamanderBusy a k LastSalamanderIdleTime se chodi bez kritickych sekci, nevadi,
    // protoze jsou to DWORDy a tudiz nemuzou byt "rozpracovane" pri switchnuti kontextu
    // (vzdy je tam stara nebo nova hodnota, nic jineho nehrozi)
    if (lastIdleTime != NULL)
        *lastIdleTime = LastSalamanderIdleTime;
    if (!SalamanderBusy)
        return TRUE;
    DWORD oldLastIdleTime = LastSalamanderIdleTime;
    if (GetTickCount() - oldLastIdleTime <= 100)                                   // pokud neni SalamanderBusy uz prilis dlouho (napr. otevreny modalni dialog)
        Sleep(100);                                                                // pockame jestli se SalamanderBusy nezmeni
    return !SalamanderBusy || (int)(LastSalamanderIdleTime - oldLastIdleTime) > 0; // neni "busy" nebo aspon osciluje
}

BOOL InitPreloadedStrings()
{
    DirColumnStr = DupStr(LoadStrU8(IDS_DIRCOLUMN));
    DirColumnStrLen = lstrlen(DirColumnStr);

    ColExtStr = DupStr(LoadStrU8(IDS_COLUMN_NAME_EXT));
    ColExtStrLen = lstrlen(ColExtStr);

    UpDirTypeName = DupStr(LoadStrU8(IDS_UPDIRTYPENAME)); // UTF-8: the panel draws it as UTF-8 (feature 289)
    UpDirTypeNameLen = lstrlen(UpDirTypeName);

    CommonFileTypeName = DupStr(LoadStrU8(IDS_COMMONFILETYPE));
    CommonFileTypeNameLen = lstrlen(CommonFileTypeName);
    CommonFileTypeName2 = DupStr(LoadStrU8(IDS_COMMONFILETYPE2));

    ProgDlgHoursStr = DupStr(LoadStrCodePage(IDS_PROGDLGHOURS)); // code-page text: for the old services of the interface
    ProgDlgMinutesStr = DupStr(LoadStrCodePage(IDS_PROGDLGMINUTES)); // code-page text: for the old services of the interface
    ProgDlgSecsStr = DupStr(LoadStrCodePage(IDS_PROGDLGSECS)); // code-page text: for the old services of the interface

    return TRUE;
}

void ReleasePreloadedStrings()
{
    if (DirColumnStr != NULL)
        free((void*)DirColumnStr);
    if (ColExtStr != NULL)
        free((void*)ColExtStr);

    if (UpDirTypeName != NULL)
        free((void*)UpDirTypeName);

    if (CommonFileTypeName != NULL)
        free((void*)CommonFileTypeName);
    if (CommonFileTypeName2 != NULL)
        free((void*)CommonFileTypeName2);

    if (ProgDlgHoursStr != NULL)
        free((void*)ProgDlgHoursStr);
    if (ProgDlgMinutesStr != NULL)
        free((void*)ProgDlgMinutesStr);
    if (ProgDlgSecsStr != NULL)
        free((void*)ProgDlgSecsStr);

    DirColumnStr = NULL;
    ColExtStr = NULL;

    UpDirTypeName = NULL;

    CommonFileTypeName = NULL;
    CommonFileTypeName2 = NULL;

    ProgDlgHoursStr = NULL;
    ProgDlgMinutesStr = NULL;
    ProgDlgSecsStr = NULL;
}

// ****************************************************************************

void InitLocales()
{
    int i;
    for (i = 0; i < 256; i++)
    {
        IsNotAlphaNorNum[i] = !IsCharAlphaNumeric((char)i);
        IsAlpha[i] = IsCharAlpha((char)i);
    }

    // feature 041: read as UTF-8. The Czech thousands separator is a
    // non-breaking space, which in the legacy ANSI form is a lone 0xA0 byte --
    // invalid UTF-8. Splicing it into a number made every string built around
    // that number invalid, and the information line then drew the file name
    // next to it through the byte-wise fallback path as mojibake.
    if ((DecimalSeparatorLen = SalGetLocaleInfoU8(LOCALE_USER_DEFAULT, LOCALE_SDECIMAL,
                                                  DecimalSeparator, _countof(DecimalSeparator))) == 0)
    {
        strcpy(DecimalSeparator, ".");
        DecimalSeparatorLen = 1;
    }
    else
    {
        DecimalSeparatorLen--;
        DecimalSeparator[DecimalSeparatorLen] = 0; // posychrujeme nulu na konci
    }

    // NumberToStr() writes into a caller buffer of 50 bytes (see consts.h), and
    // a 20-digit number carries 6 separators. Anything longer than 4 bytes --
    // more than one character in UTF-8 -- could overflow that, so refuse it and
    // keep the default rather than truncate a multi-byte sequence in half.
    if ((ThousandsSeparatorLen = SalGetLocaleInfoU8(LOCALE_USER_DEFAULT, LOCALE_STHOUSAND,
                                                    ThousandsSeparator, _countof(ThousandsSeparator))) == 0 ||
        ThousandsSeparatorLen - 1 > 4)
    {
        strcpy(ThousandsSeparator, " ");
        ThousandsSeparatorLen = 1;
    }
    else
    {
        ThousandsSeparatorLen--;
        ThousandsSeparator[ThousandsSeparatorLen] = 0; // posychrujeme nulu na konci
    }
}

// ****************************************************************************

HICON GetFileOrPathIconAux(const char* path, BOOL large, BOOL isDir)
{
    __try
    {
        SHFILEINFO shi;
        if (!GetFileIcon(path, FALSE, &shi.hIcon, large ? ICONSIZE_32 : ICONSIZE_16, TRUE, isDir))
            shi.hIcon = NULL;
        //Presli jsme na vlastni implementaci (mensi pametova narocnost, fungujici XOR ikonky)
        //shi.hIcon = NULL;
        //SHGetFileInfo(path, 0, &shi, sizeof(shi),
        //              SHGFI_ICON | SHGFI_SHELLICONSIZE | (large ? 0 : SHGFI_SMALLICON));
        // pridame handle na 'shi.hIcon' do HANDLES
        if (shi.hIcon != NULL)
            HANDLES_ADD(__htIcon, __hoLoadImage, shi.hIcon);
        return shi.hIcon;
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 13))
    {
        FGIExceptionHasOccured++;
    }
    return NULL;
}

HICON GetDriveIcon(const char* root, UINT type, BOOL accessible, BOOL large)
{
    CALL_STACK_MESSAGE5("GetDriveIcon(%s, %u, %d, %d)", root, type, accessible, large);
    if (GetActiveIconSet() == SAL_ICONSET_FLUENT)
    {
        // feature 416: Fluent 2 draws the drive types with its own SVGs (a removable drive without a
        // shell call on the medium); a missing set file falls back to the Classic icon below
        BOOL systemDrive = FALSE;
        if (type == DRIVE_FIXED && root != NULL && root[0] != 0 && root[1] == ':')
        {
            char win[MAX_PATH];
            if (SalGetWindowsDirectoryU8(win, MAX_PATH) && win[1] == ':' && win[0] == root[0])
                systemDrive = TRUE;
        }
        HICON fluent = CreateSetSVGIcon(SalIconSetFluentDriveName(type, accessible != FALSE, systemDrive != FALSE),
                                        SAL_ICONSET_FLUENT, IconSizes[large ? ICONSIZE_32 : ICONSIZE_16]);
        if (fluent != NULL)
            return fluent;
    }
    int id;
    switch (type)
    {
    case DRIVE_REMOVABLE: // ikonky 3.5, 5.25
    {
        HICON i = GetFileOrPathIconAux(root, large, TRUE);
        if (i != NULL)
            return i;
        id = 28; // 3 1/2 " mechanika
        break;
    }

    case DRIVE_REMOTE:
        id = (accessible ? 33 : 31);
        break;
    case DRIVE_CDROM:
        id = 30;
        break;
    case DRIVE_RAMDISK:
        id = 34;
        break;

    default:
    {
        id = 32;
        if (type == DRIVE_FIXED && root[1] == ':')
        {
            char win[MAX_PATH];
            if (SalGetWindowsDirectoryU8(win, MAX_PATH) && win[1] == ':' && win[0] == root[0])
                id = 36;
        }
        break;
    }
    }
    int iconSize = IconSizes[large ? ICONSIZE_32 : ICONSIZE_16];
    return SalLoadIcon(ImageResDLL, id, iconSize);

    // JRYFIXME - prozkoumat jestli neni IconLRFlags na zruseni? (W7+)

    /* JRYFIXME - grepnout plosne zdrojaky na LoadImage / IMAGE_ICON
  return (HICON)HANDLES(LoadImage(ImageResDLL, MAKEINTRESOURCE(id), IMAGE_ICON,
                                  large ? ICON32_CX : ICON16_CX,
                                  large ? ICON32_CX : ICON16_CX,
                                  IconLRFlags));
  */
}

int GraphicsIconSet = SAL_ICONSET_FLUENT; // feature 416: the set the current image lists were built with

HICON LoadSetIconOr(const char* fluentName, HINSTANCE hDLL, int id, int iconSize)
{
    // feature 416: Fluent 2's icon when the set is active and has the file, else the Classic one
    if (fluentName != NULL && GetActiveIconSet() == SAL_ICONSET_FLUENT)
    {
        HICON fluent = CreateSetSVGIcon(fluentName, SAL_ICONSET_FLUENT, iconSize);
        if (fluent != NULL)
            return fluent;
    }
    return SalLoadIcon(hDLL, id, iconSize);
}

// feature 417: the gray copy of 'icon' (destroyed here) by the rule of the plug-ins' gray icon lists
// (CIconList::CreateAsCopy(.., TRUE): each pixel's brightness, alpha kept); NULL on a failure
static HICON PluginSetIconToGray(HICON icon, int size)
{
    HICON gray = NULL;
    CIconList src;
    CIconList dst;
    if (src.Create(size, size, 1) && src.ReplaceIcon(0, icon) && dst.CreateAsCopy(&src, TRUE))
        gray = dst.GetIcon(0, TRUE);
    HANDLES(DestroyIcon(icon));
    return gray;
}

HICON CreatePluginSetIcon(const char* dllName, int size, BOOL gray, BOOL fsIcon)
{
    // feature 417: only Fluent 2 has plug-in icons, only for a plug-in shipped with the program
    if (GetActiveIconSet() != SAL_ICONSET_FLUENT)
        return NULL;
    const char* id = SalIconSetPluginId(dllName);
    if (id == NULL || (fsIcon && !SalIconSetPluginFSIconIsIdentity(id)))
        return NULL;
    HICON icon = CreateSetPluginSVGIcon(id, size);
    if (icon != NULL && gray)
        icon = PluginSetIconToGray(icon, size);
    return icon;
}

HICON CreatePluginSetDefaultIcon(BOOL fs, int size, BOOL gray)
{
    if (GetActiveIconSet() != SAL_ICONSET_FLUENT)
        return NULL;
    HICON icon = CreateSetPluginSVGIcon(fs ? SAL_ICONSET_NAME_PLUGINFS : SAL_ICONSET_NAME_PLUGIN, size);
    if (icon != NULL && gray)
        icon = PluginSetIconToGray(icon, size);
    return icon;
}

BOOL PluginHasSetIcon(const char* dllName)
{
    if (GetActiveIconSet() != SAL_ICONSET_FLUENT)
        return FALSE;
    const char* id = SalIconSetPluginId(dllName);
    if (id == NULL)
        return FALSE;
    char dir[SAL_MODULE_PATH_U8];
    char path[SAL_MODULE_PATH_U8];
    if (!SalGetModuleDirU8(NULL, dir, 3 * MAX_PATH))
        return FALSE;
    // the files the drawing reads (SalIconSetChooseSource): the dark variant in the Dark theme, else the
    // standard file (review 1: a Dark install with only the dark file showed the icon on the bar, none in menus)
    if (IsDarkThemeActive() && SalIconSetBuildPluginPath(path, _countof(path), dir, SAL_ICONSET_FLUENT, true, id) &&
        SalGetFileAttributes(path) != INVALID_FILE_ATTRIBUTES)
        return TRUE;
    return SalIconSetBuildPluginPath(path, _countof(path), dir, SAL_ICONSET_FLUENT, false, id) &&
           SalGetFileAttributes(path) != INVALID_FILE_ATTRIBUTES; // UTF-8 path, read wide (salfileio.h)
}

HICON SalLoadIcon(HINSTANCE hDLL, int id, int iconSize)
{
    //return (HICON)HANDLES(LoadImage(hDLL, MAKEINTRESOURCE(id), IMAGE_ICON, iconSize, iconSize, IconLRFlags));
    HICON hIcon = NULL; // LoadIconWithScaleDown does not document writing the out param on failure
    LoadIconWithScaleDown(hDLL, MAKEINTRESOURCEW(id), iconSize, iconSize, &hIcon);
    HANDLES_ADD(__htIcon, __hoLoadImage, hIcon);
    return hIcon;
}

// ****************************************************************************

char* BuildName(char* path, char* name, char* dosName, BOOL* skip, BOOL* skipAll, const char* sourcePath,
                BOOL nameTooLong)
{
    if (skip != NULL)
        *skip = FALSE;
    int l1 = (int)strlen(path); // je vzdy na stacku ...
    int l2, len = l1;
    if (name != NULL)
    {
        l2 = (int)strlen(name);
        len += l2;
        if (path[l1 - 1] != '\\')
            len++;
        // feature 012: the result is heap-allocated and consumed by the
        // long-path Sal* file APIs, so full paths up to SAL_MAX_PATH_UTF8 are
        // built (was capped at MAX_PATH, which refused every file operation in
        // a long-path directory); the DOS-name fallback stays only as the
        // last-resort fit for the extended limit
        if (len >= SAL_MAX_PATH_UTF8 && dosName != NULL)
        {
            int l3 = (int)strlen(dosName);
            if (len - l2 + l3 < SAL_MAX_PATH_UTF8)
            {
                len = len - l2 + l3;
                name = dosName;
                l2 = l3;
            }
        }
    }
    if (len >= SAL_MAX_PATH_UTF8 || nameTooLong) // feature 141: or the caller's name did not fit
    {
        // feature 141: the text is built on the heap - a name of up to 765 bytes filled the fixed
        // buffer and the line with the path was lost; the fixed buffer serves only when memory is low
        char textBuf[2 * MAX_PATH + 100];
        CSalHeapString heapText; // freed on every way out of this block
        const char* text = textBuf;
        if (heapText.Printf(LoadStrU8(IDS_NAMEISTOOLONG), name, path)) // UTF-8 template: the composed text is UTF-8 (feature 127)
            text = heapText.Text();
        else
        {
            _snprintf_s(textBuf, _TRUNCATE, LoadStrU8(IDS_NAMEISTOOLONG), name, path);
            SalU8TrimIncompleteTail(textBuf); // a cut text ends at a whole character (feature 127)
        }

        if (skip != NULL)
        {
            if (skipAll == NULL || !*skipAll)
            {
                MSGBOXEX_PARAMS params;
                memset(&params, 0, sizeof(params));
                params.HParent = MainWindow->HWindow;
                params.Flags = MSGBOXEX_YESNOOKCANCEL | MB_ICONEXCLAMATION | MSGBOXEX_DEFBUTTON3 | MSGBOXEX_SILENT;
                params.Caption = LoadStrU8(IDS_ERRORTITLE);
                params.Text = text;
                char aliasBtnNames[200];
                /* slouzi pro skript export_mnu.py, ktery generuje salmenu.mnu pro Translator
   nechame pro tlacitka msgboxu resit kolize hotkeys tim, ze simulujeme, ze jde o menu
MENU_TEMPLATE_ITEM MsgBoxButtons[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_MSGBOXBTN_SKIP
  {MNTT_IT, IDS_MSGBOXBTN_SKIPALL
  {MNTT_IT, IDS_MSGBOXBTN_FOCUS
  {MNTT_PE, 0
};
*/
                sprintf(aliasBtnNames, "%d\t%s\t%d\t%s\t%d\t%s",
                        DIALOG_YES, LoadStrU8(IDS_MSGBOXBTN_SKIP),
                        DIALOG_NO, LoadStrU8(IDS_MSGBOXBTN_SKIPALL),
                        DIALOG_OK, LoadStrU8(IDS_MSGBOXBTN_FOCUS));
                params.AliasBtnNames = aliasBtnNames;
                int msgRes = SalMessageBoxEx(&params);
                if (msgRes == DIALOG_YES /* Skip */ || msgRes == DIALOG_NO /* Skip All */)
                    *skip = TRUE;
                if (msgRes == DIALOG_NO /* Skip All */ && skipAll != NULL)
                    *skipAll = TRUE;
                if (msgRes == DIALOG_OK /* Focus */)
                    MainWindow->PostFocusNameInPanel(PANEL_SOURCE, sourcePath, name);
            }
            else
                *skip = TRUE;
        }
        else
        {
            SalMessageBox(MainWindow->HWindow, text, LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
        }
        return NULL;
    }
    char* txt = (char*)malloc(len + 1);
    if (txt == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return txt;
    }
    if (name != NULL)
    {
        memmove(txt, path, l1);
        if (path[l1 - 1] != '\\')
            txt[l1++] = '\\';
        memmove(txt + l1, name, l2 + 1);
    }
    else
        memmove(txt, path, l1 + 1);
    return txt;
}

// ****************************************************************************

BOOL HasTheSameRootPath(const char* path1, const char* path2)
{
    if (LowerCase[path1[0]] == LowerCase[path2[0]] && path1[1] == path2[1])
    {
        if (path1[1] == ':')
            return TRUE; // stejny root normal ("c:\path") cesty
        else
        {
            if (path1[0] == '\\' && path1[1] == '\\') // oboji UNC
            {
                const char* s1 = path1 + 2;
                const char* s2 = path2 + 2;
                while (*s1 != 0 && *s1 != '\\')
                {
                    if (LowerCase[*s1] == LowerCase[*s2])
                    {
                        s1++;
                        s2++;
                    }
                    else
                        break; // ruzne masiny
                }
                if (*s1 != 0 && *s1++ == *s2++) // preskok '\\'
                {
                    while (*s1 != 0 && *s1 != '\\')
                    {
                        if (LowerCase[*s1] == LowerCase[*s2])
                        {
                            s1++;
                            s2++;
                        }
                        else
                            break; // ruzne disky
                    }
                    return (*s1 == 0 && (*s2 == 0 || *s2 == '\\')) || *s1 == *s2 ||
                           (*s2 == 0 && (*s1 == 0 || *s1 == '\\'));
                }
            }
        }
    }
    return FALSE;
}

// ****************************************************************************

BOOL HasTheSameRootPathAndVolume(const char* p1, const char* p2)
{
    CALL_STACK_MESSAGE3("HasTheSameRootPathAndVolume(%s, %s)", p1, p2);

    BOOL ret = FALSE;
    if (HasTheSameRootPath(p1, p2))
    {
        char root[SAL_ROOT_PATH_SIZE];
        char p1Volume[100] = "1";
        char p2Volume[100] = "2";
        // feature 525: the whole paths (they were cut at MAX_PATH bytes: a mount point beyond the cut
        // was not seen)
        CSalMaxPathBuffer ourPath;
        CSalMaxPathBuffer resPath;
        CSalMaxPathBuffer p1NetPath;
        CSalMaxPathBuffer p2NetPath;
        if (ourPath == NULL || resPath == NULL || p1NetPath == NULL || p2NetPath == NULL ||
            (int)strlen(p1) >= resPath.Size())
        {
            TRACE_E(LOW_MEMORY);
            return FALSE; // cannot tell: different volumes (copy + delete works on both)
        }
        ret = TRUE;
        strcpy(resPath, p1);
        ResolveSubsts(resPath, resPath.Size());
        GetRootPath(root, resPath, _countof(root));
        if (!IsUNCPath(root) && SalGetDriveTypeU8(root) == DRIVE_FIXED) // reparse pointy ma smysl hledat jen na fixed discich
        {
            // pokud nejde o root cestu, zkusime jeste traverzovat po reparse pointech
            BOOL cutPathIsPossible = TRUE;
            ResolveLocalPathWithReparsePoints(ourPath, p1, &cutPathIsPossible, NULL, NULL, NULL, NULL, p1NetPath, ourPath.Size());

            if (p1NetPath[0] == 0) // ze sitove cesty volume ziskat nelze, nebudeme se ani snazit
            {
                while (!SalGetVolumeNameForVolumeMountPointU8(ourPath, p1Volume, 100)) // feature 519: wide (UTF-8 path)
                {
                    if (!cutPathIsPossible || !CutDirectory(ourPath))
                    {
                        // feature 301: a subst drive whose target does not fit SAL_MAX_PATH_UTF8 (ResolveSubsts
                        // left the path unresolved) - the volume from the whole wide target
                        if (!GetSubstPathVolume(p1, NULL, 0, p1Volume, 100))
                            strcpy(p1Volume, "fail"); // ani root nevratil uspech, neocekavane (bohuzel se deje na substenych discich pod W2K - ladeno u Bachaalany - pri selhani na obou cestach vracime SHODU, protoze je pravdepodobnejsi)
                        break;
                    }
                    SalPathAddBackslash(ourPath, ourPath.Size());
                }
            }

            // pokud jsme pod W2K a nejde o root cestu, zkusime jeste traverzovat po reparse pointech
            cutPathIsPossible = TRUE;
            ResolveLocalPathWithReparsePoints(ourPath, p2, &cutPathIsPossible, NULL, NULL, NULL, NULL, p2NetPath, ourPath.Size());

            if ((p1NetPath[0] == 0) != (p2NetPath[0] == 0) || // pokud je jen jedna z cest sitova nebo
                p1NetPath[0] != 0 && !HasTheSameRootPath(p1NetPath, p2NetPath))
                ret = FALSE; // nemaji stejny root, ohlasime ruzne volumy (na sitovych cestach nelze overit volumy)

            if (p2NetPath[0] == 0 && ret) // ze sitove cesty volume ziskat nelze, nebudeme se ani snazit + pokud uz je rozhodnuto, tez se nebudeme snazit
            {
                while (!SalGetVolumeNameForVolumeMountPointU8(ourPath, p2Volume, 100)) // feature 519: wide (UTF-8 path)
                {
                    if (!cutPathIsPossible || !CutDirectory(ourPath))
                    {
                        // feature 301: a subst drive whose target does not fit SAL_MAX_PATH_UTF8 (ResolveSubsts
                        // left the path unresolved) - the volume from the whole wide target
                        if (!GetSubstPathVolume(p2, NULL, 0, p2Volume, 100))
                            strcpy(p2Volume, "fail"); // ani root nevratil uspech, neocekavane (bohuzel se deje na substenych discich pod W2K - ladeno u Bachaalany - pri selhani na obou cestach vracime SHODU, protoze je pravdepodobnejsi)
                        break;
                    }
                    SalPathAddBackslash(ourPath, ourPath.Size());
                }
                if (strcmp(p1Volume, p2Volume) != 0)
                    ret = FALSE;
            }
        }
    }
    return ret;
}

// ****************************************************************************

BOOL PathsAreOnTheSameVolume(const char* path1, const char* path2, BOOL* resIsOnlyEstimation)
{
    char root1[SAL_ROOT_PATH_SIZE];
    char root2[SAL_ROOT_PATH_SIZE];
    // feature 525: the whole paths (they were cut at MAX_PATH bytes and the answer given as certain)
    CSalMaxPathBuffer ourPath;
    CSalMaxPathBuffer path1NetPath;
    CSalMaxPathBuffer path2NetPath;
    if (resIsOnlyEstimation != NULL)
        *resIsOnlyEstimation = TRUE;
    if (ourPath == NULL || path1NetPath == NULL || path2NetPath == NULL ||
        (int)strlen(path1) >= ourPath.Size() || (int)strlen(path2) >= ourPath.Size())
    {
        TRACE_E("PathsAreOnTheSameVolume(): low memory or too long path");
        return HasTheSameRootPath(path1, path2); // only an estimation, as when no volume can be read
    }
    strcpy(ourPath, path1);
    ResolveSubsts(ourPath, ourPath.Size());
    GetRootPath(root1, ourPath, _countof(root1));
    strcpy(ourPath, path2);
    ResolveSubsts(ourPath, ourPath.Size());
    GetRootPath(root2, ourPath, _countof(root2));
    BOOL ret = TRUE;
    BOOL trySimpleTest = TRUE;
    if (!IsUNCPath(path1) && !IsUNCPath(path2)) // svazky na UNC cestach nema smysl resit
    {
        char p1Volume[100] = "1";
        char p2Volume[100] = "2";
        UINT drvType1 = SalGetDriveTypeU8(root1);
        UINT drvType2 = SalGetDriveTypeU8(root2);
        if (drvType1 != DRIVE_REMOTE && drvType2 != DRIVE_REMOTE) // krome site je sance zjistit "volume name"
        {
            BOOL cutPathIsPossible = TRUE;
            path1NetPath[0] = 0;         // sitova cesta, na kterou vede aktualni (posledni) lokalni symlink v ceste
            if (drvType1 == DRIVE_FIXED) // reparse pointy ma smysl hledat jen na fixed discich
            {
                // pokud jsme pod W2K a nejde o root cestu, zkusime jeste traverzovat po reparse pointech
                ResolveLocalPathWithReparsePoints(ourPath, path1, &cutPathIsPossible, NULL, NULL, NULL, NULL, path1NetPath, ourPath.Size());
            }
            else
                strcpy(ourPath, root1);
            int numOfGetVolNamesFailed = 0;
            if (path1NetPath[0] == 0) // ze sitove cesty "volume name" ziskat nelze, nebudeme se ani snazit
            {
                while (!SalGetVolumeNameForVolumeMountPointU8(ourPath, p1Volume, 100)) // feature 519: wide (UTF-8 path)
                {
                    if (!cutPathIsPossible || !CutDirectory(ourPath))
                    { // ani root nevratil uspech, neocekavane (bohuzel se deje na substenych discich pod W2K - ladeno u Bachaalany - pri selhani na obou cestach se stejnymi rooty vracime SHODU, protoze je pravdepodobnejsi)
                        // feature 301: a subst drive whose target does not fit SAL_MAX_PATH_UTF8 - the volume from the whole wide target
                        if (!GetSubstPathVolume(path1, NULL, 0, p1Volume, 100))
                            numOfGetVolNamesFailed++;
                        break;
                    }
                    SalPathAddBackslash(ourPath, ourPath.Size());
                }
            }

            cutPathIsPossible = TRUE;
            path2NetPath[0] = 0;         // sitova cesta, na kterou vede aktualni (posledni) lokalni symlink v ceste
            if (drvType2 == DRIVE_FIXED) // reparse pointy ma smysl hledat jen na fixed discich
            {
                // pokud jsme pod W2K a nejde o root cestu, zkusime jeste traverzovat po reparse pointech
                ResolveLocalPathWithReparsePoints(ourPath, path2, &cutPathIsPossible, NULL, NULL, NULL, NULL, path2NetPath, ourPath.Size());
            }
            else
                strcpy(ourPath, root2);
            if (path2NetPath[0] == 0) // ze sitove cesty "volume name" ziskat nelze, nebudeme se ani snazit
            {
                if (path1NetPath[0] == 0)
                {
                    while (!SalGetVolumeNameForVolumeMountPointU8(ourPath, p2Volume, 100)) // feature 519: wide (UTF-8 path)
                    {
                        if (!cutPathIsPossible || !CutDirectory(ourPath))
                        { // ani root nevratil uspech, neocekavane (bohuzel se deje na substenych discich pod W2K - ladeno u Bachaalany - pri selhani na obou cestach se stejnymi rooty vracime SHODU, protoze je pravdepodobnejsi)
                            // feature 301: as for path1
                            if (!GetSubstPathVolume(path2, NULL, 0, p2Volume, 100))
                                numOfGetVolNamesFailed++;
                            break;
                        }
                        SalPathAddBackslash(ourPath, ourPath.Size());
                    }
                    if (numOfGetVolNamesFailed != 2)
                    {
                        if (numOfGetVolNamesFailed == 0 && resIsOnlyEstimation != NULL)
                            *resIsOnlyEstimation = FALSE; // jediny pripad, kdy jsme si jisty vysledkem je, kdyz se podarilo ziskat "volume name" z obou cest (zaroven tak nemohly byt sitove)
                        if (numOfGetVolNamesFailed == 1 || strcmp(p1Volume, p2Volume) != 0)
                            ret = FALSE; // povedl se ziskat jen jeden "volume name", takze nejde o stejne svazky (a pokud ano, nejsme schopny to zjistit - mozna pokud slo o selhani kvuli SUBSTu, dalo by se to resit resolvnutim cilove cesty ze SUBSTu)
                        trySimpleTest = FALSE;
                    }
                }
                else // sitova je jen jedna cesta, nejde o stejne svazky (a pokud ano, nejsme schopny to zjistit)
                {
                    ret = FALSE;
                    trySimpleTest = FALSE;
                }
            }
            else
            {
                if (path1NetPath[0] != 0) // srovname rooty sitovych cest
                {
                    GetRootPath(root1, path1NetPath, _countof(root1));
                    GetRootPath(root2, path2NetPath, _countof(root2));
                }
                else // sitova je jen jedna cesta, nejde o stejne svazky (a pokud ano, nejsme schopny to zjistit)
                {
                    ret = FALSE;
                    trySimpleTest = FALSE;
                }
            }
        }
    }

    if (trySimpleTest) // zkusime jen jestli se shoduji root-cesty (sitove cesty + vse na NT)
    {
        ret = _stricmp(root1, root2) == 0;

        if (resIsOnlyEstimation != NULL)
        {
            strcpy(path1NetPath, path1);
            strcpy(path2NetPath, path2);
            if (ResolveSubsts(path1NetPath, path1NetPath.Size()) && ResolveSubsts(path2NetPath, path2NetPath.Size()))
            {
                if (IsTheSamePath(path1NetPath, path2NetPath))
                    *resIsOnlyEstimation = FALSE; // stejne cesty = urcite i stejne svazky
            }
        }
    }
    return ret;
}

// ****************************************************************************

BOOL IsTheSamePath(const char* path1, const char* path2)
{
    if (*path1 == '\\')
        path1++;
    if (*path2 == '\\')
        path2++;
    while (*path1 != 0 && LowerCase[*path1] == LowerCase[*path2])
    {
        path1++;
        path2++;
    }
    if (*path1 == '\\')
        path1++;
    if (*path2 == '\\')
        path2++;
    return *path1 == 0 && *path2 == 0;
}

// ****************************************************************************

int CommonPrefixLength(const char* path1, const char* path2)
{
    const char* lastBackslash = path1;
    int backslashCount = 0;
    int sameCount = 0;
    const char* s1 = path1;
    const char* s2 = path2;
    while (*s1 != 0 && *s2 != 0 && LowerCase[*s1] == LowerCase[*s2])
    {
        if (*s1 == '\\')
        {
            lastBackslash = s1;
            backslashCount++;
        }
        s1++;
        s2++;
    }

    if (s1 - path1 < 3)
        return 0;

    if (*s1 == 0 && *s2 == '\\' || *s1 == '\\' && *s2 == 0 ||
        *s1 == 0 && *s2 == 0 && *(s1 - 1) != '\\')
    {
        lastBackslash = s1; // tento terminator nebude v lastBackslash
        backslashCount++;
    }

    if (path1[1] == ':')
    {
        // klasicka cesta
        if (path1[2] != '\\')
            return 0;

        // osetrim specialni pripad: u root cesty musime vratit delku i s posledni zpetnym lomitkem
        if (lastBackslash - path1 < 3)
            return 3;

        return (int)(lastBackslash - path1);
    }
    else
    {
        // UNC cesta
        if (path1[0] != '\\' || path1[1] != '\\')
            return 0;
        if (backslashCount < 4) // cesta musi mit tvar "\\masina\share"
            return 0;

        return (int)(lastBackslash - path1);
    }
}

// ****************************************************************************

BOOL SalPathIsPrefix(const char* prefix, const char* path)
{
    int commonLen = CommonPrefixLength(prefix, path);
    if (commonLen == 0)
        return FALSE;

    int prefixLen = (int)strlen(prefix);
    if (prefixLen < 3)
        return FALSE;

    // CommonPrefixLength nam vratila delku bez posledniho zpetneho lomitka (pokud neslo o root path)
    // pokud nas prefix ma koncove zpetne lomitko, musim ho zahodit
    if (prefixLen > 3 && prefix[prefixLen - 1] == '\\')
        prefixLen--;

    return (commonLen == prefixLen);
}

// ****************************************************************************

BOOL IsDirError(DWORD err)
{
    return err == ERROR_NETWORK_ACCESS_DENIED ||
           err == ERROR_ACCESS_DENIED ||
           err == ERROR_SECTOR_NOT_FOUND ||
           err == ERROR_SHARING_VIOLATION ||
           err == ERROR_BAD_PATHNAME ||
           err == ERROR_FILE_NOT_FOUND ||
           err == ERROR_PATH_NOT_FOUND ||
           err == ERROR_INVALID_NAME ||   // je-li hacek v ceste na anglickych Windows, hlasi se tato chyba misto ERROR_PATH_NOT_FOUND
           err == ERROR_INVALID_FUNCTION; // hlasilo jednomu chlapikovi na WinXP na sitovem disku Y: v okamziku, kdy Salam pristupoval na cestu, ktera jiz neexistovala (nedoslo tak ke zkraceni a chlapik byl dobre v riti ;-) Shift+F7 na Y:\ to vyresila)
}

// ****************************************************************************

BOOL CutDirectory(char* path, char** cutDir)
{
    CALL_STACK_MESSAGE2("CutDirectory(%s,)", path);
    int l = (int)strlen(path);
    char* lastBackslash = path + l - 1;
    while (--lastBackslash >= path && *lastBackslash != '\\')
        ;
    char* nextBackslash = lastBackslash;
    while (--nextBackslash >= path && *nextBackslash != '\\')
        ;
    if (lastBackslash < path)
    {
        if (cutDir != NULL)
            *cutDir = path + l;
        return FALSE; // "somedir" or "c:\"
    }
    if (nextBackslash < path) // "c:\somedir" or "c:\somedir\"
    {
        if (cutDir != NULL)
        {
            if (*(path + l - 1) == '\\')
                *(path + --l) = 0; // zruseni '\\' na konci
            memmove(lastBackslash + 2, lastBackslash + 1, l - (lastBackslash - path));
            *cutDir = lastBackslash + 2; // "somedir" or "seconddir"
        }
        *(lastBackslash + 1) = 0; // "c:\"
    }
    else // "c:\firstdir\seconddir" or "c:\firstdir\seconddir\"
    {    // UNC: "\\server\share\path"
        if (path[0] == '\\' && path[1] == '\\' && nextBackslash <= path + 2)
        { // "\\server\share" - neda se zkratit
            if (cutDir != NULL)
                *cutDir = path + l;
            return FALSE;
        }
        *lastBackslash = 0;
        if (cutDir != NULL) // odriznuti '\' na konci
        {
            if (*(path + l - 1) == '\\')
                *(path + l - 1) = 0;
            *cutDir = lastBackslash + 1;
        }
    }
    return TRUE;
}

// ****************************************************************************

int GetRootPath(char* root, const char* path, int rootSize)
{                                           // POZOR: netypicke pouziti z GetShellFolder(): pro "\\\\" vraci "\\\\\\", pro "\\\\server" vraci "\\\\server\\"
    if (path[0] == '\\' && path[1] == '\\') // UNC
    {
        const char* s = path + 2;
        while (*s != 0 && *s != '\\')
            s++;
        if (*s != 0)
            s++; // '\\'
        while (*s != 0 && *s != '\\')
            s++;
        int len = (int)(s - path);
        if (len > rootSize - 2)
        {
            len = rootSize - 2; // aby se to veslo i s '\\' do bufferu volajiciho
            while (len > 2 && ((BYTE)path[len] & 0xC0) == 0x80)
                len--; // feature 525: cut at a whole character
        }
        memcpy(root, path, len);
        root[len] = '\\';
        root[len + 1] = 0;
        return len + 1;
    }
    else
    {
        root[0] = path[0];
        root[1] = ':';
        root[2] = '\\';
        root[3] = 0;
        return 3;
    }
}

// ****************************************************************************

// projede vsechny barvy z konfigurace a pokud maji nastavenu default hodnotu,
// nastavi jim prislusne barevne hodnoty

COLORREF GetHilightColor(COLORREF clr1, COLORREF clr2)
{
    WORD h1, l1, s1;
    ColorRGBToHLS(clr1, &h1, &l1, &s1);
    BYTE gray1 = GetGrayscaleFromRGB(GetRValue(clr1), GetGValue(clr1), GetBValue(clr1));
    BYTE gray2 = GetGrayscaleFromRGB(GetRValue(clr2), GetGValue(clr2), GetBValue(clr2));
    COLORREF res;
    if (gray2 < 170 && gray1 <= 220)
    {
        unsigned wantedGray = (unsigned)gray1 + 20 + (220 - (unsigned)gray1) / 2;
        if (wantedGray < (unsigned)gray2 + 100)
            wantedGray = (unsigned)gray2 + 100;
        if (wantedGray > 255)
            wantedGray = 255;
        BOOL first = TRUE;
        while (first || l1 != 240)
        {
            first = FALSE;
            l1 += 5;
            if (l1 > 240)
                l1 = 240;
            res = ColorHLSToRGB(h1, l1, s1);
            if ((unsigned)GetGrayscaleFromRGB(GetRValue(res), GetGValue(res), GetBValue(res)) >= wantedGray)
                break;
        }
    }
    else
    {
        if ((gray1 >= gray2 ? gray1 - gray2 : gray2 - gray1) > 85 ||
            gray2 < 85 ||
            gray1 < 75)
        {
            if (gray1 > gray2)
            {
                res = RGB((4 * (unsigned)GetRValue(clr1) + 3 * (unsigned)GetRValue(clr2)) / 7,
                          (4 * (unsigned)GetGValue(clr1) + 3 * (unsigned)GetGValue(clr2)) / 7,
                          (4 * (unsigned)GetBValue(clr1) + 3 * (unsigned)GetBValue(clr2)) / 7);
            }
            else
            {
                res = RGB(((unsigned)GetRValue(clr1) + (unsigned)GetRValue(clr2)) / 2,
                          ((unsigned)GetGValue(clr1) + (unsigned)GetGValue(clr2)) / 2,
                          ((unsigned)GetBValue(clr1) + (unsigned)GetBValue(clr2)) / 2);
            }
        }
        else
        {
            res = RGB(0, 0, 0);
        }
    }
    return res;
}

COLORREF GetFullRowHighlight(COLORREF bkHighlightColor) // vraci "heuristicky" highlight pro full row mode
{
    // trochu heuristiky: zsvetle pozadi budeme "trochu" ztmavovat a tmave pozadi "trochu" zesvetlovat
    WORD h, l, s;
    ColorRGBToHLS(bkHighlightColor, &h, &l, &s);

    if (l < 121) // [TMAVA]  0-120 -> zesvetlime Luminance progresivne 0..120 -> +40..+20
        l += 20 + 20 * (120 - l) / 120;
    else // [SVETLA] 121-240 -> ztmavime Luminance o konstatnich 20
        l -= 20;

    return ColorHLSToRGB(h, l, s);
}

void UpdateDefaultColors(SALCOLOR* colors, CHighlightMasks* highlightMasks, BOOL processColors, BOOL processMasks)
{
    if (processColors)
    {
        int bitsPerPixel = GetCurrentBPP();

        // barvy pera pro ramecek kolem polozky prebereme ze systemove barvy textu okna
        if (GetFValue(colors[FOCUS_ACTIVE_NORMAL]) & SCF_DEFAULT)
            SetRGBPart(&colors[FOCUS_ACTIVE_NORMAL], GetSysColor(COLOR_WINDOWTEXT));
        if (GetFValue(colors[FOCUS_ACTIVE_SELECTED]) & SCF_DEFAULT)
            SetRGBPart(&colors[FOCUS_ACTIVE_SELECTED], GetSysColor(COLOR_WINDOWTEXT));
        if (GetFValue(colors[FOCUS_BK_INACTIVE_NORMAL]) & SCF_DEFAULT)
            SetRGBPart(&colors[FOCUS_BK_INACTIVE_NORMAL], GetSysColor(COLOR_WINDOW));
        if (GetFValue(colors[FOCUS_BK_INACTIVE_SELECTED]) & SCF_DEFAULT)
            SetRGBPart(&colors[FOCUS_BK_INACTIVE_SELECTED], GetSysColor(COLOR_WINDOW));

        // texty polozek v panelu prebereme ze systemove barvy textu okna
        if (GetFValue(colors[ITEM_FG_NORMAL]) & SCF_DEFAULT)
            SetRGBPart(&colors[ITEM_FG_NORMAL], GetSysColor(COLOR_WINDOWTEXT));
        if (GetFValue(colors[ITEM_FG_FOCUSED]) & SCF_DEFAULT)
            SetRGBPart(&colors[ITEM_FG_FOCUSED], GetSysColor(COLOR_WINDOWTEXT));
        if (GetFValue(colors[ITEM_FG_HIGHLIGHT]) & SCF_DEFAULT) // FULL ROW HIGHLIGHT vychazi z _NORMAL
            SetRGBPart(&colors[ITEM_FG_HIGHLIGHT], GetCOLORREF(colors[ITEM_FG_NORMAL]));

        // pozadi polozek v panelu prebereme ze systemove barvy pozadi okna
        if (GetFValue(colors[ITEM_BK_NORMAL]) & SCF_DEFAULT)
            SetRGBPart(&colors[ITEM_BK_NORMAL], GetSysColor(COLOR_WINDOW));
        if (GetFValue(colors[ITEM_BK_SELECTED]) & SCF_DEFAULT)
            SetRGBPart(&colors[ITEM_BK_SELECTED], GetSysColor(COLOR_WINDOW));
        if (GetFValue(colors[ITEM_BK_HIGHLIGHT]) & SCF_DEFAULT) // HIGHLIGHT kopirujeme z NORMAL (aby fungovaly i custom/norton mody)
            SetRGBPart(&colors[ITEM_BK_HIGHLIGHT], GetFullRowHighlight(GetCOLORREF(colors[ITEM_BK_NORMAL])));

        // barvy progress bary
        if (GetFValue(colors[PROGRESS_FG_NORMAL]) & SCF_DEFAULT)
            SetRGBPart(&colors[PROGRESS_FG_NORMAL], GetSysColor(COLOR_WINDOWTEXT));
        if (GetFValue(colors[PROGRESS_FG_SELECTED]) & SCF_DEFAULT)
            SetRGBPart(&colors[PROGRESS_FG_SELECTED], GetSysColor(COLOR_HIGHLIGHTTEXT));
        if (GetFValue(colors[PROGRESS_BK_NORMAL]) & SCF_DEFAULT)
            SetRGBPart(&colors[PROGRESS_BK_NORMAL], GetSysColor(COLOR_WINDOW));
        if (GetFValue(colors[PROGRESS_BK_SELECTED]) & SCF_DEFAULT)
            SetRGBPart(&colors[PROGRESS_BK_SELECTED], GetSysColor(COLOR_HIGHLIGHT));

        // barva selected odstinu ikonky
        if (GetFValue(colors[ICON_BLEND_SELECTED]) & SCF_DEFAULT)
        {
            // normalne kopirujeme do selected barvu z focused+selected
            SetRGBPart(&colors[ICON_BLEND_SELECTED], GetCOLORREF(colors[ICON_BLEND_FOCSEL]));
            // pokud jde o cervenou (salamandrovskej profil a muzeme si to diky barevne hloubce
            // dovolit) pouzijeme pro selected svetlejsi odstin
            if (bitsPerPixel > 8 && GetCOLORREF(colors[ICON_BLEND_FOCSEL]) == RGB(255, 0, 0))
                SetRGBPart(&colors[ICON_BLEND_SELECTED], RGB(255, 128, 128));
        }

#define COLOR_HOTLIGHT 26 // winuser.h

        // titulky panelu (aktivni/neaktivni)

        // aktivni titulek panelu: POZADI
        if (GetFValue(colors[ACTIVE_CAPTION_BK]) & SCF_DEFAULT)
            SetRGBPart(&colors[ACTIVE_CAPTION_BK], GetSysColor(COLOR_ACTIVECAPTION));
        // aktivni titulek panelu: TEXT
        if (GetFValue(colors[ACTIVE_CAPTION_FG]) & SCF_DEFAULT)
            SetRGBPart(&colors[ACTIVE_CAPTION_FG], GetSysColor(COLOR_CAPTIONTEXT));
        // neaktivni titulek panelu: POZADI
        if (GetFValue(colors[INACTIVE_CAPTION_BK]) & SCF_DEFAULT)
            SetRGBPart(&colors[INACTIVE_CAPTION_BK], GetSysColor(COLOR_INACTIVECAPTION));
        // neaktivni titulek panelu: TEXT
        if (GetFValue(colors[INACTIVE_CAPTION_FG]) & SCF_DEFAULT)
        {
            // preferujeme stejnou barvu textu jako pro aktivni titulek, ale nekdy je tato barva priliz
            // blizka barve pozadi, potom zkusime barvu pro textu pro neaktivni titulek
            COLORREF clrBk = GetCOLORREF(colors[INACTIVE_CAPTION_BK]);
            COLORREF clrFgAc = GetSysColor(COLOR_CAPTIONTEXT);
            COLORREF clrFgIn = GetSysColor(COLOR_INACTIVECAPTIONTEXT);
            BYTE grayBk = GetGrayscaleFromRGB(GetRValue(clrBk), GetGValue(clrBk), GetBValue(clrBk));
            BYTE grayFgAc = GetGrayscaleFromRGB(GetRValue(clrFgAc), GetGValue(clrFgAc), GetBValue(clrFgAc));
            BYTE grayFgIn = GetGrayscaleFromRGB(GetRValue(clrFgIn), GetGValue(clrFgIn), GetBValue(clrFgIn));
            SetRGBPart(&colors[INACTIVE_CAPTION_FG], (abs(grayFgAc - grayBk) >= abs(grayFgIn - grayBk)) ? clrFgAc : clrFgIn);
        }

        // barvy hot polozek
        COLORREF hotColor = GetSysColor(COLOR_HOTLIGHT);
        if (GetFValue(colors[HOT_PANEL]) & SCF_DEFAULT)
            SetRGBPart(&colors[HOT_PANEL], hotColor);

        // hilight pro active panel caption
        if (GetFValue(colors[HOT_ACTIVE]) & SCF_DEFAULT)
        {
            COLORREF clr = GetCOLORREF(colors[ACTIVE_CAPTION_FG]);
            if (bitsPerPixel > 4)
                clr = GetHilightColor(clr, GetCOLORREF(colors[ACTIVE_CAPTION_BK]));
            SetRGBPart(&colors[HOT_ACTIVE], clr);
        }
        // hilight pro inactive panel caption
        if (GetFValue(colors[HOT_INACTIVE]) & SCF_DEFAULT)
        {
            COLORREF clr = GetCOLORREF(colors[INACTIVE_CAPTION_FG]);
            if (bitsPerPixel > 4)
                clr = GetHilightColor(clr, GetCOLORREF(colors[INACTIVE_CAPTION_BK]));
            SetRGBPart(&colors[HOT_INACTIVE], clr);
        }
    }

    if (processMasks)
    {
        // barvy zavisle na jmenu+atributech souboru
        int i;
        for (i = 0; i < highlightMasks->Count; i++)
        {
            CHighlightMasksItem* item = highlightMasks->At(i);
            if (GetFValue(item->NormalFg) & SCF_DEFAULT)
                SetRGBPart(&item->NormalFg, GetCOLORREF(colors[ITEM_FG_NORMAL]));
            if (GetFValue(item->NormalBk) & SCF_DEFAULT)
                SetRGBPart(&item->NormalBk, GetCOLORREF(colors[ITEM_BK_NORMAL]));
            if (GetFValue(item->FocusedFg) & SCF_DEFAULT)
                SetRGBPart(&item->FocusedFg, GetCOLORREF(colors[ITEM_FG_FOCUSED]));
            if (GetFValue(item->FocusedBk) & SCF_DEFAULT)
                SetRGBPart(&item->FocusedBk, GetCOLORREF(colors[ITEM_BK_FOCUSED]));
            if (GetFValue(item->SelectedFg) & SCF_DEFAULT)
                SetRGBPart(&item->SelectedFg, GetCOLORREF(colors[ITEM_FG_SELECTED]));
            if (GetFValue(item->SelectedBk) & SCF_DEFAULT)
                SetRGBPart(&item->SelectedBk, GetCOLORREF(colors[ITEM_BK_SELECTED]));
            if (GetFValue(item->FocSelFg) & SCF_DEFAULT)
                SetRGBPart(&item->FocSelFg, GetCOLORREF(colors[ITEM_FG_FOCSEL]));
            if (GetFValue(item->FocSelBk) & SCF_DEFAULT)
                SetRGBPart(&item->FocSelBk, GetCOLORREF(colors[ITEM_BK_FOCSEL]));
            if (GetFValue(item->HighlightFg) & SCF_DEFAULT)
                SetRGBPart(&item->HighlightFg, GetCOLORREF(item->NormalFg));
            if (GetFValue(item->HighlightBk) & SCF_DEFAULT) // FULL ROW HIGHLIGHT vychazi z _NORMAL
                SetRGBPart(&item->HighlightBk, GetFullRowHighlight(GetCOLORREF(item->NormalBk)));
        }
    }
}

//****************************************************************************
//
// Na zaklade barevne hloubky displeje urci, jestli pouzivat 256 barevne
// nebo 16 barevne bitmapy.
//

BOOL Use256ColorsBitmap()
{
    int bitsPerPixel = GetCurrentBPP();
    return (bitsPerPixel > 8); // vice nez 256 barev
}

DWORD GetImageListColorFlags()
{
    // pokud ma image list 16bitu barevnou hloubku, zlobi alfa kanal novych ikonek pod WinXP 32-bit barevny display (32-bitova hloubka slape)
    // pokud ma image list 32bitu barevnou hloubku, zlobi blend pri kresleni selectene polozky pod Win2K 32-bit barevny display (16-bitova hloubka slape)
    return ILC_COLOR32;
}

// ****************************************************************************

int LoadColorTable(int id, RGBQUAD* rgb, int rgbCount)
{
    int count = 0;
    HRSRC hRsrc = FindResource(HInstance, MAKEINTRESOURCE(id), RT_RCDATA);
    if (hRsrc)
    {
        void* data = LoadResource(HInstance, hRsrc);
        if (data)
        {
            DWORD size = SizeofResource(HInstance, hRsrc);
            if (size > 0)
            {
                int max = min(rgbCount, (WORD)size / 3);
                BYTE* ptr = (BYTE*)data;
                int i;
                for (i = 0; i < max; i++)
                {
                    rgb[i].rgbBlue = *ptr++;
                    rgb[i].rgbGreen = *ptr++;
                    rgb[i].rgbRed = *ptr++;
                    rgb[i].rgbReserved = 0;
                    count++;
                }
            }
        }
    }
    return count;
}

BOOL InitializeConstGraphics()
{
    // zajistime si hladky graficky vystup
    // 20 volani GDI API by melo bohate stacit
    // je to implicitni hodnota z NT 4.0 WS
    if (GdiGetBatchLimit() < 20)
    {
        TRACE_I("Increasing GdiBatchLimit");
        GdiSetBatchLimit(20);
    }

    if (LoadColorTable(IDC_COLORTABLE, ColorTable, 256) != 256)
    {
        TRACE_E("Loading ColorTable failed");
        return FALSE;
    }

    if (SystemParametersInfo(SPI_GETDRAGFULLWINDOWS, 0, &DragFullWindows, FALSE) == 0)
        DragFullWindows = TRUE;

    // inicializace LogFont struktury
    NONCLIENTMETRICS ncm;
    ncm.cbSize = sizeof(ncm);
    SystemParametersInfo(SPI_GETNONCLIENTMETRICS, ncm.cbSize, &ncm, 0);
    LogFont = ncm.lfStatusFont;
    /*
  LogFont.lfHeight = -10;
  LogFont.lfWidth = 0;
  LogFont.lfEscapement = 0;
  LogFont.lfOrientation = 0;
  LogFont.lfWeight = FW_NORMAL;
  LogFont.lfItalic = 0;
  LogFont.lfUnderline = 0;
  LogFont.lfStrikeOut = 0;
  LogFont.lfCharSet = UserCharset;
  LogFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
  LogFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
  LogFont.lfQuality = DEFAULT_QUALITY;
  LogFont.lfPitchAndFamily = VARIABLE_PITCH | FF_SWISS;
  strcpy(LogFont.lfFaceName, "MS Shell Dlg 2");
  */

    // feature 028: the shared property-sheet library draws its caption/tree
    // through this hook so it follows the application theme
    SheetsGetSysColorHook = ThemeSysColor;
    // feature 049: the tree control picks its dark visual style at creation
    SheetsIsDarkHook = IsDarkThemeActive;
    // feature 049: WinLib validation boxes use the themed message box
    WinLibMessageBoxHook = SalMessageBox;

    // feature 028: these used to be system brushes (GetSysColorBrush); they are
    // now app-owned so the Dark theme can substitute its palette and a theme
    // switch can rebuild them (see RebuildThemeChromeBrushes)
    if (!RebuildThemeChromeBrushes())
    {
        TRACE_E("Unable to create brush.");
        return FALSE;
    }
    ItemBitmap.CreateBmp(NULL, 1, 1); // zajisteni existence bitmapy

    // bitmapu nacitame pouze jednou (neoprasujeme ji pri zmene rozliseni)
    // a pokud by user prepnul barvy z 256 vejs, pri LoadBitmap (tedy bitmape
    // kompatibilni s display DC) by bitmapa zustala v degradovanych barvach;
    // proto ji nacteme jako DIB
    // HWorkerBitmap = HANDLES(LoadBitmap(HInstance, MAKEINTRESOURCE(IDB_WORKER)));
    //HWorkerBitmap = (HBITMAP)HANDLES(LoadImage(HInstance, MAKEINTRESOURCE(IDB_WORKER), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    //if (HWorkerBitmap == NULL)
    //  return FALSE;

    // pri zmene fontu se volaji explicitne CreatePanelFont a CreateEnvFont, prvni inicializaci provedeme zde
    CreatePanelFont();
    CreateEnvFonts();

    if (Font == NULL || FontUL == NULL || EnvFont == NULL || EnvFontUL == NULL || TooltipFont == NULL)
    {
        TRACE_E("Unable to create fonts.");
        return FALSE;
    }

    return TRUE;
}

// feature 028: (re)creates the app-owned chrome brushes from the active theme
// palette; called from InitializeConstGraphics (startup) and InitializeGraphics
// (every ColorsChanged, incl. a theme switch)
BOOL RebuildThemeChromeBrushes()
{
    if (HDialogBrush != NULL)
        HANDLES(DeleteObject(HDialogBrush));
    if (HButtonTextBrush != NULL)
        HANDLES(DeleteObject(HButtonTextBrush));
    if (HMenuSelectedBkBrush != NULL)
        HANDLES(DeleteObject(HMenuSelectedBkBrush));
    if (HMenuSelectedTextBrush != NULL)
        HANDLES(DeleteObject(HMenuSelectedTextBrush));
    if (HMenuHilightBrush != NULL)
        HANDLES(DeleteObject(HMenuHilightBrush));
    if (HMenuGrayTextBrush != NULL)
        HANDLES(DeleteObject(HMenuGrayTextBrush));
    HDialogBrush = HANDLES(CreateSolidBrush(ThemeSysColor(COLOR_BTNFACE)));
    HButtonTextBrush = HANDLES(CreateSolidBrush(ThemeSysColor(COLOR_BTNTEXT)));
    HMenuSelectedBkBrush = HANDLES(CreateSolidBrush(ThemeSysColor(COLOR_HIGHLIGHT)));
    HMenuSelectedTextBrush = HANDLES(CreateSolidBrush(ThemeSysColor(COLOR_HIGHLIGHTTEXT)));
    HMenuHilightBrush = HANDLES(CreateSolidBrush(ThemeSysColor(COLOR_3DHILIGHT)));
    HMenuGrayTextBrush = HANDLES(CreateSolidBrush(ThemeSysColor(COLOR_3DSHADOW)));
    return HDialogBrush != NULL && HButtonTextBrush != NULL &&
           HMenuSelectedBkBrush != NULL && HMenuSelectedTextBrush != NULL &&
           HMenuHilightBrush != NULL && HMenuGrayTextBrush != NULL;
}

void ReleaseConstGraphics()
{
    ReleaseThemeGraphics(); // feature 028: engine-owned dark brushes
    if (HDialogBrush != NULL)
    {
        HANDLES(DeleteObject(HDialogBrush));
        HDialogBrush = NULL;
    }
    if (HButtonTextBrush != NULL)
    {
        HANDLES(DeleteObject(HButtonTextBrush));
        HButtonTextBrush = NULL;
    }
    if (HMenuSelectedBkBrush != NULL)
    {
        HANDLES(DeleteObject(HMenuSelectedBkBrush));
        HMenuSelectedBkBrush = NULL;
    }
    if (HMenuSelectedTextBrush != NULL)
    {
        HANDLES(DeleteObject(HMenuSelectedTextBrush));
        HMenuSelectedTextBrush = NULL;
    }
    if (HMenuHilightBrush != NULL)
    {
        HANDLES(DeleteObject(HMenuHilightBrush));
        HMenuHilightBrush = NULL;
    }
    if (HMenuGrayTextBrush != NULL)
    {
        HANDLES(DeleteObject(HMenuGrayTextBrush));
        HMenuGrayTextBrush = NULL;
    }
    ItemBitmap.Destroy();
    //if (HWorkerBitmap != NULL)
    //{
    //  HANDLES(DeleteObject(HWorkerBitmap));
    //  HWorkerBitmap = NULL;
    //}

    if (Font != NULL)
    {
        HANDLES(DeleteObject(Font));
        Font = NULL;
    }

    if (FontUL != NULL)
    {
        HANDLES(DeleteObject(FontUL));
        FontUL = NULL;
    }

    SalDpiReleaseGraphics(); // feature 536: the environment fonts of all DPIs
}

BOOL AuxAllocateImageLists()
{
    int i;
    for (i = 0; i < ICONSIZE_COUNT; i++)
    {
        SimpleIconLists[i] = new CIconList();
        if (SimpleIconLists[i] == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
    }

    ThrobberFrames = new CIconList();
    if (ThrobberFrames == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    LockFrames = new CIconList();
    if (LockFrames == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    return TRUE;
}

// pomoci TweakUI si mohou uzivatele menit ikonku shortcuty (default, custom, zadna)
// pokusime se ji ctit
BOOL GetShortcutOverlay()
{
    int i;
    for (i = 0; i < ICONSIZE_COUNT; i++)
    {
        if (HShortcutOverlays[i] != NULL)
        {
            HANDLES(DestroyIcon(HShortcutOverlays[i]));
            HShortcutOverlays[i] = NULL;
        }
    }

    /*  
  //#include <CommonControls.h>

  // cteni ikon overlayu ze systemoveho image-listu, zbytecne pomale, nacteme je primo z imageres.dll
  // tenhle kod tu nechavam jen pro pripad, ze bysme zase potrebovali zjistit kde ty ikony jsou
  typedef DECLSPEC_IMPORT HRESULT (WINAPI *F__SHGetImageList)(int iImageList, REFIID riid, void **ppvObj);

  F__SHGetImageList MySHGetImageList = (F__SHGetImageList)GetProcAddress(Shell32DLL, "SHGetImageList"); // Min: XP
  if (MySHGetImageList != NULL)
  {
    int shareIndex = SHGetIconOverlayIndex(NULL, IDO_SHGIOI_SHARE);
    int linkIndex = SHGetIconOverlayIndex(NULL, IDO_SHGIOI_LINK);
    int offlineIndex = SHGetIconOverlayIndex(NULL, IDO_SHGIOI_SLOWFILE);
    shareIndex = SHGetIconOverlayIndex(NULL, IDO_SHGIOI_SHARE);

    IImageList *imageList;
    if (MySHGetImageList(1 /* SHIL_SMALL * /, IID_IImageList, (void **)&imageList) == S_OK &&
        imageList != NULL)
    {
      int i;
      imageList->GetOverlayImage(linkIndex, &i);
      HICON icon;
      if (imageList->GetIcon(i, 0, &icon) != S_OK)
        icon = NULL;
      HShortcutOverlays[ICONSIZE_16] = icon;
      imageList->Release();
    }
    if (MySHGetImageList(0 /* SHIL_LARGE * /, IID_IImageList, (void **)&imageList) == S_OK &&
        imageList != NULL)
    {
      int i;
      imageList->GetOverlayImage(linkIndex, &i);
      HICON icon;
      if (imageList->GetIcon(i, 0, &icon) != S_OK)
        icon = NULL;
      HShortcutOverlays[ICONSIZE_32] = icon;
      imageList->Release();
    }
    if (MySHGetImageList(2 /* SHIL_EXTRALARGE * /, IID_IImageList, (void **)&imageList) == S_OK &&
        imageList != NULL)
    {
      int i;
      imageList->GetOverlayImage(linkIndex, &i);
      HICON icon;
      if (imageList->GetIcon(i, 0, &icon) != S_OK)
        icon = NULL;
      HShortcutOverlays[ICONSIZE_48] = icon;
      imageList->Release();
    }
  }
*/

    HKEY hKey;
    if (NOHANDLES(RegOpenKeyEx(HKEY_LOCAL_MACHINE,
                               "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Icons",
                               0, KEY_QUERY_VALUE, &hKey)) == ERROR_SUCCESS)
    {
        // feature 520 (review 2): the icon file read wide and extracted wide - the code-page read
        // turned a file named outside the code page into '?'
        WCHAR buff[MAX_PATH + 10];
        DWORD buffLen = sizeof(buff) - sizeof(WCHAR);
        DWORD type = REG_NONE;
        memset(buff, 0, sizeof(buff));
        if (RegQueryValueExW(hKey, L"29", NULL, &type, (LPBYTE)buff, &buffLen) != ERROR_SUCCESS ||
            (type != REG_SZ && type != REG_EXPAND_SZ))
        {
            buff[0] = 0;
        }
        if (buff[0] != 0)
        {
            WCHAR* num = wcsrchr(buff, L','); // cislo ikony je za posledni carkou
            if (num != NULL)
            {
                int index = _wtoi(num + 1);
                *num = 0;

                HICON hIcons[2] = {0, 0};

                ExtractIconsW(buff, index,
                             MAKELONG(32, 16),
                             MAKELONG(32, 16),
                             hIcons, NULL, 2, IconLRFlags);

                HShortcutOverlays[ICONSIZE_32] = hIcons[0];
                HShortcutOverlays[ICONSIZE_16] = hIcons[1];

                ExtractIconsW(buff, index,
                             48,
                             48,
                             hIcons, NULL, 1, IconLRFlags);
                HShortcutOverlays[ICONSIZE_48] = hIcons[0];

                for (i = 0; i < ICONSIZE_COUNT; i++)
                    if (HShortcutOverlays[i] != NULL)
                        HANDLES_ADD(__htIcon, __hoLoadImage, HShortcutOverlays[i]);
            }
        }
        NOHANDLES(RegCloseKey(hKey));
    }

    for (i = 0; i < ICONSIZE_COUNT; i++)
    {
        if (HShortcutOverlays[i] == NULL)
        {
            HShortcutOverlays[i] = (HICON)HANDLES(LoadImageW(ImageResDLL, MAKEINTRESOURCEW(163),
                                                            IMAGE_ICON, IconSizes[i], IconSizes[i], IconLRFlags));
        }
    }
    return (HShortcutOverlays[ICONSIZE_16] != NULL &&
            HShortcutOverlays[ICONSIZE_32] != NULL &&
            HShortcutOverlays[ICONSIZE_48] != NULL);
}

int GetCurrentBPP(HDC hDC)
{
    HDC hdc;
    if (hDC == NULL)
        hdc = GetDC(NULL);
    else
        hdc = hDC;
    int bpp = GetDeviceCaps(hdc, PLANES) * GetDeviceCaps(hdc, BITSPIXEL);
    if (hDC == NULL)
        ReleaseDC(NULL, hdc);

    return bpp;
}

int GetIconSizeForSystemDPI(CIconSizeEnum iconSize)
{
    if (SystemDPI == 0)
    {
        TRACE_E("GetIconSizeForSystemDPI() SystemDPI == 0!");
        return 16;
    }

    if (iconSize < ICONSIZE_16 || iconSize >= ICONSIZE_COUNT)
    {
        TRACE_E("GetIconSizeForSystemDPI() unknown iconSize!");
        return 16;
    }

    // DPI Name      DPI   Scale factor
    // --------------------------------
    // Smaller        96   1.00 (100%)
    // Medium        120   1.25 (125%)
    // Larger        144   1.50 (150%)
    // Extra Large   192   2.00 (200%)
    // Custom        240   2.50 (250%)
    // Custom        288   3.00 (300%)
    // Custom        384   4.00 (400%)
    // Custom        480   5.00 (500%)

    int scale = GetScaleForSystemDPI();

    int baseIconSize[ICONSIZE_COUNT] = {16, 32, 48}; // musi odpovidat CIconSizeEnum

    return (baseIconSize[iconSize] * scale) / 100;
}

BOOL InitializeGraphics(BOOL colorsOnly, BOOL dpiOnly)
{
    // 48x48 az od XP
    // ve skutecnosti jsou velke ikonky podporeny uz davno, lze je nahodit
    // Desktop/Properties/???/Large Icons; pozor, nebude pak existovat system image list
    // pro ikonky 32x32; navic bychom meli ze systemu vytahnout realne velikosti ikonek
    // zatim na to kasleme a 48x48 povolime az od XP, kde jsou bezne dostupne

    //
    // Vytahneme z Registry pozadovanou barevnou hloubku ikonek
    //
    int iconColorsCount = 0;
    HDC hDesktopDC = GetDC(NULL);
    int bpp = GetCurrentBPP(hDesktopDC);
    ReleaseDC(NULL, hDesktopDC);

    IconSizes[ICONSIZE_16] = GetIconSizeForSystemDPI(ICONSIZE_16);
    IconSizes[ICONSIZE_32] = GetIconSizeForSystemDPI(ICONSIZE_32);
    IconSizes[ICONSIZE_48] = GetIconSizeForSystemDPI(ICONSIZE_48);

    HKEY hKey;
    if (OpenKeyAux(NULL, HKEY_CURRENT_USER, "Control Panel\\Desktop\\WindowMetrics", hKey)) // portable: system read
    {
        // dalsi zajimave hodnoty: "Shell Icon Size", "Shell Small Icon Size"
        char buff[100];
        if (GetValueAux(NULL, hKey, "Shell Icon Bpp", REG_SZ, buff, 100))
        {
            iconColorsCount = atoi(buff);
        }
        else
        {
            if (WindowsVistaAndLater)
            {
                // ve viste tento klic proste neni a zatim netusim, cim je nahrazen,
                // takze se budeme tvarit, ze ikonky jedou v plnych barvach (jinak jsme zobrazovali 16 barevne hnusy)
                iconColorsCount = 32;
            }
        }

        if (iconColorsCount > bpp)
            iconColorsCount = bpp;
        if (bpp <= 8)
            iconColorsCount = 0;

        HANDLES(RegCloseKey(hKey));
    }

    TRACE_I("InitializeGraphics() bpp=" << bpp << " iconColorsCount=" << iconColorsCount);
    if (bpp >= 4 && iconColorsCount <= 4)
        IconLRFlags = LR_VGACOLOR;
    else
        IconLRFlags = 0;

    HDC dc = HANDLES(GetDC(NULL));
    CHighlightMasks* masks = MainWindow != NULL ? MainWindow->HighlightMasks : NULL;
    UpdateDefaultColors(CurrentColors, masks, TRUE, masks != NULL);
    if (!colorsOnly)
    {
        // feature 536: kept loaded over a rebuild (ReleaseGraphics), a Find window may be loading icons
        if (ImageResDLL == NULL)
            ImageResDLL = HANDLES(LoadLibraryExW(L"imageres.dll", NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32));
        if (ImageResDLL == NULL)
        {
            TRACE_E("Unable to load library imageres.dll.");
            return FALSE;
        }

        if (Shell32DLL == NULL)
            Shell32DLL = HANDLES(LoadLibraryExW(L"shell32.dll", NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32));
        if (Shell32DLL == NULL) // to se snad vubec nemuze stat (zaklad win 4.0)
        {
            TRACE_E("Unable to load library shell32.dll.");
            return FALSE;
        }

        HINSTANCE iconDLL = ImageResDLL;
        int iconIndex = 164;
        int i;
        for (i = 0; i < ICONSIZE_COUNT; i++)
        {
            HSharedOverlays[i] = (HICON)HANDLES(LoadImageW(iconDLL, MAKEINTRESOURCEW(iconIndex),
                                                          IMAGE_ICON, IconSizes[i], IconSizes[i], IconLRFlags));
        }
        GetShortcutOverlay(); // HShortcutOverlayXX

        iconIndex = 97;
        for (i = 0; i < ICONSIZE_COUNT; i++)
        {
            HSlowFileOverlays[i] = (HICON)HANDLES(LoadImageW(iconDLL, MAKEINTRESOURCEW(iconIndex),
                                                            IMAGE_ICON, IconSizes[i], IconSizes[i], IconLRFlags));
        }

        HGroupIcon = SalLoadImage(4, 20, IconSizes[ICONSIZE_16], IconSizes[ICONSIZE_16], IconLRFlags);
        HFavoritIcon = (HICON)HANDLES(LoadImageW(Shell32DLL, MAKEINTRESOURCEW(319), IMAGE_ICON, IconSizes[ICONSIZE_16], IconSizes[ICONSIZE_16], IconLRFlags));
        // feature 047: hot path icon gallery - index 0 is the default (HFavoritIcon),
        // 1.. are the color variants from our resources; loaded/reloaded together
        // with HFavoritIcon so consumers always hold live handles after color/DPI
        // changes; a failed variant falls back to the default icon
        HHotPathIcons[0] = HFavoritIcon;
        for (int hpi = 1; hpi < HOT_PATH_ICON_COUNT; hpi++)
        {
            HHotPathIcons[hpi] = (HICON)HANDLES(LoadImageW(HInstance, MAKEINTRESOURCEW(IDI_HOTPATH_1 + hpi - 1),
                                                          IMAGE_ICON, IconSizes[ICONSIZE_16], IconSizes[ICONSIZE_16], IconLRFlags));
            if (HHotPathIcons[hpi] == NULL)
            {
                TRACE_E("Unable to load hot path icon variant " << hpi);
                HHotPathIcons[hpi] = HFavoritIcon;
            }
        }
        if (HSharedOverlays[ICONSIZE_16] == NULL ||
            HSharedOverlays[ICONSIZE_32] == NULL ||
            HSharedOverlays[ICONSIZE_48] == NULL ||
            HShortcutOverlays[ICONSIZE_16] == NULL ||
            HShortcutOverlays[ICONSIZE_32] == NULL ||
            HShortcutOverlays[ICONSIZE_48] == NULL ||
            HSlowFileOverlays[ICONSIZE_16] == NULL ||
            HSlowFileOverlays[ICONSIZE_32] == NULL ||
            HSlowFileOverlays[ICONSIZE_48] == NULL ||
            HGroupIcon == NULL || HFavoritIcon == NULL)
        {
            TRACE_E("Unable to read icon overlays for shared directories, shortcuts or slow files, or icon for groups or favorites.");
            return FALSE;
        }

        // prekladac hlasil chybu: error C2712: Cannot use __try in functions that require object unwinding
        // obchazim to vlozenim alokace do funkce
        //    SymbolsIconList = new CIconList();
        //    LargeSymbolsIconList = new CIconList();
        if (!AuxAllocateImageLists())
            return FALSE;

        for (i = 0; i < ICONSIZE_COUNT; i++)
        {
            if (!SimpleIconLists[i]->Create(IconSizes[i], IconSizes[i], symbolsCount))
            {
                TRACE_E("Unable to create image lists.");
                return FALSE;
            }
            SimpleIconLists[i]->SetBkColor(GetCOLORREF(CurrentColors[ITEM_BK_NORMAL]));
        }

        if (!ThrobberFrames->CreateFromPNG(HInstance, MAKEINTRESOURCE(IDB_THROBBER), THROBBER_WIDTH))
        {
            TRACE_E("Unable to create throbber.");
            return FALSE;
        }

        if (!LockFrames->CreateFromPNG(HInstance, MAKEINTRESOURCE(IDB_LOCK), LOCK_WIDTH))
        {
            TRACE_E("Unable to create lock.");
            return FALSE;
        }

        // feature 536: toolbar, menu and Find image lists and the arrows are kept for every DPI in use
        GraphicsIconSet = GetActiveIconSet(); // feature 416: the set these image lists are built with
        if (dpiOnly)
            SalDpiGfx();
        else if (!SalDpiRebuildImages())
            return FALSE;

        if (!dpiOnly)
        {
            HBottomTBImageList = ImageList_Create(BOTTOMBAR_CX, BOTTOMBAR_CY, ILC_MASK | ILC_COLORDDB, 12, 0);
            HHotBottomTBImageList = ImageList_Create(BOTTOMBAR_CX, BOTTOMBAR_CY, ILC_MASK | ILC_COLORDDB, 12, 0);
        }
        if (HBottomTBImageList == NULL || HHotBottomTBImageList == NULL)
        {
            TRACE_E("Unable to create image list.");
            return FALSE;
        }

        // vytahnu z shell 32 ikony:
        int indexes[] = {symbolsExecutable, symbolsDirectory, symbolsNonAssociated, symbolsAssociated, -1};
        int resID[] = {3, 4, 1, 2, -1};
        int vistaResID[] = {15, 4, 2, 90, -1};
        HICON hIcon;
        for (i = 0; indexes[i] != -1; i++)
        {
            int sizeIndex;
            for (sizeIndex = 0; sizeIndex < ICONSIZE_COUNT; sizeIndex++)
            {
                hIcon = SalLoadImage(vistaResID[i], resID[i], IconSizes[sizeIndex], IconSizes[sizeIndex], IconLRFlags);
                if (hIcon != NULL)
                {
                    SimpleIconLists[sizeIndex]->ReplaceIcon(indexes[i], hIcon);
                    HANDLES(DestroyIcon(hIcon));
                }
                else
                    TRACE_E("Cannot retrieve icon from IMAGERES.DLL or SHELL32.DLL resID=" << resID[i]);
            }
        }
        char systemDir[MAX_PATH];
        SalGetSystemDirectoryU8(systemDir, MAX_PATH);
        // 16x16, 32x32, 48x48
        int sizeIndex;
        for (sizeIndex = ICONSIZE_16; sizeIndex < ICONSIZE_COUNT; sizeIndex++)
        {
            // ikonka adresare
            hIcon = NULL;
            __try
            {
                if (!GetFileIcon(systemDir, FALSE, &hIcon, (CIconSizeEnum)sizeIndex, FALSE, FALSE))
                    hIcon = NULL;
            }
            __except (CCallStack::HandleException(GetExceptionInformation(), 15))
            {
                FGIExceptionHasOccured++;
                hIcon = NULL;
            }
            if (hIcon != NULL) // pokud ikonku neziskame, je tam porad jeste 4-rka z shell32.dll
            {
                SimpleIconLists[sizeIndex]->ReplaceIcon(symbolsDirectory, hIcon);
                NOHANDLES(DestroyIcon(hIcon));
            }

            // ikonka ".."
            // feature 416: Fluent 2's UpDir (today's shape, in the navigation blue); Classic or a
            // missing set file: updir.ico
            hIcon = NULL;
            if (GetActiveIconSet() == SAL_ICONSET_FLUENT)
                hIcon = CreateSetSVGIcon(SAL_ICONSET_NAME_UPDIR, SAL_ICONSET_FLUENT, IconSizes[sizeIndex]);
            if (hIcon == NULL)
                hIcon = (HICON)HANDLES(LoadImageW(HInstance, MAKEINTRESOURCEW(IDI_UPPERDIR),
                                                 IMAGE_ICON, IconSizes[sizeIndex], IconSizes[sizeIndex],
                                                 IconLRFlags));
            SimpleIconLists[sizeIndex]->ReplaceIcon(symbolsUpDir, hIcon);
            HANDLES(DestroyIcon(hIcon));

            // ikonka archiv
            hIcon = LoadArchiveIcon(IconSizes[sizeIndex], IconSizes[sizeIndex], IconLRFlags);
            SimpleIconLists[sizeIndex]->ReplaceIcon(symbolsArchive, hIcon);
            HANDLES(DestroyIcon(hIcon));
        }

        if (dpiOnly) // the rest was kept, see ReleaseGraphics
        {
            HANDLES(ReleaseDC(NULL, dc));
            SalDpiUpdateImagesBkColor();
            return TRUE;
        }

        WORD bits[8] = {0x0055, 0x00aa, 0x0055, 0x00aa,
                        0x0055, 0x00aa, 0x0055, 0x00aa};
        HBITMAP hBrushBitmap = HANDLES(CreateBitmap(8, 8, 1, 1, &bits));
        HDitherBrush = HANDLES(CreatePatternBrush(hBrushBitmap));
        HANDLES(DeleteObject(hBrushBitmap));
        if (HDitherBrush == NULL)
            return FALSE;

        HUpDownBitmap = HANDLES(LoadBitmap(HInstance, MAKEINTRESOURCE(IDB_UPDOWN)));
        HZoomBitmap = HANDLES(LoadBitmap(HInstance, MAKEINTRESOURCE(IDB_ZOOM)));
        HFilter = HANDLES(LoadBitmap(HInstance, MAKEINTRESOURCE(IDB_FILTER)));

        if (HUpDownBitmap == NULL ||
            HZoomBitmap == NULL || HFilter == NULL)
        {
            TRACE_E("HUpDownBitmap == NULL || HZoomBitmap == NULL || HFilter == NULL");
            return FALSE;
        }
    }

    SalDpiUpdateImagesBkColor();

    if (SystemParametersInfo(SPI_GETMOUSEHOVERTIME, 0, &MouseHoverTime, FALSE) == 0)
    {
        if (SystemParametersInfo(SPI_GETMENUSHOWDELAY, 0, &MouseHoverTime, FALSE) == 0)
            MouseHoverTime = 400;
    }
    //  TRACE_I("MouseHoverTime="<<MouseHoverTime);

    COLORREF normalBkgnd = GetNearestColor(dc, GetCOLORREF(CurrentColors[ITEM_BK_NORMAL]));
    COLORREF selectedBkgnd = GetNearestColor(dc, GetCOLORREF(CurrentColors[ITEM_BK_SELECTED]));
    COLORREF focusedBkgnd = GetNearestColor(dc, GetCOLORREF(CurrentColors[ITEM_BK_FOCUSED]));
    COLORREF focselBkgnd = GetNearestColor(dc, GetCOLORREF(CurrentColors[ITEM_BK_FOCSEL]));
    COLORREF activeCaption = GetNearestColor(dc, GetCOLORREF(CurrentColors[ACTIVE_CAPTION_BK]));
    COLORREF inactiveCaption = GetNearestColor(dc, GetCOLORREF(CurrentColors[INACTIVE_CAPTION_BK]));
    HANDLES(ReleaseDC(NULL, dc));

    HNormalBkBrush = HANDLES(CreateSolidBrush(normalBkgnd));
    HFocusedBkBrush = HANDLES(CreateSolidBrush(focusedBkgnd));
    HSelectedBkBrush = HANDLES(CreateSolidBrush(selectedBkgnd));
    HFocSelBkBrush = HANDLES(CreateSolidBrush(focselBkgnd));
    HActiveCaptionBrush = HANDLES(CreateSolidBrush(activeCaption));
    HInactiveCaptionBrush = HANDLES(CreateSolidBrush(inactiveCaption));

    if (HNormalBkBrush == NULL || HFocusedBkBrush == NULL ||
        HSelectedBkBrush == NULL || HFocSelBkBrush == NULL ||
        HActiveCaptionBrush == NULL || HInactiveCaptionBrush == NULL ||
        HMenuSelectedBkBrush == NULL)
    {
        TRACE_E("Unable to create brush.");
        return FALSE;
    }

    HActiveNormalPen = HANDLES(CreatePen(PS_SOLID, 0, GetCOLORREF(CurrentColors[FOCUS_ACTIVE_NORMAL])));
    HActiveSelectedPen = HANDLES(CreatePen(PS_SOLID, 0, GetCOLORREF(CurrentColors[FOCUS_ACTIVE_SELECTED])));
    HInactiveNormalPen = HANDLES(CreatePen(PS_DOT, 0, GetCOLORREF(CurrentColors[FOCUS_FG_INACTIVE_NORMAL])));
    HInactiveSelectedPen = HANDLES(CreatePen(PS_DOT, 0, GetCOLORREF(CurrentColors[FOCUS_FG_INACTIVE_SELECTED])));

    HThumbnailNormalPen = HANDLES(CreatePen(PS_SOLID, 0, GetCOLORREF(CurrentColors[THUMBNAIL_FRAME_NORMAL])));
    HThumbnailFucsedPen = HANDLES(CreatePen(PS_SOLID, 0, GetCOLORREF(CurrentColors[THUMBNAIL_FRAME_FOCUSED])));
    HThumbnailSelectedPen = HANDLES(CreatePen(PS_SOLID, 0, GetCOLORREF(CurrentColors[THUMBNAIL_FRAME_SELECTED])));
    HThumbnailFocSelPen = HANDLES(CreatePen(PS_SOLID, 0, GetCOLORREF(CurrentColors[THUMBNAIL_FRAME_FOCSEL])));

    RebuildThemeChromeBrushes(); // feature 028: chrome brushes follow the theme

    BtnShadowPen = HANDLES(CreatePen(PS_SOLID, 0, ThemeSysColor(COLOR_BTNSHADOW)));
    BtnHilightPen = HANDLES(CreatePen(PS_SOLID, 0, ThemeSysColor(COLOR_BTNHILIGHT)));
    Btn3DLightPen = HANDLES(CreatePen(PS_SOLID, 0, ThemeSysColor(COLOR_3DLIGHT)));
    BtnFacePen = HANDLES(CreatePen(PS_SOLID, 0, ThemeSysColor(COLOR_BTNFACE)));
    WndFramePen = HANDLES(CreatePen(PS_SOLID, 0, ThemeSysColor(COLOR_WINDOWFRAME)));
    WndPen = HANDLES(CreatePen(PS_SOLID, 0, ThemeSysColor(COLOR_WINDOW)));
    if (HActiveNormalPen == NULL || HActiveSelectedPen == NULL ||
        HInactiveNormalPen == NULL || HInactiveSelectedPen == NULL ||
        HThumbnailNormalPen == NULL || HThumbnailFucsedPen == NULL ||
        HThumbnailSelectedPen == NULL || HThumbnailFocSelPen == NULL ||
        BtnShadowPen == NULL || BtnHilightPen == NULL || BtnFacePen == NULL ||
        Btn3DLightPen == NULL || WndFramePen == NULL || WndPen == NULL)
    {
        TRACE_E("Unable to create a pen.");
        return FALSE;
    }

    // feature 028: in the Dark theme BTNSHADOW/BTNHILIGHT are bevel colors
    // (nearly black) - glyphs remapped to them would vanish on dark surfaces,
    // so the Dark theme uses explicit light glyph shades instead
    BOOL darkGlyphs = IsDarkThemeActive();
    COLORREF glyphShadow = darkGlyphs ? ThemeSysColor(COLOR_GRAYTEXT) : GetSysColor(COLOR_BTNSHADOW);
    COLORREF glyphHilight = darkGlyphs ? RGB(200, 200, 200) : GetSysColor(COLOR_BTNHILIGHT);

    COLORMAP clrMap[3];
    clrMap[0].from = RGB(255, 0, 255);
    clrMap[0].to = ThemeSysColor(COLOR_BTNFACE);
    clrMap[1].from = RGB(255, 255, 255);
    clrMap[1].to = darkGlyphs ? THEME_DARK_SORT_ARROW : glyphHilight; // feature 550: calm in Dark
    clrMap[2].from = RGB(128, 128, 128);
    clrMap[2].to = darkGlyphs ? THEME_DARK_SORT_ARROW_SHADOW : glyphShadow;
    HHeaderSort = HANDLES(CreateMappedBitmap(HInstance, IDB_HEADER, 0, clrMap, 3));
    if (HHeaderSort == NULL)
    {
        TRACE_E("Unable to load bitmap HHeaderSort.");
        return FALSE;
    }

    clrMap[0].from = RGB(128, 128, 128); // seda -> COLOR_BTNSHADOW
    clrMap[0].to = glyphShadow;
    clrMap[1].from = RGB(0, 0, 0); // cerna -> COLOR_BTNTEXT
    clrMap[1].to = ThemeSysColor(COLOR_BTNTEXT);
    clrMap[2].from = RGB(255, 255, 255); // bila -> pruhledna
    clrMap[2].to = RGB(255, 0, 255);
    HBITMAP hBottomTB = HANDLES(CreateMappedBitmap(HInstance, IDB_BOTTOMTOOLBAR, 0, clrMap, 3));
    BOOL remapWhite = FALSE;
    if (GetCurrentBPP() > 8)
    {
        clrMap[2].from = RGB(255, 255, 255); // bila -> svetle sedivou (at to tak nerve)
        // feature 028: in the Dark theme the key-cap interior must stay dark,
        // otherwise the glyphs render as solid light squares
        clrMap[2].to = darkGlyphs ? RGB(60, 60, 60) : RGB(235, 235, 235);
        remapWhite = TRUE;
    }
    HBITMAP hHotBottomTB = HANDLES(CreateMappedBitmap(HInstance, IDB_BOTTOMTOOLBAR, 0, clrMap, remapWhite ? 3 : 2));
    ImageList_RemoveAll(HBottomTBImageList);
    ImageList_AddMasked(HBottomTBImageList, hBottomTB, RGB(255, 0, 255));
    ImageList_RemoveAll(HHotBottomTBImageList);
    ImageList_AddMasked(HHotBottomTBImageList, hHotBottomTB, RGB(255, 0, 255));
    HANDLES(DeleteObject(hBottomTB));
    HANDLES(DeleteObject(hHotBottomTB));
    ImageList_SetBkColor(HBottomTBImageList, ThemeSysColor(COLOR_BTNFACE));
    ImageList_SetBkColor(HHotBottomTBImageList, ThemeSysColor(COLOR_BTNFACE));
    return TRUE;
}

// ****************************************************************************

// feature 536: a change of the scaling comes while a menu may be open (also in a Find window, which shows the
// user menu): its items hold the handles of these icons. They live until a rebuild that finds no user menu open.
static TDirectArray<HICON> RetiredIcons(20, 20);

static void ReleaseMenuIcon(HICON icon, BOOL retire)
{
    if (retire)
    {
        RetiredIcons.Add(icon);
        if (!RetiredIcons.IsGood())
            RetiredIcons.ResetState(); // low memory: the icon is left to the end of the process
    }
    else
        HANDLES(DestroyIcon(icon));
}

void ReleaseGraphics(BOOL colorsOnly, BOOL rebuild, BOOL dpiOnly)
{
    if (!colorsOnly && (!rebuild || !UserMenuIconBkgndReader.AreUserMenuIconsInUse()))
    {
        for (int r = 0; r < RetiredIcons.Count; r++)
            HANDLES(DestroyIcon(RetiredIcons[r]));
        RetiredIcons.DestroyMembers();
    }
    if (!colorsOnly)
    {
        int i;
        for (i = 0; i < ICONSIZE_COUNT; i++)
        {
            if (HSharedOverlays[i] != NULL)
            {
                HANDLES(DestroyIcon(HSharedOverlays[i]));
                HSharedOverlays[i] = NULL;
            }
            if (HShortcutOverlays[i] != NULL)
            {
                HANDLES(DestroyIcon(HShortcutOverlays[i]));
                HShortcutOverlays[i] = NULL;
            }
            if (HSlowFileOverlays[i] != NULL)
            {
                HANDLES(DestroyIcon(HSlowFileOverlays[i]));
                HSlowFileOverlays[i] = NULL;
            }
        }

        if (HGroupIcon != NULL)
        {
            ReleaseMenuIcon(HGroupIcon, rebuild);
            HGroupIcon = NULL;
        }

        // feature 047: destroy the gallery variants before HFavoritIcon; [0] and
        // any failed variant alias HFavoritIcon and must not be destroyed twice
        for (int hpi = 0; hpi < HOT_PATH_ICON_COUNT; hpi++)
        {
            if (HHotPathIcons[hpi] != NULL && HHotPathIcons[hpi] != HFavoritIcon)
                ReleaseMenuIcon(HHotPathIcons[hpi], rebuild);
            HHotPathIcons[hpi] = NULL;
        }

        if (HFavoritIcon != NULL)
        {
            ReleaseMenuIcon(HFavoritIcon, rebuild);
            HFavoritIcon = NULL;
        }

        if (dpiOnly)
        {
            // the rest does not depend on the scaling and Find, viewer and menu threads draw with it
            for (i = 0; i < ICONSIZE_COUNT; i++)
            {
                if (SimpleIconLists[i] != NULL)
                {
                    delete SimpleIconLists[i];
                    SimpleIconLists[i] = NULL;
                }
            }
            if (ThrobberFrames != NULL)
            {
                delete ThrobberFrames;
                ThrobberFrames = NULL;
            }
            if (LockFrames != NULL)
            {
                delete LockFrames;
                LockFrames = NULL;
            }
            return;
        }

        if (HZoomBitmap != NULL)
        {
            HANDLES(DeleteObject(HZoomBitmap));
            HZoomBitmap = NULL;
        }

        if (HFilter != NULL)
        {
            HANDLES(DeleteObject(HFilter));
            HFilter = NULL;
        }

        if (HUpDownBitmap != NULL)
        {
            HANDLES(DeleteObject(HUpDownBitmap));
            HUpDownBitmap = NULL;
        }
    }

    if (HNormalBkBrush != NULL)
    {
        HANDLES(DeleteObject(HNormalBkBrush));
        HNormalBkBrush = NULL;
    }
    if (HFocusedBkBrush != NULL)
    {
        HANDLES(DeleteObject(HFocusedBkBrush));
        HFocusedBkBrush = NULL;
    }
    if (HSelectedBkBrush != NULL)
    {
        HANDLES(DeleteObject(HSelectedBkBrush));
        HSelectedBkBrush = NULL;
    }
    if (HFocSelBkBrush != NULL)
    {
        HANDLES(DeleteObject(HFocSelBkBrush));
        HFocSelBkBrush = NULL;
    }
    if (HActiveCaptionBrush != NULL)
    {
        HANDLES(DeleteObject(HActiveCaptionBrush));
        HActiveCaptionBrush = NULL;
    }
    if (HInactiveCaptionBrush != NULL)
    {
        HANDLES(DeleteObject(HInactiveCaptionBrush));
        HInactiveCaptionBrush = NULL;
    }
    if (HActiveNormalPen != NULL)
    {
        HANDLES(DeleteObject(HActiveNormalPen));
        HActiveNormalPen = NULL;
    }
    if (HActiveSelectedPen != NULL)
    {
        HANDLES(DeleteObject(HActiveSelectedPen));
        HActiveSelectedPen = NULL;
    }
    if (HInactiveNormalPen != NULL)
    {
        HANDLES(DeleteObject(HInactiveNormalPen));
        HInactiveNormalPen = NULL;
    }
    if (HInactiveSelectedPen != NULL)
    {
        HANDLES(DeleteObject(HInactiveSelectedPen));
        HInactiveSelectedPen = NULL;
    }
    if (HThumbnailNormalPen != NULL)
    {
        HANDLES(DeleteObject(HThumbnailNormalPen));
        HThumbnailNormalPen = NULL;
    }
    if (HThumbnailFucsedPen != NULL)
    {
        HANDLES(DeleteObject(HThumbnailFucsedPen));
        HThumbnailFucsedPen = NULL;
    }
    if (HThumbnailSelectedPen != NULL)
    {
        HANDLES(DeleteObject(HThumbnailSelectedPen));
        HThumbnailSelectedPen = NULL;
    }
    if (HThumbnailFocSelPen != NULL)
    {
        HANDLES(DeleteObject(HThumbnailFocSelPen));
        HThumbnailFocSelPen = NULL;
    }
    if (BtnShadowPen != NULL)
    {
        HANDLES(DeleteObject(BtnShadowPen));
        BtnShadowPen = NULL;
    }
    if (BtnHilightPen != NULL)
    {
        HANDLES(DeleteObject(BtnHilightPen));
        BtnHilightPen = NULL;
    }
    if (Btn3DLightPen != NULL)
    {
        HANDLES(DeleteObject(Btn3DLightPen));
        Btn3DLightPen = NULL;
    }
    if (BtnFacePen != NULL)
    {
        HANDLES(DeleteObject(BtnFacePen));
        BtnFacePen = NULL;
    }
    if (WndFramePen != NULL)
    {
        HANDLES(DeleteObject(WndFramePen));
        WndFramePen = NULL;
    }
    if (WndPen != NULL)
    {
        HANDLES(DeleteObject(WndPen));
        WndPen = NULL;
    }
    if (HHeaderSort != NULL)
    {
        HANDLES(DeleteObject(HHeaderSort));
        HHeaderSort = NULL;
    }

    if (!colorsOnly)
    {
        if (HDitherBrush != NULL)
        {
            HANDLES(DeleteObject(HDitherBrush));
            HDitherBrush = NULL;
        }
        if (HBottomTBImageList != NULL)
        {
            ImageList_Destroy(HBottomTBImageList);
            HBottomTBImageList = NULL;
        }
        if (HHotBottomTBImageList != NULL)
        {
            ImageList_Destroy(HHotBottomTBImageList);
            HHotBottomTBImageList = NULL;
        }
        int i;
        for (i = 0; i < ICONSIZE_COUNT; i++)
        {
            if (SimpleIconLists[i] != NULL)
            {
                delete SimpleIconLists[i];
                SimpleIconLists[i] = NULL;
            }
        }
        if (ThrobberFrames != NULL)
        {
            delete ThrobberFrames;
            ThrobberFrames = NULL;
        }
        if (LockFrames != NULL)
        {
            delete LockFrames;
            LockFrames = NULL;
        }
        if (rebuild)
            return; // feature 536: InitializeGraphics follows, the icon libraries stay loaded
        SalDpiReleaseGraphics();
        if (Shell32DLL != NULL)
        {
            HANDLES(FreeLibrary(Shell32DLL));
            Shell32DLL = NULL;
        }
        if (ImageResDLL != NULL)
        {
            HANDLES(FreeLibrary(ImageResDLL));
            ImageResDLL = NULL;
        }
    }
}

// ****************************************************************************

char* NumberToStr(char* buffer, const CQuadWord& number)
{
    _ui64toa(number.Value, buffer, 10);
    int l = (int)strlen(buffer);
    char* s = buffer + l;
    int c = 0;
    while (--s > buffer)
    {
        if ((++c % 3) == 0)
        {
            memmove(s + ThousandsSeparatorLen, s, (c / 3) * 3 + (c / 3 - 1) * ThousandsSeparatorLen + 1);
            memcpy(s, ThousandsSeparator, ThousandsSeparatorLen);
        }
    }
    return buffer;
}

int NumberToStr2(char* buffer, const CQuadWord& number)
{
    _ui64toa(number.Value, buffer, 10);
    int l = (int)strlen(buffer);
    char* s = buffer + l;
    int c = 0;
    while (--s > buffer)
    {
        if ((++c % 3) == 0)
        {
            memmove(s + ThousandsSeparatorLen, s, (c / 3) * 3 + (c / 3 - 1) * ThousandsSeparatorLen + 1);
            memcpy(s, ThousandsSeparator, ThousandsSeparatorLen);
            l += ThousandsSeparatorLen;
        }
    }
    return l;
}

// ****************************************************************************

BOOL PointToLocalDecimalSeparator(char* buffer, int bufferSize)
{
    char* s = strrchr(buffer, '.');
    if (s != NULL)
    {
        int len = (int)strlen(buffer);
        if (len - 1 + DecimalSeparatorLen > bufferSize - 1)
        {
            TRACE_E("PointToLocalDecimalSeparator() small buffer!");
            return FALSE;
        }
        memmove(s + DecimalSeparatorLen, s + 1, len - (s - buffer));
        memcpy(s, DecimalSeparator, DecimalSeparatorLen);
    }
    return TRUE;
}

// ****************************************************************************
//
// GetCmdLine - ziskani parametru z prikazove radky
//
// buf + size - buffer pro parametry
// argv - pole ukazatelu, ktere se naplni parametry
// argCount - na vstupu je to pocet prvku v argv, na vystupu obsahuje pocet parametru
// cmdLine - parametry prikazove radky (bez jmena .exe souboru - z WinMain)

BOOL GetCmdLine(char* buf, int size, char* argv[], int& argCount, char* cmdLine)
{
    int space = argCount;
    argCount = 0;
    char* c = buf;
    char* end = buf + size;

    char* s = cmdLine;
    char term;
    while (*s != 0)
    {
        if (*s == '"') // pocatecni '"'
        {
            if (*++s == 0)
                break;
            term = '"';
        }
        else
            term = ' ';

        if (argCount < space && c < end)
            argv[argCount++] = c;
        else
            return c < end; // chyba jen pokud je maly buffer

        while (1)
        {
            if (*s == term || *s == 0)
            {
                if (*s == 0 || term != '"' || *++s != '"') // neni-li to nahrada "" -> "
                {
                    if (*s != 0)
                        s++;
                    while (*s != 0 && *s == ' ')
                        s++;
                    if (c < end)
                    {
                        *c++ = 0;
                        break;
                    }
                    else
                        return FALSE;
                }
            }
            if (c < end)
                *c++ = *s++;
            else
                return FALSE;
        }
    }
    return TRUE;
}

// ****************************************************************************
//
// GetComCtlVersion
//

typedef struct _DllVersionInfo
{
    DWORD cbSize;
    DWORD dwMajorVersion; // Major version
    DWORD dwMinorVersion; // Minor version
    DWORD dwBuildNumber;  // Build number
    DWORD dwPlatformID;   // DLLVER_PLATFORM_*
} DLLVERSIONINFO;

typedef HRESULT(CALLBACK* DLLGETVERSIONPROC)(DLLVERSIONINFO*);

HRESULT GetComCtlVersion(LPDWORD pdwMajor, LPDWORD pdwMinor)
{
    HINSTANCE hComCtl;
    //load the DLL
    hComCtl = HANDLES(LoadLibraryExW(L"comctl32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (hComCtl)
    {
        HRESULT hr = S_OK;
        DLLGETVERSIONPROC pDllGetVersion;
        /*
     You must get this function explicitly because earlier versions of the DLL
     don't implement this function. That makes the lack of implementation of the
     function a version marker in itself.
    */
        pDllGetVersion = (DLLGETVERSIONPROC)GetProcAddress(hComCtl, TEXT("DllGetVersion")); // nema header
        if (pDllGetVersion)
        {
            DLLVERSIONINFO dvi;
            ZeroMemory(&dvi, sizeof(dvi));
            dvi.cbSize = sizeof(dvi);
            hr = (*pDllGetVersion)(&dvi);
            if (SUCCEEDED(hr))
            {
                *pdwMajor = dvi.dwMajorVersion;
                *pdwMinor = dvi.dwMinorVersion;
            }
            else
            {
                hr = E_FAIL;
            }
        }
        else
        {
            /*
      If GetProcAddress failed, then the DLL is a version previous to the one
      shipped with IE 3.x.
      */
            *pdwMajor = 4;
            *pdwMinor = 0;
        }
        HANDLES(FreeLibrary(hComCtl));
        return hr;
    }
    TRACE_E("LoadLibrary on comctl32.dll failed");
    return E_FAIL;
}

// ****************************************************************************

void InitDefaultDir()
{
    char dir[4] = " :\\";
    char d;
    for (d = 'A'; d <= 'Z'; d++)
    {
        dir[0] = d;
        strcpy(DefaultDir[d - 'A'], dir);
    }
}

// ****************************************************************************

BOOL PackErrorHandler(HWND parent, const WORD err, ...)
{
    va_list argList;
    BOOL ret = FALSE;

    parent = parent == NULL ? (MainWindow != NULL ? MainWindow->HWindow : NULL) : parent;

    // Feature 127: the inserts are names, paths and GetErrorText texts (UTF-8), so the template
    // is read as UTF-8 and the message is composed here - FormatMessage (an A call) would read
    // the bytes in the code page. Every template has plain %1..%9 string inserts only. An insert
    // that still comes in the code page (the LoadStr texts of the archivers' return codes) is
    // converted on its own. The message is never cut: the buffer is as long as the text.
    const char* tmpl = LoadStrU8(err);
    int count = SalInsertsCount(tmpl);
    char* inserts[9];
    va_start(argList, err);
    int i;
    for (i = 0; i < count; i++)
    {
        const char* arg = va_arg(argList, const char*);
        inserts[i] = SalLegacyToU8Alloc(arg != NULL ? arg : "");
    }
    va_end(argList);
    char* buff = SalInsertsExpandAlloc(tmpl, inserts, count);
    if (buff != NULL)
    {
        if (err < IDS_PACKQRY_PREFIX)
            SalMessageBox(parent, buff, LoadStrU8(IDS_PACKERR_TITLE), MB_OK | MB_ICONEXCLAMATION);
        else
            ret = SalMessageBox(parent, buff, LoadStrU8(IDS_PACKERR_TITLE), MB_OKCANCEL | MB_ICONQUESTION) == IDOK;
        free(buff);
    }
    else
        TRACE_E(LOW_MEMORY);
    for (i = 0; i < count; i++)
    {
        if (inserts[i] != NULL)
            free(inserts[i]);
    }
    return ret;
}

//
// ****************************************************************************
// ColorsChanged
//

void ColorsChanged(BOOL refresh, BOOL colorsOnly, BOOL reloadUMIcons, BOOL dpiOnly)
{
    CALL_STACK_MESSAGE2("ColorsChanged(%d)", refresh);
    // POZOR! fonts musi byt FALSE, aby nedoslo k zmene handlu fontu, o ktere
    // se museji dozvedet toolbary, ktere jej pouzivaji
    ReleaseGraphics(colorsOnly, TRUE, dpiOnly);
    InitializeGraphics(colorsOnly, dpiOnly);
    ItemBitmap.ReCreateForScreenDC();
    // feature 049 (G4): the theme-engine contract mandates the CURRENT
    // array here; in the Default theme it aliases ViewerColors (unchanged
    // behavior), in Dark it points at DarkViewerColors whose entries carry
    // no SCF_DEFAULT flags, so the seeding is a deliberate no-op
    UpdateViewerColors(CurrentViewerColors);
    if (!colorsOnly)
        ShellIconOverlays.ColorsChanged();

    if (MainWindow != NULL && MainWindow->EditWindow != NULL)
        MainWindow->EditWindow->SetFont();

    Associations.ColorsChanged();

    if (MainWindow != NULL)
    {
        MainWindow->OnColorsChanged(reloadUMIcons);
        // feature 244: a searching panel's tint follows the new colours
        if (MainWindow->LeftPanel != NULL)
            MainWindow->LeftPanel->QFUpdateIndication();
        if (MainWindow->RightPanel != NULL)
            MainWindow->RightPanel->QFUpdateIndication();
    }

    // dame vedet findum o zmene barev
    // feature 536: another scaling of the main window changes nothing for Find and viewer windows
    if (!dpiOnly)
        FindDialogQueue.BroadcastMessage(WM_USER_COLORCHANGEFIND, 0, 0);

    // rozesleme tuto novinku i mezi plug-iny
    Plugins.Event(PLUGINEVENT_COLORSCHANGED, 0);

    if (MainWindow != NULL && MainWindow->HTopRebar != NULL)
        SendMessage(MainWindow->HTopRebar, RB_SETBKCOLOR, 0, (LPARAM)ThemeSysColor(COLOR_BTNFACE));

    if (refresh && MainWindow != NULL)
    {
        InvalidateRect(MainWindow->HWindow, NULL, TRUE);
    }
    // Internal Viewer a Find:  obnova vsech oken
    if (!dpiOnly)
        BroadcastConfigChanged();
}

#ifdef USE_BETA_EXPIRATION_DATE

int ShowBetaExpDlg()
{
    CBetaExpiredDialog dlg(NULL);
    return (int)dlg.Execute();
}

#endif // USE_BETA_EXPIRATION_DATE

//
// ****************************************************************************

struct VS_VERSIONINFO_HEADER
{
    WORD wLength;
    WORD wValueLength;
    WORD wType;
};

BOOL GetModuleVersion(HINSTANCE hModule, WORD* major, WORD* minor)
{
    HRSRC hRes = FindResource(hModule, MAKEINTRESOURCE(VS_VERSION_INFO), RT_VERSION);
    if (hRes == NULL)
        return FALSE;

    HGLOBAL hVer = LoadResource(hModule, hRes);
    if (hVer == NULL)
        return FALSE;

    DWORD resSize = SizeofResource(hModule, hRes);
    const BYTE* first = (BYTE*)LockResource(hVer);
    if (resSize == 0 || first == 0)
        return FALSE;

    const BYTE* iterator = first + sizeof(VS_VERSIONINFO_HEADER);

    DWORD signature = 0xFEEF04BD;

    while (memcmp(iterator, &signature, 4) != 0)
    {
        iterator++;
        if (iterator + 4 >= first + resSize)
            return FALSE;
    }

    VS_FIXEDFILEINFO* ffi = (VS_FIXEDFILEINFO*)iterator;

    *major = HIWORD(ffi->dwFileVersionMS);
    *minor = LOWORD(ffi->dwFileVersionMS);

    return TRUE;
}

//****************************************************************************
//
// CMessagesKeeper
//

CMessagesKeeper::CMessagesKeeper()
{
    Index = 0;
    Count = 0;
}

void CMessagesKeeper::Add(const MSG* msg)
{
    Messages[Index] = *msg;
    Index = (Index + 1) % MESSAGES_KEEPER_COUNT;
    if (Count < MESSAGES_KEEPER_COUNT)
        Count++;
}

void CMessagesKeeper::Print(char* buffer, int buffMax, int index)
{
    if (buffMax <= 0)
        return;
    if (index >= Count)
    {
        _snprintf_s(buffer, buffMax, _TRUNCATE, "(error)");
    }
    else
    {
        int i;
        if (Count == MESSAGES_KEEPER_COUNT)
            i = (Index + index) % MESSAGES_KEEPER_COUNT;
        else
            i = index;
        const MSG* msg = &Messages[i];
        _snprintf_s(buffer, buffMax, _TRUNCATE, "w=0x%p m=0x%X w=0x%IX l=0x%IX t=%u p=%d,%d",
                    msg->hwnd, msg->message, msg->wParam, msg->lParam, msg->time - SalamanderExceptionTime, msg->pt.x, msg->pt.y);
    }
}

CMessagesKeeper MessagesKeeper;

typedef VOID(WINAPI* FDisableProcessWindowsGhosting)(VOID);

void TurnOFFWindowGhosting() // kdyz se "ghosting" nevypne, schovavaji se safe-wait-okenka po peti sekundach "not responding" stavu aplikace (kdyz aplikace nezpracovava zpravy)
{
    if (User32DLL != NULL)
    {
        FDisableProcessWindowsGhosting disableProcessWindowsGhosting = (FDisableProcessWindowsGhosting)GetProcAddress(User32DLL, "DisableProcessWindowsGhosting"); // Min: XP
        if (disableProcessWindowsGhosting != NULL)
            disableProcessWindowsGhosting();
    }
}

//
// ****************************************************************************

void UIDToString(GUID* uid, char* buff, int buffSize)
{
    wchar_t buffw[64] = {0};
    StringFromGUID2(*uid, buffw, 64);
    WideCharToMultiByte(CP_ACP, 0, buffw, -1, buff, buffSize, NULL, NULL);
    buff[buffSize - 1] = 0;
}

void StringToUID(char* buff, GUID* uid)
{
    wchar_t buffw[64] = {0};
    MultiByteToWideChar(CP_ACP, 0, buff, -1, buffw, 64);
    buffw[63] = 0;
    CLSIDFromString(buffw, uid);
}

void CleanUID(char* uid)
{
    char* s = uid;
    char* d = uid;
    while (*s != 0)
    {
        while (*s == '{' || *s == '}' || *s == '-')
            s++;
        *d++ = *s++;
    }
}

//
// ****************************************************************************

//#ifdef MSVC_RUNTIME_CHECKS
char RTCErrorDescription[RTC_ERROR_DESCRIPTION_SIZE] = {0};
// custom reporting funkce opsana z MSDN - http://msdn.microsoft.com/en-us/library/cb00sk7k(v=VS.90).aspx
#pragma runtime_checks("", off)
int MyRTCErrorFunc(int errType, const wchar_t* file, int line,
                   const wchar_t* module, const wchar_t* format, ...)
{
    // Prevent re-entrance.
    static long running = 0;
    while (InterlockedExchange(&running, 1))
        Sleep(0);
    // Now, disable all RTC failures.
    int numErrors = _RTC_NumErrors();
    int* errors = (int*)_alloca(numErrors);
    for (int i = 0; i < numErrors; i++)
        errors[i] = _RTC_SetErrorType((_RTC_ErrorNumber)i, _RTC_ERRTYPE_IGNORE);

    // First, get the rtc error number from the var-arg list.
    va_list vl;
    va_start(vl, format);
    _RTC_ErrorNumber rtc_errnum = va_arg(vl, _RTC_ErrorNumber);
    va_end(vl);

    static wchar_t buf[RTC_ERROR_DESCRIPTION_SIZE];
    static char bufA[RTC_ERROR_DESCRIPTION_SIZE];
    const char* err = _RTC_GetErrDesc(rtc_errnum);
    _snwprintf_s(buf, _TRUNCATE, L"  Error Number: %d\r\n  Description: %S\r\n  Line: #%d\r\n  File: %s\r\n  Module: %s\r\n",
                 rtc_errnum,
                 err,
                 line,
                 file ? file : L"Unknown",
                 module ? module : L"Unknown");

    WideCharToMultiByte(CP_ACP, 0, buf, -1, bufA, RTC_ERROR_DESCRIPTION_SIZE, NULL, NULL);
    bufA[RTC_ERROR_DESCRIPTION_SIZE - 1] = 0;
    lstrcpyn(RTCErrorDescription, bufA, RTC_ERROR_DESCRIPTION_SIZE);

    // radeji to tady zalomime s exception, bude snad jasnejsi callstack - pokud by nebyl, muzeme tady tu exception odstranit
    // viz popis chovani _CrtDbgReportW - http://msdn.microsoft.com/en-us/library/8hyw4sy7(v=VS.90).aspx
    RaiseException(OPENSAL_EXCEPTION_RTC, 0, 0, NULL); // nase vlastni "rtc" exception

    // sem uz se nedostaneme, proces byl ukoncen; pokracuji jen z formalnich duvodu, kdybychom neco menili

    // Now, restore the RTC errortypes.
    for (int i = 0; i < numErrors; i++)
        _RTC_SetErrorType((_RTC_ErrorNumber)i, errors[i]);
    running = 0;

    return -1;
}
#pragma runtime_checks("", restore)
//#endif // MSVC_RUNTIME_CHECKS

//
// ****************************************************************************

#ifdef _DEBUG

DWORD LastCrtCheckMemoryTime; // kdy jsme posledne kontrolovali pamet v IDLE

#endif //_DEBUG

STDAPI _StrRetToBuf(STRRET* psr, LPCITEMIDLIST pidl, LPSTR pszBuf, UINT cchBuf);

BOOL FindPluginsWithoutImportedCfg(BOOL* doNotDeleteImportedCfg)
{
    char names[1000];
    int skipped;
    Plugins.RemoveNoLongerExistingPlugins(FALSE, TRUE, names, 1000, 10, &skipped, MainWindow->HWindow);
    if (names[0] != 0)
    {
        *doNotDeleteImportedCfg = TRUE;
        MSGBOXEX_PARAMS params;
        memset(&params, 0, sizeof(params));
        params.HParent = MainWindow->HWindow;
        params.Flags = MB_OKCANCEL | MB_ICONQUESTION;
        params.Caption = SALAMANDER_TEXT_VERSION;
        char skippedNames[200];
        skippedNames[0] = 0;
        if (skipped > 0)
            _snprintf_s(skippedNames, _TRUNCATE, LoadStrU8(IDS_NUMOFSKIPPEDPLUGINNAMES), skipped); // UTF-8: it goes into the UTF-8 message below (feature 127)
        char msg[2000];
        _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_NOTALLPLUGINSCFGIMPORTED), names, skippedNames); // UTF-8 template: the composed text is UTF-8 (feature 127)
        SalU8TrimIncompleteTail(msg); // a cut text ends at a whole character (feature 127)
        params.Text = msg;
        char aliasBtnNames[200];
        /* slouzi pro skript export_mnu.py, ktery generuje salmenu.mnu pro Translator
   nechame pro tlacitka msgboxu resit kolize hotkeys tim, ze simulujeme, ze jde o menu
MENU_TEMPLATE_ITEM MsgBoxButtons[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_STARTWITHOUTMISSINGPLUGINS
  {MNTT_IT, IDS_SELLANGEXITBUTTON
  {MNTT_PE, 0
};
*/
        sprintf(aliasBtnNames, "%d\t%s\t%d\t%s",
                DIALOG_OK, LoadStrU8(IDS_STARTWITHOUTMISSINGPLUGINS),
                DIALOG_CANCEL, LoadStrU8(IDS_SELLANGEXITBUTTON));
        params.AliasBtnNames = aliasBtnNames;
        return SalMessageBoxEx(&params) == IDCANCEL;
    }
    return FALSE;
}

void StartNotepad(const char* file)
{
    STARTUPINFO si = {0};
    PROCESS_INFORMATION pi;
    char buf[MAX_PATH];
    CSalHeapString cmdLine; // feature 525: any path a command line holds (a file of 260 bytes or more was not opened)

    if (!cmdLine.Printf("notepad.exe \"%s\"", file) || !SalPathFitsU8(cmdLine.Get(), SAL_PATHFIT_CMDLINE))
    {
        TRACE_E("StartNotepad(): low memory or too long file name");
        return;
    }

    SalGetSystemDirectoryU8(buf, MAX_PATH); // dame mu systemovy adresar, at neblokuje mazani soucasneho pracovniho adresare
    si.cb = sizeof(STARTUPINFO);
    if (SalCreateProcess(NULL, cmdLine.Get(), NULL, NULL, TRUE, CREATE_DEFAULT_ERROR_MODE | NORMAL_PRIORITY_CLASS,
                         NULL, buf, &si, &pi))
    {
        HANDLES(CloseHandle(pi.hProcess));
        HANDLES(CloseHandle(pi.hThread));
    }
}

BOOL RunningInCompatibilityMode()
{
    // Pokud bezime pod XP nebo nasledujicim OS, hrozi ze snazivy uzivatel zapnul
    // Compatibility Mode. Pokud tomu tak je, zobrazime varovani.
    // POZOR: Application Verifier nastavuje verzi Windows na novejsi nez skutecne je,
    // dela to pri testovani aplikace pri ziskavani "Windows 7 Software Logo".
    WORD kernel32major, kernel32minor;
    if (GetModuleVersion(GetModuleHandleW(L"kernel32.dll"), &kernel32major, &kernel32minor))
    {
        TRACE_I("kernel32.dll: " << kernel32major << ":" << kernel32minor);
        // musime zavolat GetVersionEx, protoze vraci hodnoty podle nastaveneho Compatibility Mode
        // (SalIsWindowsVersionOrGreater nastaveny Compatibility Mode ignoruje)
        OSVERSIONINFO os;
        os.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);

        // jen se vyhybame deprecated warningu, GetVersionEx snad bude vzdy a vsude
        typedef BOOL(WINAPI * FDynGetVersionExA)(LPOSVERSIONINFOA lpVersionInformation);
        FDynGetVersionExA DynGetVersionExA = (FDynGetVersionExA)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
                                                                               "GetVersionExA");
        if (DynGetVersionExA == NULL)
        {
            TRACE_E("RunningInCompatibilityMode(): unable to get address of GetVersionEx()");
            return FALSE;
        }

        DynGetVersionExA(&os);
        TRACE_I("GetVersionEx(): " << os.dwMajorVersion << ":" << os.dwMinorVersion);

        // aktualni verze Salamandera je manifestovana pro Windows 10
        const DWORD SAL_MANIFESTED_FOR_MAJOR = 10;
        const DWORD SAL_MANIFESTED_FOR_MINOR = 0;

        // GetVersionEx nikdy nevrati vic nez os.dwMajorVersion == SAL_MANIFESTED_FOR_MAJOR
        // a os.dwMinorVersion == SAL_MANIFESTED_FOR_MINOR, je-li tedy kernel32.dll vyssi
        // verze, nejsme schopni 100% detekovat Compatibility Mode, je potreba mafinestovat
        // Salamandera pro nove Windows a posunout konstanty SAL_MANIFESTED_FOR_MAJOR a
        // SAL_MANIFESTED_FOR_MINOR, detekujeme aspon nastaveni Compatibility Mode na
        // starsi Windows, nez pro ktera je Salamander manifestovan
        if (kernel32major > SAL_MANIFESTED_FOR_MAJOR ||
            kernel32major == SAL_MANIFESTED_FOR_MAJOR && kernel32minor > SAL_MANIFESTED_FOR_MINOR)
        {
            kernel32major = SAL_MANIFESTED_FOR_MAJOR;
            kernel32minor = SAL_MANIFESTED_FOR_MINOR;
            TRACE_I("kernel32.dll version was limited by Salamander's manifest to: " << kernel32major << ":" << kernel32minor);
        }
        if (kernel32major > os.dwMajorVersion || kernel32major == os.dwMajorVersion && kernel32minor > os.dwMinorVersion)
            return TRUE;
    }
    return FALSE;
}

void GetCommandLineParamExpandEnvVars(const char* argv, char* target, DWORD targetSize, BOOL hotpathForJumplist)
{
    BOOL tooLong = FALSE; // feature 097: a path that does not fit 'target' is refused, never cut
    if (hotpathForJumplist)
    {
        BOOL ret = ExpandHotPath(NULL, argv, target, targetSize, FALSE); // pokud neni syntax cesty OK, vyskoci TRACE_E, coz nas netrapi
        if (!ret)
        {
            TRACE_E("ExpandHotPath failed.");
            // pokud expanze selze, pouzijeme retezec bez expanze
            if (strlen(argv) >= targetSize)
                tooLong = TRUE;
            else
                lstrcpyn(target, argv, targetSize);
        }
    }
    else
    {
        // feature 004: expand through the W API - the A variant would destroy
        // UTF-8 bytes it interprets as the active code page
        BOOL expanded = FALSE;
        // feature 238: a folder whose name holds %...% and exists as given is not expanded
        // a relative argument is checked against the current folder (second review of 238)
        char* curDir238 = NULL;
        DWORD curNeed238 = GetCurrentDirectoryW(0, NULL);
        WCHAR* curW238 = curNeed238 > 0 ? (WCHAR*)malloc((curNeed238 + 1) * sizeof(WCHAR)) : NULL;
        if (curW238 != NULL && GetCurrentDirectoryW(curNeed238 + 1, curW238) > 0)
            curDir238 = SalWToU8Alloc(curW238, -1);
        free(curW238);
        BOOL literal = SalPercentPathExistsLiterally(argv, curDir238);
        free(curDir238);
        WCHAR* argvW = literal ? NULL : SalU8ToWAlloc(argv, -1);
        if (argvW != NULL)
        {
            DWORD needed = ExpandEnvironmentStringsW(argvW, NULL, 0);
            if (needed > 0)
            {
                WCHAR* expW = (WCHAR*)malloc(needed * sizeof(WCHAR));
                if (expW != NULL)
                {
                    if (ExpandEnvironmentStringsW(argvW, expW, needed) > 0)
                    {
                        char* expU8 = SalWToU8Alloc(expW, -1);
                        if (expU8 != NULL)
                        {
                            size_t expLen = strlen(expU8);
                            if (expLen < targetSize)
                            {
                                memcpy(target, expU8, expLen + 1);
                                expanded = TRUE;
                            }
                            else
                                tooLong = TRUE;
                            free(expU8);
                        }
                    }
                    free(expW);
                }
            }
            free(argvW);
        }
        if (!expanded && !tooLong)
        {
            if (!literal)
                TRACE_E("ExpandEnvironmentStrings failed.");
            // pokud expanze selze, pouzijeme retezec bez expanze
            if (strlen(argv) >= targetSize)
                tooLong = TRUE;
            else
                lstrcpyn(target, argv, targetSize);
        }
    }
    if (!tooLong && !IsPluginFSPath(target))
    {
        // feature 524: what a panel can open - Windows' long-path limit, counted in UTF-16 units
        // (checked once more below, after the value is made absolute)
        // a relative value that fits 'target' but not once it is made absolute would stay
        // relative and be resolved against the panel's path later: refused as well. The current
        // folder is read whole (it may be longer than MAX_PATH); when it cannot be read, a
        // relative value is refused too.
        char* curDirU8 = NULL;
        DWORD need = GetCurrentDirectoryW(0, NULL);
        if (need > 0)
        {
            WCHAR* curDirW = (WCHAR*)malloc((need + 1) * sizeof(WCHAR));
            if (curDirW != NULL)
            {
                DWORD got = GetCurrentDirectoryW(need + 1, curDirW);
                if (got > 0 && got <= need)
                    curDirU8 = SalWToU8Alloc(curDirW, -1);
                free(curDirW);
            }
        }
        const char* t = target;
        while (*t >= 1 && *t <= ' ')
            t++;
        BOOL isAbsolute = (t[0] != 0 && t[1] == ':' && t[2] == '\\') || (t[0] == '\\' && t[1] == '\\');
        if (curDirU8 != NULL)
        {
            int errTextID = 0;
            if (!SalGetFullName(target, &errTextID, curDirU8, NULL, NULL, targetSize) && errTextID == IDS_TOOLONGPATH)
                tooLong = TRUE;
            free(curDirU8);
        }
        else
        {
            if (!isAbsolute && *t != 0)
                tooLong = TRUE;
        }
        if (!tooLong && !SalPathFitsU8(target, SAL_PATHFIT_EXTENDED))
            tooLong = TRUE;
    }
    if (tooLong)
    {
        // the cut path could name another existing folder or archive: the parameter is not
        // applied (an empty path = "do not set") and the user is told why
        target[0] = 0;
        SalMessageBox(NULL, LoadStrU8(IDS_TOOLONGPATH), SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONEXCLAMATION);
    }
}

// feature 524: a -L/-R/-A path (expanded into 'value'; "" = refused or not given) is kept whole in
// '*whole' and, when an older running copy can take it, in its fixed field 'field' (2 * MAX_PATH)
static void SetCmdLinePanelPath(const char* value, char* field, char** whole)
{
    free(*whole);
    *whole = NULL;
    field[0] = 0;
    if (value == NULL || value[0] == 0)
        return;
    *whole = DupStr(value);
    if (*whole == NULL)
        return; // low memory: the path is not used at all (never a cut one)
    if (SalCmdLinePathFitsOlderCopy(value))
        memcpy(field, value, strlen(value) + 1);
}

// feature 524: TRUE once ParseCommandLineParameters told the user why it refuses (no second message)
static BOOL CmdLineRefusalShown = FALSE;

// feature 524: the -c configuration file whole or refused (it was cut to MAX_PATH bytes): FALSE when
// 'name' does not fit ConfigurationName or the limit Windows has for a file it opens (the import opens
// it in the extended form, so the classic 259 units do not apply)
static BOOL SetConfigurationNameWhole(const char* name)
{
    if (name == NULL || strlen(name) >= sizeof(ConfigurationName) || !SalPathFitsU8(name, SAL_PATHFIT_EXTENDED))
        return FALSE;
    memcpy(ConfigurationName, name, strlen(name) + 1);
    return TRUE;
}

// pokud jsou parametry OK, vraci TRUE, jinak vraci FALSE
// feature 524: 'paths' receives the -L/-R/-A paths whole (the fields of 'cmdLineParams' only those an
// older running copy can take)
BOOL ParseCommandLineParameters(LPSTR cmdLine, CCommandLineParams* cmdLineParams, CCommandLinePanelPaths* paths)
{
    // nechceme menit cesty, menit ikonu, menit prefix -- vse je potreba vynulovat
    ZeroMemory(cmdLineParams, sizeof(CCommandLineParams));
    paths->Clear();

    char* argv[20];
    int p = 20; // pocet prvku pole argv

    // feature 524: the APPDATA candidate of config.reg / a relative -c measured as Windows opens it
    // (it was MAX_PATH bytes: a name of CJK letters there was skipped and the start used the
    // candidate beside the program, which does not exist)
    CSalMaxPathBuffer curDirBuf;
    char* curDir = curDirBuf.Get();
    // feature 069 (F-P1-10): FileExists below is the strict UTF-8 facade, so a
    // config.reg sitting next to the executable was never found when the install
    // path is not ASCII.  ImportConfiguration's own open is converted with it -
    // it used to be an ANSI CreateFile, which is also why an accented -C path
    // (UTF-8 since feature 004) could not be opened either.
    // Feature 520: GetModuleFileNameU8 has no code-page fallback any more - when the program's
    // path does not fit MAX_PATH as UTF-8 there is no config.reg next to the .exe to look for
    // (ConfigurationName stays empty), only the one in APPDATA.
    const char* configReg = "config.reg";
    char* exeSlash;
    // feature 524: the program's path of any letters Windows starts it from (259 units, R9 - it was
    // MAX_PATH bytes), config.reg beside it as long as Windows opens it
    if (GetModuleFileNameU8(HInstance, ConfigurationName, sizeof(ConfigurationName)) != 0 &&
        (exeSlash = strrchr(ConfigurationName, '\\')) != NULL)
    {
        exeSlash[1] = 0;
        if (!SalPathAppend(ConfigurationName, configReg, sizeof(ConfigurationName)) ||
            !SalPathFitsU8(ConfigurationName, SAL_PATHFIT_EXTENDED))
            ConfigurationName[0] = 0;
    }
    else
        ConfigurationName[0] = 0;
    if ((ConfigurationName[0] == 0 || !FileExists(ConfigurationName)) && curDir != NULL &&
        GetOurPathInRoamingAPPDATA(curDir, curDirBuf.Size()) &&
        SalPathAppend(curDir, configReg, curDirBuf.Size()) && SalPathFitsU8(curDir, SAL_PATHFIT_EXTENDED) &&
        FileExists(curDir))
    { // pokud neexistuje soubor config.reg u .exe, hledame ho jeste v APPDATA
        memcpy(ConfigurationName, curDir, strlen(curDir) + 1); // both SAL_MAX_PATH_UTF8 bytes
        ConfigurationNameIgnoreIfNotExists = FALSE;
    }
    OpenReadmeInNotepad[0] = 0;

    // feature 004: WinMain hands us the ANSI command line, which destroys names
    // that the active code page cannot represent (e.g. decomposed accents). Take
    // the real command line from the OS and convert it to UTF-8 (our internal
    // encoding); the A version is used only if the wide one is unconvertible.
    char* cmdLineU8 = NULL;
    const WCHAR* cmdLineW = GetCommandLineW();
    if (cmdLineW != NULL)
    {
        const WCHAR* argsW = cmdLineW; // skip the program name (the A variant is passed without it)
        if (*argsW == L'"')
        {
            argsW++;
            while (*argsW != 0 && *argsW != L'"')
                argsW++;
            if (*argsW == L'"')
                argsW++;
        }
        else
        {
            while (*argsW != 0 && *argsW != L' ')
                argsW++;
        }
        while (*argsW == L' ')
            argsW++;
        cmdLineU8 = SalWToU8Alloc(argsW, -1);
        if (cmdLineU8 != NULL)
            cmdLine = cmdLineU8;
    }
    struct CCmdLineU8Free
    {
        char* P;
        ~CCmdLineU8Free() { free(P); }
    } cmdLineU8Free = {cmdLineU8};

    // feature 524: the arguments are as long as the command line (was 4,096 bytes: two long -L/-R
    // paths of CJK letters did not fit)
    size_t bufSize = strlen(cmdLine) + 1;
    char* buf = (char*)malloc(bufSize);
    struct CBufFree
    {
        char* P;
        ~CBufFree() { free(P); }
    } bufFree = {buf};
    if (buf == NULL)
        return FALSE;
    // the expanded value of one -L/-R/-A path (any length Windows takes)
    CSalMaxPathBuffer expanded;
    if (expanded.Get() == NULL)
        return FALSE;

    if (GetCmdLine(buf, (int)bufSize, argv, p, cmdLine))
    {
        int i;
        for (i = 0; i < p; i++)
        {
            if (StrICmp(argv[i], "-l") == 0) // left panel path
            {
                if (i + 1 < p)
                {
                    GetCommandLineParamExpandEnvVars(argv[i + 1], expanded, expanded.Size(), FALSE);
                    SetCmdLinePanelPath(expanded, cmdLineParams->LeftPath, &paths->Left);
                    i++;
                    continue;
                }
            }

            if (StrICmp(argv[i], "-r") == 0) // right panel path
            {
                if (i + 1 < p)
                {
                    GetCommandLineParamExpandEnvVars(argv[i + 1], expanded, expanded.Size(), FALSE);
                    SetCmdLinePanelPath(expanded, cmdLineParams->RightPath, &paths->Right);
                    i++;
                    continue;
                }
            }

            if (StrICmp(argv[i], "-a") == 0) // active panel path
            {
                if (i + 1 < p)
                {
                    GetCommandLineParamExpandEnvVars(argv[i + 1], expanded, expanded.Size(), FALSE);
                    SetCmdLinePanelPath(expanded, cmdLineParams->ActivePath, &paths->Active);
                    i++;
                    continue;
                }
            }

            if (StrICmp(argv[i], "-aj") == 0) // active panel path (hot paths syntax for jumplist) - interni, nedokumentovane
            {
                if (i + 1 < p)
                {
                    GetCommandLineParamExpandEnvVars(argv[i + 1], expanded, expanded.Size(), TRUE);
                    SetCmdLinePanelPath(expanded, cmdLineParams->ActivePath, &paths->Active);
                    i++;
                    continue;
                }
            }

            if (StrICmp(argv[i], "-c") == 0) // default config file
            {
                if (i + 1 < p)
                {
                    char* s = argv[i + 1];
                    if (*s == '\\' && *(s + 1) == '\\' || // UNC full path
                        *s != 0 && *(s + 1) == ':')       // "c:\" full path
                    {                                     // plne jmeno
                        // feature 524: refused, never cut (it was cut to MAX_PATH bytes)
                        if (!SetConfigurationNameWhole(argv[i + 1]))
                        {
                            SalMessageBox(NULL, LoadStrU8(IDS_TOOLONGPATH), SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONEXCLAMATION);
                            CmdLineRefusalShown = TRUE;
                            return FALSE;
                        }
                    }
                    else // relativni jmeno
                    {
                        // feature 069 (F-P1-10): see the note at the first producer
                        // feature 520: no code-page fallback - a program path that does not fit
                        // leaves only the APPDATA candidate (never a name relative to the current folder)
                        char* exeSlash2;
                        // feature 524: beside the program as long as Windows opens it; a name that
                        // fits neither there nor in APPDATA is refused like a full one (it was left
                        // unused and the start went on without the requested configuration)
                        BOOL tooLong = FALSE;
                        if (GetModuleFileNameU8(HInstance, ConfigurationName, sizeof(ConfigurationName)) != 0 &&
                            (exeSlash2 = strrchr(ConfigurationName, '\\')) != NULL)
                        {
                            exeSlash2[1] = 0;
                            if (!SalPathAppend(ConfigurationName, s, sizeof(ConfigurationName)) ||
                                !SalPathFitsU8(ConfigurationName, SAL_PATHFIT_EXTENDED))
                            {
                                ConfigurationName[0] = 0;
                                tooLong = TRUE;
                            }
                        }
                        else
                            ConfigurationName[0] = 0;
                        if (ConfigurationName[0] == 0 || !FileExists(ConfigurationName))
                        { // pokud neexistuje relativne zadany soubor za -C u .exe, hledame ho jeste v APPDATA
                            if (curDir != NULL && GetOurPathInRoamingAPPDATA(curDir, curDirBuf.Size()) &&
                                SalPathAppend(curDir, s, curDirBuf.Size()) &&
                                SalPathFitsU8(curDir, SAL_PATHFIT_EXTENDED) && FileExists(curDir))
                            {
                                memcpy(ConfigurationName, curDir, strlen(curDir) + 1); // both SAL_MAX_PATH_UTF8 bytes
                                tooLong = FALSE;
                            }
                        }
                        if (tooLong)
                        {
                            SalMessageBox(NULL, LoadStrU8(IDS_TOOLONGPATH), SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONEXCLAMATION);
                            CmdLineRefusalShown = TRUE;
                            return FALSE;
                        }
                    }
                    ConfigurationNameIgnoreIfNotExists = FALSE;
                    i++;
                    continue;
                }
            }

            if (StrICmp(argv[i], "-i") == 0) // icon index
            {
                if (i + 1 < p)
                {
                    char* s = argv[i + 1];
                    if ((*s == '0' || *s == '1' || *s == '2' || *s == '3') && *(s + 1) == 0) // 0, 1, 2, 3
                    {
                        Configuration.MainWindowIconIndexForced = (*s - '0');

                        cmdLineParams->SetMainWindowIconIndex = TRUE;
                        cmdLineParams->MainWindowIconIndex = Configuration.MainWindowIconIndexForced;
                    }
                    i++;
                    continue;
                }
            }

            if (StrICmp(argv[i], "-t") == 0) // title prefix
            {
                if (i + 1 < p)
                {
                    Configuration.UseTitleBarPrefixForced = TRUE;
                    char* s = argv[i + 1];
                    if (*s != 0)
                    {
                        lstrcpyn(Configuration.TitleBarPrefixForced, s, TITLE_PREFIX_MAX);

                        cmdLineParams->SetTitlePrefix = TRUE;
                        lstrcpyn(cmdLineParams->TitlePrefix, s, MAX_PATH);
                    }
                    i++;
                    continue;
                }
            }

            if (StrICmp(argv[i], "-o") == 0) // tvarime se, jako by bylo nahozene OnlyOneIstance
            {
                Configuration.ForceOnlyOneInstance = TRUE;
                continue;
            }

            if (StrICmp(argv[i], "-p") == 0) // activate panel
            {
                if (i + 1 < p)
                {
                    char* s = argv[i + 1];
                    if ((*s == '0' || *s == '1' || *s == '2') && *(s + 1) == 0) // 0, 1, 2
                    {
                        cmdLineParams->ActivatePanel = (*s - '0');
                    }
                    i++;
                    continue;
                }
            }

            // feature 420: the update test mode (new multi-word options take two dashes, the old
            // single-dash switches stay as they are); never stored, never passed to a restart
            if (StrICmp(argv[i], "--updatetest") == 0)
            {
#ifdef TC_PORTABLE
                // feature 428: the test mode repeats an installation - the portable edition never installs
                SalMessageBox(NULL, LoadStrU8(IDS_UPDATE_NOTEST_PORTABLE), SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONINFORMATION);
#else
                UpdateTestMode = TRUE;
#endif
                continue;
            }

            if (StrICmp(argv[i], "-run_notepad") == 0 && i + 1 < p)
            { // Vista+: after installation: installer (SFX7ZIP) executes Salamander and asks for execution of notepad with readme file
                if (strlen(argv[i + 1]) < sizeof(OpenReadmeInNotepad)) // feature 525: whole or not at all
                    strcpy(OpenReadmeInNotepad, argv[i + 1]);
                i++;
                continue;
            }

            return FALSE; // wrong parameters
        }
    }
    return TRUE;
}

// the theme and the icon set from the opened configuration key, before LoadConfig reads the rest: the
// first windows and image lists are made from them (features 028, 416; read twice since 552)
static void ReadLookBeforeLoad(HKEY actKey)
{
    GetValue(actKey, CONFIG_THEMEMODE_REG, REG_DWORD, &Configuration.ThemeMode, sizeof(DWORD));
    if (Configuration.ThemeMode != THEME_MODE_DARK)
        Configuration.ThemeMode = THEME_MODE_DEFAULT;
    // feature 416: the icon set too - the first image lists are built before LoadConfig
    ReadToolbarIconSet(actKey);
    UpdateCurrentColorsForTheme();
}

int WinMainBody(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPSTR cmdLine, int cmdShow)
{
    int myExitCode = 1;

    SalDpiInit(); // feature 536: before the first window

    //--- nechci zadne kriticke chyby jako "no disk in drive A:"
    SetErrorMode(SetErrorMode(0) | SEM_FAILCRITICALERRORS);

    // seed generatoru nahodnych cisel
    srand((unsigned)time(NULL) ^ (unsigned)_getpid());

#ifdef _DEBUG
    // #define _CRTDBG_ALLOC_MEM_DF        0x01  /* Turn on debug allocation */ (DEFAULT ON)
    // #define _CRTDBG_DELAY_FREE_MEM_DF   0x02  /* Don't actually free memory */
    // #define _CRTDBG_CHECK_ALWAYS_DF     0x04  /* Check heap every alloc/dealloc */
    // #define _CRTDBG_RESERVED_DF         0x08  /* Reserved - do not use */
    // #define _CRTDBG_CHECK_CRT_DF        0x10  /* Leak check/diff CRT blocks */
    // #define _CRTDBG_LEAK_CHECK_DF       0x20  /* Leak check at program exit */

    // pri podezreni na prepis alokovane pameti lze odkomentovat nasledujici dva radky
    // dojde ke zpomaleni Salamandera a pri kazdem free alloc se provede test konzistence heapu
    // int crtDbg = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);   // Get the current bits
    // _CrtSetDbgFlag(crtDbg | _CRTDBG_CHECK_ALWAYS_DF);
    // _CrtSetDbgFlag(crtDbg | _CRTDBG_LEAK_CHECK_DF);

    // dalsi zajimava funkce pro ladeni: pokud dojde k memory leaku, v zavorce je zobrazeno
    // dekadicke cislo, ktere udava poradi alokovaneho bloku, napriklad _CRT_WARN: {104200};
    // funkci _CrtSetBreakAlloc umoznuje breaknou na tomto bloku
    // _CrtSetBreakAlloc(33521);

    LastCrtCheckMemoryTime = GetTickCount();

    // na tomto pripade prepisu konce pameti zabere ochrana -- v IDLE se zobrazi messagebox
    // a do TraceServeru se nalejou debug hlasky
    //
//  char *p1 = (char*)malloc( 4 );
//  strcpy( p1 , "Oops" );
#endif //_DEBUG

    /*
   // test "Heap Block Corruptions: Full-page heap", viz http://support.microsoft.com/kb/286470
   // alokuje vsechny bloky (musi mit aspon 16 bytu) tak, ze za nimi je nepristupna stranka, takze
   // jakykoliv prepis konce bloku vede k exceptione
   // instalovat Debugging Tools for Windows, v gflags.exe pro "salamand.exe" vybrat "Enable page heap",
   // fungovalo mi to pod W2K i pod XP (pod Vistou by melo taky)
   // NEBO: pouzit pripravene sal-pageheap-register.reg a sal-pageheap-unregister.reg (to pak neni
   // potreba instalovat Debugging Tools for Windows)
   //
   // prosinec/2011: testoval jsem pod VS2008 + page heap + Win7x64 a nasledujici prepis nevyvolava exception
   // nasel jsem popis alokace v tomto rezimu: http://msdn.microsoft.com/en-us/library/ms220938(v=VS.90).aspx

  char *test = (char *)malloc(16);
//  char *test = (char *)HeapAlloc(GetProcessHeap(), 0, 16);
  char bufff[100];
  sprintf(bufff, "test=%p", test);
  MessageBox(NULL, bufff, "a", MB_OK);
  test[16] = 0;
*/

    char testCharValue = 129;
    int testChar = testCharValue;
    if (testChar != 129) // pokud bude testChar zaporne, mame problem: LowerCase[testCharValue] saha mimo pole...
    {
        SalWinMessageBoxU8(NULL, "Default type 'char' is not 'unsigned char', but 'signed char'. See '/J' compiler switch in MSVC.",
                   "Compilation Error", MB_OK | MB_ICONSTOP);
    }

    MainThreadID = GetCurrentThreadId();
    HInstance = hInstance;
    CALL_STACK_MESSAGE4("WinMainBody(0x%p, , %s, %d)", hInstance, cmdLine, cmdShow);

    // Tak za tohle ja nemuzu ... co delat, kdyz to dela konkurence, musime
    // taky - inspirovano v Exploreru.
    // A ja se divil, ze jim tak pekne chodi paint.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    SetTraceProcessName("Salamander");
    SetThreadNameInVCAndTrace("Main");
    SetMessagesTitle(MAINWINDOW_NAME);
    TRACE_I("Begin");

    // inicializace OLE
    if (FAILED(OleInitialize(NULL)))
    {
        TRACE_E("Error in CoInitialize.");
        return 1;
    }

    //  HOldWPHookProc = SetWindowsHookEx(WH_CALLWNDPROC,     // HANDLES neumi!
    //                                    WPMessageHookProc,
    //                                    NULL, GetCurrentThreadId());

    User32DLL = NOHANDLES(LoadLibraryExW(L"user32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (User32DLL == NULL)
        TRACE_E("Unable to load library user32.dll."); // neni fatalni chyba

    TurnOFFWindowGhosting();

    NtDLL = HANDLES(LoadLibraryExW(L"NTDLL.DLL", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (NtDLL == NULL)
        TRACE_E("Unable to load library ntdll.dll."); // neni fatalni chyba

    // detekce defaultniho userova charsetu pro fonty
    CHARSETINFO ci;
    memset(&ci, 0, sizeof(ci));
    WCHAR bufANSI[10];
    if (GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE, bufANSI, 10))
    {
        if (TranslateCharsetInfo((DWORD*)(DWORD_PTR)MAKELONG(_wtoi(bufANSI), 0), &ci, TCI_SRCCODEPAGE))
        {
            UserCharset = ci.ciCharset;
        }
    }

    // kvuli pouzivani souboru mapovanych do pameti je nutne ziskat granularitu alokaci
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    AllocationGranularity = si.dwAllocationGranularity;

    // Windows Versions supported by Open Salamander
    //
    // Name               wMajorVersion  wMinorVersion
    //------------------------------------------------
    // Windows XP         5              1
    // Windows XP x64     5              2
    // Windows Vista      6              0
    // Windows 7          6              1
    // Windows 8          6              2
    // Windows 8.1        6              3
    // Windows 10         10             0             (poznamka: preview verze W10 z 2014 vracely verzi 6.4)

    if (!SalIsWindowsVersionOrGreater(6, 1, 0))
    {
        // sem se to pravdepodobne nedostane, na starsich systemech budou chybet exporty staticky linkovanych
        // knihoven a uzivatele serve nejaka nepochopitelna hlaska na urovni PE loaderu ve Windows
        // nevolat SalMessageBox
        SalWinMessageBoxU8(NULL, "You need at least Windows 7 to run this program.",
                   SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONEXCLAMATION);
    EXIT_1:
        if (User32DLL != NULL)
        {
            NOHANDLES(FreeLibrary(User32DLL));
            User32DLL = NULL;
        }
        if (NtDLL != NULL)
        {
            HANDLES(FreeLibrary(NtDLL));
            NtDLL = NULL;
        }
#ifdef TC_PORTABLE
        PortableStore_Close(); // feature 428: an early exit leaves no session folder either
#endif
        return myExitCode;
    }

    WindowsVistaAndLater = SalIsWindowsVersionOrGreater(6, 0, 0);
    WindowsXP64AndLater = SalIsWindowsVersionOrGreater(5, 2, 0);
    Windows7AndLater = SalIsWindowsVersionOrGreater(6, 1, 0);
    Windows8AndLater = SalIsWindowsVersionOrGreater(6, 2, 0);
    Windows8_1AndLater = SalIsWindowsVersionOrGreater(6, 3, 0);
    Windows10AndLater = SalIsWindowsVersionOrGreater(10, 0, 0);

    DWORD integrityLevel;
    if (GetProcessIntegrityLevel(&integrityLevel) && integrityLevel >= SECURITY_MANDATORY_HIGH_RID)
        RunningAsAdmin = TRUE;

    // pokud je to mozne, pouzijeme GetNativeSystemInfo, jinak si nechame vysledek GetSystemInfo
    typedef void(WINAPI * PGNSI)(LPSYSTEM_INFO);
    PGNSI pGNSI = (PGNSI)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetNativeSystemInfo"); // Min: XP
    if (pGNSI != NULL)
        pGNSI(&si);
    Windows64Bit = si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64;

    if (!SalGetWindowsDirectoryU8(WindowsDirectory, MAX_PATH))
        WindowsDirectory[0] = 0;

    // zajima nas iface ITaskbarList3, ktery MS zavedli od Windows 7 - napriklad progress v taskbar buttons
    if (Windows7AndLater)
    {
        TaskbarBtnCreatedMsg = RegisterWindowMessage("TaskbarButtonCreated");
        if (TaskbarBtnCreatedMsg == 0)
        {
            DWORD err = GetLastError();
            TRACE_E("RegisterWindowMessage() failed for 'TaskbarButtonCreated'. Error:" << err);
        }
    }

#ifdef TC_PORTABLE
#ifdef _DEBUG
    // feature 428: the round-trip seam of the gate test (probe/roundtrip_gate.py)
    int portableSelfTestExit = 0;
    if (PortableStore_RunSelfTest(&portableSelfTestExit))
    {
        myExitCode = portableSelfTestExit;
        goto EXIT_1; // frees what is loaded so far (Debug's handle check at exit stays quiet)
    }
#endif
    // feature 428: the portable settings store - before anything reads a setting or creates a named
    // object (the process list below already carries this copy's scope); never the user's registry
    if (!PortableStore_Open())
        goto EXIT_1;
#endif

    // mame nastavene globalni promenne, muzeme inicializovat tento mutex
    if (!TaskList.Init())
        TRACE_E("TaskList.Init() failed!");

    if (!InitializeWinLib())
        goto EXIT_1; // musime inicializovat WinLib pred prvnim zobrazenim
                     // wait dialogu (musi byt registrovany tridy oken)
                     // ImportConfiguration uz muze otevrit tento dialog

    LoadSaveToRegistryMutex.Init();

#ifndef TC_PORTABLE // feature 428: the portable edition never had a 0.1.x root (nor the user's registry)
    // feature 343: the version-free configuration root; a 0.1.x configuration is copied into it once,
    // before anything reads a setting. If that fails, this session runs on the old root (nothing is
    // lost) and the user is told once the main window is up; the next start tries again.
    BOOL cfgMigTellUser;
    if (!MigrateConfigurationRoot(&cfgMigTellUser))
    {
        CfgMigrateNewRoot = SalamanderConfigurationRoots[0];
        SalamanderConfigurationRoots[0] = SALCFG_LEGACY_ROOT;
        HoldLegacyConfigSession();
        CfgMigrateFailed = cfgMigTellUser;
    }
#endif

    // zkusime z aktualni konfigurace vytahnout hodnotu "AutoImportConfig" -> existuje v pripade, ze provadime UPGRADE
    BOOL autoImportConfig = FALSE;
    char autoImportConfigFromKey[200];
    autoImportConfigFromKey[0] = 0;
    if (!GetUpgradeInfo(&autoImportConfig, autoImportConfigFromKey, 200)) // user si preje exit softu
    {
        myExitCode = 0;
    EXIT_1a:
        ReleaseWinLib();
        goto EXIT_1;
    }
    const char* configKey = autoImportConfig ? autoImportConfigFromKey : SalamanderConfigurationRoots[0];

    // zkusime z aktualni konfigurace vytahnout klic urcujici jazyk
    LoadSaveToRegistryMutex.Enter();
    HKEY hSalamander;
    DWORD langChanged = FALSE; // TRUE = startujeme Salama poprve s jinym jazykem (naloadime vsechny pluginy, at se overi ze mame tuto jazykovou verzi i pro ne, pripadne at user vyresi jake nahradni verze chce pouzivat)
    if (OpenKey(SalCfgBaseKey(), configKey, hSalamander))
    {
        HKEY actKey;
        DWORD configVersion = 1; // toto je konfig od 1.52 a starsi
        if (OpenKey(hSalamander, SALAMANDER_VERSION_REG, actKey))
        {
            configVersion = 2; // toto je konfig od 1.6b1
            GetValue(actKey, SALAMANDER_VERSIONREG_REG, REG_DWORD,
                     &configVersion, sizeof(DWORD));
            CloseKey(actKey);
        }
        if (configVersion >= 59 /* 2.53 beta 2 */ && // pred 2.53 beta 2 byla jen anglictina, tedy cteni nema smysl, nabidneme userovi defaultni jazyk systemu nebo rucni vyber jazyku
            OpenKey(hSalamander, SALAMANDER_CONFIG_REG, actKey))
        {
            GetValue(actKey, CONFIG_LANGUAGE_REG, REG_SZ,
                     Configuration.SLGName, MAX_PATH);
            GetValue(actKey, CONFIG_USEALTLANGFORPLUGINS_REG, REG_DWORD,
                     &Configuration.UseAsAltSLGInOtherPlugins, sizeof(DWORD));
            GetValue(actKey, CONFIG_ALTLANGFORPLUGINS_REG, REG_SZ,
                     Configuration.AltPluginSLGName, MAX_PATH);
            GetValue(actKey, CONFIG_LANGUAGECHANGED_REG, REG_DWORD, &langChanged, sizeof(DWORD));
            CloseKey(actKey);
        }
        CloseKey(hSalamander);
    }
    LoadSaveToRegistryMutex.Leave();

FIND_NEW_SLG_FILE:

    // pokud klic neexistuje, zobrazime vyberovy dialog
    BOOL newSLGFile = FALSE; // TRUE pokud byl .SLG vybran pri tomto spusteni Salamandera
    if (Configuration.SLGName[0] == 0)
    {
        CLanguageSelectorDialog slgDialog(NULL, Configuration.SLGName, NULL);
        slgDialog.Initialize();
        if (slgDialog.GetLanguagesCount() == 0)
        {
            SalWinMessageBoxU8(NULL, "Unable to find any language file (.SLG) in subdirectory LANG.\n"
                             "Please reinstall Tandem Commander.",
                       SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONERROR);
            goto EXIT_1a;
        }
        Configuration.UseAsAltSLGInOtherPlugins = FALSE;
        Configuration.AltPluginSLGName[0] = 0;

        char prevVerSLGName[MAX_PATH];
        if (!autoImportConfig &&                            // pri UPGRADE toto nema smysl (jazyk se cte o par radek vyse, tahle rutina by ho jen precetla znovu)
            FindLanguageFromPrevVerOfSal(prevVerSLGName) && // importneme jazyk z predchozi verze, je dost pravdepodobne, ze ho user opet chce pouzit (jde o import stare konfigurace Salama)
            slgDialog.SLGNameExists(prevVerSLGName))
        {
            lstrcpy(Configuration.SLGName, prevVerSLGName);
        }
        else
        {
            // feature 472: no blocking question at start-up - the user's language when a module of it
            // (or of its primary language) is installed, else English, else the first module. The
            // selector opened here before; its Exit ended the program on every logon of a mandatory
            // profile whose language is not shipped. The language stays changeable in the
            // configuration (Languages page).
            int langIndex = slgDialog.GetPreferredLanguageIndex(NULL, FALSE); // >= 0: a module exists
            slgDialog.GetSLGName(Configuration.SLGName, langIndex);
        }
        newSLGFile = TRUE;
        langChanged = TRUE;
    }

    // feature 170: the language module by a UTF-8 path, loaded wide - under an install folder
    // outside the code page GetModuleFileName A gave '?' and the program did not start
    char path[SAL_MODULE_PATH_U8];
    char errorText[SAL_MODULE_PATH_U8 + 200];
    // (no folder or a path that would be cut: nothing is loaded - a relative "lang\x.slg" would go
    // through the DLL search order; review of 170)
    BOOL langPathOk = SalGetModuleDirU8(NULL, path, MAX_PATH * 3) &&
                      _snprintf_s(path + strlen(path), _countof(path) - strlen(path), _TRUNCATE, "lang\\%s", Configuration.SLGName) >= 0;
    HLanguage = langPathOk ? SalLoadLibrary(path) : NULL;
    LanguageID = 0;
    if (HLanguage == NULL || !IsSLGFileValid(HInstance, HLanguage, LanguageID, IsSLGIncomplete))
    {
        if (HLanguage != NULL)
            HANDLES(FreeLibrary(HLanguage));
        if (!newSLGFile) // zapamatovany .SLG soubor prestal nejspis existovat, zkusime najit jiny
        {
            _snprintf_s(errorText, _TRUNCATE, "File %s was not found or is not valid language file.\nTandem Commander "
                                              "will try to search for some other language file (.SLG).",
                        path);
            WCHAR* errorTextW = SalU8ToWAlloc(errorText); // the path is UTF-8 (feature 170)
            WCHAR captionW[100];
            if (SalU8ToW(SALAMANDER_TEXT_VERSION, -1, captionW, _countof(captionW)) == 0)
                lstrcpyW(captionW, L"Tandem Commander");
            MessageBoxW(NULL, errorTextW != NULL ? errorTextW : L"Language file not found.", captionW, MB_OK | MB_ICONERROR);
            free(errorTextW);
            Configuration.SLGName[0] = 0;
            goto FIND_NEW_SLG_FILE;
        }
        else // nemelo by vubec nastat - .SLG soubor jiz byl otestovan
        {
            _snprintf_s(errorText, _TRUNCATE, "File %s was not found or is not valid language file.\n"
                                              "Please run Tandem Commander again and try to choose some other language file.",
                        path);
            WCHAR* errorTextW = SalU8ToWAlloc(errorText); // the path is UTF-8 (feature 170)
            MessageBoxW(NULL, errorTextW != NULL ? errorTextW : L"Language file not found.", L"Tandem Commander", MB_OK | MB_ICONERROR);
            free(errorTextW);
            goto EXIT_1a;
        }
    }

    strcpy(Configuration.LoadedSLGName, Configuration.SLGName);

    // nastavime lokalizovane hlasky do modulu ALLOCHAN (zajistuje pri nedostatku pameti hlaseni uzivateli + Retry button + kdyz vse selze tak i Cancel pro terminate softu)
    SetAllocHandlerMessage(LoadStrW(IDS_ALLOCHANDLER_MSG), CSalShownText(SALAMANDER_TEXT_VERSION).Text,
                           LoadStrW(IDS_ALLOCHANDLER_WRNIGNORE), LoadStrW(IDS_ALLOCHANDLER_WRNABORT));

    CCommandLineParams cmdLineParams;
    CCommandLinePanelPaths cmdLinePaths; // feature 524: the -L/-R/-A paths whole
    if (!ParseCommandLineParameters(cmdLine, &cmdLineParams, &cmdLinePaths))
    {
        if (!CmdLineRefusalShown) // feature 524: a refused -c path was explained already
            SalMessageBox(NULL, LoadStrU8(IDS_INVALIDCMDLINE), SALAMANDER_TEXT_VERSION, MB_OK | MB_ICONERROR);

    EXIT_2:
        ReleaseThemeGraphics(); // the Dark brushes of the splash screen, when the program ends before its own graphics are made
        if (HLanguage != NULL)
            HANDLES(FreeLibrary(HLanguage));
        goto EXIT_1a;
    }

    if (RunningInCompatibilityMode())
    {
        CCommonDialog dlg(HLanguage, IDD_COMPATIBILITY_MODE, NULL);
        if (dlg.Execute() == IDCANCEL)
            goto EXIT_2;
    }

#ifdef USE_BETA_EXPIRATION_DATE
    // beta verze je casove limitovana, viz BETA_EXPIRATION_DATE
    // pokud je dnes den urceny touto promennou nebo nejaky dalsi, zobrazime okenko a koncime
    SYSTEMTIME st;
    GetLocalTime(&st);
    SYSTEMTIME* expire = &BETA_EXPIRATION_DATE;
    if (st.wYear > expire->wYear ||
        (st.wYear == expire->wYear && st.wMonth > expire->wMonth) ||
        (st.wYear == expire->wYear && st.wMonth == expire->wMonth && st.wDay >= expire->wDay))
    {
        if (ShowBetaExpDlg() == IDCANCEL)
            goto EXIT_2;
    }
#endif // USE_BETA_EXPIRATION_DATE

    // otevreme splash screen

    // pokud konfigurace neexistuje nebo bude nasledne pri importu ze souboru zmenena, ma uzivatel
    // smulu a splash screen se bude ridit implicitni nebo starou hodnotou
    LoadSaveToRegistryMutex.Enter();
    if (OpenKey(SalCfgBaseKey(), configKey, hSalamander))
    {
        HKEY actKey;
        if (OpenKey(hSalamander, SALAMANDER_CONFIG_REG, actKey))
        {
            GetValue(actKey, CONFIG_SHOWSPLASHSCREEN_REG, REG_DWORD,
                     &Configuration.ShowSplashScreen, sizeof(DWORD));
            // feature 028: the theme must be known before the first window
            // (splash) exists so a restored Dark theme never flashes light
            ReadLookBeforeLoad(actKey);
            CloseKey(actKey);
        }
        CloseKey(hSalamander);
    }
    LoadSaveToRegistryMutex.Leave();

    if (Configuration.ShowSplashScreen)
        SplashScreenOpen();

    // okno pro import konfigurace obsahuje listview s checkboxama, musime inicializovat COMMON CONTROLS
    INITCOMMONCONTROLSEX initCtrls;
    initCtrls.dwSize = sizeof(INITCOMMONCONTROLSEX);
    initCtrls.dwICC = ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES |
                      ICC_TAB_CLASSES | ICC_COOL_CLASSES |
                      ICC_DATE_CLASSES | ICC_USEREX_CLASSES;
    if (!InitCommonControlsEx(&initCtrls))
    {
        TRACE_E("InitCommonControlsEx failed");
        SplashScreenCloseIfExist();
        goto EXIT_2;
    }

    SetWinLibStrings(LoadStrU8(IDS_INVALIDNUMBER), MAINWINDOW_NAME, // j.r. - posunout na spravne misto
                     LoadStrU8(IDS_TEXTTOOLONG));                   // feature 468: EditLine refuses, never cuts

    // inicializace pakovacu; drive provadeno v konstruktorech; ted presunuto sem,
    // kdy uz je rozhodnuto o jazykovem DLL
    PackerFormatConfig.InitializeDefaultValues();
    ArchiverConfig.InitializeDefaultValues();
    PackerConfig.InitializeDefaultValues();
    UnpackerConfig.InitializeDefaultValues();

    // pokud soubor existuje, bude importovan do registry
    BOOL importCfgFromFileWasSkipped = FALSE;
#ifndef TC_PORTABLE // feature 428: the portable edition's settings are settings\tandemcommander.reg; the
                    // upstream start-up import of <exe>\config.reg / -c <file> is not used (research R-09)
    ImportConfiguration(NULL, ConfigurationName, ConfigurationNameIgnoreIfNotExists, autoImportConfig,
                        &importCfgFromFileWasSkipped);
#else
    PortableStore_ApplyPendingImport(); // FR-013: Options > Import Configuration of the last session
#endif

    // obslouzime prechod ze stareho configu na novy

    // Zavolame funkci, ktera se pokusi najit konfiguraci odpovidajici nasi verzi programu.
    // Pokud se ji podari najit, bude nastavena promenna 'loadConfiguration' a funkce vrati
    // TRUE. Pokud konfigurace jeste nebude existovat, funkce postupne prohleda stare
    // konfigurace z pole 'SalamanderConfigurationRoots' (od nejmladsich k nejstrasim).
    // Pokud nalezne nekterou z konfiguraci, zobrazi dialog a nabidne jeji konverzi do
    // konfigurace soucasne a smazani z registry. Po zobrazeni posledniho dialogu vrati
    // TRUE a nastavi promenne 'deleteConfigurations' a 'loadConfiguration' dle voleb
    // uzivatele. Pokud uzivatel zvoli ukonceni aplikace, vrati funkce FALSE.

    // pole urcujici indexy konfiguraci v poli 'SalamanderConfigurationRoots',
    // ktere maji byt smazany (0 -> zadna)
    BOOL deleteConfigurations[SALCFG_ROOTS_COUNT];
    ZeroMemory(deleteConfigurations, sizeof(deleteConfigurations));

    CALL_STACK_MESSAGE1("WinMainBody::FindLatestConfiguration");

    // ukazatel do pole 'SalamanderConfigurationRoots' na konfiguraci, ktera ma byt
    // nactena (NULL -> zadna; pouziji se default hodnoty)
    if (autoImportConfig)
        SALAMANDER_ROOT_REG = autoImportConfigFromKey; // pri UPGRADE nema hledani konfigurace smysl
    else
    {
        if (!FindLatestConfiguration(deleteConfigurations, SALAMANDER_ROOT_REG))
        {
            SplashScreenCloseIfExist();
            goto EXIT_2;
        }
    }

    // feature 552: an import at the start (config.reg, -C, the pending import of the portable edition) or
    // another root can hold another theme and icon set than the one read before the splash screen: read
    // them again now, before the graphics, the colours and the main window are made from them
    if (SALAMANDER_ROOT_REG != NULL)
    {
        LoadSaveToRegistryMutex.Enter();
        if (OpenKey(SalCfgBaseKey(), SALAMANDER_ROOT_REG, hSalamander))
        {
            HKEY actKey;
            if (OpenKey(hSalamander, SALAMANDER_CONFIG_REG, actKey))
            {
                ReadLookBeforeLoad(actKey);
                CloseKey(actKey);
            }
            CloseKey(hSalamander);
        }
        LoadSaveToRegistryMutex.Leave();
    }

    InitializeShellib(); // OLE je treba inicializovat pred otevrenim HTML helpu - CSalamanderEvaluation

    // pokud jeste neexistuje novy klic konfigurace, vytvorime ho pred pripadnym smazanim
    // starych klicu
    BOOL currentCfgDoesNotExist = autoImportConfig || SALAMANDER_ROOT_REG != SalamanderConfigurationRoots[0];
    BOOL saveNewConfig = currentCfgDoesNotExist;

    // pokud uzivatel nechce vic instanci, pouze aktivujeme predchozi
    if (!currentCfgDoesNotExist &&
        CheckOnlyOneInstance(&cmdLineParams, &cmdLinePaths))
    {
        SplashScreenCloseIfExist();
        myExitCode = 0;
    EXIT_3:
        ReleaseShellib();
        goto EXIT_2;
    }

    // overim verzi CommonControlu
    if (GetComCtlVersion(&CCVerMajor, &CCVerMinor) != S_OK) // JRYFIXME - testy kolem common controls posunout na W7+
    {
        CCVerMajor = 0; // tohle asi nikdy nenastane - nemaji comctl32.dll
        CCVerMinor = 0;
    }

    CALL_STACK_MESSAGE1("WinMainBody::StartupDialog");

    //  StartupDialog.Open(HLanguage);

    int i;
    for (i = 0; i < NUMBER_OF_COLORS; i++)
        UserColors[i] = SalamanderColors[i];

    //--- inicializacni cast
    CALL_STACK_MESSAGE1("WinMainBody::inicialization");
    IfExistSetSplashScreenText(LoadStrU8(IDS_STARTUP_DATA));

    InitDefaultDir();
    PackSetErrorHandler(PackErrorHandler);
    InitLocales();

    if (!InitPreloadedStrings())
    {
        SplashScreenCloseIfExist();
    EXIT_4:
        ReleasePreloadedStrings();
        goto EXIT_3;
    }
    if (!InitializeCheckThread() || !InitializeFind())
    {
        SplashScreenCloseIfExist();
    EXIT_5:
        ReleaseCheckThreads();
        goto EXIT_4;
    }
    InitializeMenuWheelHook();
    if (!InitializeDiskCache())
    {
        SplashScreenCloseIfExist();
    EXIT_6:
        ReleaseFind();
        goto EXIT_5;
    }
    if (!InitializeConstGraphics())
    {
        SplashScreenCloseIfExist();
    EXIT_7:
        ReleaseConstGraphics();
        goto EXIT_6;
    }
    if (!InitializeGraphics(FALSE))
    {
        SplashScreenCloseIfExist();
    EXIT_8:
        ReleaseGraphics(FALSE);
        goto EXIT_7;
    }
    if (!InitializeMenu() || !BuildSalamanderMenus())
    {
        SplashScreenCloseIfExist();
        goto EXIT_8;
    }
    if (!InitializeThread())
    {
        SplashScreenCloseIfExist();
    EXIT_9:
        TerminateThread();
        goto EXIT_8;
    }
    if (!InitializeViewer())
    {
        SplashScreenCloseIfExist();
        ReleaseViewer();
        goto EXIT_9;
    }

    // pripojeni OLE SPYe
    // posunuto pod InitializeGraphics, ktere pod WinXP vyhazovala leaky (asi zase neajake cache)
    // OleSpyRegister();    // odpojeno, protoze po updatu Windows 2000 z 02/2005 zacal pri spusteni+zavreni Salama z MSVC vylitavat debug-breakpoint: Invalid Address specified to RtlFreeHeap( 130000, 14bc74 ) - asi MS nekde zacali volat primo RtlFreeHeap misto OLE free a diky bloku informaci spye na zacatku alokovaneho bloku se to podelalo (malloc vraci pointer posunuty za blok informaci spye)
    //OleSpySetBreak(2754); // brakne na [n-te] alokaci z dumpu

    // inicializace workera (diskove operace)
    InitWorker();

    // inicializace knihovny pro praci s shell icon overlays (Tortoise SVN + CVS)
    LoadIconOvrlsInfo(SALAMANDER_ROOT_REG);
    InitShellIconOverlays();

    // inicializace funkci pro prochazeni pres next/prev soubor v panelu/Findu z vieweru
    InitFileNamesEnumForViewers();

    // nacteme seznam sharovanych adresaru
    IfExistSetSplashScreenText(LoadStrU8(IDS_STARTUP_SHARES));
    Shares.Refresh();

    CMainWindow::RegisterUniversalClass(CS_DBLCLKS | CS_SAVEBITS,
                                        0,
                                        0,
                                        NULL,
                                        LoadCursor(NULL, IDC_ARROW),
                                        (HBRUSH)(COLOR_3DFACE + 1),
                                        NULL,
                                        SAVEBITS_CLASSNAME,
                                        NULL);
    CMainWindow::RegisterUniversalClass(CS_DBLCLKS,
                                        0,
                                        0,
                                        NULL,
                                        LoadCursor(NULL, IDC_ARROW),
                                        (HBRUSH)(COLOR_3DFACE + 1),
                                        NULL,
                                        SHELLEXECUTE_CLASSNAME,
                                        NULL);

    Associations.ReadAssociations(FALSE); // nacteni asociaci z Registry

#ifndef TC_PORTABLE // feature 428: the portable edition never registers the Explorer integration (FR-006a)
    // registrace shell extensions
    // pokud najdeme v podadresari "utils" knihovnu, overime jeji registraci a pripadne ji zaregistrujeme
    // feature 519: the folder wide and whole (the code-page call gave '?' for letters outside the code
    // page and the DLL was never found); a folder that cannot be read whole registers nothing
    WCHAR shellExtPath[MAX_PATH * 2 + 32];
    DWORD shellExtLen = GetModuleFileNameW(HInstance, shellExtPath, MAX_PATH * 2);
    WCHAR* shellExtPathSlash = shellExtLen > 0 && shellExtLen < MAX_PATH * 2 ? wcsrchr(shellExtPath, L'\\') : NULL;
    if (shellExtPathSlash != NULL)
    {
        wcscpy(shellExtPathSlash + 1, L"utils\\salextx86.dll");
#ifdef _WIN64
        if (SECFileExistsW(shellExtPath))
            SalShExtRegistered = SECRegisterToRegistry(shellExtPath, TRUE, KEY_WOW64_32KEY);
        wcscpy(shellExtPathSlash + 1, L"utils\\salextx64.dll");
        if (SECFileExistsW(shellExtPath))
            SalShExtRegistered &= SECRegisterToRegistry(shellExtPath, FALSE, 0);
        else
            SalShExtRegistered = FALSE;
#else  // _WIN64
        if (SECFileExistsW(shellExtPath))
            SalShExtRegistered = SECRegisterToRegistry(shellExtPath, FALSE, 0);
        if (Windows64Bit)
        {
            wcscpy(shellExtPathSlash + 1, L"utils\\salextx64.dll");
            if (SECFileExistsW(shellExtPath))
                SalShExtRegistered &= SECRegisterToRegistry(shellExtPath, TRUE, KEY_WOW64_64KEY);
            else
                SalShExtRegistered = FALSE;
        }
#endif // _WIN64
    }
#endif // TC_PORTABLE

    // inicializace knihovny pro komunikaci s SalShExt/SalamExt/SalExtX86/SalExtX64.DLL (shell copy hook + shell context menu)
    // feature 495: only when this copy's shell extension is registered - otherwise nothing would ever
    // open the copy-hook objects, and an object nobody needs is one more object a squatter can hold
    if (SalShExtRegistered)
        InitSalShLib();

    //--- vytvoreni hlavniho okna
    // the file-list window class is registered through the W path so its
    // WM_CHAR delivers UTF-16 code units (feature 004, R7)
    if (CMainWindow::RegisterUniversalClassW(CS_DBLCLKS | CS_OWNDC,
                                             0,
                                             0,
                                             NULL, // HIcon
                                             LoadCursor(NULL, IDC_ARROW),
                                             NULL /*(HBRUSH)(COLOR_WINDOW + 1)*/, // HBrush
                                             NULL,
                                             CFILESBOX_CLASSNAMEW,
                                             NULL) &&
        CMainWindow::RegisterUniversalClass(CS_DBLCLKS,
                                            0,
                                            0,
                                            HANDLES(LoadIcon(HInstance,
                                                             MAKEINTRESOURCE(IDI_SALAMANDER))),
                                            LoadCursor(NULL, IDC_ARROW),
                                            (HBRUSH)(COLOR_WINDOW + 1),
                                            NULL,
                                            CMAINWINDOW_CLASSNAME,
                                            NULL))
    {
        MainWindow = new CMainWindow;
        if (MainWindow != NULL)
        {
            MainWindow->CmdShow = cmdShow;
            if (MainWindow->Create(CMAINWINDOW_CLASSNAME,
                                   "",
                                   WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                                   CW_USEDEFAULT, 0, CW_USEDEFAULT, 0,
                                   NULL,
                                   NULL,
                                   HInstance,
                                   MainWindow))
            {
                SetMessagesParent(MainWindow->HWindow);
                PluginMsgBoxParent = MainWindow->HWindow;

                // feature 028: dark title bar + class background before the
                // window is first shown (theme read early, before the splash)
                if (IsDarkThemeActive())
                {
                    ThemeUpdateWindowClassBackground(MainWindow->HWindow, COLOR_WINDOW);
                    ThemeApplyToTopLevel(MainWindow->HWindow);
                }

                // vytahneme z registry Group Policy
                IfExistSetSplashScreenText(LoadStrU8(IDS_STARTUP_POLICY));
                SystemPolicies.LoadFromRegistry();

                CALL_STACK_MESSAGE1("WinMainBody::load_config");
                BOOL setActivePanelAndPanelPaths = FALSE; // aktivni panel + cesty v panelech se nastavuji v MainWindow->LoadConfig()
                // feature 245: no configuration of ours yet (SALAMANDER_ROOT_REG is still NULL then)
                CfgImpFreshConfigAtStart = currentCfgDoesNotExist && !autoImportConfig;
                if (!MainWindow->LoadConfig(currentCfgDoesNotExist, !importCfgFromFileWasSkipped ? &cmdLineParams : NULL, &cmdLinePaths))
                {
                    setActivePanelAndPanelPaths = TRUE;
                    UpdateDefaultColors(CurrentColors, MainWindow->HighlightMasks, FALSE, TRUE);
                    Plugins.CheckData();
                    MainWindow->InsertMenuBand();
                    if (Configuration.TopToolBarVisible)
                        MainWindow->ToggleTopToolBar();
                    if (Configuration.DriveBarVisible)
                        MainWindow->ToggleDriveBar(Configuration.DriveBar2Visible, FALSE);
                    if (Configuration.PluginsBarVisible)
                        MainWindow->TogglePluginsBar();
                    if (Configuration.MiddleToolBarVisible)
                        MainWindow->ToggleMiddleToolBar();
                    if (Configuration.BottomToolBarVisible)
                        MainWindow->ToggleBottomToolBar();
                    MainWindow->CreateAndInsertWorkerBand(); // na zaver vlozime workera
                    MainWindow->LeftPanel->UpdateDriveIcon(TRUE);
                    MainWindow->RightPanel->UpdateDriveIcon(TRUE);
                    MainWindow->LeftPanel->UpdateFilterSymbol();
                    MainWindow->RightPanel->UpdateFilterSymbol();
                    MainWindow->LeftPanel->SetTabsEnabled(Configuration.PanelTabs);  // feature 078
                    MainWindow->RightPanel->SetTabsEnabled(Configuration.PanelTabs); // feature 078
                    if (!SystemPolicies.GetNoRun())
                        SendMessage(MainWindow->HWindow, WM_COMMAND, CM_TOGGLEEDITLINE, TRUE);
                    MainWindow->SetWindowIcon();
                    MainWindow->SetWindowTitle();
                    SplashScreenCloseIfExist();
                    ShowWindow(MainWindow->HWindow, cmdShow);
                    UpdateWindow(MainWindow->HWindow);
                    MainWindow->RefreshDirs();
                    MainWindow->FocusLeftPanel();
                }

                // feature 416 (review 1): a configuration imported at start-up (-C, config.reg) or read from
                // another root can hold another icon set than the one the first image lists were built with
                // (read early, before the import) - rebuild them as a theme switch does
                if (GraphicsIconSet != GetActiveIconSet())
                    ColorsChanged(TRUE, FALSE, TRUE);

                if (Configuration.ReloadEnvVariables)
                    InitEnvironmentVariablesDifferences();

                if (newSLGFile)
                {
                    Plugins.ClearLastSLGNames(); // aby pripadne doslo k nove volbe nahradniho jazyka u vsech pluginu
                    Configuration.ShowSLGIncomplete = TRUE;
                }

                MainMenu.SetSkillLevel(CfgSkillLevelToMenu(Configuration.SkillLevel));

                if (!MainWindow->IsGood())
                {
                    SetMessagesParent(NULL);
                    DestroyWindow(MainWindow->HWindow);
                    TRACE_E(LOW_MEMORY);
                }
                else
                {
                    if (!importCfgFromFileWasSkipped) // jen pokud hned nedojde k exitu softu (to pak nema smysl)
                        MainWindow->ApplyCommandLineParams(&cmdLineParams, &cmdLinePaths, setActivePanelAndPanelPaths);

                    if (Windows7AndLater)
                        CreateJumpList();

                    IdleRefreshStates = TRUE;  // pri pristim Idle vynutime kontrolu stavovych promennych
                    IdleCheckClipboard = TRUE; // nechame kontrolovat take clipboard

                    AccelTable1 = HANDLES(LoadAccelerators(HInstance, MAKEINTRESOURCE(IDA_MAINACCELS1)));
                    AccelTable2 = HANDLES(LoadAccelerators(HInstance, MAKEINTRESOURCE(IDA_MAINACCELS2)));

                    MainWindow->CanClose = TRUE; // ted teprve povolime zavreni hl. okna
                    // aby soubory nevyskakovali postupne (jak se nacitaji jejich ikony)
                    UpdateWindow(MainWindow->HWindow);

                    BOOL doNotDeleteImportedCfg = FALSE;
                    if (autoImportConfig && // zjistime jestli nova verze nema mene pluginu nez stara a diky tomu se cast stare konfigurace neprenese
                        FindPluginsWithoutImportedCfg(&doNotDeleteImportedCfg))
                    {                               // je potreba exit softu bez ulozeni konfigurace
                        SALAMANDER_ROOT_REG = NULL; // tohle by melo spolehlive zamezit zapisu do konfigurace v registry
                        PostMessage(MainWindow->HWindow, WM_USER_FORCECLOSE_MAINWND, 0, 0);
                    }
                    else
                    {
                        if (Configuration.ConfigVersion < THIS_CONFIG_VERSION)
                        { // auto-install plug-inu ze standardniho plug-in-podadresare "plugins"
                            Plugins.AutoInstallStdPluginsDir(MainWindow->HWindow);
                            Configuration.LastPluginVer = 0;   // pri prechodu na novou verzi bude zrusen soubor plugins.ver
                            Configuration.LastPluginVerOP = 0; // pri prechodu na novou verzi bude zrusen soubor plugins.ver i pro druhou platformu
                            saveNewConfig = TRUE;              // nova konfigurace se musi ulozit (aby se tohle pri pristim spusteni neopakovalo)
                        }
                        // nacteni souboru plugins.ver ((re)instalace plug-inu), nutne i poprve (pro pripad
                        // instalace plug-inu pred prvnim spustenim Salamandera)
                        if (Plugins.ReadPluginsVer(MainWindow->HWindow, Configuration.ConfigVersion < THIS_CONFIG_VERSION))
                            saveNewConfig = TRUE; // nova konfigurace se musi ulozit (aby se tohle pri pristim spusteni neopakovalo)
                        if (PackDosVariablesConverted) // feature 561: stored once, also with "save on exit" off
                            saveNewConfig = TRUE;
                        // load plug-inu, ktere maji nastaveny flag load-on-start
                        Plugins.HandleLoadOnStartFlag(MainWindow->HWindow);
                        // pokud startujeme poprve se zmenenym jazykem, naloadime vsechny pluginy, aby se ukazalo,
                        // jestli maji tuto jazykovou verzi + pripadne aby si user vybrat nahradni jazyky
                        if (langChanged)
                            Plugins.LoadAll(MainWindow->HWindow);

                        // pluginy FTP a WinSCP nove volaji SalamanderGeneral->SetPluginUsesPasswordManager() aby se prihlasily k odberu eventu z password managera
                        // zavedeno s verzi kofigurace 45 -- dame vsem pluginum moznost se prihlasit
                        if (Configuration.ConfigVersion < 45) // zavedeni password manageru
                            Plugins.LoadAll(MainWindow->HWindow);

                        // save uz pujde do nejnovejsiho klice
                        SALAMANDER_ROOT_REG = SalamanderConfigurationRoots[0];
                        // konfiguraci ulozime hned, dokud je to cista konverze stare verze -- user muze
                        // mit vypnuty "Save Cfg on Exit" a pokud behem chodu Salamandera neco zmeni, nechce to na zaver ulozit
                        if (saveNewConfig)
                        {
                            MainWindow->SaveConfig();
                        }
                        // prohleda pole a pokud je nektery z rootu oznaceny pro smazani, smaze ho + smaze starou konfiguraci
                        // po UPGRADE a tez smazne hodnotu "AutoImportConfig" v klici konfigurace teto verze Salama
                        MainWindow->DeleteOldConfigurations(deleteConfigurations, autoImportConfig, autoImportConfigFromKey,
                                                            doNotDeleteImportedCfg);

                        // jen prvni instance Salamandera: podivame se, jestli neni potreba vycistit
                        // TEMP od zbytecnych souboru disk-cache (pri padu nebo zamknuti jinou aplikaci
                        // muzou soubory v TEMPu zustat)
                        // musime testoval na globalni (skrz vsechny sessions) promennou, aby se videly dve
                        // instance Salamanderu spustene pod FastUserSwitching
                        // Problem nahlasen na foru: https://forum.altap.cz/viewtopic.php?t=2643
                        if (FirstInstance_3_or_later)
                        {
                            DiskCache.ClearTEMPIfNeeded(MainWindow->HWindow, MainWindow->GetActivePanelHWND());
                        }

                        // feature 544: message files of Files > Email left by an earlier session
                        if (DeleteOldMailDrafts())
                            SetTimer(MainWindow->HWindow, IDT_MAILDRAFTS, 10 * 60 * 1000, NULL);

                        if (importCfgFromFileWasSkipped) // pokud jsme preskocili import config.reg nebo jineho .reg souboru (parametr -C)
                        {                                // informujeme usera o nutnosti noveho startu Salama a nechame ho exitnout soft
                            MSGBOXEX_PARAMS params;
                            memset(&params, 0, sizeof(params));
                            params.HParent = MainWindow->HWindow;
                            params.Flags = MB_OK | MB_ICONINFORMATION;
                            params.Caption = SALAMANDER_TEXT_VERSION;
                            params.Text = LoadStrU8(IDS_IMPORTCFGFROMFILESKIPPED);
                            char aliasBtnNames[200];
                            /* slouzi pro skript export_mnu.py, ktery generuje salmenu.mnu pro Translator
   nechame pro tlacitka msgboxu resit kolize hotkeys tim, ze simulujeme, ze jde o menu
MENU_TEMPLATE_ITEM MsgBoxButtons[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_SELLANGEXITBUTTON
  {MNTT_PE, 0
};
*/
                            sprintf(aliasBtnNames, "%d\t%s", DIALOG_OK, LoadStrU8(IDS_SELLANGEXITBUTTON));
                            params.AliasBtnNames = aliasBtnNames;
                            SalMessageBoxEx(&params);
                            PostMessage(MainWindow->HWindow, WM_USER_FORCECLOSE_MAINWND, 0, 0);
                        }
                        /*
            // je-li treba, vyvolame zobrazeni dialogu Tip of the Day
            // 0xffffffff = open quiet - pokud to nedopadne, neserveme usera
            if (Configuration.ShowTipOfTheDay)
              PostMessage(MainWindow->HWindow, WM_COMMAND, CM_HELP_TIP, 0xffffffff);
  */
                    }

                    // odted se uz budou pamatovat zavirane cesty
                    MainWindow->CanAddToDirHistory = TRUE;

                    // uzivatele chteji mit start-up cestu v historii i v pripade, ze ji neuspinili
                    MainWindow->LeftPanel->UserWorkedOnThisPath = TRUE;
                    MainWindow->RightPanel->UserWorkedOnThisPath = TRUE;

                    // dame seznamu procesu vedet, ze bezime a mame hlavni okno (je mozne nas aktivovat pri OnlyOneInstance)
                    TaskList.SetProcessState(PROCESS_STATE_RUNNING, MainWindow->HWindow);

                    // feature 080: start-up is complete - an installer that closes us for an update
                    // (Restart Manager) may start us again afterwards
                    RegisterRestartForUpdates();

                    // feature 123: start-up is complete - look for a new version when the option is on
                    // and a check is due (registry only here; the request runs on a worker thread)
                    UpdateCheck_OnStartupComplete(MainWindow->HWindow);

                    // feature 420: an armed update the last exit did not install is completed now;
                    // leftovers of the updates folder go
                    UpdInstall_OnStartupComplete(MainWindow->HWindow);

                    if (IsSLGIncomplete[0] != 0 && Configuration.ShowSLGIncomplete)
                        PostMessage(MainWindow->HWindow, WM_USER_SLGINCOMPLETE, 0, 0);

                    // feature 245: settings of Altap / Open Salamander are offered once at the first
                    // start of a fresh configuration (the automation seam of Debug builds replaces it)
#ifdef _DEBUG
                    if (CfgImpAutorunRequested())
                    {
                        CfgImpFreshConfigAtStart = FALSE;
                        PostMessage(MainWindow->HWindow, WM_USER_CFGIMPORT_AUTORUN, 0, 0);
                    }
                    else
#endif
#ifndef TC_PORTABLE // feature 428: a portable copy starts on any PC - the import stays in the menu, never offered
                        if (CfgImpFreshConfigAtStart && CfgImpAnySupportedSourceExists())
                        PostMessage(MainWindow->HWindow, WM_USER_CFGIMPORT_OFFER, 0, 0);
#endif

                    // feature 343: the configuration could not be moved to the version-free root
                    if (CfgMigrateFailed)
                        PostMessage(MainWindow->HWindow, WM_USER_CFGMIGRATE_FAILED, 0, 0);

                    // feature 473 (review 3): the configuration was read without the lock - it is not saved
                    if (CfgSessionReadOnly)
                        PostMessage(MainWindow->HWindow, WM_USER_CFGREADONLY, 0, 0);

#ifdef TC_PORTABLE
                    // feature 428: the store's messages that waited for the language module
                    PortableStore_AttachMainWindow(MainWindow->HWindow);
#endif

                    //--- aplikacni smycka
                    CALL_STACK_MESSAGE1("WinMainBody::message_loop");
                    DWORD activateParamsRequestUID = 0;
                    BOOL skipMenuBar;
                    MSG msg;
                    BOOL haveMSG = FALSE; // FALSE pokud se ma volat GetMessage() v podmince cyklu
                    // W message pump (feature 004): WM_CHAR must carry full UTF-16 for the
                    // Unicode panel window; A windows still get converted text automatically
                    while (haveMSG || GetMessageW(&msg, NULL, 0, 0))
                    {
                        haveMSG = FALSE;
                        if (msg.message != WM_USER_SHOWWINDOW && msg.message != WM_USER_WAKEUP_FROM_IDLE && /*msg.message != WM_USER_SETPATHS &&*/
                            msg.message != WM_QUERYENDSESSION && msg.message != WM_USER_SALSHEXT_PASTE &&
                            msg.message != WM_USER_CLOSE_MAINWND && msg.message != WM_USER_FORCECLOSE_MAINWND)
                        { // krom "connect", "shutdown", "do-paste" a "close-main-wnd" messages jsou vsechny zacatkem BUSY rezimu
                            SalamanderBusy = TRUE;
                            LastSalamanderIdleTime = GetTickCount();
                        }

                        if ((msg.message == WM_SYSKEYDOWN || msg.message == WM_KEYDOWN) &&
                            msg.wParam != VK_MENU && msg.wParam != VK_CONTROL && msg.wParam != VK_SHIFT)
                        {
                            SetCurrentToolTip(NULL, 0); // zhasneme tooltip
                        }

                        skipMenuBar = FALSE;
                        if (Configuration.QuickSearchEnterAlt && msg.message == WM_SYSCHAR)
                            skipMenuBar = TRUE;

                        // zajistime zaslani zprav do naseho menu (obchazime tim potrebu hooku pro klavesnici)
                        if (MainWindow == NULL || MainWindow->MenuBar == NULL || !MainWindow->CaptionIsActive ||
                            MainWindow->QuickRenameWindowActive() ||
                            skipMenuBar || GetCapture() != NULL || // je-li captured mouse - mohli bychom zpusobit vizualni problemy
                            !MainWindow->MenuBar->IsMenuBarMessageEx(&msg, TRUE /* wide loop */))
                        {
                            CWindowsObject* wnd = WindowsManager.GetWindowPtr(GetActiveWindow());

                            // Bottom Toolbar - zmena textu podle VK_CTRL, VK_MENU a VK_SHIFT
                            if ((msg.message == WM_SYSKEYDOWN || msg.message == WM_KEYDOWN ||
                                 msg.message == WM_SYSKEYUP || msg.message == WM_KEYUP) &&
                                MainWindow != NULL)
                                MainWindow->UpdateBottomToolBar();

                            if ((wnd == NULL || !wnd->Is(otDialog) ||
                                 !IsDialogMessageW(wnd->HWindow, &msg)) && // feature 093: the A form re-reads the UTF-16 unit of WM_CHAR as code-page bytes
                                (MainWindow == NULL || !MainWindow->CaptionIsActive || // pridano "!MainWindow->CaptionIsActive", aby se v nemodalnich oknech pluginu neprekladaly akceleratory (F7 v "FTP Logs" neni nic moc)
                                 MainWindow->QuickRenameWindowActive() ||
                                 !TranslateAccelerator(MainWindow->HWindow, AccelTable1, &msg) &&
                                     (MainWindow->EditMode || !TranslateAccelerator(MainWindow->HWindow, AccelTable2, &msg))))
                            {
                                TranslateMessage(&msg);
                                DispatchMessageW(&msg);
                            }
                        }

                        if (MainWindow != NULL && MainWindow->CanClose)
                        { // je-li Salamander nastartovany, muzeme ho prohlasit za NE BUSY
                            SalamanderBusy = FALSE;
                        }

                    TEST_IDLE:
                        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
                        {
                            if (msg.message == WM_QUIT)
                                break;      // ekvivalent situace, kdy GetMessage() vraci FALSE
                            haveMSG = TRUE; // mame zpravu, jdeme ji zpracovat (bez volani GetMessage())
                        }
                        else // pokud ve fronte neni zadna message, provedeme Idle processing
                        {
#ifdef _DEBUG
                            // jednou za tri vteriny osetrime konzistenci heapu
                            if (_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) & _CRTDBG_ALLOC_MEM_DF)
                            {
                                if (GetTickCount() - LastCrtCheckMemoryTime > 3000) // kazde tri vteriny
                                {
                                    if (!_CrtCheckMemory())
                                    {
                                        HWND hParent = NULL;
                                        if (MainWindow != NULL)
                                            hParent = MainWindow->HWindow;
                                        SalWinMessageBoxU8(hParent, "_CrtCheckMemory failed. Look to the Trace Server for details.", "Tandem Commander", MB_OK | MB_ICONERROR);
                                    }
                                    LastCrtCheckMemoryTime = GetTickCount();
                                }
                            }
#endif //_DEBUG

                            if (MainWindow != NULL)
                            {
                                CannotCloseSalMainWnd = TRUE; // musime zamezit zavreni hlavniho okna Salamandera behem provadeni nasledujicich rutin
                                MainWindow->OnEnterIdle();

                                // na pusteni ESC cekame jen pokud refresh listingu v panelu primo
                                // navazuje (coz pres IDLE nehrozi)
                                if (WaitForESCReleaseBeforeTestingESC)
                                    WaitForESCReleaseBeforeTestingESC = FALSE;

                                // zjistime, zda nas nezada cizi "OnlyOneInstance" Salamander o aktivaci a nastaveni cest v panelech?
                                // FControlThread by v takovem pripade nastavil parametry do globalni CommandLineParams a zvysil RequestUID
                                // pokud byl hlavni thread v IDLE, probral se diky postnute WM_USER_WAKEUP_FROM_IDLE
                                if (!SalamanderBusy && CommandLineParams.RequestUID > activateParamsRequestUID)
                                {
                                    CCommandLineParams paramsCopy;
                                    CCommandLinePanelPaths pathsCopy; // feature 524: the paths whole
                                    BOOL applyParams = FALSE;

                                    NOHANDLES(EnterCriticalSection(&CommandLineParamsCS));
                                    // tesne pred vstupem do kriticke sekce mohlo dojit k timeoutu v control threadu, overime ze jeste stoji o vysledek
                                    // zaroven overime, ze pozadavak neexpiroval (volajici vlakno ceka pouze do TASKLIST_TODO_TIMEOUT a potom cekani
                                    // vzda a spusti novou instanci Salamander; nechceme v takovem pripade pozadavek vyplnit)
                                    DWORD tickCount = GetTickCount();
                                    if (CommandLineParams.RequestUID != 0 && tickCount - CommandLineParams.RequestTimestamp < TASKLIST_TODO_TIMEOUT)
                                    {
                                        memcpy(&paramsCopy, &CommandLineParams, sizeof(CCommandLineParams));
                                        pathsCopy.Swap(CommandLinePanelPaths); // taken over: a request is applied once
                                        applyParams = TRUE;

                                        // ulozime UID, ktere jsme jiz odbavili, abychom necyklili
                                        activateParamsRequestUID = CommandLineParams.RequestUID;
                                        // dame control threadu zpravu, ze jsme cesty prijali
                                        SetEvent(CommandLineParamsProcessed);
                                    }
                                    NOHANDLES(LeaveCriticalSection(&CommandLineParamsCS));

                                    // uvolnili jsme sdilene prostredky, muzeme se jit parat s cestama
                                    if (applyParams && MainWindow != NULL)
                                    {
                                        SendMessage(MainWindow->HWindow, WM_USER_SHOWWINDOW, 0, 0);
                                        MainWindow->ApplyCommandLineParams(&paramsCopy, &pathsCopy);
                                    }
                                }

                                // zajistime unik z odstranenych drivu na fixed drive (po vysunuti device - USB flash disk, atd.)
                                if (!SalamanderBusy && ChangeLeftPanelToFixedWhenIdle)
                                {
                                    ChangeLeftPanelToFixedWhenIdle = FALSE;
                                    ChangeLeftPanelToFixedWhenIdleInProgress = TRUE;
                                    if (MainWindow != NULL && MainWindow->LeftPanel != NULL)
                                        MainWindow->LeftPanel->ChangeToRescuePathOrFixedDrive(MainWindow->LeftPanel->HWindow);
                                    ChangeLeftPanelToFixedWhenIdleInProgress = FALSE;
                                }
                                if (!SalamanderBusy && ChangeRightPanelToFixedWhenIdle)
                                {
                                    ChangeRightPanelToFixedWhenIdle = FALSE;
                                    ChangeRightPanelToFixedWhenIdleInProgress = TRUE;
                                    if (MainWindow != NULL && MainWindow->RightPanel != NULL)
                                        MainWindow->RightPanel->ChangeToRescuePathOrFixedDrive(MainWindow->RightPanel->HWindow);
                                    ChangeRightPanelToFixedWhenIdleInProgress = FALSE;
                                }
                                if (!SalamanderBusy && OpenCfgToChangeIfPathIsInaccessibleGoTo)
                                {
                                    OpenCfgToChangeIfPathIsInaccessibleGoTo = FALSE;
                                    if (MainWindow != NULL)
                                        PostMessage(MainWindow->HWindow, WM_USER_CONFIGURATION, 6, 0);
                                }

                                // pokud nejaky plug-in chtel unload nebo rebuild menu, provedeme ho... (jen neni-li "busy")
                                if (!SalamanderBusy && ExecCmdsOrUnloadMarkedPlugins)
                                {
                                    int cmd;
                                    CPluginData* data;
                                    Plugins.GetCmdAndUnloadMarkedPlugins(MainWindow->HWindow, &cmd, &data);
                                    ExecCmdsOrUnloadMarkedPlugins = (cmd != -1);
                                    if (cmd >= 0 && cmd < 500) // spusteni prikazu Salamandera na zadost plug-inu
                                    {
                                        int wmCmd = GetWMCommandFromSalCmd(cmd);
                                        if (wmCmd != -1)
                                        {
                                            // vygenerujeme WM_COMMAND a nechame ho hned zpracovat
                                            msg.hwnd = MainWindow->HWindow;
                                            msg.message = WM_COMMAND;
                                            msg.wParam = (DWORD)LOWORD(wmCmd); // radsi orizneme horni WORD (0 - cmd z menu)
                                            msg.lParam = 0;
                                            msg.time = GetTickCount();
                                            GetCursorPos(&msg.pt);

                                            haveMSG = TRUE; // mame zpravu, jdeme ji zpracovat (bez volani GetMessage())
                                        }
                                    }
                                    else
                                    {
                                        if (cmd >= 500 && cmd < 1000500) // spusteni prikazu menuExt na zadost plug-inu
                                        {
                                            int id = cmd - 500;
                                            SalamanderBusy = TRUE; // jdeme provest prikaz menu - uz jsme zase "busy"
                                            LastSalamanderIdleTime = GetTickCount();
                                            if (data != NULL && data->GetLoaded())
                                            {
                                                if (data->GetPluginInterfaceForMenuExt()->NotEmpty())
                                                {
                                                    CALL_STACK_MESSAGE4("CPluginInterfaceForMenuExt::ExecuteMenuItem(, , %d,) (%s v. %s)",
                                                                        id, data->DLLName, data->Version);

                                                    // snizime prioritu threadu na "normal" (aby operace prilis nezatezovaly stroj)
                                                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

                                                    CSalamanderForOperations sm(MainWindow->GetActivePanel());
                                                    data->GetPluginInterfaceForMenuExt()->ExecuteMenuItem(&sm, MainWindow->HWindow, id, 0);

                                                    // opet zvysime prioritu threadu, operace dobehla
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
                                                // nemusi byt naloaden, staci aby se PostMenuExtCommand zavolal z Release pluginu,
                                                // ktery je vyvolany postnutym unloadem
                                                // TRACE_E("Unexpected situation during call of menu command in \"sal-idle\".");
                                            }
                                            if (MainWindow != NULL && MainWindow->CanClose) // konec provadeni prikazu menu
                                            {                                               // je-li Salamander nastartovany, muzeme ho prohlasit za NE BUSY
                                                SalamanderBusy = FALSE;
                                            }
                                            CannotCloseSalMainWnd = FALSE;
                                            goto TEST_IDLE; // zkusime znovu "idle" (napr. aby se mohl zpracovat dalsi postnuty prikaz/unload)
                                        }
                                    }
                                }
                                if (!SalamanderBusy && OpenPackOrUnpackDlgForMarkedPlugins)
                                {
                                    CPluginData* data;
                                    int pluginIndex;
                                    Plugins.OpenPackOrUnpackDlgForMarkedPlugins(&data, &pluginIndex);
                                    OpenPackOrUnpackDlgForMarkedPlugins = (data != NULL);
                                    if (data != NULL) // otevreni Pack/Unpack dialogu na zadost plug-inu
                                    {
                                        SalamanderBusy = TRUE; // jdeme provest prikaz menu - uz jsme zase "busy"
                                        LastSalamanderIdleTime = GetTickCount();
                                        if (data->OpenPackDlg)
                                        {
                                            CFilesWindow* activePanel = MainWindow->GetActivePanel();
                                            if (activePanel != NULL && activePanel->Is(ptDisk))
                                            { // otevreni Pack dialogu
                                                MainWindow->CancelPanelsUI();
                                                activePanel->UserWorkedOnThisPath = TRUE;
                                                activePanel->StoreSelection(); // ulozime selection pro prikaz Restore Selection
                                                activePanel->Pack(MainWindow->GetNonActivePanel(), pluginIndex,
                                                                  data->Name, data->PackDlgDelFilesAfterPacking);
                                            }
                                            else
                                                TRACE_E("Unexpected situation: type of active panel is not Disk!");
                                            data->OpenPackDlg = FALSE;
                                            data->PackDlgDelFilesAfterPacking = 0;
                                        }
                                        else
                                        {
                                            if (data->OpenUnpackDlg)
                                            {
                                                CFilesWindow* activePanel = MainWindow->GetActivePanel();
                                                if (activePanel != NULL && activePanel->Is(ptDisk))
                                                { // otevreni Unpack dialogu
                                                    MainWindow->CancelPanelsUI();
                                                    activePanel->UserWorkedOnThisPath = TRUE;
                                                    activePanel->StoreSelection(); // ulozime selection pro prikaz Restore Selection
                                                    activePanel->Unpack(MainWindow->GetNonActivePanel(), pluginIndex,
                                                                        data->Name, data->UnpackDlgUnpackMask);
                                                }
                                                else
                                                    TRACE_E("Unexpected situation: type of active panel is not Disk!");
                                                data->OpenUnpackDlg = FALSE;
                                                if (data->UnpackDlgUnpackMask != NULL)
                                                    free(data->UnpackDlgUnpackMask);
                                                data->UnpackDlgUnpackMask = NULL;
                                            }
                                        }
                                        if (MainWindow != NULL && MainWindow->CanClose) // konec otevirani Pack/Unpack dialogu
                                        {                                               // je-li Salamander nastartovany, muzeme ho prohlasit za NE BUSY
                                            SalamanderBusy = FALSE;
                                        }
                                        CannotCloseSalMainWnd = FALSE;
                                        goto TEST_IDLE; // zkusime znovu "idle" (napr. aby se mohl zpracovat dalsi postnuty prikaz/unload/Pack/Unpack)
                                    }
                                }
                                // feature 449 (interface 111): a plug-in window's request (view, edit,
                                // command shell, compare) runs here, where the program is idle (rule 421)
                                if (!SalamanderBusy && PluginReq111Pending())
                                {
                                    SalamanderBusy = TRUE;
                                    LastSalamanderIdleTime = GetTickCount();
                                    PluginReq111RunOne();
                                    if (MainWindow != NULL && MainWindow->CanClose)
                                        SalamanderBusy = FALSE;
                                    CannotCloseSalMainWnd = FALSE;
                                    goto TEST_IDLE; // the next request, or the next message
                                }
                                // feature 563: a viewer waits for the next file of a phone
                                if (!SalamanderBusy && ViewNextPending())
                                {
                                    SalamanderBusy = TRUE;
                                    LastSalamanderIdleTime = GetTickCount();
                                    ViewNextRunOne();
                                    if (MainWindow != NULL && MainWindow->CanClose)
                                        SalamanderBusy = FALSE;
                                    CannotCloseSalMainWnd = FALSE;
                                    goto TEST_IDLE;
                                }
                                if (!SalamanderBusy && OpenReadmeInNotepad[0] != 0)
                                { // spustime notepad se souborem 'OpenReadmeInNotepad' pro instalak pod Vista+
                                    StartNotepad(OpenReadmeInNotepad);
                                    OpenReadmeInNotepad[0] = 0;
                                }
                                CannotCloseSalMainWnd = FALSE;
                                // feature 421: the silent automatic install looks at its moment only here -
                                // the program is idle (SalamanderBusy is TRUE while any message is
                                // dispatched, a timer's too, and a modal loop never reaches this point)
                                if (!SalamanderBusy && MainWindow != NULL && MainWindow->SilentUpdateDue())
                                    MainWindow->TrySilentUpdateInstall();
                            }
                        }
                    }
                }
                PluginMsgBoxParent = NULL;
            }
            else
            {
                TRACE_E(LOW_MEMORY);
            }
        }
    }
    else
        TRACE_E("Unable to register main window class.");

    // pro pripad chyby zkusim zavrit dialog
    SplashScreenCloseIfExist();

    // feature 422: the exit never starts an installer (420 did, at this point and at the end)

    // vratime prioritu do puvodniho stavu
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

    //--- vsem oknum dame 1 sekundu na to, aby se uzavreli, pak je nechame odpojit
    int timeOut = 10;
    int winsCount = WindowsManager.GetCount();
    while (timeOut-- && winsCount > 0)
    {
        Sleep(100);
        int c = WindowsManager.GetCount();
        if (winsCount > c) // zatim jeste ubyvaji okna, budeme cekat dale aspon 1 sekundu
        {
            winsCount = c;
            timeOut = 10;
        }
    }

//--- informace
#ifdef __DEBUG_WINLIB
    TRACE_I("WindowsManager: " << WindowsManager.maxWndCount << " windows, " << WindowsManager.search << " searches, " << WindowsManager.cache << " cached searches.");
#endif
    //---
    DeleteOldMailDrafts();       // feature 544
    WaitForArchiveMarkRuns();    // feature 557
    DestroySafeWaitWindow(TRUE); // povel "terminate" safe-wait-message threadu
    Sleep(1000);                 // nechame vsem threadum viewru cas, aby se ukoncili
    NBWNetAC3Thread.Close(TRUE); // bezici thread nechame zabit (presun do AuxThreads), dalsi akce zablokujeme
    TerminateAuxThreads();       // zbytek nasilne terminujeme
    CUncSharesJob::FreeAbandoned(); // feature 193: the jobs of the share-list workers ended just now
                                    //---
    TerminateThread();
    ReleaseFileNamesEnumForViewers();
    ReleaseShellIconOverlays();
    ReleaseSalShLib();
    ReleaseWorker();
    ReleaseViewer();
    ReleaseWinLib();
    ReleaseMenuWheelHook();
    ReleaseFind();
    ReleaseCheckThreads();
    ReleasePreloadedStrings();
    ReleaseShellib();
    ReleaseGraphics(FALSE);
    ReleaseConstGraphics();

    HANDLES(FreeLibrary(HLanguage));
    HLanguage = NULL;

    // pro jistotu zavreme az jako posledni, ale asi zbytecne obavy
    ReleaseSalOpen();

    if (NtDLL != NULL)
    {
        HANDLES(FreeLibrary(NtDLL));
        NtDLL = NULL;
    }
    if (User32DLL != NULL)
    {
        NOHANDLES(FreeLibrary(User32DLL));
        User32DLL = NULL;
    }

#ifdef TC_PORTABLE
    // feature 428: the last persist (only when the hive changed), the session folder removed
    PortableStore_Close();
#endif

    //OleSpyStressTest(); // multi-threaded stress test
    // OleSpyRevoke();     // odpojime OLESPY
    OleUninitialize(); // deinicializace OLE

    // OleSpyDump();       // vypiseme leaky

    TRACE_I("End");
    return 0;
}

int WINAPI
WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR cmdLine, int cmdShow)
{
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE

        //#ifdef MSVC_RUNTIME_CHECKS
        _RTC_SetErrorFuncW(&MyRTCErrorFunc);
        //#endif // MSVC_RUNTIME_CHECKS

        int result = WinMainBody(hInstance, hPrevInstance, cmdLine, cmdShow);

        return result;
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread Main: calling ExitProcess(1).");
        //    ExitProcess(1);
        TerminateProcess(GetCurrentProcess(), 1); // tvrdsi exit (tenhle jeste neco vola)
        return 1;
    }
#endif // CALLSTK_DISABLE
}

// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define CURRENT_CONFIG_VERSION 1

// menu ID definitions
#define MID_FIND 1
#define MID_NEWKEY 2
#define MID_NEWVAL 3
#define MID_EXPORT 4
#define MID_FOCUS 5

#ifndef REG_QWORD
// see winnt.h
#define REG_QWORD (11) // 64-bit number
#endif

// see winreg.h
#ifndef HKEY_PERFORMANCE_TEXT
#define HKEY_PERFORMANCE_TEXT ((HKEY)0x80000050)
#endif

#ifndef HKEY_PERFORMANCE_NLSTEXT
#define HKEY_PERFORMANCE_NLSTEXT ((HKEY)0x80000060)
#endif

#define MAX_KEYNAME 512
#define MAX_PREDEF_KEYNAME 32
#define MAX_FULL_KEYNAME (MAX_KEYNAME + MAX_PREDEF_KEYNAME + 1)
// feature 528: the longest user part of this file system in bytes of UTF-8 with the terminator
// ("\\root key\\key" of MAX_FULL_KEYNAME characters), declared to the program (GetPathBufferSize)
#define REGEDT_USERPART_U8 (3 * MAX_FULL_KEYNAME + 2)
#define MAX_VAL_DATA 32767

// plugin interface object whose methods Salamander invokes
class CPluginInterface;
extern CPluginInterface PluginInterface;
class CPluginInterfaceForMenuExt;
extern CPluginInterfaceForMenuExt InterfaceForMenuExt;

// general Salamander interface - valid from plugin startup until shutdown
extern CSalamanderGeneralAbstract* SG;

extern CSalamanderGUIAbstract* SalGUI;

// FS name assigned by Salamander after loading the plugin
extern char AssignedFSName[MAX_PATH];

class CWindowQueueEx : public CWindowQueue
{
public:
    CWindowQueueEx() : CWindowQueue("RegEdt Find Dialogs") {}

    HWND GetLastWnd()
    {
        CS.Enter();
        HWND w = NULL;
        CWindowQueueItem* next = Head;
        if (next != NULL) // find the last window
        {
            while (next->Next)
                next = next->Next;
            w = next->HWindow;
        }
        CS.Leave();
        return w;
    }
};

extern CThreadQueue ThreadQueue;
extern CWindowQueueEx WindowQueue;
extern BOOL AlwaysOnTop;

// ****************************************************************************

struct CCS
{
    CRITICAL_SECTION cs;

    CCS() { InitializeCriticalSection(&cs); }
    ~CCS() { DeleteCriticalSection(&cs); }

    void Enter() { EnterCriticalSection(&cs); }
    void Leave() { LeaveCriticalSection(&cs); }
};

// ****************************************************************************

//char * ErrorStr(char * buf, int error, ...);
// 'resID' != 0: the id 'message' was loaded from (a template with wide inserts is loaded again as UTF-8)
BOOL ErrorHelper(HWND parent, const char* message, int lastError, va_list arglist, int resID = 0);
BOOL Error(HWND parent, int error, ...);
BOOL Error(HWND parent, const char* error, ...);
BOOL Error(int error, ...);
BOOL ErrorL(int lastError, HWND parent, int error, ...);
BOOL ErrorL(int lastError, int error, ...);
int SalPrintf(char* buffer, unsigned count, const char* format, ...);
int SalPrintfW(LPWSTR buffer, unsigned count, LPCWSTR format, ...);
// Feature 129: a text with wide inserts ("%ls", registry names) as UTF-8. A narrow printf converts
// such an insert with the "C" locale and fails at the first letter above U+00FF - the text came
// out empty or cut. Returns the WHOLE text in a malloc'd buffer (the caller frees it); NULL when
// memory is low. The template is UTF-8 (or the text of 'resID'); see salwideinserts.h.
char* FormatWideU8(const char* templateU8, const WCHAR* insert1, const WCHAR* insert2 = NULL);
char* FormatWideU8(int resID, const WCHAR* insert1, const WCHAR* insert2 = NULL);

// ****************************************************************************
//
// Plug-in interface
//

class CPluginInterface : public CPluginInterfaceAbstract
{
public:
    virtual void WINAPI About(HWND parent);

    virtual BOOL WINAPI Release(HWND parent, BOOL force);

    virtual void WINAPI LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry);
    virtual void WINAPI SaveConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract* registry);
    virtual void WINAPI Configuration(HWND parent);

    virtual void WINAPI Connect(HWND parent, CSalamanderConnectAbstract* salamander);

    virtual void WINAPI ReleasePluginDataInterface(CPluginDataInterfaceAbstract* pluginData);

    virtual CPluginInterfaceForArchiverAbstract* WINAPI GetInterfaceForArchiver() { return NULL; };
    virtual CPluginInterfaceForViewerAbstract* WINAPI GetInterfaceForViewer() { return NULL; }
    virtual CPluginInterfaceForMenuExtAbstract* WINAPI GetInterfaceForMenuExt();
    virtual CPluginInterfaceForFSAbstract* WINAPI GetInterfaceForFS();
    virtual CPluginInterfaceForThumbLoaderAbstract* WINAPI GetInterfaceForThumbLoader() { return NULL; }

    virtual void WINAPI Event(int event, DWORD param);
    virtual void WINAPI ClearHistory(HWND parent);
    virtual void WINAPI AcceptChangeOnPathNotification(const char* path, BOOL includingSubdirs) {}

    virtual void WINAPI PasswordManagerEvent(HWND parent, int event) {}
};

// ****************************************************************************

class CPluginInterfaceForMenuExt : public CPluginInterfaceForMenuExtAbstract
{
    // used to focus items from a non-main thread (UTF-8, plugin interface 104)
    char Path[3 * MAX_FULL_KEYNAME + 1];
    char Name[3 * MAX_KEYNAME];

public:
    BOOL PostFocusCommand(const char* path, const char* name);

    virtual DWORD WINAPI GetMenuItemState(int id, DWORD eventMask);
    virtual BOOL WINAPI ExecuteMenuItem(CSalamanderForOperationsAbstract* salamander, HWND parent,
                                        int id, DWORD eventMask);
    virtual BOOL WINAPI HelpForMenuItem(HWND parent, int id);
    virtual void WINAPI BuildMenu(HWND parent, CSalamanderBuildMenuAbstract* salamander) {}
};

// ****************************************************************************

extern HIMAGELIST ImageList;

extern const char* Str_REG_BINARY;
extern const char* Str_REG_DWORD;
extern const char* Str_REG_DWORD_BIG_ENDIAN;
extern const char* Str_REG_EXPAND_SZ;
extern const char* Str_REG_LINK;
extern const char* Str_REG_MULTI_SZ;
extern const char* Str_REG_NONE;
extern const char* Str_REG_QWORD;
extern const char* Str_REG_RESOURCE_LIST;
extern const char* Str_REG_SZ;
extern const char* Str_REG_FULL_RESOURCE_DESCRIPTOR;
extern const char* Str_REG_RESOURCE_REQUIREMENTS_LIST;

extern int Len_REG_BINARY;
extern int Len_REG_DWORD;
extern int Len_REG_DWORD_BIG_ENDIAN;
extern int Len_REG_EXPAND_SZ;
extern int Len_REG_LINK;
extern int Len_REG_MULTI_SZ;
extern int Len_REG_NONE;
extern int Len_REG_QWORD;
extern int Len_REG_RESOURCE_LIST;
extern int Len_REG_SZ;
extern int Len_REG_FULL_RESOURCE_DESCRIPTOR;
extern int Len_REG_RESOURCE_REQUIREMENTS_LIST;

struct CRegTypeText
{
    const char* Text;
    DWORD Type;
    unsigned CanCreate : 1;
    unsigned CanEdit : 1;
};

extern CRegTypeText RegTypeTexts[];

// the word shown instead of a size for a key (IDS_KEY). KeyText is UTF-8 - it goes to the
// panel (Size column, information line), which takes UTF-8; KeyTextW is the resource text
// itself, for the plugin's own wide windows (Find). Both hold the whole text of the language
// module, or "KEY" when that text does not fit - never a shortened text (feature 124).
extern char KeyText[100];
extern WCHAR KeyTextW[32];
extern int KeyTextLen; // bytes of KeyText

struct CPredefinedHKey
{
    HKEY HKey;
    const WCHAR* KeyName;
};

extern CPredefinedHKey PredefinedHKeys[];

extern WCHAR RecentFullPath[MAX_FULL_KEYNAME];

BOOL InitFS();
void ReleaseFS();

class CPluginInterfaceForFS : public CPluginInterfaceForFSAbstract
{
public:
    virtual CPluginFSInterfaceAbstract* WINAPI OpenFS(const char* fsName, int fsNameIndex);
    virtual void WINAPI CloseFS(CPluginFSInterfaceAbstract* fs);

    virtual void WINAPI ExecuteOnFS(int panel, CPluginFSInterfaceAbstract* pluginFS,
                                    const char* pluginFSName, int pluginFSNameIndex,
                                    CFileData& file, int isDir);
    virtual BOOL WINAPI DisconnectFS(HWND parent, BOOL isInPanel, int panel,
                                     CPluginFSInterfaceAbstract* pluginFS,
                                     const char* pluginFSName, int pluginFSNameIndex);

    virtual void WINAPI ConvertPathToInternal(const char* fsName, int fsNameIndex,
                                              char* fsUserPart) {}
    virtual void WINAPI ConvertPathToExternal(const char* fsName, int fsNameIndex,
                                              char* fsUserPart) {}

    virtual void WINAPI EnsureShareExistsOnServer(int panel, const char* server, const char* share) {}

    virtual void WINAPI ExecuteChangeDriveMenuItem(int panel);
    virtual BOOL WINAPI ChangeDriveMenuItemContextMenu(HWND parent, int panel, int x, int y,
                                                       CPluginFSInterfaceAbstract* pluginFS,
                                                       const char* pluginFSName, int pluginFSNameIndex,
                                                       BOOL isDetachedFS, BOOL& refreshMenu,
                                                       BOOL& closeMenu, int& postCmd, void*& postCmdParam) { return FALSE; }
    virtual void WINAPI ExecuteChangeDrivePostCommand(int panel, int postCmd, void* postCmdParam) {}

    // interface 113 (feature 528): key paths longer than MAX_PATH; both forms of a path are the same here
    virtual int WINAPI GetPathBufferSize() { return REGEDT_USERPART_U8; }
    virtual BOOL WINAPI ConvertPathToInternalEx(const char* fsName, int fsNameIndex,
                                                char* fsUserPart, int size) { return TRUE; }
    virtual BOOL WINAPI ConvertPathToExternalEx(const char* fsName, int fsNameIndex,
                                                char* fsUserPart, int size) { return TRUE; }
};

//****************************************************************************
//
// CTopIndexMem
//
// listbox top-index cache in the panel - used by CPluginFSInterface to keep
// ExecuteOnFS behavior correct (preserve the top index when entering and
// leaving a subdirectory)
//
// feature 494: the path is kept in MAX_FULL_KEYNAME characters (the panel can
// show a key of 511) and measured before it is copied - a path that does not
// fit clears the cache (src/common/saltopindexmem.h)

#define TOP_INDEX_MEM_SIZE 50 // number of remembered top indexes (levels), at least 1

typedef CSalTopIndexMemW<MAX_FULL_KEYNAME, TOP_INDEX_MEM_SIZE> CTopIndexMem;
// the panel shows a key path of up to MAX_KEYNAME - 1 characters (SetNewPath) and ExecuteOnFS pushes it
// from a MAX_FULL_KEYNAME buffer: a smaller cache would refuse to remember the deep levels
static_assert(CTopIndexMem::PathCapacity >= MAX_FULL_KEYNAME, "CTopIndexMem must hold every key path the panel can show");

// ****************************************************************************

void EditValue(int root, LPWSTR key, LPWSTR name, BOOL rawEdit);

BOOL SafeOpenKey(int root, LPWSTR key, DWORD sam, HKEY& hKey,
                 int errorTitle, LPBOOL skip, LPBOOL skipAll);

BOOL SafeQueryInfoKey(HKEY hKey, int root, LPWSTR key, LPWSTR className,
                      LPDWORD maxData, FILETIME* time,
                      int errorTitle, BOOL& skip, BOOL& skipAll);

BOOL SafeEnumValue(HKEY hKey, int root, LPWSTR key, DWORD& index,
                   LPWSTR name, DWORD& type, void* data, DWORD& size,
                   int errorTitle, BOOL& skip, BOOL& skipAll, BOOL& noMoreItems);

BOOL SafeEnumKey(HKEY hKey, int root, LPWSTR key, DWORD& index,
                 LPWSTR name, FILETIME* time,
                 int errorTitle, BOOL& skip, BOOL& skipAll, BOOL& noMoreItems);

// feature 297: registry links (keys created with REG_OPTION_CREATE_LINK) met by Delete / Move
BOOL SafeRegKeyIsLink(int root, LPWSTR key, BOOL& isLink, int errorTitle, BOOL& skip, BOOL& skipAll);
BOOL SafeDeleteRegLink(int root, LPWSTR key, int errorTitle, BOOL& skip, BOOL& skipAll);

// feature 391: the identities of the keys a walk (Copy, Find) is inside, from its start down to the
// current key. Every subkey is opened by name, which follows a registry link; a key that is one of
// these or a key above one of them would lead the walk round the same tree again
// (SalRegKeyIdLeadsBack, src/common/salregkeyid.h)
class CRegWalkChain
{
public:
    CRegWalkChain() : Ids(NULL), Count(0), Capacity(0) {}
    ~CRegWalkChain()
    {
        PopTo(0);
        free(Ids);
    }
    int GetCount() const { return Count; }
    BOOL Push(const WCHAR* id); // a heap copy; FALSE = low memory
    void PopTo(int count);
    BOOL LeadsBack(const WCHAR* id) const { return SalRegKeyIdLeadsBack(Ids, Count, id); }

private:
    WCHAR** Ids;
    int Count;
    int Capacity;
    CRegWalkChain(const CRegWalkChain&) = delete;
    CRegWalkChain& operator=(const CRegWalkChain&) = delete;
};

// a walk's level: the chain gets back the length it had when the walk entered the key, on every
// return path of the walk's function
class CRegWalkLevel
{
public:
    explicit CRegWalkLevel(CRegWalkChain& chain) : Chain(chain), Mark(chain.GetCount()) {}
    ~CRegWalkLevel() { Chain.PopTo(Mark); }

private:
    CRegWalkChain& Chain;
    int Mark;
    CRegWalkLevel(const CRegWalkLevel&) = delete;
    CRegWalkLevel& operator=(const CRegWalkLevel&) = delete;
};

// the walk's starting key 'root'\'key', opened as 'hKey': all its identities (a root's, both halves of
// HKEY_CLASSES_ROOT, the opened key's own) - best effort, errors are ignored (without them a loop is
// caught one level later); FALSE only on low memory
BOOL RegWalkEnterTop(CRegWalkChain& chain, HKEY hKey, int root, LPCWSTR key);
// a key below the start, opened by name as 'hKey': 'leadsBack' = it is a walked key or above one, or
// (Copy, 'writing' not NULL) one of the target keys the copy is writing now or above one - reached
// through a link into the target, the walk would copy its own output again; such a key is not added.
// Otherwise its identity is added. A predefined pseudo-handle (the Perflib language keys: no
// identity, no subkeys) is neither checked nor added. Returns a Win32 error code (the identity cannot
// be read, low memory) - the caller does not go on with the key
int RegWalkEnter(CRegWalkChain& chain, HKEY hKey, const CRegWalkChain* writing, BOOL& leadsBack);

BOOL CopyOrMoveKey(int sourceRoot, LPWSTR source, int targetRoot, LPWSTR target,
                   BOOL move, BOOL& skip,
                   BOOL& skipAllErrors, BOOL& skipAllLongNames,
                   BOOL& skipAllOverwrites, BOOL& overwriteAll,
                   BOOL& skipAllClassNames, LPWSTR nameBuffer,
                   TIndirectArray<WCHAR>& stack);

BOOL CopyOrMoveValue(int sourceRoot, LPWSTR sourcePath, LPWSTR sourceName,
                     int targetRoot, LPWSTR targetPath, LPWSTR targetName,
                     BOOL move, LPBOOL skip,
                     LPBOOL skipAllErrors, LPBOOL skipAllOverwrites,
                     LPBOOL overwriteAll);

class CChangeMonitor;

class CPluginFSInterface : public CPluginFSInterfaceAbstract
{
public:
    int CurrentKeyRoot;
    WCHAR CurrentKeyName[MAX_KEYNAME];
    CTopIndexMem TopIndexMem; // top-index cache for ExecuteOnFS()
    BOOL FocusFirstNewItem;

protected:
    BOOL PathError;
    WCHAR NewPath[MAX_KEYNAME];
    BOOL NewPathValid;
    BOOL FirstChangePath; // ignore errors on the first ChangePath call
    // feature 474: when ChangePath last told the user about DisableRegistryTools (GetTickCount64 at
    // the box's close, 0 = never) - the core's retry of the old path right after a refused path
    // change is refused silently, so one action shows one message
    ULONGLONG RegToolsToldAt;

public:
    CPluginFSInterface();
    ~CPluginFSInterface();

    BOOL IsGood() { return TRUE; }

    BOOL SetNewPath(WCHAR* newPath);

    BOOL GetCurrentPathW(WCHAR* userPart, int size);
    virtual BOOL WINAPI GetCurrentPath(char* userPart) { return GetCurrentPathEx(userPart, MAX_PATH); }
    virtual BOOL WINAPI GetCurrentPathEx(char* userPart, int userPartSize);

    virtual BOOL WINAPI GetFullName(CFileData& file, int isDir, char* buf, int bufSize);

    BOOL GetFullFSPathW(WCHAR* path, int pathSize, BOOL& success);
    virtual BOOL WINAPI GetFullFSPath(HWND parent, const char* fsName, char* path, int pathSize, BOOL& success);

    virtual BOOL WINAPI GetRootPath(char* userPart) { return GetRootPathEx(userPart, MAX_PATH); }
    virtual BOOL WINAPI GetRootPathEx(char* userPart, int userPartSize);

    virtual BOOL WINAPI IsCurrentPath(int currentFSNameIndex, int fsNameIndex, const char* userPart);

    virtual BOOL WINAPI IsOurPath(int currentFSNameIndex, int fsNameIndex, const char* userPart);

    virtual BOOL WINAPI ChangePath(int currentFSNameIndex, char* fsName, int fsNameIndex,
                                   const char* userPart, char* cutFileName, BOOL* pathWasCut,
                                   BOOL forceRefresh, int mode)
    {
        return ChangePathEx(currentFSNameIndex, fsName, fsNameIndex, userPart, cutFileName, MAX_PATH,
                            pathWasCut, forceRefresh, mode);
    }
    virtual BOOL WINAPI ChangePathEx(int currentFSNameIndex, char* fsName, int fsNameIndex,
                                     const char* userPart, char* cutFileName, int cutFileNameSize,
                                     BOOL* pathWasCut, BOOL forceRefresh, int mode);

    virtual BOOL WINAPI ListCurrentPath(CSalamanderDirectoryAbstract* dir,
                                        CPluginDataInterfaceAbstract*& pluginData,
                                        int& iconsType, BOOL forceRefresh);

    virtual BOOL WINAPI TryCloseOrDetach(BOOL forceClose, BOOL canDetach, BOOL& detach, int reason);

    virtual void WINAPI Event(int event, DWORD param);

    virtual void WINAPI ReleaseObject(HWND parent) {}

    virtual DWORD WINAPI GetSupportedServices()
    {
        return FS_SERVICE_GETFSICON | FS_SERVICE_CREATEDIR | FS_SERVICE_DELETE |
               FS_SERVICE_CONTEXTMENU | FS_SERVICE_GETNEXTDIRLINEHOTPATH |
               FS_SERVICE_ACCEPTSCHANGENOTIF | FS_SERVICE_QUICKRENAME |
               FS_SERVICE_COPYFROMFS | FS_SERVICE_MOVEFROMFS | FS_SERVICE_VIEWFILE |
               FS_SERVICE_GETPATHFORMAINWNDTITLE | FS_SERVICE_OPENFINDDLG |
               FS_SERVICE_OPENACTIVEFOLDER;
    }

    virtual BOOL WINAPI GetChangeDriveOrDisconnectItem(const char* fsName, char*& title, HICON& icon, BOOL& destroyIcon) { return FALSE; }

    virtual HICON WINAPI GetFSIcon(BOOL& destroyIcon);

    virtual void WINAPI GetDropEffect(const char* srcFSPath, const char* tgtFSPath,
                                      DWORD allowedEffects, DWORD keyState,
                                      DWORD* dropEffect) {}

    virtual void WINAPI GetFSFreeSpace(CQuadWord* retValue) { *retValue = CQuadWord(-1, -1); }

    virtual BOOL WINAPI GetNextDirectoryLineHotPath(const char* text, int pathLen, int& offset);
    virtual void WINAPI CompleteDirectoryLineHotPath(char* path, int pathBufSize) {}
    virtual BOOL WINAPI GetPathForMainWindowTitle(const char* fsName, int mode, char* buf, int bufSize) { return FALSE; }

    virtual void WINAPI ShowInfoDialog(const char* fsName, HWND parent) { ; }

    virtual BOOL WINAPI ExecuteCommandLine(HWND parent, char* command, int& selFrom, int& selTo) { return FALSE; }

    virtual BOOL WINAPI QuickRename(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                    char* newName, BOOL& cancel)
    {
        return QuickRenameEx(fsName, mode, parent, file, isDir, newName, MAX_PATH, cancel);
    }
    virtual BOOL WINAPI QuickRenameEx(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                      char* newName, int newNameSize, BOOL& cancel);

    virtual void WINAPI AcceptChangeOnPathNotification(const char* fsName, const char* path, BOOL includingSubdirs);

    virtual BOOL WINAPI CreateDir(const char* fsName, int mode, HWND parent, char* newName, BOOL& cancel)
    {
        return CreateDirEx(fsName, mode, parent, newName, 2 * MAX_PATH, cancel);
    }
    virtual BOOL WINAPI CreateDirEx(const char* fsName, int mode, HWND parent, char* newName, int newNameSize,
                                    BOOL& cancel);

    virtual void WINAPI ViewFile(const char* fsName, HWND parent,
                                 CSalamanderForViewFileOnFSAbstract* salamander,
                                 CFileData& file);

    BOOL DeleteKey(WCHAR* keyName, BOOL& skip, BOOL& skipAllErrors, TIndirectArray<WCHAR>& stack);

    virtual BOOL WINAPI Delete(const char* fsName, int mode, HWND parent, int panel,
                               int selectedFiles, int selectedDirs, BOOL& cancelOrError);

    virtual BOOL WINAPI CopyOrMoveFromFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                         int panel, int selectedFiles, int selectedDirs,
                                         char* targetPath, BOOL& operationMask,
                                         BOOL& cancelOrHandlePath, HWND dropTarget)
    {
        return CopyOrMoveFromFSEx(copy, mode, fsName, parent, panel, selectedFiles, selectedDirs, targetPath,
                                  2 * MAX_PATH, operationMask, cancelOrHandlePath, dropTarget);
    }
    virtual BOOL WINAPI CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                           int panel, int selectedFiles, int selectedDirs,
                                           char* targetPath, int targetPathSize, BOOL& operationMask,
                                           BOOL& cancelOrHandlePath, HWND dropTarget);

    virtual BOOL WINAPI CopyOrMoveFromDiskToFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                               const char* sourcePath, SalEnumSelection2 next,
                                               void* nextParam, int sourceFiles, int sourceDirs,
                                               char* targetPath, BOOL* invalidPathOrCancel) { return FALSE; }

    virtual BOOL WINAPI ChangeAttributes(const char* fsName, HWND parent, int panel,
                                         int selectedFiles, int selectedDirs) { return FALSE; }

    virtual void WINAPI ShowProperties(const char* fsName, HWND parent, int panel,
                                       int selectedFiles, int selectedDirs) { ; }

    virtual void WINAPI ContextMenu(const char* fsName, HWND parent, int menuX, int menuY, int type,
                                    int panel, int selectedFiles, int selectedDirs);

    virtual BOOL WINAPI OpenFindDialog(const char* fsName, int panel);

    virtual void WINAPI OpenActiveFolder(const char* fsName, HWND parent);

    virtual void WINAPI GetAllowedDropEffects(int mode, const char* tgtFSPath, DWORD* allowedEffects) {}

    virtual BOOL WINAPI HandleMenuMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT* plResult) { return FALSE; }

    virtual BOOL WINAPI GetNoItemsInPanelText(char* textBuf, int textBufSize) { return FALSE; }

    virtual void WINAPI ShowSecurityInfo(HWND parent) {}

    BOOL EditNewFile();
};

// ****************************************************************************

#define MAX_DATASIZE 200

struct CPluginData
{
    WCHAR* Name; // name in Unicode
    DWORD Type;
    DWORD_PTR Data;
    unsigned Allocated : 1;
    unsigned char DataSize;

    CPluginData(WCHAR* name, DWORD type, DWORD_PTR data = NULL, unsigned allocated = 0,
                unsigned char dataSize = 4)
    {
        Name = name;
        Type = type;
        Data = data;
        Allocated = allocated > 0;
        DataSize = dataSize;
    }

    ~CPluginData()
    {
        if (Allocated && Data)
            free((void*)Data);
        if (Name)
            free(Name);
    }
};

class CPluginDataInterface : public CPluginDataInterfaceAbstract
{
    virtual BOOL WINAPI CallReleaseForFiles() { return TRUE; }
    virtual BOOL WINAPI CallReleaseForDirs() { return TRUE; }

    virtual void WINAPI ReleasePluginData(CFileData& file, BOOL isDir)
    {
        delete ((CPluginData*)file.PluginData);
    }

    virtual void WINAPI GetFileDataForUpDir(const char* archivePath, CFileData& upDir) { ; }
    virtual BOOL WINAPI GetFileDataForNewDir(const char* dirName, CFileData& dir) { return FALSE; }

    virtual HIMAGELIST WINAPI GetSimplePluginIcons(int iconSize);

    virtual BOOL WINAPI HasSimplePluginIcon(CFileData& file, BOOL isDir) { return TRUE; }

    virtual HICON WINAPI GetPluginIcon(const CFileData* file, int iconSize, BOOL& destroyIcon) { return NULL; }

    virtual int WINAPI CompareFilesFromFS(const CFileData* file1, const CFileData* file2)
    {
        return strcmp(file1->Name, file2->Name);
    }

    virtual void WINAPI SetupView(BOOL leftPanel, CSalamanderViewAbstract* view, const char* archivePath,
                                  const CFileData* upperDir);
    virtual void WINAPI ColumnFixedWidthShouldChange(BOOL leftPanel, const CColumn* column, int newFixedWidth);
    virtual void WINAPI ColumnWidthWasChanged(BOOL leftPanel, const CColumn* column, int newWidth);

    virtual BOOL WINAPI GetInfoLineContent(int panel, const CFileData* file, BOOL isDir, int selectedFiles,
                                           int selectedDirs, BOOL displaySize, const CQuadWord& selectedSize,
                                           char* buffer, DWORD* hotTexts, int& hotTextsCount);

    virtual BOOL WINAPI CanBeCopiedToClipboard() { return TRUE; }

    virtual BOOL WINAPI GetByteSize(const CFileData* file, BOOL isDir, CQuadWord* size) { return FALSE; }
    virtual BOOL WINAPI GetLastWriteDate(const CFileData* file, BOOL isDir, SYSTEMTIME* date) { return FALSE; }
    virtual BOOL WINAPI GetLastWriteTime(const CFileData* file, BOOL isDir, SYSTEMTIME* time) { return FALSE; }
};

// ****************************************************************************

extern HINSTANCE DLLInstance; // handle to SPL - language-independent resources
extern HINSTANCE HLanguage;   // handle to SLG - language-dependent resources
extern BOOL WindowsVistaAndLater;

const char* LoadStrU8(int resID); // UTF-8, valid until the plug-in unloads (feature 546)
LPWSTR LoadStrW(int resID);
// the text 'resID' as UTF-8, for texts handed to the panel (information line, names): TRUE when
// 'buf' holds the whole text; FALSE when it does not fit into 'bufSize' bytes - 'buf' is then an
// empty string, never a cut text (feature 124)
BOOL LoadStrU8(int resID, char* buf, int bufSize);

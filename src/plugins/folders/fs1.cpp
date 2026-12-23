// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "dialogs.h"
#include "folders.h"

#include "iltools.h"

#include "folders.rh"
#include "folders.rh2"
#include "lang\lang.rh"

#include "../../common/salcpfit.h"   // feature 248: column names in the code page, cut at a whole character
#include "../../common/saldesktop.h" // feature 425: a file-system folder opens as a disk path

// FS name assigned by Salamander after the plugin is loaded
char AssignedFSName[MAX_PATH] = "";

// image list for simple FS icons
HIMAGELIST DFSImageList = NULL;

// global variables where we store pointers to Salamander's global variables
// shared for both the archiver and the FS
const CFileData** TransferFileData = NULL;
int* TransferIsDir = NULL;
char* TransferBuffer = NULL;
int* TransferLen = NULL;
DWORD* TransferRowData = NULL;
CPluginDataInterfaceAbstract** TransferPluginDataIface = NULL;
DWORD* TransferActCustomData = NULL;

// helper variable for tests
CPluginFSInterfaceAbstract* LastDetachedFS = NULL;

// ****************************************************************************
// FILE SYSTEM SECTION
// ****************************************************************************

BOOL InitFS()
{
    DFSImageList = ImageList_Create(16, 16, ILC_MASK | SalamanderGeneral->GetImageListColorFlags(), 2, 0);
    if (DFSImageList == NULL)
    {
        TRACE_E("Failed to create the image list.");
        return FALSE;
    }
    ImageList_SetImageCount(DFSImageList, 2); // initialization
    ImageList_SetBkColor(DFSImageList, SalamanderGeneral->GetCurrentColor(SALCOL_ITEM_BK_NORMAL));

    HICON hIcon = SalamanderGeneral->GetSalamanderIcon(SALICON_DIRECTORY, SALICONSIZE_16);
    if (hIcon != NULL)
    {
        ImageList_ReplaceIcon(DFSImageList, 0, hIcon);
        DestroyIcon(hIcon);
    }
    hIcon = SalamanderGeneral->GetSalamanderIcon(SALICON_NONASSOCIATED, SALICONSIZE_16);
    if (hIcon != NULL)
    {
        ImageList_ReplaceIcon(DFSImageList, 1, hIcon);
        DestroyIcon(hIcon);
    }
    return TRUE;
}

void ReleaseFS()
{
    ImageList_Destroy(DFSImageList);
}

//
// ****************************************************************************
// CPluginInterfaceForFS
//

CPluginFSInterfaceAbstract* WINAPI
CPluginInterfaceForFS::OpenFS(const char* fsName, int fsNameIndex)
{
    ActiveFSCount++;

    CPluginFSInterface* fsIface = new CPluginFSInterface;
    if (!fsIface->IsGood())
    {
        delete fsIface;
        fsIface = NULL;
    }
    return fsIface;
}

void WINAPI
CPluginInterfaceForFS::CloseFS(CPluginFSInterfaceAbstract* fs)
{
    CPluginFSInterface* dfsFS = (CPluginFSInterface*)fs; // ensure the correct destructor is called

    if (dfsFS == LastDetachedFS)
        LastDetachedFS = NULL;
    ActiveFSCount--;
    if (dfsFS != NULL)
        delete dfsFS;
}

void WINAPI
CPluginInterfaceForFS::ExecuteChangeDriveMenuItem(int panel)
{
    CALL_STACK_MESSAGE2("CPluginInterfaceForFS::ExecuteChangeDriveMenuItem(%d)", panel);
    SalamanderGeneral->ChangePanelPathToPluginFS(panel, AssignedFSName, "", NULL);
}

#define CMD_ID_FIRST 1
#define CMD_ID_LAST 0x7fff

IShellFolder* ChangePathNewFolder = NULL; // passing the path through globals
LPITEMIDLIST ChangePathNewPIDL = NULL;

#ifdef _DEBUG
// probe seam, Debug builds only (feature 425, specs/425-desktop-drive-item/contracts/probe-seams.md):
// with TC_PROBE_FLD_DUMP=<file> the plug-in appends one UTF-8 line per listing and per ExecuteOnFS
BOOL ProbeFldFile(WCHAR* file, int size)
{
    DWORD len = GetEnvironmentVariableW(L"TC_PROBE_FLD_DUMP", file, size);
    return len > 0 && len < (DWORD)size;
}

void ProbeFldDump(const char* format, ...)
{
    WCHAR file[MAX_PATH];
    if (!ProbeFldFile(file, _countof(file)))
        return;
    char line[4 * MAX_PATH];
    va_list args;
    va_start(args, format);
    _vsnprintf_s(line, _countof(line) - 2, _TRUNCATE, format, args);
    va_end(args);
    strcat_s(line, "\r\n");
    // plain path: the log of a test in a debug build
    HANDLE h = CreateFileW(file, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        DWORD written;
        WriteFile(h, line, (DWORD)strlen(line), &written, NULL);
        CloseHandle(h);
    }
}

// TRUE = the seam is on; 'acts' = the item 'name' is the one named by <file>.pick (only it is acted
// upon while the seam is on - a probe walking the list never opens or runs anything else)
static BOOL ProbeFldPick(const char* name, BOOL* acts)
{
    *acts = TRUE;
    WCHAR file[MAX_PATH];
    if (!ProbeFldFile(file, _countof(file) - 6))
        return FALSE;
    wcscat_s(file, L".pick");
    *acts = FALSE;
    // plain path: the log of a test in a debug build
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        char pick[3 * MAX_PATH];
        DWORD read = 0;
        if (ReadFile(h, pick, sizeof(pick) - 1, &read, NULL))
        {
            pick[read] = 0;
            const char* p = pick;
            if (read >= 3 && (BYTE)p[0] == 0xEF && (BYTE)p[1] == 0xBB && (BYTE)p[2] == 0xBF)
                p += 3;
            *acts = strcmp(p, name) == 0;
        }
        CloseHandle(h);
    }
    return TRUE;
}
#endif // _DEBUG

// feature 425 (GitHub #31): the disk path of 'child' (an item of 'folder', whose absolute PIDL is
// 'folderPIDL') when it opens as a disk path (SalShellFolderOpensAsDisk: a shell folder in the file
// system whose path is an existing directory) - UTF-8 (WTF-8), whole, allocated with malloc; NULL =
// it stays in fld: (a virtual place, a zip archive or a link with a file path, no path, a path that
// does not fit). 'attrs' gets the item's SFGAO_FOLDER / SFGAO_FILESYSTEM bits.
static char* GetDiskPathOfShellFolder(IShellFolder* folder, LPCITEMIDLIST folderPIDL, LPCITEMIDLIST child,
                                      SFGAOF* attrs)
{
    SFGAOF a = SFGAO_FOLDER | SFGAO_FILESYSTEM | SFGAO_LINK;
    if (folder == NULL || child == NULL || FAILED(folder->GetAttributesOf(1, &child, &a)))
        a = 0;
    *attrs = a & (SFGAO_FOLDER | SFGAO_FILESYSTEM | SFGAO_LINK);
    BOOL isFolder = (a & SFGAO_FOLDER) != 0;
    BOOL isFileSystem = (a & SFGAO_FILESYSTEM) != 0;
    // a link: a folder shortcut (stays - review 2) or a junction / directory symlink (opens - review 3);
    // SalShellFolderOpensAsDisk tells them apart by the path's reparse-point attribute
    BOOL isLink = (a & SFGAO_LINK) != 0;
    if (!isFolder || !isFileSystem)
        return NULL; // virtual: nothing more to ask
    char* pathU8 = NULL;
    BOOL havePath = FALSE;
    DWORD pathAttrs = SAL_DESKTOP_INVALID_ATTRS;
    LPITEMIDLIST absPIDL = ILCombine(folderPIDL, child);
    const int pathWSize = 32768; // any length the file system allows
    WCHAR* pathW = absPIDL != NULL ? (WCHAR*)malloc(pathWSize * sizeof(WCHAR)) : NULL;
    if (pathW != NULL && SHGetPathFromIDListEx(absPIDL, pathW, pathWSize, GPFIDL_DEFAULT) && pathW[0] != 0)
    {
        pathU8 = (char*)malloc(SAL_MAX_PATH_UTF8);
        if (pathU8 != NULL && SplWToU8(pathW, pathU8, SAL_MAX_PATH_UTF8) > 0) // the whole path or nothing
        {
            havePath = TRUE;
            pathAttrs = SalamanderGeneral->SalGetFileAttributes(pathU8);
        }
    }
    if (pathW != NULL)
        free(pathW);
    if (absPIDL != NULL)
        ILFree(absPIDL);
    // review 1 (SHOULD 1): the Recycle Bin's items (deleted folders are file-system folders in
    // <drive>:\$Recycle.Bin\<SID>\$R...) stay in fld:
    BOOL inRecycleBin = havePath && SalPathHasRecycleBinPart(pathU8);
    PIDLIST_ABSOLUTE recyclePIDL = NULL;
    if (!inRecycleBin && SUCCEEDED(SHGetKnownFolderIDList(FOLDERID_RecycleBinFolder, 0, NULL, &recyclePIDL)) &&
        recyclePIDL != NULL)
    {
        inRecycleBin = ILIsEqual(recyclePIDL, folderPIDL) || ILIsParent(recyclePIDL, folderPIDL, FALSE);
    }
    if (recyclePIDL != NULL)
        ILFree(recyclePIDL);
    if (!SalShellFolderOpensAsDisk(isFolder != FALSE, isFileSystem != FALSE, isLink != FALSE, havePath != FALSE,
                                   pathAttrs, inRecycleBin != FALSE))
    {
        if (pathU8 != NULL)
            free(pathU8);
        return NULL;
    }
    return pathU8;
}

void WINAPI
CPluginInterfaceForFS::ExecuteOnFS(int panel, CPluginFSInterfaceAbstract* pluginFS,
                                   const char* pluginFSName, int pluginFSNameIndex,
                                   CFileData& file, int isDir)
{
    CPluginFSInterface* fs = (CPluginFSInterface*)pluginFS;
#ifdef _DEBUG
    // probe seam (feature 425): only the picked item is acted upon, a file is never run
    BOOL probeActs;
    if (ProbeFldPick(file.Name, &probeActs) && (!probeActs || !isDir))
    {
        ProbeFldDump("EXEC dir=%d name=%s attrs=0 path=- action=%s", isDir, file.Name, probeActs ? "file" : "skipped");
        return;
    }
#endif // _DEBUG
    if (isDir) // subdirectory or up-dir
    {
        IShellFolder* newFolder;
        LPITEMIDLIST newPIDL;

        if (isDir == 2) // parent directory
        {
#ifdef _DEBUG
            ProbeFldDump("EXEC dir=2 name=%s attrs=0 path=- action=up", file.Name);
#endif // _DEBUG
            if (CutLastItemFromIL(fs->CurrentPIDL, &newFolder, &newPIDL))
            {
                ChangePathNewFolder = newFolder; // passing the path through globals
                ChangePathNewPIDL = newPIDL;
                SalamanderGeneral->ChangePanelPathToPluginFS(panel, pluginFSName, "?");
                if (ChangePathNewFolder != NULL)
                {
                    ChangePathNewFolder->Release();
                    ChangePathNewFolder = NULL;
                }
                if (ChangePathNewPIDL != NULL)
                {
                    ILFree(ChangePathNewPIDL);
                    ChangePathNewPIDL = NULL;
                }
            }
        }
        else // subdirectory
        {
            // feature 425 (GitHub #31): a real folder (Documents, a drive, a folder on the desktop) opens
            // as a disk path - the same as typing it - with every operation of a disk panel; virtual
            // places, zip archives and items without a path stay in fld: as before. The panel's FS may be
            // closed by the path change: nothing of 'fs' or 'file' is used after it.
            SFGAOF attrs = 0;
            char* diskPath = GetDiskPathOfShellFolder(fs->CurrentFolder, fs->CurrentPIDL, (LPCITEMIDLIST)file.PluginData, &attrs);
#ifdef _DEBUG
            ProbeFldDump("EXEC dir=1 name=%s attrs=%08X path=%s action=%s", file.Name, (unsigned)attrs,
                         diskPath != NULL ? diskPath : "-", diskPath != NULL ? "disk" : "fld");
#endif // _DEBUG
            if (diskPath != NULL)
            {
                SalamanderGeneral->ChangePanelPathToDisk(panel, diskPath);
                free(diskPath);
                return;
            }
            if (AddItemToIL(fs->CurrentPIDL, (LPCITEMIDLIST)file.PluginData, &newFolder, &newPIDL))
            {
                ChangePathNewFolder = newFolder;
                ChangePathNewPIDL = newPIDL;
                SalamanderGeneral->ChangePanelPathToPluginFS(panel, pluginFSName, "?");
                if (ChangePathNewFolder != NULL)
                {
                    ChangePathNewFolder->Release();
                    ChangePathNewFolder = NULL;
                }
                if (ChangePathNewPIDL != NULL)
                {
                    ILFree(ChangePathNewPIDL);
                    ChangePathNewPIDL = NULL;
                }
            }
        }
    }
    else // file
    {
        SalamanderGeneral->SetUserWorkedOnPanelPath(panel); // folder for Working Directories

        HWND hParent = SalamanderGeneral->GetMsgBoxParent();
        IContextMenu* contextMenu = fs->GetContextMenu(hParent, (LPCITEMIDLIST*)&file.PluginData, 1);
        if (contextMenu != NULL)
        {
            HMENU hMenu = CreatePopupMenu();
            contextMenu->QueryContextMenu(hMenu, 0, CMD_ID_FIRST, CMD_ID_LAST, CMF_NORMAL | CMF_EXPLORE);
            UINT idCmd = GetMenuDefaultItem(hMenu, MF_BYCOMMAND, GMDI_GOINTOPOPUPS);
            if (idCmd != -1)
            {
                CMINVOKECOMMANDINFOEX ici;
                ZeroMemory(&ici, sizeof(ici));
                ici.cbSize = sizeof(ici);
                ici.hwnd = hParent;
                ici.nShow = SW_NORMAL;
                ici.lpVerb = (LPSTR)MAKEINTRESOURCE(idCmd - CMD_ID_FIRST);
                if (FAILED(contextMenu->InvokeCommand((CMINVOKECOMMANDINFO*)&ici)))
                    TRACE_E("InvokeCommand failed");
            }
            else
                TRACE_E("GetMenuDefaultItem failed");

            DestroyMenu(hMenu);
            contextMenu->Release();
        }
    }
}

BOOL WINAPI
CPluginInterfaceForFS::DisconnectFS(HWND parent, BOOL isInPanel, int panel,
                                    CPluginFSInterfaceAbstract* pluginFS,
                                    const char* pluginFSName, int pluginFSNameIndex)
{
    BOOL ret = FALSE;
    if (isInPanel)
    {
        SalamanderGeneral->DisconnectFSFromPanel(parent, panel);
        ret = SalamanderGeneral->GetPanelPluginFS(panel) != pluginFS;
    }
    else
    {
        ret = SalamanderGeneral->CloseDetachedFS(parent, pluginFS);
    }
    return ret;
}

//
// ****************************************************************************
// CPluginDataInterface
//

CPluginDataInterface::CPluginDataInterface(IShellFolder* folder, LPCITEMIDLIST folderPIDL)
    : ShellColumns(10, 20), VisibleColumns(10, 5)
{
    Folder = folder;
    Folder->AddRef();
    FolderPIDL = ILClone(folderPIDL);

    ShellFolder2 = NULL;
    ShellDetails = NULL;

    // until Windows 2000 IID_IShellDetails was supported, later they switched to IID_IShellFolder2
    if (FAILED(Folder->QueryInterface(IID_IShellFolder2, (void**)&ShellFolder2)))
    {
        ShellFolder2 = NULL;
        if (FAILED(Folder->CreateViewObject(NULL, IID_IShellDetails, (void**)&ShellDetails)))
            ShellDetails = NULL;
    }
    if (ShellFolder2 != NULL)
        TRACE_I("ShellFolder2 != NULL");
    if (ShellDetails != NULL)
        TRACE_I("ShellDetails != NULL");
}

CPluginDataInterface::~CPluginDataInterface()
{
    if (ShellDetails != NULL)
    {
        ShellDetails->Release();
        ShellDetails = NULL;
    }
    if (ShellFolder2 != NULL)
    {
        ShellFolder2->Release();
        ShellFolder2 = NULL;
    }
    if (Folder != NULL)
    {
        Folder->Release();
        Folder = NULL;
    }
    if (FolderPIDL != NULL)
    {
        ILFree(FolderPIDL);
        FolderPIDL = NULL;
    }
}

BOOL CPluginDataInterface::IsGood()
{
    return FolderPIDL != NULL;
}

//************************************************
// Implementation of CPluginDataInterfaceAbstract methods
//************************************************

void WINAPI
CPluginDataInterface::ReleasePluginData(CFileData& file, BOOL isDir)
{
    if (file.PluginData != NULL) // UPDIR
        ILFree((ITEMIDLIST*)file.PluginData);
}

HIMAGELIST WINAPI
CPluginDataInterface::GetSimplePluginIcons(int iconSize)
{
    return DFSImageList;
}

HICON WINAPI
CPluginDataInterface::GetPluginIcon(const CFileData* file, int iconSize, BOOL& destroyIcon)
{
    destroyIcon = FALSE;
    HICON hIcon = NULL;

    LPITEMIDLIST pidlFull = ILCombine(FolderPIDL, (LPCITEMIDLIST)file->PluginData);
    if (pidlFull != NULL)
    {
        if (SalamanderGeneral->GetFileIcon((const char*)pidlFull, TRUE, &hIcon, iconSize, FALSE, FALSE))
            destroyIcon = TRUE;
        ILFree(pidlFull);
    }

    //  if (hIcon == NULL)
    //    TRACE_E("CPluginDataInterface::GetPluginIcon(): unable to extract icon from: " << file->Name);

    return hIcon;
}

int WINAPI
CPluginDataInterface::CompareFilesFromFS(const CFileData* file1, const CFileData* file2)
{
    LPCITEMIDLIST pidl1 = (LPCITEMIDLIST)file1->PluginData;
    LPCITEMIDLIST pidl2 = (LPCITEMIDLIST)file2->PluginData;
    if (pidl1 == pidl2)
        return 0;
    if (pidl1 == NULL)
        return -1; // the ".." directory ends up here with pidl==NULL
    if (pidl2 == NULL)
        return 1; // the ".." directory ends up here with pidl==NULL

    while (1)
    {
        LPCITEMIDLIST end1 = GetNextItemFromIL(pidl1);
        LPCITEMIDLIST end2 = GetNextItemFromIL(pidl2);
        int res = (int)(((char*)end1 - (char*)pidl1) - ((char*)end2 - (char*)pidl2));
        if (res != 0)
            return res; // a longer PIDL is considered "greater"
        res = memcmp(pidl1, pidl2, ((char*)end1 - (char*)pidl1));
        if (res != 0)
            return res; // they differ at the binary level
        if (end1->mkid.cb == 0)
        {
            if (end2->mkid.cb == 0)
                return 0; // PIDLs are identical
            else
                return -1; // the first PIDL is shorter, so it is "less"
        }
        else
        {
            if (end2->mkid.cb == 0)
                return 1; // the first PIDL is longer, thus "greater"
        }
        pidl1 = end1;
        pidl2 = end2;
    }
}

// callback invoked by Salamander to obtain text
void WINAPI GetRowText()
{
    const CFileData* file = *TransferFileData;
    LPCITEMIDLIST pidl = (LPCITEMIDLIST)file->PluginData;

    if (pidl == NULL) // up-dir
    {
        *TransferLen = 0;
        return;
    }

    int realIndex = *TransferActCustomData;
    CPluginDataInterface* pluginData = (CPluginDataInterface*)*TransferPluginDataIface;

    DETAILSINFO di;
    di.fmt = LVCFMT_LEFT;
    di.cxChar = 20;
    di.str.uType = (UINT)-1;
    di.pidl = (LPCITEMIDLIST)file->PluginData;

    if (SUCCEEDED(pluginData->GetDetailsHelper(realIndex, &di)))
    {
        // column texts cross the interface as UTF-8 (plugin interface 104)
        WCHAR bufW[TRANSFER_BUFFER_MAX];
        if (SUCCEEDED(StrRetToBufW(&di.str, di.pidl, bufW, TRANSFER_BUFFER_MAX)) &&
            SplWToU8(bufW, TransferBuffer, TRANSFER_BUFFER_MAX) > 0)
        {
            *TransferLen = (int)strlen(TransferBuffer);
        }
        else
            *TransferLen = 0;
    }
    else
    {
        *TransferLen = 0;
    }
}

void WINAPI
CPluginDataInterface::SetupView(BOOL leftPanel, CSalamanderViewAbstract* view, const char* archivePath,
                                const CFileData* upperDir)
{
    // obtain the global variables for quick access
    view->GetTransferVariables(TransferFileData, TransferIsDir, TransferBuffer, TransferLen,
                               TransferRowData, TransferPluginDataIface, TransferActCustomData);

    if (view->GetViewMode() == VIEW_MODE_DETAILED) // adjust the columns
    {
        GetShellColumns();

        view->SetViewMode(VIEW_MODE_DETAILED, VALID_DATA_NONE); // remove the other columns and keep only the Name column

        CColumn column;
        int colIndex = 0;
        int i;
        for (i = 0; i < VisibleColumns.Count; i++)
        {
            int realIndex = VisibleColumns[i];
            CShellColumn* shellCol = &ShellColumns[realIndex];
            if (i == 0)
            {
                // the 0th column is Name
                colIndex++;
            }
            else
            {
                lstrcpyn(column.Name, shellCol->Name, SAL_ARRAYSIZE(column.Name));
                lstrcpyn(column.Description, "", SAL_ARRAYSIZE(column.Description));
                column.GetText = GetRowText;
                column.SupportSorting = 0;
                column.LeftAlignment = (shellCol->Fmt == LVCFMT_LEFT) ? 1 : 0;
                column.ID = COLUMN_ID_CUSTOM;
                column.Width = 0;      // FIXME: the column width should be read from the configuration
                column.FixedWidth = 0; // FIXME: the column elasticity should be read from the configuration (the column cannot be switched to a fixed width now)
                column.CustomData = realIndex;
                view->InsertColumn(colIndex++, &column);
            }
        }
    }
}

BOOL WINAPI
CPluginDataInterface::GetInfoLineContent(int panel, const CFileData* file, BOOL isDir,
                                         int selectedFiles, int selectedDirs, BOOL displaySize,
                                         const CQuadWord& selectedSize, char* buffer,
                                         DWORD* hotTexts, int& hotTextsCount)
{
    return FALSE;
}

//************************************************
// Our methods
//************************************************

BOOL CPluginDataInterface::GetShellColumns()
{
    int realIndex;
    for (realIndex = 0;; realIndex++)
    {
        DETAILSINFO di;
        di.fmt = LVCFMT_LEFT;
        di.cxChar = 20;
        di.str.uType = (UINT)-1;
        di.pidl = NULL;

        if (FAILED(GetDetailsHelper(realIndex, &di)))
            break;

        CShellColumn col;
        WCHAR colNameW[COLUMN_NAME_MAX];
        StrRetToBufW(&di.str, NULL, colNameW, SAL_ARRAYSIZE(colNameW));
        // column names cross the interface in the code page (the core draws the header with the
        // A functions); only the cell texts are UTF-8 (interface 104). No best-fit; a name that
        // does not fit is shortened at a whole character (CColumn::Name must not be empty).
        SalWToCodePageWhole(colNameW, col.Name, sizeof(col.Name));
        col.Fmt = di.fmt;
        col.Char = di.cxChar;
        col.Flags = SHCOLSTATE_ONBYDEFAULT; // columns shown by default

        // try to obtain the default state from the shell
        if (ShellFolder2 != NULL)
        {
            if (FAILED(ShellFolder2->GetDefaultColumnState(realIndex, &col.Flags)))
                col.Flags = SHCOLSTATE_ONBYDEFAULT;
        }

        ShellColumns.Add(col);
        if (!ShellColumns.IsGood())
        {
            ShellColumns.ResetState();
            break;
        }
    }

    // select the visible columns
    for (realIndex = 0; realIndex < ShellColumns.Count; realIndex++)
    {
        if (ShellColumns[realIndex].Flags & SHCOLSTATE_ONBYDEFAULT)
        {
            VisibleColumns.Add(realIndex);
            if (!VisibleColumns.IsGood())
            {
                VisibleColumns.ResetState();
                break;
            }
        }
    }
    return TRUE;
}

HRESULT
CPluginDataInterface::GetDetailsHelper(int i, DETAILSINFO* di)
{
    HRESULT ret = E_NOTIMPL;

    if (ShellFolder2 != NULL)
        ret = ShellFolder2->GetDetailsOf(di->pidl, i, (SHELLDETAILS*)&di->fmt);

    if (FAILED(ret))
    {
        if (ShellDetails != NULL)
            ret = ShellDetails->GetDetailsOf(di->pidl, i, (SHELLDETAILS*)&di->fmt);
    }

    return ret;
}
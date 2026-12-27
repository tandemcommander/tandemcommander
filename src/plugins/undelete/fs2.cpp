// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "undelete.rh"
#include "undelete.rh2"
#include "lang\lang.rh"

#include "library\undelete.h"
#include "miscstr.h"
#include "os.h"
#include "volume.h"
#include "snapshot.h"
#include "dataruns.h"
#include "splfiledlg.h"                 // feature 104: the Unicode folder picker
#include "../../common/salnumbername.h" // feature 148: numbered names that skip the taken ones
#include "../../common/salheapstr.h"    // feature 163: the disk-cache key of a viewed file, whole
#include "../../common/salsamevolume.h" // feature 324: the same-volume guard fails closed
#include "../../common/salfspathfits.h" // feature 528: the length of a whole path
#include "../../common/salreopen.h"     // feature 559
#include "stream.h"
#include "dialogs.h"
#include "undelete.h"
#include "bitmap.h"
#include "dataruns.h"
#include "ntfs.h"
#include "fat.h"
#include "exfat.h"

#define COPY_BUFFER (256 * 1024)

// feature 528: folders nested deeper than this are not restored (CopyDir calls itself; the path length was
// the limit before - some 130 folders)
#define UND_MAX_COPY_DEPTH 1000

// feature 528: 'text' whole into 'buf', or "" and FALSE when it does not fit
static BOOL CopyWhole(char* buf, int size, const char* text)
{
    size_t len = strlen(text);
    if (size <= 0 || len >= (size_t)size)
    {
        if (size > 0)
            buf[0] = 0;
        return FALSE;
    }
    memcpy(buf, text, len + 1);
    return TRUE;
}

// feature 528: may the panel stand in 'userPart' ('bufSize' bytes, 32,767 UTF-16 units with the FS name)?
static BOOL UserPartFits(const char* userPart, int bufSize)
{
    return SalFSUserPartFits((int)strlen(AssignedFSName) + 1, userPart, bufSize);
}

DWORD WINAPI
CPluginFSInterface::GetSupportedServices()
{
    return FS_SERVICE_CONTEXTMENU |
           //FS_SERVICE_SHOWPROPERTIES |
           //FS_SERVICE_CHANGEATTRS |
           //FS_SERVICE_COPYFROMDISKTOFS |
           //FS_SERVICE_MOVEFROMDISKTOFS |
           //FS_SERVICE_MOVEFROMFS |
           FS_SERVICE_COPYFROMFS |
           //FS_SERVICE_DELETE |
           FS_SERVICE_VIEWFILE |
           //FS_SERVICE_CREATEDIR |
           //FS_SERVICE_ACCEPTSCHANGENOTIF |
           //FS_SERVICE_QUICKRENAME |
           //FS_SERVICE_COMMANDLINE |
           //FS_SERVICE_SHOWINFO |
           //FS_SERVICE_GETFREESPACE |
           FS_SERVICE_GETFSICON |
           FS_SERVICE_GETNEXTDIRLINEHOTPATH;
    //FS_SERVICE_GETCHANGEDRIVEORDISCONNECTITEM |
    //FS_SERVICE_GETPATHFORMAINWNDTITLE;
}

// ****************************************************************************
//
//  ChangePath, ListCurrentPath, and other stuff
//

CPluginFSInterface::CPluginFSInterface()
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::CPluginFSInterface()");
    if (IsGood()) // feature 528: else OpenFS releases the object
    {
        Path[0] = 0;
        Root[0] = 0;
        SourcePath[0] = 0;
    }
    CopyDepth = 0;
    CurrentDir = NULL;
    FatalError = FALSE;
    IsSnapshotValid = FALSE;
    Snapshot = NULL;
    SnapshotState = NULL;
    SkipAllBadStreamNames = FALSE; // feature 491 (set again at the start of every Copy / Move and F3)
    SkipAllBadItemNames = FALSE;   // feature 506 (set again at the start of every Copy / Move)
    Flags = 0;
    if (ConfigScanVacantClusters)
        Flags |= UF_SCANVACANTCLUSTERS;
    if (ConfigShowExistingFiles)
        Flags |= UF_SHOWEXISTING;
    if (ConfigShowZeroFiles)
        Flags |= UF_SHOWZEROFILES;
    if (ConfigShowEmptyDirs)
        Flags |= UF_SHOWEMPTYDIRS;
    if (ConfigShowMetafiles)
        Flags |= UF_SHOWMETAFILES;
    if (ConfigEstimateDamage)
        Flags |= UF_ESTIMATEDAMAGE;
}

void WINAPI
CPluginFSInterface::ReleaseObject(HWND parent)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::ReleaseObject()");
    if (Snapshot != NULL)
    {
        Snapshot->Free();
        delete Snapshot;
        Snapshot = NULL;
        IsSnapshotValid = FALSE;
        SnapshotState->Invalidate();
        SnapshotState->Release();
        SnapshotState = NULL;
    }
    if (Volume.IsOpen())
        Volume.Close();
}

BOOL CPluginFSInterface::RootPathFromFull(const char* pluginFullPath, char* rootPath, size_t bufferSize)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::SplitPluginPath(%s, , )", pluginFullPath);

    if (!CopyWhole(rootPath, (int)bufferSize, pluginFullPath)) // feature 528: never a cut path
        return FALSE;

    // try looking for image file
    while (1)
    {
        DWORD attribs = SalamanderGeneral->SalGetFileAttributes(rootPath);
        if (INVALID_FILE_ATTRIBUTES != attribs &&
            !(attribs & FILE_ATTRIBUTE_DIRECTORY))
            // it's an existing file, use it as an image
            return TRUE;

        // strip one more part from the path
        char* sep = strrchr(rootPath, '\\');
        if (!sep)
            break;
        *sep = 0;
    }

    // now determine volume root (feature 114: the W function - GetVolumePathNameA read the UTF-8
    // path in the code page, a mount folder named outside ASCII "did not exist" and the volume of
    // its nearest existing parent was opened instead)
    BOOL ret = UndGetVolumePathNameU8(pluginFullPath, rootPath, (DWORD)bufferSize);
    if (ret)
    {
        size_t len = strlen(rootPath);
        if (len == 0 || '\\' != rootPath[len - 1])
        {
            if (len + 1 < bufferSize) // feature 114: appended (the old code overwrote the last character)
            {
                rootPath[len] = '\\';
                rootPath[len + 1] = 0;
            }
            else
                ret = FALSE;
        }
    }
    return ret;
}

BOOL WINAPI
CPluginFSInterface::GetRootPath(char* userPart)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::GetRootPath()");
    return GetRootPathEx(userPart, MAX_PATH);
}

BOOL WINAPI
CPluginFSInterface::GetRootPathEx(char* userPart, int userPartSize)
{
    return CopyWhole(userPart, userPartSize, Root);
}

BOOL WINAPI
CPluginFSInterface::GetCurrentPath(char* userPart)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::GetCurrentPath()");
    return GetCurrentPathEx(userPart, MAX_PATH);
}

BOOL WINAPI
CPluginFSInterface::GetCurrentPathEx(char* userPart, int userPartSize)
{
    return CopyWhole(userPart, userPartSize, Path);
}

BOOL WINAPI
CPluginFSInterface::GetFullName(CFileData& file, int isDir, char* buf, int bufSize)
{
    CALL_STACK_MESSAGE3("CPluginFSInterface::GetFullName(, %d, , %d)", isDir, bufSize);
    if (!CopyWhole(buf, bufSize, Path)) // if path doesn't fit, name doesn't fit too (report error)
        return FALSE;
    if (isDir == 2)
        return SalamanderGeneral->CutDirectory(buf, NULL); // up-dir
    else
        return SalamanderGeneral->SalPathAppend(buf, file.Name, bufSize);
}

BOOL WINAPI
CPluginFSInterface::GetFullFSPath(HWND parent, const char* fsName, char* path, int pathSize, BOOL& success)
{
    return FALSE;
}

BOOL WINAPI
CPluginFSInterface::IsCurrentPath(int currentFSNameIndex, int fsNameIndex, const char* userPart)
{
    CALL_STACK_MESSAGE4("CPluginFSInterface::IsCurrentPath(%d, %d, %s)",
                        currentFSNameIndex, fsNameIndex, userPart);
    return currentFSNameIndex == fsNameIndex && SalamanderGeneral->IsTheSamePath(Path, userPart);
}

extern BOOL WantReconnect; // defined in fs1.cpp

BOOL WINAPI
CPluginFSInterface::IsOurPath(int currentFSNameIndex, int fsNameIndex, const char* userPart)
{
    CALL_STACK_MESSAGE4("CPluginFSInterface::IsOurPath(%d, %d, %s)",
                        currentFSNameIndex, fsNameIndex, userPart);
    if (WantReconnect)
        return FALSE; // user wants new connection
    CSalMaxPathBuffer buffer; // feature 528
    if (buffer.Get() == NULL || !RootPathFromFull(userPart, buffer, buffer.Size()))
        return FALSE;
    if (SalamanderGeneral->IsTheSamePath(Root, buffer))
        return TRUE;
    return FALSE;
}

// function for comparing file names; feature 114: the names are UTF-8 as listed - the FAT
// parser puts the '$' placeholder for a lost first character into the name itself, so no byte
// of a name is special here any more (an initial 0xE5 is the lead byte of U+5000..U+5FFF);
// feature 115: case ignored by the file system's rule (092), not by _stricmp's ASCII fold
int namecmp(char* name1, char* name2)
{
    CALL_STACK_MESSAGE_NONE
    // CALL_STACK_MESSAGE1("namecmp(, )");
    return String<char>::NameCmp(name1, name2);
}

#define PATHSEP "\\/"

// feature 324: "may these two paths be on one volume?" for the checks that keep the recovered
// volume from being written (the same-partition warning, the temporary folder of View). The core
// answers "different" also when it could read the volume name of only one path (a mount folder
// named outside ASCII, a junction to a volume-GUID folder) - then the volume serials of the
// nearest existing folders decide, and an unreadable one counts as the same volume
static BOOL UndPathsMayShareVolume(const char* path1, const char* path2)
{
    BOOL estimation = TRUE;
    BOOL same = SalamanderGeneral->PathsAreOnTheSameVolume(path1, path2, &estimation);
    if (same || !estimation)
        return same;
    WCHAR* w1 = SplU8ToWExtAlloc(path1); // UTF-8 -> wide, whole, \\?\ form; NULL = unknown = same
    WCHAR* w2 = SplU8ToWExtAlloc(path2);
    BOOL ret = SalVolumeGuardForPaths(w1, w2, same, estimation);
    free(w1);
    free(w2);
    return ret;
}

HWND HProgressDlg = NULL;

BOOL WINAPI
CPluginFSInterface::ChangePath(int currentFSNameIndex, char* fsName, int fsNameIndex,
                               const char* userPart, char* cutFileName, BOOL* pathWasCut,
                               BOOL forceRefresh, int mode)
{
    CALL_STACK_MESSAGE6("CPluginFSInterface::ChangePath(%d, , %d, %s, , , %d, %d)",
                        currentFSNameIndex, fsNameIndex, userPart, forceRefresh,
                        mode);
    return ChangePathInt(userPart, cutFileName, MAX_PATH, pathWasCut, forceRefresh, mode, MAX_PATH);
}

BOOL WINAPI
CPluginFSInterface::ChangePathEx(int currentFSNameIndex, char* fsName, int fsNameIndex,
                                 const char* userPart, char* cutFileName, int cutFileNameSize, BOOL* pathWasCut,
                                 BOOL forceRefresh, int mode)
{
    CALL_STACK_MESSAGE6("CPluginFSInterface::ChangePathEx(%d, , %d, %s, , , %d, %d)",
                        currentFSNameIndex, fsNameIndex, userPart, forceRefresh,
                        mode);
    return ChangePathInt(userPart, cutFileName, cutFileNameSize, pathWasCut, forceRefresh, mode, SAL_MAX_PATH_UTF8);
}

// feature 528: 'pathBufSize' is the size the entered path must fit (GetCurrentPath / GetCurrentPathEx must be
// able to return it): a longer path is refused in 'mode' 3 and shortened in 1 and 2
BOOL CPluginFSInterface::ChangePathInt(const char* userPart, char* cutFileName, int cutFileNameSize, BOOL* pathWasCut,
                                       BOOL forceRefresh, int mode, int pathBufSize)
{
    if (forceRefresh)
        IsSnapshotValid = FALSE;

    // tests and inits
    if (mode != 3 && (pathWasCut != NULL || cutFileName != NULL))
    {
        TRACE_E("Incorrect value of 'mode' in CPluginFSInterface::ChangePath().");
        mode = 3;
    }
    if (pathWasCut != NULL)
        *pathWasCut = FALSE;
    if (cutFileName != NULL)
        *cutFileName = 0;
    if (FatalError)
    {
        FatalError = FALSE;
        return FALSE;
    }

    // feature 528: decided before the volume is read
    BOOL wholeFits = UserPartFits(userPart, pathBufSize);
    if (!wholeFits && mode == 3)
        return String<char>::Error(IDS_UNDELETE, IDS_PATHTOOLONG);
    CSalMaxPathBuffer temp;
    if (temp.Get() == NULL)
        return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);

    // determine the device to open
    if (!RootPathFromFull(userPart, Root, Root.Size()))
        return String<char>::Error(IDS_UNDELETE, IDS_PATHDISK);
    strcpy(Path, Root);
    CurrentDir = NULL;

    // read snapshot
    if (!IsSnapshotValid)
    {

        BOOL ret = TRUE;
        HWND mainwnd = SalamanderGeneral->GetMainWindowHWND();
        CSnapshotProgressDlg dlg(mainwnd, ooStatic);
        if (dlg.Create() == NULL)
            return String<char>::SysError(IDS_UNDELETE, IDS_ERROROPENINGPROGRESS);
        EnableWindow(mainwnd, FALSE);
        HProgressDlg = dlg.HWindow; // redirect message box parent
        SetForegroundWindow(dlg.HWindow);

        if (!Volume.IsOpen())
        {
            dlg.SetProgressText(IDS_OPENINGVOLUME);
            ret = Volume.Open(Root);
        }

#ifdef TRACE_ENABLE
        DWORD time = GetTickCount();
#endif

        if (ret)
        {
            if (Snapshot == NULL)
            {
                switch (Volume.Type)
                {
                case vtNTFS:
                    Snapshot = new CMFTSnapshot<char>(&Volume);
                    break;
                case vtFAT:
                    Snapshot = new CFATSnapshot<char>(&Volume);
                    break;
                case vtExFAT:
                    Snapshot = new CExFATSnapshot<char>(&Volume);
                    break;
                default:
                    ret = FALSE;
                }
            }
            if (ret)
            {
                if (Snapshot == NULL)
                    ret = String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
                else
                {
                    // invalidate original state of the snapshot and release it, calling Update() will destroy snapshot data,
                    // plugin must not touch it anymore (from listing through CFileData::PluginData)
                    if (SnapshotState != NULL)
                    {
                        SnapshotState->Invalidate();
                        SnapshotState->Release();
                    }
                    SnapshotState = new CSnapshotState(); // create a new snapshot state (after Update()), new will be valid
                    SnapshotState->AddRef();
                    ret = Snapshot->Update(&dlg, Flags, NULL);
                }
            }
        }
#ifdef TRACE_ENABLE
        time = GetTickCount() - time;
        TRACE_I("Snapshot load time: " << time << " ms");
#endif

        EnableWindow(mainwnd, TRUE);
        HProgressDlg = NULL; // reset message box parent
        DestroyWindow(dlg.HWindow);
        if (!ret)
            return FALSE;
        IsSnapshotValid = TRUE;
    }

    // walk through all path components, also moving in directories structure
    CurrentDir = Snapshot->Root;
    // we will cut path to individual parts
    if (strlen(userPart) > strlen(Root))
        CopyWhole(temp, temp.Size(), userPart + strlen(Root)); // fits: RootPathFromFull took the whole path
    else
        temp[0] = 0;
    char* component = strtok(temp, PATHSEP);
    while (component != NULL)
    {
        // is on current path object with given name?
        int numitems = CurrentDir->NumDirItems;
        // feature 115 (review SF2): the exact name first, then the file system's rule - NTFS and
        // exFAT listings do not number names that differ only in case, so a deleted folder and
        // a live one of such names can share a parent (a case-sensitive folder can too); the
        // first equal one took the path to the OTHER folder (shown and restored instead)
        int match = numitems;
        for (int k = 0; k < numitems && match == numitems; k++)
            if (strcmp(CurrentDir->DirItems[k].FileName->FNName, component) == 0)
                match = k;
        for (int k = 0; k < numitems && match == numitems; k++)
            if (!namecmp(CurrentDir->DirItems[k].FileName->FNName, component))
                match = k;
        int i;
        for (i = 0; i < numitems; i++)
        {
            DIR_ITEM_I<char>* di = &CurrentDir->DirItems[i];
            if (i == match)
            {
                if (di->Record->IsDir) // yes, it is direcotry
                {
                    size_t pathLen = strlen(Path);
                    if (!SalamanderGeneral->SalPathAppend(Path, component, Path.Size()) ||
                        !wholeFits && !UserPartFits(Path, pathBufSize))
                    {
                        // feature 528: the panel stays in the last folder whose path fits
                        Path[pathLen] = 0;
                        if (pathWasCut != NULL)
                            *pathWasCut = TRUE;
                        if (mode != 1)
                            String<char>::Error(IDS_UNDELETE, IDS_PATHTOOLONG);
                        return mode != 3;
                    }
                    CurrentDir = di->Record;
                }
                else // it is file
                {
                    if (cutFileName != NULL)
                        CopyWhole(cutFileName, cutFileNameSize, di->FileName->FNName); // whole or ""
                    if (mode < 3)
                        return !String<char>::Error(IDS_UNDELETE, IDS_PATHFILE);
                }
                break;
            }
        }

        if (i >= numitems) // not found
        {
            if (pathWasCut != NULL)
                *pathWasCut = TRUE;
            // originally here was mode > 1 but I received messages when connecting from directory
            // where are no deleted files (so path doesn't point there)
            if (mode == 3)
                String<char>::Error(IDS_UNDELETE, IDS_PATHNOTFOUND);
            return mode != 3;
        }

        // nect component
        component = strtok(NULL, PATHSEP);
    }

    return TRUE;
}

BOOL WINAPI
CPluginFSInterface::ListCurrentPath(CSalamanderDirectoryAbstract* dir,
                                    CPluginDataInterfaceAbstract*& pluginData,
                                    int& iconsType, BOOL forceRefresh)
{
    CALL_STACK_MESSAGE3("CPluginFSInterface::ListCurrentPath(, , %d, %d)",
                        iconsType, forceRefresh);

    iconsType = pitFromRegistry;
    if (CurrentDir == NULL || Snapshot == NULL || !IsSnapshotValid)
    {
        FatalError = TRUE;
        return FALSE;
    }

    // set valid 'fd' data members
    dir->SetValidData(VALID_DATA_EXTENSION |
                      VALID_DATA_DOSNAME |
                      VALID_DATA_SIZE |
                      VALID_DATA_TYPE |
                      VALID_DATA_DATE |
                      VALID_DATA_TIME |
                      VALID_DATA_ATTRIBUTES |
                      VALID_DATA_HIDDEN |
                      VALID_DATA_ISLINK |
                      VALID_DATA_ISOFFLINE |
                      VALID_DATA_ICONOVERLAY);

    // optimizations: we will tell Salamander to prepare in advance
    // (before with 90 000 files Files and Dirs reallocations took several seconds)
    int filesCount = 0;
    int dirsCount = 0;
    DWORD i;
    for (i = 0; i < CurrentDir->NumDirItems; i++)
    {
        if (CurrentDir->DirItems[i].Record->IsDir)
            dirsCount++;
        else
            filesCount++;
    }
    dir->SetApproximateCount(filesCount, dirsCount);

    // add up-dir if we are not in root
    CFileData fd;
    memset(&fd, 0, sizeof(fd));
    if (CurrentDir != Snapshot->Root)
    {
        fd.Attr = FILE_ATTRIBUTE_DIRECTORY;
        fd.LastWrite = CurrentDir->TimeLastWrite;
        fd.Name = SalamanderGeneral->DupStr("..");
        fd.NameLen = 2;
        fd.Ext = fd.Name + fd.NameLen;
        fd.IconOverlayIndex = ICONOVERLAYINDEX_NOTUSED;
        dir->AddDir(NULL, fd, NULL);
    }

    int sortByExtDirsAsFiles;
    SalamanderGeneral->GetConfigParameter(SALCFG_SORTBYEXTDIRSASFILES, &sortByExtDirsAsFiles,
                                          sizeof(sortByExtDirsAsFiles), NULL);

    // list all files on path where points CurrentDir
    for (i = 0; i < CurrentDir->NumDirItems; i++)
    {
        DIR_ITEM_I<char>* di = &CurrentDir->DirItems[i];
        // feature 506 (on the way): a folder named ".." read from the volume is not listed - the panel takes
        // ".." as its up-dir (spl_com.h AddDir): listed beside the real one it leaked memory and Enter on it
        // went up; it is still met by restoring its parent, where its name is refused (SkipBadItemName)
        if (di->Record->IsDir && strcmp(di->FileName->FNName, "..") == 0)
            continue;
        fd.Attr = di->Record->Attr;
        fd.LastWrite = di->Record->TimeLastWrite;

        fd.Size = CQuadWord(0, 0);
        DATA_STREAM_I<char>* stream = di->Record->Streams;
        while (stream != NULL && stream->DSName != NULL)
            stream = stream->DSNext; // find default stream
        if (stream != NULL)
            fd.Size = CQuadWord().SetUI64(stream->DSSize);

        fd.Name = SalamanderGeneral->DupStr(di->FileName->FNName);
        if (fd.Name == NULL)
        {
            FatalError = TRUE;
            return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
        }
        fd.NameLen = strlen(fd.Name);
        fd.Ext = fd.Name + fd.NameLen;

        if (di->FileName->DOSName)
        {
            fd.DosName = SalamanderGeneral->DupStr(di->FileName->DOSName);
            if (fd.DosName == NULL)
            {
                FatalError = TRUE;
                return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
            }
        }
        else
            fd.DosName = NULL;

        fd.PluginData = (DWORD_PTR)di;

        if (sortByExtDirsAsFiles || !di->Record->IsDir)
        {
            char* s = strrchr(fd.Name, '.');
            if (s != NULL)
                fd.Ext = s + 1; // ".cvspass" is extension in Windows
        }

        fd.IconOverlayIndex = (di->Record->Flags & FR_FLAGS_DELETED) ? 0 : ICONOVERLAYINDEX_NOTUSED;
        fd.Hidden = (fd.Attr & FILE_ATTRIBUTE_HIDDEN) ? 1 : 0;
        BOOL added;
        fd.IsOffline = (fd.Attr & FILE_ATTRIBUTE_OFFLINE) ? 1 : 0; // IconOverlayIndex displayed for deleted items has higher priority

        if (di->Record->IsDir)
        {
            fd.IsLink = 0;
            added = dir->AddDir(NULL, fd, NULL);
        }
        else
        {
            fd.IsLink = SalamanderGeneral->IsFileLink(fd.Ext);
            added = dir->AddFile(NULL, fd, NULL);
        }
        if (!added) // feature 528 (on the way): a refused item (its name is too long) stays ours - it leaked
        {
            TRACE_I("Item refused by the listing: " << fd.Name);
            SalamanderGeneral->Free(fd.Name);
            if (fd.DosName != NULL)
                SalamanderGeneral->Free(fd.DosName);
        }
    }

    pluginData = new CPluginFSDataInterface(SnapshotState);

    return TRUE;
}

BOOL WINAPI
CPluginFSInterface::TryCloseOrDetach(BOOL forceClose, BOOL canDetach, BOOL& detach, int reason)
{
    CALL_STACK_MESSAGE5("CPluginFSInterface::TryCloseOrDetach(%d, %d, %d, %d)",
                        forceClose, canDetach, detach, reason);
    detach = FALSE;
    return TRUE;
}

void WINAPI
CPluginFSInterface::Event(int event, DWORD param)
{
}

HICON WINAPI
CPluginFSInterface::GetFSIcon(BOOL& destroyIcon)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::GetFSIcon(%d)", destroyIcon);
    destroyIcon = TRUE;
    // return LoadIcon(DLLInstance, MAKEINTRESOURCE(IDI_FS)); // wrong colors in Alt+F1/2: As Other Panel
    return (HICON)LoadImageW(DLLInstance, MAKEINTRESOURCEW(IDI_FS),
                             IMAGE_ICON, 16, 16, SalamanderGeneral->GetIconLRFlags());
}

BOOL WINAPI
CPluginFSInterface::GetNextDirectoryLineHotPath(const char* text, int pathLen, int& offset)
{
    CALL_STACK_MESSAGE4("CPluginFSInterface::GetNextDirectoryLineHotPath(%s, %d, "
                        "%d)",
                        text, pathLen, offset);
    if (offset == 0)
    {
        while (offset < pathLen && text[offset] != ':')
            offset++;                                                      // skip FS name
        if (offset < pathLen && offset + 1 + (int)strlen(Root) <= pathLen) // always true
            offset = offset + 1 + (int)strlen(Root);
    }
    else
    {
        while (offset < pathLen && text[offset] != '\\')
            offset++;
        if (offset > 0 && text[offset - 1] == ':')
            offset++;
    }
    return offset < pathLen;
}

// ****************************************************************************
//
//  CFileList - helper class for CopyOrMoveFromFS
//

struct FL_ITEM
{
    char* Name;
    FILE_RECORD_I<char>* Record;

    FL_ITEM()
    {
        Name = NULL;
        Record = NULL;
    }
    ~FL_ITEM() { delete[] Name; }
};

class CFileList : public TIndirectArray<FL_ITEM>
{
public:
    CFileList() : TIndirectArray<FL_ITEM>(256, 256, dtDelete) {}
    BOOL AddFile(DIR_ITEM_I<char>* di);
    BOOL RenameDuplicateFiles();
};

BOOL CFileList::AddFile(DIR_ITEM_I<char>* di)
{
    CALL_STACK_MESSAGE1("CFileList::AddFile( )");

    FL_ITEM* item = new FL_ITEM;
    if (item == NULL)
        return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
    item->Name = SalamanderGeneral->DupStr(di->FileName->FNName);
    if (item->Name == NULL)
        return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
    item->Record = di->Record;

    Add(item);
    return IsGood();
}

static int compare_items(const void* elem1, const void* elem2)
{
    // feature 115: the file system's rule - _stricmp folded ASCII only, so deleted "C-caron.txt"
    // and "c-caron.txt" (one file for Windows) were not numbered and the second restore asked to
    // overwrite the first; a total order, so equal names are neighbours after the sort
    return String<char>::NameCmp((*((FL_ITEM**)elem1))->Name, (*((FL_ITEM**)elem2))->Name);
}

BOOL CFileList::RenameDuplicateFiles()
{
    CALL_STACK_MESSAGE1("CFileList::RenameDuplicateFiles()");

    // sort by name
    qsort(Data, Count, sizeof(FL_ITEM*), compare_items);

    // feature 148: which items get a number - every item of a group of equal names (as before); the
    // numbers skip every name the list holds (two "a.txt" and an "a (1).txt" became "a (1).txt" twice,
    // and the restore asked to overwrite one with the other)
    if (Count < 2)
        return TRUE;
    const char** names = (const char**)malloc(Count * sizeof(const char*));
    BOOL* renumber = (BOOL*)malloc(Count * sizeof(BOOL));
    char** newNames = (char**)malloc(Count * sizeof(char*));
    BOOL ok = names != NULL && renumber != NULL && newNames != NULL;
    if (ok)
    {
        for (int i = 0; i < Count; i++)
        {
            names[i] = operator[](i)->Name;
            renumber[i] = FALSE;
        }
        for (int i = 0; i < Count - 1; i++)
        {
            int j = i;
            while (j + 1 < Count && String<char>::NameCmp(operator[](i)->Name, operator[](j + 1)->Name) == 0)
                j++;
            // feature 506: a name that is not one name is restored nowhere (CopyRecordToFile / CopyDir refuse it as
            // read) - never numbered: "..\..\x (1)" would still be a path, and ".. (1)" another name
            for (int k = i; j > i && k <= j; k++)
                renumber[k] = SalUndeleteItemNameUsableU8(operator[](k)->Name);
            i = j;
        }
        ok = SalPickNumberedNames(Count, names, renumber, newNames);
    }
    for (int i = 0; ok && i < Count; i++)
    {
        if (newNames[i] == NULL)
            continue;
        FL_ITEM* item = operator[](i);
        size_t l = strlen(newNames[i]) + 1;
        char* newname = new char[l];
        if (newname == NULL)
        {
            ok = FALSE;
            break;
        }
        memcpy(newname, newNames[i], l);
        delete[] item->Name;
        item->Name = newname;
    }
    if (newNames != NULL && names != NULL && renumber != NULL)
        for (int i = 0; i < Count; i++)
            free(newNames[i]);
    free(names);
    free(renumber);
    free(newNames);
    if (!ok)
        return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
    return TRUE;
}

// ****************************************************************************
//
//  CopyOrMoveFromFS
//

// Feature 491 (review 1 N1): the text of a resource in UTF-8 - DialogError shows its text as UTF-8, and the
// code-page LoadStr lost every letter outside the system code page (Romanian "s-comma" under 1250); the
// code-page text is the fallback only when the conversion fails (as FormatResU8 of miscstr.cpp does)
static const char* LoadStrU8(int resID, char* buf, int bufSize)
{
    if (SplWToU8(String<wchar_t>::LoadStr(resID), buf, bufSize) <= 0)
        lstrcpyn(buf, String<char>::LoadStr(resID), bufSize);
    return buf;
}

// feature 528: "path\name" on the heap (free() it) with 'extra' bytes behind the terminator for the caller.
// NULL = it cannot be used: too long for Windows, or a name over 255 UTF-16 units (Skip / Skip all / Cancel
// - 'ret' TRUE = go on with the next item), or low memory ('ret' FALSE)
char* CPluginFSInterface::AppendPathAlloc(const char* path, const char* name, size_t extra, BOOL* ret)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::AppendPathAlloc(, , , )");
    size_t size = strlen(path) + 1 + strlen(name) + 1;
    char* buffer = (char*)malloc(size + extra);
    if (buffer == NULL)
    {
        *ret = String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
        return NULL;
    }
    strcpy(buffer, path);
    if (CopyDepth > UND_MAX_COPY_DEPTH || !SalPathFitsU8(name, SAL_PATHFIT_NAME) ||
        !SalamanderGeneral->SalPathAppend(buffer, name, (int)size) || !SalPathFitsU8(buffer, SAL_PATHFIT_EXTENDED))
    {
        free(buffer);
        *ret = TRUE;
        if (!SkipAllLongPaths)
        {
            char text[1024];
            switch (SalamanderGeneral->DialogError(hErrParent, BUTTONS_SKIPCANCEL, name,
                                                   LoadStrU8(IDS_PATHTOOLONG, text, sizeof(text)), NULL))
            {
            case DIALOG_SKIPALL:
                SkipAllLongPaths = TRUE;
            case DIALOG_SKIP:
                break;
            case DIALOG_CANCEL:
                *ret = FALSE;
            }
        }
        return NULL;
    }
    return buffer;
}

// TRUE when 'len' bytes at 's' are exactly one UTF-8 character
static BOOL IsOneUtf8Char(const char* s, size_t len)
{
    unsigned char b = (unsigned char)s[0];
    size_t seq = b < 0x80 ? 1 : (b >= 0xC2 && b <= 0xDF) ? 2 : (b >= 0xE0 && b <= 0xEF) ? 3 : (b >= 0xF0 && b <= 0xF4) ? 4 : 0;
    if (seq == 0 || seq != len)
        return FALSE;
    for (size_t i = 1; i < len; i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80)
            return FALSE;
    return TRUE;
}

// Feature 114: a name is damaged only when the FAT parser says so - FR_FLAGS_NAMEFIRSTCHARLOST,
// the first byte of a short name was overwritten by the deletion marker and the name starts with
// the placeholder '$'. Before, any name whose first BYTE was 0xE5 counted: every UTF-8 name of
// U+5000..U+5FFF on every file system, and the user was asked to replace one byte of it.
char* CPluginFSInterface::FixDamagedName(FILE_RECORD_I<char>* record, char* name)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::FixDamagedName()");

    if ((record->Flags & FR_FLAGS_NAMEFIRSTCHARLOST) == 0 || name[0] != '$')
        return name;

    static char buffer[MAX_PATH];
    const char* rest = name + 1; // the placeholder is one byte
    if (AllSubstPrefix[0] != 0)
    {
        _snprintf_s(buffer, _TRUNCATE, "%s%s", AllSubstPrefix, rest);
        return buffer;
    }

    lstrcpyn(buffer, name, MAX_PATH);
    if (Progress)
        Progress->SetSourceFileName(buffer);
    CFileNameDialog dlg(hErrParent, buffer);
    if (dlg.Execute())
    {
        // "All": the same first character for every damaged name - remembered when the user
        // replaced only the placeholder, by one character (UTF-8: one to four bytes)
        size_t restLen = strlen(rest);
        size_t bufLen = strlen(buffer);
        if (dlg.AllPressed && bufLen > restLen && strcmp(buffer + bufLen - restLen, rest) == 0 &&
            IsOneUtf8Char(buffer, bufLen - restLen))
        {
            memcpy(AllSubstPrefix, buffer, bufLen - restLen);
            AllSubstPrefix[bufLen - restLen] = 0;
        }
        return buffer;
    }
    else
    {
        return NULL;
    }
}

static BOOL WINAPI EncryptedProgress(int inc, void* ctx)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::EncryptedProgress( , %d)", inc);
    CPluginFSInterface* fs = (CPluginFSInterface*)ctx;
    fs->FileProgress += inc;
    fs->TotalProgress += inc;
    fs->UpdateProgress();
    if (fs->Progress != NULL)
        return fs->Progress->GetWantCancel();
    else
        return SalamanderGeneral->GetSafeWaitWindowClosePressed();
}

char* GetSCFData(FILETIME* lastWrite, CQuadWord& size)
{
    CALL_STACK_MESSAGE1("GetSCFData( , )");
    SYSTEMTIME st;
    FILETIME ft;
    FileTimeToLocalFileTime(lastWrite, &ft);
    FileTimeToSystemTime(&ft, &st);

    static char buffer[200];
    char date[50], time[50], number[50];
    if (SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, &st, NULL, time, 50) == 0)
        sprintf(time, "%u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
    if (SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, date, 50) == 0)
        sprintf(date, "%u.%u.%u", st.wDay, st.wMonth, st.wYear);
    sprintf(buffer, "%s, %s, %s", SalamanderGeneral->NumberToStr(number, size), date, time);

    return buffer;
}

BOOL CPluginFSInterface::CopyRecordToFile(FILE_RECORD_I<char>* record, char* filename, char* targetPath, BOOL view, int* incompleteFileAnswer)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::CopyRecordToFile(, , %d)", view);

    BOOL ret;
    // + for a stream name: an NTFS stream name has up to 255 UTF-16 units, 765 bytes of UTF-8
    // (feature 114: was MAX_PATH - a longer name was cut inside a character)
    // feature 115: on the heap, sized by the target - for View 'targetPath' is the full name of
    // the disk-cache copy, which ends with the file's name (up to 765 bytes), and it was cut at
    // MAX_PATH bytes: the copy was written under another (cut) name and the viewer opened a file
    // that was never written
    // feature 528: for a restore the size of the whole target path as well
    size_t targetLen = strlen(targetPath);
    const size_t suffixSize = 1 + 3 * MAX_PATH + 8; // ':' + stream name / ".bak"
    struct CPathHolder
    {
        char* P;
        ~CPathHolder() { free(P); }
    } pathHolder = {NULL};
    char* path;
    int oldlen;

    if (!view)
    {
        // print source path to dialog box
        oldlen = (int)strlen(SourcePath);
        SalamanderGeneral->SalPathAddBackslash(SourcePath, SourcePath.Size());
        char* namepos = SourcePath + strlen(SourcePath);
        SalamanderGeneral->SalPathAppend(SourcePath, filename, SourcePath.Size());
        Progress->SetSourceFileName(SourcePath);

        // feature 506: the name read from the volume must be one name - "..\..\x" was written two folders
        // above the target; decided before the damaged-name dialog (the name as read, never offered to it)
        if (!SalUndeleteItemNameUsableU8(filename))
        {
            SourcePath[oldlen] = 0;
            return SkipBadItemName(record, filename);
        }

        // fix name if needed
        char* name = FixDamagedName(record, filename);
        if (name == NULL)
        {
            SourcePath[oldlen] = 0; // feature 115: the next item was shown under this one's folder
            return FALSE;
        }
        lstrcpyn(namepos, name, SourcePath.Size() - (int)(namepos - SourcePath)); // display only

        // feature 506: ... and so must the name chosen in the damaged-name dialog
        if (!SalUndeleteItemNameUsableU8(name))
        {
            SourcePath[oldlen] = 0;
            return SkipBadItemName(record, name);
        }

        // make target path
        path = pathHolder.P = AppendPathAlloc(targetPath, name, suffixSize, &ret);
        if (path == NULL)
        {
            SourcePath[oldlen] = 0;
            return ret;
        }
    }
    else
    {
        // for view it is simple
        path = pathHolder.P = (char*)malloc(targetLen + suffixSize);
        if (path == NULL)
            return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
        memcpy(path, targetPath, targetLen + 1);
        lstrcpyn(SourcePath, filename, SourcePath.Size()); // display only
        oldlen = 0;
    }

    // allocate buffer (feature 489: at least one cluster - an exFAT cluster holds up to 32 MB, and with a
    // cluster larger than the buffer the copy read 0 clusters per step for ever)
    DWORD copyBufSize = max((DWORD)COPY_BUFFER, Volume.BytesPerCluster);
    BYTE* buffer = new BYTE[copyBufSize];
    if (buffer == NULL)
    {
        SourcePath[oldlen] = 0;
        return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
    }
    int bufclusters = copyBufSize / Volume.BytesPerCluster;

    // init progress
    FileProgress = 1;
    FileTotal = GetFileSize(record, NULL) + 1;
    TotalProgress++;
    UpdateProgress();
    if (Progress)
        Progress->SetDestFileName(path);

    // extract all streams
    char* pathend = path + strlen(path);

    // we want to copy file stream (no ADS streams) first
    // otherwise file overwrite test will be broken beacuse with ADS will be also created base file
    // Feature 491: a named stream is written to "<path>:<name>" and its name comes from the volume as it
    // is - a crafted "\..\..\x" was written two folders up (outside the disk cache on F3, outside the
    // target folder on a restore), ":$DATA" over the file's own data. Such a stream is decided here,
    // before anything of the file is written: Skip / Skip all leave it out, Cancel ends the copy.
    TDirectArray<DATA_STREAM_I<char>*> copyStreams(10, 10);
    DATA_STREAM_I<char>* stream = record->Streams;
    int badStreams = 0;
    while (stream != NULL)
    {
        if (stream->DSName != NULL)
        {
            if (!SalUndeleteStreamNameUsableU8(stream->DSName))
            {
                if (!SkipBadStreamName(stream->DSName))
                {
                    SourcePath[oldlen] = 0;
                    delete[] buffer;
                    return FALSE; // Cancel: nothing of this file was written
                }
                badStreams++;
                TotalProgress += stream->DSSize; // its share of the total is done
            }
            else
                copyStreams.Add(stream);
        }
        else
            copyStreams.Insert(0, stream);
        stream = stream->DSNext;
    }
    if (badStreams > 0 && copyStreams.Count == 0)
    {
        // feature 491: nothing is left to write - F3 has no copy to show (no viewer opens on a file that
        // was never written), a restore goes on with the next file
        UpdateProgress();
        SourcePath[oldlen] = 0;
        delete[] buffer;
        return !view;
    }

    BOOL encrypted = (record->Attr & FILE_ATTRIBUTE_ENCRYPTED) != 0;
    ret = TRUE;
    BOOL skipThisFile = FALSE; // feature 506: the partial-recovery question answered No
    BOOL deleteTargetOnError = TRUE;
    CSalMadeFile made; // feature 559
    // feature 115 (review): a record with named streams only (a damaged MFT record) creates
    // "<name>:<stream>" - inside an EXISTING <name> without any overwrite question; the cleanup
    // after a failure then deleted <name> itself, a file this restore did not create. Such a base
    // file is never deleted (a partly written stream may stay in it).
    if (!encrypted && copyStreams.Count > 0 && copyStreams[0]->DSName != NULL &&
        SalamanderGeneral->SalGetFileAttributes(path) != INVALID_FILE_ATTRIBUTES)
    {
        deleteTargetOnError = FALSE;
    }
    for (int streamIndex = 0; streamIndex < copyStreams.Count && ret; streamIndex++)
    {
        stream = copyStreams[streamIndex];
        if (encrypted)
        {
            // append .bak when backuping encrypted files
            if (BackupEncryptedFiles)
            {
                lstrcpyn(pathend, ".bak", MAX_PATH);
                if ((int)strlen(SourcePath) + 4 < SourcePath.Size()) // feature 114: was an unbounded strcat
                    strcat(SourcePath, ".bak");
            }
        }
        else
        {
            // append stream names
            if (stream->DSName != NULL)
            {
                *pathend = ':';
                lstrcpyn(pathend + 1, stream->DSName, 3 * MAX_PATH);
            }
            else
                *pathend = 0;
        }

        // create file
        SAFE_FILE file;
        BOOL skipped;
        DWORD attr = record->Attr;
        if (view || encrypted)
            attr &= FILE_ATTRIBUTE_NORMAL;
        HANDLE result = SalamanderSafeFile->SafeFileCreate(
            path, GENERIC_WRITE, FILE_SHARE_READ,
            attr, FALSE, hErrParent, SourcePath,
            GetSCFData(&record->TimeLastWrite, CQuadWord().SetUI64(stream->DSSize)),
            &SilentMask, TRUE, &skipped, NULL, 0, NULL, &file);
        if (skipped)
        {
            // add progress for remaining streams
            for (int i = streamIndex; i < copyStreams.Count; i++)
                TotalProgress += copyStreams[i]->DSSize;
            FileProgress = 0;
            UpdateProgress();
            break;
        }
        if (result == INVALID_HANDLE_VALUE)
        {
            ret = FALSE;
            deleteTargetOnError = FALSE; // overwrite dialog was cancelled, keep target file
            break;
        }
        if (streamIndex == 0) // the other streams are of the same file
            made.Made(file.HFile);

        // extract data
        if (encrypted) // encrypted file
        {
            EFIC_CONTEXT<char> ctx(&Volume, record->Streams, buffer, copyBufSize, EncryptedProgress, (void*)this);

            if (BackupEncryptedFiles)
            {
                BYTE buffer2[5000]; // WriteEncryptedFileRaw is also using buffer with size 5000
                ULONG length;
                ULONG numw;
                do
                {
                    length = 5000;
                    DWORD result2;
                    if ((result2 = EFIC_CONTEXT<char>::EncryptedFileImportCallback(buffer2, (PVOID)&ctx, &length)) != ERROR_SUCCESS ||
                        length && !SalamanderSafeFile->SafeFileWrite(&file, buffer2, length, &numw, hErrParent, BUTTONS_RETRYCANCEL, NULL, NULL))
                    {
                        if (result2 != ERROR_SUCCESS)
                        {
                            SetLastError(result2);
                            String<char>::SysError(IDS_UNDELETE, IDS_ERRORENCRYPTED);
                        }
                        ret = FALSE;
                        break;
                    }
                } while (length != 0);
                SalamanderSafeFile->SafeFileClose(&file);
            }
            else
            {
                // OpenEncryptedFileRaw (and others) unfortunately has own write to output file, we will open file
                // with SafeFileCreate anyway for error handling, but we need to close it
                SalamanderSafeFile->SafeFileClose(&file);

                PVOID context = NULL; // feature 115: closed only when opened (was closed uninitialised)
                DWORD result2;
                // restore target lives on the local disk: use the W API (interface 104)
                WCHAR* pathW = SplU8ToWExtAlloc(path);
                if ((result2 = pathW == NULL ? ERROR_INVALID_NAME : OpenEncryptedFileRawW(pathW, CREATE_FOR_IMPORT, &context)) != ERROR_SUCCESS ||
                    (result2 = WriteEncryptedFileRaw((PFE_IMPORT_FUNC)(EFIC_CONTEXT<char>::EncryptedFileImportCallback), (PVOID)&ctx, context)) != ERROR_SUCCESS)
                // WriteEncryptedFileRaw is SLOOOOOW!!!
                {
                    if (result2 != ERROR_INVALID_PARAMETER) // return on user cancel
                    {
                        SetLastError(result2);
                        String<char>::SysError(IDS_UNDELETE, IDS_ERRORENCRYPTED);
                    }
                    ret = FALSE;
                }
                if (context != NULL)
                    CloseEncryptedFileRaw(context);
                free(pathW);
            }

            // set time and attributes (local disk target: W file API, interface 104)
            if (ret)
            {
                WCHAR* pathW = SplU8ToWExtAlloc(path);
                if (pathW != NULL)
                {
                    HANDLE hf = CreateFileW(pathW, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
                    if (hf != INVALID_HANDLE_VALUE)
                    {
                        SetFileTime(hf, &record->TimeCreation, &record->TimeLastAccess, &record->TimeLastWrite);
                        CloseHandle(hf);
                    }
                    SetFileAttributesW(pathW, view ? FILE_ATTRIBUTE_ENCRYPTED : record->Attr);
                    free(pathW);
                }
            }
        }
        else
        {
            if (stream->DSSize != 0) // ordinary file
            {
                DWORD numw;
                CStreamReader<char> reader;
                reader.Init(&Volume, stream); // fixme: return value
                QWORD bytesleft = stream->DSSize;
                QWORD clustersleft = (bytesleft - 1) / Volume.BytesPerCluster + 1;
                BOOL exitLoop = FALSE;
                while (!exitLoop && bytesleft > 0)
                {
                    QWORD nc = min(clustersleft, bufclusters);
                    QWORD nb = min(bytesleft, nc * Volume.BytesPerCluster);
                    if (!(record->Attr & FILE_ATTRIBUTE_ENCRYPTED) && bytesleft < nb)
                        nb = bytesleft; // fixme

                    QWORD clustersRead; // number of read clusters
                    if (!reader.GetClusters(buffer, nc, &clustersRead))
                    {
                        if (clustersRead >= 0)
                        {
                            int dlgRet;
                            if (*incompleteFileAnswer == -1)
                            {
                                BOOL sameAnswerNextTime = FALSE;
                                dlgRet = String<char>::PartialRestore(view ? -1 : IDS_PARTIALRECOVER_DONTASK, view ? NULL : &sameAnswerNextTime,
                                                                      IDS_UNDELETE, IDS_PARTIALRECOVER, filename);
                                if (!view && sameAnswerNextTime && (dlgRet == DIALOG_YES || dlgRet == DIALOG_NO))
                                    *incompleteFileAnswer = dlgRet;
                            }
                            else
                            {
                                dlgRet = *incompleteFileAnswer;
                            }
                            if (dlgRet == DIALOG_NO || dlgRet == DIALOG_CANCEL)
                            {
                                // feature 506 (on the way): No = not this file - its partial copy is
                                // removed below, the restore goes on; it returned the same FALSE as
                                // Cancel, which silently ended the rest of the folder's list
                                if (!view && dlgRet == DIALOG_NO)
                                    skipThisFile = TRUE;
                                ret = FALSE;
                                break;
                            }
                        }
                        else
                        {
                            String<char>::Error(IDS_UNDELETE, IDS_ERRORRECOVER, filename);
                            ret = FALSE;
                            break;
                        }
                    }

                    if (clustersRead < nc)
                    {
                        nc = clustersRead;
                        nb = clustersRead * Volume.BytesPerCluster;
                        exitLoop = TRUE;
                    }

                    if (!SalamanderSafeFile->SafeFileWrite(&file, buffer, (DWORD)nb, &numw, hErrParent, BUTTONS_RETRYCANCEL, NULL, NULL) ||
                        (Progress != NULL && Progress->GetWantCancel()) ||
                        (view && SalamanderGeneral->GetSafeWaitWindowClosePressed()))
                    {
                        ret = FALSE;
                        break;
                    }

                    FileProgress += nb;
                    TotalProgress += nb;
                    UpdateProgress();

                    clustersleft -= nc;
                    bytesleft -= nb;
                }
            }
            if (ret && streamIndex == copyStreams.Count - 1) // set time
                SetFileTime(file.HFile, &record->TimeCreation, &record->TimeLastAccess, &record->TimeLastWrite);
            SalamanderSafeFile->SafeFileClose(&file);
        }

        if (encrypted)
            break; // we don't walk through all streams for encrypted files
    }

    // remove file on error (local disk target: W file API, interface 104)
    if (!ret && deleteTargetOnError)
    {
        // feature 115: an encrypted file written as a backup was created as "<name>.bak" - that
        // is the file to remove; cutting the ".bak" deleted "<name>", a file this restore never
        // created (the user's own file in the target folder). For streams the base file is the
        // one created first.
        if (!(encrypted && BackupEncryptedFiles))
            *pathend = 0;
        WCHAR* pathW = SplU8ToWExtAlloc(path);
        if (pathW != NULL)
        {
            made.Remove(pathW); // feature 559: not a file of another disk put in meanwhile
            free(pathW);
        }
    }

    SourcePath[oldlen] = 0;
    delete[] buffer;
    return ret || skipThisFile; // feature 506: No leaves this file out, the restore goes on
}

BOOL CPluginFSInterface::CopyDir(FILE_RECORD_I<char>* record, char* filename, char* targetPath)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::CopyDir(, )");

    // print source path to the dialog box
    int oldlen = (int)strlen(SourcePath);
    SalamanderGeneral->SalPathAddBackslash(SourcePath, SourcePath.Size());
    SalamanderGeneral->SalPathAppend(SourcePath, filename, SourcePath.Size());
    Progress->SetSourceFileName(SourcePath);

    // feature 506: the folder's name read from the volume must be one name - a folder ".." was created as
    // the target's parent and its files written there (each nested ".." one level higher); decided before
    // the damaged-name dialog, and again on the name chosen there
    if (!SalUndeleteItemNameUsableU8(filename))
    {
        SourcePath[oldlen] = 0;
        return SkipBadItemName(record, filename);
    }

    // fix name if needed
    char* name = FixDamagedName(record, filename);
    if (name == NULL)
    {
        SourcePath[oldlen] = 0; // feature 506 (on the way): the next item was shown under this folder
        return FALSE;
    }
    if (!SalUndeleteItemNameUsableU8(name))
    {
        SourcePath[oldlen] = 0;
        return SkipBadItemName(record, name);
    }

    // make target path (feature 528: of any length, on the heap)
    BOOL ret;
    struct CDirPathHolder
    {
        char* P;
        ~CDirPathHolder() { free(P); }
    } pathHolder = {AppendPathAlloc(targetPath, name, 0, &ret)};
    char* path = pathHolder.P;
    if (path == NULL)
    {
        SourcePath[oldlen] = 0;
        return ret;
    }

    // create directory
    BOOL skipped;
    FileProgress = 0;
    FileTotal = 1;
    TotalProgress++;
    UpdateProgress();
    Progress->SetDestFileName(path);
    if (SalamanderSafeFile->SafeFileCreate(path, 0, 0, 0, TRUE, hErrParent, NULL, NULL,
                                           &SilentMask, TRUE, &skipped, NULL, 0, NULL, NULL) == INVALID_HANDLE_VALUE)
    {
        SourcePath[oldlen] = 0;
        return skipped;
    }

    // create files list
    CFileList list;
    ret = TRUE;
    for (DWORD i = 0; ret && i < record->NumDirItems; i++)
        ret = list.AddFile(record->DirItems + i);

    // copy list
    CopyDepth++;
    ret = ret && CopyFileList(list, path);
    CopyDepth--;

    SourcePath[oldlen] = 0;
    return ret;
}

QWORD CPluginFSInterface::GetFileSize(FILE_RECORD_I<char>* record, BOOL* encrypted)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::GetFileSize()");
    QWORD size = 0;
    DATA_STREAM_I<char>* stream = record->Streams;
    while (stream != NULL)
    {
        size += stream->DSSize;
        stream = stream->DSNext;
    }
    if (record->Attr & FILE_ATTRIBUTE_ENCRYPTED && encrypted != NULL)
        *encrypted = TRUE;
    return size;
}

QWORD CPluginFSInterface::GetDirSize(FILE_RECORD_I<char>* record, int plus, BOOL* encrypted)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::GetDirSize(, %d)", plus);
    // feature 528: without recursion - folders can be nested as deep as the volume says
    struct CLevel
    {
        FILE_RECORD_I<char>* Dir;
        DWORD Index;
    };
    QWORD size = plus;
    int count = 0, capacity = 64;
    CLevel* levels = (CLevel*)malloc(capacity * sizeof(CLevel));
    if (levels == NULL)
        return size; // low memory: only the progress and the free space test are less exact
    levels[count].Dir = record;
    levels[count++].Index = 0;
    while (count > 0)
    {
        CLevel* l = &levels[count - 1];
        if (l->Index >= l->Dir->NumDirItems)
        {
            count--;
            continue;
        }
        FILE_RECORD_I<char>* r = l->Dir->DirItems[l->Index++].Record;
        if (!r->IsDir)
        {
            size += GetFileSize(r, encrypted) + plus; // +1 for all-zero-size situation
            continue;
        }
        size += plus;
        if (count == capacity)
        {
            CLevel* bigger = (CLevel*)realloc(levels, 2 * capacity * sizeof(CLevel));
            if (bigger == NULL)
                continue; // this folder is not counted
            levels = bigger;
            capacity *= 2;
        }
        levels[count].Dir = r;
        levels[count++].Index = 0;
    }
    free(levels);
    return size;
}

QWORD CPluginFSInterface::GetTotalProgress(int panel, BOOL focused, int plus, BOOL* encrypted)
{
    CALL_STACK_MESSAGE4("CPluginFSInterface::GetTotalProgress(%d, %d, %d)",
                        panel, focused, plus);
    const CFileData* fd;
    QWORD total = 0;
    int index = 0;
    if (encrypted != NULL)
        *encrypted = FALSE;
    while (1)
    {
        if (focused)
            fd = SalamanderGeneral->GetPanelFocusedItem(panel, NULL);
        else
            fd = SalamanderGeneral->GetPanelSelectedItem(panel, &index, NULL);
        if (fd == NULL)
            break;
        DIR_ITEM_I<char>* di = (DIR_ITEM_I<char>*)fd->PluginData; // we don't need to test snapshot state, during CPluginFSInterface::CopyOrMoveFromFS() it is valid

        if (di->Record->IsDir)
            total += GetDirSize(di->Record, plus, encrypted);
        else
            total += GetFileSize(di->Record, encrypted) + plus;

        if (focused)
            break;
    }
    return total;
}

void CPluginFSInterface::UpdateProgress()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CPluginFSInterface::UpdateProgress()");
    if (Progress == NULL)
        return;
    if (FileTotal)
        Progress->SetFileProgress((DWORD)(FileProgress * 1000 / FileTotal));
    if (GrandTotal)
        Progress->SetTotalProgress((DWORD)(TotalProgress * 1000 / GrandTotal));
}

// Feature 491: the box for a named stream whose name cannot follow "<file>:" (SalUndeleteStreamNameUsableU8);
// TRUE = leave the stream out (Skip, Skip all, or Skip all chosen before in this operation), FALSE = Cancel
BOOL CPluginFSInterface::SkipBadStreamName(const char* streamName)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::SkipBadStreamName()");
    TRACE_I("Stream with an unusable name left out: " << SourcePath.Get() << ":" << streamName);
    if (SkipAllBadStreamNames)
        return TRUE;
    CSalHeapString shown; // "<file>:<stream>" - the stream name has up to 765 bytes
    const char* name = streamName;
    if (shown.Printf("%s:%s", SourcePath.Get(), streamName))
        name = shown.Text();
    char text[1024];
    switch (SalamanderGeneral->DialogError(hErrParent, BUTTONS_SKIPCANCEL, name,
                                           LoadStrU8(IDS_BADSTREAMNAME, text, sizeof(text)), NULL))
    {
    case DIALOG_SKIPALL:
        SkipAllBadStreamNames = TRUE;
        return TRUE;
    case DIALOG_SKIP:
        return TRUE;
    default:
        return FALSE;
    }
}

// Feature 506: the box for a deleted file or folder whose name is not one name (SalUndeleteItemNameUsableU8);
// 'SourcePath' holds the folder it is listed in, 'name' its name as read (or as chosen in the damaged-name
// dialog). TRUE = leave it out - a folder with everything in it - (Skip, Skip all, or Skip all chosen before
// in this operation): its share of the total progress is done; FALSE = Cancel (ends the whole restore)
BOOL CPluginFSInterface::SkipBadItemName(FILE_RECORD_I<char>* record, const char* name)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::SkipBadItemName()");
    TRACE_I("File or folder with an unusable name left out: " << SourcePath.Get() << " : " << name);
    BOOL skip = TRUE;
    if (!SkipAllBadItemNames)
    {
        CSalHeapString shown; // "<folder>\<name>" - the name has up to 765 bytes
        size_t len = strlen(SourcePath);
        const char* sep = (len > 0 && SourcePath[len - 1] != '\\') ? "\\" : "";
        const char* text = name;
        if (shown.Printf("%s%s%s", SourcePath.Get(), sep, name))
            text = shown.Text();
        char msg[1024];
        switch (SalamanderGeneral->DialogError(hErrParent, BUTTONS_SKIPCANCEL, text,
                                               LoadStrU8(IDS_BADITEMNAME, msg, sizeof(msg)), NULL))
        {
        case DIALOG_SKIPALL:
            SkipAllBadItemNames = TRUE;
            break;
        case DIALOG_SKIP:
            break;
        default:
            skip = FALSE;
        }
    }
    if (skip)
    {
        // the share GetTotalProgress counted for it ('plus' 1): a file its size + 1, a folder its tree
        TotalProgress += record->IsDir ? GetDirSize(record, 1, NULL) : GetFileSize(record, NULL) + 1;
        UpdateProgress();
    }
    return skip;
}

BOOL CPluginFSInterface::CopyFileList(CFileList& list, char* targetPath, BOOL* listFailed)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::CopyFileList( , %s)", targetPath);

    if (listFailed != NULL)
        *listFailed = FALSE;
    if (!list.RenameDuplicateFiles())
    {
        if (listFailed != NULL)
            *listFailed = TRUE; // low memory: nothing was restored from this list
        return FALSE;
    }

    int incompleteFileAnswer = -1;
    BOOL ret = TRUE;
    int i;
    for (i = 0; ret && i < list.Count; i++)
    {
        FL_ITEM* item = list[i];
        if (item->Record->IsDir)
            ret = CopyDir(item->Record, item->Name, targetPath);
        else
            ret = CopyRecordToFile(item->Record, item->Name, targetPath, FALSE, &incompleteFileAnswer);
    }

    // feature 506: FALSE (Cancel, or an error that ends the operation) reaches the caller - it was TRUE
    // always, so a Cancel answered inside a folder ended only that folder's list and the restore went on
    // with the parent's next items; the top level (CopyOrMoveFromFS) keeps its old handling
    return ret;
}

void UndeleteGetResolvedRootPath(const char* path, char* resolvedPath)
{
    // feature 115: bounded - 'resolvedPath' is MAX_PATH bytes and 'path' can be longer (the
    // target of a copy from the file system is up to 2 * MAX_PATH bytes, the disk-cache copy of a
    // viewed file has the file's name of up to 765 bytes): the unbounded strcpy overran the stack.
    // Only the root is wanted; the core's resolvers read at most MAX_PATH bytes of a path anyway.
    lstrcpyn(resolvedPath, path, MAX_PATH);
    SalamanderGeneral->ResolveSubsts(resolvedPath);
    char rootPath[MAX_PATH];
    SalamanderGeneral->GetRootPath(rootPath, resolvedPath);
    if (!SalamanderGeneral->IsUNCPath(rootPath) && OS<char>::OS_GetVolumeType(rootPath) == VT_DRIVE_FIXED) // reparse points exist only on fixed drives (feature 114: W layer)
    {
        BOOL cutPathIsPossible = TRUE;
        SalamanderGeneral->ResolveLocalPathWithReparsePoints(resolvedPath, path, &cutPathIsPossible, NULL, NULL, NULL, NULL, NULL);
        // we need root for GetVolumeInformation
        if (cutPathIsPossible)
        {
            SalamanderGeneral->GetRootPath(rootPath, resolvedPath);
            strcpy(resolvedPath, rootPath);
        }
    }
    else
    {
        strcpy(resolvedPath, rootPath);
    }
    SalamanderGeneral->SalPathAddBackslash(resolvedPath, MAX_PATH);
}

BOOL CPluginFSInterface::PrepareRawAPI(char* targetPath, BOOL allowBackup)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::PrepareRawAPI()");

    char resolvedPath[MAX_PATH];
    UndeleteGetResolvedRootPath(targetPath, resolvedPath);

    DWORD flags;
    // feature 114: the W layer - resolvedPath is UTF-8 (a share named outside ASCII failed and
    // the encrypted files were copied as backups although the target supports EFS)
    if (!OS<char>::OS_GetVolumeInfo(resolvedPath, NULL, 0, NULL, NULL, &flags, NULL, 0) ||
        !(flags & FILE_SUPPORTS_ENCRYPTION))
    {
        if (allowBackup)
        {
            // info we are going to copy backups
            if (!ConfigDontShowEncryptedWarning)
            {
                MSGBOXEX_PARAMS mbep;
                memset(&mbep, 0, sizeof(mbep));
                mbep.HParent = SalamanderGeneral->GetMsgBoxParent();
                mbep.Text = String<char>::LoadStr(IDS_ENCRYPTEDWARNING);
                mbep.Caption = String<char>::LoadStr(IDS_UNDELETE);
                mbep.Flags = MSGBOXEX_OKCANCEL | MB_ICONWARNING;
                mbep.HIcon = NULL;
                mbep.HelpCallback = NULL;
                mbep.CheckBoxText = String<char>::LoadStr(IDS_DONTSHOWAGAIN);
                mbep.CheckBoxValue = &ConfigDontShowEncryptedWarning;
                mbep.AliasBtnNames = NULL;
                if (SalamanderGeneral->SalMessageBoxEx(&mbep) == DIALOG_CANCEL)
                {
                    return FALSE;
                }
            }
            BackupEncryptedFiles = TRUE;
        }
        else
        {
            String<char>::Error(IDS_UNDELETE, IDS_CANNOTVIEW);
            return FALSE;
        }
    }
    else
    {
        BackupEncryptedFiles = FALSE;
    }
    return TRUE;
}

BOOL WINAPI
CPluginFSInterface::CopyOrMoveFromFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                     int panel, int selectedFiles, int selectedDirs,
                                     char* targetPath, BOOL& operationMask,
                                     BOOL& cancelOrHandlePath, HWND dropTarget)
{
    return CopyOrMoveFromFSEx(copy, mode, fsName, parent, panel, selectedFiles, selectedDirs, targetPath,
                              2 * MAX_PATH, operationMask, cancelOrHandlePath, dropTarget);
}

BOOL WINAPI
CPluginFSInterface::CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                       int panel, int selectedFiles, int selectedDirs,
                                       char* targetPath, int targetPathSize, BOOL& operationMask,
                                       BOOL& cancelOrHandlePath, HWND dropTarget)
{
    CALL_STACK_MESSAGE9("CPluginFSInterface::CopyOrMoveFromFS(%d, %d, %s, , %d, "
                        "%d, %d, , %d, %d, )",
                        copy, mode, fsName, panel,
                        selectedFiles, selectedDirs, operationMask,
                        cancelOrHandlePath);

    // let Salamander do entering path and handling path errors
    if (mode == 1 || mode == 4)
        return FALSE;

    // let Salamander do test path validity
    if (mode == 2)
    {
        operationMask = FALSE;
        cancelOrHandlePath = TRUE;
        return FALSE;
    }

    // drag & drop
    if (mode == 5)
    {
        if (targetPath[0] != 0 && targetPath[1] == ':' ||   // disk path (C:\path)
            targetPath[0] == '\\' && targetPath[1] == '\\') // UNC path (\\server\share\path)
        {                                                   // append backslash to ensure it is path (in 'mode'==5 it is always path)
            SalamanderGeneral->SalPathAddBackslash(targetPath, targetPathSize);
        }

        BOOL ok = TRUE;
        int type;
        char* secondPart;
        BOOL isDir;
        if (SalamanderGeneral->SalParsePath(parent, targetPath, type, isDir, secondPart,
                                            String<char>::LoadStr(IDS_ERROR), NULL, FALSE,
                                            NULL, NULL, NULL, targetPathSize))
        {
            if (type != PATH_TYPE_WINDOWS)
            {
                SalamanderGeneral->SalMessageBox(parent, String<char>::LoadStr(IDS_BADPATH),
                                                 String<char>::LoadStr(IDS_ERROR), MB_OK | MB_ICONEXCLAMATION);
                ok = FALSE;
            }
        }
        if (!ok)
        {
            cancelOrHandlePath = TRUE;
            return TRUE;
        }
    }

    // init
    BOOL ret = TRUE;
    const CFileData* fd;
    BOOL focused = (selectedFiles == 0 && selectedDirs == 0);
    int index = 0;
    BOOL encrypted;
    SkipAllLongPaths = FALSE;
    SkipAllBadStreamNames = FALSE; // feature 491
    SkipAllBadItemNames = FALSE;   // feature 506
    SilentMask = 0;
    strcpy(SourcePath, Path);
    CopyDepth = 0;
    AllSubstPrefix[0] = 0;

    // fixme: test if Volume is open and valid?

    // don't undelete to the same volume
    if (!ConfigDontShowSamePartitionWarning && !Volume.IsImage && UndPathsMayShareVolume(targetPath, Root))
    {
        MSGBOXEX_PARAMS mbep;
        memset(&mbep, 0, sizeof(mbep));
        mbep.HParent = parent;
        mbep.Text = String<char>::LoadStr(IDS_SAMEPARTITION);
        mbep.Caption = String<char>::LoadStr(IDS_UNDELETE);
        mbep.Flags = MSGBOXEX_OKCANCEL | MB_ICONWARNING | MSGBOXEX_DEFBUTTON2;
        mbep.HIcon = NULL;
        mbep.HelpCallback = NULL;
        mbep.CheckBoxText = String<char>::LoadStr(IDS_DONTSHOWAGAIN);
        mbep.CheckBoxValue = &ConfigDontShowSamePartitionWarning;
        mbep.AliasBtnNames = NULL;
        if (SalamanderGeneral->SalMessageBoxEx(&mbep) == DIALOG_CANCEL)
        {
            cancelOrHandlePath = TRUE;
            return TRUE;
        }
    }

    // test free space
    if (!SalamanderGeneral->TestFreeSpace(parent, targetPath,
                                          CQuadWord().SetUI64(GetTotalProgress(panel, focused, 0, &encrypted)),
                                          String<char>::LoadStr(IDS_UNDELETE)))
    {
        cancelOrHandlePath = TRUE;
        return TRUE;
    }

    // prepare for encrypted files recovery
    if (encrypted)
    {
        if (!PrepareRawAPI(targetPath, TRUE))
        {
            cancelOrHandlePath = TRUE;
            return TRUE;
        }
    }

    // open progress
    HWND mainwnd = SalamanderGeneral->GetMainWindowHWND();
    CCopyProgressDlg dlg(mainwnd, ooStatic);
    if (dlg.Create() == NULL)
        return String<char>::SysError(IDS_UNDELETE, IDS_ERROROPENINGPROGRESS);
    EnableWindow(mainwnd, FALSE);
    HProgressDlg = dlg.HWindow; // redirect message box parent
    SetForegroundWindow(dlg.HWindow);
    hErrParent = dlg.HWindow;
    Progress = &dlg;
    TotalProgress = FileProgress = 0;
    GrandTotal = GetTotalProgress(panel, focused, 1, NULL);

    // prepare list of files
    CFileList list;
    while (ret)
    {
        if (focused)
            fd = SalamanderGeneral->GetPanelFocusedItem(panel, NULL);
        else
            fd = SalamanderGeneral->GetPanelSelectedItem(panel, &index, NULL);
        if (fd == NULL)
            break;
        ret = list.AddFile((DIR_ITEM_I<char>*)fd->PluginData); // we don't need to test snapshot state, during CPluginFSInterface::CopyOrMoveFromFS() it is valid
        if (focused)
            break;
    }

    // copy stream (feature 506: CopyFileList now reports a Cancel; here a Cancel is not a failure, as before -
    // what was restored before the Cancel is announced to the target's panel; only a list that could not be
    // prepared (low memory) fails the operation, as it did before)
    if (ret)
    {
        BOOL listFailed = FALSE;
        CopyFileList(list, targetPath, &listFailed);
        if (listFailed)
            ret = FALSE;
    }

    // close progress
    EnableWindow(mainwnd, TRUE);
    HProgressDlg = NULL;
    DestroyWindow(dlg.HWindow);

    // report changes on target path
    if (ret)
        SalamanderGeneral->PostChangeOnPathNotification(targetPath, FALSE);

    if (!ret)
        cancelOrHandlePath = TRUE;
    return TRUE;
}

// ****************************************************************************
//
//  ViewFile
//

BOOL CPluginFSInterface::GetTempDirOutsideRoot(HWND parent, char* buffer, char** ret)
{
    char* tempdir = NULL; // return NULL for system TEMP
    // system TEMP may hold Unicode (user profile); keep it as UTF-8 (interface 104)
    char path[3 * MAX_PATH];
    WCHAR pathW[MAX_PATH];
    GetTempPathW(MAX_PATH, pathW); // get system TEMP
    if (SplWToU8(pathW, path, sizeof(path)) <= 0)
        path[0] = 0;
    if (!Volume.IsImage && UndPathsMayShareVolume(Root, path))
    {
        while (ConfigTempPath[0] == 0 || UndPathsMayShareVolume(Root, ConfigTempPath))
        {
            char text[1024]; // feature 114: was 200 bytes - the Ukrainian text is 226 (an overrun)
            _snprintf_s(text, _TRUNCATE, String<char>::LoadStr(IDS_TEMPDIR), path[0], path[0]);
            // feature 104: the Unicode folder picker, the folder as UTF-8 - the plug-in service
            // GetTargetDirectory returns it in the code page (best fit, a frozen contract), and
            // ConfigTempPath is used as a UTF-8 path: a folder outside ASCII failed, a look-alike
            // existing folder received the temporary copies
            if (!SplBrowseForFolderU8(parent, parent, String<char>::LoadStr(IDS_VIEW),
                                      text, ConfigTempPath, MAX_PATH, FALSE, NULL))
            {
                return FALSE;
            }
        }
        tempdir = ConfigTempPath;
    }
    *ret = tempdir;
    return TRUE;
}

void WINAPI
CPluginFSInterface::ViewFile(const char* fsName, HWND parent,
                             CSalamanderForViewFileOnFSAbstract* salamander,
                             CFileData& file)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::ViewFile(%s, , , )", fsName);

    // chose different TEMP dir when we have opened same volume as volume where disk-cache is
    char buff[MAX_PATH];
    char* tempdir;
    if (!GetTempDirOutsideRoot(parent, buff, &tempdir))
        return;

    // prepare unique file name for disk-cache (standard Salamander path format)
    // feature 163: built whole - the name was appended at an offset that ignored the pointer prefix
    // and with a MAX_PATH bound, so a long folder's name was dropped from the key (the pointer kept
    // it unique); the strcat calls had no bound at all. On the heap: a FAT long name holds up to
    // 819 UTF-16 units (feature 114) - the disk cache refuses a key it cannot take, with its message
    CSalHeapString uniqueFileName;
    if (!uniqueFileName.Printf("%IX:%s:%s%s%s", (UINT_PTR)file.PluginData, fsName, Path.Get(),
                               (Path[0] != 0 && Path[strlen(Path) - 1] != '\\') ? "\\" : "", file.Name))
    {
        TRACE_E("CPluginFSInterface::ViewFile(): low memory for the disk-cache key");
        return;
    }
    // name on disk are case-insensitive, disk-cache is case-sensitive, we will convert
    // to lowercase so disk-cache will behave as case-insensitive
    SalamanderGeneral->ToLowerCase(uniqueFileName.Get());

    // get name of file copy in disk-cache
    BOOL fileExists;
    const char* tmpFileName = salamander->AllocFileNameInCache(parent, uniqueFileName.Text(), file.Name, tempdir, fileExists);
    if (tmpFileName == NULL)
        return; // fatal error

    // find out if we need prepare file copy for disk-cache (download)
    BOOL newFileOK = FALSE;
    CQuadWord newFileSize(0, 0);
    if (!fileExists) // we need it
    {
        Progress = NULL;
        SilentMask = SILENT_OVERWRITE_FILE_EXIST | SILENT_OVERWRITE_FILE_SYSHID;
        SkipAllBadStreamNames = FALSE; // feature 491
        hErrParent = parent;

        DIR_ITEM_I<char>* di = (DIR_ITEM_I<char>*)file.PluginData; // we don't need to test snapshot state, during CPluginFSInterface::CopyOrMoveFromFS() it is valid
        BOOL encrypted = (di->Record->Attr & FILE_ATTRIBUTE_ENCRYPTED) ? TRUE : FALSE;

        if (encrypted)
        {
            if (!PrepareRawAPI((char*)tmpFileName, FALSE))
                return;
        }

        SalamanderGeneral->CreateSafeWaitWindow(String<char>::LoadStr(IDS_WAIT), String<char>::LoadStr(IDS_UNDELETE),
                                                1500, TRUE, NULL);
        int incompleteFileAnswer = -1;
        newFileOK = CopyRecordToFile(di->Record, file.Name, (char*)tmpFileName, TRUE, &incompleteFileAnswer);
        SalamanderGeneral->DestroySafeWaitWindow();

        if (newFileOK)
        {
            // disk-cache file lives on the local disk: W file API (interface 104)
            WCHAR* tmpFileNameW = SplU8ToWExtAlloc(tmpFileName);
            HANDLE hFile = tmpFileNameW == NULL ? INVALID_HANDLE_VALUE : HANDLES_Q(CreateFileW(tmpFileNameW, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                                                                              NULL, OPEN_EXISTING, 0, NULL));
            free(tmpFileNameW);
            if (hFile != INVALID_HANDLE_VALUE)
            { // ignore error, file size doesn't matter so much
                DWORD err;
                SalamanderGeneral->SalGetFileSize(hFile, newFileSize, err); // ignore errors
                HANDLES(CloseHandle(hFile));
            }
        }
    }

    // open viewer
    HANDLE fileLock;
    BOOL fileLockOwner;
    if (!fileExists && !newFileOK || // open viewer only when file copy is OK
        !salamander->OpenViewer(parent, tmpFileName, &fileLock, &fileLockOwner))
    { // clear "lock" on error
        fileLock = NULL;
        fileLockOwner = FALSE;
    }

    // we must call FreeFileNameInCache in pair to AllocFileNameInCache  (connect viewer and disk-cache)
    salamander->FreeFileNameInCache(uniqueFileName.Text(), fileExists, newFileOK,
                                    newFileSize, fileLock, fileLockOwner, FALSE);
}

// ****************************************************************************
//
//  ContextMenu
//

void CPluginFSInterface::ContextMenu(const char* fsName, HWND parent, int menuX, int menuY, int type,
                                     int panel, int selectedFiles, int selectedDirs)
{
    if (type != fscmItemsInPanel)
        return;

    BOOL focusIsDir;
    const CFileData* fd = SalamanderGeneral->GetPanelFocusedItem(panel, &focusIsDir);
    DIR_ITEM_I<char>* di = (DIR_ITEM_I<char>*)fd->PluginData;

    // create the menu
    CGUIMenuPopupAbstract* ctxMenu = SalamanderGUI->CreateMenuPopup();
    if (ctxMenu == NULL)
        return;

    // insert Salamander commands
    char cmdName[SAL_SHORTTEXT_U8]; // feature 527: UTF-8
    int salIndex = 0;
    int index = 0;
    int salCmd;
    BOOL enabled;
    int type2;
    int lastType = sctyUnknown;
    while (SalamanderGeneral->EnumSalamanderCommandsU8(&salIndex, &salCmd, cmdName, _countof(cmdName), &enabled, &type2))
    {
        if (!enabled || salCmd == SALCMD_OPEN || salCmd == SALCMD_REFRESH || salCmd == SALCMD_DISCONNECT)
            continue;

        MENU_ITEM_INFO mi;
        mi.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STRING;
        mi.Type = MENU_TYPE_STRING;
        mi.ID = salCmd + CMD_SALCMD_OFFSET;
        mi.String = cmdName;
        ctxMenu->InsertItem(index++, TRUE, &mi);
    }
#if defined(_DEBUG) && _WIN32_WINNT >= 0x0501
    MENU_ITEM_INFO mi;
    MENU_ITEM_INFO mis;
    mis.Mask = MENU_MASK_TYPE;
    mis.Type = MENU_TYPE_SEPARATOR;
    mis.String = NULL;
    if (index > 0)
        ctxMenu->InsertItem(index++, TRUE, &mis);
    mi.Mask = MENU_MASK_TYPE | MENU_MASK_STATE | MENU_MASK_ID | MENU_MASK_STRING;
    mi.Type = MENU_TYPE_STRING;
    mi.State = 0;
    char strbuff[300];
    mi.String = strbuff;
    if (!focusIsDir)
    {
        mi.ID = CMD_VIEWINFO;
        strcpy(strbuff, "DBG View Underlying File System Data");
        ctxMenu->InsertItem(index++, TRUE, &mi);
        mi.ID = CMD_FRAGMENTFILE;
        strcpy(strbuff, "DBG Fragment File");
        ctxMenu->InsertItem(index++, TRUE, &mi);
        mi.ID = CMD_SETVALIDDATAFILE;
        strcpy(strbuff, "DBG Zero End of File with SetFileValidData");
        ctxMenu->InsertItem(index++, TRUE, &mi);
        mi.ID = CMD_SETSPARSEFILE;
        strcpy(strbuff, "DBG Zero Middle of File with FSCTL_SET_ZERO_DATA");
        ctxMenu->InsertItem(index++, TRUE, &mi);
        // ----
        ctxMenu->InsertItem(index++, TRUE, &mis);
    }
    mi.ID = CMD_DUMPFILES;
    strcpy(strbuff, "DBG Dump Specified Files");
    ctxMenu->InsertItem(index++, TRUE, &mi);
    mi.ID = CMD_COMPAREFILES;
    strcpy(strbuff, "DBG Test Undelete on All Existing Files");
    ctxMenu->InsertItem(index++, TRUE, &mi);
#endif //_DEBUG

    DWORD cmd = ctxMenu->Track(MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON | MENU_TRACK_NONOTIFY,
                               menuX, menuY, parent, NULL);
    SalamanderGUI->DestroyMenuPopup(ctxMenu);
    if (cmd >= CMD_SALCMD_OFFSET)
        SalamanderGeneral->PostSalamanderCommand(cmd - CMD_SALCMD_OFFSET);

#if defined(_DEBUG) && _WIN32_WINNT >= 0x0501
    if (cmd == CMD_VIEWINFO || cmd == CMD_DUMPFILES || cmd == CMD_COMPAREFILES)
        DumpDebugInformation(parent, di, cmd);
    if (cmd == CMD_FRAGMENTFILE || cmd == CMD_SETVALIDDATAFILE || cmd == CMD_SETSPARSEFILE)
    {
        char fullPath[2 * MAX_PATH];
        char* archiveOrFS = NULL;
        int type;
        if (SalamanderGeneral->GetPanelPath(panel, fullPath, sizeof(fullPath), &type, &archiveOrFS, NULL) && archiveOrFS != NULL)
        {
            archiveOrFS++;
            SalamanderGeneral->SalPathAppend(archiveOrFS, di->FileName->FNName, MAX_PATH);
            if (cmd == CMD_FRAGMENTFILE)
                FragmentFile(parent, di, archiveOrFS);
            if (cmd == CMD_SETVALIDDATAFILE || cmd == CMD_SETSPARSEFILE)
            {
                int confirm = SalamanderGeneral->SalMessageBox(parent, "!!!WARNING!!!\n\nPart of file will be overwritten with zeros. Do you want to continue?",
                                                               String<char>::LoadStr(IDS_QUESTION), MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2);
                if (confirm == IDYES)
                {
                    if (cmd == CMD_SETVALIDDATAFILE)
                        SetFileValidData(parent, di, archiveOrFS);
                    if (cmd == CMD_SETSPARSEFILE)
                        SetFileSparse(parent, di, archiveOrFS);
                }
            }
        }
    }
#endif // _DEBUG
}

#if defined(_DEBUG) && _WIN32_WINNT >= 0x0501
void DumpExistingFileLayout(FILE* file, const char* fileName, CVolume<char>* volume)
{
    // fileName is UTF-8 (plugin interface 104): open the local file on the W layer
    WCHAR* fileNameW = SplU8ToWExtAlloc(fileName);
    HANDLE hFile = fileNameW == NULL ? INVALID_HANDLE_VALUE : HANDLES_Q(CreateFileW(fileNameW, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL));
    free(fileNameW);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        return;
    }

    DWORD hiSize = 0;
    DWORD loSize = ::GetFileSize(hFile, &hiSize);
    if (loSize == INVALID_FILE_SIZE)
        TRACE_E("GetFileSize() failed on " << fileName);
    LONGLONG fileSize = MAKEQWORD(loSize, hiSize);

    fprintf(file, "\n");
    fprintf(file, "Query existing file %s\n", fileName);
    fprintf(file, "FSCTL_GET_RETRIEVAL_POINTERS\n");
    if (volume->Type == vtFAT || volume->Type == vtExFAT)
        fprintf(file, "NOTE: LCNs on FAT and exFAT are zero based in this listing\n");
    fprintf(file, "LCN,LENGTH,SEEK\n");

    STARTING_VCN_INPUT_BUFFER inBuffer = {0};
    LARGE_INTEGER rawBuffer[2 * 1024];
    RETRIEVAL_POINTERS_BUFFER* outBuffer = (RETRIEVAL_POINTERS_BUFFER*)rawBuffer;
    DWORD bytesReturned;
    QWORD seek = 0;
    while (DeviceIoControl(hFile, FSCTL_GET_RETRIEVAL_POINTERS,
                           &inBuffer, sizeof(inBuffer),
                           outBuffer, sizeof(rawBuffer),
                           &bytesReturned, NULL) ||
           GetLastError() == ERROR_MORE_DATA)
    {
        ULONG i;
        LARGE_INTEGER prevVcn = inBuffer.StartingVcn;
        for (i = 0; i < outBuffer->ExtentCount; i++)
        {
            LARGE_INTEGER lcn = outBuffer->Extents[i].Lcn;
            LARGE_INTEGER nextVcn = outBuffer->Extents[i].NextVcn;
            LONGLONG vcn = nextVcn.QuadPart - prevVcn.QuadPart;
            prevVcn = nextVcn;
            if (lcn.QuadPart == 0xFFFFFFFFFFFFFFFF)
                fprintf(file, "-1,%I64u,%I64u(0x%I64X)\n", vcn, seek, seek);
            else
                fprintf(file, "%I64u,%I64u,%I64u(0x%I64X)\n", lcn.QuadPart, vcn, seek, seek);
            seek += vcn * volume->BytesPerCluster;
        }
        inBuffer.StartingVcn = prevVcn;
    }
    DWORD err = GetLastError();

    HANDLES(CloseHandle(hFile));
}

void CPluginFSInterface::DumpDirItemInfo(FILE* file, const DIR_ITEM_I<char>* di)
{
    if (di->Record == NULL)
        return;
    DATA_STREAM_I<char>* stream = di->Record->Streams;
    while (stream != NULL)
    {
        if (stream->DSName != NULL)
            fprintf(file, "Stream: %s\n", stream->DSName);
        else
            fprintf(file, "Stream\n");
        if (stream->DSSize != stream->DSValidSize)
        {
            fprintf(file, "Stream size:     %I64u(0x%I64X)\n", stream->DSSize, stream->DSSize);
            fprintf(file, "Valid data size: %I64u(0x%I64X)\n", stream->DSValidSize, stream->DSValidSize);
        }
        if (stream->Ptrs != NULL)
        {
            fprintf(file, "LCN,LENGTH,SEEK,FLAGS\n");
            CRunsWalker<CHAR> runsWalker(stream->Ptrs);
            QWORD lcn = 0;
            QWORD seek = 0;
            CRunsWalkerQuery query;
            query.LastRun = FALSE;
            while (!query.LastRun)
            {
                QWORD lcn;
                QWORD length;
                if (runsWalker.GetNextRun(&lcn, &length, &query))
                {
                    fprintf(file, (lcn == -1) ? "-1" : "%I64u", lcn);
                    fprintf(file, ",%I64u", length);
                    fprintf(file, ",%I64u(0x%I64X)", seek, seek);
                    if (query.NewPointers)
                        fprintf(file, ",(NewPtrs DPFlags=0x%X)", query.DPFlags);
                    fprintf(file, "\n");
                    seek += length * Volume.BytesPerCluster;
                }
                else
                {
                    fprintf(file, "GetNextRun() failed\n");
                    break;
                }
            }
        }
        else
        {
            if (stream->ResidentData != NULL)
                fprintf(file, "Resident Data: %I64u\n", stream->DSSize);
        }
        stream = stream->DSNext;
    }
}

void InspectDataRuns(const DATA_POINTERS* dp, int* depth, int* sparseCnt)
{
    (*depth)++;

    const BYTE* iter = dp->Runs;
    if (iter == NULL)
        return;

    while (*iter != 0 && ((iter - dp->Runs) < (int)dp->RunsSize))
    {
        BYTE lengthBytes = ((*iter) & 0x0F);
        BYTE offsetBytes = ((*iter) & 0xF0) >> 4;
        if (offsetBytes == 0)
            (*sparseCnt)++;

        iter++;
        iter += lengthBytes;
        iter += offsetBytes;
    }

    if (dp->DPNext != NULL)
        InspectDataRuns(dp->DPNext, depth, sparseCnt);
}

void CPluginFSInterface::DumpSpecifiedFiles(FILE* file, FILE_RECORD_I<char>* dir, char* path, int pathSize)
{
    size_t pathLen = strlen(path);
    for (DWORD i = 0; i < dir->NumDirItems; i++)
    {
        FILE_RECORD_I<CHAR>* r = dir->DirItems[i].Record;
        path[pathLen] = 0;
        SalamanderGeneral->SalPathAppend(path, r->FileNames->FNName, pathSize);
        if ((r->Flags & FR_FLAGS_DELETED) != 0)
            continue;
        if (r->IsDir)
        {
            DumpSpecifiedFiles(file, r, path, pathSize);
        }
        else
        {
            //      if ((r->Attr & FILE_ATTRIBUTE_COMPRESSED) != 0) continue;
            //      if ((r->Attr & FILE_ATTRIBUTE_SPARSE_FILE) != 0) continue;
            if (r->Streams == NULL)
                continue;
            if (r->Streams->Ptrs == NULL)
                continue;
            //      if (r->Streams->Ptrs->Runs == NULL || r->Streams->Ptrs->RunsSize == 0) continue;
            //      if (r->Streams->Ptrs->DPNext == NULL) continue;
            int depth = 0;
            int sparseCnt = 0;
            InspectDataRuns(r->Streams->Ptrs, &depth, &sparseCnt);
            if (depth <= 1)
                continue;
            //      if (sparseCnt == 0) continue;
            fprintf(file, "%s\n", path);
        }
    }
    path[pathLen] = 0;
}

BOOL CPluginFSInterface::TestUndeleteOnExistingFile(FILE* file, FILE_RECORD_I<char>* record, char* path, int pathSize)
{
    BOOL ret;

    // allocate buffer
    // feature 489: at least one cluster (see the copy above)
    DWORD copyBufSize = max((DWORD)COPY_BUFFER, Volume.BytesPerCluster);
    BYTE* buffer = new BYTE[copyBufSize];
    BYTE* orgBuffer = new BYTE[copyBufSize];
    int bufclusters = copyBufSize / Volume.BytesPerCluster;

    // extract all streams
    char* pathend = path + strlen(path);
    DATA_STREAM_I<char>* stream = record->Streams;
    BOOL encrypted = (record->Attr & FILE_ATTRIBUTE_ENCRYPTED) != 0;
    ret = TRUE;
    while (stream != NULL && ret)
    {
        if (!encrypted)
        {
            // append stream names
            if (stream->DSName != NULL)
            {
                if (!SalUndeleteStreamNameUsableU8(stream->DSName)) // feature 491: never a path outside the file
                {
                    TRACE_I("Stream with an unusable name left out: " << stream->DSName);
                    stream = stream->DSNext;
                    continue;
                }
                *pathend = ':';
                lstrcpyn(pathend + 1, stream->DSName, MAX_PATH - 1);
            }
            else
                *pathend = 0;
        }
        Progress->SetSourceFileName(path);

        // path is UTF-8 (plugin interface 104): open on the W layer
        WCHAR* pathW = SplU8ToWExtAlloc(path);
        FILE* orgFile = pathW == NULL ? NULL : _wfopen(pathW, L"rb");
        free(pathW);
        if (orgFile != NULL)
        {
            // extract data
            if (encrypted) // encrypted file
            {
                TRACE_I("Ignorting encrypted file (test it using copy and compare): " << path);
                fprintf(file, "Ignorting encrypted file (test it using copy and compare): %s\n", path);
            }
            else
            {
                if (stream->DSSize != 0) // ordinary file
                {
                    CStreamReader<char> reader;
                    reader.Init(&Volume, stream); // fixme: return value
                    QWORD bytesleft = stream->DSSize;
                    QWORD clustersleft = (bytesleft - 1) / Volume.BytesPerCluster + 1;
                    BOOL exitLoop = FALSE;
                    while (!exitLoop && bytesleft > 0)
                    {
                        QWORD nc = min(clustersleft, bufclusters);
                        QWORD nb = min(bytesleft, nc * Volume.BytesPerCluster);
                        if (!(record->Attr & FILE_ATTRIBUTE_ENCRYPTED) && bytesleft < nb)
                            nb = bytesleft; // fixme

                        QWORD clustersRead; // number of read clusters
                        if (!reader.GetClusters(buffer, nc, &clustersRead))
                            TRACE_E("reader.GetClusters() failed on " << path);
                        if (fread(orgBuffer, (size_t)nb, 1, orgFile) != 1)
                            TRACE_E("fread() failed on " << path);
                        if (memcmp(buffer, orgBuffer, (size_t)nb) != 0)
                        {
                            TRACE_E("Undeleted file doesn't match original on " << path);
                            fprintf(file, "Undeleted file doesn't match original: %s\n", path);
                        }

                        if (clustersRead < nc)
                        {
                            nc = clustersRead;
                            nb = clustersRead * Volume.BytesPerCluster;
                            exitLoop = TRUE;
                        }
                        clustersleft -= nc;
                        bytesleft -= nb;
                    }
                }
            }
            fclose(orgFile);
        }
        else
        {
            TRACE_I("fopen() failed on " << path);
        }
        if (encrypted)
            break; // we don't walk through all streams for encrypted files
        stream = stream->DSNext;
    }
    delete[] buffer;
    delete[] orgBuffer;

    TotalProgress++;
    UpdateProgress();

    Progress->GetWantCancel();
    return ret;
}

void CPluginFSInterface::TestUndeleteOnExistingFiles(FILE* file, FILE_RECORD_I<char>* dir, char* path, int pathSize, DWORD* count)
{
    DWORD cnt = 0;
    size_t pathLen = strlen(path);
    for (DWORD i = 0; i < dir->NumDirItems; i++)
    {
        FILE_RECORD_I<char>* r = dir->DirItems[i].Record;
        path[pathLen] = 0;
        // ignore deleted items and metafiles
        if ((r->Flags & FR_FLAGS_DELETED) != 0)
            continue;
        if ((r->Flags & FR_FLAGS_METAFILE) != 0)
            continue;
        SalamanderGeneral->SalPathAppend(path, r->FileNames->FNName, pathSize);
        if (r->IsDir)
        {
            TestUndeleteOnExistingFiles(file, r, path, pathSize, count);
        }
        else
        {
            if (count == NULL)
                TestUndeleteOnExistingFile(file, r, path, pathSize);
            cnt++;
        }
    }
    path[pathLen] = 0;
    if (count != NULL)
        (*count) += cnt;
}

void CPluginFSInterface::DumpDebugInformation(HWND parent, const DIR_ITEM_I<char>* di, DWORD mode)
{
    // chose different TEMP dir when we have opened same volume as volume where disk-cache is
    char buff[MAX_PATH];
    char* tempdir;
    if (!GetTempDirOutsideRoot(parent, buff, &tempdir))
        return;

    DWORD error;
    char fileNameBuf[MAX_PATH + MAX_PATH]; // + for stream name
    if (SalamanderGeneral->SalGetTempFileName(tempdir, "view", fileNameBuf, TRUE, &error))
    {
        // fileNameBuf is UTF-8 (plugin interface 104): open on the W layer
        WCHAR* fileNameBufW = SplU8ToWExtAlloc(fileNameBuf);
        FILE* file = fileNameBufW == NULL ? NULL : _wfopen(fileNameBufW, L"w");
        free(fileNameBufW);
        if (file != NULL)
        {
            CSalMaxPathBuffer path; // feature 528
            if (path.Get() == NULL)
                mode = 0;
            if (mode == CMD_VIEWINFO)
            {
                DumpDirItemInfo(file, di);
                strcpy(path, Path);
                SalamanderGeneral->SalPathAppend(path, di->FileName->FNName, path.Size());
                DumpExistingFileLayout(file, path, &Volume);
            }

            if (mode == CMD_DUMPFILES)
            {
                fprintf(file, "Existing files, see DumpSpecifiedFiles() for filter\n");
                strcpy(path, Root);
                DumpSpecifiedFiles(file, Snapshot->Root, path, path.Size());
            }

            if (mode == CMD_COMPAREFILES)
            {
                fprintf(file, "Test Undelete on Existing files\n");
                strcpy(path, Root);
                DWORD totalCount = 0;
                TestUndeleteOnExistingFiles(file, Snapshot->Root, path, path.Size(), &totalCount);

                // open progress
                HWND mainwnd = SalamanderGeneral->GetMainWindowHWND();
                CCopyProgressDlg dlg(mainwnd, ooStatic);
                dlg.Create();
                EnableWindow(mainwnd, FALSE);
                HProgressDlg = dlg.HWindow; // redirect message box parent
                SetForegroundWindow(dlg.HWindow);
                hErrParent = dlg.HWindow;
                Progress = &dlg;
                TotalProgress = FileProgress = 0;
                GrandTotal = totalCount;

                TestUndeleteOnExistingFiles(file, Snapshot->Root, path, path.Size(), NULL);

                // close progress
                EnableWindow(mainwnd, TRUE);
                HProgressDlg = NULL;
                DestroyWindow(dlg.HWindow);
            }

            fprintf(file, "\nDone\n");
            fclose(file);

            CSalamanderPluginInternalViewerData viewerData;
            viewerData.Size = sizeof(viewerData);
            viewerData.FileName = fileNameBuf;
            viewerData.Mode = 0; // text mode
            viewerData.Caption = "Output";
            viewerData.WholeCaption = FALSE;
            int err;
            BOOL ok = SalamanderGeneral->ViewFileInPluginViewer(NULL, &viewerData, TRUE, tempdir, "test.txt", err);
        }
        else
        {
            TRACE_E("ViewUnderlyingFileSystemData() Creating temp file failed.");
        }
    }
}

void CPluginFSInterface::FragmentFile(HWND parent, const DIR_ITEM_I<char>* di, const char* fullPath)
{
    HANDLE hVolume = NULL;
    HANDLE hFile = NULL;
    // get volume GUID
    char sourcePanelGUIDPath[MAX_PATH];
    sourcePanelGUIDPath[0] = 0;
    if (!SalamanderGeneral->GetResolvedPathMountPointAndGUID(Root, NULL, sourcePanelGUIDPath))
    {
        TRACE_E("GetResolvedPathMountPointAndGUID() failed on " << Root.Get());
        return;
    }
    SalamanderGeneral->SalPathRemoveBackslash(sourcePanelGUIDPath);

    // open volume
    // sourcePanelGUIDPath is a UTF-8 "\\?\Volume{GUID}" device path (plugin
    // interface 104): open the volume on the W layer (plain convert, keep "\\?\")
    WCHAR* volumeGuidW = SplU8ToWAlloc(sourcePanelGUIDPath);
    // plain path: a volume GUID path, a device
    hVolume = volumeGuidW == NULL ? INVALID_HANDLE_VALUE : CreateFileW(volumeGuidW, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    free(volumeGuidW);
    if (hVolume == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        TRACE_E("Cannot open volume " << Root.Get());
        return;
    }

// get volume bitmap
#define BITMAP_BUFFER_SIZE 1024
    BYTE buffer[BITMAP_BUFFER_SIZE];
    VOLUME_BITMAP_BUFFER* bitmap = (VOLUME_BITMAP_BUFFER*)buffer;
    STARTING_LCN_INPUT_BUFFER startingLcn = {0};
    DWORD bytesReturned;
    BOOL ret;

    LONGLONG freeLCN = -1;
    // get bitmap size
    ret = DeviceIoControl(hVolume, FSCTL_GET_VOLUME_BITMAP,
                          &startingLcn, sizeof(STARTING_LCN_INPUT_BUFFER),
                          bitmap, sizeof(VOLUME_BITMAP_BUFFER),
                          &bytesReturned, NULL);
    DWORD err = GetLastError();
    if (err != ERROR_MORE_DATA)
    {
        TRACE_E("FSCTL_GET_VOLUME_BITMAP failed: " << err);
        goto exit;
    }

    // read end of bitmap
    startingLcn.StartingLcn.QuadPart = bitmap->BitmapSize.QuadPart - (BITMAP_BUFFER_SIZE - sizeof(VOLUME_BITMAP_BUFFER)) * 8;
    ret = DeviceIoControl(hVolume, FSCTL_GET_VOLUME_BITMAP,
                          &startingLcn, sizeof(STARTING_LCN_INPUT_BUFFER),
                          bitmap, BITMAP_BUFFER_SIZE,
                          &bytesReturned, NULL);
    if (!ret)
    {
        err = GetLastError();
        TRACE_E("FSCTL_GET_VOLUME_BITMAP failed: " << err);
        goto exit;
    }

    // find free cluster, use returned re-alligned starting LCN
    for (int i = 0; freeLCN == -1 && i < BITMAP_BUFFER_SIZE - sizeof(VOLUME_BITMAP_BUFFER) - 32; i++)
    {
        if (bitmap->Buffer[i] != 0xFF)
        {
            BYTE b = bitmap->Buffer[i];
            for (int j = 0; freeLCN == -1 && j < 8; j++)
            {
                if ((b & (0x01 << j)) == 0)
                {
                    freeLCN = bitmap->StartingLcn.QuadPart + j;
                }
            }
        }
    }
    if (freeLCN == -1)
    {
        TRACE_E("End of volume is FULL, try to enlarge BITMAP_BUFFER_SIZE const!");
        goto exit;
    }

    // fragment required file: move first cluster of file to freeLCN cluster

    // open volume; fullPath is UTF-8 (plugin interface 104). The wide buffer is
    // scoped so it does not cross the goto into 'exit'.
    {
        WCHAR* fullPathW = SplU8ToWExtAlloc(fullPath);
        hFile = fullPathW == NULL ? NULL : CreateFileW(fullPathW, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        free(fullPathW);
    }
    if (hFile == NULL)
    {
        TRACE_E("Cannot open file " << hFile);
        goto exit;
    }

    MOVE_FILE_DATA move;
    move.StartingVcn.QuadPart = 0;
    move.StartingLcn.QuadPart = freeLCN;
    move.ClusterCount = 1;
    move.FileHandle = hFile;
    ret = DeviceIoControl(hVolume, FSCTL_MOVE_FILE,
                          &move, sizeof(move),
                          NULL, 0,
                          &bytesReturned, NULL);
    if (!ret)
    {
        err = GetLastError();
        TRACE_E("FSCTL_MOVE_FILE failed: " << err);
        goto exit;
    }

    TRACE_I("SUCCESS, file was fragmented: " << fullPath);

exit:
    if (hFile != NULL)
        CloseHandle(hFile);
    if (hVolume != NULL)
        CloseHandle(hVolume);
}

BOOL EnablePrivileges()
{
    HANDLE token;
    struct
    {
        DWORD count;
        LUID_AND_ATTRIBUTES privilege[1];
    } token_privileges;
    token_privileges.count = 1;
    token_privileges.privilege[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (!LookupPrivilegeValue(0, SE_MANAGE_VOLUME_NAME, &token_privileges.privilege[0].Luid))
        return FALSE;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES, &token))
        return FALSE;
    if (!AdjustTokenPrivileges(token, 0, (PTOKEN_PRIVILEGES)&token_privileges, 0, 0, 0))
        return FALSE;
    DWORD err = GetLastError();
    if (err != ERROR_SUCCESS)
        return FALSE;
    return TRUE;
}

void CPluginFSInterface::SetFileValidData(HWND parent, const DIR_ITEM_I<char>* di, const char* fullPath)
{
    // enable SE_MANAGE_VOLUME_NAME privilege for SetFileValidData()
    if (!EnablePrivileges())
        TRACE_E("EnablePrivileges() failed");

    bool ret = false;
    DWORD enlarge = 100000;
    LONGLONG size{};
    DWORD loSize{};

    // fullPath is UTF-8 (plugin interface 104): open on the W layer
    WCHAR* fullPathW = SplU8ToWExtAlloc(fullPath);
    HANDLE hFile = fullPathW == NULL ? NULL : CreateFileW(fullPathW, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    free(fullPathW);
    if (hFile == NULL)
    {
        TRACE_E("CreateFile() failed on " << fullPath);
        goto exit;
    }
    DWORD hiSize;
    loSize = ::GetFileSize(hFile, &hiSize);
    if (loSize == INVALID_FILE_SIZE)
    {
        TRACE_E("GetFileSize() failed on " << fullPath);
        goto exit;
    }
    size = MAKEQWORD(loSize, hiSize);
    if (size < 2)
    {
        TRACE_E("File is too small for SetFileValidData() test " << fullPath);
        goto exit;
    }

    LARGE_INTEGER offset;
    offset.QuadPart = enlarge;
    if (!SetFilePointerEx(hFile, offset, NULL, FILE_END))
    {
        TRACE_E("SetFilePointerEx() failed " << fullPath);
        goto exit;
    }

    if (!SetEndOfFile(hFile))
    {
        TRACE_E("SetEndOfFile() failed " << fullPath);
        goto exit;
    }

    ret = ::SetFileValidData(hFile, size + enlarge - enlarge / 2);
    if (!ret)
    {
        DWORD err = GetLastError();
        TRACE_E("SetFileValidData() failed on " << fullPath << " err=" << err);
        goto exit;
    }

exit:
    if (hFile != NULL)
        CloseHandle(hFile);
}

void CPluginFSInterface::SetFileSparse(HWND parent, const DIR_ITEM_I<char>* di, const char* fullPath)
{
    // fullPath is UTF-8 (plugin interface 104): open on the W layer
    WCHAR* fullPathW = SplU8ToWExtAlloc(fullPath);
    HANDLE hFile = fullPathW == NULL ? NULL : CreateFileW(fullPathW, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    free(fullPathW);
    DWORD hiSize{};
    DWORD loSize{};
    LONGLONG size{};
    BOOL ret = false;
    if (hFile == NULL)
    {
        TRACE_E("CreateFile() failed on " << fullPath);
        goto exit;
    }

    DWORD bytes;
    ret = DeviceIoControl(hFile, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &bytes, NULL);
    if (!ret)
    {
        DWORD err = GetLastError();
        TRACE_E("FSCTL_SET_SPARSE failed: " << err);
        goto exit;
    }

    loSize = ::GetFileSize(hFile, &hiSize);
    if (loSize == INVALID_FILE_SIZE)
    {
        TRACE_E("GetFileSize() failed on " << fullPath);
        goto exit;
    }
    size = MAKEQWORD(loSize, hiSize);
    if (size < 70000)
    {
        TRACE_E("File is too small for sparse test " << fullPath);
        goto exit;
    }

    FILE_ZERO_DATA_INFORMATION FileZeroData;
    FileZeroData.FileOffset.QuadPart = 20000;
    FileZeroData.BeyondFinalZero.QuadPart = 50000;
    ret = DeviceIoControl(hFile, FSCTL_SET_ZERO_DATA,
                          &FileZeroData, sizeof(FILE_ZERO_DATA_INFORMATION),
                          NULL, 0, &bytes, NULL);
    if (!ret)
    {
        DWORD err = GetLastError();
        TRACE_E("FSCTL_SET_ZERO_DATA failed: " << err);
        goto exit;
    }

exit:
    if (hFile != NULL)
        CloseHandle(hFile);
}

#endif // _DEBUG

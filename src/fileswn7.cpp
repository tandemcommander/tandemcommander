// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "salheapstr.h"       // feature 097
#include "salunpackdefault.h" // feature 315
#include "salpackname.h"      // feature 317

#include "cfgdlg.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "dialogs.h"
#include "zip.h"
#include "pack.h"
#include "arcmark.h" // feature 558

BOOL PackErrorHandler(HWND parent, const WORD err, ...); // salamdr1.cpp (feature 176)

//
// ****************************************************************************
// CFilesWindow
//

CPanelTmpEnumData::CPanelTmpEnumData()
{
    Indexes = NULL;
    CurrentIndex = 0;
    IndexesCount = 0;
    ZIPPath = NULL;
    Dirs = NULL;
    Files = NULL;
    ArchiveDir = NULL;
    WorkPath = NULL;
    EnumLastDir = NULL;
    EnumLastIndex = 0;
    PathLimit = MAX_PATH;
    DiskDirectoryTree = NULL; // the four path buffers start empty
    FilesCountReturnedFromWP = 0;
}

CPanelTmpEnumData::~CPanelTmpEnumData()
{
    if (DiskDirectoryTree != NULL)
        delete DiskDirectoryTree;
    free(WorkPath);
}

BOOL CPanelTmpEnumData::SetWorkPath(const char* path)
{
    free(WorkPath);
    WorkPath = DupStr(path);
    if (WorkPath == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    return TRUE;
}

BOOL CPanelTmpEnumData::IsTooLong(const char* path, size_t rootLen, const char* name)
{
    size_t bytes = strlen(path) - rootLen + 1 + strlen(name);
    if (bytes >= (size_t)PathLimit)
        return TRUE;
    // Windows counts UTF-16 units; that many can only be in at least as many bytes
    return bytes > SAL_LISTING_MAX_UNITS &&
           SalUtf16UnitsU8(path + rootLen) + 1 + SalUtf16UnitsU8(name) > SAL_LISTING_MAX_UNITS;
}

void CPanelTmpEnumData::Reset()
{
    if (!IsGood())
        return; // low memory: the enumeration ends with an error
    CurrentIndex = 0;
    EnumLastDir = NULL;
    EnumLastIndex = -1;
    EnumLastPath[0] = 0;
    EnumTmpFileName[0] = 0;
    EnumLastDosPath[0] = 0;
    EnumTmpDosFileName[0] = 0;
    FilesCountReturnedFromWP = 0;
}

const char* _PanelSalEnumSelection(int enumFiles, const char** dosName, BOOL* isDir, CQuadWord* size,
                                   const CFileData** fileData, void* param, HWND parent, int* errorOccured)
{
    SLOW_CALL_STACK_MESSAGE2("_PanelSalEnumSelection(%d, , , , , , ,)", enumFiles);
    CPanelTmpEnumData* data = (CPanelTmpEnumData*)param;
    if (dosName != NULL)
        *dosName = NULL;
    if (isDir != NULL)
        *isDir = FALSE;
    if (size != NULL)
        *size = CQuadWord(0, 0);
    if (fileData != NULL)
        *fileData = NULL;

    if (enumFiles == -1)
    {
        data->Reset();
        return NULL;
    }

    if (!data->IsGood()) // feature 528
    {
        TRACE_E(LOW_MEMORY);
        if (errorOccured != NULL)
            *errorOccured = SALENUM_CANCEL;
        return NULL;
    }

    CSalHeapString errText; // feature 528: a long path is shown whole (char[1000])
    const char* curZIPPath;
    if (data->DiskDirectoryTree == NULL)
        curZIPPath = data->ZIPPath;
    else
        curZIPPath = "";

ENUM_NEXT:

    if (data->CurrentIndex >= data->IndexesCount)
        return NULL;
    if (enumFiles == 0)
    {
        int i = data->Indexes[data->CurrentIndex++];
        BOOL localIsDir = i < data->Dirs->Count;
        if (isDir != NULL)
            *isDir = localIsDir;
        CFileData* f = &(localIsDir ? data->Dirs->At(i) : data->Files->At(i - data->Dirs->Count));
        if (localIsDir)
        {
            if (size != NULL)
                *size = data->ArchiveDir->GetDirSize(data->ZIPPath, f->Name);
        }
        else
        {
            if (size != NULL)
                *size = f->Size;
            data->FilesCountReturnedFromWP++; // just in case someone changes 'enumFiles' between 0 and 3
        }
        if (fileData != NULL)
            *fileData = f;
        return f->Name;
    }
    else
    {
        if (data->EnumLastDir == NULL) // the directory needs to be "opened"
        {
            int i = data->Indexes[data->CurrentIndex];
            BOOL localIsDir = i < data->Dirs->Count;
            if (isDir != NULL)
                *isDir = localIsDir;
            CFileData* f = &(localIsDir ? data->Dirs->At(i) : data->Files->At(i - data->Dirs->Count));
            if (localIsDir)
            {
                int zipPathLen = (int)strlen(curZIPPath);
                // (in the root there is no backslash before the name)
                if (zipPathLen == 0 ? strlen(f->Name) >= (size_t)data->PathLimit : data->IsTooLong(curZIPPath, 0, f->Name))
                { // path is too long
                    if (errorOccured != NULL)
                        *errorOccured = SALENUM_ERROR;
                    errText.Printf(LoadStrU8(IDS_NAMEISTOOLONG), f->Name, curZIPPath);
                    if (parent != NULL &&
                        SalMessageBox(parent, errText.Text(), LoadStrU8(IDS_ERRORTITLE),
                                      MB_OKCANCEL | MB_ICONEXCLAMATION) == IDCANCEL)
                    {
                        if (errorOccured != NULL)
                            *errorOccured = SALENUM_CANCEL;
                        return NULL; // cancel, we are done
                    }
                    data->CurrentIndex++; // skip the directory with a long name and continue with another directory or file
                    goto ENUM_NEXT;
                }
                else
                {
                    memcpy(data->EnumLastPath, curZIPPath, zipPathLen);
                    if (zipPathLen > 0)
                        data->EnumLastPath[zipPathLen++] = '\\';
                    strcpy(data->EnumLastPath + zipPathLen, f->Name);
                    if (data->DiskDirectoryTree != NULL)
                    { // if EnumLastDosPath is used, zipPathLen will be 0
                        strcpy(data->EnumLastDosPath, (f->DosName == NULL) ? f->Name : f->DosName);
                    }
                    if (data->DiskDirectoryTree == NULL)
                        data->EnumLastDir = data->ArchiveDir;
                    else
                        data->EnumLastDir = data->DiskDirectoryTree;
                    data->EnumLastDir = data->EnumLastDir->GetSalamanderDir(data->EnumLastPath, TRUE);
                    if (data->EnumLastDir == NULL)
                        return NULL; // most likely the ".." directory, otherwise an unexpected error
                    data->EnumLastIndex = 0;
                    goto FIND_NEXT;
                }
            }
            else
            {
                if (size != NULL)
                {
                    *size = f->Size;
                    if (enumFiles == 3 && data->DiskDirectoryTree != NULL && (f->Attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
                    { // the determined size of the target file for the link must be taken from data->DiskDirectoryTree
                        CFileData const* f2 = data->DiskDirectoryTree->GetFile(data->FilesCountReturnedFromWP);
                        if (f2 != NULL && strcmp(f2->Name, f->Name) == 0) // always true
                            *size = f2->Size;
                        else
                        {
                            TRACE_E("_PanelSalEnumSelection(): unexpected situation: file \"" << f->Name << "\" not found or different in data->DiskDirectoryTree");
                        }
                    }
                }
                data->CurrentIndex++;
                if (data->DiskDirectoryTree != NULL)
                {
                    if (dosName != NULL)
                        *dosName = (f->DosName == NULL) ? f->Name : f->DosName;
                }
                if (fileData != NULL)
                    *fileData = f;
                data->FilesCountReturnedFromWP++;
                return f->Name;
            }
        }
        else
        {
            data->EnumLastIndex++; // move to the next item

        FIND_NEXT: // find the next file in the tree

            while (1)
            {
                if (data->EnumLastDir->IsDirectory(data->EnumLastIndex)) // directory -> descend
                {
                    CFileData* f = data->EnumLastDir->GetDirEx(data->EnumLastIndex);
                    BOOL tooLong1 = data->IsTooLong(data->EnumLastPath, 0, f->Name);
                    BOOL tooLong2 = data->DiskDirectoryTree != NULL &&
                                    data->IsTooLong(data->EnumLastDosPath, 0, f->DosName == NULL ? f->Name : f->DosName);
                    if (tooLong1 || tooLong2)
                    { // path is too long
                        if (errorOccured != NULL)
                            *errorOccured = SALENUM_ERROR;
                        errText.Printf(LoadStrU8(IDS_NAMEISTOOLONG),
                                    (tooLong1 || f->DosName == NULL ? f->Name : f->DosName),
                                    (tooLong1 ? data->EnumLastPath.Get() : data->EnumLastDosPath.Get()));
                        if (parent != NULL &&
                            SalMessageBox(parent, errText.Text(), LoadStrU8(IDS_ERRORTITLE),
                                          MB_OKCANCEL | MB_ICONEXCLAMATION) == IDCANCEL)
                        {
                            if (errorOccured != NULL)
                                *errorOccured = SALENUM_CANCEL;
                            return NULL; // cancel, we are done
                        }
                        data->EnumLastIndex++; // skip the directory with a long name and continue with another directory or file (or exit the directory)
                    }
                    else
                    {
                        strcat(data->EnumLastPath, "\\");
                        strcat(data->EnumLastPath, f->Name);
                        if (data->DiskDirectoryTree != NULL)
                        {
                            strcat(data->EnumLastDosPath, "\\");
                            strcat(data->EnumLastDosPath, (f->DosName == NULL) ? f->Name : f->DosName);
                        }
                        data->EnumLastDir = data->EnumLastDir->GetSalamanderDir(data->EnumLastIndex);
                        data->EnumLastIndex = 0;
                    }
                }
                else
                {
                    if (data->EnumLastDir->IsFile(data->EnumLastIndex)) // file -> found
                    {
                        if (enumFiles == 2)
                            goto ENUM_NEXT; // no files from subdirectories, subdirectories are enough

                        CFileData* f = data->EnumLastDir->GetFileEx(data->EnumLastIndex);
                        int zipPathLen = (int)strlen(curZIPPath);
                        BOOL tooLong1 = data->IsTooLong(data->EnumLastPath, zipPathLen + (zipPathLen > 0 ? 1 : 0), f->Name);
                        BOOL tooLong2 = data->DiskDirectoryTree != NULL &&
                                        data->IsTooLong(data->EnumLastDosPath, 0, f->DosName == NULL ? f->Name : f->DosName);
                        if (tooLong1 || tooLong2)
                        { // path is too long
                            if (errorOccured != NULL)
                                *errorOccured = SALENUM_ERROR;
                            errText.Printf(LoadStrU8(IDS_NAMEISTOOLONG),
                                        (tooLong1 || f->DosName == NULL ? f->Name : f->DosName),
                                        (tooLong1 ? data->EnumLastPath + zipPathLen + (zipPathLen > 0 ? 1 : 0) : data->EnumLastDosPath));
                            if (parent != NULL &&
                                SalMessageBox(parent, errText.Text(), LoadStrU8(IDS_ERRORTITLE),
                                              MB_OKCANCEL | MB_ICONEXCLAMATION) == IDCANCEL)
                            {
                                if (errorOccured != NULL)
                                    *errorOccured = SALENUM_CANCEL;
                                return NULL; // cancel, we are done
                            }
                            data->EnumLastIndex++; // skip the file with a long name and continue with the next file (or exit the directory)
                        }
                        else
                        {
                            if (isDir != NULL)
                                *isDir = FALSE;
                            if (size != NULL)
                                *size = f->Size;
                            strcpy(data->EnumTmpFileName, data->EnumLastPath + zipPathLen + (zipPathLen > 0 ? 1 : 0));
                            strcat(data->EnumTmpFileName, "\\");
                            strcat(data->EnumTmpFileName, f->Name);
                            if (data->DiskDirectoryTree != NULL)
                            {
                                strcpy(data->EnumTmpDosFileName, data->EnumLastDosPath); // if used, zipPathLen == 0
                                strcat(data->EnumTmpDosFileName, "\\");
                                strcat(data->EnumTmpDosFileName, (f->DosName == NULL) ? f->Name : f->DosName);
                                if (dosName != NULL)
                                    *dosName = data->EnumTmpDosFileName;
                            }
                            if (fileData != NULL)
                                *fileData = f;
                            return data->EnumTmpFileName;
                        }
                    }
                    else // we are at the end of a directory -> exit
                    {
                        // split the path into directory and subdirectory
                        const char* dir;
                        char* subDir = strrchr(data->EnumLastPath, '\\');
                        char* subDirDos = NULL;
                        if (data->DiskDirectoryTree != NULL)
                            subDirDos = strrchr(data->EnumLastDosPath, '\\');
                        if (subDir != NULL)
                        {
                            dir = data->EnumLastPath;
                            *subDir++ = 0;
                            if (data->DiskDirectoryTree != NULL)
                                *subDirDos++ = 0;
                        }
                        else // we have definitely exited the tree
                        {
                            dir = "";
                            subDir = data->EnumLastPath;
                            if (data->DiskDirectoryTree != NULL)
                                subDirDos = data->EnumLastDosPath;
                        }
                        // check whether we have already exited the tree
                        if (strlen(dir) == strlen(curZIPPath))
                        {
                            if (fileData != NULL) // find CFileData for the subdirectory that we are exiting
                            {
                                int i = data->Indexes[data->CurrentIndex];
                                if (i < data->Dirs->Count)
                                    *fileData = &data->Dirs->At(i);
                                else
                                    TRACE_E("Unexpected situation in _PanelSalEnumSelection.");
                            }

                            data->CurrentIndex++; // we have already processed this directory
                            data->EnumLastDir = NULL;
                            data->EnumLastIndex = -1;

                            if (isDir != NULL)
                                *isDir = TRUE;
                            if (size != NULL)
                                *size = CQuadWord(0, 0);
                            if (data->DiskDirectoryTree != NULL)
                            {
                                if (dosName != NULL)
                                    *dosName = subDirDos;
                            }
                            return subDir; // return the directory when exiting
                        }
                        // finish exiting and move forward
                        if (data->DiskDirectoryTree == NULL)
                            data->EnumLastDir = data->ArchiveDir;
                        else
                            data->EnumLastDir = data->DiskDirectoryTree;
                        data->EnumLastDir = data->EnumLastDir->GetSalamanderDir(dir, TRUE);
                        data->EnumLastIndex = data->EnumLastDir->GetIndex(subDir);

                        if (fileData != NULL) // find CFileData for the subdirectory that we are exiting
                        {
                            *fileData = data->EnumLastDir->GetDirEx(data->EnumLastIndex);
                        }

                        if (isDir != NULL)
                            *isDir = TRUE;
                        if (size != NULL)
                            *size = CQuadWord(0, 0);
                        int zipPathLen = (int)strlen(curZIPPath);
                        strcpy(data->EnumTmpFileName, data->EnumLastPath + zipPathLen + (zipPathLen > 0 ? 1 : 0));
                        strcat(data->EnumTmpFileName, "\\");
                        strcat(data->EnumTmpFileName, subDir);
                        if (data->DiskDirectoryTree != NULL)
                        {
                            strcpy(data->EnumTmpDosFileName, data->EnumLastDosPath); // if used, zipPathLen == 0
                            strcat(data->EnumTmpDosFileName, "\\");
                            strcat(data->EnumTmpDosFileName, subDirDos);
                            if (dosName != NULL)
                                *dosName = data->EnumTmpDosFileName;
                        }
                        return data->EnumTmpFileName; // return the directory when exiting
                    }
                }
            }
        }
    }
    return NULL;
}

const char* WINAPI PanelSalEnumSelection(HWND parent, int enumFiles, BOOL* isDir, CQuadWord* size,
                                         const CFileData** fileData, void* param, int* errorOccured)
{
    CALL_STACK_MESSAGE_NONE
    if (errorOccured != NULL)
        *errorOccured = SALENUM_SUCCESS;
    if (enumFiles == 3)
    {
        TRACE_E("PanelSalEnumSelection(): invalid parameter: enumFiles==3, changing to 1");
        enumFiles = 1;
    }
    return _PanelSalEnumSelection(enumFiles, NULL, isDir, size, fileData, param, parent, errorOccured);
}

void CFilesWindow::UnpackZIPArchive(CFilesWindow* target, BOOL deleteOp, const char* tgtPath)
{
    CALL_STACK_MESSAGE3("CFilesWindow::UnpackZIPArchive(, %d, %s)", deleteOp, tgtPath);
    if (Files->Count + Dirs->Count == 0)
        return;

    // restore DefaultDir
    MainWindow->UpdateDefaultDir(MainWindow->GetActivePanel() == this);

    BeginStopRefresh(); // the snooper takes a break

    //---  obtain the files and directories to work with
    char subject[3 * MAX_PATH + 800];      // text for the Unpack dialog (which is being unpacked)
    char path[SAL_FIND_NAME_U8 + 200]; // AlterFileName copies a full name unbounded (feature 027; was MAX_PATH+200)
    char expanded[600];
    CPanelTmpEnumData data;
    BOOL subDir;
    if (Dirs->Count > 0)
        subDir = (strcmp(Dirs->At(0).Name, "..") == 0);
    else
        subDir = FALSE;
    data.IndexesCount = GetSelCount();
    if (data.IndexesCount > 1) // valid selection
    {
        int files = 0; // number of selected files
        data.Indexes = new int[data.IndexesCount];
        if (data.Indexes == NULL)
        {
            TRACE_E(LOW_MEMORY);
            EndStopRefresh(); // the snooper resumes now
            return;
        }
        else
        {
            GetSelItems(data.IndexesCount, data.Indexes);
            int i = data.IndexesCount;
            while (i--)
            {
                BOOL isDir = data.Indexes[i] < Dirs->Count;
                CFileData* f = isDir ? &Dirs->At(data.Indexes[i]) : &Files->At(data.Indexes[i] - Dirs->Count);
                if (!isDir)
                    files++;
            }
        }
        // build the subject for the dialog
        // feature 156: UTF-8 like the template it goes into (LoadStrU8 below) - the mixed text was shown
        // through the code page: the template's own accented letters were garbled
        ExpandPluralFilesDirs(expanded, 200, files, data.IndexesCount - files, epfdmNormal, FALSE, TRUE);
    }
    else // take the selected file or directory
    {
        int index;
        if (data.IndexesCount == 0)
            index = GetCaretIndex();
        else
            GetSelItems(1, &index);

        if (subDir && index == 0)
        {
            EndStopRefresh(); // the snooper resumes now
            return;           // nothing to do
        }
        else
        {
            data.Indexes = new int[1];
            if (data.Indexes == NULL)
            {
                TRACE_E(LOW_MEMORY);
                EndStopRefresh(); // the snooper resumes now
                return;
            }
            else
            {
                data.Indexes[0] = index;
                data.IndexesCount = 1;
                // build the subject for the dialog
                BOOL isDir = index < Dirs->Count;
                CFileData* f = isDir ? &Dirs->At(index) : &Files->At(index - Dirs->Count);
                AlterFileName(path, f->Name, -1, Configuration.FileNameFormat, 0, index < Dirs->Count);
                lstrcpy(expanded, LoadStrU8(isDir ? IDS_QUESTION_DIRECTORY : IDS_QUESTION_FILE));
            }
        }
    }
    sprintf(subject, LoadStrU8(deleteOp ? IDS_CONFIRM_DELETEFROMARCHIVE : IDS_COPYFROMARCHIVETO), expanded);
    CTruncatedString str;
    str.Set(subject, data.IndexesCount > 1 ? NULL : path);

    data.CurrentIndex = 0;
    data.ZIPPath = GetZIPPath();
    data.Dirs = Dirs;
    data.Files = Files;
    data.ArchiveDir = GetArchiveDir();
    data.EnumLastDir = NULL;
    data.EnumLastIndex = -1;

    // feature 524: the target and the folders below on the heap (were MAX_PATH bytes: a target of 300
    // CJK letters was refused although the external archiver takes it)
    CSalMaxPathBuffer changesRootBuf; // directory from which changes on disk are taken into account
    char* changesRoot = changesRootBuf.Get();
    CSalMaxPathBuffer targetBuf, newDirsBuf;
    if (changesRoot == NULL || targetBuf.Get() == NULL || newDirsBuf.Get() == NULL)
    {
        delete[] (data.Indexes);
        EndStopRefresh();
        return;
    }
    changesRoot[0] = 0;

    if (!deleteOp) // copy
    {
        char* path = targetBuf.Get(); // the target (the subject above keeps its own 'path')
        const int pathSize = targetBuf.Size();
        //---  obtain the target directory
        if (target != NULL && target->Is(ptDisk))
        {
            // feature 183: only a path the dialog can hold - a longer one is not offered (never a cut
            // path); feature 454 (FR-033): a tree panel's target is its focused folder
            // (TreeTargetFolder is the panel path elsewhere); feature 524: SAL_MAX_PATH_UTF8 bytes
            if (target->TreeTargetFolder(path, pathSize))
                target->UserWorkedOnThisPath = TRUE; // default action = operate with the path in the target panel
            else
                path[0] = 0;
        }
        else
            path[0] = 0;

        CCopyMoveDialog dlg(HWindow, path, pathSize, LoadStrU8(IDS_UNPACKCOPY), &str, IDD_COPYDIALOG,
                            Configuration.CopyHistory, COPY_HISTORY_SIZE, TRUE);

    _DLG_AGAIN:

        if (tgtPath != NULL || dlg.Execute() == IDOK)
        {
            if (tgtPath != NULL)
            {
                // feature 184: a drop target the unpack cannot take is refused - lstrcpyn cut it
                // (another folder); feature 524: a long one only for an external archiver (below)
                if (strlen(tgtPath) >= (size_t)pathSize)
                {
                    SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORCOPY), MB_OK | MB_ICONEXCLAMATION);
                    UpdateWindow(MainWindow->HWindow);
                    delete[] (data.Indexes);
                    EndStopRefresh();
                    return;
                }
                strcpy(path, tgtPath);
            }
            UpdateWindow(MainWindow->HWindow);
            //---  for disk paths, convert '/' to '\\' and remove duplicate '\\'
            if (!IsPluginFSPath(path) &&
                (path[0] != 0 && path[1] == ':' ||                                             // paths like X:...
                 (path[0] == '/' || path[0] == '\\') && (path[1] == '/' || path[1] == '\\') || // UNC paths
                 Is(ptDisk) || Is(ptZIPArchive)))                                              // disk+archive relative paths
            {                                                                                  // this is a disk path (absolute or relative) - convert all '/' to '\\' and remove duplicate '\\'
                SlashesToBackslashesAndRemoveDups(path);
            }
            //---  adjust the entered path -> convert to absolute, without '.' and '..'

            int len = (int)strlen(path);
            BOOL backslashAtEnd = (len > 0 && path[len - 1] == '\\'); // path ends with a backslash -> must be a directory
            BOOL mustBePath = (len == 2 && LowerCase[path[0]] >= 'a' && LowerCase[path[0]] <= 'z' &&
                               path[1] == ':'); // a path like "c:" must remain a directory after expansion (not a file)

            int pathType;
            BOOL pathIsDir;
            char* secondPart;
            // feature 524: a target of MAX_PATH bytes or more only for an external archiver (7-Zip takes
            // Windows' limit; the others are checked by units when their temporary folder is made); a
            // plug-in keeps the limit its interface has always had for the target
            if (strlen(path) >= MAX_PATH && !PackUnpackerTakesLongTarget(GetZIPArchive()))
            {
                SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORCOPY), MB_OK | MB_ICONEXCLAMATION);
                if (tgtPath != NULL)
                {
                    UpdateWindow(MainWindow->HWindow);
                    delete[] (data.Indexes);
                    EndStopRefresh();
                    return;
                }
                goto _DLG_AGAIN;
            }
            CSalHeapString textBuf; // feature 524: the message with the path whole
            // feature 524: a relative target is made full here - for a plug-in it must still fit the
            // MAX_PATH bytes of its interface after that (ParsePath refuses it with a message)
            BOOL parsed, givenUp;
            {
                CPackAnswering answering(path); // feature 559: a server that does not answer can be given up
                parsed = ParsePath(path, pathType, pathIsDir, secondPart, LoadStrU8(IDS_ERRORCOPY), NULL, NULL,
                                   PackUnpackerTakesLongTarget(GetZIPArchive()) ? pathSize : MAX_PATH);
                givenUp = CSalAnswering::IsGivenUp();
            }
            if (givenUp)
            {
                UpdateWindow(MainWindow->HWindow);
                delete[] (data.Indexes);
                EndStopRefresh();
                return;
            }
            if (parsed)
            {
                // instead of a 'switch', use 'if' so that 'break' and 'continue' work correctly
                if (pathType == PATH_TYPE_WINDOWS) // Windows path (disk + UNC)
                {
                    char* newDirs = newDirsBuf.Get(); // the path as far as it was created
                    newDirs[0] = 0;
                    BeginNewUnpackFolders();

                    if (pathIsDir) // the existing part of the path is a directory
                    {
                        if (*secondPart != 0) // the path contains a segment that does not exist
                        {
                            if (!backslashAtEnd && !mustBePath) // the new path must end with a backslash; otherwise it is an operation mask (unsupported)
                            {
                                SalMessageBox(HWindow, LoadStrU8(IDS_UNPACK_OPMASKSNOTSUP), LoadStrU8(IDS_ERRORCOPY),
                                              MB_OK | MB_ICONEXCLAMATION);
                                if (tgtPath != NULL)
                                {
                                    UpdateWindow(MainWindow->HWindow);
                                    delete[] (data.Indexes);
                                    EndStopRefresh();
                                    return;
                                }
                                goto _DLG_AGAIN;
                            }

                            // create the new directories
                            strcpy(newDirs, path);

                            if (Configuration.CnfrmCreatePath) // ask whether the path should be created
                            {
                                BOOL dontShow = FALSE;
                                textBuf.Printf(LoadStrU8(IDS_MOVECOPY_CREATEPATH), newDirs);

                                MSGBOXEX_PARAMS params;
                                memset(&params, 0, sizeof(params));
                                params.HParent = HWindow;
                                params.Flags = MSGBOXEX_YESNO | MSGBOXEX_ICONQUESTION | MSGBOXEX_SILENT | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_HINT;
                                params.Caption = LoadStrU8(IDS_UNPACKCOPY);
                                params.Text = textBuf.Text();
                                params.CheckBoxText = LoadStrU8(IDS_MOVECOPY_CREATEPATH_CNFRM);
                                params.CheckBoxValue = &dontShow;
                                BOOL cont = (SalMessageBoxEx(&params) != IDYES);
                                Configuration.CnfrmCreatePath = !dontShow;
                                if (cont)
                                {
                                    SalPathAddBackslash(path, pathSize);
                                    if (tgtPath != NULL)
                                    {
                                        UpdateWindow(MainWindow->HWindow);
                                        delete[] (data.Indexes);
                                        EndStopRefresh();
                                        return;
                                    }
                                    goto _DLG_AGAIN;
                                }
                            }

                            BOOL ok = TRUE;
                            char* st = newDirs + (secondPart - path);
                            CPackAnswering answering(path);
                            CSalAnswering::SetFolderMade(NewUnpackFolderMade());
                            while (1)
                            {
                                BOOL invalidPath = *st != 0 && *st <= ' ';
                                char* slash = strchr(st, '\\');
                                if (slash != NULL)
                                {
                                    if (slash > st && (*(slash - 1) <= ' ' || *(slash - 1) == '.'))
                                        invalidPath = TRUE;
                                    *slash = 0;
                                }
                                else
                                {
                                    if (*st != 0)
                                    {
                                        char* end = st + strlen(st) - 1;
                                        if (*end <= ' ' || *end == '.')
                                            invalidPath = TRUE;
                                    }
                                }
                                if (invalidPath || !SalCreateDirectory(newDirs, NULL))
                                {
                                    textBuf.Printf(LoadStrU8(IDS_CREATEDIRFAILED), newDirs);
                                    SalMessageBox(HWindow, textBuf.Text(), LoadStrU8(IDS_ERRORCOPY), MB_OK | MB_ICONEXCLAMATION);
                                    ok = FALSE;
                                    break;
                                }
                                if (slash != NULL)
                                    *slash = '\\';
                                else
                                    break; // that was the last '\\'
                                st = slash + 1;
                            }

                            // determine the original path (from which new directories were created)
                            memcpy(changesRoot, path, secondPart - path);
                            changesRoot[secondPart - path] = 0;

                            if (CSalAnswering::IsGivenUp())
                            {
                                RemoveNewUnpackFolders();
                                UpdateWindow(MainWindow->HWindow);
                                delete[] (data.Indexes);
                                EndStopRefresh();
                                return;
                            }
                            if (!ok)
                            {
                                //---  refresh directories that are not automatically refreshed
                                // if directory creation failed, report immediately changes (the user may
                                // choose a completely different path next time); the new path is kept (almost dead code)
                                MainWindow->PostChangeOnPathNotification(changesRoot, TRUE);

                                SalPathAddBackslash(path, pathSize);
                                if (tgtPath != NULL)
                                {
                                    UpdateWindow(MainWindow->HWindow);
                                    delete[] (data.Indexes);
                                    EndStopRefresh();
                                    return;
                                }
                                goto _DLG_AGAIN;
                            }
                        }
                    }
                    else // overwrite file - 'secondPart' points to the filename in 'path'
                    {
                        SalMessageBox(HWindow, LoadStrU8(IDS_UNPACK_OPMASKSNOTSUP), LoadStrU8(IDS_ERRORCOPY),
                                      MB_OK | MB_ICONEXCLAMATION);
                        if (backslashAtEnd || mustBePath)
                            SalPathAddBackslash(path, pathSize);
                        if (tgtPath != NULL)
                        {
                            UpdateWindow(MainWindow->HWindow);
                            delete[] (data.Indexes);
                            EndStopRefresh();
                            return;
                        }
                        goto _DLG_AGAIN;
                    }

                    // if no new directories are created, changes start at the target path
                    if (changesRoot[0] == 0)
                        strcpy(changesRoot, path);

                    //---  actual unpacking
                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                    // feature 146: not when the archive's name leads elsewhere now than when it was
                    // listed (a re-pointed letter) - this listing's names would come from another archive
                    BOOL refused;
                    {
                        CPackAnswering answering(GetZIPArchive()); // feature 559
                        refused = RefuseOperationIfArchiveMoved(HWindow, GetZIPArchive()) || CSalAnswering::IsGivenUp();
                    }
                    if (!refused &&
                        PackUncompress(MainWindow->HWindow, this, GetZIPArchive(), PluginData.GetInterface(),
                                       path, GetZIPPath(), PanelSalEnumSelection, &data))
                    {                        // unpacking succeeded
                        if (tgtPath == NULL) // if it is not drag&drop (selection is not cleared there)
                        {
                            SetSel(FALSE, -1, TRUE);                        // explicit redraw
                            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                        }
                    }
                    else
                    {
                        RemoveNewUnpackFolders();
                    }
                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

                    if (GetForegroundWindow() == MainWindow->HWindow) // for unknown reasons focus disappears from the panel when dragging to Explorer; return it
                        RestoreFocusInSourcePanel();
                }
                else
                {
                    SalMessageBox(HWindow, LoadStrU8(IDS_UNPACK_ONLYDISK), LoadStrU8(IDS_ERRORCOPY),
                                  MB_OK | MB_ICONEXCLAMATION);
                    if (pathType == PATH_TYPE_ARCHIVE && (backslashAtEnd || mustBePath))
                    {
                        SalPathAddBackslash(path, pathSize);
                    }
                    if (tgtPath != NULL)
                    {
                        UpdateWindow(MainWindow->HWindow);
                        delete[] (data.Indexes);
                        EndStopRefresh();
                        return;
                    }
                    goto _DLG_AGAIN;
                }
            }
            else
            {
                if (tgtPath != NULL)
                {
                    UpdateWindow(MainWindow->HWindow);
                    delete[] (data.Indexes);
                    EndStopRefresh();
                    return;
                }
                goto _DLG_AGAIN;
            }

            //---  refresh directories that are not automatically refreshed
            // changes on the target path and its subdirectories (creating new directories and unpacking
            // files/directories)
            MainWindow->PostChangeOnPathNotification(changesRoot, TRUE);
            // change in the directory containing the archive (should not occur during unpack, but refresh just in case it does)
            MainWindow->PostChangeOnPathNotification(GetPath(), FALSE);
        }
    }
    else // delete
    {
        //---  ask whether the user is sure they want to delete
        HICON hIcon = (HICON)HANDLES(LoadImageW(Shell32DLL, MAKEINTRESOURCEW(WindowsVistaAndLater ? 16777 : 161), // delete icon
                                               IMAGE_ICON, 32, 32, IconLRFlags));
        if (!Configuration.CnfrmFileDirDel ||
            CMessageBox(HWindow, MSGBOXEX_YESNO | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_SILENT,
                        LoadStrU8(IDS_CONFIRM_DELETE_TITLE), &str, NULL,
                        NULL, hIcon, 0, NULL, NULL, NULL, NULL)
                    .Execute() == IDYES)
        {
            UpdateWindow(MainWindow->HWindow);
            //---  finding non-empty directories - ask about deleting them if needed
            BOOL cancel = FALSE;
            if (Configuration.CnfrmNEDirDel)
            {
                int i;
                for (i = 0; i < data.IndexesCount; i++)
                {
                    if (data.Indexes[i] < Dirs->Count)
                    {
                        int dirsCount = 0;
                        int filesCount = 0;
                        GetArchiveDir()->GetDirSize(GetZIPPath(), Dirs->At(data.Indexes[i]).Name,
                                                    &dirsCount, &filesCount);
                        if (dirsCount + filesCount > 0)
                        {
                            // archive disk path + in-archive path + name: on the heap, any length
                            // (feature 097; was a stack buffer and sprintf into char[2 * MAX_PATH + 100])
                            CSalPathBuf name;
                            name.Set(GetZIPArchive());
                            if (GetZIPPath()[0] != 0)
                                name.AppendComponent(GetZIPPath());
                            name.AppendComponent(Dirs->At(data.Indexes[i]).Name);

                            CSalHeapString text;
                            text.Printf(LoadStrU8(IDS_NONEMPTYDIRDELCONFIRM), name.Get());
                            int res = SalMessageBox(HWindow, text.Text(), LoadStrU8(IDS_QUESTION),
                                                    MB_YESNOCANCEL | MB_ICONQUESTION);
                            if (res == IDCANCEL)
                            {
                                cancel = TRUE;
                                break;
                            }
                            if (res == IDNO)
                            {
                                memmove(data.Indexes + i, data.Indexes + i + 1, (data.IndexesCount - i - 1) * sizeof(int));
                                data.IndexesCount--;
                                i--;
                            }
                        }
                    }
                }
                if (data.IndexesCount == 0)
                    cancel = TRUE;
            }
            //---  actual deletion
            // feature 146: not when the archive's name leads elsewhere now than when it was listed (a
            // re-pointed letter: F8 deleted the other archive's members of these names); checked after
            // the questions, right before the archive is touched
            if (!cancel && !RefuseOperationIfArchiveMoved(HWindow, GetZIPArchive()))
            {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                if (PackDelFromArc(MainWindow->HWindow, this, GetZIPArchive(), PluginData.GetInterface(),
                                   GetZIPPath(), PanelSalEnumSelection, &data))
                {                                                   // deletion succeeded
                    SetSel(FALSE, -1, TRUE);                        // explicit redraw
                    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                }
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

                //---  refresh directories that are not automatically refreshed
                // change in the directory containing the archive
                MainWindow->PostChangeOnPathNotification(GetPath(), FALSE);
            }
        }
        HANDLES(DestroyIcon(hIcon));
    }

    UpdateWindow(MainWindow->HWindow);
    delete[] (data.Indexes);

    //---  if any Salamander window is active, suspend mode ends
    EndStopRefresh();
}

void CFilesWindow::DeleteFromZIPArchive()
{
    CALL_STACK_MESSAGE1("CFilesWindow::DeleteFromZIPArchive()");
    UnpackZIPArchive(NULL, TRUE); // almost the same operation
}

// feature 098: the walk's nesting limit - deeper trees are reported, not walked. The find data is
// on the heap, but the frame of _ReadDirectoryTree is still about 1.5 KB in the Debug build
// (sub rsp,5B8h), so 1,000 levels need about 1.5 MB of stack: fine on the main thread (3 MB),
// where every caller runs (CallPluginOperationFromDisk is main-thread only)
#define READDIRTREE_MAX_DEPTH 1000

// feature 101: why the link scan could not check a folder (*uncheckedWhy), so that the message names
// the cause - features 098/099 called every unchecked folder a "link"
#define UNCHECKED_NONE 0
#define UNCHECKED_UNREADABLE 1 // the folder cannot be read (also: its path cannot be built, low memory)
#define UNCHECKED_TOODEEP 2    // the folder is nested deeper than READDIRTREE_MAX_DEPTH

// feature 098: the link scan before "delete files after packing" (silent mode, 'containsDirLinks'
// not NULL) records the first folder it could not check in 'linkName' and sets SALENUM_ERROR; Pack
// then cannot say "no links" and switches the delete off (a scan that stopped early used to read
// as "no links", and the move then deleted files reached through a junction)
// feature 101: and why, in '*uncheckedWhy' (may be NULL)

// feature 101: the folder named by the move-check messages (14181-14183) in 'linkName' (MAX_PATH
// bytes): 'path' + '\' + 'name' ('name' may be NULL) whole when it fits, else its start and end
// with "..." between them at whole characters - it was cut at 259 bytes with no sign of the cut
static void SetScanFolderName(char* linkName, const char* path, const char* name)
{
    size_t l = strlen(path);
    const char* sep = name != NULL && l > 0 && path[l - 1] != '\\' ? "\\" : "";
    CSalHeapString full;
    if (full.Printf("%s%s%s", path, sep, name != NULL ? name : ""))
        SalU8EllipsizeMiddle(full.Text(), linkName, MAX_PATH);
    else // low memory: the old cut
    {
        _snprintf_s(linkName, MAX_PATH, _TRUNCATE, "%s%s%s", path, sep, name != NULL ? name : "");
        SalU8TrimIncompleteTail(linkName);
    }
}

static void NoteUncheckedFolder(int* containsDirLinks, char* linkName, int* uncheckedWhy, int why,
                                const char* path, const char* name)
{
    if (containsDirLinks == NULL || linkName == NULL || linkName[0] != 0)
        return;
    SetScanFolderName(linkName, path, name);
    if (uncheckedWhy != NULL)
        *uncheckedWhy = why;
}

// feature 098: a folder whose full path cannot be built (or that is nested too deep) is reported
// like a folder that cannot be read: TRUE = skip it (SALENUM_ERROR; the user's OK, or silent mode -
// as the "cannot read" case), FALSE = stop (Cancel); it used to be skipped with no report at all
// feature 101: a folder nested too deep says so (IDS_DIRNESTEDTOODEEP) - it said the name was too long
// feature 101 (review NIT 2): ... but only when no other box will cover it. 'relLen' = the bytes of
// the folder's path relative to the packed folder (the work path). The tree is handed to the packer
// by _PanelSalEnumSelection, whose names relative to the work path are below 'pathLimit' (MAX_PATH or,
// feature 528, what the archiver that gets them declared): it refuses - with its own OK/Cancel box, IDS_NAMEISTOOLONG, a real length failure -
// the first folder whose relative path reaches 'pathLimit' and skips that folder's whole subtree. A
// folder at a relative path of 'pathLimit' or more lies in such a subtree, so the depth box would be a
// second box for the same skipped part (with MAX_PATH that is every too-deep folder: 1,001 levels are
// at least 2,001 bytes). It is then skipped without a box, SALENUM_ERROR as before.
static BOOL ReportReadDirTreeTooLong(HWND parent, const char* path, const char* name, BOOL tooDeep,
                                     int* errorOccured, int* containsDirLinks, char* linkName, int* uncheckedWhy,
                                     size_t relLen, int pathLimit)
{
    if (errorOccured != NULL)
        *errorOccured = SALENUM_ERROR;
    if (parent == NULL)
    {
        NoteUncheckedFolder(containsDirLinks, linkName, uncheckedWhy, tooDeep ? UNCHECKED_TOODEEP : UNCHECKED_UNREADABLE,
                            path, name);
        return TRUE; // silent mode: skip and go on (stopping here made the link scan miss later links)
    }
    if (tooDeep && relLen >= (size_t)pathLimit)
        return TRUE; // the enumeration refuses an ancestor of this folder for length (see above)
    CSalHeapString text;
    BOOL ok;
    if (tooDeep)
    {
        size_t l = strlen(path);
        CSalHeapString full;
        ok = full.Printf("%s%s%s", path, l > 0 && path[l - 1] != '\\' ? "\\" : "", name) &&
             text.Printf(LoadStrU8(IDS_DIRNESTEDTOODEEP), full.Text(), READDIRTREE_MAX_DEPTH);
    }
    else
        ok = text.Printf(LoadStrU8(IDS_NAMEISTOOLONG), name, path);
    if (!ok)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    if (SalMessageBox(parent, text.Text(), LoadStrU8(IDS_ERRORTITLE), MB_OKCANCEL | MB_ICONEXCLAMATION) == IDCANCEL)
    {
        if (errorOccured != NULL)
            *errorOccured = SALENUM_CANCEL;
        return FALSE; // user wants to quit
    }
    return TRUE; // user wants to continue
}

// feature 241: a folder whose name the archive / FS list cannot take (CSalamanderDirectory::AddDir -
// over MAX_PATH - 5 bytes, 222): "too long name" and the operation is cancelled - it ended silently
// with SALENUM_ERROR, and the ZIP plug-in "succeeded" packing nothing. Always a cancel (no "skip"
// as the neighbouring length checks offer): a Move must not go on without the folder it cannot list.
static void ReportTreeNameTooLong(HWND parent, int* errorOccured)
{
    if (parent != NULL)
        SalMessageBox(parent, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    if (errorOccured != NULL)
        *errorOccured = SALENUM_CANCEL;
}

// feature 098: 'path' is a buffer of 'pathSize' bytes (SAL_MAX_PATH_UTF8 + 4 from ReadDirectoryTree;
// it was char[MAX_PATH]); 'depth' = nesting level of 'name' (1 = a selected folder)
// feature 101: 'relBase' = the bytes of the work path in 'path' (its trailing backslash included)
BOOL _ReadDirectoryTree(HWND parent, char* path, int pathSize, char* name, CSalamanderDirectory* dir,
                        int* errorOccured, BOOL getLinkTgtFileSize, BOOL* errGetFileSizeOfLnkTgtIgnAll,
                        int* containsDirLinks, char* linkName, int* uncheckedWhy, int depth, size_t relBase, int pathLimit)
{
    CALL_STACK_MESSAGE4("_ReadDirectoryTree(, %s, %s, , , %d, , ,)", path, name, getLinkTgtFileSize);
    char* end = path + strlen(path);
    if (depth > READDIRTREE_MAX_DEPTH ||
        (end - path) + (*(end - 1) != '\\' ? 1 : 0) + strlen(name) + 2 >= (size_t)pathSize)
    {
        size_t full = (end - path) + (*(end - 1) != '\\' ? 1 : 0) + strlen(name);
        return ReportReadDirTreeTooLong(parent, path, name, depth > READDIRTREE_MAX_DEPTH, errorOccured,
                                        containsDirLinks, linkName, uncheckedWhy, full > relBase ? full - relBase : 0, pathLimit);
    }
    CSalHeapString text; // feature 098: messages sized for the path (char[2 * MAX_PATH + 100])

    // feature 098: the find data of this level on the heap (keeps the recursion's stack frame small)
    struct CFrame
    {
        WIN32_FIND_DATAW File;
        char NameU8[SAL_FIND_NAME_U8];       // UTF-8 of cFileName
        char DosNameU8[SAL_FIND_DOSNAME_U8]; // UTF-8 of cAlternateFileName
    };
    struct CFrameHolder
    {
        CFrame* P;
        CFrameHolder() { P = (CFrame*)malloc(sizeof(CFrame)); }
        ~CFrameHolder() { free(P); }
    } frame;
    if (frame.P == NULL)
    {
        TRACE_E(LOW_MEMORY);
        if (errorOccured != NULL && *errorOccured == SALENUM_SUCCESS)
            *errorOccured = SALENUM_ERROR;
        NoteUncheckedFolder(containsDirLinks, linkName, uncheckedWhy, UNCHECKED_UNREADABLE, path, name);
        return parent == NULL; // silent mode: skip and go on (see ReportReadDirTreeTooLong); else stop
    }
    if (*(end - 1) != '\\')
    {
        *end++ = '\\';
        *end = 0;
    }
    strcpy(end, name);
    strcat(end, "\\*");

    WIN32_FIND_DATAW& file = frame.P->File;
    HANDLE find = SalFindFirstFile(path, &file);
    *end = 0; // restore the path
    if (find == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES)
        {
            if (errorOccured != NULL)
                *errorOccured = SALENUM_ERROR;
            strcpy(end, name);
            NoteUncheckedFolder(containsDirLinks, linkName, uncheckedWhy, UNCHECKED_UNREADABLE, path, NULL); // feature 098
            text.Printf(LoadStrU8(IDS_CANNOTREADDIR), path, GetErrorText(err));
            *end = 0; // restore the path
            if (parent != NULL &&
                SalMessageBox(parent, text.Text(), LoadStrU8(IDS_ERRORTITLE),
                              MB_OKCANCEL | MB_ICONEXCLAMATION) == IDCANCEL)
            {
                if (errorOccured != NULL)
                    *errorOccured = SALENUM_CANCEL;
                return FALSE; // user wants to quit
            }
        }
        return TRUE; // user wants to continue
    }
    else
    {
        strcpy(end, name);
        char* end2 = end + strlen(end);
        BOOL ok = TRUE;
        CFileData newF; // we no longer work with these items
        if (dir != NULL)
        {
            newF.PluginData = -1; // -1 is arbitrary, ignored
            newF.Association = 0;
            newF.Selected = 0;
            newF.Shared = 0;
            newF.Archive = 0;
            newF.SizeValid = 0;
            newF.Dirty = 0; // unnecessary, just to keep structure consistent
            newF.CutToClip = 0;
            newF.IconOverlayIndex = ICONOVERLAYINDEX_NOTUSED;
            newF.IconOverlayDone = 0;
        }
        else
            memset(&newF, 0, sizeof(newF));
        BOOL testFindNextErr = TRUE;
        char* nameU8 = frame.P->NameU8;       // UTF-8 of cFileName
        char* dosNameU8 = frame.P->DosNameU8; // UTF-8 of cAlternateFileName

        do
        {
            SalConvertFindDataW(&file, NULL, nameU8, SAL_FIND_NAME_U8, dosNameU8, SAL_FIND_DOSNAME_U8);
            if (nameU8[0] == 0 ||
                nameU8[0] == '.' &&
                    (nameU8[1] == 0 || (nameU8[1] == '.' && nameU8[2] == 0)))
                continue; // "." a ".."

            static DWORD lastBreakCheck = 0;
            if (containsDirLinks != NULL && GetTickCount() - lastBreakCheck > 200)
            {
                lastBreakCheck = GetTickCount();
                if (UserWantsToCancelSafeWaitWindow())
                {
                    *containsDirLinks = 2; // after interruption simulate an error to ensure the search immediately ends
                    ok = FALSE;
                    testFindNextErr = FALSE;
                    break;
                }
            }

            if (dir != NULL)
            {
                newF.Size = CQuadWord(file.nFileSizeLow, file.nFileSizeHigh);

                BOOL cancel = FALSE;
                if (getLinkTgtFileSize &&
                    (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&   // it's a file
                    (file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) // it's a link
                {                                                                // for a symlink determine the target file size
                    CQuadWord size;
                    if (SalPathAppend(path, nameU8, pathSize))
                    { // only if the path is not too long (any resulting error will be reported during enumeration)
                        if (GetLinkTgtFileSize(parent, path, NULL, &size, &cancel, errGetFileSizeOfLnkTgtIgnAll))
                            newF.Size = size;
                        else
                        {
                            if (cancel && errorOccured != NULL)
                                *errorOccured = SALENUM_CANCEL;
                        }
                    }
                    *end2 = 0; // restore 'path' to its original state
                }

                newF.Name = !cancel ? DupStr(nameU8) : NULL;
                newF.DosName = NULL;
                if (cancel || newF.Name == NULL)
                {
                    ok = FALSE;
                    testFindNextErr = FALSE;
                    break;
                }
                newF.NameLen = (unsigned)strlen(newF.Name);
                if (!Configuration.SortDirsByExt && (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) // directory, so it is certainly a disk
                {
                    newF.Ext = newF.Name + newF.NameLen; // directories have no extensions
                }
                else
                {
                    newF.Ext = strrchr(newF.Name, '.');
                    if (newF.Ext == NULL)
                        newF.Ext = newF.Name + newF.NameLen; // ".cvspass" is treated as an extension in Windows ...
                                                             //        if (newF.Ext == NULL || newF.Ext == newF.Name) newF.Ext = newF.Name + newF.NameLen;
                    else
                        newF.Ext++;
                }

                if (dosNameU8[0] != 0)
                {
                    newF.DosName = DupStr(dosNameU8);
                    if (newF.DosName == NULL)
                    {
                        free(newF.Name);
                        ok = FALSE;
                        testFindNextErr = FALSE;
                        break;
                    }
                }

                newF.Attr = file.dwFileAttributes;
                newF.LastWrite = file.ftLastWriteTime;
                newF.Hidden = newF.Attr & FILE_ATTRIBUTE_HIDDEN ? 1 : 0;
                newF.IsOffline = newF.Attr & FILE_ATTRIBUTE_OFFLINE ? 1 : 0;
            }

            if (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) // directory, so it is certainly a disk
            {
                CSalamanderDirectory* salDir = NULL;
                if (dir != NULL)
                {
                    newF.IsLink = (newF.Attr & FILE_ATTRIBUTE_REPARSE_POINT) ? 1 : 0; // volume mount point or junction point = show the directory with a link overlay
                    BOOL addDirOK = dir->AddDir("", newF, NULL);
                    if (addDirOK)
                        salDir = dir->GetSalamanderDir(newF.Name, FALSE); // allocate a sal-dir for the record
                    else
                    {
                        if (newF.NameLen > MAX_PATH - 5) // feature 241: refused for its length
                            ReportTreeNameTooLong(parent, errorOccured);
                        free(newF.Name);
                        if (newF.DosName != NULL)
                            free(newF.DosName);
                    }
                    if (salDir == NULL)
                    {
                        ok = FALSE;
                        testFindNextErr = FALSE;
                        break;
                    }
                }
                else // we are only looking for the first directory link
                {
                    if ((file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
                    {
                        *containsDirLinks = 1; // after finding one simulate an error to end the search immediately
                        *end2 = 0;
                        SetScanFolderName(linkName, path, nameU8); // feature 101: shortened visibly ("..."), whole characters
                        ok = FALSE;
                        testFindNextErr = FALSE;
                        break;
                    }
                }
                if (!_ReadDirectoryTree(parent, path, pathSize, nameU8, salDir, errorOccured, getLinkTgtFileSize,
                                        errGetFileSizeOfLnkTgtIgnAll, containsDirLinks, linkName, uncheckedWhy, depth + 1, relBase, pathLimit))
                {
                    ok = FALSE;
                    testFindNextErr = FALSE;
                    break;
                }
            }
            else // file
            {
                if (dir != NULL)
                {
                    if (newF.Attr & FILE_ATTRIBUTE_REPARSE_POINT)
                        newF.IsLink = 1; // if the file is a reparse point (maybe impossible) display it with a link overlay
                    else
                        newF.IsLink = IsFileLink(newF.Ext);

                    if (!dir->AddFile("", newF, NULL))
                    {
                        free(newF.Name);
                        if (newF.DosName != NULL)
                            free(newF.DosName);
                        ok = FALSE;
                        testFindNextErr = FALSE;
                        break;
                    }
                }
            }
        } while (SalFindNextFile(find, &file));
        DWORD err = GetLastError();
        SalFindClose(find);
        *end = 0; // restore the path

        if (testFindNextErr && err != ERROR_NO_MORE_FILES)
        {
            if (errorOccured != NULL)
                *errorOccured = SALENUM_ERROR;
            strcpy(end, name);
            NoteUncheckedFolder(containsDirLinks, linkName, uncheckedWhy, UNCHECKED_UNREADABLE, path, NULL); // feature 098
            text.Printf(LoadStrU8(IDS_CANNOTREADDIR), path, GetErrorText(err));
            *end = 0; // restore the path
            if (parent != NULL &&
                SalMessageBox(parent, text.Text(), LoadStrU8(IDS_ERRORTITLE),
                              MB_OKCANCEL | MB_ICONEXCLAMATION) == IDCANCEL)
            {
                if (errorOccured != NULL)
                    *errorOccured = SALENUM_CANCEL;
                return FALSE; // user wants to quit
            }
        }

        if (!ok)
        {
            if (errorOccured != NULL && *errorOccured == SALENUM_SUCCESS)
                *errorOccured = SALENUM_ERROR;
            return FALSE;
        }
    }
    return TRUE;
}

CSalamanderDirectory* ReadDirectoryTree(HWND parent, CPanelTmpEnumData* data, int* errorOccured,
                                        BOOL getLinkTgtFileSize, int* containsDirLinks, char* linkName,
                                        int* uncheckedWhy)
{
    CALL_STACK_MESSAGE2("ReadDirectoryTree(, , , %d, ,)", getLinkTgtFileSize);
    if (errorOccured != NULL)
        *errorOccured = SALENUM_SUCCESS;
    if (containsDirLinks != NULL)
        *containsDirLinks = 0;
    BOOL cancel = FALSE;
    if (data->CurrentIndex >= data->IndexesCount || data->WorkPath == NULL || data->WorkPath[0] == 0 ||
        strlen(data->WorkPath) >= SAL_MAX_PATH_UTF8)
    {
        TRACE_E("Unexpected situation in ReadDirectoryTree().");
        if (errorOccured != NULL)
            *errorOccured = SALENUM_ERROR;
        return NULL; // nothing to do
    }

    BOOL errGetFileSizeOfLnkTgtIgnAll = parent == NULL; // silent mode = do not show an error, return success

    // feature 098: the walk's path buffer holds any path the program handles, "\*" included (it was
    // char[MAX_PATH]: deeper folders were skipped in silence and left out of the archive)
    CSalHeapString pathBuf;
    if (!pathBuf.Copy("", SAL_MAX_PATH_UTF8 + 4))
    {
        TRACE_E(LOW_MEMORY);
        if (errorOccured != NULL)
            *errorOccured = SALENUM_ERROR;
        return NULL;
    }
    char* path = pathBuf.Get();
    int pathSize = pathBuf.Size();

    CSalamanderDirectory* dir = containsDirLinks == NULL ? new CSalamanderDirectory(TRUE) : NULL;
    if (dir == NULL && containsDirLinks == NULL)
    {
        if (errorOccured != NULL)
            *errorOccured = SALENUM_ERROR;
        return NULL; // out of memory
    }
    if (dir != NULL)
        dir->SetPathLimit(data->PathLimit); // feature 528: a folder's name as the archiver takes it

    int index = data->CurrentIndex;
    CFileData newF;
    if (dir != NULL)
    {
        newF.PluginData = -1; // -1 is arbitrary, ignored
        newF.Association = 0;
        newF.Selected = 0;
        newF.Shared = 0;
        newF.Archive = 0;
        newF.SizeValid = 0;
        newF.Dirty = 0; // unnecessary, just to keep structure consistent
        newF.CutToClip = 0;
        newF.IconOverlayIndex = ICONOVERLAYINDEX_NOTUSED;
        newF.IconOverlayDone = 0;
    }
    else
        memset(&newF, 0, sizeof(newF));
    while (index < data->IndexesCount)
    {
        int i = data->Indexes[index++];
        BOOL isDir = i < data->Dirs->Count;
        CFileData* f = &(isDir ? data->Dirs->At(i) : data->Files->At(i - data->Dirs->Count));
        // skip ".." as a precaution (there was a bug report in "1.6 beta 5" about this; unclear how it could occur here)
        if (f->Name[0] == '.' && f->Name[1] == '.' && f->Name[2] == 0)
            continue;

        if (dir != NULL)
        {
            newF.Name = DupStr(f->Name);
            newF.DosName = NULL;
            if (newF.Name == NULL)
                goto RETURN_ERROR;
            if (f->DosName != NULL)
            {
                newF.DosName = DupStr(f->DosName);
                if (newF.DosName == NULL)
                    goto RETURN_ERROR;
            }
            newF.NameLen = f->NameLen;
            newF.Ext = newF.Name + (f->Ext - f->Name);
            newF.Size = f->Size;
            newF.Attr = f->Attr;
            newF.LastWrite = f->LastWrite;
            newF.Hidden = f->Hidden;
            newF.IsLink = f->IsLink;
            newF.IsOffline = f->IsOffline;
        }

        if (isDir) // directory
        {
            CSalamanderDirectory* salDir = NULL;
            if (dir != NULL)
            {
                BOOL addDirOK = dir->AddDir("", newF, NULL);
                if (addDirOK)
                {
                    newF.Name = NULL; // already in dir, must not call free() on it - in case of an error below
                    newF.DosName = NULL;
                    salDir = dir->GetSalamanderDir(f->Name, FALSE); // allocate a sal-dir for the record
                }
                else if (newF.NameLen > MAX_PATH - 5) // feature 241: refused for its length
                    ReportTreeNameTooLong(parent, errorOccured);
                if (salDir == NULL)
                    goto RETURN_ERROR;
            }
            else
            {
                if ((f->Attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0) // directory link found, stop...
                {
                    *containsDirLinks = 1;
                    strcpy(path, data->WorkPath); // fits: checked above
                    SalPathRemoveBackslash(path);
                    SetScanFolderName(linkName, path, f->Name); // feature 101: shortened visibly ("..."), whole characters
                    break;
                }
            }

            strcpy(path, data->WorkPath); // fits: checked above
            size_t relBase = strlen(path);
            if (relBase > 0 && path[relBase - 1] != '\\')
                relBase++; // _ReadDirectoryTree appends the backslash
            if (!_ReadDirectoryTree(parent, path, pathSize, f->Name, salDir, errorOccured, getLinkTgtFileSize,
                                    &errGetFileSizeOfLnkTgtIgnAll, containsDirLinks, linkName, uncheckedWhy, 1, relBase, data->PathLimit))
            {
                goto RETURN_ERROR;
            }
        }
        else // file
        {
            if (dir != NULL)
            {
                if (getLinkTgtFileSize && (newF.Attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
                { // for a symlink determine the target file size
                    CQuadWord size;
                    strcpy(path, data->WorkPath); // fits: checked above
                    if (SalPathAppend(path, newF.Name, pathSize))
                    { // only if the path is not too long (any resulting error will be reported during enumeration)
                        if (GetLinkTgtFileSize(parent, path, NULL, &size, &cancel, &errGetFileSizeOfLnkTgtIgnAll))
                            newF.Size = size;
                        else
                        {
                            if (cancel && errorOccured != NULL)
                                *errorOccured = SALENUM_CANCEL;
                        }
                    }
                }
                if (cancel || !dir->AddFile("", newF, NULL))
                {
                RETURN_ERROR:

                    if (errorOccured != NULL && *errorOccured == SALENUM_SUCCESS)
                        *errorOccured = SALENUM_ERROR;
                    if (newF.Name != NULL)
                        free(newF.Name);
                    if (newF.DosName != NULL)
                        free(newF.DosName);
                    if (dir != NULL)
                        delete dir;
                    return NULL;
                }
            }
        }
    }
    return dir;
}

// feature 099: see fileswnd.h
int ScanMoveSelectionForDirLinks(HWND parent, CPanelTmpEnumData* data, const char* sourcePath, const char* title)
{
    CALL_STACK_MESSAGE2("ScanMoveSelectionForDirLinks(, , %s, )", sourcePath);
    int containsDirLinks = 0;
    SalSetCurrentDirectoryU8(sourcePath);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

    GetAsyncKeyState(VK_ESCAPE); // initialize GetAsyncKeyState - see help
    CreateSafeWaitWindow(LoadStrU8(IDS_ANALYSINGDIRTREEESC), NULL, 3000, TRUE, NULL);

    // try to find the first directory link; if found, simulate an error to stop the search
    char linkName[MAX_PATH];
    linkName[0] = 0;
    int scanErr = SALENUM_SUCCESS; // feature 098: SALENUM_ERROR = a folder could not be checked
    int uncheckedWhy = UNCHECKED_NONE; // feature 101: why (when 'linkName' names an unchecked folder)
    ReadDirectoryTree(NULL /* silent mode */, data, &scanErr, FALSE, &containsDirLinks, linkName, &uncheckedWhy);

    DestroySafeWaitWindow();

    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    SetCurrentDirectoryToSystem();
    // the directory contains a link and cannot be combined with "delete files after packing":
    // I can't handle the situation where packing a single file from the directory fails
    // (e.g., if the file is locked or access is denied), and I entered the directory via the link.
    // Deleting the whole link is wrong because it won't show that packing failed,
    // and deleting everything except one file after traversing the link is also wrong,
    // because it alters the original directory content, which users report as a bug since it's unexpected.
    // feature 098: a scan that did not look everywhere (a folder it could not read or that is
    // too deep, low memory, an early stop) cannot say "no links": the delete is switched off
    // exactly as for a link found - 'linkName' names the first folder that was not checked
    // feature 101: ... and the message says why: a link, a folder that cannot be read, or a folder
    // nested too deep (098/099 showed the link text for all three)
    BOOL unchecked = FALSE;
    if (containsDirLinks == 0 && scanErr != SALENUM_SUCCESS)
    {
        if (linkName[0] == 0) // no folder was recorded (low memory, an early exit of the scan)
        {
            SalU8EllipsizeMiddle(sourcePath, linkName, MAX_PATH); // feature 101: visibly shortened when cut
            uncheckedWhy = UNCHECKED_UNREADABLE;
        }
        containsDirLinks = 1;
        unchecked = TRUE;
    }
    if (containsDirLinks == 1)
    {
        CSalHeapString text;
        BOOL ok;
        if (!unchecked)
            ok = text.Printf(LoadStrU8(IDS_DELFILESAFTERPACKINGNOLINKS), linkName);
        else if (uncheckedWhy == UNCHECKED_TOODEEP)
            ok = text.Printf(LoadStrU8(IDS_DELFILESAFTERPACKINGTOODEEP), READDIRTREE_MAX_DEPTH, linkName);
        else
            ok = text.Printf(LoadStrU8(IDS_DELFILESAFTERPACKINGUNREADABLE), linkName);
        if (ok)
            SalMessageBox(parent, text.Text(), title, MB_OK | MB_ICONEXCLAMATION);
        else
            TRACE_E(LOW_MEMORY);
        return 1;
    }
    return containsDirLinks == 2 ? 2 : 0; // 2 = user canceled loading (ESC pressed or closed the wait window)
}

const char* WINAPI PanelEnumDiskSelection(HWND parent, int enumFiles, const char** dosName, BOOL* isDir,
                                          CQuadWord* size, DWORD* attr, FILETIME* lastWrite, void* param,
                                          int* errorOccured)
{
    CALL_STACK_MESSAGE_NONE
    CPanelTmpEnumData* data = (CPanelTmpEnumData*)param;
    if (errorOccured != NULL)
        *errorOccured = SALENUM_SUCCESS;

    if (enumFiles == -1)
    {
        if (dosName != NULL)
            *dosName = NULL;
        if (isDir != NULL)
            *isDir = FALSE;
        if (size != NULL)
            *size = CQuadWord(0, 0);
        if (attr != NULL)
            *attr = 0;
        if (lastWrite != NULL)
            memset(lastWrite, 0, sizeof(FILETIME));
        data->Reset();
        return NULL;
    }

    if (enumFiles > 0)
    {
        if (data->DiskDirectoryTree == NULL)
        {
            data->DiskDirectoryTree = ReadDirectoryTree(parent, data, errorOccured, enumFiles == 3, NULL, NULL, NULL);
            if (data->DiskDirectoryTree == NULL)
                return NULL; // error, stop
        }
        const CFileData* f = NULL;
        const char* ret = _PanelSalEnumSelection(enumFiles, dosName, isDir, size, &f, data, parent, errorOccured);
        if (ret != NULL)
        {
            if (f != NULL)
            {
                if (attr != NULL)
                    *attr = f->Attr;
                if (lastWrite != NULL)
                    *lastWrite = f->LastWrite;
            }
            else
            {
                if (attr != NULL)
                    *attr = 0;
                if (lastWrite != NULL)
                    memset(lastWrite, 0, sizeof(FILETIME));
            }
        }
        return ret;
    }
    else
    {
        if (data->CurrentIndex >= data->IndexesCount)
            return NULL;
        int i = data->Indexes[data->CurrentIndex++];
        if (isDir != NULL)
            *isDir = i < data->Dirs->Count;
        CFileData* f = &(i < data->Dirs->Count ? data->Dirs->At(i) : data->Files->At(i - data->Dirs->Count));
        if (dosName != NULL)
            *dosName = (f->DosName == NULL) ? f->Name : f->DosName;
        if (size != NULL)
            *size = f->Size;
        if (attr != NULL)
            *attr = f->Attr;
        if (lastWrite != NULL)
            *lastWrite = f->LastWrite;
        return f->Name;
    }
}

// Feature 106: the Pack dialog's "Overwrite" deletes the existing archive before the packer
// runs. TRUE when that file is one of the files about to be packed - a selected file (under any
// spelling: 8.3 name, \\localhost\C$, case, a hard link), or a file inside a selected folder:
// deleting it would delete a source before it is read. The file system's identity decides
// (SalPackTargetInSelection, salsamefile.h). Feature 119: asked before every pack into an
// existing archive (the Pack dialog with any answer, F5 / F6, drag & drop, paste) - a pack into
// the archive it reads is refused for every packer. Runs only when the archive exists.
//
// Feature 119 (code review): the archive's folders are taken from the typed path AND from the
// resolved one (GetFinalPathNameByHandle - a junction or a SUBST letter in the typed path hides the
// real parents). Cost (review SF5): with no wait window an identity open per selected item froze the
// panel over SMB, so plain files are filtered first when it is certain: the archive has usable ids
// and exactly one name (Links == 1), and the folder that name lies in (from the resolved path) is
// read. Not the panel folder -> no plain (non-link) file of the panel can be the archive; the panel
// folder -> only the item named like the archive (long or 8.3 name) can be. Folders, links and
// everything uncertain (no ids, hard links, a folder that cannot be read) keep the per-item check;
// low memory refuses (fail closed).
BOOL PackArchiveIsSelectedSource(const char* archive, const char* panelPath, CPanelTmpEnumData* data)
{
    CALL_STACK_MESSAGE2("PackArchiveIsSelectedSource(%s, , )", archive);
    CSalFileIdentity arc;
    if (!SalGetFileIdentity(archive, FALSE, &arc))
        return FALSE;                                  // nothing readable to delete - the delete reports its own error
    char* finalPath = SalGetFinalPathU8Alloc(archive); // NULL: cannot be resolved (then the typed path only)
    TDirectArray<CSalFileIdentity> ancestors(16, 16);
    const char* paths[2] = {archive, finalPath};
    for (int p = 0; p < 2; p++)
    {
        if (paths[p] == NULL)
            continue;
        CSalHeapString up;
        if (!up.Copy(paths[p]))
        {
            free(finalPath);
            return TRUE; // low memory: refuse rather than guess
        }
        while (CutDirectory(up.Get())) // the archive's parent, its parent, ... up to the root
        {
            CSalFileIdentity a;
            if (SalGetFileIdentity(up.Get(), FALSE, &a))
            {
                ancestors.Add(a);
                if (!ancestors.IsGood())
                {
                    ancestors.ResetState();
                    free(finalPath);
                    return TRUE;
                }
            }
        }
    }

    // the plain-file filter (see above)
    BOOL noPlainFile = FALSE;         // no plain file of the panel can be the archive
    const char* onlyPlainName = NULL; // only the plain file of this name (long or 8.3) can be
    if (finalPath != NULL && arc.Links == 1 && SalHasUsableFileId(arc))
    {
        CSalFileIdentity panelId, parentId;
        CSalHeapString parent;
        if (!parent.Copy(finalPath))
        {
            free(finalPath);
            return TRUE;
        }
        if (CutDirectory(parent.Get()) &&
            SalGetFileIdentity(panelPath, FALSE, &panelId) && SalHasUsableFileId(panelId) &&
            SalGetFileIdentity(parent.Get(), FALSE, &parentId) && SalHasUsableFileId(parentId))
        {
            int m = SalFileIdMatch(parentId, panelId);
            if (m == simDifferent)
                noPlainFile = TRUE;
            else if (m == simEqual)
            {
                const char* leaf = strrchr(finalPath, '\\');
                onlyPlainName = leaf != NULL ? leaf + 1 : finalPath;
            }
        }
    }

    size_t pathLen = strlen(panelPath);
    const char* sep = (pathLen > 0 && panelPath[pathLen - 1] == '\\') ? "" : "\\";
    CSalHeapString item;
    BOOL ret = FALSE;
    for (int i = 0; i < data->IndexesCount; i++)
    {
        int index = data->Indexes[i];
        BOOL isDir = index < data->Dirs->Count;
        CFileData* f = isDir ? &data->Dirs->At(index) : &data->Files->At(index - data->Dirs->Count);
        if (isDir && strcmp(f->Name, "..") == 0)
            continue;
        BOOL plainFile = !isDir && (f->Attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0;
        if (plainFile && noPlainFile)
            continue;
        if (plainFile && onlyPlainName != NULL && !SalNameEqualOrdinalCI(f->Name, -1, onlyPlainName, -1) &&
            (f->DosName == NULL || !SalNameEqualOrdinalCI(f->DosName, -1, onlyPlainName, -1)))
        {
            continue;
        }
        if (!item.Printf("%s%s%s", panelPath, sep, f->Name))
        {
            ret = TRUE; // low memory: refuse
            break;
        }
        CSalFileIdentity it;
        if (!SalGetFileIdentity(item.Get(), FALSE, &it))
            continue; // an item that cannot be read is not the existing archive
        if (SalPackTargetInSelection(arc, ancestors.Count > 0 ? &ancestors[0] : NULL, ancestors.Count, it, isDir))
        {
            ret = TRUE;
            break;
        }
    }
    free(finalPath);
    return ret;
}

// feature 454 (FR-030): CTreeCommandProjection (fileswnd.h)
BOOL CTreeCommandProjection::Project(HWND parent, CFilesWindow* panel, CPanelTmpEnumData* data)
{
    data->Dirs = panel->Dirs;
    data->Files = panel->Files;
    if (!panel->IsTreeActive())
        return TRUE;
    Folder = (char*)malloc(SAL_MAX_PATH_UTF8);
    if (Folder == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    int skip = 0;
    // the folder of exactly the items the command packs (data->Indexes are item indexes)
    if (!panel->TreeItemsFolder(parent, data->IndexesCount, data->Indexes, NULL, Folder, SAL_MAX_PATH_UTF8, &skip))
        return FALSE; // the message was shown
    if (skip == 0)
    {
        // children of the root: their names are their own names already; every item must be one
        for (int k = 0; k < data->IndexesCount; k++)
        {
            int i = data->Indexes[k];
            CFileData* f = i < panel->Dirs->Count ? &panel->Dirs->At(i) : &panel->Files->At(i - panel->Dirs->Count);
            if (panel->TreeNameSkip(f) != 0)
            {
                SalMessageBox(parent, LoadStrU8(IDS_TREE_MOREFOLDERS), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                return FALSE; // never guessed
            }
        }
        return TRUE;
    }
    Dirs = new CFilesArray(16, 64);
    Files = new CFilesArray(16, 64);
    int* indexes = new int[data->IndexesCount > 0 ? data->IndexesCount : 1];
    if (Dirs == NULL || Files == NULL || indexes == NULL)
    {
        TRACE_E(LOW_MEMORY);
        if (indexes != NULL)
            delete[] indexes;
        return FALSE; // (low memory: a message box cannot be relied on)
    }
    Dirs->SetDeleteData(FALSE); // the names belong to the panel
    Files->SetDeleteData(FALSE);
    BOOL ok = TRUE;
    BOOL lowMem = FALSE;
    const char* prefix = NULL; // the folder part of the first item (rows of one folder share its bytes)
    for (int pass = 0; pass < 2 && ok; pass++)
    {
        for (int k = 0; k < data->IndexesCount; k++)
        {
            int i = data->Indexes[k];
            BOOL isDir = i < panel->Dirs->Count;
            if (isDir != (pass == 0))
                continue;
            CFileData* f = isDir ? &panel->Dirs->At(i) : &panel->Files->At(i - panel->Dirs->Count);
            if (prefix == NULL)
                prefix = f->Name;
            if (panel->TreeNameSkip(f) != skip || memcmp(f->Name, prefix, skip) != 0)
            {
                ok = FALSE; // another folder: never guessed
                break;
            }
            CFileData c = *f;
            c.Name = f->Name + skip;
            c.NameLen = f->NameLen - skip;
            CFilesArray* arr = isDir ? Dirs : Files;
            arr->Add(c);
            if (!arr->IsGood())
            {
                TRACE_E(LOW_MEMORY);
                lowMem = TRUE;
                ok = FALSE;
                break;
            }
            indexes[k] = isDir ? Dirs->Count - 1 : -Files->Count; // files: fixed below
        }
    }
    if (!ok)
    {
        delete[] indexes;
        if (!lowMem)
            SalMessageBox(parent, LoadStrU8(IDS_TREE_MOREFOLDERS), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    for (int k = 0; k < data->IndexesCount; k++)
        data->Indexes[k] = indexes[k] < 0 ? Dirs->Count + (-indexes[k] - 1) : indexes[k];
    delete[] indexes;
    data->Dirs = Dirs;
    data->Files = Files;
    return TRUE;
}

// Feature 119: the refusal of a pack into an archive that is one of its own sources. Before, the
// Pack dialog said only "Cannot copy a file to itself." (feature 106, Overwrite) and the other
// routes reached the packer: ZIP reported a sharing violation for the archive, 7-Zip packed the old
// archive into the new one (a Move then failed with "Delete Error (32)"). The error box names the
// archive (Name:), so the user sees which selected item to leave out; feature 155: and says that it
// is to be left out (the copy / move text "Cannot copy a file to itself." said neither).
void ShowPackIntoItselfRefusal(HWND parent, const char* archive, BOOL move, const char* caption)
{
    CALL_STACK_MESSAGE3("ShowPackIntoItselfRefusal(, %s, %d, )", archive, move);
    UNREFERENCED_PARAMETER(move);
    CFileErrorDlg(parent, caption, archive, LoadStrU8(IDS_PACKINTOITSELF), FALSE, IDD_ERROR3)
        .Execute();
}

// feature 524: how long the Pack archive name may be for the packer chosen now - see
// PackPackerTakesLongName (MAX_PATH when none is chosen)
static int PackNameLimit(int bigSize)
{
    int i = PackerConfig.GetPreferedPacker();
    return i >= 0 && i < PackerConfig.GetPackersCount() && PackPackerTakesLongName(&PackerConfig, i) ? bigSize : MAX_PATH;
}

// feature 524: how long the Unpack target may be for the unpacker chosen now - an external archiver
// takes 'bigSize' bytes (it checks the target by what it takes), a plug-in the MAX_PATH bytes of its
// interface (and when none is chosen): the interface never widened the target folder (only the
// archive name, 097) - Inbox archiver-plug-ins-extract-target-in-maxpath-bytes
static int UnpackTargetLimit(int bigSize)
{
    int i = UnpackerConfig.GetPreferedUnpacker();
    return i >= 0 && i < UnpackerConfig.GetUnpackersCount() && UnpackerConfig.GetUnpackerType(i) == CUSTOMUNPACKER_EXTERNAL
               ? bigSize
               : MAX_PATH;
}

void CFilesWindow::Pack(CFilesWindow* target, int pluginIndex, const char* pluginName, int delFilesAfterPacking)
{
    CALL_STACK_MESSAGE4("CFilesWindow::Pack(, %d, %s, %d)", pluginIndex, pluginName, delFilesAfterPacking);
    if (Files->Count + Dirs->Count == 0)
        return;

    // restore DefaultDir
    MainWindow->UpdateDefaultDir(MainWindow->GetActivePanel() == this);

    BeginStopRefresh(); // the snooper takes a break

    //---  obtain the files and directories to work with
    char subject[3 * MAX_PATH + 800]; // text for the Unpack dialog (that is being unpacked)
    char path[SAL_FIND_NAME_U8];  // AlterFileName copies a full name unbounded (feature 027; was MAX_PATH)
    BOOL nameByItem;
    CPanelTmpEnumData data;
    BOOL subDir;
    if (Dirs->Count > 0)
        subDir = (strcmp(Dirs->At(0).Name, "..") == 0);
    else
        subDir = FALSE;
    data.IndexesCount = GetSelCount();
    char expanded[MAX_PATH + 600];
    int files = 0;             // number of selected files
    if (data.IndexesCount > 1) // valid selection
    {
        nameByItem = FALSE;
        data.Indexes = new int[data.IndexesCount];
        if (data.Indexes == NULL)
        {
            TRACE_E(LOW_MEMORY);
            EndStopRefresh(); // the snooper resumes now
            return;
        }
        else
        {
            GetSelItems(data.IndexesCount, data.Indexes);
            int i = data.IndexesCount;
            while (i--)
            {
                BOOL isDir = data.Indexes[i] < Dirs->Count;
                CFileData* f = isDir ? &Dirs->At(data.Indexes[i]) : &Files->At(data.Indexes[i] - Dirs->Count);
                if (!isDir)
                    files++;
            }
        }
        // build the subject for the dialog
        // feature 156: UTF-8 like the template it goes into (LoadStrU8 below)
        ExpandPluralFilesDirs(expanded, MAX_PATH + 100, files, data.IndexesCount - files, epfdmNormal, FALSE, TRUE);
    }
    else // take the selected file or directory
    {
        int index;
        if (data.IndexesCount == 0)
        {
            index = GetCaretIndex();
            nameByItem = TRUE; // for compatibility with Sal 2.0
        }
        else
        {
            GetSelItems(1, &index);
            nameByItem = FALSE; // for compatibility with Sal 2.0
        }

        // note about compatibility with 2.0
        // the current implementation is illogical: with a single selected item
        // Salamander behaves differently than with a single focused item, but it has one advantage:
        // the user can choose the suggested file name

        if (subDir && index == 0)
        {
            EndStopRefresh(); // the snooper resumes now
            return;           // nothing to do
        }
        else
        {
            data.Indexes = new int[1];
            if (data.Indexes == NULL)
            {
                TRACE_E(LOW_MEMORY);
                EndStopRefresh(); // the snooper resumes now
                return;
            }
            else
            {
                data.Indexes[0] = index;
                data.IndexesCount = 1;
                // build the subject for the dialog
                BOOL isDir = index < Dirs->Count;
                if (!isDir)
                    files = 1;
                CFileData* f = isDir ? &Dirs->At(index) : &Files->At(index - Dirs->Count);
                // feature 454: the item's own name (a tree row's Name is relative to the root)
                AlterFileName(path, f->Name + TreeNameSkip(f), -1, Configuration.FileNameFormat, 0, index < Dirs->Count);
                strcpy(expanded, LoadStrU8(isDir ? IDS_QUESTION_DIRECTORY : IDS_QUESTION_FILE));
            }
        }
    }
    sprintf(subject, LoadStrU8(IDS_PACKTOARCHIVE), expanded);
    CTruncatedString str;
    str.Set(subject, data.IndexesCount > 1 ? NULL : path);

    data.CurrentIndex = 0;
    data.ZIPPath = GetZIPPath();
    // feature 454 (FR-030): in a tree the items' own folder and names (see CTreeCommandProjection);
    // 'srcPath' replaces GetPath() everywhere below
    CTreeCommandProjection proj;
    if (!proj.Project(HWindow, this, &data)) // the refusal was reported
    {
        delete[] (data.Indexes);
        EndStopRefresh(); // the snooper resumes now
        return;
    }
    const char* srcPath = proj.Path(this);
    data.ArchiveDir = GetArchiveDir();
    data.SetWorkPath(srcPath); // feature 098: whole (it was cut at 259 bytes)
    data.EnumLastDir = NULL;
    data.EnumLastIndex = -1;

    //---  we are packing into a new file, ask for its name
    // feature 524: the names on the heap - an external archiver takes an archive name of any length it
    // can (it checks the name by what it takes); a plug-in keeps the MAX_PATH bytes of its interface
    // ('nameLimit' follows the packer chosen, here and in the dialog)
    CSalMaxPathBuffer fileBufBuf, fileBufAltBuf, targetPathBuf, nextFocusBuf, asideBuf, folderBuf;
    char* fileBuf = fileBufBuf.Get();       // file we will pack into
    char* fileBufAlt = fileBufAltBuf.Get(); // alternative name shown in the Pack dialog combo box
    if (fileBuf == NULL || fileBufAlt == NULL || targetPathBuf.Get() == NULL || nextFocusBuf.Get() == NULL ||
        asideBuf.Get() == NULL || folderBuf.Get() == NULL)
    {
        delete[] (data.Indexes);
        EndStopRefresh();
        return;
    }

    if (nameByItem && strlen(path) + 1 < MAX_PATH) // feature 027: inherit the item name only when it fits the MAX_PATH archive-name buffer
    {
        char* ext = strrchr(path, '.');
        if (data.Indexes[0] < data.Dirs->Count || ext == NULL) // feature 454: data.Dirs (projected in a tree); ".cvspass" is treated as an extension in Windows ...
                                                          //  if (data.Indexes[0] < Dirs->Count || ext == NULL || ext == path)
        {                                                 // subdirectory or no extension
            strcpy(fileBuf, path);
            strcat(fileBuf, ".");
        }
        else
        {
            memcpy(fileBuf, path, ext + 1 - path);
            fileBuf[ext + 1 - path] = 0;
        }
    }
    else
    {
        // build the default archive name (the name of the items' folder)
        const char* end = srcPath + strlen(srcPath);
        if (end > srcPath && *(end - 1) == '\\')
            end--;
        const char* dir = end;
        char root[SAL_ROOT_PATH_SIZE];
        GetRootPath(root, srcPath, _countof(root));
        const char* min = srcPath + strlen(root);
        while (dir > min && *(dir - 1) != '\\')
            dir--;
        if (dir < end && (end - dir) + 20 < MAX_PATH) // feature 097: the folder name must fit with the dot and the extension (was unbounded)
        {
            memcpy(fileBuf, dir, end - dir);
            fileBuf[end - dir] = '.';
            fileBuf[end - dir + 1] = 0;
        }
        else
            strcpy(fileBuf, LoadStrU8(IDS_NEW_ARCHIVE));
    }

    if (pluginIndex != -1)
    {
        int i;
        for (i = 0; i < PackerConfig.GetPackersCount(); i++)
        {
            if (PackerConfig.GetPackerType(i) == -pluginIndex - 1)
            {
                PackerConfig.SetPreferedPacker(i);
                break;
            }
        }
        if (i == PackerConfig.GetPackersCount()) // the requested plugin was not found
        {
            // plugin metadata is UTF-8 (feature 052) - compose with the UTF-8 template
            sprintf(subject, LoadStrU8(IDS_PLUGINPACKERNOTFOUND), pluginName);
            SalMessageBox(HWindow, subject, LoadStrU8(IDS_PACKTITLE), MB_OK | MB_ICONEXCLAMATION);
            delete[] (data.Indexes);
            EndStopRefresh(); // the snooper resumes now
            return;
        }
    }

    // if no preferred packer is set, choose the first one so users do not stare at an empty combo box
    // (feature 084: also when the preferred one is hidden because its archiver is not installed)
    PackerConfig.SetPreferedPacker(PackerConfig.GetOfferedPreferedPacker());
    if (PackerConfig.GetPreferedPacker() != -1) // necessary even after Set (it might have failed -> still returns -1)
        strcat(fileBuf, PackerConfig.GetPackerExt(PackerConfig.GetPreferedPacker()));
    int nameLimit = PackNameLimit(fileBufBuf.Size()); // feature 524

    strcpy(fileBufAlt, fileBuf);

    if (target->Is(ptDisk))
    {
        // based on the configuration adjust one of the paths so it goes to the target panel
        char* buff = Configuration.UseAnotherPanelForPack ? fileBuf : fileBufAlt;

        if (Configuration.UseAnotherPanelForPack)
            target->UserWorkedOnThisPath = TRUE; // default action = work with the path in the target panel

        // feature 454 (FR-033): a tree panel's target is its focused folder (the panel path elsewhere);
        // feature 524: as long as the packer's name may be (was MAX_PATH bytes)
        char* targetPath = targetPathBuf.Get();
        if (target->TreeTargetFolder(targetPath, nameLimit))
        {
            int l = (int)strlen(targetPath);
            if (l > 0 && targetPath[l - 1] == '\\')
                l--;
            int ll = (int)strlen(buff);
            if (l + 2 + ll < nameLimit)
            {
                memmove(buff + l + 1, buff, ll + 1);
                buff[l] = '\\';
                memcpy(buff, targetPath, l);
            }
        }
    }

    // if no item is selected, choose the focused item and store its name
    CSalHeapString temporarySelected; // feature 163: the whole name (a cut one stayed selected)
    SelectFocusedItemAndGetName(temporarySelected);

    if (delFilesAfterPacking == 1)
        PackerConfig.Move = TRUE;
    if (delFilesAfterPacking == 0 || // Petr: changed default - user must always enable deletion, it is too risky
        delFilesAfterPacking == 2)
    {
        PackerConfig.Move = FALSE;
    }

    BOOL first = TRUE;
    // feature 176: "Overwrite" moves the existing archive aside to this name (a temporary name in its
    // folder) instead of deleting it; it is deleted once the new archive was made, and put back when
    // the pack fails or is cancelled - the core deleted it before packing, a failed pack lost it
    char* overwriteAside = asideBuf.Get(); // feature 524: beside an archive of any length

_PACK_AGAIN:
    overwriteAside[0] = 0;

    CPackDialog dlg(HWindow, fileBuf, fileBufAlt, &str, &PackerConfig, fileBufBuf.Size());

    // Since Windows Vista Microsoft introduced an odd behavior: quick rename selects only the name without the dot and extension
    // the same code is in another place as well
    int selectionEnd = -1;
    if (first)
    {
        if (!Configuration.QuickRenameSelectAll)
        {
            const char* dot = strrchr(fileBuf, '.');
            if (dot != NULL && dot > fileBuf) // although ".cvspass" is technically an extension in Windows, Explorer selects the entire name, so we do the same
                                              //    if (dot != NULL)
                selectionEnd = (int)(dot - fileBuf);
            dlg.SetSelectionEnd(selectionEnd);
        }
        first = FALSE; // after an error we get the full filename, so select it entirely
    }

    if (dlg.Execute() == IDOK)
    {
        UpdateWindow(MainWindow->HWindow);
        nameLimit = PackNameLimit(fileBufBuf.Size()); // feature 524: the packer chosen in the dialog
        //--- adjust the archive name to its full form
        int errTextID;
        BOOL empty = FALSE;
        char* nextFocus = nextFocusBuf.Get(); // a relative name is copied here whole
        nextFocus[0] = 0;
        // feature 317: a relative archive name keeps its leading spaces (as Unpack's target, 316) - the
        // item ' report' offers ' report.zip'; trimmed, it packed into another archive 'report.zip'.
        // A name of spaces and dots only (' ..') is refused: trimmed it meant a folder (no archive was
        // made), kept the packer would create a file literally named ' ..'. Feature 318: the same for
        // every last part the file system would not keep as typed - a trailing dot or space
        // ('report.', 'report.zip ') or a device name ('CON.zip'): the packers write through \\?\,
        // so such a file was created literally and ordinary programs could not open or delete it.
        // An archive already named so (FileExists goes through \\?\, so 'report' never stands for
        // 'report.') is added to or overwritten as before - nothing new is created. Feature 319: a ':'
        // in the last part ('report:zip') is always refused - NTFS made it an empty file 'report' with
        // the archive hidden in its data stream 'zip.zip' (also when 'report' or the stream existed)
        BOOL nameOk = SalGetFullName(fileBuf, &errTextID, Is(ptDisk) ? srcPath : NULL, nextFocus, NULL, nameLimit, TRUE, nextFocusBuf.Size());
        if (nameOk && (SalPackNameHasStreamColon(fileBuf) || (SalPackNameIsNotKeptAsTyped(fileBuf) && !FileExists(fileBuf))))
        {
            errTextID = IDS_PATHISINVALID;
            nameOk = FALSE;
        }
        if (nameOk)
        {
            // feature 119: the existing archive is one of the files to be packed (selected, or inside a
            // selected folder) - refused before the "Add or Overwrite?" question, whose every answer
            // would fail: Overwrite deleted a source (106), Add read the archive into itself (ZIP: a
            // sharing violation; 7-Zip: the old archive inside the new one). Nothing is touched; the
            // dialog comes back - leave the archive out of the selection
            if (PackArchiveIsSelectedSource(fileBuf, srcPath, &data))
            {
                ShowPackIntoItselfRefusal(HWindow, fileBuf, PackerConfig.Move, LoadStrU8(IDS_PACKTITLE));
                goto _PACK_AGAIN;
            }

            //---  searching for a directory link in the packing source; cannot be combined with "delete files after packing"
            BOOL performPack = TRUE;
            if (PackerConfig.Move)
            {
                // feature 099: the scan is shared with F6 and drag & drop into an archive
                int scan = ScanMoveSelectionForDirLinks(HWindow, &data, srcPath, LoadStrU8(IDS_PACKTITLE));
                if (scan == 1) // a link, or not everything checked: the message was shown
                {
                    PackerConfig.Move = FALSE;
                    goto _PACK_AGAIN;
                }
                if (scan == 2) // user canceled loading (ESC pressed or closed the wait window)
                    performPack = FALSE;
            }

            //--- confirmation for adding (updating) to an existing archive
            if (performPack && Configuration.CnfrmAddToArchive && FileExists(fileBuf))
            {
                BOOL dontShow = !Configuration.CnfrmAddToArchive;

                char filesDirs[200];
                ExpandPluralFilesDirs(filesDirs, 200, files, data.IndexesCount - files, epfdmNormal, FALSE, TRUE);

                char buff[3 * MAX_PATH];
                sprintf(buff, LoadStrU8(IDS_CONFIRM_ADDTOARCHIVE), "%s", filesDirs);

                char* namePart = strrchr(fileBuf, '\\');
                if (namePart != NULL)
                    namePart++;
                else
                    namePart = fileBuf;
                CTruncatedString str2;
                str2.Set(buff, namePart);

                char alias[200];
                sprintf(alias, "%d\t%s\t%d\t%s",
                        DIALOG_YES, LoadStrU8(IDS_CONFIRM_ADDTOARCHIVE_ADD),
                        DIALOG_NO, LoadStrU8(IDS_CONFIRM_ADDTOARCHIVE_OVER));
                CMessageBox msgBox(HWindow,
                                   MSGBOXEX_YESNOCANCEL | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_ICONQUESTION | MSGBOXEX_SILENT | MSGBOXEX_HINT,
                                   LoadStrU8(IDS_QUESTION),
                                   &str2,
                                   LoadStrU8(IDS_CONFIRM_ADDTOARCHIVE_NOASK),
                                   &dontShow,
                                   NULL, 0, NULL, alias, NULL, NULL);
                int msgBoxRed = msgBox.Execute();
                performPack = (msgBoxRed == IDYES);
                BOOL overwriteNotDone = FALSE; // feature 106: refused or failed "Overwrite"
                if (msgBoxRed == IDNO) // OVERWRITE
                {
                    // feature 106: the existing archive is one of the files to be packed - deleting it
                    // would delete a source before it is read; refused, nothing is touched (feature
                    // 119 refuses this before the question - kept for a selection that changed meanwhile)
                    if (PackArchiveIsSelectedSource(fileBuf, srcPath, &data))
                    {
                        ShowPackIntoItselfRefusal(HWindow, fileBuf, PackerConfig.Move, LoadStrU8(IDS_ERROROVERWRITINGFILE));
                        overwriteNotDone = TRUE;
                        // fall through to _PACK_AGAIN
                    }
                    else
                    {
                        // feature 176: aside, not deleted (see overwriteAside)
                        // feature 524: the archive's folder whole (lstrcpyn cut it at MAX_PATH bytes)
                        char* folder = folderBuf.Get();
                        strcpy(folder, fileBuf); // both buffers are SAL_MAX_PATH_UTF8 bytes
                        char* lastBackslash = strrchr(folder, '\\');
                        if (lastBackslash != NULL)
                            *(lastBackslash + 1) = 0;
                        BOOL aside = lastBackslash != NULL &&
                                     SalGetTempFileName(folder, "arc", overwriteAside, TRUE, asideBuf.Size());
                        if (aside && !SalMoveFileEx(fileBuf, overwriteAside, MOVEFILE_REPLACE_EXISTING))
                        {
                            DWORD moveErr = GetLastError();
                            SalDeleteFile(overwriteAside); // the empty name reserved above
                            SetLastError(moveErr);
                            aside = FALSE;
                        }
                        if (!aside)
                        {
                            DWORD err;
                            err = GetLastError();
                            overwriteAside[0] = 0;
                            SalMessageBox(HWindow, GetErrorText(err), LoadStrU8(IDS_ERROROVERWRITINGFILE), MB_OK | MB_ICONEXCLAMATION);
                            overwriteNotDone = TRUE;
                            // fall through to _PACK_AGAIN
                        }
                        else
                            performPack = TRUE;
                    }
                }
                // feature 106 (review N2): "without asking next time" is not stored when the Overwrite
                // it came with was refused or failed - the next pack would silently Add instead
                if (!overwriteNotDone)
                    Configuration.CnfrmAddToArchive = !dontShow;
                if (!performPack)
                    goto _PACK_AGAIN;
            }

            //---  actual packing
            if (performPack)
            {
                if (!SalSetCurrentDirectoryU8(srcPath)) // UTF-8 (the A call set no folder with letters outside the code page)
                    SetCurrentDirectoryToSystem();
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                BOOL packed = PackerConfig.ExecutePacker(this, fileBuf, PackerConfig.Move, srcPath,
                                                         PanelEnumDiskSelection, &data);
                if (overwriteAside[0] != 0) // feature 176: the archive "Overwrite" moved aside
                {
                    // what is at the archive's name decides, not only the packer's answer: a pack
                    // can succeed without an archive (nothing to pack), and a Move can fail after
                    // sources were already moved into the new archive (a source that could not be
                    // deleted, RAR's warning exit code) - such an archive is never deleted
                    BOOL newArchive = SalGetFileAttributes(fileBuf) != INVALID_FILE_ATTRIBUTES;
                    if (packed && newArchive) // replaced: the old archive goes
                    {
                        ClearReadOnlyAttr(overwriteAside); // so it can be deleted...
                        if (!SalDeleteFile(overwriteAside))
                            TRACE_E("Pack: unable to delete the overwritten archive kept as " << overwriteAside);
                    }
                    else if (newArchive && PackerConfig.Move) // failed Move: both archives stay
                        PackErrorHandler(HWindow, IDS_PACKERR_UNABLETOREN, overwriteAside, fileBuf);
                    else // no new archive, or a failed copy (no source touched): the old one back
                    {
                        if (newArchive)
                        {
                            ClearReadOnlyAttr(fileBuf);
                            SalDeleteFile(fileBuf);
                        }
                        if (!SalMoveFileEx(overwriteAside, fileBuf, 0))
                            PackErrorHandler(HWindow, IDS_PACKERR_UNABLETOREN, overwriteAside, fileBuf);
                    }
                    overwriteAside[0] = 0;
                }
                if (packed)
                { // packing succeeded
                    // if (nextFocus[0] != 0) strcpy(NextFocusName, nextFocus);
                    FocusFirstNewItem = TRUE; // focus also archives renamed by a plugin (e.g. SFX -> archive.exe)

                    SetSel(FALSE, -1, TRUE);                        // explicit redraw
                    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                }
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                SetCurrentDirectoryToSystem();

                //---  refresh directories that are not automatically refreshed
                // changes in the directory where the new archive is located
                CutDirectory(fileBuf); // may fail, but we do not handle this case (an extra refresh is harmless)
                MainWindow->PostChangeOnPathNotification(fileBuf, FALSE);
                // moving from disk to archive -> also a change on disk (files/directories removed)
                if (PackerConfig.Move)
                {
                    // changes in the current directory in the panel including its subdirectories
                    MainWindow->PostChangeOnPathNotification(srcPath, TRUE);
                }
            }
        }
        else
        {
            SalMessageBox(HWindow, LoadStrU8(errTextID), LoadStrU8(IDS_PACKTITLE), MB_OK | MB_ICONEXCLAMATION);
            goto _PACK_AGAIN;
        }
    }

    // if we selected an item, deselect it again
    UnselectItemWithName(temporarySelected.Text());

    UpdateWindow(MainWindow->HWindow);
    delete[] (data.Indexes);

    //---  if any Salamander window is active, suspend mode ends
    EndStopRefresh();
}

void CFilesWindow::Unpack(CFilesWindow* target, int pluginIndex, const char* pluginName, const char* unpackMask)
{
    CALL_STACK_MESSAGE4("CFilesWindow::Unpack(, %d, %s, %s)", pluginIndex, pluginName, unpackMask);

    // restore DefaultDir
    MainWindow->UpdateDefaultDir(MainWindow->GetActivePanel() == this);

    int i = GetCaretIndex();
    if (i >= Dirs->Count && i < Dirs->Count + Files->Count)
    {
        BeginStopRefresh();

        CFileData* file = &Files->At(i - Dirs->Count);
        // feature 524: the target on the heap - an external archiver takes a target of any length
        // Windows opens (it checks it by what the archiver takes); a plug-in keeps the MAX_PATH bytes
        // of its interface ('pathLimit' follows the unpacker chosen, below and in the dialog)
        CSalMaxPathBuffer pathBuf, pathAltBuf, targetPathBuf, nextFocusBuf, newDirBuf;
        char* path = pathBuf.Get();
        char* pathAlt = pathAltBuf.Get(); // alternate path displayed in the UnPack dialog combo box
        if (path == NULL || pathAlt == NULL || targetPathBuf.Get() == NULL || nextFocusBuf.Get() == NULL ||
            newDirBuf.Get() == NULL)
        {
            EndStopRefresh();
            return;
        }
        char mask[MAX_PATH];
        char subject[3 * MAX_PATH + 800];
        path[0] = 0;
        pathAlt[0] = 0;
        char* ownName = file->Name + TreeNameSkip(file);

        // the unpacker offered first (feature 524: before the defaults - their limit follows it)
        if (pluginIndex != -1)
        {
            int i2;
            for (i2 = 0; i2 < UnpackerConfig.GetUnpackersCount(); i2++)
            {
                if (UnpackerConfig.GetUnpackerType(i2) == -pluginIndex - 1)
                {
                    UnpackerConfig.SetPreferedUnpacker(i2);
                    break;
                }
            }
            if (i2 == UnpackerConfig.GetUnpackersCount()) // requested plugin not found
            {
                // plugin metadata is UTF-8 (feature 052) - compose with the UTF-8 template
                sprintf(subject, LoadStrU8(IDS_PLUGINUNPACKERNOTFOUND), pluginName);
                SalMessageBox(HWindow, subject, LoadStrU8(IDS_ERRORUNPACK), MB_OK | MB_ICONEXCLAMATION);
                EndStopRefresh(); // the snooper resumes now
                return;
            }
        }
        else // choose the unpacker based on the extension
        {
            CMaskGroup tmpmask;
            // if none is preferred, pick the first one (so users do not stare at an empty combo box)
            // (feature 084: also when the preferred one is hidden because its archiver is not installed)
            UnpackerConfig.SetPreferedUnpacker(UnpackerConfig.GetOfferedPreferedUnpacker());
            if (UnpackerConfig.GetPreferedUnpacker() != -1)
            {
                tmpmask.SetMasksString(UnpackerConfig.GetUnpackerExt(UnpackerConfig.GetPreferedUnpacker()), TRUE);
            }
            else
            {
                tmpmask.SetMasksString("", TRUE);
            }
            int errpos = 0;
            tmpmask.PrepareMasks(errpos);
            if (!tmpmask.AgreeMasks(ownName, file->Ext))
            {
                int i2;
                for (i2 = 0; i2 < UnpackerConfig.GetUnpackersCount(); i2++)
                {
                    if (!UnpackerConfig.IsUnpackerOffered(i2))
                        continue; // feature 084: its archiver is not installed
                    tmpmask.SetMasksString(UnpackerConfig.GetUnpackerExt(i2), TRUE);
                    tmpmask.PrepareMasks(errpos);
                    if (tmpmask.AgreeMasks(ownName, file->Ext))
                    {
                        UnpackerConfig.SetPreferedUnpacker(i2);
                        break;
                    }
                }
            }
        }
        int pathLimit = UnpackTargetLimit(pathBuf.Size());

        if (target->Is(ptDisk))
        {
            // feature 315: a panel path the target cannot hold is left out (the entry stays empty,
            // as for a non-disk panel) - never offered cut (a cut path is another folder: the files
            // were unpacked into it); feature 454 (FR-033): a tree panel's target is its focused
            // folder (the panel path elsewhere); feature 524: 'pathLimit' (was MAX_PATH bytes)
            char* targetPath = targetPathBuf.Get();
            const char* tgt = target->TreeTargetFolder(targetPath, pathLimit) ? targetPath : NULL;
            if (Configuration.UseAnotherPanelForUnpack)
            {
                target->UserWorkedOnThisPath = TRUE; // default action = work with the path in the target panel
                if (!SalUnpackDefaultCopy(tgt, path, pathLimit))
                    TRACE_I("CFilesWindow::Unpack(): the other panel's path is too long to offer");
            }
            else
            {
                if (!SalUnpackDefaultCopy(tgt, pathAlt, pathLimit))
                    TRACE_I("CFilesWindow::Unpack(): the other panel's path is too long to offer");
            }
        }
        // feature 454 (FR-030): in a tree the archive's own folder and name (a tree row's Name is its
        // path relative to the root); 'arcFolder' replaces GetPath() and 'ownName' file->Name below
        CSalPathBuf arcFolder;
        {
            char* folderBuf = (char*)malloc(SAL_MAX_PATH_UTF8);
            BOOL folderOk = folderBuf != NULL && TreeItemFolder(file, folderBuf, SAL_MAX_PATH_UTF8) &&
                            arcFolder.Set(folderBuf);
            if (folderBuf != NULL)
                free(folderBuf);
            if (!folderOk)
            {
                SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORUNPACK), MB_OK | MB_ICONEXCLAMATION);
                EndStopRefresh();
                return;
            }
        }
        CSalPathBuf focusPrefix; // the archive's folder part in a tree ("src\app\"; "" elsewhere)
        if (!focusPrefix.Set(file->Name, TreeNameSkip(file)))
        {
            TRACE_E(LOW_MEMORY);
            EndStopRefresh();
            return;
        }
        char fileName[SAL_FIND_NAME_U8]; // AlterFileName copies a full name unbounded (feature 027; was MAX_PATH)
        AlterFileName(fileName, ownName, -1, Configuration.FileNameFormat, 0, FALSE);
        int subdirNameLen = 0; // feature 315: the subfolder's name length (0 = no subfolder asked)
        if (Configuration.UseSubdirNameByArchiveForUnpack)
        {
            // the name without ".ext", never past the altered name
            int nameLen = (int)(file->Ext - ownName) - (*file->Ext == 0 ? 0 : 1);
            if (nameLen > (int)strlen(fileName))
                nameLen = (int)strlen(fileName);
            subdirNameLen = nameLen;
            int i2;
            for (i2 = 0; i2 < 2; i2++) // for path and pathAlt
            {
                // feature 315: with its subfolder, or the path left out and the name alone (a
                // subfolder next to the archive) - never the bare path (it unpacked straight into
                // the other panel's folder)
                if (!SalUnpackDefaultAddSubdir((i2 == 0) ? path : pathAlt, pathLimit, fileName, nameLen))
                    TRACE_I("CFilesWindow::Unpack(): too long path to add archive name, the path is left out");
            }
        }
        if (unpackMask == NULL)
            strcpy(mask, "*.*");
        else if (!SalUnpackDefaultCopy(unpackMask, mask, MAX_PATH)) // feature 315: whole or the default
        {
            TRACE_E("CFilesWindow::Unpack(): the plugin's unpack mask is too long, offering *.*");
            strcpy(mask, "*.*");
        }
        CTruncatedString str;
        str.Set(LoadStrU8(IDS_UNPACKARCHIVE), fileName);

        BOOL delArchiveWhenDone = FALSE;
    DO_AGAIN:

        if (CUnpackDialog(HWindow, path, pathAlt, mask, &str, &UnpackerConfig, &delArchiveWhenDone,
                          pathBuf.Size())
                .Execute() == IDOK)
        {
            UpdateWindow(MainWindow->HWindow);
            pathLimit = UnpackTargetLimit(pathBuf.Size()); // the unpacker chosen in the dialog
            //--- adjust the archive name to its full form
            int errTextID;
            char* nextFocus = nextFocusBuf.Get(); // a relative name is copied here whole
            nextFocus[0] = 0;
            const char* text = NULL;
            // feature 316: a relative target keeps its leading spaces (as Copy/Move targets do) - the
            // archive ' ssss.zip' offers ' ssss'; trimmed, it unpacked into another folder 'ssss'.
            // A new folder starting with a space is refused by CheckAndCreateDirectory below.
            if (!SalGetFullName(path, &errTextID, Is(ptDisk) ? arcFolder.Get() : NULL, nextFocus, NULL, pathLimit, TRUE, nextFocusBuf.Size()))
            {
                if (errTextID == IDS_EMPTYNAMENOTALLOWED)
                {
                    // an empty target = next to the archive; feature 315: a panel path that does not
                    // fit the target is refused (it was cut: unpacked into another folder), so is a
                    // subfolder name that does not fit even alone (unpacked without it)
                    if (!SalUnpackEmptyTarget(arcFolder.Get(), subdirNameLen, path, pathLimit))
                        text = LoadStrU8(IDS_TOOLONGPATH);
                }
                else
                    text = LoadStrU8(errTextID);
            }
            if (text == NULL)
            {
                // feature 097: the archive's full name on the heap (it was built in 'subject',
                // char[MAX_PATH + 100], without a bound: an overrun from a folder of about 360 bytes)
                CSalPathBuf arcName;
                if (!arcName.Set(arcFolder.Get()) || !arcName.AppendComponent(ownName))
                {
                    TRACE_E(LOW_MEMORY);
                    EndStopRefresh();
                    return;
                }
                char* newDir = newDirBuf.Get(); // CheckAndCreateDirectory writes a full path here
                BeginNewUnpackFolders();
                BOOL created, givenUp;
                {
                    CPackAnswering answering(path); // feature 559: a server that does not answer can be given up
                    CSalAnswering::SetFolderMade(NewUnpackFolderMade());
                    created = CheckAndCreateDirectory(path, NULL, TRUE, NULL, 0, newDir, FALSE, TRUE);
                    givenUp = CSalAnswering::IsGivenUp();
                }
                if (created && !givenUp)
                {
                    // launch the unpacker
                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                    CDynamicStringImp archiveVolumes;
                    if (!UnpackerConfig.ExecuteUnpacker(MainWindow->HWindow, this, arcName.Get(), mask,
                                                        path, delArchiveWhenDone,
                                                        delArchiveWhenDone ? &archiveVolumes : NULL))
                    {
                        RemoveNewUnpackFolders();
                    }
                    else // unpacking succeeded (no Cancel, Skip may have occurred)
                    {
                        if (delArchiveWhenDone && archiveVolumes.Length > 0)
                        {
                            char* name = archiveVolumes.Text;
                            BOOL skipAll = FALSE;
                            do
                            {
                                if (*name != 0)
                                {
                                    while (1)
                                    {
                                        ClearReadOnlyAttr(name); // allow deletion of read-only files too
                                        if (!SalDeleteFile(name) && !skipAll)
                                        {
                                            DWORD err = GetLastError();
                                            if (err == ERROR_FILE_NOT_FOUND)
                                                break; // if the user already managed to delete the file, all is OK
                                            int res = (int)CFileErrorDlg(MainWindow->HWindow, LoadStrU8(IDS_ERRORDELETINGFILE), name, GetErrorText(err)).Execute();
                                            if (res == IDB_SKIPALL)
                                                skipAll = TRUE;
                                            if (res == IDB_SKIPALL || res == IDB_SKIP)
                                                break;           // skip
                                            if (res == IDCANCEL) // cancel
                                            {
                                                name = archiveVolumes.Text + archiveVolumes.Length - 1;
                                                nextFocus[0] = 0; // keep the cursor on the archive, do not jump to the directory with the unpacked archive
                                                break;
                                            }
                                            // let IDRETRY attempt the next loop iteration
                                        }
                                        else
                                            break; // deleted
                                    }
                                }
                                name = name + strlen(name) + 1;
                            } while (name - archiveVolumes.Text < archiveVolumes.Length);
                        }
                        // feature 454: in a tree the focus name is relative to the root (the archive's
                        // folder part + the new folder); one that does not fit is not focused
                        int focusSkip = focusPrefix.Length();
                        if (nextFocus[0] != 0 && focusSkip + (int)strlen(nextFocus) < SAL_FIND_NAME_U8)
                        {
                            memcpy(NextFocusName, focusPrefix.Get(), focusSkip);
                            strcpy(NextFocusName + focusSkip, nextFocus);
                            PostMessage(HWindow, WM_USER_DONEXTFOCUS, 0, 0); // it is a directory, must be
                        }
                    }
                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

                    //---  refresh directories that are not automaticallyrefreshed
                    // change in the directory containing the archive (should not happen during unpack,
                    // but refresh anyway)
                    MainWindow->PostChangeOnPathNotification(arcFolder.Get(), FALSE);
                    if (newDir[0] != 0) // some new subdirectories were created along the path
                    {
                        CutDirectory(newDir); // should always work (path to the first newly created directory)
                        // changes in the directory where the first new subdirectory was created
                        MainWindow->PostChangeOnPathNotification(newDir, TRUE);
                    }
                    else
                    {
                        // changes in the directory where files were unpacked
                        MainWindow->PostChangeOnPathNotification(path, TRUE);
                    }
                }
                else if (givenUp)
                    RemoveNewUnpackFolders();
                else
                {
                    if (newDir[0] != 0)
                    {
                        CutDirectory(newDir); // should always work (path to the first newly created directory)

                        //---  refresh directories that are not automatically refreshed
                        // if creating directories failed, report changes immediately (the user may
                        // choose a completely different path next time); the newly created path is kept (almost dead code)
                        MainWindow->PostChangeOnPathNotification(newDir, TRUE);
                    }
                    goto DO_AGAIN;
                }
            }
            else
            {
                SalMessageBox(HWindow, text, LoadStrU8(IDS_ERRORUNPACK), MB_OK | MB_ICONEXCLAMATION);
                goto DO_AGAIN;
            }
        }
        UpdateWindow(MainWindow->HWindow);

        //---  if any Salamander window is active, suspend mode ends
        EndStopRefresh();
    }
}

// countSizeMode - 0 normal calculation, 1 for the selected item, 2 for all subdirectories
void CFilesWindow::CalculateOccupiedZIPSpace(int countSizeMode)
{
    CALL_STACK_MESSAGE2("CFilesWindow::CalculateOccupiedZIPSpace(%d)", countSizeMode);
    if (Is(ptZIPArchive) && (ValidFileData & VALID_DATA_SIZE)) // only if CFileData::Size is valid (sizes defined via plugin data are unlikely for archives, so we ignore them here for now)
    {
        BeginStopRefresh(); // the snooper will wait

        TDirectArray<CQuadWord> sizes(200, 400);
        CQuadWord totalSize(0, 0); // calculated size
        int files = 0;
        int dirs = 0;

        int selIndex = -1;
        BOOL upDir;
        if (Dirs->Count > 0)
            upDir = (strcmp(Dirs->At(0).Name, "..") == 0);
        else
            upDir = FALSE;
        int count = GetSelCount();
        if (countSizeMode == 0 && count != 0 || countSizeMode == 2) // valid selection
        {
            if (countSizeMode == 2)
                count = Dirs->Count - (upDir ? 1 : 0);
            int* indexes = new int[count];
            if (indexes == NULL)
            {
                TRACE_E(LOW_MEMORY);
                EndStopRefresh(); // the snooperresumes now
                return;
            }
            else
            {
                if (countSizeMode == 2)
                {
                    int i = (upDir ? 1 : 0);
                    int j;
                    for (j = 0; j < count; j++)
                        indexes[j] = i++;
                }
                else
                    GetSelItems(count, indexes);
                int i = count;
                while (i--)
                {
                    CFileData* f = (indexes[i] < Dirs->Count) ? &Dirs->At(indexes[i]) : &Files->At(indexes[i] - Dirs->Count);
                    if (indexes[i] < Dirs->Count)
                    {
                        f->SizeValid = 1;
                        f->Size = GetArchiveDir()->GetDirSize(GetZIPPath(), f->Name, &dirs, &files, &sizes);
                        totalSize += f->Size;
                        dirs++;
                    }
                    else
                    {
                        sizes.Add(f->Size); // adding errors are handled only in the output dialog
                        totalSize += f->Size;
                        files++;
                    }
                }
            }
            delete[] (indexes);
        }
        else // take the selected file or directory
        {
            selIndex = GetCaretIndex();
            if (upDir && selIndex == 0)
            {
                EndStopRefresh(); // the snooper resumes now
                return;           // nothing to do
            }
            else
            {
                if (countSizeMode == 0)
                {
                    SetSel(TRUE, selIndex);
                    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
                }
                CFileData* f = (selIndex < Dirs->Count) ? &Dirs->At(selIndex) : &Files->At(selIndex - Dirs->Count);
                if (selIndex < Dirs->Count)
                {
                    f->SizeValid = 1;
                    f->Size = GetArchiveDir()->GetDirSize(GetZIPPath(), f->Name, &dirs, &files, &sizes);
                    totalSize += f->Size;
                    dirs++;
                }
                else
                {
                    sizes.Add(f->Size); // adding errors are handled only in the output dialog
                    totalSize += f->Size;
                    files++;
                }
            }
        }

        // sort if we counted over more than one selected directory or over all of them
        if (((countSizeMode == 0 && dirs > 1) || countSizeMode == 2) && SortType == stSize)
        {
            ChangeSortType(stSize, FALSE, TRUE);
        }
        RefreshListBox(-1, -1, FocusedIndex, FALSE, FALSE); // recalculate column widths
        if (countSizeMode == 0)
        {
            CSizeResultsDlg(HWindow, totalSize, CQuadWord(-1, -1), CQuadWord(-1, -1),
                            files, dirs, &sizes)
                .Execute();
            //      CZIPSizeResultsDlg(HWindow, totalSize, files, dirs).Execute();
        }
        if (selIndex != -1 && countSizeMode == 0)
        {
            SetSel(FALSE, selIndex);
            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
        }
        RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
        UpdateWindow(MainWindow->HWindow);

        EndStopRefresh(); // the snooper resumes now
    }
}

void CFilesWindow::AcceptChangeOnPathNotification(const char* path, BOOL includingSubdirs)
{
    CALL_STACK_MESSAGE3("CFilesWindow::AcceptChangeOnPathNotification(%s, %d)",
                        path, includingSubdirs);

    BOOL refresh = FALSE;
    // feature 454: a tree whose subtree watch was refused watches its root alone - the changes below
    // it come only from here (review 6)
    BOOL treeOnly = AutomaticRefresh && !GetNetworkDrive() && Is(ptDisk) && IsTreeActive() && SnoopSubtreeRefused;
    if ((Is(ptDisk) || Is(ptZIPArchive)) && (!AutomaticRefresh || GetNetworkDrive() || treeOnly))
    {
        // test the equality of paths or at least their prefix (we only care about disk paths,
        // FS paths in 'path' are automatically excluded because they can never match GetPath())
        // feature 012: long-path capable so the change-refresh match compares
        // the real path, not a 260-char prefix (a false match steered the panel
        // away from a long-path directory)
        CSalHeapString path1Buf;
        CSalHeapString path2Buf;
        if (!path1Buf.Copy(path) || !path2Buf.Copy(GetPath())) // for archives this is the path to the archive
        {
            TRACE_E(LOW_MEMORY); // the paths cannot be compared: a needless refresh rather than a lost change
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t1 = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));
            PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
            return;
        }
        char* path1 = path1Buf.Get();
        char* path2 = path2Buf.Get();
        SalPathRemoveBackslash(path1);
        SalPathRemoveBackslash(path2);
        int len1 = (int)strlen(path1);
        // feature 092: path1 is the PREFIX and path2 the path; the character after the prefix is
        // read at the byte count measured on path2 (equal characters may differ in UTF-8 length)
        int n1 = 0;
        // a tree with a refused subtree watch skips only the change of its root alone (the flat watch
        // reports it); "the root or above with its subfolders" may be below it (review 7)
        refresh = !treeOnly && !includingSubdirs && SalNameEqualOrdinalCI(path1, -1, path2, -1) || // exact match
                  includingSubdirs && SalPathHasPrefixOrdinalCI(path2, path1, len1, &n1) &&        // prefix match
                      (path2[n1] == 0 || path2[n1] == '\\');
        if (Is(ptDisk) && !refresh && !treeOnly && CutDirectory(path1)) // pointless for archives
        {
            SalPathRemoveBackslash(path1);
            // on NTFS the last subdirectory timestamp also changes (unfortunately visible only after entering
            // that subdirectory, but perhaps it will be fixed eventually, so refresh proactively)
            refresh = SalNameEqualOrdinalCI(path1, -1, path2, -1);
        }
        if (!refresh && IsTreeActive())
        {
            // feature 454 (FR-038): a tree shows folders below its root - a change anywhere below it
            // (an operation reports the item's own folder) refreshes the tree
            strcpy(path1, path); // the buffer was made for it
            SalPathRemoveBackslash(path1);
            int len2 = (int)strlen(path2);
            int n2 = 0;
            refresh = SalPathHasPrefixOrdinalCI(path1, path2, len2, &n2) &&
                      (path1[n2] == '\\' || n2 > 0 && path1[n2 - 1] == '\\' && path1[n2] != 0); // a drive root "C:\"
        }
        if (refresh)
        {
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t1 = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));
            PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
        }
    }
    else
    {
        if (Is(ptPluginFS) && GetPluginFS()->NotEmpty()) // send notification to the FS
        {
            // the EnterPlugin+LeavePlugin section must be exposed up to here (not wrapped inside the interface)
            EnterPlugin();
            GetPluginFS()->AcceptChangeOnPathNotification(GetPluginFS()->GetPluginFSName(), path, includingSubdirs);
            LeavePlugin();
        }
    }

    if (Is(ptDisk) && !refresh &&           // only disks have free space (archives do not and FS is handled elsewhere)
        HasTheSameRootPath(path, GetPath()) // same root -> possible change in free disk space size

        /* && (!AutomaticRefresh ||  // commented out because notifications do not arrive for subdirectory changes on auto-refreshed paths causing the free space info to remain invalid
       !IsTheSamePath(path, GetPath()))*/
        ) // this path is not monitored for changes -> refresh will definitely not arrive
    {
        RefreshDiskFreeSpace(TRUE, TRUE);
    }
}

void CFilesWindow::IconOverlaysChangedOnPath(const char* path)
{
    //  if ((int)(GetTickCount() - NextIconOvrRefreshTime) < 0)
    //    TRACE_I("CFilesWindow::IconOverlaysChangedOnPath: skipping notification for: " << path);
    if ((int)(GetTickCount() - NextIconOvrRefreshTime) >= 0 &&             // refresh of icon overlays occurs at NextIconOvrRefreshTime; before that it makes no sense to track changes
        !IconOvrRefreshTimerSet && !NeedIconOvrRefreshAfterIconsReading && // icon overlay refresh not scheduled yet
        Configuration.EnableCustomIconOverlays && Is(ptDisk) &&
        (UseSystemIcons || UseThumbnails) && IconCache != NULL &&
        SalPathEqualOrdinalCI(path, GetPath()))
    {
        DWORD elapsed = GetTickCount() - LastIconOvrRefreshTime;
        if (elapsed < ICONOVR_REFRESH_PERIOD) // wait before the next icon overlay refresh so we do not refresh too often
        {
            // TRACE_I("CFilesWindow::IconOverlaysChangedOnPath: setting timer for refresh");
            if (SetTimer(HWindow, IDT_ICONOVRREFRESH, max(200, ICONOVR_REFRESH_PERIOD - elapsed), NULL))
            {
                IconOvrRefreshTimerSet = TRUE;
                return;
            }
            // if the timer fails, attempt an immediate refresh...
        }
        // try to refresh immediately (as long as it didn't come too soon after the previous one)
        if (!IconCacheValid) // perform after icons finish loading (they may or may not load correctly)
        {
            // TRACE_I("CFilesWindow::IconOverlaysChangedOnPath: delaying refresh till end of reading of icons");
            NeedIconOvrRefreshAfterIconsReading = TRUE;
        }
        else // refresh immediately
        {
            // TRACE_I("CFilesWindow::IconOverlaysChangedOnPath: doing refresh: sleeping icon reader");
            SleepIconCacheThread();
            WaitOneTimeBeforeReadingIcons = 200; // during this time the icon reader waits before starting overlay loading; subsequent notifications from Tortoise SVN within 200 ms can be ignored
            LastIconOvrRefreshTime = GetTickCount();
            NextIconOvrRefreshTime = LastIconOvrRefreshTime + WaitOneTimeBeforeReadingIcons;
            WakeupIconCacheThread();
            // TRACE_I("CFilesWindow::IconOverlaysChangedOnPath: doing refresh: icon reader is awake again");
        }
    }
}

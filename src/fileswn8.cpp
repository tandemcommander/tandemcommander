// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "cfgdlg.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "dialogs.h"
#include "snooper.h"
#include "worker.h"
#include "zip.h" // feature 383: CSalamanderDirectory (the target archive's listing)
#include "pack.h"
#include "mapi.h"
#include "salheapstr.h"   // feature 097
#include "saluncserver.h" // feature 284
#include "salarcpathspell.h" // feature 383
#include <vector>            // feature 454
#include <string>            // feature 518
#include "salshdelete.h"     // feature 518
#include "shellib.h"         // feature 542
#include "salexactpath.h"    // feature 542
#include "saldelscript.h"    // feature 542

//
// ****************************************************************************
// CFilesWindow
//

BOOL PathContainsValidComponents(char* path, BOOL cutPath)
{
    char* s = path;
    while (*s != 0)
    {
        char* slash = strchr(s, '\\');
        if (slash == NULL)
            s += strlen(s);
        else
            s = slash;
        if (s > path && (*(s - 1) <= ' ' || *(s - 1) == '.'))
        {
            if (cutPath)
                *s = 0;
            return FALSE;
        }
        if (slash != NULL)
            s++;
    }
    return TRUE;
}

// feature 518: IDS_RECYCLEBINERROR with the invalid part of the path - the whole part, on the heap
// (the paths here are no longer limited to MAX_PATH)
static void ShowRecycleBinNameError518(const char* part)
{
    const char* format = LoadStrU8(IDS_RECYCLEBINERROR);
    size_t size = strlen(format) + strlen(part) + 1;
    char* text = (char*)malloc(size);
    if (text != NULL)
    {
        _snprintf_s(text, size, _TRUNCATE, format, part);
        SalMessageBox(MainWindow->HWindow, text, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        free(text);
    }
    else
        SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_RECYCLEBINERROR), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
}

// feature 542: Esc or the Close button of the wait window during the walk of SalBuildDeleteScript
static BOOL DeleteScriptCancelled542()
{
    if (!UserWantsToCancelSafeWaitWindow())
        return FALSE;
    MSG msg; // discard the buffered ESC
    while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
        ;
    int res = SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_CANCELOPERATION), LoadStrU8(IDS_QUESTION), MB_YESNO | MB_ICONQUESTION);
    UpdateWindow(MainWindow->HWindow);
    return res == IDYES;
}

BOOL CFilesWindow::DeleteThroughRecycleBin(int* selection, int selCount, CFileData* oneFile)
{
    CALL_STACK_MESSAGE2("CFilesWindow::DeleteThroughRecycleBin(, %d,)", selCount);

    int i = 0;
    // feature 454 (FR-030): in a tree the items' own folder (all in one, FR-032) and their own names;
    // the whole folder is checked for components the Recycle Bin trims, not only the root
    CSalMaxPathBuffer itemsFolder;
    if (itemsFolder.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE; // nothing is deleted
    }
    int treeSkip = 0;
    if (!TreeItemsFolder(MainWindow->HWindow, selCount, selection, oneFile, itemsFolder, itemsFolder.Size(), &treeSkip))
        return FALSE;
    // feature 518: no length refusal here any more - the byte test (MAX_PATH bytes of UTF-8) refused
    // folders Windows takes (140 Cyrillic letters = 270 bytes), and the real limit of the Recycle
    // Bin is the system's own, asked item by item by CShellDelete (salshdelete.h)
    std::string path;
    try
    {
        path = itemsFolder.Get();
        if (path.empty() || path.back() != '\\')
            path += '\\';
    }
    catch (...)
    {
        return FALSE;
    }
    // Verify that the path does not contain components ending with a space or dot;
    // as this can confuse the Recycle Bin and cause it to delete from a different path (it quietly trims
    // those spaces or dots)
    if (!PathContainsValidComponents((char*)path.c_str(), FALSE))
    {
        std::vector<char> part(path.c_str(), path.c_str() + path.size() + 1);
        PathContainsValidComponents(part.data(), TRUE); // cut after the invalid component (for the message)
        ShowRecycleBinNameError518(part.data());
        return FALSE; // quick dirty bloody hack - Recycle Bin simply cannot handle names ending with a space or dot (it deletes a different name created by trimming those characters, which we definitely don't want)
    }
    CShellDelete del;
    do
    {
        if (selCount > 0)
        {
            oneFile = (selection[i] < Dirs->Count) ? &Dirs->At(selection[i]) : &Files->At(selection[i] - Dirs->Count);
            i++;
        }
        if (oneFile->Name[oneFile->NameLen - 1] <= ' ' || oneFile->Name[oneFile->NameLen - 1] == '.')
        {
            ShowRecycleBinNameError518(oneFile->Name + treeSkip);
            return FALSE; // quick dirty bloody hack - Recycle Bin simply cannot handle names ending with a space or dot (it deletes a different name created by trimming those characters, which we definitely do not want)
        }
        // oneFile points to the selected item or the caret item in the filebox
        BOOL added = FALSE;
        try
        {
            std::string full = path + (oneFile->Name + treeSkip);
            added = del.Add(full.c_str());
        }
        catch (...)
        {
        }
        if (!added)
            return FALSE; // low memory: nothing is deleted
    } while (i < selCount);

    // feature 518: to the Recycle Bin without the shell's own questions (FilesAction asked when
    // Windows asks); what the system will not recycle is set aside, never deleted - the user is
    // asked once about all of it; afterwards every item still there is named
    del.Run(MainWindow->HWindow, SHDEL_RECYCLE, "SEW: CFilesWindow::DeleteThroughRecycleBin");
    COperations* script = NULL;
    if (!del.UserCancelled() && del.Count(SALSHDEL_SETASIDE) > 0 &&
        SalAskDeleteSetAside(MainWindow->HWindow, del))
    {
        // feature 542: the program's own permanent delete, not the shell's - the shell cannot delete all
        // that its Recycle Bin refused (a name ending with a dot or a space)
        HWND hFocusedWnd = GetFocus();
        CreateSafeWaitWindow(LoadStrU8(IDS_ANALYSINGDIRTREEESC), NULL, 1000, TRUE, MainWindow->HWindow);
        EnableWindow(MainWindow->HWindow, FALSE);
        HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
        GetAsyncKeyState(VK_ESCAPE); // initialize GetAsyncKeyState - see help

        script = SalBuildDeleteScript(MainWindow->HWindow, del, DeleteScriptCancelled542);

        // the order and the focus as in FilesAction (a disabled main window would activate another program)
        EnableWindow(MainWindow->HWindow, TRUE);
        DestroySafeWaitWindow();
        HWND hwnd = GetForegroundWindow();
        while (hwnd != NULL && hwnd != MainWindow->HWindow)
            hwnd = GetParent(hwnd);
        if (hwnd == MainWindow->HWindow)
            SetFocus(hFocusedWnd);
        SetCursor(oldCur);
    }
    del.Trace("panel");
    SalReportShellDelete(MainWindow->HWindow, del); // the worker reports its own errors
    if (script != NULL)
    {
        char caption[200];
        lstrcpyn(caption, LoadStrU8(IDS_DELETE), _countof(caption));
        script->SetWorkPath1(GetPath(), TRUE); // the refresh of directories that are not auto-refreshed
        if (!StartProgressDialog(script, caption, NULL, NULL))
            FreeScript(script);
        UpdateWindow(MainWindow->HWindow);
    }

    return FALSE; // we keep the selection (the items deleted vanish with the refresh)
}

BOOL PluginFSConvertPathToExternal(char* path, int pathSize)
{
    char fsName[MAX_PATH];
    char* fsUserPart;
    int index;
    int fsNameIndex;
    if (IsPluginFSPath(path, fsName, (const char**)&fsUserPart) &&
        Plugins.IsPluginFS(fsName, index, fsNameIndex))
    {
        CPluginData* plugin = Plugins.Get(index);
        if (plugin != NULL && plugin->InitDLL(MainWindow->HWindow, FALSE, TRUE)) // the plugin may not be loaded, let it load if needed
        {
            CSalHeapString backup; // feature 528: a refused conversion may have changed the text
            if (!backup.Copy(fsUserPart))
            {
                TRACE_E(LOW_MEMORY);
                return FALSE;
            }
            if (!plugin->GetPluginInterfaceForFS()->ConvertPathToExternal(fsName, fsNameIndex, fsUserPart,
                                                                          pathSize - (int)(fsUserPart - path)))
            {
                strcpy(fsUserPart, backup.Get());
                return FALSE;
            }
        }
    }
    return TRUE;
}

BOOL PluginFSTakesPath(const char* fsName, const char* userPart)
{
    if (strlen(userPart) < MAX_PATH)
        return TRUE; // every plug-in, nothing is loaded for the question
    int index;
    int fsNameIndex;
    if (!Plugins.IsPluginFS(fsName, index, fsNameIndex))
        return TRUE;
    CPluginData* plugin = Plugins.Get(index);
    return plugin == NULL || !plugin->InitDLL(MainWindow->HWindow, FALSE, TRUE) ||
           plugin->GetPluginInterfaceForFS()->UserPartFits(fsName, userPart);
}

// feature 383: does the archive's format list at all? - the conditions PackList checks before it
// lists (a plug-in with panel view, or an external archiver with a list command and parser); a format
// that cannot list is not tried (no message). PackList itself may still report, e.g. an archive name
// too long for an external lister or an older plug-in (review 2 of 383) - then the packer reports too
// and the typed root is used.
static BOOL ArchiveCanBeListed383(const char* archive)
{
    int format = PackerFormatConfig.PackIsArchive(archive);
    if (format == 0)
        return FALSE;
    int index = PackerFormatConfig.GetUnpackerIndex(format - 1);
    if (index < 0)
    {
        CPluginData* plugin = Plugins.Get(-index - 1);
        return plugin != NULL && plugin->SupportPanelView;
    }
    const SPackBrowseTable* browseTable = ArchiverConfig.GetUnpackerConfigTable(index);
    return browseTable != NULL && browseTable->ListCommand != NULL && browseTable->ListParser != NULL;
}

// feature 383: Copy (F5) / Move (F6) from disk with a typed target "<archive>\DOCS\" gave the archive
// plug-in the typed text as the folder to pack into - the files landed in a new folder "DOCS" beside
// the archive's "Docs" (7z and ZIP, measured). 'root' (the typed path inside 'archive', a copy the
// caller owns) is re-spelled in place by the rule the panel applies to the same typed path
// (ResolvePathCase, features 273 / 382): the leading components that name folders get the
// listing's names, the rest stays as typed; the length never changes (nothing cut). The listing is a
// panel's listing of the same archive when the file's date and size are still those the panel
// listed (as the paste of salshlib.cpp checks a stored listing), else the archive is listed here
// (PackList, as the edited-member check of salamdr3.cpp). No listing (a format that cannot list, a
// failed or cancelled listing, low memory) = 'root' stays as typed - the pack goes on as before.
static void RespellTypedArchiveRoot383(HWND parent, CFilesWindow* panel, const char* archive, char* root)
{
    CALL_STACK_MESSAGE3("RespellTypedArchiveRoot383(, , %s, %s)", archive, root);
    if (root[0] == 0 || (root[0] == '\\' && root[1] == 0))
        return;
    FILETIME archiveDate;
    CQuadWord archiveSize;
    DWORD err = NO_ERROR;
    BOOL haveStamp = FALSE;
    HANDLE file = SalCreateFile(archive, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE)
    {
        haveStamp = GetFileTime(file, NULL, NULL, &archiveDate) &&
                    SalGetFileSize(file, archiveSize, err) && err == NO_ERROR;
        HANDLES(CloseHandle(file));
    }

    CSalamanderDirectory* listing = NULL; // a panel's listing (borrowed) or 'ownDir'
    if (haveStamp && MainWindow != NULL)
    {
        for (int j = 0; j < 2 && listing == NULL; j++)
        {
            CFilesWindow* p = j == 0 ? MainWindow->LeftPanel : MainWindow->RightPanel;
            if (p != NULL && p->Is(ptZIPArchive) && p->GetArchiveDir() != NULL &&
                SalPathEqualOrdinalCI(p->GetZIPArchive(), archive))
            {
                FILETIME panelDate = p->GetZIPArchiveDate();
                if (CompareFileTime(&panelDate, &archiveDate) == 0 && p->IsSameZIPArchiveSize(archiveSize) &&
                    !p->ArchiveNameLeadsElsewhere(archive, NULL))
                {
                    listing = p->GetArchiveDir();
                }
            }
        }
    }

    CSalamanderDirectory* ownDir = NULL;
    BOOL listed = FALSE;
    CPluginDataInterfaceAbstract* pluginData = NULL;
    CPluginData* plugin = NULL;
    if (listing == NULL && ArchiveCanBeListed383(archive))
    {
        ownDir = new CSalamanderDirectory(FALSE);
        if (ownDir == NULL)
            TRACE_E(LOW_MEMORY);
        else
        {
            ownDir->AllocAddCache();
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
            CreateSafeWaitWindow(LoadStrU8(IDS_LISTINGARCHIVE), NULL, 2000, FALSE, parent);
            listed = PackList(panel, archive, *ownDir, pluginData, plugin);
            DestroySafeWaitWindow();
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
            ownDir->FreeAddCache();
            if (listed)
                listing = ownDir;
        }
    }

    if (listing != NULL)
    {
        CSalMaxPathBuffer resolved; // the length of 'root' (feature 528: any)
        // a component re-spelled only when it is the same name by the file system's rule (review of
        // 383: the listing's byte fold takes "Č" and "Ĝ" as equal - the files went into "Ĝ")
        if (resolved.Get() != NULL && listing->ResolvePathCase(root, resolved, resolved.Size()))
        {
            SalArcPathApplyResolved(root, resolved, [](const char* a, int aLen, const char* b, int bLen)
                                    { return SalNameEqualOrdinalCI(a, aLen, b, bLen) != FALSE; });
        }
    }

    if (ownDir != NULL) // the listing's plug-in data released as salamdr3.cpp / salshlib.cpp do
    {
        // only after a successful listing - a plug-in whose ListArchive fails may leave 'pluginData'
        // pointing at what it deleted already (salamdr3.cpp, review of 153)
        if (listed && pluginData != NULL && plugin != NULL)
        {
            CPluginDataInterfaceEncapsulation data(pluginData, plugin->DLLName, plugin->Version,
                                                   plugin->GetPluginInterface()->GetInterface(), plugin->BuiltForVersion);
            BOOL releaseFiles = data.CallReleaseForFiles();
            BOOL releaseDirs = data.CallReleaseForDirs();
            if (releaseFiles || releaseDirs)
                ownDir->ReleasePluginData(data, releaseFiles, releaseDirs);
            CPluginInterfaceEncapsulation pluginIface(data.GetPluginInterface(), data.GetBuiltForVersion());
            pluginIface.ReleasePluginDataInterface(data.GetInterface());
        }
        ownDir->Clear(NULL);
        delete ownDir;
    }
}

// countSizeMode - 0 normal calculation, 1 calculation for the selected item,
// 2 calculation for all subdirectories
void CFilesWindow::FilesAction(CActionType type, CFilesWindow* target, int countSizeMode)
{
    CALL_STACK_MESSAGE3("CFilesWindow::FilesAction(%d, , %d)", type, countSizeMode);
    if (Dirs->Count + Files->Count == 0)
        return;

    // restore DefaultDir
    MainWindow->UpdateDefaultDir(MainWindow->GetActivePanel() == this);

    BOOL invertRecycleBin = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

    if (!FilesActionInProgress)
    {
        if (CheckPath(TRUE) != ERROR_SUCCESS)
            return; // the source is always the current directory

        CSalMaxPathBuffer srcFolderBuf;
        CFSTargetPathBuf pathBuf; // the items' folder; the target of copy/move
        char* srcFolder = srcFolderBuf.Get();
        char* path = pathBuf.Get();
        if (srcFolder == NULL || path == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return;
        }

        if (type != atCountSize && countSizeMode != 0)
            countSizeMode = 0; // just to be sure (only countSizeMode is checked later)

        FilesActionInProgress = TRUE;

        BeginSuspendMode(); // the snooper takes a break
        BeginStopRefresh(); // just to prevent path change notifications from being distributed

        //---  find out how many directories and files are selected
        BOOL subDir;
        if (Dirs->Count > 0)
            subDir = (strcmp(Dirs->At(0).Name, "..") == 0);
        else
            subDir = FALSE;

        int* indexes = NULL;
        int files = 0;
        int dirs = 0;
        int count = GetSelCount();
        if (countSizeMode == 0 && count > 0)
        {
            indexes = new int[count];
            if (indexes == NULL)
            {
                TRACE_E(LOW_MEMORY);
                FilesActionInProgress = FALSE;
                EndStopRefresh();
                EndSuspendMode(); // the snooper starts again now
                return;
            }
            else
            {
                GetSelItems(count, indexes);
                int i = count;
                while (i--)
                {
                    if (indexes[i] < Dirs->Count)
                        dirs++;
                    else
                        files++;
                }
            }
        }
        else
        {
            if (countSizeMode == 2) // calculate size of all subdirectories
            {
                count = Dirs->Count;
                if (subDir)
                    count--;
                if (count > 0)
                {
                    indexes = new int[count];
                    if (indexes == NULL)
                    {
                        TRACE_E(LOW_MEMORY);
                        FilesActionInProgress = FALSE;
                        EndStopRefresh();
                        EndSuspendMode(); // the snooper starts again now
                        return;
                    }
                    else
                    {
                        int i = (subDir ? 1 : 0);
                        int j;
                        for (j = 0; j < count; j++)
                            indexes[j] = i++;
                    }
                }
            }
            else
                count = 0;
        }

#ifndef _WIN64
        if (Windows64Bit && (type == atMove || type == atDelete))
        {
            int oneIndex;
            if (count == 0)
            {
                oneIndex = GetCaretIndex();
                if (oneIndex == 0 && subDir)
                    oneIndex = -1;
            }
            char redirectedDir[MAX_PATH];
            if ((count > 0 || oneIndex != -1) &&
                ContainsWin64RedirectedDir(this, count > 0 ? indexes : &oneIndex,
                                           count > 0 ? count : 1, redirectedDir, FALSE))
            {
                char msg[300 + MAX_PATH];
                _snprintf_s(msg, _TRUNCATE,
                            LoadStrU8(type == atMove ? IDS_ERRMOVESELCONTW64ALIAS : IDS_ERRDELETESELCONTW64ALIAS),
                            redirectedDir);
                SalMessageBox(HWindow, msg, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);

                if (indexes != NULL)
                    delete[] (indexes);
                FilesActionInProgress = FALSE;
                EndStopRefresh();
                EndSuspendMode(); // the snooper starts again now
                return;
            }
        }
#endif // _WIN64

        //---  feature 454 (FR-030): the folder the items are in - the panel path outside a tree; in a
        //     tree the one folder of the selected (or focused) items, their own names are Name + treeSkip.
        //     Counting the sizes of all folders (countSizeMode 2) reads each folder where it is.

        int treeSkip = 0;
        lstrcpyn(srcFolder, GetPath(), SAL_MAX_PATH_UTF8);
        if (IsTreeActive() && countSizeMode != 2)
        {
            CFileData* focusedItem = NULL;
            if (count == 0)
            {
                int ci = GetCaretIndex();
                if (ci >= 0 && ci < Dirs->Count + Files->Count && !(ci == 0 && subDir))
                    focusedItem = TreeItemAt(ci);
            }
            if ((count > 0 || focusedItem != NULL) &&
                !TreeItemsFolder(HWindow, count, indexes, focusedItem, srcFolder, SAL_MAX_PATH_UTF8, &treeSkip))
            {
                if (indexes != NULL)
                    delete[] (indexes);
                FilesActionInProgress = FALSE;
                EndStopRefresh();
                EndSuspendMode(); // the snooper starts again now
                return;
            }
        }

        //---  build the target path for copy/move

        // feature 454 (FR-033): a tree in the target panel takes its focused folder (or the focused
        // file's folder), not its root
        if (target->Is(ptDisk) && target->IsTreeActive())
        {
            if (!target->TreeTargetFolder(path, SAL_MAX_PATH_UTF8))
                target->GetGeneralPath(path, SAL_MAX_PATH_UTF8);
        }
        else
            target->GetGeneralPath(path, SAL_MAX_PATH_UTF8);
        if (target->Is(ptDisk))
        {
            SalPathAppend(path, "*.*", SAL_MAX_PATH_UTF8);
        }
        else
        {
            if (target->Is(ptZIPArchive))
            {
                SalPathAddBackslash(path, SAL_MAX_PATH_UTF8);

                // if packing to the archive in the other panel is not possible, leave the path empty
                int format = PackerFormatConfig.PackIsArchive(target->GetZIPArchive());
                if (format != 0) // we found a supported archive
                {
                    if (!PackerFormatConfig.CanPack(format - 1)) // no edit -> empty operation target (feature 084: or its packer program is missing)
                    {
                        path[0] = 0;
                    }
                }
            }
            else
            {
                if (target->Is(ptPluginFS) && (type == atCopy || type == atMove))
                {
                    if (target->GetPluginFS()->NotEmpty() &&
                        (type == atCopy && target->GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMDISKTOFS) ||
                         type == atMove && target->GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMDISKTOFS)))
                    {
                        // // this is just a modification of the target path text in the plug-in -> no point in lowering the thread's priority
                        int selFiles = 0;
                        int selDirs = 0;
                        if (count > 0) // some files are selected
                        {
                            selFiles = files;
                            selDirs = count - files;
                        }
                        else // take the focused item
                        {
                            int index = GetCaretIndex();
                            if (index >= Dirs->Count)
                                selFiles = 1;
                            else
                                selDirs = 1;
                        }
                        if (!target->GetPluginFS()->CopyOrMoveFromDiskToFS(type == atCopy, 1,
                                                                           target->GetPluginFS()->GetPluginFSName(),
                                                                           HWindow, NULL, NULL, NULL,
                                                                           selFiles, selDirs, path, pathBuf.Size(), NULL))
                        {
                            path[0] = 0; // error while retrieving the target path
                        }
                        else
                        {
                            // convert the path to external format (before showing it in the dialog)
                            if (!PluginFSConvertPathToExternal(path, pathBuf.Size()))
                                path[0] = 0; // feature 528: too long, never cut
                        }
                    }
                    else
                    {
                        path[0] = 0; // no copy/move from disk to FS
                    }
                }
            }
        }
        if (path[0] != 0)
        {
            target->UserWorkedOnThisPath = TRUE; // default action = working with the path in the target panel
        }
        //---
        int recycle = 0;
        BOOL canUseRecycleBin = TRUE;
        if (type == atDelete)
        {
            // feature 454: the drive of the items' folder - in a tree it may be a link or a mounted
            // volume below the root (review 4)
            UINT panelDriveType = MyGetDriveType(srcFolder);
            // feature 062 (contract C2, FR-005): veto the Recycle Bin only for
            // locations that genuinely have none; an indeterminate classification
            // attempts the recoverable route (SHFileOperationW reports visibly when
            // recycling is truly impossible) - the former "anything but DRIVE_FIXED
            // deletes directly" silently escalated every classification failure
            // into a permanent delete
            if (panelDriveType == DRIVE_REMOVABLE || panelDriveType == DRIVE_REMOTE ||
                panelDriveType == DRIVE_CDROM || panelDriveType == DRIVE_RAMDISK)
            {
                recycle = 0;              // none
                canUseRecycleBin = FALSE; // it will not work because Windows does not support it
            }
            else
            {
                if (invertRecycleBin)
                {
                    if (Configuration.UseRecycleBin == 0)
                        recycle = 1; // all
                    else
                        recycle = 0; // none
                }
                else
                    recycle = Configuration.UseRecycleBin;
            }
            // feature 062 (contract C5): the recycle decision must be diagnosable —
            // a wrong drive-type classification silently escalates DEL to a
            // permanent delete, which is exactly the defect class this trace guards
            TRACE_I("FilesAction(atDelete): driveType=" << panelDriveType << " recycle=" << recycle << " canUseRecycleBin=" << canUseRecycleBin << " path: " << srcFolder);
        }

        CFileData* f = NULL;
        char formatedFileName[SAL_FIND_NAME_U8 + 200]; // UTF-8 name + reserve (feature 004)
        char expanded[200];
        BOOL deleteLink = FALSE;
        if (count <= 1) // one selected item or none
        {
            if (countSizeMode != 2) // not calculating all subdirectory sizes (count is the number of selected items)
            {
                int i;
                if (count == 0)
                    i = GetCaretIndex();
                else
                    GetSelItems(1, &i);

                if (i < 0 || i >= Dirs->Count + Files->Count || // invalid index (no files)
                    i == 0 && subDir)                           // we do not work with ".."
                {
                    if (indexes != NULL)
                        delete[] (indexes);
                    FilesActionInProgress = FALSE;
                    EndStopRefresh();
                    EndSuspendMode(); // thesnooper starts again now
                    return;
                }
                BOOL isDir = i < Dirs->Count;
                f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                expanded[0] = 0;
                if (type == atDelete && recycle != 1 && (f->Attr & FILE_ATTRIBUTE_REPARSE_POINT))
                { // it's a link (junction, symlink or volume mount point)
                    // feature 197: the link's whole path (a folder over MAX_PATH + 200 bytes was cut here
                    // and the question named the junction a directory)
                    CSalMaxPathBuffer linkPath;
                    int repPointType;
                    BOOL linkPathOk = FALSE;
                    if (linkPath.Get() != NULL && (int)strlen(GetPath()) < linkPath.Size())
                    {
                        strcpy(linkPath.Get(), GetPath());
                        ResolveSubsts(linkPath.Get(), linkPath.Size());
                        linkPathOk = SalPathAppend(linkPath.Get(), f->Name, linkPath.Size());
                    }
                    if (linkPathOk && GetReparsePointDestination(linkPath.Get(), NULL, 0, &repPointType, TRUE))
                    {
                        lstrcpy(expanded, LoadStrU8(repPointType == 1 /* MOUNT POINT */ ? IDS_QUESTION_VOLMOUNTPOINT : repPointType == 2 /* JUNCTION POINT */ ? IDS_QUESTION_JUNCTION
                                                                                                                                                              : IDS_QUESTION_SYMLINK));
                        deleteLink = TRUE;
                    }
                }
                AlterFileName(formatedFileName, f->Name, -1, Configuration.FileNameFormat, 0, isDir);
                if (expanded[0] == 0)
                    lstrcpy(expanded, LoadStrU8(isDir ? IDS_QUESTION_DIRECTORY : IDS_QUESTION_FILE));
            }
            else
                expanded[0] = 0; // not used
        }
        else // count-files in directories and individualfiles
        {
            ExpandPluralFilesDirs(expanded, 200, files, count - files, epfdmNormal, FALSE, TRUE);
        }

        int resID = 0;
        switch (type)
        {
        case atCopy:
            resID = IDS_COPYTO;
            break;
        case atMove:
            resID = IDS_MOVETO;
            break;
        case atDelete:
        {
            switch (recycle)
            {
            case 0:
                resID = IDS_CONFIRM_DELETE;
                break;
            case 1:
                // feature 518: the program asks (the shell's own questions are off, they came in an
                // order that destroyed items without a question) - when Windows' own setting asks
                resID = IDS_CONFIRM_RECYCLE;
                break;
            case 2:
                resID = deleteLink ? IDS_CONFIRM_DELETE : IDS_CONFIRM_DELETE2;
                break;
            }
            break;
        }
        }
        CTruncatedString str;
        char subject[MAX_PATH + 100 + 200]; // + 200 is a reserve (Windows can create paths longer than MAX_PATH)
        if (resID != 0)
        {
            sprintf(subject, LoadStrU8(resID), expanded);
            str.Set(subject, count > 1 ? NULL : formatedFileName);
        }

        //---
        int res;
        DWORD clusterSize = 0;
        CChangeCaseData changeCaseData;
        CCriteriaData criteria;
        if (CopyMoveOptions.Get() != NULL) // if they exist, pull the defaults
            criteria = *CopyMoveOptions.Get();
        CCriteriaData* criteriaPtr = NULL; // pointer to 'criteria'; if NULL, they are ignored
        BOOL copyToExistingDir = FALSE;
        char nextFocus[SAL_FIND_NAME_U8]; // one component, as NextFocusName
        nextFocus[0] = 0;
        char* mask = NULL;
        switch (type)
        {
        case atCopy:
        case atMove:
        {
            BOOL havePermissions = FALSE;
            BOOL supportsADS = IsPathOnVolumeSupADS(srcFolder, NULL); // feature 454: the items' folder
            DWORD dummy1, flags;
            char dummy2[MAX_PATH];
            if (MyGetVolumeInformation(srcFolder, NULL, NULL, NULL, NULL, 0, NULL, &dummy1, &flags, dummy2, MAX_PATH))
                havePermissions = (flags & FS_PERSISTENT_ACLS) != 0;
            while (1)
            {
                if (strlen(path) >= SAL_MAX_PATH_UTF8)
                    path[0] = 0; // the path is too long; not an ideal solution but I'm not up for a better one now :(
                res = (int)CCopyMoveMoreDialog(HWindow, path, SAL_MAX_PATH_UTF8,
                                               (type == atCopy) ? LoadStrU8(IDS_COPY) : LoadStrU8(IDS_MOVE), &str,
                                               (type == atCopy) ? IDD_COPYDIALOG : IDD_MOVEDIALOG,
                                               Configuration.CopyHistory, COPY_HISTORY_SIZE,
                                               &criteria, havePermissions, supportsADS)
                          .Execute();
                if (!havePermissions)
                    criteria.CopySecurity = FALSE;
                if (res != IDOK)
                    break;
                criteriaPtr = criteria.IsDirty() ? &criteria : NULL;
                UpdateWindow(MainWindow->HWindow);

                if (!IsPluginFSPath(path) &&
                    (path[0] != 0 && path[1] == ':' ||                                             // paths like X:...
                     (path[0] == '/' || path[0] == '\\') && (path[1] == '/' || path[1] == '\\') || // UNC paths
                     Is(ptDisk) || Is(ptZIPArchive)))                                              // disk/archive relative paths
                {                                                                                  // it's a disk path (absolute or relative) - convert all '/' to '\' and remove duplicate '\'
                    SlashesToBackslashesAndRemoveDups(path);
                }

                int len = (int)strlen(path);
                BOOL backslashAtEnd = (len > 0 && path[len - 1] == '\\'); // path ends with a backslash -> must be a directory
                BOOL mustBePath = (len == 2 && LowerCase[path[0]] >= 'a' && LowerCase[path[0]] <= 'z' &&
                                   path[1] == ':'); // a path like "c:" must remain a path (not a file) even after expansion

                int pathType;
                BOOL pathIsDir;
                char* secondPart;

                if (ParsePath(path, pathType, pathIsDir, secondPart,
                              type == atCopy ? LoadStrU8(IDS_ERRORCOPY) : LoadStrU8(IDS_ERRORMOVE),
                              count <= 1 ? nextFocus : NULL, NULL, SAL_MAX_PATH_UTF8,
                              srcFolder, _countof(nextFocus))) // feature 454: a relative target is next to the items
                {
                    // use 'if' instead of a 'switch' to ensure that 'break' and 'continue' work correctly
                    if (pathType == PATH_TYPE_WINDOWS) // Windows path (drive + UNC)
                    {
                        if (strlen(path) >= SAL_MAX_PATH_UTF8) // long-path capable (feature 014); was MAX_PATH = spurious "too long" for every target >= 260
                        {
                            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH),
                                          (type == atCopy) ? LoadStrU8(IDS_ERRORCOPY) : LoadStrU8(IDS_ERRORMOVE),
                                          MB_OK | MB_ICONEXCLAMATION);
                            continue;
                        }

                        CFileData* dir = (count == 0) ? f : ((indexes[0] < Dirs->Count) ? &Dirs->At(indexes[0]) : &Files->At(indexes[0] - Dirs->Count));

                        CPackAnsweringHere answering(path); // feature 559: it asks and makes folders
                        if (SalSplitWindowsPath(HWindow, LoadStrU8(type == atCopy ? IDS_COPY : IDS_MOVE),
                                                LoadStrU8(type == atCopy ? IDS_ERRORCOPY : IDS_ERRORMOVE),
                                                count, path, secondPart, pathIsDir, backslashAtEnd || mustBePath,
                                                dir->Name + treeSkip, srcFolder, mask) && // feature 454: own name + folder
                            !CSalAnswering::IsGivenUp())
                        {
                            if (nextFocus[0] != 0 && secondPart[0] == 0)
                                copyToExistingDir = TRUE;
                            break; // exit the Copy/Move loop and perform the operation
                        }
                        else
                        {
                            continue; // back to the Copy/Move dialog
                        }
                    }
                    else
                    {
                        if (pathType == PATH_TYPE_ARCHIVE) // path into an archive
                        {
                            // isn't the path inside the archive too long? (feature 528: the packer decides below)
                            if (!SalPathInArchiveFitsU8(secondPart, SAL_MAX_PATH_UTF8))
                            {
                                SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH),
                                              (type == atCopy) ? LoadStrU8(IDS_ERRORCOPY) : LoadStrU8(IDS_ERRORMOVE),
                                              MB_OK | MB_ICONEXCLAMATION);
                                continue;
                            }

                            if (criteriaPtr != NULL && Configuration.CnfrmCopyMoveOptionsNS) // archives do not support options from the Copy/Move dialog
                            {
                                MSGBOXEX_PARAMS params;
                                memset(&params, 0, sizeof(params));
                                params.HParent = HWindow;
                                params.Flags = MB_OK | MB_ICONINFORMATION | MSGBOXEX_HINT;
                                params.Caption = LoadStrU8(IDS_INFOTITLE);
                                params.Text = LoadStrU8(IDS_MOVECOPY_OPTIONS_NOTSUPPORTED);
                                params.CheckBoxText = LoadStrU8(IDS_MOVECOPY_OPTIONS_NOTSUPPORTED_AGAIN);
                                int dontShow = !Configuration.CnfrmCopyMoveOptionsNS;
                                params.CheckBoxValue = &dontShow;
                                SalMessageBoxEx(&params);
                                Configuration.CnfrmCopyMoveOptionsNS = !dontShow;
                            }

                            CPanelTmpEnumData data;
                            int oneIndex = -1;
                            if (count > 0) // some files are selected
                            {
                                data.IndexesCount = count;
                                data.Indexes = indexes; // deallocated via 'indexes'
                            }
                            else // take the focused item
                            {
                                oneIndex = GetCaretIndex();
                                data.IndexesCount = 1;
                                data.Indexes = &oneIndex; // not deallocated
                            }
                            data.CurrentIndex = 0;
                            data.ZIPPath = GetZIPPath();
                            // feature 454 (FR-030): in a tree the items' own folder and names - the projection
                            // rewrites data.Indexes, so it works on a copy ('indexes' serves the next round of
                            // the dialog loop)
                            std::vector<int> projIndexes(data.Indexes, data.Indexes + data.IndexesCount);
                            data.Indexes = projIndexes.data();
                            CTreeCommandProjection proj;
                            if (!proj.Project(HWindow, this, &data)) // the refusal was reported
                            {
                                if (indexes != NULL)
                                    delete[] (indexes);
                                EndStopRefresh();
                                EndSuspendMode();
                                FilesActionInProgress = FALSE;
                                return;
                            }
                            const char* projPath = proj.Path(this);
                            data.ArchiveDir = GetArchiveDir();
                            data.SetWorkPath(projPath); // feature 098: whole (it was cut at 259 bytes)
                            data.EnumLastDir = NULL;
                            data.EnumLastIndex = -1;

                            //---  check if it's a zero-size file
                            BOOL nullFile;
                            BOOL hasPath = *secondPart != 0;
                            if (hasPath && !backslashAtEnd && !mustBePath) // check whether they used an operational mask -> we are not able to handle that
                            {
                                SalMessageBox(HWindow, LoadStrU8(IDS_MOVECOPY_OPMASKSNOTSUP),
                                              (type == atCopy) ? LoadStrU8(IDS_ERRORCOPY) : LoadStrU8(IDS_ERRORMOVE),
                                              MB_OK | MB_ICONEXCLAMATION);
                                continue; // back to the copy/move dialog
                            }

                            // feature 099: a move must not delete what lies behind a link to a directory (F6 had
                            // no link check: the plug-in packed the files behind a junction and deleted them).
                            // The warning says the move is not possible: it is cancelled before anything is
                            // packed or deleted (the user can copy with F5)
                            if (type == atMove &&
                                ScanMoveSelectionForDirLinks(HWindow, &data, projPath, LoadStrU8(IDS_ERRORMOVE)) != 0)
                            {
                                if (indexes != NULL)
                                    delete[] (indexes);
                                EndStopRefresh();
                                EndSuspendMode();
                                FilesActionInProgress = FALSE;
                                return;
                            }

                            *secondPart = 0; // 'path' holds the archive file name

                            // feature 119: the archive is one of the selected items (or inside a
                            // selected folder) - ZIP reported a sharing violation for it, 7-Zip packed
                            // the old archive into the new one and a Move then failed to delete it
                            // ("Delete Error", 32). Refused before anything is touched (also before the
                            // zero-size archive below is deleted)
                            if (PackArchiveIsSelectedSource(path, projPath, &data))
                            {
                                ShowPackIntoItselfRefusal(HWindow, path, type == atMove,
                                                          LoadStrU8(type == atCopy ? IDS_ERRORCOPY : IDS_ERRORMOVE));
                                if (indexes != NULL)
                                    delete[] (indexes);
                                EndStopRefresh();
                                EndSuspendMode();
                                FilesActionInProgress = FALSE;
                                return;
                            }
                            // feature 146: not into an archive a panel shows whose name leads elsewhere now
                            // (a re-pointed letter: the files would land in another archive than the listed one)
                            if (target->RefuseOperationIfArchiveMoved(HWindow, path))
                            {
                                if (indexes != NULL)
                                    delete[] (indexes);
                                EndStopRefresh();
                                EndSuspendMode();
                                FilesActionInProgress = FALSE;
                                return;
                            }

                            BOOL haveSize = FALSE;
                            CQuadWord size;
                            DWORD err;
                            HANDLE hFile = SalCreateFile(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
                            if (hFile != INVALID_HANDLE_VALUE)
                            {
                                haveSize = SalGetFileSize(hFile, size, err);
                                HANDLES(CloseHandle(hFile));
                            }
                            else
                                err = GetLastError();
                            if (haveSize)
                            {
                                nullFile = (size == CQuadWord(0, 0));

                                // feature 528: a name or a path inside the archive the packer does not take is
                                // refused before a zero-size archive is deleted
                                CSalHeapString packRootBuf;
                                BOOL rootOK = packRootBuf.Copy(hasPath ? secondPart + 1 : "");
                                if (!rootOK)
                                    TRACE_E(LOW_MEMORY);
                                if (!rootOK || !ArchiveNameFitsPacker160(HWindow, path, packRootBuf.Get()))
                                {
                                    if (hasPath)
                                        *secondPart = '\\'; // back to the Copy/Move dialog, as below
                                    if (backslashAtEnd || mustBePath)
                                        SalPathAddBackslash(path, SAL_MAX_PATH_UTF8);
                                    continue;
                                }

                                //---  if it's a zero-size file, we must delete it; archivers can not handle them
                                DWORD nullFileAttrs;
                                if (nullFile)
                                {
                                    nullFileAttrs = SalGetFileAttributes(path);
                                    ClearReadOnlyAttr(path, nullFileAttrs); // so it's possible to delete even read-only files
                                    SalDeleteFile(path);
                                }
                                // feature 383: the typed path inside the archive spelled as the archive
                                // spells its folders ("DOCS\" for "Docs" packed into a new folder beside
                                // it); a copy - 'secondPart' stays as typed for the way back to the dialog
                                char* packRoot = packRootBuf.Get();
                                if (hasPath)
                                {
                                    if (!nullFile) // a zero-size archive was deleted: nothing to list
                                        RespellTypedArchiveRoot383(HWindow, this, path, packRoot);
                                }
                                //---  custom packing
                                SalSetCurrentDirectoryU8(projPath); // feature 454: the items' folder
                                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                                if (PackCompress(HWindow, this, path, packRoot,
                                                 type == atMove, projPath, PanelEnumDiskSelection, &data))
                                {                   // packing succeeded
                                    if (nullFile && // a zero-size file might have a different compressed attribute; set the archive to the same
                                        nullFileAttrs != INVALID_FILE_ATTRIBUTES)
                                    {
                                        HANDLE hFile2 = SalCreateFile(path, GENERIC_READ | GENERIC_WRITE,
                                                                      0, NULL, OPEN_EXISTING,
                                                                      0, NULL);
                                        if (hFile2 != INVALID_HANDLE_VALUE)
                                        {
                                            // restore the 'compressed' flag; it simply doesn't work on FAT or FAT32
                                            USHORT state = (nullFileAttrs & FILE_ATTRIBUTE_COMPRESSED) ? COMPRESSION_FORMAT_DEFAULT : COMPRESSION_FORMAT_NONE;
                                            ULONG length;
                                            DeviceIoControl(hFile2, FSCTL_SET_COMPRESSION, &state,
                                                            sizeof(USHORT), NULL, 0, &length, FALSE);
                                            HANDLES(CloseHandle(hFile2));
                                            SalSetFileAttributes(path, nullFileAttrs);
                                        }
                                    }
                                    SetSel(FALSE, -1, TRUE);                        // explicit redraw
                                    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                                }
                                else
                                {
                                    if (nullFile) // it failed, we have to create it again
                                    {
                                        HANDLE hFile2 = SalCreateFile(path, GENERIC_READ | GENERIC_WRITE,
                                                                      0, NULL, OPEN_ALWAYS,
                                                                      0, NULL);
                                        if (hFile2 != INVALID_HANDLE_VALUE)
                                        {
                                            if (nullFileAttrs != INVALID_FILE_ATTRIBUTES)
                                            {
                                                // restore the "compressed" flag; on FAT and FAT32 it simply doesn't work
                                                USHORT state = (nullFileAttrs & FILE_ATTRIBUTE_COMPRESSED) ? COMPRESSION_FORMAT_DEFAULT : COMPRESSION_FORMAT_NONE;
                                                ULONG length;
                                                DeviceIoControl(hFile2, FSCTL_SET_COMPRESSION, &state,
                                                                sizeof(USHORT), NULL, 0, &length, FALSE);
                                            }
                                            HANDLES(CloseHandle(hFile2));
                                            if (nullFileAttrs != INVALID_FILE_ATTRIBUTES)
                                                SalSetFileAttributes(path, nullFileAttrs);
                                        }
                                    }
                                }
                                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                                SetCurrentDirectoryToSystem();

                                UpdateWindow(MainWindow->HWindow);

                                //---  refresh of non-auto-refreshed directories
                                // change in the directory with the target archive (the archive file changes)
                                CutDirectory(path); // 'path' is the archive name -> must always succeed
                                MainWindow->PostChangeOnPathNotification(path, FALSE);
                                if (type == atMove)
                                {
                                    // changes on the source path (file/directory deletion should take place when moving a file into the archive
                                    MainWindow->PostChangeOnPathNotification(GetPath(), TRUE);
                                }
                            }
                            else
                            {
                                CSalHeapString text;
                                text.Printf(LoadStrU8(IDS_FILEERRORFORMAT), path, GetErrorText(err));
                                SalMessageBox(HWindow, SalBuiltMsgText(text),
                                              (type == atCopy) ? LoadStrU8(IDS_ERRORCOPY) : LoadStrU8(IDS_ERRORMOVE),
                                              MB_OK | MB_ICONEXCLAMATION);
                                if (hasPath)
                                    *secondPart = '\\'; // restore the path - we will edit it in the Copy/Move dialog
                                if (backslashAtEnd || mustBePath)
                                    SalPathAddBackslash(path, SAL_MAX_PATH_UTF8); // feature 097: the real size of 'path'
                                continue; // back to the copy/move dialog
                            }

                            if (indexes != NULL)
                                delete[] (indexes);
                            //---  if a Salamander window is active, suspend mode ends
                            EndStopRefresh();
                            EndSuspendMode();
                            FilesActionInProgress = FALSE;
                            return;
                        }
                        else
                        {
                            if (pathType == PATH_TYPE_FS) // file-system path
                            {
                                // feature 528: a path too long for the plug-in is refused below, once it is known who gets it
                                if (criteriaPtr != NULL && Configuration.CnfrmCopyMoveOptionsNS) // file systems do not support options from the Copy/Move dialog
                                {
                                    MSGBOXEX_PARAMS params;
                                    memset(&params, 0, sizeof(params));
                                    params.HParent = HWindow;
                                    params.Flags = MB_OK | MB_ICONINFORMATION | MSGBOXEX_HINT;
                                    params.Caption = LoadStrU8(IDS_INFOTITLE);
                                    params.Text = LoadStrU8(IDS_MOVECOPY_OPTIONS_NOTSUPPORTED);
                                    params.CheckBoxText = LoadStrU8(IDS_MOVECOPY_OPTIONS_NOTSUPPORTED_AGAIN);
                                    int dontShow = !Configuration.CnfrmCopyMoveOptionsNS;
                                    params.CheckBoxValue = &dontShow;
                                    SalMessageBoxEx(&params);
                                    Configuration.CnfrmCopyMoveOptionsNS = !dontShow;
                                }

                                // prepare data to enumerate files and directories from the panel
                                CPanelTmpEnumData data;
                                int oneIndex = -1;
                                int selFiles = 0;
                                int selDirs = 0;
                                if (count > 0) // some files are selected
                                {
                                    selFiles = files;
                                    selDirs = count - files;
                                    data.IndexesCount = count;
                                    data.Indexes = indexes; // deallocated via 'indexes'
                                }
                                else // take the focused item
                                {
                                    oneIndex = GetCaretIndex();
                                    if (oneIndex >= Dirs->Count)
                                        selFiles = 1;
                                    else
                                        selDirs = 1;
                                    data.IndexesCount = 1;
                                    data.Indexes = &oneIndex; // not deallocated
                                }
                                data.CurrentIndex = 0;
                                data.ZIPPath = GetZIPPath();
                                // feature 454 (FR-030): in a tree the items' own folder and names (a copy of the
                                // indexes: the projection rewrites them, 'indexes' serves the dialog loop)
                                std::vector<int> projIndexes(data.Indexes, data.Indexes + data.IndexesCount);
                                data.Indexes = projIndexes.data();
                                CTreeCommandProjection proj;
                                if (!proj.Project(HWindow, this, &data)) // the refusal was reported
                                {
                                    if (indexes != NULL)
                                        delete[] (indexes);
                                    EndStopRefresh();
                                    EndSuspendMode();
                                    FilesActionInProgress = FALSE;
                                    return;
                                }
                                const char* projPath = proj.Path(this);
                                data.ArchiveDir = GetArchiveDir();
                                data.SetWorkPath(projPath); // feature 098: whole (it was cut at 259 bytes)
                                data.EnumLastDir = NULL;
                                data.EnumLastIndex = -1;

                                // obtain the file-system name
                                char fsName[MAX_PATH];
                                memcpy(fsName, path, (secondPart - path) - 1);
                                fsName[(secondPart - path) - 1] = 0;

                                // lower the thread priority to "normal" so the operation does not overload the machine
                                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

                                // choose the FS that will perform the operation (order: active, detached, new)
                                BOOL invalidPath = FALSE;
                                BOOL unselect = FALSE;
                                CFSTargetPathBuf targetPath; // feature 528: any length
                                if (targetPath == NULL)
                                {
                                    TRACE_E(LOW_MEMORY);
                                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                                    continue;
                                }
                                CDetachedFSList* list = MainWindow->DetachedFSList;
                                int i;
                                for (i = -1; i < list->Count; i++)
                                {
                                    CPluginFSInterfaceEncapsulation* fs = NULL;
                                    if (i == -1) // first try the active FS in the target panel
                                    {
                                        if (target->Is(ptPluginFS))
                                            fs = target->GetPluginFS();
                                    }
                                    else
                                        fs = list->At(i); // then detached FS

                                    int fsNameIndex;
                                    if (fs != NULL && fs->NotEmpty() &&                          // interface is valid
                                        fs->IsFSNameFromSamePluginAsThisFS(fsName, fsNameIndex)) // the FS name comes from the same plugin (otherwise there's no point in trying)
                                    {
                                        BOOL invalidPathOrCancel;
                                        strcpy(targetPath, path); // 'path' is shorter than SAL_MAX_PATH_UTF8
                                        // convert the path to internal format
                                        int prefix = (int)strlen(fsName) + 1;
                                        if (!fs->GetPluginInterfaceForFS()->ConvertPathToInternal(fsName, fsNameIndex,
                                                                                                  targetPath + prefix,
                                                                                                  targetPath.Size() - prefix))
                                        { // feature 528: too long for this plug-in
                                            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH),
                                                          (type == atCopy) ? LoadStrU8(IDS_ERRORCOPY) : LoadStrU8(IDS_ERRORMOVE),
                                                          MB_OK | MB_ICONEXCLAMATION);
                                            invalidPath = TRUE;
                                            break; // back to the copy/move dialog with the path as it was typed
                                        }
                                        if (fs->CopyOrMoveFromDiskToFS(type == atCopy, 2, fs->GetPluginFSName(),
                                                                       HWindow, projPath, PanelEnumDiskSelection, &data,
                                                                       selFiles, selDirs, targetPath, targetPath.Size(), &invalidPathOrCancel))
                                        {
                                            unselect = !invalidPathOrCancel;
                                            break; // done
                                        }
                                        else // error
                                        {
                                            // before the next use we must reset it (so it enumerates from the beginning again)
                                            data.Reset();

                                            if (invalidPathOrCancel)
                                            {
                                                // convert the path to external format (before displaying it in the dialog)
                                                // (feature 528: one too long in that form - the typed path stays)
                                                if (PluginFSConvertPathToExternal(targetPath, targetPath.Size()) &&
                                                    strlen(targetPath) < SAL_MAX_PATH_UTF8)
                                                    strcpy(path, targetPath);
                                                invalidPath = TRUE;
                                                break; // we must go back to the copy/move dialog
                                            }
                                            // trying another FS
                                        }
                                    }
                                }
                                if (i == list->Count) // active and detached FS couldn't handle it, we will create a new FS
                                {
                                    int index;
                                    int fsNameIndex;
                                    if (Plugins.IsPluginFS(fsName, index, fsNameIndex)) // determine the plugin index
                                    {
                                        // obtain the plugin with the FS
                                        CPluginData* plugin = Plugins.Get(index);
                                        if (plugin != NULL)
                                        {
                                            // open a new FS
                                            // load the plugin before obtaining DLLName, Version and plugin interfaces
                                            CPluginFSInterfaceAbstract* auxFS = plugin->OpenFS(fsName, fsNameIndex);
                                            CPluginFSInterfaceEncapsulation pluginFS(auxFS, plugin->DLLName, plugin->Version,
                                                                                     plugin->GetPluginInterfaceForFS()->GetInterface(),
                                                                                     plugin->GetPluginInterface()->GetInterface(),
                                                                                     fsName, fsNameIndex, -1, 0, plugin->BuiltForVersion);
                                            if (pluginFS.NotEmpty())
                                            {
                                                Plugins.SetWorkingPluginFS(&pluginFS);
                                                BOOL invalidPathOrCancel;
                                                strcpy(targetPath, path); // 'path' is shorter than SAL_MAX_PATH_UTF8
                                                // convert the path to internal format
                                                int prefix = (int)strlen(fsName) + 1;
                                                if (!pluginFS.GetPluginInterfaceForFS()->ConvertPathToInternal(fsName, fsNameIndex,
                                                                                                               targetPath + prefix,
                                                                                                               targetPath.Size() - prefix))
                                                { // feature 528: too long for this plug-in; the dialog again with the typed path
                                                    SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH),
                                                                  (type == atCopy) ? LoadStrU8(IDS_ERRORCOPY) : LoadStrU8(IDS_ERRORMOVE),
                                                                  MB_OK | MB_ICONEXCLAMATION);
                                                    invalidPath = TRUE;
                                                }
                                                else if (pluginFS.CopyOrMoveFromDiskToFS(type == atCopy, 2,
                                                                                    pluginFS.GetPluginFSName(),
                                                                                    HWindow, projPath,
                                                                                    PanelEnumDiskSelection, &data,
                                                                                    selFiles, selDirs, targetPath, targetPath.Size(),
                                                                                    &invalidPathOrCancel))
                                                { // done/cancel
                                                    unselect = !invalidPathOrCancel;
                                                }
                                                else // syntax error/plugin error
                                                {
                                                    if (invalidPathOrCancel)
                                                    {
                                                        // convert the path to external format (before displaying it in the dialog)
                                                        // (feature 528: one too long in that form - the typed path stays)
                                                        if (PluginFSConvertPathToExternal(targetPath, targetPath.Size()) &&
                                                            strlen(targetPath) < SAL_MAX_PATH_UTF8)
                                                            strcpy(path, targetPath);
                                                        invalidPath = TRUE; // we must go back to the Copy/Move dialog
                                                    }
                                                    else // plugin error (new FS, but returns "requested operation cannot be performed on this FS" error)
                                                    {
                                                        TRACE_E("CopyOrMoveFromDiskToFS on new (empty) FS may not return error 'unable to process operation'.");
                                                    }
                                                }

                                                pluginFS.ReleaseObject(HWindow);
                                                plugin->GetPluginInterfaceForFS()->CloseFS(pluginFS.GetInterface());
                                                Plugins.SetWorkingPluginFS(NULL);
                                            }
                                            else
                                                TRACE_E("Plugin has refused to open FS (maybe it even does not start).");
                                        }
                                        else
                                            TRACE_E("Unexpected situation in CFilesWindow::FilesAction() - unable to work with plugin.");
                                    }
                                    else
                                    {
                                        TRACE_E("Unexpected situation in CFilesWindow::FilesAction() - file-system " << fsName << " was not found.");
                                    }
                                }

                                // raise the thread's priority again, the operation has finished
                                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                                SetCurrentDirectoryToSystem(); // in any case restore the current directory as well

                                if (invalidPath)
                                    continue; // back to the copy/move dialog

                                if (unselect) // unselect files/directories in the panel
                                {
                                    SetSel(FALSE, -1, TRUE);                        // explicit redraw
                                    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                                }

                                if (indexes != NULL)
                                    delete[] (indexes);
                                //---  if any Salamander window is active, suspend mode ends
                                EndStopRefresh();
                                EndSuspendMode();
                                FilesActionInProgress = FALSE;
                                return;
                            }
                        }
                    }
                }
            }
            break;
        }

        case atDelete:
        {
            // ask only if requested; to the Recycle Bin (recycle == 1) exactly when Windows' own
            // "Display delete confirmation dialog" asks, as the shell itself asked before (feature 518)
            if (recycle != 1 ? Configuration.CnfrmFileDirDel : SalWindowsConfirmsRecycle())
            {
                HICON hIcon = (HICON)HANDLES(LoadImageW(Shell32DLL, MAKEINTRESOURCEW(WindowsVistaAndLater ? 16777 : 161), // delete icon
                                                       IMAGE_ICON, 32, 32, IconLRFlags));
                int myRes = CMessageBox(HWindow, MSGBOXEX_YESNO | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_SILENT,
                                        LoadStrU8(IDS_CONFIRM_DELETE_TITLE), &str, NULL,
                                        NULL, hIcon, 0, NULL, NULL, NULL, NULL)
                                .Execute();
                HANDLES(DestroyIcon(hIcon));
                res = (myRes == IDYES ? IDOK : IDCANCEL);
                UpdateWindow(MainWindow->HWindow);
            }
            else
                res = IDOK;
            break;
        }

        case atCountSize:
            res = IDOK;
            break;

        case atChangeCase:
        {
            CChangeCaseDlg dlg(HWindow, SelectionContainsDirectory());
            res = (int)dlg.Execute();
            UpdateWindow(MainWindow->HWindow);
            changeCaseData.FileNameFormat = dlg.FileNameFormat;
            changeCaseData.Change = dlg.Change;
            changeCaseData.SubDirs = dlg.SubDirs;
            break;
        }
        }
        if (res == IDOK && // begin disk operation
            CheckPath(TRUE) == ERROR_SUCCESS)
        {
            if (type == atDelete && recycle == 1)
            {
                if (DeleteThroughRecycleBin(indexes, count, f))
                {
                    SetSel(FALSE, -1, TRUE);                        // explicit redraw
                    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                    UpdateWindow(MainWindow->HWindow);
                }

                //---  refresh of directories that are not auto-refreshed
                // change in the directory displayed in the panel and its subdirectories
                MainWindow->PostChangeOnPathNotification(GetPath(), TRUE);
            }
            else
            {
                COperations* script;
                if (type == atCopy || type == atMove)
                {
                    if (count <= 1)
                    {
                        char format[300];
                        _snprintf_s(format, _TRUNCATE, LoadStrU8(type == atCopy ? IDS_COPYDLGTITLE : IDS_MOVEDLGTITLE), expanded); // UTF-8 template: the composed text is UTF-8 (feature 127)
                        SalU8TrimIncompleteTail(format); // a cut text ends at a whole character (feature 127)
                        _snprintf_s(subject, _TRUNCATE, format, formatedFileName);
                    }
                    else
                        _snprintf_s(subject, _TRUNCATE, LoadStrU8(type == atCopy ? IDS_COPYDLGTITLE : IDS_MOVEDLGTITLE), expanded);
                    SalU8TrimIncompleteTail(subject); // a cut text ends at a whole character (feature 127)
                    script = new COperations(1000, 500, DupStr(subject), DupStr(srcFolder), DupStr(path)); // feature 454: the items' folder
                }
                else
                    script = new COperations(1000, 500, NULL, NULL, NULL);
                if (script == NULL)
                    TRACE_E(LOW_MEMORY);
                else
                {
                    const char* caption;
                    std::optional<CPackAnsweringHere> answering; // feature 559: a server that does not answer can be given up
                    answering.emplace(srcFolder, type == atCopy || type == atMove ? path : NULL);
                    switch (type)
                    {
                    case atCopy:
                    {
                        caption = LoadStrU8(IDS_COPY);
                        script->ShowStatus = TRUE;
                        script->IsCopyOperation = TRUE;
                        script->IsCopyOrMoveOperation = TRUE;
                        break;
                    }

                    case atMove:
                    {
                        BOOL sameRootPath = HasTheSameRootPath(srcFolder, path);
                        script->SameRootButDiffVolume = sameRootPath && !HasTheSameRootPathAndVolume(srcFolder, path);
                        script->ShowStatus = !sameRootPath || script->SameRootButDiffVolume;
                        script->IsCopyOperation = FALSE;
                        script->IsCopyOrMoveOperation = TRUE;
                        caption = LoadStrU8(IDS_MOVE);
                        break;
                    }

                    case atDelete:
                        caption = LoadStrU8(IDS_DELETE);
                        break;
                    case atChangeCase:
                        caption = LoadStrU8(IDS_CHANGECASE);
                        break;
                    default:
                        caption = "";
                    }
                    if (criteriaPtr != NULL && criteriaPtr->UseSpeedLimit)
                        script->SetSpeedLimit(TRUE, criteriaPtr->SpeedLimit);
                    char captionBuf[200];
                    lstrcpyn(captionBuf, caption, _countof(captionBuf)); // otherwise the LoadStr buffer gets overwritten before being copied to the dialog's local buffer
                    caption = captionBuf;
                    HWND hFocusedWnd = GetFocus();
                    CreateSafeWaitWindow(LoadStrU8(IDS_ANALYSINGDIRTREEESC), NULL, 1000, TRUE, MainWindow->HWindow);
                    MainWindow->StartAnimate(); // example of  its usage
                    EnableWindow(MainWindow->HWindow, FALSE);

                    HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

                    script->InvertRecycleBin = invertRecycleBin;
                    script->CanUseRecycleBin = canUseRecycleBin;

                    char* auxTargetPath = NULL;
                    if (type == atCopy || type == atMove)
                        auxTargetPath = path;
                    BOOL res2 = BuildScriptMain(script, type, auxTargetPath, mask, count, indexes,
                                                f, NULL, &changeCaseData, countSizeMode != 0,
                                                criteriaPtr);
                    if (CSalAnswering::IsGivenUp())
                        res2 = FALSE;
                    // if there's nothing to do, don't show the progress dialog
                    BOOL emptyScript = script->Count == 0 && type != atCountSize;

                    // swapped to allow activation of the main window (must not be disabled), otherwise it switches to another app
                    EnableWindow(MainWindow->HWindow, TRUE);
                    DestroySafeWaitWindow();
                    if (type == atCountSize) // additional directory sizes have been calculated
                    {
                        // perform sorting if counting was done across multiple selected directories or all directories
                        if (((countSizeMode == 0 && dirs > 1) || countSizeMode == 2) && SortType == stSize)
                        {
                            ChangeSortType(stSize, FALSE, TRUE);
                        }

                        //            DirectorySizesHolder.Store(this); // store directory names and sizes

                        RefreshListBox(-1, -1, FocusedIndex, FALSE, FALSE); // recalculate column widths
                    }

                    // if Salamander is active, call SetFocus on the remembered window (SetFocus does not work
                    // when the main window is disabled - after deactivating/activating the disabled main window the active panel
                    // does not have focus)
                    HWND hwnd = GetForegroundWindow();
                    while (hwnd != NULL && hwnd != MainWindow->HWindow)
                        hwnd = GetParent(hwnd);
                    if (hwnd == MainWindow->HWindow)
                        SetFocus(hFocusedWnd);

                    SetCursor(oldCur);

                    BOOL cancel = FALSE;
                    if (!emptyScript && res2 && (type == atCopy || type == atMove))
                    {
                        BOOL occupiedSpTooBig = script->OccupiedSpace != CQuadWord(0, 0) &&
                                                script->BytesPerCluster != 0 && // we have disk information
                                                script->OccupiedSpace > script->FreeSpace &&
                                                !IsSambaDrivePath(path); // Samba returns incorrect cluster size, so we can only rely on TotalFileSize

                        if (occupiedSpTooBig ||
                            script->BytesPerCluster != 0 && // we have disk information
                                script->TotalFileSize > script->FreeSpace)
                        {
                            char buf1[50];
                            char buf2[50];
                            char buf3[800];
                            sprintf(buf3, LoadStrU8(IDS_NOTENOUGHSPACE),
                                    NumberToStr(buf1, occupiedSpTooBig ? script->OccupiedSpace : script->TotalFileSize),
                                    NumberToStr(buf2, script->FreeSpace));
                            cancel = SalMessageBox(HWindow, buf3,
                                                   caption, MB_YESNO | MB_ICONQUESTION | MSGBOXEX_ESCAPEENABLED) != IDYES;
                        }
                    }

                    answering.reset();
                    if (!cancel)
                    {
                        // prepare refresh of directories that are not auto-refreshed
                        if (!emptyScript && type != atCountSize)
                        {
                            if (type == atDelete || type == atChangeCase || type == atMove)
                            {
                                // change in the directory displayed in the panel and its subdirectories
                                script->SetWorkPath1(GetPath(), TRUE);
                            }
                            if (type == atCopy)
                            {
                                // change in the target directory and its subdirectories
                                script->SetWorkPath1(path, TRUE);
                            }
                            if (type == atMove)
                            {
                                // change in the target directory and its subdirectories
                                script->SetWorkPath2(path, TRUE);
                            }
                        }

                        if (!emptyScript &&
                            (!res2 || type == atCountSize ||
                             !StartProgressDialog(script, caption, NULL, NULL)))
                        {
                            if (res2 && type == atCountSize && countSizeMode == 0)
                            {
                                CSizeResultsDlg result(MainWindow->HWindow, script->TotalSize,
                                                       script->CompressedSize, script->OccupiedSpace,
                                                       script->FilesCount, script->DirsCount,
                                                       &script->Sizes);
                                result.Execute();
                            }
                            else
                                UpdateWindow(MainWindow->HWindow);
                            if (!script->IsGood())
                                script->ResetState();
                            FreeScript(script);
                        }
                        else // removing selected index
                        {
                            if (res2)
                            {
                                SetSel(FALSE, -1, TRUE);                        // explicit redraw
                                PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                            }
                            if (!emptyScript && nextFocus[0] != 0)
                            {
                                if (IsTreeActive()) // feature 454: the new name lies next to the items
                                    TreeSetNextFocusInFolder(srcFolder, nextFocus);
                                else
                                    strcpy(NextFocusName, nextFocus);
                                DontClearNextFocusName = TRUE;
                                if (type == atCopy && copyToExistingDir)
                                { // when copying to a directory, it is necessary (RefreshDirectory might not happen)
                                    PostMessage(HWindow, WM_USER_DONEXTFOCUS, 0, 0);
                                }
                            }
                            if (emptyScript) // if the script is empty we must deallocate it
                            {
                                if (!script->IsGood())
                                    script->ResetState();
                                FreeScript(script);
                            }
                            UpdateWindow(MainWindow->HWindow);
                        }
                    }
                    else
                    {
                        if (!script->IsGood())
                            script->ResetState();
                        FreeScript(script);
                    }
                    MainWindow->StopAnimate(); // example of its usage
                }
            }
        }
        //---
        if (indexes != NULL)
            delete[] (indexes);
        //---  if any Salamander window is active, suspend mode ends
        EndStopRefresh();
        EndSuspendMode();
        FilesActionInProgress = FALSE;
    }
}

// feature 542: a mail program is given the plain path (MAPI has no exact form of it) and would attach
// 'twin' for 'twin.': such a file is named to the user and nothing is sent. FALSE = stop
static BOOL EmailAddFile(CSimpleMAPI* mapi, const char* path, const CQuadWord* size)
{
    if (SalPathWin32Alters(path))
    {
        ShowShellNameRefused(MainWindow->HWindow, path);
        return FALSE;
    }
    return mapi->AddFile(path, size);
}

// extracts all subdirectories from 'path' directory and calls itself recursively
// adds files mapi
// returns TRUE, if everything succeeded; otherwise returns FALSE
BOOL EmailFilesAddDirectory(CSimpleMAPI* mapi, const char* path, BOOL* errGetFileSizeOfLnkTgtIgnAll)
{
    WIN32_FIND_DATAW file;
    CSalPathBuf myPath; // recursive function: keep the full path on the heap
    if (!myPath.Set(path) || !myPath.AddBackslash() || !myPath.Append("*"))
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    HANDLE find = SalFindFirstFile(myPath.Get(), &file);
    myPath.CutLastComponent(); // remove the "*"
    if (find == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES)
        {
            // feature 183: on the heap - a sprintf into a fixed buffer overran the stack with a long path
            CSalHeapString text;
            text.Printf(LoadStrU8(IDS_CANNOTREADDIR), path, GetErrorText(err));
            if (SalMessageBox(MainWindow->HWindow, text.Size() > 0 ? text.Get() : path, LoadStrU8(IDS_ERRORTITLE),
                              MB_OKCANCEL | MB_ICONEXCLAMATION) == IDCANCEL)
            {
                SetCursor(LoadCursor(NULL, IDC_WAIT));
                return FALSE; // user wants to quit
            }
            SetCursor(LoadCursor(NULL, IDC_WAIT));
        }
        return TRUE; // user wants to continue
    }
    BOOL ok = TRUE;
    char nameU8[SAL_FIND_NAME_U8]; // UTF-8 of cFileName
    do
    {
        SalConvertFindDataW(&file, NULL, nameU8, sizeof(nameU8), NULL, 0);
        if (nameU8[0] != 0 &&
            (nameU8[0] != '.' ||
             (nameU8[1] != 0 && (nameU8[1] != '.' || nameU8[2] != 0))))
        {
            if (!myPath.AppendComponent(nameU8))
            {
                TRACE_E(LOW_MEMORY);
                ok = FALSE;
                break;
            }
            if (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (!EmailFilesAddDirectory(mapi, myPath.Get(), errGetFileSizeOfLnkTgtIgnAll))
                {
                    ok = FALSE;
                    break;
                }
            }
            else
            {
                // links: size == 0, the file size must be obtained additionally via GetLinkTgtFileSize()
                BOOL cancel = FALSE;
                CQuadWord size(file.nFileSizeLow, file.nFileSizeHigh);
                if ((file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
                    !GetLinkTgtFileSize(MainWindow->HWindow, myPath.Get(), NULL, &size, &cancel, errGetFileSizeOfLnkTgtIgnAll))
                {
                    size.Set(file.nFileSizeLow, file.nFileSizeHigh);
                }
                if (cancel || !EmailAddFile(mapi, myPath.Get(), &size))
                {
                    ok = FALSE;
                    break;
                }
            }
            myPath.CutLastComponent(); // drop the appended name for the next item
        }
    } while (SalFindNextFile(find, &file));
    HANDLES(FindClose(find));
    return ok;
}

// pulls the selection from the panel and processes every item:
// if it's a directory, calls EmailFilesAddDirectory for it
// if it's a file, adds it to mapi
// if everything succeeds, creates the email
void CFilesWindow::EmailFiles()
{
    CALL_STACK_MESSAGE1("CFilesWindow::EmailFiles()");
    if (Dirs->Count + Files->Count == 0)
        return;
    if (!Is(ptDisk))
        return;

    CSalMaxPathBuffer pathBuf; // holds GetPath()+name
    char* path = pathBuf.Get();
    if (path == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }

    BeginStopRefresh(); // the snooper takes a break

    if (!FilesActionInProgress)
    {
        FilesActionInProgress = TRUE;

        CSimpleMAPI* mapi = new CSimpleMAPI;
        if (mapi != NULL)
        {
            if (mapi->Init(HWindow))
            {
                BOOL send = TRUE;
                int selCount = GetSelCount();
                int alloc = (selCount == 0 ? 1 : selCount);

                int* indexes;
                indexes = new int[alloc];
                if (indexes == NULL)
                {
                    TRACE_E(LOW_MEMORY);
                }
                else
                {
                    HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

                    if (selCount > 0)
                        GetSelItems(selCount, indexes);
                    else
                        indexes[0] = GetCaretIndex();

                    CFileData* f;

                    int l = (int)strlen(GetPath());
                    memmove(path, GetPath(), l);
                    if (path[l - 1] != '\\')
                        path[l++] = '\\';
                    char* name = path + l;
                    BOOL errGetFileSizeOfLnkTgtIgnAll = FALSE;
                    for (int i = 0; i < alloc; i++)
                    {
                        if (indexes[i] >= 0 && indexes[i] < Dirs->Count + Files->Count)
                        {
                            BOOL isDir = indexes[i] < Dirs->Count;
                            f = (indexes[i] < Dirs->Count) ? &Dirs->At(indexes[i]) : &Files->At(indexes[i] - Dirs->Count);
                            strcpy(name, f->Name);
                            if (isDir)
                            {
                                if (!EmailFilesAddDirectory(mapi, path, &errGetFileSizeOfLnkTgtIgnAll))
                                {
                                    send = FALSE;
                                    break;
                                }
                            }
                            else
                            {
                                // links: f->Size == 0, file size must be obtained additionally via GetLinkTgtFileSize()
                                BOOL cancel = FALSE;
                                CQuadWord size = f->Size;
                                if ((f->Attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
                                    !GetLinkTgtFileSize(HWindow, path, NULL, &size, &cancel, &errGetFileSizeOfLnkTgtIgnAll))
                                {
                                    size = f->Size;
                                }
                                if (cancel || !EmailAddFile(mapi, path, &size))
                                {
                                    send = FALSE;
                                    break;
                                }
                            }
                        }
                    }
                    delete[] (indexes);
                    SetCursor(oldCur);
                }
                if (send && mapi->GetFilesCount() == 0)
                {
                    // no file to send; display information and exit
                    SalMessageBox(HWindow, LoadStrU8(IDS_WANTEMAIL_NOFILE), LoadStrU8(IDS_INFOTITLE),
                                  MB_OK | MB_ICONINFORMATION);
                    send = FALSE;
                }
                if (send)
                {
                    int ret = IDYES;
                    BOOL dontShow = !Configuration.CnfrmSendEmail;
                    if (!dontShow)
                    {
                        char expanded[200];
                        char totalSize[100];
                        char text[1000];
                        ExpandPluralFilesDirs(expanded, 200, mapi->GetFilesCount(), 0, epfdmNormal, FALSE);
                        CQuadWord size;
                        mapi->GetTotalSize(&size);
                        PrintDiskSize(totalSize, size, 0);
                        sprintf(text, LoadStrU8(IDS_CONFIRM_EMAIL), expanded, totalSize);

                        MSGBOXEX_PARAMS params;
                        memset(&params, 0, sizeof(params));
                        params.HParent = HWindow;
                        params.Flags = MSGBOXEX_YESNO | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_ICONQUESTION | MSGBOXEX_SILENT | MSGBOXEX_HINT;
                        params.Caption = LoadStrU8(IDS_QUESTION);
                        params.Text = text;
                        params.CheckBoxText = LoadStrU8(IDS_DONTSHOWAGAINSE);
                        params.CheckBoxValue = &dontShow;
                        ret = SalMessageBoxEx(&params);
                        Configuration.CnfrmSendEmail = !dontShow;
                    }
                    if (ret == IDYES)
                    {
                        SimpleMAPISendMail(HWindow, mapi); // the default mail app (feature 544); handles destruction of the 'mapi' object
                    }
                    else
                        delete mapi;
                }
                else
                    delete mapi;
            }
            else
                delete mapi;
        }
        else
            TRACE_E(LOW_MEMORY);
        FilesActionInProgress = FALSE;
    }
    EndStopRefresh(); // the snooper starts again now
}

BOOL CFilesWindow::OpenFocusedInOtherPanel(BOOL activate)
{
    CFilesWindow* otherPanel = (this == MainWindow->LeftPanel) ? MainWindow->RightPanel : MainWindow->LeftPanel;
    if (otherPanel == NULL)
        return FALSE;

    // allow opening the up-dir
    //  if (FocusedIndex == 0 && FocusedIndex < Dirs->Count &&
    //      strcmp(Dirs->At(0).Name, "..") == 0) return FALSE;   // do not handle the up-dir
    if (FocusedIndex < 0 || FocusedIndex >= Files->Count + Dirs->Count)
        return FALSE; // ignore invalid index

    // feature 097: the location + name on the heap, whole (it was cut at 519 bytes in
    // char[2 * MAX_PATH], and the cut path was then opened in the other panel)
    CSalHeapString buffBuf;
    if (!buffBuf.Copy("", SAL_TAB_LOCATION_MAX))
        return FALSE;
    char* buff = buffBuf.Get();
    int buffSize = buffBuf.Size();

    CFileData* file = (FocusedIndex < Dirs->Count) ? &Dirs->At(FocusedIndex) : &Files->At(FocusedIndex - Dirs->Count);

    if (Is(ptDisk) || Is(ptZIPArchive))
    {
        GetGeneralPath(buff, buffSize);
        BOOL nethoodPath = FALSE;
        if (FocusedIndex == 0 && 0 < Dirs->Count && strcmp(Dirs->At(0).Name, "..") == 0 &&
            IsUNCRootPath(buff)) // up-dir on a UNC root path => switch to Nethood
        {
            char* s = buff + 2;
            while (*s != 0 && *s != '\\')
                s++;
            CPluginData* nethoodPlugin = NULL;
            char doublePath[2 * MAX_PATH];
            if (*s == '\\' && Plugins.GetFirstNethoodPluginFSName(doublePath, &nethoodPlugin))
            {
                nethoodPath = TRUE;
                *s = 0;
                int len = (int)strlen(doublePath);
                memmove(buff + len + 1, buff, strlen(buff) + 1);
                memcpy(buff, doublePath, len);
                buff[len] = ':';
            }
            else
            { // feature 284: no Network plugin - the other panel offers the server's shares,
                // the way Change Directory does with "\\server\" (feature 125)
                char uncServerPath[SAL_ROOT_PATH_SIZE];
                if (Is(ptDisk) && SalUncShareRootServerPath(buff, uncServerPath, _countof(uncServerPath)))
                {
                    nethoodPath = TRUE; // the location is complete: no item name is appended
                    lstrcpyn(buff, uncServerPath, buffSize);
                }
            }
        }
        if (!nethoodPath)
        {
            SalPathAddBackslash(buff, buffSize);
            int l = (int)strlen(buff);
            lstrcpyn(buff + l, file->Name, buffSize - l);
        }
    }
    else if (Is(ptPluginFS) && GetPluginFS()->NotEmpty())
    {
        strcpy(buff, GetPluginFS()->GetPluginFSName());
        strcat(buff, ":");
        int l = (int)strlen(buff);
        int isDir;
        if (FocusedIndex == 0 && 0 < Dirs->Count && strcmp(Dirs->At(0).Name, "..") == 0)
            isDir = 2;
        else
            isDir = (FocusedIndex < Dirs->Count ? 1 : 0);
        if (!GetPluginFS()->GetFullName(*file, isDir, buff + l, GetPluginFS()->SizeFor(SAL_MAX_PATH_UTF8 - l, 2 * MAX_PATH - l)))
            buff[0] = 0;
    }

    if (buff[0] != 0)
    {
        int failReason;
        BOOL ret = otherPanel->ChangeDir(buff, -1, NULL, 3 /* change-dir */, &failReason, FALSE);
        if (activate && this == MainWindow->GetActivePanel())
        {
            if (ret || (failReason == CHPPFR_SUCCESS ||
                        failReason == CHPPFR_SHORTERPATH ||
                        failReason == CHPPFR_FILENAMEFOCUSED))
            {
                // if the path changed in the other panel, activate the panel
                MainWindow->ChangePanel();
                return TRUE;
            }
        }
    }
    return FALSE;
}

void CFilesWindow::ChangePathToOtherPanelPath()
{
    CFilesWindow* panel = (this == MainWindow->LeftPanel) ? MainWindow->RightPanel : MainWindow->LeftPanel;
    if (panel == NULL)
        return;

    if (panel->Is(ptDisk))
    {
        ChangePathToDisk(HWindow, panel->GetPath());
    }
    else
    {
        if (panel->Is(ptZIPArchive))
        {
            ChangePathToArchive(panel->GetZIPArchive(), panel->GetZIPPath());
        }
        else
        {
            if (panel->Is(ptPluginFS))
            {
                CSalMaxPathBuffer path; // feature 528
                if (path.Get() != NULL && panel->GetPluginFS()->GetCurrentFullPath(path, path.Size()))
                    ChangeDir(path, -1, NULL, 3 /*change-dir*/, NULL, FALSE);
            }
        }
    }
}

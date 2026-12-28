// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "cfgdlg.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "filesbox.h"
#include "dialogs.h"
#include "snooper.h"
#include "worker.h"
#include "cache.h"
#include "salheapstr.h" // feature 095
#include "salmaskname.h" // feature 141
#include "usermenu.h"
#include "execute.h"
#include "pack.h"
#include "viewer.h"
#include "codetbl.h"
#include "find.h"
#include "menu.h"
#include "salwintext.h"
#include "common/salpathfits.h" // feature 525
#include "shellib.h"            // feature 542
#include "salexactpath.h"       // feature 542
#include "saliconset.h"         // feature 563: SalIconSetPluginId
#include "common/salviewnext.h" // feature 563
#include "viewnext.h" // feature 563

//
// ****************************************************************************
// CFilesWindow
//

void CFilesWindow::Convert()
{
    CALL_STACK_MESSAGE1("CFilesWindow::Convert()");
    if (Dirs->Count + Files->Count == 0)
        return;
    BeginStopRefresh(); // snooper takes a break

    if (!FilesActionInProgress)
    {
        FilesActionInProgress = TRUE;

        BOOL subDir;
        if (Dirs->Count > 0)
            subDir = (strcmp(Dirs->At(0).Name, "..") == 0);
        else
            subDir = FALSE;

        CConvertFilesDlg convertDlg(HWindow, SelectionContainsDirectory());
        while (1)
        {
            if (convertDlg.Execute() == IDOK)
            {
                UpdateWindow(MainWindow->HWindow);
                if (convertDlg.CodeType == 0 && convertDlg.EOFType == 0)
                    break; // nothing to do

                CCriteriaData filter;
                filter.UseMasks = TRUE;
                filter.Masks.SetMasksString(convertDlg.Mask);
                int errpos = 0;
                if (!filter.Masks.PrepareMasks(errpos))
                    break; // invalid mask

                if (CheckPath(TRUE) != ERROR_SUCCESS) // the path we need to work on failed
                {
                    FilesActionInProgress = FALSE;
                    EndStopRefresh(); // snooper will start again now
                    return;
                }

                CConvertData dlgData;

                dlgData.EOFType = convertDlg.EOFType;

                // the CodeTables object was initialized in the Convert dialog
                if (!CodeTables.GetCode(dlgData.CodeTable, convertDlg.CodeType))
                {
                    // if we fail to obtain the encoding table or no encoding is selected,
                    // perform one-to-one encoding, i.e. no conversion
                    int i;
                    for (i = 0; i < 256; i++)
                        dlgData.CodeTable[i] = i;
                }

                //---  determine which directories and files are selected
                int* indexes = NULL;
                CFileData* f = NULL;
                int count = GetSelCount();
                if (count != 0)
                {
                    indexes = new int[count];
                    if (indexes == NULL)
                    {
                        TRACE_E(LOW_MEMORY);
                        FilesActionInProgress = FALSE;
                        EndStopRefresh(); // snooper will start again now
                        return;
                    }
                    GetSelItems(count, indexes);
                }
                else // nothing is selected
                {
                    int i = GetCaretIndex();
                    if (i < 0 || i >= Dirs->Count + Files->Count)
                    {
                        FilesActionInProgress = FALSE;
                        EndStopRefresh(); // snooper will start again now
                        return;           // invalid index (no files)
                    }
                    if (i == 0 && subDir)
                    {
                        FilesActionInProgress = FALSE;
                        EndStopRefresh(); // snooper will start again now
                        return;           // we do not work with ".."
                    }
                    f = (i < Dirs->Count) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                }
                //---
                COperations* script = new COperations(1000, 500, NULL, NULL, NULL);
                if (script == NULL)
                    TRACE_E(LOW_MEMORY);
                else
                {
                    HWND hFocusedWnd = GetFocus();
                    CreateSafeWaitWindow(LoadStrU8(IDS_ANALYSINGDIRTREEESC), NULL, 1000, TRUE, MainWindow->HWindow);
                    EnableWindow(MainWindow->HWindow, FALSE);

                    HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

                    BOOL res;
                    {
                        CPackAnsweringHere answering(GetPath(), NULL); // feature 559
                        res = BuildScriptMain(script, convertDlg.SubDirs ? atRecursiveConvert : atConvert,
                                              NULL, NULL, count, indexes, f, NULL, NULL, FALSE, &filter) &&
                              !CSalAnswering::IsGivenUp();
                    }
                    if (script->Count == 0)
                        res = FALSE;
                    // reordered to allow the main window to activate (must not be disabled), otherwise it switches to another app
                    EnableWindow(MainWindow->HWindow, TRUE);
                    DestroySafeWaitWindow();

                    // if Salamander is active, call SetFocus on the stored window (SetFocus fails
                    // if the main window is disabled - after deactivation/activation of the disabled main window the active panel
                    // does not have focus)
                    HWND hwnd = GetForegroundWindow();
                    while (hwnd != NULL && hwnd != MainWindow->HWindow)
                        hwnd = GetParent(hwnd);
                    if (hwnd == MainWindow->HWindow)
                        SetFocus(hFocusedWnd);

                    SetCursor(oldCur);

                    // prepare refresh of manually refreshed directories
                    // change in the directory displayed in the panel and also in subdirectories if work was done there as well
                    script->SetWorkPath1(GetPath(), convertDlg.SubDirs);

                    if (!res || !StartProgressDialog(script, LoadStrU8(IDS_CONVERTTITLE), NULL, &dlgData))
                    {
                        if (script->IsGood() && script->Count == 0)
                        {
                            SalMessageBox(HWindow, LoadStrU8(IDS_NOFILE_MATCHEDMASK), LoadStrU8(IDS_INFOTITLE),
                                          MB_OK | MB_ICONINFORMATION);

                            // none of the files had to pass through the mask filter
                            SetSel(FALSE, -1, TRUE);                        // explicit repaint
                            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // selection change notify
                        }
                        UpdateWindow(MainWindow->HWindow);
                        if (!script->IsGood())
                            script->ResetState();
                        FreeScript(script);
                    }
                    else // removal of selection index (no waiting for operation finish, operation runs in another thread)
                    {
                        SetSel(FALSE, -1, TRUE);                        // explicit repaint
                        PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // selection change notify
                        UpdateWindow(MainWindow->HWindow);
                    }
                }
                //---
                if (indexes != NULL)
                    delete[] (indexes);
            }
            UpdateWindow(MainWindow->HWindow);
            break;
        }
        FilesActionInProgress = FALSE;
    }
    EndStopRefresh(); // snooper will start again now
}

void CFilesWindow::ChangeAttr(BOOL setCompress, BOOL compressed, BOOL setEncryption, BOOL encrypted)
{
    CALL_STACK_MESSAGE5("CFilesWindow::ChangeAttr(%d, %d, %d, %d)", setCompress, compressed, setEncryption, encrypted);
    if (Dirs->Count + Files->Count == 0)
        return;
    int selectedCount = GetSelCount();
    if (selectedCount == 0 || selectedCount == 1)
    {
        int index;
        if (selectedCount == 0)
            index = GetCaretIndex();
        else
            GetSelItems(1, &index);
        // focus is on UpDir -- nothing to convert
        if (Dirs->Count > 0 && index == 0 && strcmp(Dirs->At(0).Name, "..") == 0)
            return;
    }
    BeginStopRefresh(); // snooper takes a break

    // if no item is selected, select the one under focus and store its name
    CSalHeapString temporarySelected; // feature 163: the whole name (a cut one stayed selected)
    if ((!setCompress || Configuration.CnfrmNTFSPress) &&
        (!setEncryption || Configuration.CnfrmNTFSCrypt))
    {
        SelectFocusedItemAndGetName(temporarySelected);
    }

    if (Is(ptDisk))
    {
        if (!FilesActionInProgress)
        {
            FilesActionInProgress = TRUE;

            BOOL subDir;
            if (Dirs->Count > 0)
                subDir = (strcmp(Dirs->At(0).Name, "..") == 0);
            else
                subDir = FALSE;

            // not filled for Compress / Encrypt, the dialog object takes them all the same (feature 546)
            DWORD attr = 0, attrDiff = 0;
            SYSTEMTIME timeModified = {};
            SYSTEMTIME timeCreated = {};
            SYSTEMTIME timeAccessed = {};
            if (!setCompress && !setEncryption)
            {
                int count = GetSelCount();
                if (count == 1 || count == 0)
                {
                    int index;
                    if (count == 0)
                        index = GetCaretIndex();
                    else
                        GetSelItems(1, &index);
                    if (index >= 0 && index < Files->Count + Dirs->Count)
                    {
                        CFileData* f = (index < Dirs->Count) ? &Dirs->At(index) : &Files->At(index - Dirs->Count);
                        if (strcmp(f->Name, "..") != 0)
                        {
                            BOOL isDir = index < Dirs->Count;

                            BOOL timeObtained = FALSE;

                            // retrieve the file times
                            CSalMaxPathBuffer fileName; // low memory: the listed times below (feature 525)
                            if (fileName.Get() == NULL)
                                TRACE_E(LOW_MEMORY);
                            else
                            {
                                strcpy(fileName, GetPath());
                                if (!SalPathAppend(fileName, f->Name, fileName.Size()))
                                    fileName[0] = 0; // never the times of the folder itself
                            }

                            WIN32_FIND_DATAW findW;
                            HANDLE hFind = fileName.Get() != NULL && fileName[0] != 0 ? SalFindFirstFile(fileName, &findW) : INVALID_HANDLE_VALUE;
                            if (hFind != INVALID_HANDLE_VALUE)
                            {
                                HANDLES(FindClose(hFind));

                                FILETIME ft;
                                if (FileTimeToLocalFileTime(&findW.ftCreationTime, &ft) &&
                                    FileTimeToSystemTime(&ft, &timeCreated) &&
                                    FileTimeToLocalFileTime(&findW.ftLastAccessTime, &ft) &&
                                    FileTimeToSystemTime(&ft, &timeAccessed) &&
                                    FileTimeToLocalFileTime(&findW.ftLastWriteTime, &ft) &&
                                    FileTimeToSystemTime(&ft, &timeModified))
                                {
                                    timeObtained = TRUE;
                                }
                            }
                            if (!timeObtained)
                            {
                                // if we failed to obtain the time from the file, use at least the one we have
                                FILETIME ft;
                                if (!FileTimeToLocalFileTime(&f->LastWrite, &ft) ||
                                    !FileTimeToSystemTime(&ft, &timeModified))
                                {
                                    GetLocalTime(&timeModified); // the time we have is invalid, use the current time
                                }
                                timeCreated = timeModified;
                                timeAccessed = timeModified;
                            }

                            attr = f->Attr;
                            attrDiff = 0;
                            count = -1;
                        }
                    }
                }
                if (count != -1)
                {
                    GetLocalTime(&timeModified);
                    timeAccessed = timeModified;
                    timeCreated = timeModified;
                    attr = 0;
                    attrDiff = 0;
                    BOOL first = TRUE;

                    int totalCount = Dirs->Count + Files->Count;
                    CFileData* f;
                    int i;
                    for (i = 0; i < totalCount; i++)
                    {
                        BOOL isDir = i < Dirs->Count;
                        f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                        if (i == 0 && isDir && strcmp(Dirs->At(0).Name, "..") == 0)
                            continue;
                        if (f->Selected == 1)
                        {
                            if (first)
                            {
                                attr = f->Attr;
                                first = FALSE;
                            }
                            else
                            {
                                if (f->Attr != attr)
                                    attrDiff |= f->Attr ^ attr;
                            }
                        }
                    }
                }
            }

            CChangeAttrDialog chDlg(HWindow, attr, attrDiff,
                                    SelectionContainsDirectory(), FileBasedCompression,
                                    FileBasedEncryption,
                                    &timeModified, &timeCreated, &timeAccessed);
            if (setCompress || setEncryption)
            {
                chDlg.Archive = 2;
                chDlg.ReadOnly = 2;
                chDlg.Hidden = 2;
                chDlg.System = 2;
                if (setCompress)
                {
                    chDlg.Compressed = compressed;
                    chDlg.Encrypted = compressed ? 0 : 2; // compression excludes encryption; without compression encryption may remain as is
                }
                else
                {
                    chDlg.Compressed = encrypted ? 0 : 2; // encryption excludes compression; without encryption compression may remain as is
                    chDlg.Encrypted = encrypted;
                }
                chDlg.ChangeTimeModified = FALSE;
                chDlg.ChangeTimeCreated = FALSE;
                chDlg.ChangeTimeAccessed = FALSE;
                chDlg.RecurseSubDirs = TRUE;

                if (setCompress && Configuration.CnfrmNTFSPress || // ask whether to compress/decompress
                    setEncryption && Configuration.CnfrmNTFSCrypt) // ask whether to encrypt/decrypt
                {
                    char subject[MAX_PATH + 100];
                    char expanded[200];
                    int count = GetSelCount();
                    char path[SAL_FIND_NAME_U8]; // AlterFileName copies a full name unbounded (feature 027; was MAX_PATH)
                    if (count > 1)
                    {
                        int totalCount = Dirs->Count + Files->Count;
                        int files = 0;
                        int dirs = 0;
                        CFileData* f;
                        int i;
                        for (i = 0; i < totalCount; i++)
                        {
                            BOOL isDir = i < Dirs->Count;
                            f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                            if (i == 0 && isDir && strcmp(Dirs->At(0).Name, "..") == 0)
                                continue;
                            if (f->Selected == 1)
                            {
                                if (isDir)
                                    dirs++;
                                else
                                    files++;
                            }
                        }

                        ExpandPluralFilesDirs(expanded, 200, files, dirs, epfdmNormal, FALSE, TRUE);
                    }
                    else
                    {
                        int index;
                        if (count == 0)
                            index = GetCaretIndex();
                        else
                            GetSelItems(1, &index);

                        BOOL isDir = index < Dirs->Count;
                        CFileData* f = isDir ? &Dirs->At(index) : &Files->At(index - Dirs->Count);
                        AlterFileName(path, f->Name, -1, Configuration.FileNameFormat, 0, index < Dirs->Count);
                        lstrcpy(expanded, LoadStrU8(isDir ? IDS_QUESTION_DIRECTORY : IDS_QUESTION_FILE));
                    }
                    int resTextID;
                    int resTitleID;
                    if (setCompress)
                    {
                        resTextID = compressed ? IDS_CONFIRM_NTFSCOMPRESS : IDS_CONFIRM_NTFSUNCOMPRESS;
                        resTitleID = compressed ? IDS_CONFIRM_NTFSCOMPRESS_TITLE : IDS_CONFIRM_NTFSUNCOMPRESS_TITLE;
                    }
                    else
                    {
                        resTextID = encrypted ? IDS_CONFIRM_NTFSENCRYPT : IDS_CONFIRM_NTFSDECRYPT;
                        resTitleID = encrypted ? IDS_CONFIRM_NTFSENCRYPT_TITLE : IDS_CONFIRM_NTFSDECRYPT_TITLE;
                    }
                    sprintf(subject, LoadStrU8(resTextID), expanded);
                    CTruncatedString str;
                    str.Set(subject, count > 1 ? NULL : path);
                    CMessageBox msgBox(HWindow, MSGBOXEX_YESNO | MSGBOXEX_ESCAPEENABLED | MSGBOXEX_ICONQUESTION | MSGBOXEX_SILENT,
                                       LoadStrU8(resTitleID), &str, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL);
                    if (msgBox.Execute() != IDYES)
                    {
                        // if we selected an item, deselect it again
                        UnselectItemWithName(temporarySelected.Text());
                        FilesActionInProgress = FALSE;
                        EndStopRefresh(); // snooper will start again now
                        return;
                    }
                    UpdateWindow(MainWindow->HWindow);
                }
            }
            if (setCompress || setEncryption || chDlg.Execute() == IDOK)
            {
                UpdateWindow(MainWindow->HWindow);

                if (CheckPath(TRUE) != ERROR_SUCCESS)
                {
                    // if we selected an item, we deselect it again
                    UnselectItemWithName(temporarySelected.Text());
                    FilesActionInProgress = FALSE;
                    EndStopRefresh(); // snooper will start again now
                    return;
                }

                CChangeAttrsData dlgData;
                dlgData.ChangeTimeModified = chDlg.ChangeTimeModified;
                if (dlgData.ChangeTimeModified)
                {
                    FILETIME ft;
                    SystemTimeToFileTime(&chDlg.TimeModified, &ft);
                    LocalFileTimeToFileTime(&ft, &dlgData.TimeModified);
                }
                dlgData.ChangeTimeCreated = chDlg.ChangeTimeCreated;
                if (dlgData.ChangeTimeCreated)
                {
                    FILETIME ft;
                    SystemTimeToFileTime(&chDlg.TimeCreated, &ft);
                    LocalFileTimeToFileTime(&ft, &dlgData.TimeCreated);
                }
                dlgData.ChangeTimeAccessed = chDlg.ChangeTimeAccessed;
                if (dlgData.ChangeTimeAccessed)
                {
                    FILETIME ft;
                    SystemTimeToFileTime(&chDlg.TimeAccessed, &ft);
                    LocalFileTimeToFileTime(&ft, &dlgData.TimeAccessed);
                }
                //---  determine which directories and files are selected
                int* indexes = NULL;
                CFileData* f = NULL;
                int count = GetSelCount();
                if (count != 0)
                {
                    indexes = new int[count];
                    if (indexes == NULL)
                    {
                        TRACE_E(LOW_MEMORY);
                        // if we selected an item, we deselect it again
                        UnselectItemWithName(temporarySelected.Text());
                        FilesActionInProgress = FALSE;
                        EndStopRefresh(); // snooper will start again now
                        return;
                    }
                    GetSelItems(count, indexes);
                }
                else // nothing is selected
                {
                    int i = GetCaretIndex();
                    if (i < 0 || i >= Dirs->Count + Files->Count)
                    {
                        // if we selected an item, we deselect it again
                        UnselectItemWithName(temporarySelected.Text());
                        FilesActionInProgress = FALSE;
                        EndStopRefresh(); // snooper will start again now
                        return;           // invalid index (no files)
                    }
                    if (i == 0 && subDir)
                    {
                        // if we selected an item, we deselect it again
                        UnselectItemWithName(temporarySelected.Text());
                        FilesActionInProgress = FALSE;
                        EndStopRefresh(); // snooper will start again now
                        return;           // we do not work with ".."
                    }
                    f = (i < Dirs->Count) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                }
                //---
                COperations* script = new COperations(1000, 500, NULL, NULL, NULL);
                if (script == NULL)
                    TRACE_E(LOW_MEMORY);
                else
                {
                    HWND hFocusedWnd = GetFocus();
                    CreateSafeWaitWindow(LoadStrU8(IDS_ANALYSINGDIRTREEESC), NULL, 1000, TRUE, MainWindow->HWindow);
                    EnableWindow(MainWindow->HWindow, FALSE);

                    HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

                    // ensure a correct relationship between Compressed and Encrypted
                    if (chDlg.Encrypted == 1)
                    {
                        if (chDlg.Compressed != 0)
                            TRACE_E("CFilesWindow::ChangeAttr(): unexpected value of chDlg.Compressed!");
                        chDlg.Compressed = 0;
                    }
                    else
                    {
                        if (chDlg.Compressed == 1)
                        {
                            if (chDlg.Encrypted != 0)
                                TRACE_E("CFilesWindow::ChangeAttr(): unexpected value of chDlg.Encrypted!");
                            chDlg.Encrypted = 0;
                        }
                    }

                    CAttrsData attrsData;
                    attrsData.AttrAnd = 0xFFFFFFFF;
                    attrsData.AttrOr = 0;
                    attrsData.SubDirs = chDlg.RecurseSubDirs;
                    attrsData.ChangeCompression = FALSE;
                    attrsData.ChangeEncryption = FALSE;
                    dlgData.ChangeCompression = FALSE;
                    dlgData.ChangeEncryption = FALSE;

                    if (chDlg.Archive == 0)
                        attrsData.AttrAnd &= ~(FILE_ATTRIBUTE_ARCHIVE);
                    if (chDlg.ReadOnly == 0)
                        attrsData.AttrAnd &= ~(FILE_ATTRIBUTE_READONLY);
                    if (chDlg.Hidden == 0)
                        attrsData.AttrAnd &= ~(FILE_ATTRIBUTE_HIDDEN);
                    if (chDlg.System == 0)
                        attrsData.AttrAnd &= ~(FILE_ATTRIBUTE_SYSTEM);
                    if (chDlg.Compressed == 0)
                    {
                        attrsData.AttrAnd &= ~(FILE_ATTRIBUTE_COMPRESSED);
                        attrsData.ChangeCompression = TRUE;
                        dlgData.ChangeCompression = TRUE;
                    }
                    if (chDlg.Encrypted == 0)
                    {
                        attrsData.AttrAnd &= ~(FILE_ATTRIBUTE_ENCRYPTED);
                        attrsData.ChangeEncryption = TRUE;
                        dlgData.ChangeEncryption = TRUE;
                    }

                    if (chDlg.Archive == 1)
                        attrsData.AttrOr |= FILE_ATTRIBUTE_ARCHIVE;
                    if (chDlg.ReadOnly == 1)
                        attrsData.AttrOr |= FILE_ATTRIBUTE_READONLY;
                    if (chDlg.Hidden == 1)
                        attrsData.AttrOr |= FILE_ATTRIBUTE_HIDDEN;
                    if (chDlg.System == 1)
                        attrsData.AttrOr |= FILE_ATTRIBUTE_SYSTEM;
                    if (chDlg.Compressed == 1)
                    {
                        attrsData.AttrOr |= FILE_ATTRIBUTE_COMPRESSED;
                        attrsData.ChangeCompression = TRUE;
                        dlgData.ChangeCompression = TRUE;
                    }
                    if (chDlg.Encrypted == 1)
                    {
                        attrsData.AttrOr |= FILE_ATTRIBUTE_ENCRYPTED;
                        attrsData.ChangeEncryption = TRUE;
                        dlgData.ChangeEncryption = TRUE;
                    }

                    script->ClearReadonlyMask = 0xFFFFFFFF;
                    BOOL res;
                    {
                        CPackAnsweringHere answering(GetPath(), NULL); // feature 559
                        res = BuildScriptMain(script, atChangeAttrs, NULL, NULL, count,
                                              indexes, f, &attrsData, NULL, FALSE, NULL) &&
                              !CSalAnswering::IsGivenUp();
                    }
                    if (script->Count == 0)
                        res = FALSE;
                    // reordered to allow the main window to activate (must not be disabled), otherwise it switches to another app
                    EnableWindow(MainWindow->HWindow, TRUE);
                    DestroySafeWaitWindow();

                    // if Salamander is active, call SetFocus on the stored window (SetFocus fails
                    // if the main window is disabled - after deactivation/activation of the disabled main window the active panel
                    // does not have focus)
                    HWND hwnd = GetForegroundWindow();
                    while (hwnd != NULL && hwnd != MainWindow->HWindow)
                        hwnd = GetParent(hwnd);
                    if (hwnd == MainWindow->HWindow)
                        SetFocus(hFocusedWnd);

                    SetCursor(oldCur);

                    // prepare refresh of manually refreshed directories
                    // change in the directory displayed in the panel and also in subdirectories if work was done there as well
                    script->SetWorkPath1(GetPath(), chDlg.RecurseSubDirs);

                    if (!res || !StartProgressDialog(script, LoadStrU8(IDS_CHANGEATTRSTITLE), &dlgData, NULL))
                    {
                        UpdateWindow(MainWindow->HWindow);
                        if (!script->IsGood())
                            script->ResetState();
                        FreeScript(script);
                    }
                    else // removal of selection index (no waiting for operation finish, operation runs in another thread)
                    {
                        SetSel(FALSE, -1, TRUE);                        // explicit repaint
                        PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // selection change notify
                        UpdateWindow(MainWindow->HWindow);
                    }
                }
                //---
                if (indexes != NULL)
                    delete[] (indexes);
                //---  if a Salamander window is active, end suspend mode
            }
            UpdateWindow(MainWindow->HWindow);
            FilesActionInProgress = FALSE;
        }
    }
    else
    {
        if (Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
            GetPluginFS()->IsServiceSupported(FS_SERVICE_CHANGEATTRS)) // FS is in the panel
        {
            // lower the thread priority to "normal" (so the operations don't overload the machine)
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

            int panel = MainWindow->LeftPanel == this ? PANEL_LEFT : PANEL_RIGHT;

            int count = GetSelCount();
            int selectedDirs = 0;
            if (count > 0)
            {
                // count how many directories are selected (the rest of the selected items are files)
                int i;
                for (i = 0; i < Dirs->Count; i++) // ".." cannot be selected, the check would be unnecessary
                {
                    if (Dirs->At(i).Selected)
                        selectedDirs++;
                }
            }
            else
                count = 0;

            BOOL success = GetPluginFS()->ChangeAttributes(GetPluginFS()->GetPluginFSName(), HWindow,
                                                           panel, count - selectedDirs, selectedDirs);

            // raise the thread priority again, the operation has finished
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

            if (success) // success -> unselect
            {
                SetSel(FALSE, -1, TRUE);                        // explicit repaint
                PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // selection change notify
                UpdateWindow(MainWindow->HWindow);
            }
        }
    }
    // if we selected an item, we deselect it again
    UnselectItemWithName(temporarySelected.Text());

    EndStopRefresh(); // snooper will start again now
}

void CFilesWindow::FindFile()
{
    CALL_STACK_MESSAGE1("CFilesWindow::FindFile()");
    if (Is(ptDisk) && CheckPath(TRUE) != ERROR_SUCCESS)
        return;

    if (Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
        GetPluginFS()->IsServiceSupported(FS_SERVICE_OPENFINDDLG))
    { // try to open Find for the FS in the panel; if it succeeds, there is no point in opening the standard Find dialog
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
        BOOL done = GetPluginFS()->OpenFindDialog(GetPluginFS()->GetPluginFSName(),
                                                  this == MainWindow->LeftPanel ? PANEL_LEFT : PANEL_RIGHT);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        if (done)
            return;
    }

    if (SystemPolicies.GetNoFind() || SystemPolicies.GetNoShellSearchButton())
    {
        MSGBOXEX_PARAMS params;
        memset(&params, 0, sizeof(params));
        params.HParent = HWindow;
        params.Flags = MSGBOXEX_OK | MSGBOXEX_ICONEXCLAMATION;
        params.Caption = LoadStrU8(IDS_POLICIESRESTRICTION_TITLE);
        params.Text = LoadStrU8(IDS_POLICIESRESTRICTION);
        SalMessageBoxEx(&params);
        return;
    }

    OpenFindDialog(MainWindow->HWindow, Is(ptDisk) ? GetPath() : "");
}

void CFilesWindow::ViewFile(char* name, BOOL altView, DWORD handlerID, int enumFileNamesSourceUID,
                            int enumFileNamesLastFileIndex)
{
    CALL_STACK_MESSAGE6("CFilesWindow::ViewFile(%s, %d, %u, %d, %d)", name, altView, handlerID,
                        enumFileNamesSourceUID, enumFileNamesLastFileIndex);
    // verify that the file is on an accessible path
    CSalMaxPathBuffer path; // long-path capable (feature 012): the internal viewer/file APIs accept long paths
    if (path.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    if (name == NULL) // file from the panel
    {
        if (Is(ptDisk) || Is(ptZIPArchive))
        {
            if (CheckPath(TRUE) != ERROR_SUCCESS)
                return;
        }
    }
    else // file from a Windows path (Find + Alt+F11)
    {
        char* backSlash = strrchr(name, '\\');
        if (backSlash != NULL)
        {
            memcpy(path, name, backSlash - name);
            path[backSlash - name] = 0;
            if (CheckPath(TRUE, path) != ERROR_SUCCESS)
                return;
        }
    }

    BOOL addToHistory = name != NULL;
    // if viewing/editing from the panel, obtain the full long name
    BOOL useDiskCache = FALSE;          // TRUE only for ZIP - uses disk-cache
    BOOL arcCacheCacheCopies = TRUE;    // cache copies in disk-cache unless the archiver plugin requests otherwise
    CSalHeapString dcFileNameBuf;       // ZIP: name for disk-cache (feature 095: was char[3 * MAX_PATH + 50])
    char* dcFileName = NULL;
    if (name == NULL)
    {
        int i = GetCaretIndex();
        if (i >= Dirs->Count && i < Dirs->Count + Files->Count)
        {
            CFileData* f = &Files->At(i - Dirs->Count);
            if (Is(ptDisk))
            {
                if (enumFileNamesLastFileIndex == -1)
                    enumFileNamesLastFileIndex = i - Dirs->Count;
                lstrcpyn(path, GetPath(), SAL_MAX_PATH_UTF8);
                if (GetPath()[strlen(GetPath()) - 1] != '\\')
                    strcat(path, "\\");
                char* s = path + strlen(path);
                // feature 454: in a tree the DOS name replaces only the last component (the folder
                // part of the relative name stays), never the whole name below the root
                int dosSkip = TreeNameSkip(f);
                if ((s - path) + f->NameLen >= SAL_MAX_PATH_UTF8) // feature 012: long-path capable
                {
                    if (f->DosName != NULL && strlen(f->DosName) + (s - path) + dosSkip < SAL_MAX_PATH_UTF8)
                    {
                        memcpy(s, f->Name, dosSkip);
                        strcpy(s + dosSkip, f->DosName);
                    }
                    else
                    {
                        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORTITLE),
                                      MB_OK | MB_ICONEXCLAMATION);
                        return;
                    }
                }
                else
                    strcpy(s, f->Name);
                // try whether the file name is valid, otherwise try its DOS name
                // (handles files accessible only through Unicode or DOS names)
                if (f->DosName != NULL && SalGetFileAttributes(path) == 0xffffffff)
                {
                    DWORD err = GetLastError();
                    if (err == ERROR_FILE_NOT_FOUND || err == ERROR_INVALID_NAME)
                    {
                        if (strlen(f->DosName) + (s - path) + dosSkip < SAL_MAX_PATH_UTF8)
                        {
                            memcpy(s, f->Name, dosSkip);
                            strcpy(s + dosSkip, f->DosName);
                            if (SalGetFileAttributes(path) == 0xffffffff) // still error -> revert to the long name
                            {
                                if ((s - path) + f->NameLen < SAL_MAX_PATH_UTF8)
                                    strcpy(s, f->Name);
                            }
                        }
                    }
                }
                name = path;
                addToHistory = TRUE;
            }
            else
            {
                if (Is(ptZIPArchive))
                {
                    useDiskCache = TRUE;
                    // feature 108: the folder in the spelling the listing stores, as the edit (F4) names
                    // it - one member keeps one temporary copy whichever spelling led to it
                    CSalHeapString zipPathBuf;
                    if (!GetZIPPathAsStored108(GetArchiveDir(), GetZIPPath(), zipPathBuf))
                    {
                        TRACE_E(LOW_MEMORY);
                        return;
                    }
                    const char* zipPath = zipPathBuf.Get();
                    // feature 109: the archive's disk-cache key (one key exactly for one name by the file
                    // system's rule, see GetArchiveCacheKey; the code-page lower case merged "ĥ.zip" with
                    // "Ĺ.zip" and F3 showed the other archive's file); feature 095: room for "\\" + ZIP
                    // path + "\\" + name + ":0x<pointer>"
                    if (!GetArchiveCacheKey(dcFileNameBuf, strlen(zipPath) + strlen(f->Name) + 2 + 32))
                    {
                        TRACE_E(LOW_MEMORY);
                        return;
                    }
                    dcFileName = dcFileNameBuf.Get();
                    size_t dcKeyLen = strlen(dcFileName); // the name inside the archive follows it + '\'
                    if (zipPath[0] != 0)
                    {
                        if (zipPath[0] != '\\')
                            strcat(dcFileName, "\\");
                        strcat(dcFileName, zipPath);
                    }
                    if (dcFileName[strlen(dcFileName) - 1] != '\\')
                        strcat(dcFileName, "\\");
                    strcat(dcFileName, f->Name);

                    // setting disk-cache for the plugin (standard values change only for the plugin)
                    char arcCacheTmpPath[MAX_PATH];
                    arcCacheTmpPath[0] = 0;
                    BOOL arcCacheOwnDelete = FALSE;
                    CPluginInterfaceAbstract* plugin = NULL; // != NULL if the plugin handles its own deletion
                    int format = PackerFormatConfig.PackIsArchive(GetZIPArchive());
                    if (format != 0) // a supported archive was found
                    {
                        format--;
                        int index = PackerFormatConfig.GetUnpackerIndex(format);
                        if (index < 0) // view: is the processing internal (plugin)?
                        {
                            CPluginData* data = Plugins.Get(-index - 1);
                            if (data != NULL)
                            {
                                data->GetCacheInfo(arcCacheTmpPath, &arcCacheOwnDelete, &arcCacheCacheCopies);
                                if (arcCacheOwnDelete)
                                    plugin = data->GetPluginInterface()->GetInterface();
                            }
                        }
                    }

                    // the name handed to the archiver, whole (the key below may get a ":0x<pointer>"
                    // suffix); feature 275: no own length limit any more - feature 095 refused 520+
                    // bytes (a member of 172+ CJK letters) although the temporary copy fits; the listing
                    // bounds the path, the cache's rule below judges the copy, plug-ins built for
                    // interface 104+ take long names (F5 hands them such names since feature 222)
                    CSalHeapString nameInArchiveBuf;
                    if (!nameInArchiveBuf.Copy(dcFileName + dcKeyLen + 1))
                    {
                        TRACE_E(LOW_MEMORY);
                        return;
                    }
                    const char* nameInArchive = nameInArchiveBuf.Get();

                    // besides itself, compare the file with all the others and look for a case-sensitive identical name;
                    // if it exists, these two files must be distinguished in the disk-cache; I chose
                    // an allocated Name address - in opposite panels with the same archive the disk-cache won't be used,
                    // but given the improbability of this case, this approach is more than sufficient
                    int x;
                    for (x = 0; x < Files->Count; x++)
                    {
                        if (i - Dirs->Count != x)
                        {
                            CFileData* f2 = &Files->At(x);
                            if (strcmp(f2->Name, f->Name) == 0)
                            {
                                sprintf(dcFileName + strlen(dcFileName), ":0x%p", f->Name);
                                break;
                            }
                        }
                    }

                    BOOL exists;
                    int errorCode;
                    char validTmpName[MAX_PATH];
                    validTmpName[0] = 0;
                    if (!SalIsValidFileNameComponent(f->Name))
                    { // feature 222: at a whole character (lstrcpyn cut a letter in two)
                        int keep = SalNamePrefixBytesU8(f->Name, SAL_NAME_MAX_UTF16_UNITS, MAX_PATH - 1);
                        memcpy(validTmpName, f->Name, keep);
                        validTmpName[keep] = 0;
                        SalMakeValidFileNameComponent(validTmpName);
                    }
                    // feature 260: the copy's path is limited by the Windows path (UTF-16 units),
                    // not by MAX_PATH bytes - F3 of a member of 90 CJK letters was "too long"
                    name = (char*)DiskCache.GetName(dcFileName,
                                                    validTmpName[0] != 0 ? validTmpName : f->Name,
                                                    &exists, FALSE,
                                                    arcCacheTmpPath[0] != 0 ? arcCacheTmpPath : NULL,
                                                    plugin != NULL, plugin, &errorCode, TRUE);
                    if (name == NULL)
                    {
                        if (errorCode == DCGNE_TOOLONGNAME)
                        {
                            SalMessageBox(HWindow, LoadStrU8(IDS_UNPACKTOOLONGNAME),
                                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                        }
                        return;
                    }

                    if (!exists) // we must unpack it
                    {
                        CSalHeapString tmpPath; // feature 525: the copy's folder, any length
                        if (!tmpPath.Copy(name))
                        {
                            TRACE_E(LOW_MEMORY);
                            DiskCache.ReleaseName(dcFileName, FALSE); // not unpacked, nothing to cache
                            return;
                        }
                        *strrchr(tmpPath.Get(), '\\') = 0;
                        BeginStopRefresh(); // snooper takes a break
                        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                        HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
                        BOOL renamingNotSupported = FALSE;
                        // feature 146: not from an archive whose name leads elsewhere now (a re-pointed
                        // letter) - the copy would be another archive's member under this archive's key
                        if (!RefuseOperationIfArchiveMoved(HWindow, GetZIPArchive()) &&
                            PackUnpackOneFile(this, GetZIPArchive(), PluginData.GetInterface(), nameInArchive, f, tmpPath.Get(),
                                              validTmpName[0] == 0 ? NULL : validTmpName,
                                              validTmpName[0] == 0 ? NULL : &renamingNotSupported))
                        {
                            SetCursor(oldCur);
                            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                            CQuadWord size(0, 0);
                            HANDLE file = SalCreateFile(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                                        NULL, OPEN_EXISTING, 0, NULL);
                            if (file != INVALID_HANDLE_VALUE)
                            {
                                DWORD err;
                                SalGetFileSize(file, size, err); // ignore errors; file size isn't that important
                                HANDLES(CloseHandle(file));
                            }
                            DiskCache.NamePrepared(dcFileName, size);
                        }
                        else
                        {
                            SetCursor(oldCur);
                            if (renamingNotSupported) // to avoid repeating the same message for many plugins, display it here for all of them
                            {
                                SalMessageBox(HWindow, LoadStrU8(IDS_UNPACKINVNAMERENUNSUP),
                                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                            }
                            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                            DiskCache.ReleaseName(dcFileName, FALSE); // not unpacked, nothing to cache
                            EndStopRefresh();                         // snooper will start again now
                            return;
                        }
                        EndStopRefresh(); // snooper will start again now
                    }
                }
                else
                {
                    if (Is(ptPluginFS))
                    {
                        if (GetPluginFS()->NotEmpty() && // FS is fine and supports view-file
                            GetPluginFS()->IsServiceSupported(FS_SERVICE_VIEWFILE))
                        {
                            // lower the thread priority to "normal" (so the operations don't overload the machine)
                            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

                            // feature 563: the viewer can go to the other files of the panel
                            const BOOL next = ViewNextFromPanel(this);
                            CSalamanderForViewFileOnFS sal(altView, handlerID, next ? EnumFileNamesSourceUID : -1,
                                                           next ? i - Dirs->Count : -1, next ? f->Name : "");
                            GetPluginFS()->ViewFile(GetPluginFS()->GetPluginFSName(), HWindow, &sal, *f);

                            // raise the thread priority again, the operation has finished
                            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                        }
                        return; // view on the FS is already done
                    }
                    else
                    {
                        TRACE_E("Incorrect call to CFilesWindow::ViewFile()");
                        return;
                    }
                }
            }
        }
        else
        {
            return;
        }
    }

    HANDLE lock = NULL;
    BOOL lockOwner = FALSE;
    ViewFileInt(HWindow, name, altView, handlerID, useDiskCache, lock, lockOwner, addToHistory,
                enumFileNamesSourceUID, enumFileNamesLastFileIndex);

    if (useDiskCache)
    {
        if (lock != NULL) // ensure association between the viewer and disk-cache
        {
            DiskCache.AssignName(dcFileName, lock, lockOwner, arcCacheCacheCopies ? crtCache : crtDirect);
        }
        else // viewer didn't open or has no "lock" object - try leaving the file in disk-cache
        {
            DiskCache.ReleaseName(dcFileName, arcCacheCacheCopies);
        }
    }
}

// feature 525: the initial folder of an external viewer / editor as Windows takes a program's current folder (at most
// 259 units with its backslash, SalFitWorkingDirU8): the folder, else its short form; a parent folder only when the
// arguments name the file by its full path (a relative name would name another file there). FALSE = it cannot start
static BOOL FitProgramInitDir(char* initDir, const char* name, const char* arguments)
{
    if (SalPathFitsU8(initDir, SAL_PATHFIT_WORKDIR))
        return TRUE;
    CSalMaxPathBuffer fit;
    if (fit.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    if (!SalFitWorkingDirU8(initDir, fit, fit.Size(), strstr(arguments, name) != NULL))
        return FALSE;
    strcpy(initDir, fit); // never longer: at most 259 units, 'initDir' is SAL_MAX_PATH_UTF8 bytes
    return TRUE;
}

BOOL ViewFileInt(HWND parent, const char* name, BOOL altView, DWORD handlerID, BOOL returnLock,
                 HANDLE& lock, BOOL& lockOwner, BOOL addToHistory, int enumFileNamesSourceUID,
                 int enumFileNamesLastFileIndex, BOOL enumOnFS)
{
    BOOL success = FALSE;
    lock = NULL;
    lockOwner = FALSE;

    // obtain the full DOS name
    CSalMaxPathBuffer dosName;
    if (dosName.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    if (!SalGetShortPathName(name, dosName, dosName.Size()))
    {
        TRACE_E("SalGetShortPathName() failed");
        dosName[0] = 0;
    }

    // find the file name and check if it has an extension - needed for masks
    const char* namePart = strrchr(name, '\\');
    if (namePart == NULL)
    {
        TRACE_E("Invalid parameter for ViewFileInt(): " << name);
        return FALSE;
    }
    namePart++;
    const char* tmpExt = strrchr(namePart, '.');
    //if (tmpExt == NULL || tmpExt == namePart) tmpExt = namePart + lstrlen(namePart); // ".cvspass" is not an extension...
    if (tmpExt == NULL)
        tmpExt = namePart + lstrlen(namePart); // ".cvspass" is treated as an extension in Windows...
    else
        tmpExt++;

    // position for viewers
    WINDOWPLACEMENT place;
    place.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(MainWindow->HWindow, &place);
    // GetWindowPlacement respects the Taskbar, so if the Taskbar is at the top or left,
    // the values are shifted by its dimensions. Perform correction.
    RECT monitorRect;
    RECT workRect;
    MultiMonGetClipRectByRect(&place.rcNormalPosition, &workRect, &monitorRect);
    OffsetRect(&place.rcNormalPosition, workRect.left - monitorRect.left,
               workRect.top - monitorRect.top);

    // if called, for example, from find and the main window is minimized,
    // we do not want a minimized viewer
    if (place.showCmd == SW_MINIMIZE || place.showCmd == SW_SHOWMINIMIZED ||
        place.showCmd == SW_SHOWMINNOACTIVE)
        place.showCmd = SW_SHOWNORMAL;

    // find the correct viewer and launch it
    CViewerMasks* masks = (altView ? MainWindow->AltViewerMasks : MainWindow->ViewerMasks);
    CViewerMasksItem* viewer = NULL;

    if (handlerID != 0xFFFFFFFF)
    {
        // attempt to find a viewer with matching HandlerID
        int j;
        for (j = 0; viewer == NULL && j < 2; j++)
        {
            CViewerMasks* masks2 = (j == 0 ? MainWindow->ViewerMasks : MainWindow->AltViewerMasks);
            int i;
            for (i = 0; viewer == NULL && i < masks2->Count; i++)
            {
                if (masks2->At(i)->HandlerID == handlerID)
                    viewer = masks2->At(i);
            }
        }
    }

    if (viewer == NULL)
    {
        int i;
        for (i = 0; i < masks->Count; i++)
        {
            int err;
            if (masks->At(i)->Masks->PrepareMasks(err))
            {
                if (masks->At(i)->Masks->AgreeMasks(namePart, tmpExt))
                {
                    viewer = masks->At(i);

                    if (viewer != NULL && viewer->ViewerType != VIEWER_EXTERNAL &&
                        viewer->ViewerType != VIEWER_INTERNAL)
                    { // plug-in viewers only
                        CPluginData* plugin = Plugins.Get(-viewer->ViewerType - 1);
                        if (plugin != NULL && plugin->SupportViewer)
                        {
                            if (!plugin->CanViewFile(name))
                                continue; // try to find another viewer, this one won't do it
                        }
                        else
                            TRACE_E("Unexpected error (before CanViewFile) in (Alt)ViewerMasks (invalid ViewerType).");
                    }
                    break; // everything is fine, open the viewer
                }
            }
            else
                TRACE_E("Unexpected error in group mask.");
        }
    }

    if (viewer != NULL)
    {
        //    if (MakeFileAvailOfflineIfOneDriveOnWin81(parent, name))
        //    {
        if (addToHistory)
            MainWindow->FileHistory->AddFile(fhitView, viewer->HandlerID, name); // add file to history

        switch (viewer->ViewerType)
        {
        case VIEWER_EXTERNAL:
        {
            // feature 542: another program would open another file ('twin.' -> 'twin')
            if (SalPathWin32Alters(name))
            {
                ShowShellNameRefused(parent, name);
                break;
            }
            // long-path capable (feature 012); external program command line, OS-capped ~32K = safe degradation
            CSalMaxPathBuffer expCommand, expArguments, expInitDir, cmdLine;
            if (expCommand.Get() == NULL || expArguments.Get() == NULL || expInitDir.Get() == NULL || cmdLine.Get() == NULL)
            {
                TRACE_E(LOW_MEMORY);
                SalMessageBox(parent, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                break;
            }
            if (ExpandCommand(parent, viewer->Command, expCommand, SAL_MAX_PATH_UTF8, FALSE) &&
                ExpandArguments(parent, name, dosName, viewer->Arguments, expArguments, SAL_MAX_PATH_UTF8, NULL) &&
                ExpandInitDir(parent, name, dosName, viewer->InitDir, expInitDir, SAL_MAX_PATH_UTF8, FALSE))
            {
                if (SystemPolicies.GetMyRunRestricted() &&
                    !SystemPolicies.GetMyCanRun(expCommand))
                {
                    MSGBOXEX_PARAMS params;
                    memset(&params, 0, sizeof(params));
                    params.HParent = parent;
                    params.Flags = MSGBOXEX_OK | MSGBOXEX_ICONEXCLAMATION;
                    params.Caption = LoadStrU8(IDS_POLICIESRESTRICTION_TITLE);
                    params.Text = LoadStrU8(IDS_POLICIESRESTRICTION);
                    SalMessageBoxEx(&params);
                    break;
                }

                STARTUPINFO si;
                PROCESS_INFORMATION pi;
                memset(&si, 0, sizeof(STARTUPINFO));
                si.cb = sizeof(STARTUPINFO);
                RECT r = SalDpiRectToSystem(place.rcNormalPosition); // feature 536: as before for other programs
                si.dwX = r.left;
                si.dwY = r.top;
                si.dwXSize = r.right - r.left;
                si.dwYSize = r.bottom - r.top;
                si.dwFlags |= STARTF_USEPOSITION | STARTF_USESIZE |
                              STARTF_USESHOWWINDOW;
                si.wShowWindow = SW_SHOWNORMAL;

                lstrcpyn(cmdLine, expCommand, SAL_MAX_PATH_UTF8);
                AddDoubleQuotesIfNeeded(cmdLine, SAL_MAX_PATH_UTF8); // CreateProcess wants the name with spaces in quotes (otherwise it tries various variants, see help)
                int len = (int)strlen(cmdLine);
                int lArgs = (int)strlen(expArguments);
                if (len + lArgs + 2 <= SAL_MAX_PATH_UTF8)
                {
                    cmdLine[len] = ' ';
                    memcpy(cmdLine + len + 1, expArguments, lArgs + 1);

                    MainWindow->SetDefaultDirectories();

                    if (expInitDir[0] == 0) // this should never happen
                    {
                        strcpy(expInitDir, name);
                        CutDirectory(expInitDir);
                    }
                    if (!FitProgramInitDir(expInitDir, name, expArguments))
                    {
                        CSalHeapString buff;
                        buff.Printf(LoadStrU8(IDS_ERROREXECVIEW), expCommand.Get(), LoadStrU8(IDS_TOOLONGPATH));
                        SalMessageBox(parent, buff.Size() > 0 ? buff.Get() : expCommand.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    }
                    else if (!SalCreateProcess(NULL, cmdLine, NULL, NULL, FALSE,
                                          NORMAL_PRIORITY_CLASS, NULL, expInitDir, &si, &pi))
                    {
                        DWORD err = GetLastError();
                        CSalHeapString buff; // feature 525: the whole command and the reason (a long command hid it)
                        buff.Printf(LoadStrU8(IDS_ERROREXECVIEW), expCommand.Get(), GetErrorText(err)); // UTF-8 template: the composed text is UTF-8 (feature 127)
                        SalMessageBox(parent, buff.Size() > 0 ? buff.Get() : expCommand.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    }
                    else
                    {
                        success = TRUE;
                        if (returnLock)
                        {
                            lock = pi.hProcess;
                            lockOwner = TRUE;
                        }
                        else
                            HANDLES(CloseHandle(pi.hProcess));
                        HANDLES(CloseHandle(pi.hThread));
                    }
                }
                else
                {
                    CSalHeapString buff;
                    buff.Printf(LoadStrU8(IDS_ERROREXECVIEW), expCommand.Get(), LoadStrU8(IDS_TOOLONGNAME)); // UTF-8 template: the composed text is UTF-8 (feature 127)
                    SalMessageBox(parent, buff.Size() > 0 ? buff.Get() : expCommand.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                }
            }
            break;
        }

        case VIEWER_INTERNAL:
        {
            if (Configuration.SavePosition &&
                Configuration.WindowPlacement.length != 0)
            {
                place = Configuration.WindowPlacement;
                // GetWindowPlacement respects the Taskbar, so if the Taskbar is at the top or left,
                // the values are shifted by its dimensions. Perform correction.
                RECT monitorRect2;
                RECT workRect2;
                MultiMonGetClipRectByRect(&place.rcNormalPosition, &workRect2, &monitorRect2);
                OffsetRect(&place.rcNormalPosition, workRect2.left - monitorRect2.left,
                           workRect2.top - monitorRect2.top);
                MultiMonEnsureRectVisible(&place.rcNormalPosition, TRUE);
            }

            HANDLE lockAux = NULL;
            BOOL lockOwnerAux = FALSE;
            if (OpenViewer(name, vtText,
                           place.rcNormalPosition.left,
                           place.rcNormalPosition.top,
                           place.rcNormalPosition.right - place.rcNormalPosition.left,
                           place.rcNormalPosition.bottom - place.rcNormalPosition.top,
                           place.showCmd,
                           returnLock, &lockAux, &lockOwnerAux, NULL,
                           enumFileNamesSourceUID, enumFileNamesLastFileIndex))
            {
                success = TRUE;
                if (returnLock && lockAux != NULL)
                {
                    lock = lockAux;
                    lockOwner = lockOwnerAux;
                }
            }
            break;
        }

        default: // plug-ins
        {
            HANDLE lockAux = NULL;
            BOOL lockOwnerAux = FALSE;

            CPluginData* plugin = Plugins.Get(-viewer->ViewerType - 1);
            if (plugin != NULL && plugin->SupportViewer)
            {
                RECT r = SalDpiRectToSystem(place.rcNormalPosition); // feature 536: plug-in threads are system aware
                // feature 563: each answer would be a copy from the device, not every viewer asks only for what it shows
                if (enumOnFS && !SalViewNextViewer(SalIconSetPluginId(plugin->DLLName)))
                    enumFileNamesSourceUID = enumFileNamesLastFileIndex = -1;
                if (plugin->ViewFile(name, r.left, r.top, r.right - r.left, r.bottom - r.top,
                                     place.showCmd, Configuration.AlwaysOnTop,
                                     returnLock, &lockAux, &lockOwnerAux,
                                     enumFileNamesSourceUID, enumFileNamesLastFileIndex))
                {
                    success = TRUE;
                    if (returnLock && lockAux != NULL)
                    {
                        lock = lockAux;
                        lockOwner = lockOwnerAux;
                    }
                }
            }
            else
                TRACE_E("Unexpected error in (Alt)ViewerMasks (invalid ViewerType).");
            break;
        }
        }
        //    }
    }
    else
    {
        // feature 183: on the heap - a sprintf into a fixed buffer overran the stack with a long path
        CSalHeapString buff;
        int textID = altView ? IDS_CANT_VIEW_FILE_ALT : IDS_CANT_VIEW_FILE;
        buff.Printf(LoadStrU8(textID), name);
        SalMessageBox(parent, buff.Size() > 0 ? buff.Get() : name, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    }
    return success;
}

void CFilesWindow::EditFile(char* name, DWORD handlerID)
{
    CALL_STACK_MESSAGE3("CFilesWindow::EditFile(%s, %u)", name, handlerID);
    if (!Is(ptDisk) && name == NULL)
    {
        TRACE_E("Incorrect call to CFilesWindow::EditFile()");
        return;
    }

    // verify that the file is on an accessible path
    CSalMaxPathBuffer path; // long-path capable (feature 012)
    if (path.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    if (name == NULL)
    {
        if (CheckPath(TRUE) != ERROR_SUCCESS)
            return;
    }
    else
    {
        char* backSlash = strrchr(name, '\\');
        if (backSlash != NULL)
        {
            memcpy(path, name, backSlash - name);
            path[backSlash - name] = 0;
            if (CheckPath(TRUE, path) != ERROR_SUCCESS)
                return;
        }
    }

    BOOL addToHistory = name != NULL && Is(ptDisk);

    // if viewing/editing from the panel, obtain the full long name
    if (name == NULL)
    {
        int i = GetCaretIndex();
        if (i >= Dirs->Count && i < Dirs->Count + Files->Count)
        {
            CFileData* f = &Files->At(i - Dirs->Count);
            if (Is(ptDisk))
            {
                lstrcpyn(path, GetPath(), SAL_MAX_PATH_UTF8);
                if (GetPath()[strlen(GetPath()) - 1] != '\\')
                    strcat(path, "\\");
                char* s = path + strlen(path);
                // feature 454: in a tree the DOS name replaces only the last component (the folder
                // part of the relative name stays), never the whole name below the root
                int dosSkip = TreeNameSkip(f);
                if ((s - path) + f->NameLen >= SAL_MAX_PATH_UTF8) // feature 012: long-path capable
                {
                    if (f->DosName != NULL && strlen(f->DosName) + (s - path) + dosSkip < SAL_MAX_PATH_UTF8)
                    {
                        memcpy(s, f->Name, dosSkip);
                        strcpy(s + dosSkip, f->DosName);
                    }
                    else
                    {
                        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORTITLE),
                                      MB_OK | MB_ICONEXCLAMATION);
                        return;
                    }
                }
                else
                    strcpy(s, f->Name);
                // try whether the file name is valid, otherwise try its DOS name as well
                // (handles files accessible only through Unicode or DOS names)
                if (f->DosName != NULL && SalGetFileAttributes(path) == 0xffffffff)
                {
                    DWORD err = GetLastError();
                    if (err == ERROR_FILE_NOT_FOUND || err == ERROR_INVALID_NAME)
                    {
                        if (strlen(f->DosName) + (s - path) + dosSkip < SAL_MAX_PATH_UTF8)
                        {
                            memcpy(s, f->Name, dosSkip);
                            strcpy(s + dosSkip, f->DosName);
                            if (SalGetFileAttributes(path) == 0xffffffff) // still error -> revert to the long name
                            {
                                if ((s - path) + f->NameLen < SAL_MAX_PATH_UTF8)
                                    strcpy(s, f->Name);
                            }
                        }
                    }
                }
                name = path;
                addToHistory = TRUE;
            }
        }
        else
        {
            return;
        }
    }

    // obtain the full DOS name
    CSalMaxPathBuffer dosName;
    if (dosName.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    if (!SalGetShortPathName(name, dosName, dosName.Size()))
    {
        TRACE_I("SalGetShortPathName() failed.");
        dosName[0] = 0;
    }

    // find the file name and check if it has an extension - needed for masks
    char* namePart = strrchr(name, '\\');
    if (namePart == NULL)
    {
        TRACE_E("Invalid parameter CFilesWindow::EditFile(): " << name);
        return;
    }
    namePart++;
    char* tmpExt = strrchr(namePart, '.');
    //if (tmpExt == NULL || tmpExt == namePart) tmpExt = namePart + lstrlen(namePart); // ".cvspass" is not an extension...
    if (tmpExt == NULL)
        tmpExt = namePart + lstrlen(namePart); // ".cvspass" is treated as an extension in Windows...
    else
        tmpExt++;

    // position for editors
    WINDOWPLACEMENT place;
    place.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(MainWindow->HWindow, &place);
    // GetWindowPlacement respects the Taskbar, so if the Taskbar is at the top or left,
    // the values are shifted by its dimensions. Perform correction.
    RECT monitorRect;
    RECT workRect;
    MultiMonGetClipRectByRect(&place.rcNormalPosition, &workRect, &monitorRect);
    OffsetRect(&place.rcNormalPosition, workRect.left - monitorRect.left,
               workRect.top - monitorRect.top);
    // if called, for example, from find and the main window is minimized,
    // we do not want a minimized editor
    if (place.showCmd == SW_MINIMIZE || place.showCmd == SW_SHOWMINIMIZED ||
        place.showCmd == SW_SHOWMINNOACTIVE)
        place.showCmd = SW_SHOWNORMAL;

    // find the correct editor and launch it
    CEditorMasks* masks = MainWindow->EditorMasks;

    CEditorMasksItem* editor = NULL;

    if (handlerID != 0xFFFFFFFF)
    {
        // attempt to find an editor with matching HandlerID
        int i;
        for (i = 0; editor == NULL && i < masks->Count; i++)
        {
            if (masks->At(i)->HandlerID == handlerID)
                editor = masks->At(i);
        }
    }

    if (editor == NULL)
    {
        int i;
        for (i = 0; i < masks->Count; i++)
        {
            int err;
            if (masks->At(i)->Masks->PrepareMasks(err))
            {
                if (masks->At(i)->Masks->AgreeMasks(namePart, tmpExt))
                {
                    editor = masks->At(i);
                    break;
                }
            }
            else
                TRACE_E("Unexpected error in group mask");
        }
    }

    if (editor != NULL)
    {
        // feature 542: another program would open - and save - another file ('twin.' -> 'twin')
        if (SalPathWin32Alters(name))
        {
            ShowShellNameRefused(HWindow, name);
            return;
        }

        if (addToHistory)
            MainWindow->FileHistory->AddFile(fhitEdit, editor->HandlerID, name); // add file to history

        // long-path capable (feature 012); external program command line, OS-capped ~32K = safe degradation
        CSalMaxPathBuffer expCommand, expArguments, expInitDir, cmdLine;
        if (expCommand.Get() == NULL || expArguments.Get() == NULL || expInitDir.Get() == NULL || cmdLine.Get() == NULL)
        {
            TRACE_E(LOW_MEMORY);
            SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return;
        }
        if (ExpandCommand(HWindow, editor->Command, expCommand, SAL_MAX_PATH_UTF8, FALSE) &&
            ExpandArguments(HWindow, name, dosName, editor->Arguments, expArguments, SAL_MAX_PATH_UTF8, NULL) &&
            ExpandInitDir(HWindow, name, dosName, editor->InitDir, expInitDir, SAL_MAX_PATH_UTF8, FALSE))
        {
            if (SystemPolicies.GetMyRunRestricted() &&
                !SystemPolicies.GetMyCanRun(expCommand))
            {
                MSGBOXEX_PARAMS params;
                memset(&params, 0, sizeof(params));
                params.HParent = HWindow;
                params.Flags = MSGBOXEX_OK | MSGBOXEX_ICONEXCLAMATION;
                params.Caption = LoadStrU8(IDS_POLICIESRESTRICTION_TITLE);
                params.Text = LoadStrU8(IDS_POLICIESRESTRICTION);
                SalMessageBoxEx(&params);
                return;
            }

            STARTUPINFO si;
            PROCESS_INFORMATION pi;
            memset(&si, 0, sizeof(STARTUPINFO));
            si.cb = sizeof(STARTUPINFO);
            RECT r = SalDpiRectToSystem(place.rcNormalPosition); // feature 536: as before for other programs
            si.dwX = r.left;
            si.dwY = r.top;
            si.dwXSize = r.right - r.left;
            si.dwYSize = r.bottom - r.top;
            si.dwFlags |= STARTF_USEPOSITION | STARTF_USESIZE |
                          STARTF_USESHOWWINDOW;
            si.wShowWindow = SW_SHOWNORMAL;

            lstrcpyn(cmdLine, expCommand, SAL_MAX_PATH_UTF8);
            AddDoubleQuotesIfNeeded(cmdLine, SAL_MAX_PATH_UTF8); // CreateProcess wants the name with spaces in quotes (otherwise it tries various variants, see help)
            int len = (int)strlen(cmdLine);
            int lArgs = (int)strlen(expArguments);
            if (len + lArgs + 2 <= SAL_MAX_PATH_UTF8)
            {
                cmdLine[len] = ' ';
                memcpy(cmdLine + len + 1, expArguments, lArgs + 1);

                MainWindow->SetDefaultDirectories();

                if (expInitDir[0] == 0) // this should never happen
                {
                    strcpy(expInitDir, name);
                    CutDirectory(expInitDir);
                }
                if (!FitProgramInitDir(expInitDir, name, expArguments))
                {
                    CSalHeapString buff;
                    buff.Printf(LoadStrU8(IDS_ERROREXECEDIT), expCommand.Get(), LoadStrU8(IDS_TOOLONGPATH));
                    SalMessageBox(HWindow, buff.Size() > 0 ? buff.Get() : expCommand.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                }
                else if (!SalCreateProcess(NULL, cmdLine, NULL, NULL, FALSE,
                                      NORMAL_PRIORITY_CLASS, NULL, expInitDir, &si, &pi))
                {
                    DWORD err = GetLastError();
                    CSalHeapString buff; // feature 525: the whole command and the reason (a long command hid it)
                    buff.Printf(LoadStrU8(IDS_ERROREXECEDIT), expCommand.Get(), GetErrorText(err)); // UTF-8 template: the composed text is UTF-8 (feature 127)
                    SalMessageBox(HWindow, buff.Size() > 0 ? buff.Get() : expCommand.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                }
                else
                {
                    HANDLES(CloseHandle(pi.hProcess));
                    HANDLES(CloseHandle(pi.hThread));
                }
            }
            else
            {
                CSalHeapString buff;
                buff.Printf(LoadStrU8(IDS_ERROREXECEDIT), expCommand.Get(), LoadStrU8(IDS_TOOLONGNAME)); // UTF-8 template: the composed text is UTF-8 (feature 127)
                SalMessageBox(HWindow, buff.Size() > 0 ? buff.Get() : expCommand.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
        }
    }
    else
    {
        // feature 183: on the heap - a sprintf into a fixed buffer overran the stack with a long path
        CSalHeapString buff;
        buff.Printf(LoadStrU8(IDS_CANT_EDIT_FILE), name);
        SalMessageBox(HWindow, buff.Size() > 0 ? buff.Get() : name, LoadStrU8(IDS_ERRORTITLE),
                      MB_OK | MB_ICONEXCLAMATION);
    }
}

// feature 525: the name to focus after the item 'fullName' was created from a typed single name; SalGetFullName gives
// it for a relative text only
static void NextFocusOfTypedName(BOOL typedOneName, const char* fullName, char* nextFocus, int nextFocusSize)
{
    const char* last = strrchr(fullName, '\\');
    if (typedOneName && nextFocus[0] == 0 && last != NULL && (int)strlen(last + 1) < nextFocusSize)
        strcpy(nextFocus, last + 1);
}

// TRUE when the typed text is one name: no folder, no drive
static BOOL IsTypedOneName(const char* typed)
{
    return strpbrk(typed, "\\:") == NULL;
}

void CFilesWindow::EditNewFile()
{
    CALL_STACK_MESSAGE1("CFilesWindow::EditNewFile()");
    BeginStopRefresh(); // snooper takes a break

    // restore DefaultDir
    MainWindow->UpdateDefaultDir(TRUE);

    // feature 141: the dialog's buffer was MAX_PATH, so a typed name over 259 bytes of UTF-8
    // (87 CJK letters) was cut there without a word and the file was created under the cut
    // name. The buffer takes the typed text whole. Feature 259: the routine works with paths up
    // to SAL_MAX_PATH_UTF8 (as Create Directory, 027) - a path of 260+ bytes was refused
    // feature 525: on the heap, with the folders below
    CSalMaxPathBuffer path, baseDir, checkPath;
    if (path.Get() == NULL || baseDir.Get() == NULL || checkPath.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        EndStopRefresh(); // snooper will start again now
        return;
    }
    if (Configuration.UseEditNewFileDefault)
        lstrcpyn(path, Configuration.EditNewFileDefault, path.Size());
    else
        lstrcpyn(path, LoadStrU8(IDS_EDITNEWFILE_DEFAULTNAME), path.Size());
    // feature 454 (FR-033): in a tree the new file goes into the focused folder (or the focused file's
    // folder) and the dialog names it; elsewhere into the panel path
    if (!TreeTargetFolder(baseDir, baseDir.Size()))
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        EndStopRefresh(); // snooper will start again now
        return;
    }
    CTruncatedString subject;
    TreeNewItemSubject(&subject, baseDir, IDS_TREE_NEWFILE_IN, IDS_NEWFILENAME);

    BOOL first = TRUE;

    while (1)
    {
        CEditNewFileDialog dlg(HWindow, path, SAL_MAX_PATH_UTF8, &subject, Configuration.EditNewHistory, EDITNEW_HISTORY_SIZE);

        // Some users always create .txt and are satisfied with overwriting just the extension; others create various files and want to overwrite the whole name,
        // so we compromised and introduced a dedicated option for Edit New File in the configuration.
        // ------------------
        // For EditNew, the smart selection of only the name makes no sense because people also change the extension, see our forum:
        // https://forum.altap.cz/viewtopic.php?t=2655
        // -----------------
        // Since Windows Vista, Microsoft introduced a demanded feature: quick rename selects only the name without the dot and extension
        // the same code appears here four times
        if (!Configuration.EditNewSelectAll)
        {
            int selectionEnd = -1;
            if (first)
            {
                const char* dot = strrchr(path, '.');
                if (dot != NULL && dot > path) // although ".cvspass" is an extension in Windows, Explorer selects the entire name, so we do the same
                                               //      if (dot != NULL)
                    selectionEnd = (int)(dot - path);
                dlg.SetSelectionEnd(selectionEnd);
                first = FALSE; // after an error we get the full file name, so we select it all
            }
        }

        if (dlg.Execute() == IDOK)
        {
            UpdateWindow(MainWindow->HWindow);

            // clean the name from undesirable characters at the beginning and end
            // we do this only for the last component; the previous ones already exist and it doesn't matter
            // (the system handles it) or they are checked during creation and an error is shown
            // (we don't clean them, we let the user do some work, it's easy enough)
            char* lastCompName = strrchr(path, '\\');
            MakeValidFileName(lastCompName != NULL ? lastCompName + 1 : path);

            char* errText;
            int errTextID;
            //      if (SalGetFullName(path, &errTextID, MainWindow->GetActivePanel()->Is(ptDisk) ?
            //                         MainWindow->GetActivePanel()->GetPath() : NULL, NextFocusName))
            // feature 259: a relative name joined with a long panel path fits the whole buffer (the
            // default MAX_PATH refused it); what does not fit is "The path specified is too long."
            char nextFocus[SAL_FIND_NAME_U8]; // feature 454: one component, made relative in a tree below
            nextFocus[0] = 0;
            BOOL typedOneName = IsTypedOneName(path);
            if (SalGetFullName(path, &errTextID, Is(ptDisk) ? baseDir : NULL, nextFocus, NULL,
                               SAL_MAX_PATH_UTF8, FALSE, _countof(nextFocus))) // for consistency with ChangePathToDisk()
            {
                NextFocusOfTypedName(typedOneName, path, nextFocus, sizeof(nextFocus));
                if (nextFocus[0] != 0)
                {
                    if (IsTreeActive())
                        TreeSetNextFocusInFolder(baseDir, nextFocus);
                    else
                        lstrcpyn(NextFocusName, nextFocus, SAL_FIND_NAME_U8);
                }
                strcpy(checkPath, path);
                CutDirectory(checkPath);
                if (CheckPath(TRUE, checkPath) != ERROR_SUCCESS)
                {
                    EndStopRefresh(); // snooper will start again now
                    return;
                }

                BOOL invalidName = FileNameInvalidForManualCreate(path);
                // feature 259: a name no file system takes (over 255 UTF-16 units) is said to be too long
                // (Windows answers "invalid name" for it)
                const char* newName = strrchr(path, '\\');
                BOOL nameTooLong = SalNameTooLongForFileSystemU8(newName != NULL ? newName + 1 : path);
                HANDLE hFile = INVALID_HANDLE_VALUE;
                if (invalidName)
                    SetLastError(ERROR_INVALID_NAME);
                else if (nameTooLong)
                    SetLastError(ERROR_FILENAME_EXCED_RANGE);
                else
                {
                    CMovedAsideLeft left; // feature 281
                    hFile = SalCreateFileEx(path, GENERIC_READ | GENERIC_WRITE, 0, FILE_ATTRIBUTE_NORMAL, NULL, &left);
                    DWORD crErr = GetLastError();
                    ReportMovedAsideLeft(HWindow, &left); // where the other file stays - before the create's error
                    SetLastError(crErr);
                    HANDLES_ADD_EX(__otQuiet, hFile != INVALID_HANDLE_VALUE, __htFile, __hoCreateFile, hFile, GetLastError(), TRUE);
                }
                BOOL editExisting = FALSE;
                if (hFile == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_EXISTS)
                {
                    if (SalMessageBox(HWindow, LoadStrU8(IDS_EDITNEWALREADYEX), LoadStrU8(IDS_QUESTION),
                                      MB_YESNO | MB_ICONEXCLAMATION | MSGBOXEX_ESCAPEENABLED) == IDYES)
                    {
                        editExisting = TRUE;
                    }
                    else
                        break;
                }
                if (hFile != INVALID_HANDLE_VALUE || editExisting)
                {
                    if (!editExisting)
                        HANDLES(CloseHandle(hFile));

                    EditFile(path);
                    TreeExpandForNewItem(baseDir); // feature 454 (FR-033): the folder opens, the file shows

                    // change only in the directory where the file was created
                    MainWindow->PostChangeOnPathNotification(checkPath, FALSE);

                    break;
                }
                else
                    errText = !invalidName && nameTooLong ? LoadStrU8(IDS_TOOLONGNAME) : GetErrorText(GetLastError());
            }
            else
                errText = LoadStrU8(errTextID);
            SalMessageBox(HWindow, errText, LoadStrU8(IDS_ERRORTITLE),
                          MB_OK | MB_ICONEXCLAMATION);
        }
        else
            break;
    }
    EndStopRefresh(); // snooper will start again now
}

// fills the popup based on available viewers
void CFilesWindow::FillViewWithMenu(CMenuPopup* popup)
{
    CALL_STACK_MESSAGE1("CFilesWindow::FillViewWithMenu()");

    // remove existing items
    popup->RemoveAllItems();

    // retrieve the list of viewer indexes
    TDirectArray<CViewerMasksItem*> items(50, 10);
    if (!FillViewWithData(&items))
        return;

    MENU_ITEM_INFO mii;
    char buff[1024];
    int i;
    for (i = 0; i < items.Count; i++)
    {
        CViewerMasksItem* item = items[i];

        int imgIndex = -1; // no icon
        if (item->ViewerType < 0)
        {
            int pluginIndex = -item->ViewerType - 1;
            CPluginData* plugin = Plugins.Get(pluginIndex);
            lstrcpy(buff, plugin->Name);
            if (plugin->PluginIconIndex != -1 || PluginHasSetIcon(plugin->DLLName)) // the plugin has an icon (feature 417: or a Fluent 2 one)
                imgIndex = pluginIndex;
        }
        if (item->ViewerType == VIEWER_EXTERNAL)
        {
            _snprintf_s(buff, _TRUNCATE, LoadStrU8(IDS_VIEWWITH_EXTERNAL), item->Command); // UTF-8 template: the command is UTF-8 (feature 127)
            SalU8TrimIncompleteTail(buff); // a cut text ends at a whole character (feature 127)
        }
        if (item->ViewerType == VIEWER_INTERNAL)
            lstrcpy(buff, LoadStrU8(IDS_VIEWWITH_INTERNAL));

        mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_ID | MENU_MASK_IMAGEINDEX;
        mii.Type = MENU_TYPE_STRING;
        mii.String = buff;
        mii.ID = CM_VIEWWITH_MIN + i;
        mii.ImageIndex = imgIndex;
        if (mii.ID > CM_VIEWWITH_MAX)
        {
            TRACE_E("mii.ID > CM_VIEWWITH_MAX");
            break;
        }
        popup->InsertItem(-1, TRUE, &mii);
    }
    if (popup->GetItemCount() == 0)
    {
        mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_STATE;
        mii.Type = MENU_TYPE_STRING;
        mii.State = MENU_STATE_GRAYED;
        mii.String = LoadStrU8(IDS_VIEWWITH_EMPTY);
        popup->InsertItem(-1, TRUE, &mii);
    }
    else
        popup->AssignHotKeys();
}

BOOL CFilesWindow::FillViewWithData(TDirectArray<CViewerMasksItem*>* items)
{
    // merging proceeds through normal and alternate viewers
    int type;
    for (type = 0; type < 2; type++)
    {
        CViewerMasks* masks;
        if (type == 0)
            masks = MainWindow->ViewerMasks;
        else
            masks = MainWindow->AltViewerMasks;

        int i;
        for (i = 0; i < masks->Count; i++)
        {
            CViewerMasksItem* item = masks->At(i);

            BOOL alreadyAdded = FALSE; // we do not want the item listed more than once

            int j;
            for (j = 0; j < items->Count; j++)
            {
                CViewerMasksItem* oldItem = items->At(j);

                if (item->ViewerType == VIEWER_EXTERNAL)
                {
                    if (stricmp(item->Command, oldItem->Command) == 0 &&
                        stricmp(item->Arguments, oldItem->Arguments) == 0 &&
                        stricmp(item->InitDir, oldItem->InitDir) == 0)
                    {
                        alreadyAdded = TRUE;
                        break;
                    }
                }
                else
                {
                    if (item->ViewerType == oldItem->ViewerType)
                    {
                        alreadyAdded = TRUE;
                        break;
                    }
                }
            }

            if (!alreadyAdded)
            {
                items->Add(masks->At(i));
                if (!items->IsGood())
                {
                    items->ResetState();
                    return FALSE;
                }
            }
        }
    }
    return TRUE;
}

void CFilesWindow::OnViewFileWith(int index)
{
    BeginStopRefresh(); // snooper takes a break

    // get the list of viewer indexes
    TDirectArray<CViewerMasksItem*> items(50, 10);
    if (!FillViewWithData(&items))
    {
        EndStopRefresh(); // snooper will start again now
        return;
    }

    if (index < 0 || index >= items.Count)
    {
        TRACE_E("index=" << index);
        EndStopRefresh(); // snooper will start again now
        return;
    }

    ViewFile(NULL, FALSE, items[index]->HandlerID, Is(ptDisk) ? EnumFileNamesSourceUID : -1,
             -1 /* index determined by focus */);

    EndStopRefresh(); // snooper will start again now
}

void CFilesWindow::ViewFileWith(char* name, HWND hMenuParent, const POINT* menuPoint, DWORD* handlerID,
                                int enumFileNamesSourceUID, int enumFileNamesLastFileIndex)
{
    CALL_STACK_MESSAGE5("CFilesWindow::ViewFileWith(%s, , , %s, %d, %d)", name,
                        (handlerID == NULL ? "NULL" : "non-NULL"), enumFileNamesSourceUID,
                        enumFileNamesLastFileIndex);
    BeginStopRefresh(); // snooper takes a break
    if (handlerID != NULL)
        *handlerID = 0xFFFFFFFF;

    CMenuPopup contextPopup(CML_FILES_VIEWWITH);
    FillViewWithMenu(&contextPopup);
    DWORD cmd = contextPopup.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON,
                                   menuPoint->x, menuPoint->y, hMenuParent, NULL);
    if (cmd >= CM_VIEWWITH_MIN && cmd <= CM_VIEWWITH_MAX)
    {
        // get the list of viewer indexes
        TDirectArray<CViewerMasksItem*> items(50, 10);
        if (!FillViewWithData(&items))
        {
            EndStopRefresh(); // snooper will start again now
            return;
        }

        int index = cmd - CM_VIEWWITH_MIN;
        if (handlerID == NULL)
            ViewFile(name, FALSE, items[index]->HandlerID, enumFileNamesSourceUID, enumFileNamesLastFileIndex);
        else
            *handlerID = items[index]->HandlerID;
    }

    EndStopRefresh(); // snooper will start again now
}

void CFilesWindow::FillEditWithMenu(CMenuPopup* popup)
{
    CALL_STACK_MESSAGE1("CFilesWindow::FillEditWithMenu()");

    // remove existing items
    popup->RemoveAllItems();

    // retrieve the list of editor indexes
    CEditorMasks* masks = MainWindow->EditorMasks;

    MENU_ITEM_INFO mii;
    char buff[1024];

    int i;
    for (i = 0; i < masks->Count; i++)
    {
        mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_ID;
        mii.Type = MENU_TYPE_STRING;
        mii.String = buff;
        mii.ID = CM_EDITWITH_MIN + i;
        if (mii.ID > CM_EDITWITH_MAX)
        {
            TRACE_E("mii.ID > CM_EDITWITH_MAX");
            break;
        }

        CEditorMasksItem* item = masks->At(i);

        // if users have multiple rows of masks associated with one viewer/editor,
        // insert the item into the list only once
        BOOL alreadyAdded = FALSE;
        int j;
        for (j = 0; j < i; j++)
        {
            CEditorMasksItem* oldItem = masks->At(j);
            if (stricmp(item->Command, oldItem->Command) == 0 &&
                stricmp(item->Arguments, oldItem->Arguments) == 0 &&
                stricmp(item->InitDir, oldItem->InitDir) == 0)
            {
                alreadyAdded = TRUE;
                break;
            }
        }
        if (!alreadyAdded)
        {
            _snprintf_s(buff, _TRUNCATE, LoadStrU8(IDS_EDITWITH_EXTERNAL), item->Command); // UTF-8 template: the command is UTF-8 (feature 127)
            SalU8TrimIncompleteTail(buff); // a cut text ends at a whole character (feature 127)
            popup->InsertItem(-1, TRUE, &mii);
        }
    }
    if (popup->GetItemCount() == 0)
    {
        mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_STATE;
        mii.Type = MENU_TYPE_STRING;
        mii.State = MENU_STATE_GRAYED;
        mii.String = LoadStrU8(IDS_EDITWITH_EMPTY);
        popup->InsertItem(-1, TRUE, &mii);
    }
    else
        popup->AssignHotKeys();
}

void CFilesWindow::OnEditFileWith(int index)
{
    BeginStopRefresh(); // snooper takes a break

    // get the list of viewer indexes
    // get the list of editor indexes
    CEditorMasks* masks = MainWindow->EditorMasks;

    if (index < 0 || index >= masks->Count)
    {
        TRACE_E("index=" << index);
        EndStopRefresh(); // snooper will start again now
        return;
    }

    EditFile(NULL, masks->At(index)->HandlerID);

    EndStopRefresh(); // snooper will start again now
}

void CFilesWindow::EditFileWith(char* name, HWND hMenuParent, const POINT* menuPoint, DWORD* handlerID)
{
    CALL_STACK_MESSAGE3("CFilesWindow::EditFileWith(%s, , , %s)", name,
                        (handlerID == NULL ? "NULL" : "non-NULL"));
    BeginStopRefresh(); // snooper takes a break
    if (handlerID != NULL)
        *handlerID = 0xFFFFFFFF;

    // get the list of editor indexes
    CEditorMasks* masks = MainWindow->EditorMasks;

    // create menu
    CMenuPopup contextPopup;
    FillEditWithMenu(&contextPopup);
    DWORD cmd = contextPopup.Track(MENU_TRACK_NONOTIFY | MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON,
                                   menuPoint->x, menuPoint->y, hMenuParent, NULL);
    if (cmd >= CM_EDITWITH_MIN && cmd <= CM_EDITWITH_MAX)
    {
        int index = cmd - CM_EDITWITH_MIN;
        if (handlerID == NULL)
            EditFile(name, masks->At(index)->HandlerID);
        else
            *handlerID = masks->At(index)->HandlerID;
    }

    EndStopRefresh(); // snooper will start again now
}

BOOL FileNameInvalidForManualCreate(const char* path)
{
    const char* name = strrchr(path, '\\');
    if (name != NULL)
    {
        name++;
        int nameLen = (int)strlen(name);
        return nameLen > 0 && (*name <= ' ' || name[nameLen - 1] <= ' ' || name[nameLen - 1] == '.');
    }
    return FALSE;
}

BOOL MakeValidFileName(char* path)
{
    // trim spaces at the beginning and spaces and dots at the end of the name; Explorer does it
    // and people wanted the same behavior, see https://forum.altap.cz/viewtopic.php?f=16&t=5891
    // and https://forum.altap.cz/viewtopic.php?f=2&t=4210
    BOOL ch = FALSE;
    char* n = path;
    while (*n != 0 && *n <= ' ')
        n++;
    if (n > path)
    {
        memmove(path, n, strlen(n) + 1);
        ch = TRUE;
    }
    n = path + strlen(path);
    while (n > path && (*(n - 1) <= ' ' || *(n - 1) == '.'))
        n--;
    if (*n != 0)
    {
        *n = 0;
        ch = TRUE;
    }
    return ch;
}

BOOL CutSpacesFromBothSides(char* path)
{
    // trim spaces at the beginning and end of the name
    BOOL ch = FALSE;
    char* n = path;
    while (*n != 0 && *n <= ' ')
        n++;
    if (n > path)
    {
        memmove(path, n, strlen(n) + 1);
        ch = TRUE;
    }
    n = path + strlen(path);
    while (n > path && (*(n - 1) <= ' '))
        n--;
    if (*n != 0)
    {
        *n = 0;
        ch = TRUE;
    }
    return ch;
}

BOOL CutDoubleQuotesFromBothSides(char* path)
{
    int len = (int)strlen(path);
    if (len >= 2 && path[0] == '"' && path[len - 1] == '"')
    {
        memmove(path, path + 1, len - 2);
        path[len - 2] = 0;
        return TRUE;
    }
    return FALSE;
}

void CFilesWindow::CreateDir(CFilesWindow* target)
{
    CALL_STACK_MESSAGE1("CFilesWindow::CreateDir()");
    BeginStopRefresh(); // snooper takes a break

    // path is long-path capable (feature 027), nextFocus holds a single component; feature 525: the paths on the heap
    CSalMaxPathBuffer path, baseDir, checkPath, newDir;
    char nextFocus[SAL_FIND_NAME_U8];
    nextFocus[0] = 0;
    if (path.Get() == NULL || baseDir.Get() == NULL || checkPath.Get() == NULL || newDir.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORCREATINGDIR), MB_OK | MB_ICONEXCLAMATION);
        EndStopRefresh(); // snooper will start again now
        return;
    }

    // restore DefaultDir
    MainWindow->UpdateDefaultDir(MainWindow->GetActivePanel() == this);

    if (Is(ptDisk)) // create directory on disk
    {
        // feature 454 (FR-033): in a tree the new folder goes into the focused folder (or the focused
        // file's folder) and the dialog names it; elsewhere into the panel path
        if (!TreeTargetFolder(baseDir, baseDir.Size()))
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORCREATINGDIR), MB_OK | MB_ICONEXCLAMATION);
            EndStopRefresh(); // snooper will start again now
            return;
        }
        CTruncatedString subject;
        TreeNewItemSubject(&subject, baseDir, IDS_TREE_CREATEDIR_IN, IDS_CREATEDIRECTORY_TEXT);
        CCopyMoveDialog dlg(HWindow, path, SAL_MAX_PATH_UTF8, LoadStrU8(IDS_CREATEDIRECTORY_TITLE),
                            &subject, IDD_CREATEDIRDIALOG,
                            Configuration.CreateDirHistory, CREATEDIR_HISTORY_SIZE,
                            FALSE);

    CREATE_AGAIN:

        if (dlg.Execute() == IDOK)
        {
            UpdateWindow(MainWindow->HWindow);

            // for disk paths we flip '/' to '\\' and eliminate duplicate backslashes
            SlashesToBackslashesAndRemoveDups(path);

            // clean the name from undesirable characters at the beginning and end
            // we do this only for the last component; the previous ones already exist and it doesn't matter
            // (the system handles it) or they are checked during creation and an error is shown
            // (we don't clean them, we let the user do some work, it's easy enough)
            char* lastCompName = strrchr(path, '\\');
            MakeValidFileName(lastCompName != NULL ? lastCompName + 1 : path);

            int errTextID;
            // feature 274: a relative name joined with a long panel path fits the whole buffer (the
            // default MAX_PATH refused every joined path of 260+ bytes); what does not fit is "The
            // path specified is too long."
            BOOL typedOneName = IsTypedOneName(path);
            nextFocus[0] = 0; // the name of an attempt before is not focused
            BOOL fullNameOK = SalGetFullName(path, &errTextID, Is(ptDisk) ? baseDir : NULL, nextFocus,
                                             NULL, SAL_MAX_PATH_UTF8, FALSE, _countof(nextFocus));
            if (fullNameOK)
                NextFocusOfTypedName(typedOneName, path, nextFocus, sizeof(nextFocus));
            // feature 274: a new folder name no file system takes (over 255 UTF-16 units) is said to
            // be too long before anything is created (Windows answers "invalid name" for it, 259)
            const char* newName = fullNameOK ? strrchr(path, '\\') : NULL;
            BOOL nameTooLong = newName != NULL && SalNameTooLongForFileSystemU8(newName + 1);
            if (!fullNameOK || nameTooLong ||
                strlen(path) >= SAL_MAX_PATH_UTF8) // long-path capable (feature 027)
            {
                if (strlen(path) >= SAL_MAX_PATH_UTF8)
                    errTextID = IDS_TOOLONGPATH;
                else if (fullNameOK && nameTooLong)
                    errTextID = IDS_TOOLONGNAME;
                /* even if the string is empty we want an error message
        if (errTextID == IDS_EMPTYNAMENOTALLOWED)
        {
          EndStopRefresh(); // snooper will start again now
          return; // empty string, nothing to do
        }
        */
                SalMessageBox(HWindow, LoadStrU8(errTextID), LoadStrU8(IDS_ERRORCREATINGDIR),
                              MB_OK | MB_ICONEXCLAMATION);
                goto CREATE_AGAIN;
            }
            else
            {
                GetRootPath(checkPath, path, checkPath.Size());
                if (CheckPath(TRUE, checkPath) != ERROR_SUCCESS)
                    goto CREATE_AGAIN;
                strcpy(checkPath, path);
                CutDirectory(checkPath);
                if (!CheckAndCreateDirectory(checkPath, HWindow, FALSE, NULL, 0, newDir, TRUE, TRUE))
                    goto CREATE_AGAIN;
                if (newDir[0] != 0)
                {
                    // change only in the directory where the first directory was created (other directories did not exist, no reason to report changes there)
                    CutDirectory(newDir);
                    MainWindow->PostChangeOnPathNotification(newDir, FALSE);
                }

                //---  path creation
                while (1)
                {
                    HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

                    DWORD err;
                    BOOL invalidName = FileNameInvalidForManualCreate(path);
                    CMovedAsideLeft left; // feature 281
                    BOOL created = !invalidName && SalCreateDirectoryEx(path, &err, &left);
                    if (left.Path != NULL)
                    {
                        SetCursor(oldCur);
                        ReportMovedAsideLeft(HWindow, &left); // where the other entry stays - before the create's error
                    }
                    if (created)
                    {
                        SetCursor(oldCur);
                        if (nextFocus[0] != 0)
                        {
                            if (IsTreeActive()) // feature 454: the relative path; its folder opens (FR-033)
                            {
                                TreeSetNextFocusInFolder(baseDir, nextFocus);
                                TreeExpandForNewItem(baseDir);
                            }
                            else
                                strcpy(NextFocusName, nextFocus);
                        }

                        // change only in the directory where the directory was created
                        MainWindow->PostChangeOnPathNotification(checkPath, FALSE);

                        EndStopRefresh(); // snooper will start again now
                        return;
                    }
                    else
                    {
                        if (invalidName)
                            err = ERROR_INVALID_NAME;
                        SetCursor(oldCur);

                        CFileErrorDlg dlg2(HWindow, LoadStrU8(IDS_ERRORCREATINGDIR), path, GetErrorText(err), FALSE, IDD_ERROR3);
                        dlg2.Execute();
                        goto CREATE_AGAIN;
                    }
                }
            }
        }
    }
    else
    {
        if (Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
            GetPluginFS()->IsServiceSupported(FS_SERVICE_CREATEDIR)) // FS is in the panel
        {
            // lower the thread priority to "normal" (so operations don't overload the machine)
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

            // feature 528: the whole path; the dialog takes what the plug-in takes
            CSalMaxPathBuffer newName;
            BOOL cancel = newName.Get() == NULL;
            if (cancel)
                TRACE_E(LOW_MEMORY);
            else
                newName[0] = 0;
            int nameLimit = GetPluginFS()->SizeFor(min(newName.Size(), path.Size()), 2 * MAX_PATH);
            BOOL ret = !cancel && GetPluginFS()->CreateDir(GetPluginFS()->GetPluginFSName(), 1, HWindow, newName, newName.Size(), cancel);
            if (!cancel) // not a cancel of the operation
            {
                if (!ret)
                {
                    CTruncatedString subject;
                    subject.Set(LoadStrU8(IDS_CREATEDIRECTORY_TEXT), NULL);
                    CCopyMoveDialog dlg(HWindow, path, nameLimit, LoadStrU8(IDS_CREATEDIRECTORY_TITLE),
                                        &subject, IDD_CREATEDIRDIALOG,
                                        Configuration.CreateDirHistory, CREATEDIR_HISTORY_SIZE,
                                        FALSE);
                    while (1)
                    {
                        // open the standard dialog
                        if (dlg.Execute() == IDOK)
                        {
                            strcpy(newName, path);
                            ret = GetPluginFS()->CreateDir(GetPluginFS()->GetPluginFSName(), 2, HWindow, newName, newName.Size(), cancel);
                            if (ret || cancel)
                                break; // not an error (cancel or success)
                            strcpy(path, newName);
                        }
                        else
                        {
                            WaitForESCRelease();
                            cancel = TRUE;
                            break;
                        }
                    }
                }

                if (ret && !cancel) // operation completed successfully
                {
                    SetNextFocusName(newName); // ensure focus of the new name after refresh
                }
            }

            // raise the thread priority again, the operation has finished
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        }
    }

    UpdateWindow(MainWindow->HWindow);
    EndStopRefresh(); // snooper will start again now
}

void CFilesWindow::RenameFileInternal(CFileData* f, const char* formatedFileName, BOOL* mayChange, BOOL* tryAgain)
{
    *tryAgain = TRUE;
    const char* s = formatedFileName;
    // bytes >= 0x80 are UTF-8 lead/trail bytes and always legal in names
    // (feature 005: the signed compare rejected every non-ASCII name)
    while (*s != 0 && *s != '\\' && *s != '/' && *s != ':' &&
           (unsigned char)*s >= 32 && *s != '<' && *s != '>' && *s != '|' && *s != '"')
        s++;
    if (formatedFileName[0] != 0 && *s == 0)
    {
        // feature 141: the buffer was 2 * MAX_PATH and the name was cut at 519 bytes without a
        // word (173 CJK letters of a typed 250) - the file was renamed to the cut name. It holds
        // any name a file system stores now; a result that does not fit it (780 bytes = over 255
        // UTF-16 units) or is longer than a file system's name is refused, the file keeps its name
        // feature 454: a tree row is renamed in its own folder - the mask applies to its own name
        // (Name + skip), the target is built in that folder, the focus comes back by relative path
        int treeSkip = TreeNameSkip(f);
        const char* ownName = f->Name + treeSkip;
        CSalMaxPathBuffer itemFolder, tgtPath, path; // long-path capable (feature 011), on the heap (feature 525)
        if (itemFolder.Get() == NULL || tgtPath.Get() == NULL || path.Get() == NULL)
        {
            TRACE_E(LOW_MEMORY);
            SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORRENAMINGFILE),
                          MB_OK | MB_ICONEXCLAMATION);
            return;
        }
        if (!TreeItemFolder(f, itemFolder, itemFolder.Size()))
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORRENAMINGFILE),
                          MB_OK | MB_ICONEXCLAMATION);
            return;
        }
        char finalName[SAL_FIND_NAME_U8];
        BOOL nameCut = FALSE;
        MaskNameChecked(finalName, sizeof(finalName), ownName, formatedFileName, &nameCut);

        // clean the name from undesirable characters at the beginning and end
        MakeValidFileName(finalName);

        if (nameCut || SalNameTooLongForFileSystemU8(finalName))
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORRENAMINGFILE),
                          MB_OK | MB_ICONEXCLAMATION);
            return; // *tryAgain is TRUE: the dialog / the edit line comes back with the typed text
        }

        int l = (int)strlen(itemFolder);
        int ownLen = f->NameLen - treeSkip;
        memmove(tgtPath, itemFolder, l);
        if (itemFolder[l - 1] != '\\')
            tgtPath[l++] = '\\';
        if ((int)strlen(finalName) + l < tgtPath.Size() && (ownLen + l < tgtPath.Size() ||
                                                            f->DosName != NULL && (int)strlen(f->DosName) + l < tgtPath.Size()))
        {
            strcpy(tgtPath + l, finalName);
            strcpy(path, itemFolder);
            char* end = path + l;
            if (*(end - 1) != '\\')
                *--end = '\\';
            if (ownLen + l < path.Size())
                strcpy(path + l, ownName);
            else
                strcpy(path + l, f->DosName);

            BOOL ret = FALSE;

            BOOL handsOFF = FALSE;
            CFilesWindow* otherPanel = MainWindow->GetNonActivePanel();
            int pathLen = (int)strlen(path);
            // are we changing the path of the other panel?
            // feature 092: 'path' is the PREFIX of the other panel's path; the character after it is
            // read at the byte count measured on that path (equal characters may differ in UTF-8 length)
            const char* otherPath = otherPanel->GetPath();
            int otherBytes = 0;
            if (SalPathHasPrefixOrdinalCI(otherPath, path, pathLen, &otherBytes) &&
                (otherPath[otherBytes] == 0 || otherPath[otherBytes] == '\\'))
            {
                otherPanel->HandsOff(TRUE);
                handsOFF = TRUE;
            }

            *mayChange = TRUE;

            // try renaming from the long name first and if there is a problem then
            // from the DOS name (handles files/directories accessible only via Unicode or DOS names)
            BOOL moveRet = SalMoveFile(path, tgtPath);
            DWORD err = 0;
            if (!moveRet)
            {
                err = GetLastError();
                if ((err == ERROR_FILE_NOT_FOUND || err == ERROR_INVALID_NAME) &&
                    f->DosName != NULL)
                {
                    strcpy(path + l, f->DosName);
                    moveRet = SalMoveFile(path, tgtPath);
                    if (!moveRet)
                        err = GetLastError();
                    strcpy(path + l, ownName);
                }
            }

            if (moveRet)
            {

            REN_OPERATION_DONE:

                TreeSetNextFocusName(f, tgtPath + l); // feature 454: the relative path in a tree
                ret = TRUE;
            }
            else
            {
                // feature 103: "already exists" may name the SOURCE ITSELF - another spelling of its name
                // on a server that folds more than Windows (NFC/NFD on a macOS server). The branches below
                // decide by the names and delete the target; the file system's identity decides here. If
                // the target is (or may be) the source, it is never deleted: the rename goes through a
                // temporary name, which also tells the two apart - when the target outlives the source's
                // name it is another file (or another hard link) and the branches below follow unchanged
                BOOL keepTarget = FALSE; // TRUE: the branches below must not run (the target may be the source)
                // feature 158: TRUE when the file system's identity proves the existing target is another file -
                // in a case-sensitive folder "a.txt" -> existing "A.txt" is then an ordinary overwrite (it was
                // refused as a change of case: "already exists")
                BOOL provenOther = FALSE;
                if (err == ERROR_FILE_EXISTS || err == ERROR_ALREADY_EXISTS)
                {
                    CSalFileIdentity srcId, tgtId, srcThrough;
                    SalGetFileIdentity(path, TRUE, &srcId);
                    SalGetFileIdentity(tgtPath, TRUE, &tgtId);
                    // feature 198: only the temporary name below proves another file (provenOther) - for two
                    // spellings of one name different ids were taken as proof before the overwrite deleted
                    // the target (ids derived from the path, a file written between the two reads)
                    // a symbolic link / junction renamed onto the file (folder) it points at: the old
                    // overwrite below deleted that file and left a link to itself (second review of 103)
                    SalFileIdentityClear(&srcThrough);
                    if (srcId.Valid && (srcId.Attr & FILE_ATTRIBUTE_REPARSE_POINT))
                        SalGetFileIdentity(path, FALSE, &srcThrough);
                    if (SalLinkPointsAtTarget(srcId, srcThrough, tgtId))
                    {
                        keepTarget = TRUE;
                        err = ERROR_SUCCESS; // reported here
                        SalMessageBox(HWindow, LoadStrU8((srcId.Attr & FILE_ATTRIBUTE_DIRECTORY) ? IDS_CANNOTMOVEDIRTOITSELF : IDS_CANNOTMOVEFILETOITSELF),
                                      LoadStrU8(IDS_ERRORRENAMINGFILE), MB_OK | MB_ICONEXCLAMATION);
                    }
                    else if (SalDecideExistingTarget(FALSE, err, srcId, tgtId) == setaViaTempName ||
                             SalNamesLooselyEqualU8(path, tgtPath)) // feature 198: always for one name (also NFC / NFD)
                    {
                        int tmpSize = (int)strlen(path) + 16;
                        char* tmp = (char*)malloc(tmpSize);
                        DWORD tmpErr = ERROR_NOT_ENOUGH_MEMORY;
                        CSalViaTempResult res = svtFailed;
                        if (tmp != NULL)
                            res = SalRenameViaTempNameU8(path, tgtPath, tmp, tmpSize, &tmpErr);
                        else
                            TRACE_E(LOW_MEMORY);
                        if (res == svtDone)
                        {
                            free(tmp);
                            goto REN_OPERATION_DONE;
                        }
                        if (res != svtTargetIsOther) // not renamed: report it, the target is never touched
                        {
                            keepTarget = TRUE;
                            err = tmpErr;
                            if (res == svtLeftAtTemp) // the source is under the temporary name: say where
                            {
                                TRACE_E("CFilesWindow::RenameFileInternal(): the source could not be renamed back from " << tmp);
                                const char* errText = GetErrorText(err);
                                size_t msgSize = strlen(errText) + strlen(tmp) + 4;
                                char* msg = (char*)malloc(msgSize);
                                if (msg != NULL)
                                    sprintf_s(msg, msgSize, "%s\n\n%s", errText, tmp);
                                SalMessageBox(HWindow, msg != NULL ? msg : tmp, LoadStrU8(IDS_ERRORRENAMINGFILE), MB_OK | MB_ICONEXCLAMATION);
                                free(msg);
                                err = ERROR_SUCCESS; // reported
                                ret = TRUE;          // the old name is gone: do not offer Quick Rename for it again
                            }
                        }
                        free(tmp); // (svtTargetIsOther: another file - the old handling below)
                        if (res == svtTargetIsOther)
                            provenOther = TRUE; // the target outlived the source's name (feature 198)
                    }
                }

                // feature 092: "just change-case" by the file system's rule, not the code-page byte fold
                // (with the byte fold "Č.txt" -> "č.txt" was taken for two files; on a file system that
                // answers "already exists" to such a rename, the overwrite branch below deletes the target,
                // which is the source - NTFS renames it without complaint)
                // feature 201: TRUE when the new name is only another entry's DOS (8.3) name - that entry is
                // never offered for overwriting below (when moving it aside failed - it is held open - the
                // question named the other file by its short name and Yes replaced it)
                BOOL shortNameClash = FALSE;
                if (!keepTarget && (!SalNameEqualOrdinalCI(path, -1, tgtPath, -1) || provenOther) && // if it isn't just change-case (158: or a proven other file - its DOS-name clash is moved aside, not deleted)
                    (err == ERROR_FILE_EXISTS ||                                                     // check whether it's only rewriting the DOS name of the file
                     err == ERROR_ALREADY_EXISTS))
                {
                    WIN32_FIND_DATAW dataW;
                    HANDLE find = SalFindFirstFile(tgtPath, &dataW);
                    if (find != INVALID_HANDLE_VALUE)
                    {
                        HANDLES(FindClose(find));
                        char nameU8[SAL_FIND_NAME_U8];
                        char dosNameU8[SAL_FIND_DOSNAME_U8];
                        SalConvertFindDataW(&dataW, NULL, nameU8, sizeof(nameU8), dosNameU8, sizeof(dosNameU8));
                        const char* tgtName = SalPathFindFileName(tgtPath);
                        // feature 092: both halves by the file system's rule
                        if (SalNameEqualOrdinalCI(tgtName, -1, dosNameU8, -1) && // match only for DOS name
                            !SalNameEqualOrdinalCI(tgtName, -1, nameU8, -1))     // (full name differs)
                        {
                            shortNameClash = TRUE; // feature 201
                            // rename ("clean up") the file/directory with the conflicting DOS name to a temporary 8.3 name (no extra DOS name needed)
                            CSalHeapArray<char, SAL_MAX_PATH_UTF8 + 20> tmpName; // long-path capable (feature 011)
                            CSalMaxPathBuffer origFullName;
                            char* tmpNamePart = NULL;
                            BOOL tmpNameOK = tmpName.Get() != NULL && origFullName.Get() != NULL;
                            if (tmpNameOK)
                            {
                                lstrcpyn(tmpName, tgtPath, SAL_MAX_PATH_UTF8);
                                CutDirectory(tmpName);
                                SalPathAddBackslash(tmpName, tmpName.Size());
                                tmpNamePart = tmpName + strlen(tmpName);
                            }
                            if (!tmpNameOK)
                            {
                                TRACE_E(LOW_MEMORY);
                                err = ERROR_NOT_ENOUGH_MEMORY; // nothing was moved, reported below
                            }
                            else if (SalPathAppend(tmpName, nameU8, SAL_MAX_PATH_UTF8))
                            {
                                strcpy(origFullName, tmpName);
                                DWORD num = (GetTickCount() / 10) % 0xFFF;
                                while (1)
                                {
                                    sprintf(tmpNamePart, "sal%03X", num++);
                                    if (SalMoveFile(origFullName, tmpName))
                                        break;
                                    DWORD e = GetLastError();
                                    if (e != ERROR_FILE_EXISTS && e != ERROR_ALREADY_EXISTS)
                                    {
                                        err = e; // feature 201: the reason, reported below
                                        tmpName[0] = 0;
                                        break;
                                    }
                                }
                                if (tmpName[0] != 0) // if we successfully "cleaned" the conflicting file, try moving
                                {                    // the file again, then return the temporary file its original name
                                    BOOL moveDone = SalMoveFile(path, tgtPath);
                                    if (!moveDone)
                                        err = GetLastError(); // feature 201
                                    if (!SalMoveFileBack(tmpName, origFullName)) // feature 221: tried for a second
                                    { // this can apparently happen: Windows creates a file named origFullName instead of 'tgtPath' (DOS name)
                                        DWORD backErr = GetLastError();
                                        TRACE_I("CFilesWindow::RenameFileInternal(): Unexpected situation: unable to rename file from tmp-name to original long file name! " << origFullName);
                                        BOOL back = FALSE;
                                        if (moveDone)
                                        {
                                            if (SalMoveFile(tgtPath, path))
                                            {
                                                moveDone = FALSE;
                                                err = backErr; // the reason of the undo (it said "already exists")
                                            }
                                            if (SalMoveFileBack(tmpName, origFullName))
                                                back = TRUE;
                                            else
                                            {
                                                backErr = GetLastError();
                                                TRACE_E("CFilesWindow::RenameFileInternal(): Fatal unexpected situation: unable to rename file from tmp-name to original long file name! " << origFullName);
                                            }
                                        }
                                        if (!back)
                                        {                            // feature 221: the other entry stays under the temporary name - said (it was a trace)
                                            CSalHeapString backText; // the path may be long - never cut
                                            if (backText.Printf(LoadStrU8(IDS_PATHERRORFORMAT), tmpName.Get(), GetErrorText(backErr)))
                                                SalMessageBox(HWindow, backText.Get(), LoadStrU8(IDS_ERRORRENAMINGFILE), MB_OK | MB_ICONEXCLAMATION);
                                        }
                                    }

                                    if (moveDone)
                                        goto REN_OPERATION_DONE;
                                }
                            }
                            else
                                TRACE_E("CFilesWindow::RenameFileInternal(): Original full file name is too long, unable to bypass only-dos-name-overwrite problem!");
                        }
                    }
                }
                if (!keepTarget &&     // feature 103
                    !shortNameClash && // feature 201: never the entry of the DOS-name clash
                    (err == ERROR_ALREADY_EXISTS ||
                     err == ERROR_FILE_EXISTS) &&
                    (!SalNameEqualOrdinalCI(path, -1, tgtPath, -1) || // overwrite the file? (feature 092: never for a change of case,
                     provenOther))                                    // feature 158: unless the target is proven another file)
                {
                    DWORD inAttr = SalGetFileAttributes(path);
                    DWORD outAttr = SalGetFileAttributes(tgtPath);

                    if ((inAttr & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
                        (outAttr & FILE_ATTRIBUTE_DIRECTORY) == 0)
                    { // only if both are files
                        HANDLE in = SalCreateFile(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                                                  NULL);
                        HANDLE out = SalCreateFile(tgtPath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                                                   NULL);
                        if (in != INVALID_HANDLE_VALUE && out != INVALID_HANDLE_VALUE)
                        {
                            char iAttr[101], oAttr[101];
                            GetFileOverwriteInfo(iAttr, _countof(iAttr), in, path);
                            GetFileOverwriteInfo(oAttr, _countof(oAttr), out, tgtPath);
                            HANDLES(CloseHandle(in));
                            HANDLES(CloseHandle(out));

                            COverwriteDlg dlg(HWindow, tgtPath, oAttr, path, iAttr, TRUE);
                            int res = (int)dlg.Execute();

                            switch (res)
                            {
                            case IDCANCEL:
                                ret = TRUE;
                            case IDNO:
                                err = ERROR_SUCCESS;
                                break;

                            case IDYES:
                            {
                                // feature 175: in one step - it deleted the target and then moved
                                // the file: a failed move left the target gone
                                BOOL tgtReadOnly = ClearReadOnlyAttr(tgtPath); // so it can be replaced ...
                                if (!SalMoveFileEx(path, tgtPath, MOVEFILE_REPLACE_EXISTING))
                                {
                                    err = GetLastError();
                                    if (tgtReadOnly)
                                        SalSetFileAttributes(tgtPath, outAttr); // the target as it was
                                }
                                else
                                {
                                    err = ERROR_SUCCESS;
                                    ret = TRUE;
                                    TreeSetNextFocusName(f, tgtPath + l); // feature 454
                                }
                                break;
                            }
                            }
                        }
                        else
                        {
                            if (in == INVALID_HANDLE_VALUE)
                                TRACE_E("Unable to open file " << path);
                            else
                                HANDLES(CloseHandle(in));
                            if (out == INVALID_HANDLE_VALUE)
                                TRACE_E("Unable to open file " << tgtPath);
                            else
                                HANDLES(CloseHandle(out));
                        }
                    }
                }

                if (err != ERROR_SUCCESS)
                    SalMessageBox(HWindow, GetErrorText(err), LoadStrU8(IDS_ERRORRENAMINGFILE),
                                  MB_OK | MB_ICONEXCLAMATION);
            }
            if (handsOFF)
                otherPanel->HandsOff(FALSE);
            *tryAgain = !ret;
        }
        else
            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORRENAMINGFILE),
                          MB_OK | MB_ICONEXCLAMATION);
    }
    else
        SalMessageBox(HWindow, GetErrorText(ERROR_INVALID_NAME), LoadStrU8(IDS_ERRORRENAMINGFILE),
                      MB_OK | MB_ICONEXCLAMATION);
}

void CFilesWindow::RenameFile(int specialIndex)
{
    CALL_STACK_MESSAGE2("CFilesWindow::RenameFile(%d)", specialIndex);

    int i;
    if (specialIndex != -1)
        i = specialIndex;
    else
        i = GetCaretIndex();
    if (i < 0 || i >= Dirs->Count + Files->Count)
        return; // invalid index

    BOOL subDir;
    if (Dirs->Count > 0)
        subDir = (strcmp(Dirs->At(0).Name, "..") == 0);
    else
        subDir = FALSE;
    if (i == 0 && subDir)
        return; // we do not work with ".."

    CFileData* f = NULL;
    BOOL isDir = i < Dirs->Count;
    f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);

    char formatedFileName[SAL_FIND_NAME_U8]; // UTF-8 name (feature 004)
    // feature 454: a tree row's own name (its folder stays, RenameFileInternal)
    AlterFileName(formatedFileName, f->Name + TreeNameSkip(f), -1, Configuration.FileNameFormat, 0, isDir);

    // feature 005: show the name in NFC (precomposed) form in the edit field so
    // a decomposed accent (e.g. "c" + combining caron) renders as a single glyph
    // instead of a detached mark. The stored form is NOT changed - if the user
    // confirms an equivalent name, the original (possibly decomposed) baseline is
    // applied (see below), so the on-disk form is preserved.
    char editName[SAL_FIND_NAME_U8];
    lstrcpyn(editName, formatedFileName, SAL_FIND_NAME_U8);
    WCHAR* nameW = SalU8ToWAlloc(formatedFileName);
    if (nameW != NULL)
    {
        WCHAR* nfcW = SalNormalizeNFCAlloc(nameW);
        if (nfcW != NULL)
        {
            if (SalWToU8(nfcW, -1, editName, SAL_FIND_NAME_U8) == 0)
                lstrcpyn(editName, formatedFileName, SAL_FIND_NAME_U8); // overflow: keep original
            free(nfcW);
        }
        free(nameW);
    }

    char buff[200];
    sprintf(buff, LoadStrU8(IDS_RENAME_TO), LoadStrU8(isDir ? IDS_QUESTION_DIRECTORY : IDS_QUESTION_FILE));
    CTruncatedString subject;
    subject.Set(buff, editName);
    CCopyMoveDialog dlg(HWindow, editName, SAL_FIND_NAME_U8, LoadStrU8(IDS_RENAME_TITLE),
                        &subject, IDD_RENAMEDIALOG, Configuration.QuickRenameHistory,
                        QUICKRENAME_HISTORY_SIZE, FALSE);

    if (Is(ptDisk)) // rename on disk
    {
#ifndef _WIN64
        if (Windows64Bit && isDir)
        {
            CSalMaxPathBuffer path;
            if (path.Get() == NULL)
            {
                TRACE_E(LOW_MEMORY);
                return;
            }
            lstrcpyn(path, GetPath(), path.Size());
            if (SalPathAppend(path, f->Name, path.Size()) && IsWin64RedirectedDir(path, NULL, FALSE))
            {
                char msg[300 + MAX_PATH];
                _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_ERRRENAMINGW64ALIAS), f->Name);
                SalMessageBox(MainWindow->HWindow, msg, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                return;
            }
        }
#endif // _WIN64

        BeginSuspendMode(); // snooper takes a break

        BOOL mayChange = FALSE;
        while (1)
        {
            // if no item is selected, select the one under focus and store its name
            CSalHeapString temporarySelected; // feature 163: the whole name (a cut one stayed selected)
            SelectFocusedItemAndGetName(temporarySelected);

            // Since Windows Vista, Microsoft introduced a demanded feature: quick rename selects only the name without the dot and extension
            // the same code appears here four times
            if (!Configuration.QuickRenameSelectAll)
            {
                int selectionEnd = -1;
                if (!isDir)
                {
                    const char* dot = strrchr(editName, '.');
                    if (dot != NULL && dot > editName) // although ".cvspass" is an extension in Windows, Explorer selects the entire name, so we do the same
                    {                                  //        if (dot != NULL)
                        // CB_SETEDITSEL positions are in WCHARs, not bytes
                        int w = SalU8ToW(editName, (int)(dot - editName), NULL, 0);
                        selectionEnd = w > 0 ? w - 1 : (int)(dot - editName);
                    }
                }
                dlg.SetSelectionEnd(selectionEnd);
            }

            int dlgRes = (int)dlg.Execute();

            // if we selected an item, we deselect it again
            UnselectItemWithName(temporarySelected.Text());

            if (dlgRes == IDOK)
            {
                UpdateWindow(MainWindow->HWindow);

                BOOL tryAgain;
                // feature 005: if the edited (NFC) name is canonically equivalent
                // to the original baseline, apply the baseline so the stored
                // composed/decomposed form is preserved (no silent normalization);
                // otherwise apply what the user typed
                const char* applyName = SalNameEquivalent(editName, formatedFileName) ? formatedFileName : editName;
                RenameFileInternal(f, applyName, &mayChange, &tryAgain);
                if (!tryAgain)
                    break;
            }
            else
                break;
        }

        // refresh of manually refreshed directories
        if (mayChange)
        {
            // change in the directory shown in the panel and, if a directory was renamed, then also in subdirectories
            PostChangeOnItemFolder(f, isDir); // feature 454: the row's own folder in a tree
        }

        // if a Salamander window is active, end suspend mode
        EndSuspendMode();
    }
    else
    {
        if (Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
            GetPluginFS()->IsServiceSupported(FS_SERVICE_QUICKRENAME)) // FS is in the panel
        {
            BeginSuspendMode(); // snooper takes a break

            // lower the thread priority to "normal" (so operations don't overload the machine)
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

            char newName[SAL_FIND_NAME_U8]; // feature 528: as the names it is exchanged with
            newName[0] = 0;
            BOOL cancel = FALSE;

            // if no item is selected, select the one under focus and store its name
            CSalHeapString temporarySelected; // feature 163: the whole name (a cut one stayed selected)
            SelectFocusedItemAndGetName(temporarySelected);

            BOOL ret = GetPluginFS()->QuickRename(GetPluginFS()->GetPluginFSName(), 1, HWindow, *f, isDir, newName, _countof(newName), cancel);

            // if we selected an item, we deselect it again
            UnselectItemWithName(temporarySelected.Text());

            if (!cancel) // not a cancel of the operation
            {
                if (!ret)
                {
                    while (1)
                    {
                        // open the standard dialog
                        // if no item is selected, select the one under focus and store its name
                        SelectFocusedItemAndGetName(temporarySelected);

                        // Since Windows Vista, Microsoft introduced a demanded feature: quick rename selects only the name without the dot and extension
                        // the same code appears here four times
                        if (!Configuration.QuickRenameSelectAll)
                        {
                            int selectionEnd = -1;
                            if (!isDir)
                            {
                                const char* dot = strrchr(formatedFileName, '.');
                                if (dot != NULL && dot > formatedFileName) // although ".cvspass" is an extension in Windows, Explorer selects the entire name, so we do the same
                                                                           //        if (dot != NULL)
                                    selectionEnd = (int)(dot - formatedFileName);
                            }
                            dlg.SetSelectionEnd(selectionEnd);
                        }

                        int dlgRes = (int)dlg.Execute();

                        // if we selected an item, we deselect it again
                        UnselectItemWithName(temporarySelected.Text());

                        if (dlgRes == IDOK)
                        {
                            // Use the name the user actually typed in the dialog
                            // (editName), not the original formatted name - matching
                            // the ptDisk branch above. feature 005 rebound the dialog
                            // to editName but this plugin-FS branch was left copying
                            // formatedFileName, so plugin quick-rename always received
                            // the OLD name (rename became a no-op / "cannot rename").
                            // Keep the original baseline when the edit is only a
                            // canonical-equivalence (NFC/NFD) change, like ptDisk.
                            const char* chosenName = SalNameEquivalent(editName, formatedFileName) ? formatedFileName : editName;
                            // feature 137: an older plug-in's QuickRename takes at most MAX_PATH - 1 bytes
                            // (feature 027; 528: one with long paths any name). A longer typed name used to be cut there - possibly
                            // inside a character - and the file on the server was renamed to the
                            // cut name. It is refused; the dialog comes back with the typed text.
                            if ((int)strlen(chosenName) >= GetPluginFS()->SizeFor(_countof(newName), MAX_PATH))
                            {
                                SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORTITLE),
                                              MB_OK | MB_ICONEXCLAMATION);
                                continue;
                            }
                            lstrcpyn(newName, chosenName, _countof(newName));
                            ret = GetPluginFS()->QuickRename(GetPluginFS()->GetPluginFSName(), 2, HWindow, *f, isDir, newName, _countof(newName), cancel);
                            if (ret || cancel)
                                break; // not an error (cancel or success)
                            strcpy(formatedFileName, newName);
                        }
                        else
                        {
                            WaitForESCRelease();
                            cancel = TRUE;
                            break;
                        }
                    }
                }

                if (ret && !cancel) // operation completed successfully
                {
                    SetNextFocusName(newName); // ensure focus of the new name after refresh
                }
            }

            // raise the thread priority again, the operation has finished
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

            // if a Salamander window is active, end suspend mode
            EndSuspendMode();
        }
    }
}

void CFilesWindow::CancelUI()
{
    // feature 244: a search in the new mode is not cancelled by commands, menus, dialogs, scrolling
    // or clicks - commands act on the items it shows; it ends at its own end points
    // (EndQuickSearch from Esc, the empty text, a path change, a tab switch, the other panel)
    if (QuickSearchMode && !QFMode)
        EndQuickSearch();
    QuickRenameEnd();
}

BOOL CFilesWindow::IsQuickRenameActive()
{
    return QuickRenameWindow.HWindow != NULL;
}

void CFilesWindow::AdjustQuickRenameRect(const char* text, RECT* r, BOOL creating)
{
    // measure the length of the text
    HDC hDC = HANDLES(GetDC(ListBox->HWindow));
    HFONT hOldFont = (HFONT)SelectObject(hDC, Font);
    SIZE sz;
    // feature 464: measured on the UTF-16 form the edit control shows (the text is UTF-8; the
    // code-page call measured its bytes as code-page characters: too wide for non-ASCII names)
    int wLen = 0;
    WCHAR* w = SalTextToWDisplayAlloc(text, -1, &wLen);
    if (w != NULL)
    {
        GetTextExtentPoint32W(hDC, w, wLen, &sz);
        free(w);
    }
    else
        SalGetTextExtentPoint32U8(hDC, text, (int)strlen(text), &sz); // low memory
    TEXTMETRIC tm;
    GetTextMetrics(hDC, &tm);
    SelectObject(hDC, hOldFont);
    HANDLES(ReleaseDC(ListBox->HWindow, hDC));

    int minWidth = QuickRenameRect.right - QuickRenameRect.left + 2;
    int minHeight = QuickRenameRect.bottom - QuickRenameRect.top;

    int optimalWidth = sz.cx + 4 + tm.tmHeight;

    r->left--;

    r->right = r->left + optimalWidth;

    if (r->right - r->left < minWidth)
        r->right = r->left + minWidth;

    // we do not want to exceed the panel boundaries
    RECT maxR = ListBox->FilesRect;
    if (r->left < maxR.left)
        r->left = maxR.left;
    BOOL cut = r->right > maxR.right;
    if (r->right > maxR.right)
        r->right = maxR.right;
    // feature 454 (review 15/16): a tree row's label starting at or right of the panel's edge never
    // gives an editor without width (a deep row: the text typed was invisible) - only in a tree and
    // only when the panel's edge cut the editor (review 16: the classic views keep a short name's
    // editor on its label; Full Row Select: minWidth is the whole row, the editor reaches the edge)
    int floorWidth = 3 * ListBox->GetItemHeight();
    if (creating && IsTreeActive() && cut && r->right - r->left < floorWidth) // (review 17: not while typing - the editor keeps its place)
    {
        r->right = maxR.right;
        r->left = max((int)maxR.left, (int)maxR.right - max(minWidth, floorWidth));
    }
}

void CFilesWindow::AdjustQuickRenameWindow()
{
    if (!IsQuickRenameActive())
    {
        //    TRACE_E("QuickRenameWindow is not active.");
        return;
    }

    RECT r;
    GetWindowRect(QuickRenameWindow.HWindow, &r);
    MapWindowPoints(NULL, HWindow, (POINT*)&r, 2);

    char buff[3 * MAX_PATH];
    WCHAR buffW[3 * MAX_PATH]; // the edited name is Unicode (feature 004): read as wide text
    buffW[0] = 0;
    GetWindowTextW(QuickRenameWindow.HWindow, buffW, _countof(buffW));
    // feature 465: only the width is measured - a name whose UTF-8 form does not fit ends at a whole
    // letter (the former A fallback left 'buff' unterminated under the UTF-8 code page)
    SalWToU8Truncate(buffW, buff, _countof(buff));
    AdjustQuickRenameRect(buff, &r, FALSE);
    SetWindowPos(QuickRenameWindow.HWindow, NULL, 0, 0,
                 r.right - r.left, r.bottom - r.top,
                 SWP_NOMOVE | SWP_NOZORDER);
}

void CFilesWindow::OnPanelFontReplaced()
{
    if (!IsQuickRenameActive())
        return;
    SendMessage(QuickRenameWindow.HWindow, WM_SETFONT, (WPARAM)Font, TRUE);
    RECT r;
    GetWindowRect(QuickRenameWindow.HWindow, &r);
    SetWindowPos(QuickRenameWindow.HWindow, NULL, 0, 0, r.right - r.left, FontCharHeight + 4,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    AdjustQuickRenameWindow();
}

// feature 346: the keyboard start of the in-place rename (Shift+F6, Files > Rename in Place) - the
// label rectangle of the item's cell as the mouse start passes it (CFilesBox::GetIndex fills it for
// every view mode from a point inside the cell). Upstream shelved this for Tab-to-the-next-item
// (Vista keeps the items in place, Salamander re-sorts them); that part stays out.
void CFilesWindow::QuickRenameOnIndex(int index)
{
    CALL_STACK_MESSAGE2("CFilesWindow::QuickRenameOnIndex(%d)", index);

    if (index < 0 || index >= Dirs->Count + Files->Count || IsQuickRenameActive())
        return;

    KillQuickRenameTimer(); // a pending click start must not open a second editor
    SetCaretIndex(index, FALSE);
    EnsureItemVisible(index);
    if (IsTreeActive())
    {
        // feature 454 (review 15): a deep row's name can start right of the panel's edge - scrolled
        // sideways so that it starts in view (else the editor had no width: typing was invisible)
        int nameX = TreePrefixWidth(index);
        int shown = ListBox->FilesRect.right - ListBox->FilesRect.left;
        int need = IconSizes[ICONSIZE_16] + 2 + 4 * ListBox->GetItemHeight(); // the icon and some of the name
        if (nameX < ListBox->GetXOffset() || nameX + need > ListBox->GetXOffset() + shown)
            ListBox->ScrollToX(nameX);
    }

    RECT r;
    if (!ListBox->GetItemRect(index, &r))
        return; // not in view (a panel too small to show the item)

    // a point inside the cell and inside the files area (a cell can be cut at the area's edge)
    RECT area = ListBox->FilesRect;
    int x = max(r.left, (int)area.left) + 1;
    int y = max(r.top, (int)area.top) + 1;
    if (x >= area.right || y >= area.bottom)
        return;
    RECT labelRect;
    ListBox->GetIndex(x, y, FALSE, &labelRect);

    QuickRenameIndex = index;
    QuickRenameRect = labelRect;
    QuickRenameBegin(index, &QuickRenameRect);
}

void CFilesWindow::QuickRenameBegin(int index, const RECT* labelRect)
{
    CALL_STACK_MESSAGE2("CFilesWindow::QuickRenameBegin(%d, )", index);

    if (!(Is(ptDisk) || Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
                            GetPluginFS()->IsServiceSupported(FS_SERVICE_QUICKRENAME)))
        return;

    if (QuickRenameWindow.HWindow != NULL)
    {
        TRACE_E("Quick Rename is already active");
        return;
    }

    if (index < 0 || index >= Dirs->Count + Files->Count)
        return; // invalid index

    BOOL subDir;
    if (Dirs->Count > 0)
        subDir = (strcmp(Dirs->At(0).Name, "..") == 0);
    else
        subDir = FALSE;
    if (index == 0 && subDir)
        return; // we do not work with ".."

    CFileData* f = NULL;
    BOOL isDir = index < Dirs->Count;
    f = isDir ? &Dirs->At(index) : &Files->At(index - Dirs->Count);

    char formatedFileName[SAL_FIND_NAME_U8]; // UTF-8 name (feature 004)
    // feature 454: a tree row's own name is edited (RenameFileInternal keeps its folder)
    AlterFileName(formatedFileName, f->Name + TreeNameSkip(f), -1, Configuration.FileNameFormat, 0, isDir);

    // Since Windows Vista, Microsoft introduced a demanded feature: quick rename selects only the name without the dot and extension
    // the same code appears here four times
    int selectionEnd = -1;
    if (!Configuration.QuickRenameSelectAll)
    {
        if (!isDir)
        {
            const char* dot = strrchr(formatedFileName, '.');
            if (dot != NULL && dot > formatedFileName) // although ".cvspass" is an extension in Windows, Explorer selects the entire name, so we do the same
                                                       //    if (dot != NULL)
                selectionEnd = (int)(dot - formatedFileName);
        }
    }

    // if this is a FS, we must first call QuickRename with mode=1
    // allowing the file system to open its own rename dialog
    if (Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
        GetPluginFS()->IsServiceSupported(FS_SERVICE_QUICKRENAME)) // FS is in the panel
    {
        BeginSuspendMode(); // snooper takes a break

        // lower the thread priority to "normal" (so operations don't overload the machine)
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

        char newName[SAL_FIND_NAME_U8]; // feature 528: a whole name
        newName[0] = 0;
        BOOL cancel = FALSE;

        // if no item is selected, select the one under focus and store its name
        CSalHeapString temporarySelected; // feature 163: the whole name (a cut one stayed selected)
        SelectFocusedItemAndGetName(temporarySelected);

        BOOL ret = GetPluginFS()->QuickRename(GetPluginFS()->GetPluginFSName(), 1, HWindow, *f, isDir, newName, _countof(newName), cancel);

        // if we selected an item, we deselect it again
        UnselectItemWithName(temporarySelected.Text());

        if (ret && !cancel) // operation completed successfully
        {
            SetNextFocusName(newName); // ensure focus of the new name after refresh
        }

        // raise the thread priority again, the operation has finished
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

        // if a Salamander window is active, end suspend mode
        EndSuspendMode();

        if (cancel || ret)
            return;
    }

    RECT r = *labelRect;
    AdjustQuickRenameRect(formatedFileName, &r);

    // the name is UTF-8 (feature 004): create the edit with wide text so it is not mangled
    WCHAR fileNameW[SAL_FIND_NAME_U8];
    BOOL fileNameWValid = SalU8ToW(formatedFileName, -1, fileNameW, _countof(fileNameW)) != 0;
    if (!fileNameWValid)
        fileNameW[0] = 0;
    if (fileNameWValid && selectionEnd > 0)
    {
        // EM_SETSEL takes WCHAR offsets: recompute the UTF-8 byte offset of the dot
        int selEndW = SalU8ToW(formatedFileName, selectionEnd, NULL, 0);
        if (selEndW > 0)
            selectionEnd = selEndW - 1; // returned size includes the terminator
    }
    HWND hWnd = QuickRenameWindow.CreateExW(0,
                                            L"edit",
                                            fileNameW,
                                            WS_BORDER | WS_CHILD | WS_CLIPSIBLINGS | ES_AUTOHSCROLL | ES_LEFT,
                                            r.left, r.top, r.right - r.left, r.bottom - r.top,
                                            GetListBoxHWND(),
                                            NULL,
                                            HInstance,
                                            &QuickRenameWindow);
    if (hWnd == NULL)
    {
        TRACE_E("Cannot create QuickRenameWindow");
        return;
    }
    if (!fileNameWValid)
        // encoding-check: allow utf8-to-legacy-sink - documented legacy fallback, reached only when the name is NOT valid UTF-8; the wide path above covers the normal case
        SalSetWindowTextU8(hWnd, formatedFileName);

    // created after any theming pass over the panel children (feature 049,
    // defect A2); colors come from the panel's WM_CTLCOLOREDIT routing
    ThemeApplyToWindowTree(hWnd);

    BeginSuspendMode(TRUE); // snooper takes a break

    // font the same as the panel
    SendMessage(hWnd, WM_SETFONT, (WPARAM)Font, 0);
    int leftMargin = LOWORD(SendMessage(hWnd, EM_GETMARGINS, 0, 0));
    if (leftMargin < 2)
        SendMessage(hWnd, EM_SETMARGINS, EC_LEFTMARGIN, 2);

    //SendMessage(hWnd, EM_SETSEL, 0, -1); // select all
    // we can select only the name without dot and extension
    SendMessage(hWnd, EM_SETSEL, 0, selectionEnd);

    ShowWindow(hWnd, SW_SHOW);
    SetFocus(hWnd);
    return;
}

void CFilesWindow::QuickRenameEnd()
{
    CALL_STACK_MESSAGE1("CFilesWindow::QuickRenameEnd()");
    if (QuickRenameWindow.HWindow != NULL && QuickRenameWindow.GetCloseEnabled())
    {
        // if a Salamander window is active, end suspend mode
        EndSuspendMode(TRUE);

        // avoid cycles caused by WM_KILLFOCUS and similar
        BOOL old = QuickRenameWindow.GetCloseEnabled();
        QuickRenameWindow.SetCloseEnabled(FALSE);

        DestroyWindow(QuickRenameWindow.HWindow);

        QuickRenameWindow.SetCloseEnabled(old);
    }
}

BOOL CFilesWindow::HandeQuickRenameWindowKey(WPARAM wParam)
{
    CALL_STACK_MESSAGE2("CFilesWindow::HandeQuickRenameWindowKey(0x%IX)", wParam);

    if (wParam == VK_ESCAPE)
    {
        QuickRenameEnd();
        return TRUE;
    }

    int index = GetCaretIndex();
    if (index < 0 || index >= Dirs->Count + Files->Count)
        return TRUE; // invalid index
    CFileData* f = NULL;
    BOOL isDir = index < Dirs->Count;
    f = isDir ? &Dirs->At(index) : &Files->At(index - Dirs->Count);

    QuickRenameWindow.SetCloseEnabled(FALSE);

    HWND hWnd = QuickRenameWindow.HWindow;
    // feature 137: the typed name whole, or a refusal. The name was read into MAX_PATH UTF-16
    // units (cut without a word) and converted into MAX_PATH bytes; when the UTF-8 form did not
    // fit - 90 Chinese or 130 accented letters - the "legacy A call" took over: the name
    // through the code page with best-fit mapping, cut at 259 bytes, and THAT was the new
    // name (on a server: 100 question marks, renamed literally). A name on a disk may be that
    // long, so the buffer has room for any name a file system holds.
    char newName[SAL_FIND_NAME_U8];
    WCHAR newNameW[MAX_PATH]; // the edited name is Unicode (feature 004): read as wide text
    newNameW[0] = 0;
    BOOL tooLong = GetWindowTextLengthW(hWnd) >= (int)_countof(newNameW);
    GetWindowTextW(hWnd, newNameW, _countof(newNameW));
    if (!tooLong && SalWToU8(newNameW, -1, newName, sizeof(newName)) == 0)
        tooLong = TRUE;
    // an older plug-in's QuickRename takes at most MAX_PATH - 1 bytes (feature 027)
    if (!tooLong && Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
        (int)strlen(newName) >= GetPluginFS()->SizeFor(_countof(newName), MAX_PATH))
        tooLong = TRUE;

    // lower the thread priority to "normal" (so operations don't overload the machine)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

    BOOL tryAgain = FALSE;
    BOOL mayChange = FALSE;
    if (tooLong)
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        tryAgain = TRUE; // the edit line stays, with what was typed
    }
    else if (Is(ptDisk))
    {
        // If this is an in-place rename and the user didn't change the name, we shouldn't
        // attempt to rename it because the user might be on a CD-ROM or other read-only disk
        // and we would display the "Access is denied" error. The user has no mouse option
        // to cancel the operation, so they would have to press Escape.
        // Explorer behaves this way now.
        if (strcmp(f->Name + TreeNameSkip(f), newName) != 0) // feature 454: the row's own name
            RenameFileInternal(f, newName, &mayChange, &tryAgain);
    }
    else if (Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
             GetPluginFS()->IsServiceSupported(FS_SERVICE_QUICKRENAME)) // FS is in the panel
    {
        // open the standard dialog
        BOOL cancel;
        BOOL ret = GetPluginFS()->QuickRename(GetPluginFS()->GetPluginFSName(), 2, HWindow, *f, isDir, newName, _countof(newName), cancel);
        if (!ret && !cancel)
        {
            tryAgain = TRUE;
            SalSetWindowTextU8(hWnd, newName); // UTF-8 (feature 004) of any length (feature 528)
        }
        else
        {
            if (ret && !cancel) // operation completed successfully
            {
                SetNextFocusName(newName); // ensure focus of the new name after refresh
            }
        }
    }

    // raise the thread priority again, the operation has finished
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    // refresh of manually refreshed directories
    if (mayChange)
    {
        // change in the directory shown in the panel and if a directory was renamed, then also in subdirectories
        PostChangeOnItemFolder(f, isDir); // feature 454: the row's own folder in a tree
    }

    QuickRenameWindow.SetCloseEnabled(TRUE);
    if (!tryAgain)
    {
        QuickRenameEnd();
        //    if (wParam == VK_TAB)
        //    {
        //      BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        //      PostMessage(HWindow, WM_USER_RENAME_NEXT_ITEM, !shiftPressed, 0);
        //    }
        return TRUE;
    }
    else
    {
        SetFocus(QuickRenameWindow.HWindow);
        return FALSE;
    }
}

void CFilesWindow::KillQuickRenameTimer()
{
    if (QuickRenameTimer != 0)
    {
        KillTimer(GetListBoxHWND(), QuickRenameTimer);
        QuickRenameTimer = 0;
    }
}

//****************************************************************************
//
// CQuickRenameWindow
//

CQuickRenameWindow::CQuickRenameWindow()
    : CWindow(ooStatic, TRUE /*unicodeWnd: the edited name is Unicode (feature 004)*/)
{
    FilesWindow = NULL;
    CloseEnabled = TRUE;
    SkipNextCharacter = FALSE;
}

void CQuickRenameWindow::SetPanel(CFilesWindow* filesWindow)
{
    FilesWindow = filesWindow;
}

void CQuickRenameWindow::SetCloseEnabled(BOOL closeEnabled)
{
    CloseEnabled = closeEnabled;
}

BOOL CQuickRenameWindow::GetCloseEnabled()
{
    return CloseEnabled;
}

LRESULT
CQuickRenameWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_CHAR:
    {
        if (SkipNextCharacter)
        {
            SkipNextCharacter = FALSE; // prevent a beep
            return FALSE;
        }

        if (wParam == VK_ESCAPE || wParam == VK_RETURN /*|| wParam == VK_TAB*/)
        {
            FilesWindow->HandeQuickRenameWindowKey(wParam);
            return 0;
        }
        break;
    }

    case WM_KEYDOWN:
    {
        if (wParam == 'A')
        {
            // since Windows Vista, SelectAll works by default, so we leave select-all to them
            if (!WindowsVistaAndLater)
            {
                BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
                BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (controlPressed && !shiftPressed && !altPressed)
                {
                    SendMessage(HWindow, EM_SETSEL, 0, -1);
                    SkipNextCharacter = TRUE; // prevent a beep
                    return 0;
                }
            }
        }
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "../../common/salnameorder.h" // feature 208: "the same name" by the file system's rule

// ****************************************************************************
//
// CRenameScriptEntry
//

struct CRenameScriptEntry
{
    CSourceFile* Source;
    char* NewName;
    char* NewPart;
    int Blocks : 28;            // script construction: index of an item depending on this one
                                // script processing: the following item depends on this entry
    unsigned int Overwrite : 1; // the user confirmed overwriting the existing file

    // helper variables for building the script
    unsigned int Skip : 1;    // will not be renamed
    unsigned int Done : 1;    // the item has already been added to the script
    unsigned int Blocked : 1; // the item depends on another item

    CRenameScriptEntry()
    {
        Source = NULL;
        NewName = NULL;
        Blocks = -1;
        Overwrite = 0;
        Skip = 0;
        Done = 0;
        Blocked = 0;
    }
    ~CRenameScriptEntry()
    {
        if (NewName)
            free(NewName);
    }
    // feature 208: by the file system's rule (092) - the code-page StrICmp folded no letter of a
    // UTF-8 name: a case change "Zluty" -> "zluty" (Z-caron) was not found among the renamed files
    // and the file itself was offered for overwriting; two spellings of one name were no duplicate
    static int __cdecl CompareOldNames(const void* elem1, const void* elem2)
    {
        return SalNameOrderCompareCI(((CRenameScriptEntry*)elem1)->Source->FullName, -1,
                                     ((CRenameScriptEntry*)elem2)->Source->FullName, -1);
    }
    static int __cdecl CompareOldName(const void* key, const void* elem2)
    {
        return SalNameOrderCompareCI((const char*)key, -1, ((CRenameScriptEntry*)elem2)->Source->FullName, -1);
    }
    static int __cdecl CompareNewNames(const void* elem1, const void* elem2)
    {
        if (((CRenameScriptEntry*)elem1)->NewName && ((CRenameScriptEntry*)elem2)->NewName)
        {
            return SalNameOrderCompareCI(((CRenameScriptEntry*)elem1)->NewName, -1,
                                         ((CRenameScriptEntry*)elem2)->NewName, -1);
        }
        else
        {
            if (((CRenameScriptEntry*)elem1)->NewName)
                return 1;
            if (((CRenameScriptEntry*)elem2)->NewName)
                return -1;
            return 0;
        }
    }
};

// ****************************************************************************
//
// CUndoStackEntry
//

CUndoStackEntry::CUndoStackEntry(char* source, char* target, CSourceFile* renamedFile,
                                 BOOL isDir, BOOL blocks)
{
    CALL_STACK_MESSAGE_NONE
    Source = SG->DupStr(source);
    if (target)
        Target = SG->DupStr(target);
    else
        Target = NULL;
    RenamedFile = renamedFile;
    IsDir = isDir ? 1 : 0;
    Blocks = blocks ? 1 : 0;
    Independent = 0;
}

CUndoStackEntry::~CUndoStackEntry()
{
    CALL_STACK_MESSAGE_NONE
    if (Source)
        free(Source);
    if (Target)
        free(Target);
}

// ****************************************************************************
//
// CRenamerDialog
//

void CRenamerDialog::Rename(BOOL validate)
{
    CALL_STACK_MESSAGE2("CRenamerDialog::Rename(%d)", validate);
    Progress = NULL;

    CRenameScriptEntry* script;
    int count;
    BOOL somethingToDo;
    if (BuildScript(script, count, validate, somethingToDo))
    {
        if (validate || !somethingToDo)
        {
            if (Progress)
            {
                EnableWindow(HWindow, TRUE);
                DestroyWindow(Progress->HWindow);
            }
            if (validate)
            {
                SG->SalMessageBox(HWindow, LoadStrU8(IDS_VALIDATEOK),
                                  LoadStrU8(IDS_PLUGINNAME), MB_ICONINFORMATION);
            }
            else
            {
                delete[] script;
                SG->SalMessageBox(HWindow, LoadStrU8(IDS_NOTTODO),
                                  LoadStrU8(IDS_PLUGINNAME), MB_ICONINFORMATION);
            }
            return;
        }

        Errors = FALSE;
        // always clear the undo stack
        // if (ProcessRenamed)
        // {
        RenamedFiles.DestroyMembers();
        UndoStack.DestroyMembers();
        // }

        ExecuteScript(script, count);

        delete[] script;

        NotRenamedFiles.DestroyMembers();
        if (Errors || count < SourceFiles.Count)
        {
            SG->SalMessageBox(HWindow, LoadStrU8(IDS_SOMEERRORS),
                              LoadStrU8(IDS_PLUGINNAME), MB_ICONINFORMATION);
            int i;
            for (i = 0; i < SourceFiles.Count; i++)
                if (SourceFiles[i]->State == 0)
                    NotRenamedFiles.Add(new CSourceFile(SourceFiles[i]));

            ProcessRenamed = FALSE;
            ProcessNotRenamed = TRUE;
        }
        else
        {
            ProcessRenamed = TRUE;
            ProcessNotRenamed = FALSE;
            strcpy(DefMask, "*.*");
            ResetOptions(TRUE);
        }

        if (RenamerOptions.Spec == rsFullPath)
        {
            Root[0] = 0;
            RootLen = 0;
        }

        ReloadSourceFiles();
    }

    if (Progress)
    {
        EnableWindow(HWindow, TRUE);
        DestroyWindow(Progress->HWindow);
    }

    if (MinBeepWhenDone && IsIconic(HWindow))
        MessageBeep(0);
}

BOOL CRenamerDialog::BuildScript(CRenameScriptEntry*& script, int& count,
                                 BOOL validate, BOOL& somethingToDo)
{
    CALL_STACK_MESSAGE4("CRenamerDialog::BuildScript(, %d, %d, %d)", count,
                        validate, somethingToDo);
    BOOL ret = FALSE;
    CRenameScriptEntry* tmpScript = NULL;
    script = NULL;
    // feature 282: on the heap, the longest path in UTF-8 - char[MAX_PATH] refused every new name of
    // 260+ bytes (90 CJK letters) as "Expanded string is too large"
    char* newName = NULL;
    char* newPart;
    BOOL skip;
    BOOL skipAllLongNames = FALSE,
         skipAllBadNames = FALSE,
         skipAllDuplicateNames = FALSE,
         skipDifferentDirRoots = FALSE;
    SkipAllFileDir = FALSE;
    SkipAllDependingNames = FALSE;
    Silent = ::Silent;
    somethingToDo = FALSE;
    int i = 0;
    BOOL usrBreak = FALSE;

    // set the options
    CRenamer renamer(Root, RootLen);
    if (!ManualMode && !renamer.SetOptions(&RenamerOptions))
    {
        int error, errorPos1, errorPos2;
        CRenamerErrorType errorType;
        renamer.GetError(error, errorPos1, errorPos2, errorType);
        Error(error);
        int id;
        switch (errorType)
        {
        case retNewName:
            id = IDC_NEWNAME;
            break;
        case retBMSearch:
            id = IDC_SEARCH;
            break;
        case retRegExp:
            id = IDC_SEARCH;
            break;
        case retReplacePattern:
            id = IDC_REPLACE;
            break;
        default:
            id = -1;
            break;
        }
        if (id != -1)
        {
            HWND ctrl = GetDlgItem(HWindow, id);
            HWND wnd = GetFocus();
            while (wnd != NULL && wnd != ctrl)
                wnd = GetParent(wnd);
            if (wnd == NULL) // focus only if the control is not an ancestor of GetFocus
            {                // such as the edit line in a combo box
                SendMessage(HWindow, WM_NEXTDLGCTL, (WPARAM)ctrl, TRUE);
            }
            SendMessage(ctrl, CB_SETEDITSEL, 0, MAKELONG(errorPos1, errorPos2));
        }
        goto LBUILD_SCRIPT_ERROR;
    }

    newName = (char*)malloc(REN_MAX_NAME);
    if (newName == NULL)
    {
        Error(IDS_LOWMEM);
        goto LBUILD_SCRIPT_ERROR;
    }

    // create the progress dialog
    Progress = new CProgressDialog(HWindow);
    Progress->Create();
    EnableWindow(HWindow, FALSE);
    Progress->SetText(LoadStrU8(IDS_PREPARING));
    Progress->EmptyMessageLoop();

    // create the helper script
    tmpScript = new CRenameScriptEntry[SourceFiles.Count];
    for (i = 0; i < SourceFiles.Count; i++)
    {
        tmpScript[i].Source = SourceFiles[i];
        // create a new name
        int l = ManualMode ? GetManualModeNewName(SourceFiles[i], i, newName, REN_MAX_NAME, newPart) : renamer.Rename(SourceFiles[i], i, newName, REN_MAX_NAME, &newPart);
        if (l < 0)
        {
            // feature 529: a regular expression that could not finish shows its own error
            int err = !ManualMode && renamer.GetExecError() != 0 ? renamer.GetExecError() : IDS_EXP_SMALLBUFFER;
            FileError(HWindow, SourceFiles[i]->FullName, err,
                      FALSE, &skip, &skipAllLongNames, IDS_ERROR);
            if (!skip)
                goto LBUILD_SCRIPT_ERROR;
            tmpScript[i].Skip = 1;
            continue;
        }
        // verify the correctness of the name
        if (!ValidateFileName(newPart, l, RenamerOptions.Spec, &skip, &skipAllBadNames))
        {
            if (!skip)
                goto LBUILD_SCRIPT_ERROR;
            tmpScript[i].Skip = 1;
            continue;
        }
        CutTrailingDots(newPart, l, RenamerOptions.Spec);
        tmpScript[i].NewName = SG->DupStr(newName);
        tmpScript[i].NewPart = tmpScript[i].NewName + (newPart - newName);
        somethingToDo = somethingToDo || strcmp(SourceFiles[i]->FullName, newName);
    }

    // remove duplicate names
    qsort(tmpScript, SourceFiles.Count, sizeof(*tmpScript), CRenameScriptEntry::CompareNewNames);
    for (i = 1; i < SourceFiles.Count; i++)
        if (!tmpScript[i - 1].Skip && !tmpScript[i].Skip &&
            SalNameOrderCompareCI(tmpScript[i - 1].NewName, -1, tmpScript[i].NewName, -1) == 0)
        {
            FileError(HWindow, tmpScript[i].NewName, IDS_DUPLICATENAME,
                      FALSE, &skip, &skipAllDuplicateNames, IDS_ERROR);
            if (!skip)
                goto LBUILD_SCRIPT_ERROR;
            tmpScript[i - 1].Skip = 1;
            do
                tmpScript[i].Skip = 1;
            while (++i < SourceFiles.Count &&
                   SalNameOrderCompareCI(tmpScript[i - 1].NewName, -1, tmpScript[i].NewName, -1) == 0);
            continue;
        }

    // sort the script by the original name (for binary search)
    qsort(tmpScript, SourceFiles.Count, sizeof(*tmpScript), CRenameScriptEntry::CompareOldNames);

    // test the helper script for correctness
    for (i = 0; i < SourceFiles.Count; i++)
    {
        if (!tmpScript[i].Skip)
        {
            // verify that directories share the same root (we cannot handle recursive directory copies)
            if (tmpScript[i].Source->IsDir &&
                !SG->HasTheSameRootPath(tmpScript[i].Source->FullName, tmpScript[i].NewName))
            {
                FileError(HWindow, tmpScript[i].Source->FullName, IDS_DIRNOTSAMEROOT,
                          FALSE, &skip, &skipDifferentDirRoots, IDS_ERROR);
                if (!skip)
                    goto LBUILD_SCRIPT_ERROR;
                tmpScript[i].Skip = 1;
                continue;
            }
            // verify that target names do not exist and request overwrite confirmation
            DWORD attr = SG->SalGetFileAttributes(tmpScript[i].NewName);
            // feature 199: a name that is only another file's short (8.3) name does not exist for the
            // rename (MoveOneFile moves that file aside); it was offered for overwriting - and deleted
            char clashLongName[3 * MAX_PATH];
            if (attr != 0xFFFFFFFF && TargetIsOnlyShortNameOfOther(tmpScript[i].NewName, clashLongName, sizeof(clashLongName)))
                attr = 0xFFFFFFFF;
            // feature 206: nor does a name whose folder is only another folder's short name (the rename
            // makes that folder of its own) - "LONGDI~1\x.txt" offered "longdirname\x.txt" for overwriting
            if (attr != 0xFFFFFFFF && RenamerOptions.Spec == rsRelativePath && // as CheckAndCreateDirectory
                FolderPartIsShortNameOfOther(tmpScript[i].NewName, Root, RootLen))
                attr = 0xFFFFFFFF;
            if (attr != 0xFFFFFFFF)
            {
                if ((attr & FILE_ATTRIBUTE_DIRECTORY) ||
                    !(Silent & (SILENT_OVERWRITE_FILE_EXIST | SILENT_SKIP_FILE_EXIST)) ||
                    (attr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) &&
                        !(Silent & (SILENT_OVERWRITE_FILE_SYSHID | SILENT_SKIP_FILE_SYSHID)))
                {
                    // the new name is not among the files that will be renamed
                    if (!bsearch(tmpScript[i].NewName, tmpScript, SourceFiles.Count,
                                 sizeof(*tmpScript), CRenameScriptEntry::CompareOldName))
                    {
                        if (attr & FILE_ATTRIBUTE_DIRECTORY) // cannot overwrite a directory
                        {
                            FileError(HWindow, tmpScript[i].Source->FullName,
                                      tmpScript[i].Source->IsDir ? IDS_DIRDIR : IDS_FILEDIR,
                                      FALSE, &skip, &SkipAllFileDir, IDS_ERROR);
                            if (!skip)
                                goto LBUILD_SCRIPT_ERROR;
                            tmpScript[i].Skip = 1;
                            continue;
                        }
                        if (!FileOverwrite(HWindow, tmpScript[i].NewName, NULL,
                                           tmpScript[i].Source->FullName, NULL, attr,
                                           IDS_CNFRM_SHOVERWRITE, IDS_OVEWWRITETITLE, &skip, &Silent))
                        {
                            if (!skip)
                                goto LBUILD_SCRIPT_ERROR;
                            tmpScript[i].Skip = 1;
                            continue;
                        }
                        tmpScript[i].Overwrite = 1;
                    }
                }
                else
                {
                    if (Silent & SILENT_SKIP_FILE_EXIST)
                    {
                        tmpScript[i].Skip = 1;
                        continue;
                    }
                    if ((attr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) &&
                        (Silent & SILENT_SKIP_FILE_SYSHID))
                    {
                        tmpScript[i].Skip = 1;
                        continue;
                    }
                    tmpScript[i].Overwrite = 1;
                }
            }
        }
        if ((usrBreak = Progress->Update(min((i + 1) * 1000 / SourceFiles.Count, 990))) != 0)
            goto LBUILD_SCRIPT_ERROR;
    }

    // find the optimal order for performing the rename operation
    // and create the script according to which we will rename
    if (!validate)
        script = new CRenameScriptEntry[SourceFiles.Count];
    count = 0;
    int skipped;
    skipped = 0;
    for (i = 0; i < SourceFiles.Count; i++) // detect dependency chains
    {
        if (tmpScript[i].Skip)
            skipped++;
        else
        {
            CRenameScriptEntry* blocker = (CRenameScriptEntry*)bsearch(
                tmpScript[i].NewName, tmpScript, SourceFiles.Count, sizeof(*tmpScript),
                CRenameScriptEntry::CompareOldName);
            if (blocker && blocker != tmpScript + i)
            {
                blocker->Blocks = i;
                tmpScript[i].Blocked = 1;
            }
        }
    }
    for (i = 0; i < SourceFiles.Count; i++) // build the script
    {
        // find the start of the dependency chain and add its members
        // to the script
        if (!tmpScript[i].Skip && !tmpScript[i].Done && !tmpScript[i].Blocked)
        {
            int prev = i;
            do
            {
                if (!validate)
                {
                    script[count].Source = tmpScript[prev].Source;
                    script[count].NewName = tmpScript[prev].NewName;
                    script[count].NewPart = tmpScript[prev].NewPart;
                    script[count].Blocks = tmpScript[prev].Blocks != -1;
                    script[count].Overwrite = tmpScript[prev].Overwrite;
                    tmpScript[prev].NewName = NULL;
                }
                tmpScript[prev].Done = 1;
                count++;
                prev = tmpScript[prev].Blocks;
            } while (prev != -1);
        }
    }

    // if there are items that cannot be renamed, display them
    if (count < SourceFiles.Count - skipped)
    {
        for (i = 0; i < SourceFiles.Count; i++)
        {
            if (!tmpScript[i].Skip && !tmpScript[i].Done)
            {
                FileError(HWindow, tmpScript[i].Source->FullName, IDS_DEPENDENCE,
                          FALSE, &skip, &SkipAllDependingNames, IDS_ERROR);
                if (!skip)
                    goto LBUILD_SCRIPT_ERROR;
            }
        }
    }

    ret = TRUE; // if we got here, everything is OK
    Progress->Update(1000);

LBUILD_SCRIPT_ERROR:

    if (!ret && !usrBreak)
    {
        // focus the item with the error
        ListView_SetItemState(Preview->HWindow, i,
                              LVIS_FOCUSED | LVIS_SELECTED,
                              LVIS_FOCUSED | LVIS_SELECTED);
        ListView_EnsureVisible(Preview->HWindow, i, FALSE);

        // position the cursor on the line with the error
        if (ManualMode)
        {
            // feature 529: the start of the real line (a long line wraps into several display lines)
            int charIndex = ManualLines.Load(ManualEdit->HWindow) ? ManualLines.GetLineStart(i) : -1;
            if (charIndex >= 0)
            {
                HWND wnd = GetFocus();
                if (wnd != ManualEdit->HWindow)
                {
                    if (Progress) // so the focus can be set to the edit control
                    {
                        EnableWindow(HWindow, TRUE);
                        DestroyWindow(Progress->HWindow);
                        Progress = NULL;
                    }

                    SendMessage(HWindow, WM_NEXTDLGCTL, (WPARAM)ManualEdit->HWindow, TRUE);
                }
                SendMessage(ManualEdit->HWindow, EM_SETSEL, charIndex, charIndex);
                SendMessage(ManualEdit->HWindow, EM_SCROLLCARET, 0, 0);
            }
        }
    }

    if (tmpScript)
        delete[] tmpScript;
    if (!ret && script)
        delete[] script;
    free(newName);

    return ret;
}

int CRenamerDialog::GetManualModeNewName(CSourceFile* file, int index, char* newName, int newNameSize, char*& newPart)
{
    CALL_STACK_MESSAGE_NONE
    // feature 282: into 'newNameSize' bytes (REN_MAX_NAME); the folder part only when it fits
    int pathLen = 0;
    switch (RenamerOptions.Spec)
    {
    case rsFileName:
    {
        pathLen = (int)(file->Name - file->FullName);
        if (pathLen + 2 > newNameSize)
            return -1; // does not fit: refused as too large, never cut
        memcpy(newName, file->FullName, pathLen);
        break;
    }
    case rsRelativePath:
    {
        pathLen = RootLen;
        if (pathLen + 3 > newNameSize)
            return -1;
        memcpy(newName, Root, pathLen);
        if (newName[pathLen - 1] != '\\')
            newName[pathLen++] = '\\';
        break;
    }
    case rsFullPath:
        break;
    }
    newName += pathLen;
    newPart = newName;

    // feature 529: the real line 'index' (a line longer than 1,024 units wraps into display lines,
    // EM_GETLINE read only its first part); Validate read the text just before the rename
    if (!ManualLines.Load(ManualEdit->HWindow))
    {
        *newName = 0;
        return -1; // no memory for the text: refused, nothing renamed
    }
    // feature 104: the line is read as UTF-16 and stored as UTF-8 (the names' encoding);
    // EM_GETLINE A gave the code-page form of the edit's text - '?' or a best-fit look-alike
    // for a typed name, the raw bytes of an untouched one. The limit is in BYTES now: a
    // name whose UTF-8 form does not fit is the "too small buffer" error, never cut.
    int l = ManualLines.GetLineU8(index, newName, newNameSize - pathLen);
    if (l == -2)
        return 0; // a missing line: an empty name (cannot happen - Validate counts the lines)
    // feature 282 (review 1): longer than the longest path - refused, nothing made on disk
    if (l >= 0 && !RenNameFitsPath(RenamerOptions.Spec, file, Root, RootLen, newName, l))
        return -1;
    return l;
}

void CRenamerDialog::ExecuteScript(CRenameScriptEntry* script, int count)
{
    CALL_STACK_MESSAGE2("CRenamerDialog::ExecuteScript(, %d)", count);
    BOOL skip;
    SkipAllOverwrite = SkipAllMove = SkipAllDeleteErr = SkipAllBadWrite =
        SkipAllBadRead = SkipAllOpenOut = SkipAllOpenIn =
            SkipAllDirChangeCase = SkipAllCreateDir = FALSE;
    SkipAllSameFile = FALSE; // feature 103

    Progress->SetText(LoadStrU8(IDS_RENAMING));

    // perform the rename
    BOOL blocked = FALSE;
    BOOL success = TRUE;
    int i;
    for (i = 0; i < count; i++)
    {
        if (success || !blocked)
        {
            success = MoveOneFile(script[i].Source->FullName, script[i].NewName, script[i].NewPart,
                                  script[i].Overwrite, script[i].Source->IsDir, skip);
        }
        else
        {
            FileError(HWindow, script[i].Source->FullName, IDS_DEPENDENCE,
                      FALSE, &skip, &SkipAllDependingNames, IDS_ERROR);
        }
        if (success)
        {
            if (RemoveSourcePath)
            {
                // feature 207: on the heap - the source's full name may have 260+ bytes of UTF-8 (it
                // overran char dir[MAX_PATH]); without memory the empty folders simply stay
                char* dir = SG->DupStr(script[i].Source->FullName);
                if (dir != NULL)
                {
                    do
                    {
                        SG->CutDirectory(dir);
                        SG->ClearReadOnlyAttr(dir);   // so it can be deleted
                    } while (RemoveDirectoryU8(dir)); // the paths are UTF-8 -> W API
                    free(dir);
                }
            }
            script[i].Source->State = 1;
            CSourceFile* f = new CSourceFile(script[i].Source, script[i].NewName);
            RenamedFiles.Add(f);
            UndoStack.Add(new CUndoStackEntry(script[i].NewName, script[i].Source->FullName,
                                              f, script[i].Source->IsDir, blocked));
        }
        else
        {
            Errors = TRUE;
            if (!skip)
                return;
        }
        blocked = script[i].Blocks;
        if (Progress->Update((i + 1) * 1000 / count))
        {
            Errors = TRUE;
            break;
        }
    }
}

void CRenamerDialog::Undo()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::Undo()");
    Undoing = TRUE;
    SkipAllOverwrite = SkipAllMove = SkipAllDeleteErr = SkipAllBadWrite =
        SkipAllBadRead = SkipAllOpenOut = SkipAllOpenIn =
            SkipAllDirChangeCase = SkipAllCreateDir = SkipAllFileDir =
                SkipAllDependingNames = SkipAllRemoveDir = FALSE;
    SkipAllSameFile = FALSE; // feature 103

    // create the progress dialog
    Progress = new CProgressDialog(HWindow);
    Progress->Create();
    EnableWindow(HWindow, FALSE);
    Progress->SetText(LoadStrU8(IDS_UNDOING));
    Progress->EmptyMessageLoop();

    int total = UndoStack.Count;
    int done = 0;
    BOOL skip;
    BOOL blocked = FALSE;
    BOOL success = TRUE;
    BOOL pathSuccess = TRUE;
    int i;
    for (i = UndoStack.Count - 1; i >= 0; i--, done++)
    {
        CUndoStackEntry* entry = UndoStack[i];
        if (entry->RenamedFile)
        {
            if (Progress->Update(done * 1000 / total))
                break;

            // undo move file
            if (success || !blocked)
            {
                success = MoveOneFile(entry->Source, entry->Target, entry->Target,
                                      FALSE, entry->IsDir, skip);
            }
            else
            {
                FileError(HWindow, entry->Source, IDS_DEPENDENCE,
                          FALSE, &skip, &SkipAllDependingNames, IDS_ERROR);
            }
            if (success)
            {
                int j;
                for (j = RenamedFiles.Count - 1; j >= 0; j--)
                {
                    if (RenamedFiles[j] == entry->RenamedFile)
                    {
                        RenamedFiles.Detach(j);
                        NotRenamedFiles.Add(entry->RenamedFile->SetName(entry->Target));
                        break;
                    }
                }
                UndoStack.Delete(i);
            }
            else
            {
                if (!skip)
                    goto LUNDONE;
            }
            blocked = entry->Blocks;
            pathSuccess = success;
        }
        else
        {
            if (Progress->Update(done * 1000 / total))
            {
                if (pathSuccess)
                    entry->Independent = 1; // to allow continuing later
                break;
            }

            // clean up the path only when the file was successfully removed
            if (pathSuccess || entry->Independent)
            {
                if (entry->Target)
                {
                    // undo change directory case
                    while (1)
                    {
                        pathSuccess = SG->SalMoveFile(entry->Source, entry->Target, NULL);
                        if (pathSuccess)
                        {
                            UndoStack.Delete(i);
                            break;
                        }

                        if (!FileError(HWindow, entry->Source, IDS_DIRCASEERROR,
                                       TRUE, &skip, &SkipAllDirChangeCase, IDS_ERROR))
                        {
                            entry->Independent = 1; // to allow continuing later
                            if (!skip)
                                goto LUNDONE;
                            break;
                        }
                    }
                }
                else
                {
                    // undo create directory
                    while (1)
                    {
                        pathSuccess = RemoveDirectoryU8(entry->Source); // the paths are UTF-8 -> W API
                        if (pathSuccess)
                        {
                            UndoStack.Delete(i);
                            break;
                        }

                        if (!FileError(HWindow, entry->Source, IDS_REMOVEDIR,
                                       TRUE, &skip, &SkipAllRemoveDir, IDS_ERROR))
                        {
                            entry->Independent = 1; // to allow continuing later
                            if (!skip)
                                goto LUNDONE;
                            break;
                        }
                    }
                }
            }
        }
    }

    Progress->Update(done * 1000 / total);

LUNDONE:

    EnableWindow(HWindow, TRUE);
    DestroyWindow(Progress->HWindow);
    Undoing = FALSE;

    if (NotRenamedFiles.Count)
    {
        ProcessRenamed = FALSE;
        ProcessNotRenamed = TRUE;
    }
    ReloadSourceFiles();
}

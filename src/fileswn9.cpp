// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include <shlwapi.h>
#undef PathIsPrefix // otherwise collision with CSalamanderGeneral::PathIsPrefix

#include "cfgdlg.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "stswnd.h"
#include "filesbox.h"
#include "dialogs.h"
#include "snooper.h"
#include "pack.h"
#include "shellib.h"
#include "salexactpath.h" // feature 542
#include "cache.h"
#include "salheapstr.h" // feature 095
#include "salfileurl.h" // feature 520
extern "C"
{
#include "shexreg.h"
}
#include "salshlib.h"

// !!! do not use StdColumnsPrivate directly, use GetStdColumn()
CColumDataItem StdColumnsPrivate[STANDARD_COLUMNS_COUNT] =
    {
        // Flag,                  Name,                    Description,             GetText function,   Sort, Left, ID
        /*0*/ {0, IDS_COLUMN_NAME_NAME, IDS_COLUMN_DESC_NAME, NULL, 1, 1, COLUMN_ID_NAME},
        /*1*/ {VIEW_SHOW_EXTENSION, IDS_COLUMN_NAME_EXT, IDS_COLUMN_DESC_EXT, NULL, 1, 1, COLUMN_ID_EXTENSION},
        /*2*/ {VIEW_SHOW_DOSNAME, IDS_COLUMN_NAME_DOSNAME, IDS_COLUMN_DESC_DOSNAME, InternalGetDosName, 0, 1, COLUMN_ID_DOSNAME},
        /*3*/ {VIEW_SHOW_SIZE, IDS_COLUMN_NAME_SIZE, IDS_COLUMN_DESC_SIZE, InternalGetSize, 1, 0, COLUMN_ID_SIZE},
        /*4*/ {VIEW_SHOW_TYPE, IDS_COLUMN_NAME_TYPE, IDS_COLUMN_DESC_TYPE, InternalGetType, 0, 1, COLUMN_ID_TYPE},
        /*5*/ {VIEW_SHOW_DATE, IDS_COLUMN_NAME_DATE, IDS_COLUMN_DESC_DATE, NULL /* see below */, 1, 0, COLUMN_ID_DATE},
        /*6*/ {VIEW_SHOW_TIME, IDS_COLUMN_NAME_TIME, IDS_COLUMN_DESC_TIME, NULL /* see below */, 1, 0, COLUMN_ID_TIME},
        /*7*/ {VIEW_SHOW_ATTRIBUTES, IDS_COLUMN_NAME_ATTR, IDS_COLUMN_DESC_ATTR, InternalGetAttr, 1, 0, COLUMN_ID_ATTRIBUTES},
        /*8*/ {VIEW_SHOW_DESCRIPTION, IDS_COLUMN_NAME_DESC, IDS_COLUMN_DESC_DESC, InternalGetDescr, 0, 1, COLUMN_ID_DESCRIPTION},
};

CColumDataItem* GetStdColumn(int i, BOOL isDisk)
{
    if (i == 5 /* date */)
        StdColumnsPrivate[5].GetText = isDisk ? InternalGetDateOnlyForDisk : InternalGetDate; // on disk we use 1.1.1602 0:00:00.000 as an empty value (blank spot in the panel column)
    else
    {
        if (i == 6 /* time */)
            StdColumnsPrivate[6].GetText = isDisk ? InternalGetTimeOnlyForDisk : InternalGetTime; // on disk we use 1.1.1602 0:00:00.000 as an empty value (blank spot in the panel column)
    }
    return &StdColumnsPrivate[i];
}

BOOL CFilesWindow::ParsePath(char* path, int& type, BOOL& isDir, char*& secondPart,
                             const char* errorTitle, char* nextFocus, int* error, int pathBufSize,
                             const char* relBase, int nextFocusSize)
{
    CALL_STACK_MESSAGE3("CFilesWindow::ParsePath(%s, , , , %s, ,)", path, errorTitle);

    const char* curArchivePath = NULL;
    CSalMaxPathBuffer curPath;
    if (curPath.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        type = -1;
        isDir = FALSE;
        secondPart = NULL;
        if (nextFocus != NULL)
            nextFocus[0] = 0;
        if (error != NULL)
            *error = SPP_WINDOWSPATHERROR;
        return FALSE;
    }
    if (relBase != NULL && Is(ptDisk) && strlen(relBase) < SAL_MAX_PATH_UTF8)
        strcpy(curPath, relBase); // feature 454: the items' own folder in a tree
    else
        GetGeneralPath(curPath, SAL_MAX_PATH_UTF8);
    if (Is(ptZIPArchive))
    {
        SalPathAddBackslash(curPath, SAL_MAX_PATH_UTF8);
        curArchivePath = GetZIPArchive();
    }

    CPackAnsweringHere answering(path); // feature 559: a server that does not answer can be given up
    return SalParsePath(HWindow, path, type, isDir, secondPart, errorTitle, nextFocus,
                        Is(ptDisk) || Is(ptZIPArchive), curPath, curArchivePath, error, pathBufSize, nextFocusSize) &&
           !CSalAnswering::IsGivenUp(); // cancelled, although the server has answered then
}

int CFilesWindow::GetPanelCode()
{
    CALL_STACK_MESSAGE_NONE
    return (MainWindow != NULL && MainWindow->LeftPanel == this) ? PANEL_LEFT : PANEL_RIGHT;
}

void CFilesWindow::ClearPluginFSFromHistory(CPluginFSInterfaceAbstract* fs)
{
    CALL_STACK_MESSAGE_NONE
    int i; // feature 078: every tab's history may remember the interface
    for (i = 0; i < Tabs.Count(); i++)
    {
        CPanelTab* tab = Tabs.At(i);
        if (tab != NULL && tab->PathHistory != NULL)
            tab->PathHistory->ClearPluginFSFromHistory(fs);
    }
    for (i = 0; i < Tabs.Closed.Count; i++) // feature 312: a closed tab's history may remember it too
    {
        CPanelTab* tab = Tabs.Closed[i];
        if (tab != NULL && tab->PathHistory != NULL)
            tab->PathHistory->ClearPluginFSFromHistory(fs);
    }
    if (PathHistory != NULL && (Tabs.Active() == NULL || Tabs.Active()->PathHistory != PathHistory))
        PathHistory->ClearPluginFSFromHistory(fs);
}

BOOL SafeInvokeCommand(IContextMenu2* menu, CMINVOKECOMMANDINFO& ici)
{
    CALL_STACK_MESSAGE_NONE

    // temporarily lower thread's priority to prevent a confused shell extension from hogging the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    BOOL ret = FALSE;
    __try
    {
        ret = menu->InvokeCommand(&ici) == S_OK;
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 6))
    {
        ICExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);
    return ret;
}

BOOL CFilesWindow::ClipboardPaste(BOOL onlyLinks, BOOL onlyTest, const char* pastePath)
{
    CALL_STACK_MESSAGE4("CFilesWindow::ClipboardPaste(%d, %d, %s)", onlyLinks, onlyTest, pastePath);
    // feature 454 (FR-033): in a tree a paste without a given folder goes into the focused folder,
    // or the focused file's folder; a path that does not fit is refused (never cut, never the root)
    CSalHeapString treePastePath; // allocated only in a tree (this runs at idle too, to update the commands)
    if (pastePath == NULL && IsTreeActive())
    {
        if (!treePastePath.Copy("", SAL_MAX_PATH_UTF8 - 1))
        {
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
        if (!TreeTargetFolder(treePastePath.Get(), treePastePath.Size()))
        {
            if (!onlyTest)
                SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE),
                              MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        pastePath = treePastePath.Get();
    }
    IDataObject* dataObj;
    BOOL files = FALSE;       // check whether the clipboard data are files at all
    BOOL filesOnClip = FALSE; // check if there is our data on the clipboard for pasting files/directories
                              //  TRACE_I("CFilesWindow::ClipboardPaste() called: " << (onlyLinks ? "links " : "") <<
                              //          (onlyTest ? "test " : "") << (pastePath != NULL ? pastePath : "(null)"));
    if (OleGetClipboard(&dataObj) == S_OK && dataObj != NULL)
    {
        if (!onlyLinks && !onlyTest && IsFakeDataObject(dataObj, NULL, NULL, 0) && SalShExtSharedMemView != NULL)
        { // Salamander "fake" data object on the clipboard -> paste files/directories from the archive
            BOOL pasteFromOurData = FALSE;
            if (SalShExtLockSharedMem()) // feature 495: bounded; busy = not our paste
            {
                if (SalShExtSharedMemView->DoPasteFromSalamander &&
                    SalShExtSharedMemView->SalamanderMainWndPID == GetCurrentProcessId() &&
                    SalShExtSharedMemView->SalamanderMainWndTID == GetCurrentThreadId() &&
                    SalShExtSharedMemView->PastedDataID == SalShExtPastedData.GetDataID())
                {
                    pasteFromOurData = TRUE;
                    SalShExtSharedMemView->ClipDataObjLastGetDataTime = GetTickCount() - 60000; // probably no longer needed on W2K+: set last GetData() time one minute back to ensure smooth Release of the data object
                }
                ReleaseMutex(SalShExtSharedMemMutex);
            }

            if (pasteFromOurData)
            {
                DWORD pasteEffect = 0;
                if (OpenClipboard(HWindow))
                {
                    HANDLE handle = GetClipboardData(RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT));
                    if (handle != NULL)
                    {
                        DWORD* effect = (DWORD*)HANDLES(GlobalLock(handle));
                        if (effect != NULL)
                        {
                            pasteEffect = *effect;
                            HANDLES(GlobalUnlock(handle));
                        }
                    }
                    CloseClipboard();
                }
                else
                    TRACE_E("OpenClipboard() has failed!");
                SalShExtPastedData.SetLock(TRUE);
                dataObj->Release(); // one instance still remains on the clipboard
                pasteEffect &= DROPEFFECT_COPY | DROPEFFECT_MOVE;
                if (pasteEffect == DROPEFFECT_COPY || pasteEffect == DROPEFFECT_MOVE)
                {
                    // move clears the clipboard after itself (cut&paste), release the clipboard before launching
                    // the operation itself so other applications can use it for further data transfers
                    if (pasteEffect == DROPEFFECT_MOVE)
                        OleSetClipboard(NULL);

                    // perform the actual Paste operation
                    SalShExtPastedData.DoPasteOperation(pasteEffect == DROPEFFECT_COPY,
                                                        pastePath != NULL ? pastePath : GetPath());

                    FocusFirstNewItem = TRUE; // if it will be a single new file, let the focus find it
                    if (pasteEffect != DROPEFFECT_COPY)
                    {
                        IdleRefreshStates = TRUE;  // force state variable check on next Idle
                        IdleCheckClipboard = TRUE; // also enable clipboard checking
                    }
                }
                else
                    TRACE_E("Paste: unexpected paste-effect: " << pasteEffect);

                SalShExtPastedData.SetLock(FALSE);
                PostMessage(MainWindow->HWindow, WM_USER_SALSHEXT_TRYRELDATA, 0, 0); // after unlocking, perform data release if needed
                return TRUE;
            }
        }

        BOOL ownRutine = FALSE; // are we able to do it ourselves?
        BOOL haveHDrop = FALSE; // CF_HDROP present (feature 027: long-path paste takeover)
        IEnumFORMATETC* enumFormat;
        UINT cfIdList = RegisterClipboardFormat(CFSTR_SHELLIDLIST);
        UINT cfFileContent = RegisterClipboardFormat(CFSTR_FILECONTENTS);
        if (dataObj->EnumFormatEtc(DATADIR_GET, &enumFormat) == S_OK)
        {
            FORMATETC formatEtc;
            enumFormat->Reset();
            while (enumFormat->Next(1, &formatEtc, NULL) == S_OK)
            {
                if (formatEtc.cfFormat == cfIdList ||
                    formatEtc.cfFormat == cfFileContent && !onlyLinks) // file content (stored when copying from Windows Mobile (WinCE)) - cannot create shortcuts (not suitable for file content)
                {
                    files = TRUE;
                }
                if (formatEtc.cfFormat == CF_HDROP)
                    ownRutine = files = haveHDrop = TRUE;
            }
            enumFormat->Release();
        }

        BOOL ourClipDataObject = FALSE;
        DWORD effect = 0;
        if (ownRutine) // if there's a chance for our own handling, check if it's copy or move
        {
            DWORD dropEffect = 0;
            UINT cfPrefDrop = RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT);
            UINT cfSalDataObject = RegisterClipboardFormat(SALCF_IDATAOBJECT);
            if (onlyLinks || onlyTest)
                ownRutine = FALSE; // we cannot handle links and testing is unnecessary

            if (OpenClipboard(HWindow))
            {
                if (!onlyLinks && !onlyTest)
                {
                    HANDLE handle = GetClipboardData(cfPrefDrop);
                    if (handle != NULL)
                    {
                        DWORD* effectPtr = (DWORD*)HANDLES(GlobalLock(handle));
                        if (effectPtr != NULL)
                        {
                            dropEffect = *effectPtr;
                            HANDLES(GlobalUnlock(handle));
                        }
                    }
                }
                if (GetClipboardData(cfSalDataObject) != NULL)
                    ourClipDataObject = TRUE;
                else
                    ownRutine = FALSE; // if it is not our IDataObject, we won't perform our own operation
                CloseClipboard();
            }
            else
                TRACE_E("OpenClipboard() has failed!");

            if (!onlyLinks && !onlyTest && ownRutine)
            {
                effect = (dropEffect & (DROPEFFECT_COPY | DROPEFFECT_MOVE));
                if (effect == 0)
                    ownRutine = FALSE; // neither copy nor move - we do not support anything else
            }
        }
        filesOnClip = files && ourClipDataObject;

        // feature 027: foreign CF_HDROP (Explorer & co., no SALCF_IDATAOBJECT marker)
        // involving long paths -- the shell "paste" verb is MAX_PATH-bound, so run our
        // own long-path-capable engine instead; pastes where both the target and all
        // sources fit in MAX_PATH keep the legacy shell route unchanged
        if (!ownRutine && !ourClipDataObject && haveHDrop && !onlyLinks && !onlyTest)
        {
            const char* tgtPath = pastePath != NULL ? pastePath : GetPath();
            int longestSrc = 0;
            if (SalGetHDropLongestPathLen(dataObj, &longestSrc))
            {
                BOOL longTgt = FALSE;
                if ((int)strlen(tgtPath) >= MAX_PATH) // UTF-8 length >= MAX_PATH: check the exact WCHAR length
                {
                    WCHAR* w = SalU8ToWAlloc(tgtPath);
                    if (w != NULL)
                    {
                        longTgt = (int)wcslen(w) >= MAX_PATH;
                        free(w);
                    }
                }
                if (longTgt || longestSrc >= MAX_PATH)
                {
                    DWORD dropEffect = 0;
                    UINT cfPrefDrop = RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT);
                    if (OpenClipboard(HWindow))
                    {
                        HANDLE handle = GetClipboardData(cfPrefDrop);
                        if (handle != NULL)
                        {
                            DWORD* effectPtr = (DWORD*)HANDLES(GlobalLock(handle));
                            if (effectPtr != NULL)
                            {
                                dropEffect = *effectPtr;
                                HANDLES(GlobalUnlock(handle));
                            }
                        }
                        CloseClipboard();
                    }
                    else
                        TRACE_E("OpenClipboard() has failed!");
                    effect = (dropEffect & (DROPEFFECT_COPY | DROPEFFECT_MOVE));
                    if (effect == 0)
                        effect = DROPEFFECT_COPY; // no preferred effect: plain Paste means copy
                    ownRutine = TRUE;
                    ourClipDataObject = TRUE; // makes UseOwnRutine() route this drop through our engine
                }
            }
        }

        if (ownRutine) // execute our own routine - copy or move
        {
            if (pastePath != NULL)
                strcpy(DropPath, pastePath);
            else
                strcpy(DropPath, GetPath());
            CImpDropTarget* dropTarget = new CImpDropTarget(MainWindow->HWindow, DoCopyMove, this,
                                                            GetCurrentDirClipboard, this,
                                                            DropEnd, this, NULL, NULL, NULL, NULL,
                                                            UseOwnRutine, DoDragDropOper, this,
                                                            NULL, NULL);
            if (dropTarget != NULL)
            {
                OurClipDataObject = ourClipDataObject;
                POINTL pt;
                pt.x = pt.y = 0;
                DWORD eff = effect;
                dropTarget->DragEnter(dataObj, 0, pt, &effect);
                effect = eff;
                dropTarget->DragOver(0, pt, &effect);
                effect = eff;
                dropTarget->Drop(dataObj, 0, pt, &eff);

                FocusFirstNewItem = TRUE; // if it will be a single new file, let the focus find it

                dropTarget->Release();
                OurClipDataObject = FALSE;
                if (effect == DROPEFFECT_MOVE)
                {
                    if (OpenClipboard(HWindow))
                    {
                        EmptyClipboard();
                        CloseClipboard();
                    }
                    else
                        TRACE_E("OpenClipboard() has failed!");
                }

                if (effect != DROPEFFECT_COPY)
                {
                    IdleRefreshStates = TRUE;  // force state variable check on next Idle
                    IdleCheckClipboard = TRUE; // also enable clipboard checking
                }

                // panel refresh is performed in DropCopyMove
            }
        }
        else
        {
            if (files && !onlyTest) // perform paste/pastelink
            {
                //        MainWindow->ReleaseMenuNew();  // Windows are not designed for multiple context menus

                // feature 454: the shell pastes into the given folder too (it went to the panel path)
                const char* shellPastePath = pastePath != NULL ? pastePath : GetPath();
                IContextMenu2* menu = CreateIContextMenu2(MainWindow->HWindow, shellPastePath);
                if (menu != NULL)
                {
                    OurClipDataObject = ourClipDataObject;
                    CShellExecuteWnd shellExecuteWnd;
                    CMINVOKECOMMANDINFO ici;
                    ici.cbSize = sizeof(CMINVOKECOMMANDINFO);
                    ici.fMask = 0;
                    ici.hwnd = shellExecuteWnd.Create(MainWindow->HWindow, "SEW: CFilesWindow::ClipboardPaste onlyLinks=%d", onlyLinks);
                    if (onlyLinks)
                        ici.lpVerb = "pastelink";
                    else
                        ici.lpVerb = "paste";
                    ici.lpParameters = NULL;
                    ici.lpDirectory = shellPastePath;
                    ici.nShow = SW_SHOWNORMAL;
                    ici.dwHotKey = 0;
                    ici.hIcon = 0;

                    if (onlyLinks)
                        PasteLinkIsRunning++; // better to handle possible concurrency with multiple threads

                    SafeInvokeCommand(menu, ici);

                    if (onlyLinks && PasteLinkIsRunning > 0)
                        PasteLinkIsRunning--;

                    IdleRefreshStates = TRUE;  // force state variable check on next Idle
                    IdleCheckClipboard = TRUE; // also enable clipboard checking

                    FocusFirstNewItem = TRUE; // if it will be a single new file, let the focus find it

                    menu->Release();
                    OurClipDataObject = FALSE;
                }
                else if (SalPathWin32Alters(shellPastePath)) // feature 542: nothing was pasted, without a word
                    ShowShellNameRefused(MainWindow->HWindow, shellPastePath);

                //--- refresh directories that are not auto-refreshed
                // we do not know the source directory (important for "move"), we will rely on
                // refresh when the main window is activated (it works for "copy" and "move", not for "pastelink");
                // because the operation runs in another thread there's no chance to ensure proper refresh,
                // so we post at least one, maybe it will help...;
                // 1/10 of a second to execute the operation or at least part of it
                Sleep(100);
                // announce a change in the target directory and its subdirectories
                MainWindow->PostChangeOnPathNotification(shellPastePath, TRUE);
                // post refreshes to both panels (unless they auto-refresh - it won't reach FS panels)
                if (!MainWindow->LeftPanel->AutomaticRefresh || !MainWindow->RightPanel->AutomaticRefresh)
                {
                    // another 1/3 second for the operation or at least part of it; at least one panel
                    // is not refreshed - "worth" spending user's time
                    Sleep(300);

                    HANDLES(EnterCriticalSection(&TimeCounterSection));
                    int t1 = MyTimeCounter++;
                    int t2 = MyTimeCounter++;
                    HANDLES(LeaveCriticalSection(&TimeCounterSection));
                    if (!MainWindow->LeftPanel->AutomaticRefresh)
                    {
                        PostMessage(MainWindow->LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
                    }
                    if (!MainWindow->RightPanel->AutomaticRefresh)
                    {
                        PostMessage(MainWindow->RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);
                    }
                }
            }
        }
        if (onlyTest && onlyLinks && files)
        {
            UINT cfPrefDrop = RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT);
            if (OpenClipboard(MainWindow->HWindow))
            {
                HANDLE h = GetClipboardData(cfPrefDrop);
                if (h != NULL)
                {
                    void* ptr = HANDLES(GlobalLock(h));
                    if (ptr != NULL)
                    {
                        files = (*((DWORD*)ptr) & DROPEFFECT_LINK) != 0;
                        HANDLES(GlobalUnlock(h));
                    }
                }
                CloseClipboard();
            }
            else
                TRACE_E("OpenClipboard() has failed!");
        }

        dataObj->Release();
    }

    if (!filesOnClip)
    {
        if (MainWindow->LeftPanel->CutToClipChanged)
            MainWindow->LeftPanel->ClearCutToClipFlag(TRUE);
        if (MainWindow->RightPanel->CutToClipChanged)
            MainWindow->RightPanel->ClearCutToClipFlag(TRUE);
    }

    return files;
}

BOOL CFilesWindow::ClipboardPasteToArcOrFS(BOOL onlyTest, DWORD* pasteDefEffect)
{
    CALL_STACK_MESSAGE2("CFilesWindow::ClipboardPasteToArcOrFS(%d,)", onlyTest);
    if (pasteDefEffect != NULL)
        *pasteDefEffect = 0;
    BOOL ret = FALSE;
    IDataObject* dataObj;
    if (OleGetClipboard(&dataObj) == S_OK && dataObj != NULL)
    {
        CDragDropOperData* namesList = NULL;
        if (!onlyTest)
        {
            namesList = new CDragDropOperData;
            if (namesList == NULL)
                TRACE_E(LOW_MEMORY);
        }
        if (IsSimpleSelection(dataObj, namesList)) // check if these are files/directories from disk and if they come from the same path
        {
            ret = TRUE;
            // check if it's copy or move
            DWORD dropEffect = DROPEFFECT_COPY | DROPEFFECT_MOVE; // if we can't determine the effect, assume both (Copy takes priority)
            UINT cfPrefDrop = RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT);
            if (OpenClipboard(HWindow))
            {
                HANDLE handle = GetClipboardData(cfPrefDrop);
                if (handle != NULL)
                {
                    DWORD* effect = (DWORD*)HANDLES(GlobalLock(handle));
                    if (effect != NULL)
                    {
                        dropEffect = *effect;
                        HANDLES(GlobalUnlock(handle));
                    }
                }
                CloseClipboard();
            }
            else
                TRACE_E("OpenClipboard() has failed!");
            dropEffect &= (DROPEFFECT_COPY | DROPEFFECT_MOVE);
            if (pasteDefEffect != NULL)
                *pasteDefEffect = dropEffect;

            if (!onlyTest && namesList != NULL) // if this is not just a test, perform the requested operation
            {
                BOOL moveOper = FALSE;
                if (Is(ptZIPArchive)) // Paste into archive
                {
                    int format = PackerFormatConfig.PackIsArchive(GetZIPArchive());
                    if (format != 0 &&                               // found a supported archive
                        PackerFormatConfig.CanPack(format - 1)) // edit available? (feature 084: and its packer program installed)
                    {
                        if (dropEffect == (DROPEFFECT_COPY | DROPEFFECT_MOVE))
                            dropEffect = DROPEFFECT_COPY; // Copy has priority (it is safer to use)
                        if (dropEffect != 0)
                        {
                            DoDragDropOper(dropEffect == DROPEFFECT_COPY, TRUE, GetZIPArchive(),
                                           GetZIPPath(), namesList, this);
                            namesList = NULL;         // DoDragDropOper will deallocate it, so no need to do it here
                            FocusFirstNewItem = TRUE; // if it will be a single new file, let the focus find it
                            moveOper = dropEffect == DROPEFFECT_MOVE;
                        }
                        else
                            TRACE_E("CFilesWindow::ClipboardPasteToArcOrFS(): unexpected paste-effect!");
                    }
                }
                else
                {
                    if (Is(ptPluginFS) && GetPluginFS()->NotEmpty()) // Paste to FS
                    {
                        if ((dropEffect & DROPEFFECT_COPY) &&
                            GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMDISKTOFS))
                        {
                            dropEffect = DROPEFFECT_COPY;
                        }
                        else
                        {
                            if ((dropEffect & DROPEFFECT_MOVE) &&
                                GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMDISKTOFS))
                            {
                                dropEffect = DROPEFFECT_MOVE;
                            }
                            else
                                dropEffect = 0;
                        }
                        if (dropEffect != 0)
                        {
                            CSalMaxPathBuffer userPart; // feature 528
                            if (userPart.Get() != NULL && GetPluginFS()->GetCurrentPath(userPart, userPart.Size()))
                            {
                                DoDragDropOper(dropEffect == DROPEFFECT_COPY, FALSE, GetPluginFS()->GetPluginFSName(),
                                               userPart, namesList, this);
                                namesList = NULL;         // DoDragDropOper will deallocate it, so no need to do it here
                                FocusFirstNewItem = TRUE; // if it will be a single new file, let the focus find it
                                moveOper = dropEffect == DROPEFFECT_MOVE;
                            }
                            else
                                TRACE_E("CFilesWindow::ClipboardPasteToArcOrFS(): unable to get current path from FS!");
                        }
                        else
                            TRACE_E("CFilesWindow::ClipboardPasteToArcOrFS(): unexpected paste-effect!");
                    }
                }
                if (moveOper) // Cut & Paste: we must clear the clipboard
                {
                    if (OpenClipboard(HWindow))
                    {
                        EmptyClipboard();
                        CloseClipboard();
                    }
                    else
                        TRACE_E("OpenClipboard() has failed!");
                    IdleRefreshStates = TRUE;  // force state variable check on next Idle
                    IdleCheckClipboard = TRUE; // also enable clipboard checking
                }
            }
        }
        if (namesList != NULL)
            delete namesList;
        dataObj->Release();
    }
    return ret;
}

void CFilesWindow::ClipboardCopy()
{
    CALL_STACK_MESSAGE1("CFilesWindow::ClipboardCopy()");
    ShellAction(this, saCopyToClipboard);
}

void CFilesWindow::ClipboardCut()
{
    CALL_STACK_MESSAGE1("CFilesWindow::ClipboardCut()");
    ShellAction(this, saCutToClipboard);
}

BOOL CFilesWindow::ClipboardPasteLinks(BOOL onlyTest)
{
    CALL_STACK_MESSAGE2("CFilesWindow::ClipboardPasteLinks(%d)", onlyTest);
    return ClipboardPaste(TRUE, onlyTest);
}

BOOL CFilesWindow::IsTextOnClipboard(BOOL noWait, BOOL* busy)
{
    CALL_STACK_MESSAGE2("CFilesWindow::IsTextOnClipboard(%d,)", noWait);
    BOOL text = FALSE;

    int attempt = 1;
    while (1)
    {
        if (OpenClipboard(HWindow))
        {
            HANDLE handle = GetClipboardData(CF_TEXT);
            if (handle != NULL)
            {
                char* path = (char*)HANDLES(GlobalLock(handle));
                if (path != NULL)
                {
                    text = TRUE;
                    HANDLES(GlobalUnlock(handle));
                }
            }
            CloseClipboard();
            break;
        }
        else
        {
            if (noWait) // feature 375: the idle check never waits for a clipboard another program keeps open
            {
                if (busy != NULL)
                    *busy = TRUE; // the caller looks again later (src/common/salclipcheck.h)
                break;            // FALSE, as when the retries below give up
            }
            if (attempt++ <= 10)
                Sleep(10); // wait to see if the clipboard gets released (max. 100 ms)
            else
            {
                TRACE_E("OpenClipboard() has failed!");
                break;
            }
        }
    }
    return text;
}

BOOL CFilesWindow::PostProcessPathFromUser(HWND parent, char* buff, int buffSize)
{
    if (!IsFileURLPath(buff) && IsPluginFSPath(buff))
        return TRUE; // let the FS plugin handle the processing

    // trim spaces at the beginning and the end
    CutSpacesFromBothSides(buff);

    // trim quotes, see https://forum.altap.cz/viewtopic.php?t=4160
    CutDoubleQuotesFromBothSides(buff);

    if (IsFileURLPath(buff)) // it is a URL: convert URL (file://) to a Windows path
    {
        // feature 520: the wide conversion - the code-page one read the UTF-8 URL as code-page
        // letters; %-escapes of UTF-8 (a browser's "%E4%B8%AD") are decoded as UTF-8 first, since
        // PathCreateFromUrlW reads each %XX as one character (salfileurl.h); a path that does not
        // fit 'buff' is refused, never cut
        WCHAR* pathW = (WCHAR*)malloc(SAL_MAX_PATH_W * sizeof(WCHAR));
        char* urlU8 = SalDecodeUtf8EscapesAlloc(buff);
        WCHAR* urlW = urlU8 != NULL ? SalU8ToWAlloc(urlU8) : NULL;
        free(urlU8);
        DWORD pathLen = SAL_MAX_PATH_W;
        char* pathU8 = NULL;
        if (pathW != NULL && urlW != NULL && PathCreateFromUrlW(urlW, pathW, &pathLen, 0) == S_OK)
            pathU8 = SalWToU8Alloc(pathW);
        free(urlW);
        free(pathW);
        BOOL fits = pathU8 != NULL && strlen(pathU8) < (size_t)buffSize;
        if (fits)
            strcpy(buff, pathU8);
        free(pathU8);
        if (!fits)
        {
            SalMessageBox(parent, LoadStrU8(IDS_THEPATHISINVALID), LoadStrU8(IDS_ERRORCHANGINGDIR),
                          MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        return TRUE;
    }
    else
    {
        if (IsPluginFSPath(buff))
            return TRUE; // let the FS plugin handle the processing
    }

    // feature 238: a folder whose name holds %...% and exists as typed is not expanded (another folder)
    if (SalPercentPathExistsLiterally(buff, Is(ptDisk) ? GetPath() : NULL)) // archive / FS panel: relative paths expanded
        return TRUE;

    // expand ENV variables (as frequently requested on the forum and for internal use)
    // if an ENV variable does not exist, a directory with the same name gets a chance to be expanded
    // feature 069 (F-P1-23): the ANSI expansion substitutes the variable's value
    // through the code page, so on an account whose name is not ASCII
    // %USERPROFILE% came back as legacy bytes spliced into a UTF-8 path and the
    // panel reported that the path does not exist.  Expand wide and convert the
    // result back; a conversion failure refuses the path (feature 520: the legacy
    // call it fell back to expanded other bytes than the user's text).
    char* expandedBuff = (char*)malloc(buffSize + 1); // 'buff' may be a long path (feature 004)
    if (expandedBuff == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    BOOL expanded = FALSE;
    WCHAR* buffW = SalU8ToWAlloc(buff);
    if (buffW != NULL)
    {
        WCHAR* expandedW = (WCHAR*)malloc((buffSize + 1) * sizeof(WCHAR));
        if (expandedW != NULL)
        {
            DWORD auxResW = ExpandEnvironmentStringsW(buffW, expandedW, buffSize + 1);
            if (auxResW != 0 && auxResW <= (DWORD)buffSize &&
                // buffSize, not buffSize + 1: the lstrcpyn below keeps only
                // buffSize - 1 bytes, and a byte dropped there could tear a
                // multi-byte character
                SalWToU8(expandedW, -1, expandedBuff, buffSize) != 0)
            {
                expanded = TRUE; // the UTF-8 form fits as well
            }
            free(expandedW);
        }
        else
            TRACE_E(LOW_MEMORY);
        free(buffW);
    }
    if (!expanded) // feature 520: refused, never the code-page form (it expanded other bytes)
    {
        TRACE_E("ExpandEnvironmentStrings failed.");
        free(expandedBuff);
        return FALSE;
    }
    lstrcpyn(buff, expandedBuff, buffSize);
    free(expandedBuff);

    return TRUE;
}

// feature 101: converts the clipboard text 'textW' ('lenW' units, blanks/CR/LF trimmed on both
// sides) to UTF-8 in 'buff'; FALSE when it does not fit (SalWToU8 is total: it fails only then)
static BOOL ClipboardPathToU8(const WCHAR* textW, int lenW, char* buff, int buffSize)
{
    while (lenW > 0 && *textW <= L' ')
    {
        textW++; // trim spaces+CR+LF before the path
        lenW--;
    }
    while (lenW > 0 && textW[lenW - 1] <= L' ')
        lenW--; // and after it (feature 098: they are not part of the length check)
    if (lenW == 0)
    {
        buff[0] = 0;
        return TRUE;
    }
    // UTF-8 (WTF-8) like every panel path (feature 098: ConvertU2A gave code-page bytes)
    return SalWToU8(textW, lenW, buff, buffSize) != 0;
}

void CFilesWindow::ClipboardPastePath()
{
    CALL_STACK_MESSAGE1("CFilesWindow::ClipboardPastePath()");
    // feature 101: any length the program handles - the buffer of Change Directory
    // (SAL_MAX_PATH_UTF8); it was char[2 * MAX_PATH] and a longer text was refused (098) or,
    // before that, cut at 519 bytes. A text that does not fit even this cannot be a path: it is
    // refused with "too long", as before; a path that does not exist gets ChangeDir's usual error.
    CSalMaxPathBuffer buff;
    if (buff.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    BOOL changePath = FALSE;
    BOOL tooLong = FALSE;

    if (OpenClipboard(HWindow))
    {
        HANDLE handle = GetClipboardData(CF_UNICODETEXT);
        if (handle != NULL)
        {
            WCHAR* pathW = (WCHAR*)HANDLES(GlobalLock(handle));
            if (pathW != NULL)
            {
                if (ClipboardPathToU8(pathW, (int)wcslen(pathW), buff, buff.Size()))
                    changePath = TRUE;
                else
                    tooLong = TRUE;
                HANDLES(GlobalUnlock(handle));
            }
        }
        if (!changePath && !tooLong) // probably not Unicode, try ANSI (when Unicode is present ANSI is usually broken - without diacritics)
        {
            handle = GetClipboardData(CF_TEXT);
            char* path = (char*)HANDLES(GlobalLock(handle));
            if (path != NULL)
            {
                // feature 101: code-page text, converted to UTF-8 like the Unicode branch (it was
                // copied as code-page bytes into a buffer whose contract is UTF-8)
                // encoding-check: allow cp-acp-utf8-source - CF_TEXT holds code-page text by definition
                int units = MultiByteToWideChar(CP_ACP, 0, path, -1, NULL, 0);
                WCHAR* textW = units > 0 ? (WCHAR*)malloc(units * sizeof(WCHAR)) : NULL;
                // encoding-check: allow cp-acp-utf8-source - CF_TEXT holds code-page text by definition
                if (textW != NULL && MultiByteToWideChar(CP_ACP, 0, path, -1, textW, units) > 0)
                {
                    if (ClipboardPathToU8(textW, (int)wcslen(textW), buff, buff.Size()))
                        changePath = TRUE;
                    else
                        tooLong = TRUE;
                }
                else
                    TRACE_E("ClipboardPastePath(): cannot convert CF_TEXT");
                free(textW);
                HANDLES(GlobalUnlock(handle));
            }
        }
        CloseClipboard();
    }
    else
        TRACE_E("OpenClipboard() has failed!");
    if (tooLong)
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORCHANGINGDIR), MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    if (changePath && PostProcessPathFromUser(HWindow, buff, buff.Size()))
        ChangeDir(buff); // change path
}

void CFilesWindow::ChangeFilter(BOOL disable)
{
    CALL_STACK_MESSAGE1("CFilesWindow::ChangeFilter()");
    BeginStopRefresh(); // we do not need any refreshes
    if (disable || CFilterDialog(HWindow, &Filter, Configuration.FilterHistory, &FilterEnabled /*, &FilterInverse*/).Execute() == IDOK)
    {
        if (disable)
        {
            FilterEnabled = FALSE;
        }
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
        UpdateFilterSymbol();
        DirectoryLineSetText();
        DirectoryLine->InvalidateIfNeeded();
    }
    UpdateWindow(MainWindow->HWindow);
    EndStopRefresh();
}

BOOL CFilesWindow::OnLButtonDown(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    KillQuickRenameTimer(); // prevent possible opening of QuickRenameWindow
    LButtonDown.x = LOWORD(lParam);
    LButtonDown.y = HIWORD(lParam);
    LButtonDownTime = GetTickCount();
    DragBoxLeft = 1;
    FocusedSinceClick = FALSE;
    TreeExpanderClicked = FALSE; // feature 454

    BOOL noBeginDrag = FALSE; // user drags with the left button and then adds the right button
    if (BeginDragDrop)
    {
        noBeginDrag = TRUE;
        ReleaseCapture();
        BeginDragDrop = 0;
    }
    if (DragBox)
    {
        EndDragBox();
        noBeginDrag = TRUE;
    }

    // compatibility with Windows Explorer: clicking outside (in either the active or inactive panel)
    // means confirming the rename; other actions (Alt+Tab), unlike Explorer, are considered
    // as canceling the rename
    if (!MainWindow->DoQuickRename())
    {
        *lResult = 0;
        return TRUE;
    }

    MainWindow->CancelPanelsUI(); // cancel QuickSearch and QuickEdit
    if (Dirs->Count + Files->Count == 0)
    {
        if (GetFocus() != GetListBoxHWND())
            MainWindow->FocusPanel(this);
        if (Is(ptDisk))
            RefreshDirectory();
    }
    else
    {
        BOOL dontSetSince = FALSE;
        int x = LOWORD(lParam);
        int y = HIWORD(lParam);
        const int index = GetIndex(x, y);
        if (index >= 0 && index < Dirs->Count + Files->Count && IsTreeActive() &&
            TreeHitExpander(index, (short)x))
        {
            // feature 454 (FR-012, FR-013): a click on a chevron expands or collapses the folder,
            // Alt+click expands it with its subfolders
            if (GetFocus() != GetListBoxHWND())
                MainWindow->FocusPanel(this);
            SetCaretIndex(index, TRUE);
            TreeOnClick(index, (short)x, (GetKeyState(VK_MENU) & 0x8000) != 0);
            TreeExpanderClicked = TRUE; // its double click does nothing more (review 5, 6)
            *lResult = 0;
            return TRUE;
        }
        if (index >= 0 && index < Dirs->Count + Files->Count)
        {
            if ((GetKeyState(VK_CONTROL) & 0x8000) != 0 &&
                    (GetKeyState(VK_MENU) & 0x8000) == 0 &&
                    (GetKeyState(VK_SHIFT) & 0x8000) == 0 ||
                (GetKeyState(VK_SHIFT) & 0x8000) != 0 &&
                    (GetKeyState(VK_MENU) & 0x8000) == 0 &&
                    (GetKeyState(VK_CONTROL) & 0x8000) == 0)
            {
                if (GetFocus() != GetListBoxHWND())
                    MainWindow->FocusPanel(this);
                if (GetKeyState(VK_SHIFT) & 0x8000) // shift + lButton -> extended selection
                {
                    int first = GetCaretIndex();
                    int last = index;
                    if (first != last)
                    {
                        // group deselect / select based on the item captured when Shift was pressed
                        SetSelRange(SelectItems, first, last);
                    }
                    FocusedSinceClick = (index == FocusedIndex);
                    dontSetSince = TRUE;
                    SetCaretIndex(index, TRUE);
                    if (first != last)
                        RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
                }
                else // ctrl+lbutton -> normal selection
                {
                    BOOL select = GetSel(index);
                    SetSel(!select, index);
                    FocusedSinceClick = (index == FocusedIndex);
                    dontSetSince = TRUE;
                    SetCaretIndex(index, TRUE, TRUE);
                }
                PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
            }
            if (index == 0 && index < Dirs->Count && strcmp(Dirs->At(0).Name, "..") == 0)
            {
                // hack for UpDir where we want to allow box dragging (d&d does not make sense here anyway)
                if (GetFocus() != GetListBoxHWND())
                    MainWindow->FocusPanel(this);
                if (!noBeginDrag)
                    BeginBoxSelect = 1;
            }
            else
            {
                int oldPT = PersistentTracking;
                PersistentTracking = TRUE;
                SetCapture(GetListBoxHWND());
                PersistentTracking = oldPT;
                BeginDragDrop = 1;
                DragDropLeftMouseBtn = TRUE;
            }
            if (TrackingSingleClick)
                SingleClickAnchorIndex = index;
            if (!dontSetSince)
                FocusedSinceClick = (index == FocusedIndex) && GetFocus() == GetListBoxHWND();
            SetCaretIndex(index, TRUE);
        }
        else
        {
            if (GetFocus() != GetListBoxHWND())
                MainWindow->FocusPanel(this);
            //      if (!Configuration.FullRowSelect) BeginBoxSelect = 1;
            if (!noBeginDrag)
                BeginBoxSelect = 1;
        }
    }
    *lResult = 0;
    return TRUE;
}

BOOL CFilesWindow::OnLButtonUp(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    if (BeginDragDrop)
    {
        int oldPT = PersistentTracking;
        PersistentTracking = TRUE;
        ReleaseCapture();
        PersistentTracking = oldPT;
        KillTimer(GetListBoxHWND(), IDT_DRAGDROPTESTAGAIN);
    }

    if (BeginDragDrop && GetFocus() != GetListBoxHWND())
    {
        int x = LOWORD(lParam);
        int y = HIWORD(lParam);
        int index = GetIndex(x, y);
        MainWindow->FocusPanel(this);
        if (index >= 0 && index < Dirs->Count + Files->Count)
            SetCaretIndex(index, TRUE);
    }
    if (DragBox)
        EndDragBox();

    if (BeginDragDrop && FocusedSinceClick &&
        Configuration.ClickQuickRename && !Configuration.SingleClick)
    {
        int x = LOWORD(lParam);
        int y = HIWORD(lParam);
        RECT labelRect;
        int index = GetIndex(x, y, FALSE, &labelRect);
        if (index >= 0 && index < Dirs->Count + Files->Count && index == FocusedIndex &&
            x >= labelRect.left && x < labelRect.right &&
            y >= labelRect.top && y < labelRect.bottom)
        {
            QuickRenameIndex = index;
            QuickRenameRect = labelRect;
            QuickRenameTimer = SetTimer(GetListBoxHWND(), IDT_QUICKRENAMEBEGIN,
                                        GetDoubleClickTime() + 10, NULL);
        }
    }

    if (TrackingSingleClick)
    {
        int x = LOWORD(lParam);
        int y = HIWORD(lParam);
        int index = GetIndex(x, y);
        MainWindow->FocusPanel(this);
        if (TrackingSingleClick && SingleClickAnchorIndex != -1 &&
            index >= 0 && index < Dirs->Count + Files->Count &&
            SingleClickAnchorIndex == index)
        {
            TrackingSingleClick = 0;
            SetSingleClickIndex(-1);
            PostMessage(GetListBoxHWND(), WM_LBUTTONDBLCLK, wParam, lParam);
        }
    }

    BeginDragDrop = 0;
    BeginBoxSelect = 0;

    return FALSE;
}

BOOL CFilesWindow::OnLButtonDblclk(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    KillQuickRenameTimer(); // prevent possible opening of QuickRenameWindow
    FocusedSinceClick = FALSE;
    MainWindow->CancelPanelsUI(); // cancel QuickSearch and QuickEdit
    if (GetFocus() != GetListBoxHWND())
        MainWindow->FocusPanel(this);
    int x = LOWORD(lParam);
    int y = HIWORD(lParam);
    int index = GetIndex(x, y);
    // feature 454: a double click whose first click toggled a folder on its expander - the second
    // is not Enter / Properties; decided by that press, not by the row under the cursor now (an
    // empty folder loses its expander, a collapse may scroll the rows) - review 5, 6
    if (TreeExpanderClicked)
    {
        TreeExpanderClicked = FALSE;
        *lResult = 0;
        return TRUE;
    }
    if (index >= 0 && index < Dirs->Count + Files->Count)
    {
        SetCaretIndex(index, TRUE);
        if ((GetKeyState(VK_MENU) & 0x8000) != 0 &&
            (GetKeyState(VK_SHIFT) & 0x8000) == 0 &&
            (GetKeyState(VK_CONTROL) & 0x8000) == 0)
        {
            CtrlPageDnOrEnter(VK_RETURN);
        }
        else
        {
            Execute(index);
        }
    }
    *lResult = 0;
    return TRUE;
}

BOOL CFilesWindow::OnRButtonDown(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    KillQuickRenameTimer(); // prevent possible opening of QuickRenameWindow
    BOOL selecting = ((GetKeyState(VK_CONTROL) & 0x8000) != 0) ^
                     (Configuration.PrimaryContextMenu == FALSE);

    BOOL noBeginDrag = FALSE; // user drags with the left button and then adds the right one
    if (BeginDragDrop)
    {
        noBeginDrag = TRUE;
        ReleaseCapture();
        BeginDragDrop = 0;
    }
    if (DragBox)
    {
        EndDragBox();
        noBeginDrag = TRUE;
    }

    LButtonDown.x = LOWORD(lParam);
    LButtonDown.y = HIWORD(lParam);
    LButtonDownTime = GetTickCount();
    DragBoxLeft = 0;
    MainWindow->CancelPanelsUI(); // cancel QuickSearch and QuickEdit
    if (Dirs->Count + Files->Count == 0)
    {
        if (GetFocus() != GetListBoxHWND())
            MainWindow->FocusPanel(this);
    }
    else
    {
        int x = LOWORD(lParam);
        int y = HIWORD(lParam);
        int index = GetIndex(x, y);
        if (index >= 0 && index < Dirs->Count + Files->Count)
        {
            if (selecting)
            {
                if (GetFocus() != GetListBoxHWND())
                    MainWindow->FocusPanel(this);

                if (GetKeyState(VK_SHIFT) & 0x8000) // shift + rButton -> extended selection
                {
                    int first = GetCaretIndex();
                    int last = index;
                    if (first != last)
                    {
                        // group deselect/select based on the first item
                        SetSelRange(!GetSel(first), first, last);
                    }
                    SetCaretIndex(last, TRUE, TRUE);
                    if (first != last)
                        RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
                }
                else
                {
                    DragSelect = TRUE;
                    SetCapture(GetListBoxHWND());
                    BOOL select = GetSel(index);
                    SelectItems = !select;
                    SetSel(!select, index);
                    SetCaretIndex(index, TRUE, TRUE);
                    TreeShiftPressed(); // feature 454: the drag stays in the folder it started in (review 5)
                    ScrollObject.BeginScroll();
                }
                PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
            }
            else
            {
                if (index == 0 && index < Dirs->Count && strcmp(Dirs->At(0).Name, "..") == 0)
                {
                    // hack for UpDir where we want to allow box dragging (drag&drop does not make sense here anyway)
                    if (GetFocus() != GetListBoxHWND())
                        MainWindow->FocusPanel(this);
                    if (!noBeginDrag)
                        BeginBoxSelect = 1;
                }
                else
                {
                    int oldPT = PersistentTracking;
                    PersistentTracking = TRUE;
                    SetCapture(GetListBoxHWND());
                    PersistentTracking = oldPT;
                    BeginDragDrop = 1;
                    DragDropLeftMouseBtn = FALSE;
                }
                SetCaretIndex(index, TRUE);
            }
        }
        else
        {
            if (GetFocus() != GetListBoxHWND())
                MainWindow->FocusPanel(this);
            if (!noBeginDrag /*&& !Configuration.FullRowSelect*/)
                BeginBoxSelect = 1;
        }
    }
    *lResult = 0;
    return TRUE;
}

BOOL CFilesWindow::OnRButtonUp(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    KillQuickRenameTimer(); // prevent possible opening of QuickRenameWindow
    int x = LOWORD(lParam);
    int y = HIWORD(lParam);
    int index = GetIndex(x, y);

    if (BeginDragDrop)
    {
        int oldPT = PersistentTracking;
        PersistentTracking = TRUE;
        ReleaseCapture();
        PersistentTracking = oldPT;
        KillTimer(GetListBoxHWND(), IDT_DRAGDROPTESTAGAIN);
    }

    int mx = abs(LButtonDown.x - x);
    int my = abs(LButtonDown.y - y);

    BOOL contextMenu = (mx <= GetSystemMetrics(SM_CXDRAG) || my < GetSystemMetrics(SM_CYDRAG)) && !DragSelect || DragBox;

    if (DragSelect)
    {
        ScrollObject.EndScroll();
        ReleaseCapture();
        KillTimer(GetListBoxHWND(), IDT_SCROLL); // it might still be running
        DragSelect = FALSE;
        TreeForgetShiftFolder(); // feature 454: the drag's folder is not a later Shift range's (review 6)
    }
    if (DragBox)
        EndDragBox();
    if (BeginDragDrop && GetFocus() != GetListBoxHWND())
    {
        if (GetFocus() != GetListBoxHWND())
            MainWindow->FocusPanel(this);
        if (index >= 0 && index < Dirs->Count + Files->Count)
            SetCaretIndex(index, TRUE);
    }
    BeginDragDrop = 0;
    BeginBoxSelect = 0;
    if (contextMenu)
    {
        if (GetFocus() != GetListBoxHWND())
            MainWindow->FocusPanel(this);
        if (index >= 0 && index < Dirs->Count + Files->Count)
        {
            SetCaretIndex(index, TRUE);

            if (GetSelCount() > 0) // is there a selection?
            {
                if (index < Dirs->Count && !Dirs->At(index).Selected ||
                    index >= Dirs->Count && !Files->At(index - Dirs->Count).Selected)
                {                                                   // check if it click was on a selected item (otherwise selection must be cleared)
                    SetSel(FALSE, -1, TRUE);                        // explicit redraw
                    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                    UpdateWindow(MainWindow->HWindow);
                }
            }

            UserWorkedOnThisPath = TRUE;
            ShellAction(this, saContextMenu);
        }
        else
        {
            if (GetSelCount() > 0) // we must clear the selection (this menu is for the panel - click was outside the items)
            {
                SetSel(FALSE, -1, TRUE);                        // explicit redraw
                PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0); // sel-change notify
                UpdateWindow(MainWindow->HWindow);
            }

            UserWorkedOnThisPath = TRUE;
            ShellAction(this, saContextMenu, FALSE, TRUE, TRUE); // menu only for the panel (click was outside any listed items)
        }
        *lResult = 0;
        return TRUE; // we do not want WM_CONTEXTMENU to be generated
    }
    return FALSE;
}

BOOL CFilesWindow::IsDragDropSafe(int x, int y)
{
    // user does not want our safer drag-and-drop
    if (!Configuration.UseDragDropMinTime)
        return TRUE;

    // allow dragging outside the main window for a quick file drop
    POINT pt;
    pt.x = x;
    pt.y = y;
    ClientToScreen(HWindow, &pt);
    HWND hWndHit = WindowFromPoint(pt);
    HWND hTopHit = GetTopLevelParent(hWndHit);
    if (hWndHit != NULL && hTopHit != NULL && hTopHit != MainWindow->HWindow)
        return TRUE;

    // enough time has passed since the start of dragging
    if ((int)(GetTickCount() - LButtonDownTime) > Configuration.DragDropMinTime)
        return TRUE;

    return FALSE;
}

void CFilesWindow::OfferArchiveUpdateIfNeededAux(HWND parent, int textID, BOOL* archMaybeUpdated)
{
    *archMaybeUpdated = FALSE;
    if (AssocUsed) // if the user edited files from the archive we must update them before archive operations, otherwise we would be working with outdated versions of the edited files stored directly inside the archive
    {
        // show info about the need to update the archive that contains edited files
        CSalHeapString text; // feature 095: the archive name may be far longer than MAX_PATH
        text.Printf(LoadStrU8(textID), GetZIPArchive());
        SalMessageBox(parent, text.Text(), LoadStrU8(IDS_INFOTITLE),
                      MSGBOXEX_OK | MSGBOXEX_ICONINFORMATION | MSGBOXEX_SILENT);
        // package the changed files, prepare them for further use
        BOOL someFilesChanged;
        UnpackedAssocFiles.CheckAndPackAndClear(parent, &someFilesChanged, archMaybeUpdated);
        SetEvent(ExecuteAssocEvent); // trigger file cleanup
        DiskCache.WaitForIdle();
        ResetEvent(ExecuteAssocEvent); // end file cleanup

        // if edited files might be in the disk cache, drop them to ensure they are re-extracted when accessed again
        if (someFilesChanged)
        {
            // feature 109: the archive's disk-cache key + '\' (the members' names start with it; the
            // bare key also flushed archives whose names merely start with this one's)
            CSalHeapString buf;
            if (GetArchiveCacheKey(buf, 1))
            {
                strcat(buf.Get(), "\\");
                DiskCache.FlushCache(buf.Get());
            }
            else
                TRACE_E(LOW_MEMORY);
        }
        AssocUsed = FALSE;
    }
}

void CFilesWindow::OfferArchiveUpdateIfNeeded(HWND parent, int textID, BOOL* archMaybeUpdated)
{
    BeginStopRefresh(); // no refreshes needed

    OfferArchiveUpdateIfNeededAux(parent, textID, archMaybeUpdated);

    CFilesWindow* otherPanel = MainWindow->LeftPanel == this ? MainWindow->RightPanel : MainWindow->LeftPanel;
    BOOL otherPanelArchMaybeUpdated = FALSE;
    // feature 109: the same archive = the same name, or the same disk-cache key (one file under another
    // spelling - a SUBST drive, \\localhost\C$ - whose panels share the temporary copies)
    BOOL otherHasIt = FALSE;
    if (otherPanel->Is(ptZIPArchive))
    {
        otherHasIt = SalNameEqualOrdinalCI(GetZIPArchive(), -1, otherPanel->GetZIPArchive(), -1);
        CSalHeapString myKey, otherKey;
        if (!otherHasIt && GetArchiveCacheKey(myKey, 0) && otherPanel->GetArchiveCacheKey(otherKey, 0))
            otherHasIt = strcmp(myKey.Get(), otherKey.Get()) == 0;
    }
    if (otherHasIt)
    { // the same archive is in the other panel, we must update it as well
        otherPanel->OfferArchiveUpdateIfNeededAux(parent, textID, &otherPanelArchMaybeUpdated);
        if (otherPanelArchMaybeUpdated)
            *archMaybeUpdated = TRUE;
    }
    if (*archMaybeUpdated)
    {
        // a bit of a hack: the user pressed F5 but instead we force an archive update and panel
        // refresh ... so they have to press F5 again (this could be handled via PostMessage(uMsg,
        // wParam, lParam), but it's better if the user checks the selection in the panel first and then presses F5 again)
        // this is a very marginal case, so this should be sufficient
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        int t2 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));

        PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
        if (otherPanelArchMaybeUpdated)
            PostMessage(otherPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);
    }

    EndStopRefresh();
}

BOOL CFilesWindow::OnMouseMove(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    *lResult = 0;
    if (BeginDragDrop && (wParam & (MK_LBUTTON | MK_RBUTTON))) // "dragging" for drag&drop
    {
        int x = abs(LButtonDown.x - (short)LOWORD(lParam));
        int y = abs(LButtonDown.y - (short)HIWORD(lParam));
        if (x > GetSystemMetrics(SM_CXDRAG) || y > GetSystemMetrics(SM_CYDRAG)) // move
        {
            // the condition "!PerformingDragDrop" was added after AS 2.52 due to a bug report from ehter:
            // in the directory there must be two files (one EXE downloaded via IE, which contains a security ADS) and another file
            // dragging the other file onto the EXE triggers a security dialog, which triggers a security dialog that is NONMODAL and has its own message loop
            // thus Salamander's main thread gets stuck in ShellAction(); then a second drag&drop leads to a crash
            // this patch disables new drag&drop, just like Windows Explorer does
            // the solution isn't perfect because Salamander only appears to be running (the main thread isn't in our app loop)
            if (!PerformingDragDrop)
            {
                if (Is(ptZIPArchive) && AssocUsed) // if the user edited files from the archive we must update them before operating on it, otherwise we'd work with old versions of the edited files stored directly in the archive
                {
                    BOOL archMaybeUpdated;
                    OfferArchiveUpdateIfNeeded(MainWindow->HWindow, IDS_ARCHIVECLOSEEDIT3, &archMaybeUpdated);
                }
                else
                {
                    if (IsDragDropSafe((short)LOWORD(lParam), (short)HIWORD(lParam))) // minimum time
                    {
                        if (TrackingSingleClick)
                        {
                            TrackingSingleClick = 0;
                            SetSingleClickIndex(-1);
                        }
                        BeginDragDrop = 0;
                        ReleaseCapture();
                        KillTimer(GetListBoxHWND(), IDT_DRAGDROPTESTAGAIN);

                        // if certain items are selected and we start dragging an unselected one,
                        // clear the selection
                        if (!GetSel(GetCaretIndex()) && GetSelCount() > 0)
                        {
                            SetSel(FALSE, -1, TRUE);
                            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
                        }

                        PerformingDragDrop = TRUE;
                        HIMAGELIST hDragIL = NULL;
                        int dxHotspot, dyHotspot;
                        int imgWidth, imgHeight;
                        hDragIL = CreateDragImage(LButtonDown.x, LButtonDown.y, dxHotspot, dyHotspot, imgWidth, imgHeight);
                        ImageList_BeginDrag(hDragIL, 0, dxHotspot, dyHotspot);
                        ImageDragBegin(imgWidth, imgHeight, dxHotspot, dyHotspot);

                        UserWorkedOnThisPath = TRUE;
                        ShellAction(this, DragDropLeftMouseBtn ? saLeftDragFiles : saRightDragFiles);

                        ImageDragEnd();
                        ImageList_EndDrag();
                        ImageList_Destroy(hDragIL);
                        PerformingDragDrop = FALSE;

                        IdleRefreshStates = TRUE; // force checking status variables on the next Idle
                    }
                    else
                    {
                        if (Configuration.UseDragDropMinTime)
                        {
                            SetTimer(GetListBoxHWND(), IDT_DRAGDROPTESTAGAIN, Configuration.DragDropMinTime - (GetTickCount() - LButtonDownTime) + 10, NULL);
                        }
                    }
                }
            }
        }
        return TRUE;
    }

    if (BeginBoxSelect && (wParam & (MK_LBUTTON | MK_RBUTTON))) // "opening" selection box
    {
        short xPos = (short)LOWORD(lParam);
        short yPos = (short)HIWORD(lParam);
        int x = abs(LButtonDown.x - xPos);
        int y = abs(LButtonDown.y - yPos);
        if (x > GetSystemMetrics(SM_CXDRAG) || y > GetSystemMetrics(SM_CYDRAG))
        {
            BeginBoxSelect = 0;
            // feature 454 (D10): a box over rows of several folders would select across folders
            if (!IsTreeActive() && FilesMap.CreateMap())
            {
                if (TrackingSingleClick)
                {
                    TrackingSingleClick = 0;
                    SetSingleClickIndex(-1);
                }
                SetCapture(GetListBoxHWND());
                OldBoxPoint.x = xPos;
                OldBoxPoint.y = yPos;
                FilesMap.SetAnchor(LButtonDown.x, LButtonDown.y);
                DrawDragBox(OldBoxPoint);
                DragBox = 1;
                FilesMap.SetPoint(xPos, yPos);
                ScrollObject.BeginScroll();
            }
        }
        return TRUE;
    }

    if (DragBox && (wParam & (MK_LBUTTON | MK_RBUTTON)))
    {
        DrawDragBox(OldBoxPoint);
        short xPos = (short)LOWORD(lParam);
        short yPos = (short)HIWORD(lParam);
        OldBoxPoint.x = xPos;
        OldBoxPoint.y = yPos;
        DrawDragBox(OldBoxPoint);
        FilesMap.SetPoint(xPos, yPos);
        return TRUE;
    }

    if (DragSelect && (wParam & MK_RBUTTON))
    {
        int x = (short)LOWORD(lParam), y = (short)HIWORD(lParam);
        int count = Dirs->Count + Files->Count;
        if (count == 0)
            return TRUE;
        int index = GetIndex(x, y, TRUE);
        if (index >= 0 && index < count)
        {
            int caret = GetCaretIndex();
            BOOL select = GetSel(index);
            if (index != caret || select != (int)SelectItems)
            {
                if (IsTreeActive())
                    TreeDragSelectRange(SelectItems, caret, index); // feature 454: the start's folder (review 5)
                else
                    SetSelRange(SelectItems, caret, index);
                RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
                PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
                SetCaretIndex(index, TRUE);
            }
        }
        return TRUE;
    }

    if (Configuration.SingleClick)
    {
        if (!TrackingSingleClick)
        {
            SingleClickAnchorIndex = -1;
        }
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        int index = -1;
        if (x >= ListBox->FilesRect.left && x < ListBox->FilesRect.right &&
            y >= ListBox->FilesRect.top && y < ListBox->FilesRect.bottom)
        {
            if (TrackingSingleClick == 0)
            {
                TRACKMOUSEEVENT tme;
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = GetListBoxHWND();
                TrackMouseEvent(&tme);
                TrackingSingleClick = 1;
            }
            index = GetIndex(x, y);
            if (index < 0 || index >= Dirs->Count + Files->Count)
                index = -1;
        }
        else
        {
            SendMessage(GetListBoxHWND(), WM_MOUSELEAVE, 0, 0);
            TrackingSingleClick = 0;
        }
        SetSingleClickIndex(index);
    }
    return FALSE;
}

BOOL CFilesWindow::CanBeFocused()
{
    CALL_STACK_MESSAGE_NONE
    RECT r = ListBox->FilesRect;
    return (r.right - r.left >= MIN_PANELWIDTH);
}

BOOL CFilesWindow::OnTimer(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    if (wParam == IDT_SINGLECLICKSELECT)
    {
        POINT p;
        GetCursorPos(&p);
        if (TrackingSingleClick && !SnooperSuspended && WindowFromPoint(p) == GetListBoxHWND())
        {
            ScreenToClient(GetListBoxHWND(), &p);
            const int index = GetIndex(p.x, p.y);
            if (index >= 0 && index < Dirs->Count + Files->Count)
            {
                if (MainWindow->EditMode)
                {
                    CFilesWindow* activePanel = MainWindow->GetActivePanel();

                    if (CanBeFocused())
                    {
                        SetCaretIndex(index, TRUE);
                        if (activePanel != this)
                            MainWindow->ChangePanel();
                    }
                }
                else
                {
                    // intercept selection
                    if ((GetKeyState(VK_CONTROL) & 0x8000) != 0 &&
                            (GetKeyState(VK_MENU) & 0x8000) == 0 &&
                            (GetKeyState(VK_SHIFT) & 0x8000) == 0 ||
                        (GetKeyState(VK_SHIFT) & 0x8000) != 0 &&
                            (GetKeyState(VK_MENU) & 0x8000) == 0 &&
                            (GetKeyState(VK_CONTROL) & 0x8000) == 0)
                    {
                        if (GetKeyState(VK_SHIFT) & 0x8000) // shift + lButton -> extended selection
                        {
                            int first = GetCaretIndex();
                            int last = index;
                            if (first != last)
                            {
                                // group deselect/select based on the item captured when Shift was pressed
                                SetSelRange(SelectItems, first, last);
                                PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
                            }
                            SetCaretIndex(last, TRUE);
                            if (first != last)
                                RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
                        }
                        else // ctrl+lbutton -> normal selection
                        {
                            BOOL select = GetSel(index);
                            SetSel(!select, index);
                            SetCaretIndex(index, TRUE, TRUE);
                            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
                        }
                    }
                    else
                    {
                        SetCaretIndex(index, TRUE);
                    }
                    if (GetFocus() != GetListBoxHWND())
                        MainWindow->FocusPanel(this);
                }
            }
        }
        KillTimer(GetListBoxHWND(), IDT_SINGLECLICKSELECT);
        return FALSE;
    }
    if (wParam == IDT_QUICKRENAMEBEGIN)
    {
        KillQuickRenameTimer(); // prevent possible opening of QuickRenameWindow
        if (GetForegroundWindow() == MainWindow->HWindow &&
            MainWindow->GetActivePanel() == this)
        {
            QuickRenameBegin(QuickRenameIndex, &QuickRenameRect);
        }
        return FALSE;
    }
    if (wParam == IDT_PANELSCROLL)
    {
        ScrollObject.OnWMTimer();
        return FALSE;
    }
    if (wParam == IDT_DRAGDROPTESTAGAIN)
    {
        KillTimer(GetListBoxHWND(), IDT_DRAGDROPTESTAGAIN);
    }
    else
    {
        if (wParam != IDT_SCROLL)
            return FALSE;
    }
    POINT p;
    GetCursorPos(&p);
    ScreenToClient(GetListBoxHWND(), &p);
    lParam = MAKELONG(p.x, p.y);
    wParam = MK_RBUTTON;
    return OnMouseMove(wParam, lParam, lResult);
}

BOOL CFilesWindow::OnCaptureChanged(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    if (!PersistentTracking && TrackingSingleClick)
    {
        TrackingSingleClick = 0;
        SetSingleClickIndex(-1);
    }
    return FALSE;
}

BOOL CFilesWindow::OnCancelMode(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    if (GetCapture() == GetListBoxHWND())
        ReleaseCapture();
    if (BeginDragDrop)
        BeginDragDrop = 0;
    if (TrackingSingleClick)
    {
        TrackingSingleClick = 0;
        SetSingleClickIndex(-1);
    }
    EndDragBox();
    return FALSE;
}

// returns TRUE if the DIB contains any alpha byte other than 0
BOOL ContainsAlpha(void* lpBits, int width, int height)
{
    int row;
    for (row = 0; row < height; row++)
    {
        DWORD* imagePtr = (DWORD*)lpBits + row * width;
        int col;
        for (col = 0; col < width; col++)
        {
            DWORD argb = *imagePtr;
            BYTE alpha = (BYTE)((argb & 0xFF000000) >> 24);

            if (alpha != 0)
            {
                return TRUE;
            }

            imagePtr++;
        }
    }
    return FALSE;
}

// copies the mask into the DIB to identify transparent/opaque areas and sets the alpha channel accordingly
BOOL SetAlphaByMask(void* lpBits, int width, int height, HDC hMaskDC)
{
    HDC hMemMaskDC = HANDLES(CreateCompatibleDC(NULL));
    BITMAPINFOHEADER bmhdr;
    memset(&bmhdr, 0, sizeof(bmhdr));
    bmhdr.biSize = sizeof(bmhdr);
    bmhdr.biWidth = width;
    bmhdr.biHeight = -height; // top-down
    bmhdr.biPlanes = 1;
    bmhdr.biBitCount = 32;
    bmhdr.biCompression = BI_RGB;
    void* lpMemMaskBits = NULL;
    HBITMAP hMemMaskBmp = HANDLES(CreateDIBSection(hMemMaskDC, (CONST BITMAPINFO*)&bmhdr,
                                                   DIB_RGB_COLORS, &lpMemMaskBits, NULL, 0));
    if (hMemMaskBmp == NULL || hMemMaskBmp == NULL)
    {
        HANDLES(DeleteDC(hMemMaskDC));
        return FALSE;
    }
    HBITMAP hOldMemMaskBmp = (HBITMAP)SelectObject(hMemMaskDC, hMemMaskBmp);
    BitBlt(hMemMaskDC, 0, 0, width, height, hMaskDC, 0, 0, SRCCOPY);
    SelectObject(hMemMaskDC, hOldMemMaskBmp);

    int row;
    for (row = 0; row < height; row++)
    {
        DWORD* imagePtr = (DWORD*)lpBits + row * width;
        DWORD* maskPtr = (DWORD*)lpMemMaskBits + row * width;
        int col;
        for (col = 0; col < width; col++)
        {
            if (*maskPtr == 0)
                *imagePtr |= 0xFF000000;
            imagePtr++;
            maskPtr++;
        }
    }

    HANDLES(DeleteDC(hMemMaskDC));
    HANDLES(DeleteObject(hMemMaskBmp));
    return TRUE;
}

HIMAGELIST
CFilesWindow::CreateDragImage(int cursorX, int cursorY, int& dxHotspot, int& dyHotspot, int& imgWidth, int& imgHeight)
{
    CALL_STACK_MESSAGE3("CFilesWindow::CreateDragImage(%d, %d, , , )", cursorX, cursorY);
    char buff[SAL_FIND_NAME_U8]; // AlterFileName copies a full name unbounded (feature 027; was MAX_PATH)
    int selCount = GetSelCount();
    int iconWidth = 0;
    int itemIndex = 0;
    int totalCount = Dirs->Count + Files->Count;
    BOOL trimWidth = FALSE;
    if (selCount != 0)
    {
        int files = 0;
        int dirs = 0;
        int i;
        for (i = 0; i < totalCount; i++)
        {
            BOOL isDir = i < Dirs->Count;
            CFileData* f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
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
        // feature 156: UTF-8 - the drag image draws 'buff' as UTF-8 (below); the code-page text showed
        // "?" for every accented letter (a user report for 0.1.9: "vybran? 2 soubory")
        ExpandPluralFilesDirs(buff, MAX_PATH, files, dirs, epfdmSelected, FALSE, TRUE);
    }
    else
    {
        itemIndex = GetIndex(cursorX, cursorY);
        if (itemIndex < 0 || itemIndex >= totalCount)
        {
            TRACE_E("Invalid itemIndex= " << itemIndex);
            return NULL;
        }
        if (GetViewMode() == vmBrief || GetViewMode() == vmDetailed)
        {
            iconWidth = 1 + IconSizes[ICONSIZE_16] + 1 + 2;
            CFileData* f = (itemIndex < Dirs->Count) ? &Dirs->At(itemIndex) : &Files->At(itemIndex - Dirs->Count);
            // feature 454: the row's own name, as the tree shows it
            AlterFileName(buff, f->Name + TreeNameSkip(f), -1, Configuration.FileNameFormat, 0, itemIndex < Dirs->Count);
            trimWidth = TRUE;
        }
        else
        {
            // Icons || Thumbnails
            iconWidth = ListBox->ItemWidth;
            buff[0] = 0;
        }
    }
    int buffLen = lstrlen(buff);

    // feature 043: 'buff' holds a UTF-8 file name (AlterFileName above). This is
    // the one panel drawing site that had no wide path at all, so a dragged file
    // with a non-ASCII name showed mojibake in the drag image while the panel row
    // it was dragged from was correct. Measure and draw wide when the name
    // converts; keep the legacy calls for anything that does not.
    WCHAR* buffW = SalU8ToWDisplayAlloc(buff);
    int buffWLen = buffW != NULL ? (int)wcslen(buffW) : 0;

    int width;
    int height = ListBox->ItemHeight;
    HDC hDC = HANDLES(CreateCompatibleDC(NULL));
    ;
    HFONT hOldFont = (HFONT)SelectObject(hDC, Font);
    SIZE sz;
    if (buffW != NULL)
        GetTextExtentPoint32W(hDC, buffW, buffWLen, &sz);
    else
        SalGetTextExtentPoint32U8(hDC, buff, buffLen, &sz);
    width = iconWidth + sz.cx;
    if (GetViewMode() == vmDetailed && trimWidth)
        width = Columns[0].Width; // if the column is shortened, we do not want other columns to bleed into the dragged image

    BITMAPINFOHEADER bmhdr;
    memset(&bmhdr, 0, sizeof(bmhdr));
    bmhdr.biSize = sizeof(bmhdr);
    bmhdr.biWidth = width;
    bmhdr.biHeight = -height; // top-down
    bmhdr.biPlanes = 1;
    bmhdr.biBitCount = 32;
    bmhdr.biCompression = BI_RGB;
    void* lpBits = NULL;
    HBITMAP hBmp = HANDLES(CreateDIBSection(hDC, (CONST BITMAPINFO*)&bmhdr,
                                            DIB_RGB_COLORS, &lpBits, NULL, 0));
    if (hBmp == NULL || lpBits == NULL)
    {
        HANDLES(DeleteDC(hDC));
        if (buffW != NULL)
            free(buffW);
        return FALSE;
    }

    HBITMAP hOldBmp = (HBITMAP)SelectObject(hDC, hBmp);

    // create a bitmap with a mask
    HBITMAP hMaskBmp = HANDLES(CreateBitmap(width, height, 1, 1, NULL));

    HDC hMaskDC = HANDLES(CreateCompatibleDC(NULL));
    HBITMAP hOldMaskBitmap = (HBITMAP)SelectObject(hMaskDC, hMaskBmp);

    // fill the background
    RECT r;
    r.left = 0;
    r.top = 0;
    r.right = width;
    r.bottom = height;
    FillRect(hDC, &r, HNormalBkBrush);
    PatBlt(hMaskDC, r.left, r.top, r.right, r.bottom, WHITENESS);

    if (selCount > 0)
    {
        int oldBkMode = SetBkMode(hDC, OPAQUE);
        int oldTextColor = SetTextColor(hDC, GetCOLORREF(CurrentColors[ITEM_FG_FOCUSED]));
        int oldBkColor = SetBkColor(hDC, GetCOLORREF(CurrentColors[ITEM_BK_FOCUSED]));
        r.left = iconWidth;
        if (buffW != NULL)
            DrawTextW(hDC, buffW, buffWLen, &r, DT_LEFT | DT_SINGLELINE | DT_TOP | DT_NOPREFIX);
        else
            SalDrawTextU8(hDC, buff, buffLen, &r, DT_LEFT | DT_SINGLELINE | DT_TOP | DT_NOPREFIX);
        SetTextColor(hDC, oldTextColor);
        SelectObject(hDC, hOldFont);
        hOldFont = (HFONT)SelectObject(hMaskDC, Font);
        SetTextColor(hMaskDC, RGB(0, 0, 0));
        SetBkColor(hMaskDC, RGB(0, 0, 0));
        if (buffW != NULL)
            DrawTextW(hMaskDC, buffW, buffWLen, &r, DT_LEFT | DT_SINGLELINE | DT_TOP | DT_NOPREFIX);
        else
            SalDrawTextU8(hMaskDC, buff, buffLen, &r, DT_LEFT | DT_SINGLELINE | DT_TOP | DT_NOPREFIX);
        SelectObject(hMaskDC, hOldFont);
        SetTextColor(hDC, oldTextColor);
        SetBkColor(hDC, oldBkColor);
        SetBkMode(hDC, oldBkMode);
    }
    else
        SelectObject(hDC, hOldFont);

    if (selCount == 0)
    {
        r.left = 0;
        int oldXOffset = ListBox->XOffset;
        if (GetViewMode() == vmBrief || GetViewMode() == vmDetailed)
        {
            ListBox->XOffset = 0; // affects item offset in the detailed mode
            DrawBriefDetailedItem(hDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_SKIP_VISTEST | DRAWFLAG_DRAGDROP);
            DrawBriefDetailedItem(hMaskDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_MASK | DRAWFLAG_SKIP_VISTEST);
            if (ContainsAlpha(lpBits, width, height))
            {
                // if the icon has an alpha channel, make the whole image opaque and then redraw only the icon
                SetAlphaByMask(lpBits, width, height, hMaskDC);
                //        unresolved yet, alpha-channel pixels will have white fringes
                //        the problem is that some data (e.g. old icons or thumbnails) come without an alpha channel
                //        and will appear completely transparent
                //        DrawBriefDetailedItem(hDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_SKIP_VISTEST | DRAWFLAG_DRAGDROP | DRAWFLAG_ICON_ONLY);
            }
            ListBox->XOffset = oldXOffset;
            if (GetViewMode() == vmBrief) // not sure what is in XOffset in brief mode, so ensure dxHotspot is correct
                oldXOffset = 0;
        }
        else if (GetViewMode() == vmIcons || GetViewMode() == vmThumbnails)
        {
            // Icons || Thumbnails
            CIconSizeEnum iconSize = (GetViewMode() == vmIcons) ? ICONSIZE_32 : ICONSIZE_48;
            DrawIconThumbnailItem(hDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_SKIP_VISTEST | DRAWFLAG_DRAGDROP, iconSize);
            DrawIconThumbnailItem(hMaskDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_MASK | DRAWFLAG_SKIP_VISTEST, iconSize);
            if (ContainsAlpha(lpBits, width, height))
            {
                // if the icon has an alpha channel, make the whole image opaque and then redraw only the icon
                SetAlphaByMask(lpBits, width, height, hMaskDC);
                //        DrawIconThumbnailItem(hDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_SKIP_VISTEST | DRAWFLAG_DRAGDROP | DRAWFLAG_ICON_ONLY | DRAWFLAG_SKIP_FRAME, iconSize);
            }
        }
        else if (GetViewMode() == vmTiles)
        {
            // Tiles
            CIconSizeEnum iconSize = ICONSIZE_48;
            DrawTileItem(hDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_SKIP_VISTEST | DRAWFLAG_DRAGDROP, iconSize);
            DrawTileItem(hMaskDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_MASK | DRAWFLAG_SKIP_VISTEST, iconSize);
            if (ContainsAlpha(lpBits, width, height))
            {
                // if the icon has an alpha channel, make the whole image opaque and then redraw only the icon
                SetAlphaByMask(lpBits, width, height, hMaskDC);
                //        DrawTileItem(hDC, itemIndex, &r, DRAWFLAG_NO_FRAME | DRAWFLAG_NO_STATE | DRAWFLAG_SKIP_VISTEST | DRAWFLAG_DRAGDROP | DRAWFLAG_ICON_ONLY, iconSize);
            }
        }
        RECT itemRect;
        ListBox->GetItemRect(itemIndex, &itemRect);
        dxHotspot = cursorX - itemRect.left + oldXOffset;
        dyHotspot = cursorY - itemRect.top;
    }
    else
    {
        dxHotspot = -15;
        dyHotspot = 0;
    }

    int bitsPerPixel = GetCurrentBPP(hMaskDC);
    if (bitsPerPixel <= 8)
    {
        // custom dither
        // it would be better to dither only the icon/thumbnail area (without disturbing the text)
        // for now, the entire image is dithered
        SelectObject(hMaskDC, HDitherBrush);
        SetBkColor(hMaskDC, RGB(0, 0, 0));
        SetTextColor(hMaskDC, RGB(255, 255, 255));
        PatBlt(hMaskDC, 0, 0, width, height, 0x00AF0229); // Ternary Raster Operations 'ROP_DPno'
    }

    imgWidth = width;
    imgHeight = height;
    HIMAGELIST himl = ImageList_Create(width, height, GetImageListColorFlags() | ILC_MASK, 1, 0);

    /*
  // debug display of the image and mask in the main window
  HDC hWndDC = GetWindowDC(MainWindow->HWindow);
  BitBlt(hWndDC, 0, 0, r.right, r.bottom, hDC, 0, 0, SRCCOPY);
  BitBlt(hWndDC, 0, r.bottom, r.right, r.bottom, hMaskDC, 0, 0, SRCCOPY);
  ReleaseDC(MainWindow->HWindow, hWndDC);
*/

    SelectObject(hMaskDC, hOldMaskBitmap);
    SelectObject(hDC, hOldBmp); // release bitmap before adding it to the imagelist
    ImageList_Add(himl, hBmp, hMaskBmp);

    HANDLES(DeleteDC(hDC));
    HANDLES(DeleteObject(hBmp));
    HANDLES(DeleteDC(hMaskDC));
    HANDLES(DeleteObject(hMaskBmp));
    if (buffW != NULL)
        free(buffW);
    return himl;
}

// feature 098: appends 'src' to 'dst' (a buffer of 'dstSize' bytes); FALSE (and 'dst' unchanged)
// when it does not fit - the copies below were unbounded
static BOOL UNCAppend(char* dst, const char* src, int dstSize)
{
    size_t l = strlen(dst);
    size_t n = strlen(src);
    if (l + n >= (size_t)dstSize)
        return FALSE;
    memcpy(dst + l, src, n + 1);
    return TRUE;
}

// feature 121: copies a UNC name; a refusal of the clipboard is shown and remembered
static BOOL UNCCopyReport(HWND hMessageParent, const char* u8Text, BOOL* copyFailed)
{
    if (CopyTextToClipboardU8Report(hMessageParent, u8Text))
        return TRUE;
    *copyFailed = TRUE;
    return FALSE;
}

// feature 101: '*tooLong' is set when a conversion was refused because its result would not fit the
// buffers (the early check below, or a share, a mapped drive or a SUBST target that holds the path
// but gives a UNC name that is too long); the top level then shows the "too long" message - the
// early refusal returned FALSE in silence (the Find window's "copy UNC name" left the old clipboard
// content, which could be pasted by mistake), the others ended in "cannot be converted to UNC"
// feature 121: '*copyFailed' is set when the clipboard refused the converted name - the reason is
// shown then (CopyTextToClipboardU8Report) and no other message follows (an outer level of a SUBST
// chain went on and said "cannot be converted to UNC")
static BOOL CopyUNCPathToClipboardAux(const char* path, const char* name, BOOL isDir, HWND hMessageParent,
                                      int nestingLevel, BOOL* tooLong, BOOL* copyFailed)
{
    // feature 525: any path the program handles (2 * MAX_PATH bytes before)
    const int buffSize = SAL_MAX_PATH_UTF8;
    CSalMaxPathBuffer buffBuf, uncPathBuf;
    char* buff = buffBuf.Get();
    char* uncPath = uncPathBuf.Get();
    if (buff == NULL || uncPath == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    nestingLevel++; // note: also controls error messaging, we must increment it here

    // feature 098: a location + name that does not fit the buffers is not converted (the Find
    // window's caller had no guard: an overrun from 520 bytes)
    if (strlen(path) + 2 + strlen(name) >= (size_t)buffSize)
    {
        *tooLong = TRUE;
        if (nestingLevel == 1) // feature 101: say so (on the top level, like the message below)
            // encoding-check: allow missed-twin - a standalone message, nothing is composed with it
            SalMessageBox(hMessageParent, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    strcpy(buff, path);
    SalPathAddBackslash(buff, buffSize);

    if (buff[0] == '\\' && buff[1] == '\\')
    {
        // path is already in UNC form
        strcat(buff, name);                 // append the focused item's name (fits: checked above)
        return UNCCopyReport(hMessageParent, buff, copyFailed); // UTF-8 (feature 063, contract C2); feature 121: a failure is reported
    }

    // if it is a directory, append it to the path
    if (isDir)
        strcat(buff, name); // fits: checked above

    // try to convert the local path to UNC

    // look for shared directories to see if any of them is part of the path
    if (Shares.GetUNCPath(buff, uncPath, buffSize, tooLong))
    {
        // append the file name (feature 098: only when it fits)
        if (isDir || SalPathAppend(uncPath, name, buffSize))
            return UNCCopyReport(hMessageParent, uncPath, copyFailed); // UTF-8 (feature 063, contract C2); feature 121
        *tooLong = TRUE;                           // feature 101
    }

    // it might be a mapped drive
    // W variant + convert: the A variant returned CP_ACP bytes that were then
    // concatenated with UTF-8 path remainders (feature 063, contract C2)
    WCHAR localRootW[3];
    localRootW[0] = (WCHAR)(unsigned char)buff[0]; // drive letter (ASCII)
    localRootW[1] = L':';
    localRootW[2] = 0;
    CSalHeapArray<WCHAR, SAL_MAX_PATH_W> uncPathW;
    DWORD uncPathSize = uncPathW.Size();
    DWORD netErr = uncPathW.Get() != NULL ? WNetGetConnectionW(localRootW, uncPathW, &uncPathSize) : ERROR_NOT_ENOUGH_MEMORY;
    if (netErr == ERROR_MORE_DATA)
        *tooLong = TRUE; // feature 101: a mapped drive whose remote name alone does not fit
    if (netErr == NO_ERROR)
    {
        // feature 098: a result that does not fit is not converted
        BOOL fits = SalWToU8(uncPathW, -1, uncPath, buffSize) != 0 && SalPathAddBackslash(uncPath, buffSize);
        if (fits && strlen(buff) > 3)
            fits = UNCAppend(uncPath, buff + 3, buffSize) && SalPathAddBackslash(uncPath, buffSize);
        if (fits && !isDir)
            fits = UNCAppend(uncPath, name, buffSize);
        if (!fits)
            *tooLong = TRUE;                                                       // feature 101
        else if (SalGetFullName(uncPath, NULL, NULL, NULL, NULL, buffSize)) // root "c:\\", others without '\\' at the end
            return UNCCopyReport(hMessageParent, uncPath, copyFailed);           // UTF-8 (feature 063, contract C2); feature 121
    }

    // if the path is not UNC, it might be a SUBST drive
    // 10 levels of nesting must be enough even for extreme cases
    if (nestingLevel < 10 && buff[0] != '\\' && buff[1] == ':')
    {
        CSalMaxPathBuffer target; // feature 098: target + the rest of the path
        BOOL substTooLong = FALSE; // feature 301: the whole buffer for the target; a refused one is "too long"
        if (target.Get() == NULL)
            TRACE_E(LOW_MEMORY);
        else if (!GetSubstInformation(toupper(buff[0]) - 'A', target, target.Size(), &substTooLong))
        {
            if (substTooLong)
                *tooLong = TRUE;
        }
        else
        {
            if (SalPathAddBackslash(target, target.Size()) && UNCAppend(target, path + 3, target.Size()))
            {
                if (CopyUNCPathToClipboardAux(target, name, isDir, hMessageParent, nestingLevel, tooLong, copyFailed))
                    return TRUE;
                if (*copyFailed)
                    return FALSE; // feature 121: the clipboard's refusal was shown, nothing else to say
            }
            else
                *tooLong = TRUE; // feature 101: the SUBST target + the rest of the path does not fit
        }
    }

    // only on the top level an error message is shown
    if (nestingLevel == 1)
    {
        // look for hidden shares to see if any of them is part of the path
        CShares allShares(FALSE);
        allShares.Refresh();
        if (allShares.GetUNCPath(buff, uncPath, buffSize, tooLong))
        {
            // append the file's name (feature 098: only when it fits)
            if (isDir || SalPathAppend(uncPath, name, buffSize))
                return UNCCopyReport(hMessageParent, uncPath, copyFailed); // UTF-8 (feature 063, contract C2); feature 121
            *tooLong = TRUE;                           // feature 101
        }

        if (*tooLong)
        {
            // feature 101: the path would convert, but its UNC name is too long
            // encoding-check: allow missed-twin - a standalone message, nothing is composed with it
            SalMessageBox(hMessageParent, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }

        // all attempts failed -- give up and show an error message
        // the path cannot be converted to UNC; it's neither shared nor mapped drive
        strcpy(buff, path);
        SalPathAddBackslash(buff, buffSize);
        strcat(buff, name); // fits: checked above

        // feature 098: sized for the text (wsprintf writes up to 1,024 bytes into the 520-byte uncPath)
        CSalHeapString msg;
        if (msg.Printf(LoadStrU8(IDS_CANNOT_CREATE_UNC_NAME), buff)) // UTF-8 template: the composed text is UTF-8 (feature 127)
            SalMessageBox(hMessageParent, msg.Text(), LoadStrU8(IDS_INFOTITLE),
                          MB_OK | MB_ICONINFORMATION);
        else
            TRACE_E(LOW_MEMORY);
    }
    return FALSE;
}

BOOL CopyUNCPathToClipboard(const char* path, const char* name, BOOL isDir, HWND hMessageParent, int nestingLevel)
{
    BOOL tooLong = FALSE; // feature 101
    BOOL copyFailed = FALSE; // feature 121
    return CopyUNCPathToClipboardAux(path, name, isDir, hMessageParent, nestingLevel, &tooLong, &copyFailed);
}

BOOL CFilesWindow::CopyFocusedNameToClipboard(CCopyFocusedNameModeEnum mode)
{
    CALL_STACK_MESSAGE2("CFilesWindow::CopyFocusedNameToClipboard(%d)", mode);

    if (FocusedIndex == 0 && FocusedIndex < Dirs->Count &&
        strcmp(Dirs->At(0).Name, "..") == 0)
        return FALSE; // do not accept up-directory entries
    if (FocusedIndex < 0 || FocusedIndex >= Files->Count + Dirs->Count)
        return FALSE; // ignore an invalid index

    char buff[2 * MAX_PATH];
    buff[0] = 0;

    if (mode == cfnmUNC)
    {
        // full UNC name
        // try to convert the ordinary name to UNC form
        if (Is(ptDisk) || Is(ptZIPArchive))
        {
            CFileData* item = (FocusedIndex < Dirs->Count) ? &Dirs->At(FocusedIndex) : &Files->At(FocusedIndex - Dirs->Count);
            // feature 454: a tree row's folder part (relative to the panel path) as it is, its own name
            // formatted as shown
            char itemName[2 * SAL_FIND_NAME_U8]; // AlterFileName copies a full name unbounded (feature 027; was MAX_PATH)
            int skip = TreeNameSkip(item);
            memcpy(itemName, item->Name, skip);
            AlterFileName(itemName + skip, item->Name + skip, -1, Configuration.FileNameFormat, 0, FocusedIndex < Dirs->Count);

            // obtain the current path in the panel
            // feature 101: the location whole, on the heap: CopyUNCPathToClipboard refuses a long one
            // with the "too long" message (this caller refused it in silence)
            CSalHeapString loc;
            if (!loc.Copy("", SAL_TAB_LOCATION_MAX) || !GetGeneralPath(loc.Get(), loc.Size()))
                return FALSE;

            if (CopyUNCPathToClipboard(loc.Get(), itemName, FocusedIndex < Dirs->Count, MainWindow->HWindow))
                return TRUE;
        }
        return FALSE;
    }

    CFileData* file = (FocusedIndex < Dirs->Count) ? &Dirs->At(FocusedIndex) : &Files->At(FocusedIndex - Dirs->Count);
    if (Is(ptDisk) || Is(ptZIPArchive) || Is(ptPluginFS) && mode == cfnmShort)
    {
        // feature 454: a tree row's own name (the name-only mode copies just that); the full mode
        // puts its folder part (relative to the panel path) in front
        int skip = TreeNameSkip(file);
        char fileName[SAL_FIND_NAME_U8]; // AlterFileName copies a full name unbounded (feature 027; was MAX_PATH)
        AlterFileName(fileName, file->Name + skip, -1, Configuration.FileNameFormat, 0, FocusedIndex < Dirs->Count);
        // feature 097: the full name on the heap, whole (it was cut at 519 bytes on its way to the clipboard)
        CSalPathBuf full;
        BOOL ok = TRUE;
        if (mode == cfnmFull && (Is(ptDisk) || Is(ptZIPArchive)))
        {
            CSalHeapString loc;
            CSalPathBuf folderPart;
            ok = folderPart.Set(file->Name, skip > 0 ? skip - 1 : 0) &&
                 loc.Copy("", SAL_TAB_LOCATION_MAX) && GetGeneralPath(loc.Get(), loc.Size()) &&
                 full.Set(loc.Get()) && (skip == 0 || full.AppendComponent(folderPart.Get())) && full.AppendComponent(fileName);
        }
        else
            ok = full.Set(fileName);
        return ok && CopyTextToClipboardU8Report(MainWindow->HWindow, full.Get()); // UTF-8 (feature 063, contract C2); feature 121
    }
    else
    {
        if (mode == cfnmFull && Is(ptPluginFS) && GetPluginFS()->NotEmpty())
        {
            CFSTargetPathBuf full; // feature 528: any length (the size below leaves the rest for the conversion)
            if (full == NULL)
            {
                TRACE_E(LOW_MEMORY);
                return FALSE;
            }
            strcpy(full, GetPluginFS()->GetPluginFSName());
            strcat(full, ":");
            int l = (int)strlen(full);
            if (GetPluginFS()->GetFullName(*file, FocusedIndex < Dirs->Count ? 1 : 0, full + l,
                                           GetPluginFS()->SizeFor(SAL_MAX_PATH_UTF8 - l, 2 * MAX_PATH - l)))
            {
                if (!GetPluginFS()->GetPluginInterfaceForFS()->ConvertPathToExternal(GetPluginFS()->GetPluginFSName(),
                                                                                     GetPluginFS()->GetPluginFSNameIndex(),
                                                                                     full + l, full.Size() - l))
                {
                    SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    return FALSE;
                }
                return CopyTextToClipboardU8Report(MainWindow->HWindow, full); // UTF-8 (feature 063, contract C2); feature 121
            }
        }
    }
    return FALSE;
}

BOOL CFilesWindow::CopyCurrentPathToClipboard()
{
    CALL_STACK_MESSAGE1("CFilesWindow::CopyCurrentPathToClipboard()");

    // feature 097: the location whole, on the heap (it was cut at 519 bytes)
    CSalHeapString buff;
    if (!buff.Copy("", SAL_TAB_LOCATION_MAX))
        return FALSE;
    GetGeneralPath(buff.Get(), buff.Size(), TRUE);
    return CopyTextToClipboardU8Report(MainWindow->HWindow, buff.Get()); // UTF-8 (feature 063, contract C2); feature 121
}

void AddStrToStr(char* dstStr, int dstBufSize, const char* srcStr)
{
    int l = (int)strlen(srcStr);
    int dstStrLen = (int)strlen(dstStr);
    if (dstStrLen + 1 + l + 1 > dstBufSize)
    {
        int half = dstBufSize / 2 - 1;
        if (l <= half)
            dstStrLen = dstBufSize - 2 - l;
        else
        {
            if (dstStrLen <= half)
                l = dstBufSize - 2 - dstStrLen;
            else
            {
                l = half;
                dstStrLen = half;
            }
        }
    }
    // feature 546: both parts end with a whole letter of UTF-8
    while (dstStrLen > 0 && (dstStr[dstStrLen] & 0xC0) == 0x80)
        dstStrLen--;
    while (l > 0 && (srcStr[l] & 0xC0) == 0x80)
        l--;
    dstStr[dstStrLen] = 0;
    lstrcpyn(dstStr + dstStrLen + 1, srcStr, l + 1);
}

// prepare a template for the 'Columns' variable

BOOL CFilesWindow::BuildColumnsTemplate()
{
    CALL_STACK_MESSAGE1("CFilesWindow::BuildColumnsTemplate()");
    // clear existing template
    ColumnsTemplate.DetachMembers();

    ColumnsTemplateIsForDisk = Is(ptDisk);

    if (ViewTemplate->Mode == VIEW_MODE_BRIEF)
    {
        // in brief mode the headerline is not shown, but we ensure the Name column is added
        // so that tests like CFilesWindow::IsExtensionInSeparateColumn work correctly
        CColumn column;
        column.CustomData = 0;
        SalCopyTextU8(column.Name, _countof(column.Name) - 1, LoadStrU8(IDS_COLUMN_NAME_NAME));
        column.Name[strlen(column.Name) + 1] = 0; // two nulls at the end (the text "Ext" is after the name, avoid trouble if searched there)
        SalCopyTextU8(column.Description, _countof(column.Description) - 1, LoadStrU8(IDS_COLUMN_DESC_NAME));
        column.Description[strlen(column.Description) + 1] = 0; // two nulls at the end (the description "Ext" is after the name, avoid trouble if searched there)
        column.GetText = NULL;
        column.SupportSorting = 1;
        column.LeftAlignment = 1;
        column.ID = COLUMN_ID_NAME;
        column.Width = 100;    // dummy
        column.FixedWidth = 0; // dummy
        column.MinWidth = 0;   // dummy

        ColumnsTemplate.Add(column);
        if (!ColumnsTemplate.IsGood())
        {
            ColumnsTemplate.ResetState();
            return FALSE;
        }
        return TRUE;
    }

    CColumn column;
    column.CustomData = 0;
    CColumDataItem* item;

    BOOL leftPanel = (this == MainWindow->LeftPanel);

    // select from the template the views corresponding to the configuration array
    CColumnConfig* colCfg = ViewTemplate->Columns;

    // add visible columns according to the template
    int i;
    for (i = 0; i < STANDARD_COLUMNS_COUNT; i++)
    {
        item = GetStdColumn(i, Is(ptDisk));
        // the Name column (i==0) is always visible
        if (i == 0 || ViewTemplate->Flags & item->Flag)
        {
            SalCopyTextU8(column.Name, _countof(column.Name) - 1, LoadStrU8(item->NameResID));
            SalCopyTextU8(column.Description, _countof(column.Description) - 1, LoadStrU8(item->DescResID));
            if (i == 0) // column "Name"
            {
                if ((ViewTemplate->Flags & VIEW_SHOW_EXTENSION) == 0) // "Ext" is part of the "Name" column, the name and description of the "Ext" column are after the terminating null of the name and description
                {
                    AddStrToStr(column.Name, COLUMN_NAME_MAX, ColExtStr);
                    AddStrToStr(column.Description, COLUMN_DESCRIPTION_MAX, LoadStrU8(IDS_COLUMN_DESC_EXT));
                }
                else // to be safe, create double-null-terminated strings
                {
                    column.Name[strlen(column.Name) + 1] = 0;
                    column.Description[strlen(column.Description) + 1] = 0;
                }
            }
            column.GetText = item->GetText;
            column.SupportSorting = item->SupportSorting;
            column.LeftAlignment = item->LeftAlignment;
            column.ID = item->ID;
            column.Width = leftPanel ? colCfg[i].LeftWidth : colCfg[i].RightWidth;
            column.FixedWidth = leftPanel ? colCfg[i].LeftFixedWidth : colCfg[i].RightFixedWidth;
            column.MinWidth = 0; // dummy - will be overwritten when sizing HeaderLine

            ColumnsTemplate.Add(column);
            if (!ColumnsTemplate.IsGood())
            {
                ColumnsTemplate.ResetState();
                return FALSE;
            }
        }
    }

    return TRUE;
}

BOOL CFilesWindow::CopyColumnsTemplateToColumns()
{
    CALL_STACK_MESSAGE1("CFilesWindow::CopyColumnsTemplateToColumns()");
    Columns.DetachMembers();
    int count = ColumnsTemplate.Count;
    if (count > 0)
    {
        Columns.Add(&ColumnsTemplate.At(0), count);
        if (!Columns.IsGood())
        {
            Columns.ResetState();
            return FALSE;
        }
        // feature 454 (FR-010): the Name column of a tree is always elastic - a fixed width would let
        // deep rows paint their indentation over the next columns (review 5); the template keeps it
        if (IsTreeActive())
            Columns[0].FixedWidth = 0;
    }
    return TRUE;
}

void CFilesWindow::DeleteColumnsWithoutData(DWORD columnValidMask)
{
    columnValidMask &= ValidFileData;
    int i;
    for (i = Columns.Count - 1; i >= 0; i--)
    {
        CColumn* c = &Columns[i];
        BOOL delColumn = FALSE;
        switch (c->ID)
        {
        case COLUMN_ID_NAME:
            break; // name is mandatory (cannot be deleted)
        case COLUMN_ID_EXTENSION:
            delColumn = (columnValidMask & VALID_DATA_EXTENSION) == 0;
            break;
        case COLUMN_ID_DOSNAME:
            delColumn = (columnValidMask & VALID_DATA_DOSNAME) == 0;
            break;
        case COLUMN_ID_SIZE:
            delColumn = (columnValidMask & VALID_DATA_SIZE) == 0;
            break;
        case COLUMN_ID_TYPE:
            delColumn = (columnValidMask & VALID_DATA_TYPE) == 0;
            break;
        case COLUMN_ID_DATE:
            delColumn = (columnValidMask & VALID_DATA_DATE) == 0;
            break;
        case COLUMN_ID_TIME:
            delColumn = (columnValidMask & VALID_DATA_TIME) == 0;
            break;
        case COLUMN_ID_ATTRIBUTES:
            delColumn = (columnValidMask & VALID_DATA_ATTRIBUTES) == 0;
            break;
        case COLUMN_ID_DESCRIPTION:
            delColumn = TRUE;
            break; // description not used yet
        }
        if (delColumn)
        {
            Columns.Delete(i);
            if (!Columns.IsGood())
                Columns.ResetState(); // cannot fail, the array just wasn't reduced
        }
    }
}

void CFilesWindow::OnHeaderLineColWidthChanged()
{
    CALL_STACK_MESSAGE1("CFilesWindow::OnHeaderLineColWidthChanged()");
    // transfer data from the panel to the template
    BOOL pluginColMaybeChanged = FALSE;
    BOOL leftPanel = (this == MainWindow->LeftPanel);
    int i;
    for (i = 0; i < Columns.Count; i++)
    {
        CColumn* column = &Columns[i];
        int colIndex = -1;
        switch (column->ID)
        {
        case COLUMN_ID_NAME:
            colIndex = 0;
            break;
        case COLUMN_ID_EXTENSION:
            colIndex = 1;
            break;
        case COLUMN_ID_DOSNAME:
            colIndex = 2;
            break;
        case COLUMN_ID_SIZE:
            colIndex = 3;
            break;
        case COLUMN_ID_TYPE:
            colIndex = 4;
            break;
        case COLUMN_ID_DATE:
            colIndex = 5;
            break;
        case COLUMN_ID_TIME:
            colIndex = 6;
            break;
        case COLUMN_ID_ATTRIBUTES:
            colIndex = 7;
            break;
        case COLUMN_ID_DESCRIPTION:
            colIndex = 8;
            break;
        }
        if (column->ID == COLUMN_ID_CUSTOM) // it is a column added by a plugin
        {
            if (column->FixedWidth && PluginData.NotEmpty()) // only non-elastic columns + "always true"
            {
                PluginData.ColumnWidthWasChanged(leftPanel, column, column->Width);
                pluginColMaybeChanged = TRUE;
            }
        }
        else
        {
            // feature 454: the Name column of a tree is always elastic (CopyColumnsTemplateToColumns) -
            // its width is not the user's fixed width; the template keeps that one (review 6)
            if (colIndex == 0 && IsTreeActive())
                ;                    // the tree's elastic Name: nothing to write back (review 7: no false trace)
            else if (colIndex != -1) // "always true"
            {
                if (leftPanel)
                    ViewTemplate->Columns[colIndex].LeftWidth = column->Width;
                else
                    ViewTemplate->Columns[colIndex].RightWidth = column->Width;
            }
            else
                TRACE_E("CFilesWindow::OnHeaderLineColWidthChanged(): unexpected column-ID!");
        }
    }
    // create a new template (columns are already modified)
    BuildColumnsTemplate();
}

CHeaderLine*
CFilesWindow::GetHeaderLine()
{
    if (ListBox == NULL)
        return NULL;
    else
        return ListBox->GetHeaderLine();
}
